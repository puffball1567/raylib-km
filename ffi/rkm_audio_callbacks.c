// Audio callbacks: SetAudioStreamCallback, AttachAudioStreamProcessor and
// AttachAudioMixedProcessor.
//
// raylib's AudioCallback receives the samples and the frame count, and no
// user data; a processor is also identified by its function pointer when it
// is detached. The shim therefore keeps a fixed number of slots, each with
// its own C function, which forwards the samples to the Kinmokusei callback
// registered through the generated FFI package (handwritten_callbacks.json)
// with that callback's context.
//
// raylib calls these functions on miniaudio's audio thread while it holds the
// audio lock (AUDIO.System.lock). SetAudioStreamCallback and the attach and
// detach functions take the same lock, so a slot's fields, written before it
// is attached and cleared after it is detached, do not change while its
// function runs, and no call is in progress once a detach returns.
//
// A stream callback fills the stream's buffer in the stream's own format:
// float, 16-bit or 8-bit samples, with the stream's channel count. Processors
// receive the mixing format: float samples with AUDIO_DEVICE_CHANNELS (2)
// channels.
//
// raylib does not detach callbacks when a stream is unloaded. The unload hooks
// of AudioStream, Music and Sound, and CloseAudioDevice, detach the slots
// first (rkm_audio_callbacks_release, rkm_audio_callbacks_reset); the
// registration then stays until the Kinmokusei side closes it.

#include "rkm_api.h"
#include "rkm_internal.h"
#include "rkm_shim.h"

#define RKM_STREAM_CALLBACK_SLOTS 16
#define RKM_STREAM_PROCESSOR_SLOTS 16
#define RKM_MIXED_PROCESSOR_SLOTS 8
#define RKM_MIXING_CHANNELS 2

enum {
    RKM_AUDIO_TARGET_STREAM = 0,
    RKM_AUDIO_TARGET_MUSIC = 1,
    RKM_AUDIO_TARGET_SOUND = 2,
};

typedef struct {
    bool used;          // registered on the Kinmokusei side
    bool attached;      // installed in raylib
    unsigned int sampleSize;
    void *fn;
    void *context;
    uint64_t target;
    int32_t kind;
    AudioStream stream;
} RkmAudioSlot;

static RkmAudioSlot stream_callbacks[RKM_STREAM_CALLBACK_SLOTS];
static RkmAudioSlot stream_processors[RKM_STREAM_PROCESSOR_SLOTS];
static RkmAudioSlot mixed_processors[RKM_MIXED_PROCESSOR_SLOTS];

static void stream_callback(int index, void *data, unsigned int frames) {
    RkmAudioSlot *slot = &stream_callbacks[index];
    size_t length = (size_t)frames * slot->stream.channels;
    switch (slot->sampleSize) {
        case 32: ((RkmAudioFloatFn)slot->fn)((float *)data, length, slot->context); break;
        case 16: ((RkmAudioInt16Fn)slot->fn)((int16_t *)data, length, slot->context); break;
        default: ((RkmAudioUint8Fn)slot->fn)((uint8_t *)data, length, slot->context); break;
    }
}

static void stream_processor(int index, void *data, unsigned int frames) {
    RkmAudioSlot *slot = &stream_processors[index];
    ((RkmAudioFloatFn)slot->fn)((float *)data, (size_t)frames * RKM_MIXING_CHANNELS, slot->context);
}

static void mixed_processor(int index, void *data, unsigned int frames) {
    RkmAudioSlot *slot = &mixed_processors[index];
    ((RkmAudioFloatFn)slot->fn)((float *)data, (size_t)frames * RKM_MIXING_CHANNELS, slot->context);
}

#define RKM_SLOT_FUNCTION(name, dispatch, index) \
    static void name##index(void *data, unsigned int frames) { dispatch(index, data, frames); }

#define RKM_SLOT_FUNCTIONS_8(name, dispatch) \
    RKM_SLOT_FUNCTION(name, dispatch, 0) RKM_SLOT_FUNCTION(name, dispatch, 1) \
    RKM_SLOT_FUNCTION(name, dispatch, 2) RKM_SLOT_FUNCTION(name, dispatch, 3) \
    RKM_SLOT_FUNCTION(name, dispatch, 4) RKM_SLOT_FUNCTION(name, dispatch, 5) \
    RKM_SLOT_FUNCTION(name, dispatch, 6) RKM_SLOT_FUNCTION(name, dispatch, 7)

#define RKM_SLOT_FUNCTIONS_16(name, dispatch) \
    RKM_SLOT_FUNCTIONS_8(name, dispatch) \
    RKM_SLOT_FUNCTION(name, dispatch, 8) RKM_SLOT_FUNCTION(name, dispatch, 9) \
    RKM_SLOT_FUNCTION(name, dispatch, 10) RKM_SLOT_FUNCTION(name, dispatch, 11) \
    RKM_SLOT_FUNCTION(name, dispatch, 12) RKM_SLOT_FUNCTION(name, dispatch, 13) \
    RKM_SLOT_FUNCTION(name, dispatch, 14) RKM_SLOT_FUNCTION(name, dispatch, 15)

RKM_SLOT_FUNCTIONS_16(stream_callback_, stream_callback)
RKM_SLOT_FUNCTIONS_16(stream_processor_, stream_processor)
RKM_SLOT_FUNCTIONS_8(mixed_processor_, mixed_processor)

static const AudioCallback stream_callback_functions[RKM_STREAM_CALLBACK_SLOTS] = {
    stream_callback_0, stream_callback_1, stream_callback_2, stream_callback_3,
    stream_callback_4, stream_callback_5, stream_callback_6, stream_callback_7,
    stream_callback_8, stream_callback_9, stream_callback_10, stream_callback_11,
    stream_callback_12, stream_callback_13, stream_callback_14, stream_callback_15,
};

static const AudioCallback stream_processor_functions[RKM_STREAM_PROCESSOR_SLOTS] = {
    stream_processor_0, stream_processor_1, stream_processor_2, stream_processor_3,
    stream_processor_4, stream_processor_5, stream_processor_6, stream_processor_7,
    stream_processor_8, stream_processor_9, stream_processor_10, stream_processor_11,
    stream_processor_12, stream_processor_13, stream_processor_14, stream_processor_15,
};

static const AudioCallback mixed_processor_functions[RKM_MIXED_PROCESSOR_SLOTS] = {
    mixed_processor_0, mixed_processor_1, mixed_processor_2, mixed_processor_3,
    mixed_processor_4, mixed_processor_5, mixed_processor_6, mixed_processor_7,
};

// Finds the stream of a target handle: an AudioStream, or the stream of a
// Music or Sound. Returns false when the handle names no loaded value.
static bool target_stream(uint64_t target, int32_t kind, AudioStream *stream) {
    switch (kind) {
        case RKM_AUDIO_TARGET_STREAM: {
            AudioStream *ref = rkm_audio_stream_find(target);
            if (ref == NULL) return false;
            *stream = *ref;
            return true;
        }
        case RKM_AUDIO_TARGET_MUSIC: {
            Music *ref = rkm_music_find(target);
            if (ref == NULL) return false;
            *stream = ref->stream;
            return true;
        }
        case RKM_AUDIO_TARGET_SOUND: {
            Sound *ref = rkm_sound_find(target);
            if (ref == NULL) return false;
            *stream = ref->stream;
            return true;
        }
        default:
            return false;
    }
}

static RkmAudioSlot *free_slot(RkmAudioSlot *slots, size_t count, size_t *index) {
    for (size_t i = 0; i < count; i++) {
        if (!slots[i].used) {
            *index = i;
            return &slots[i];
        }
    }
    return NULL;
}

static RkmAudioSlot *find_slot(RkmAudioSlot *slots, size_t count, uint64_t target, int32_t kind, void *fn, void *context, size_t *index) {
    for (size_t i = 0; i < count; i++) {
        RkmAudioSlot *slot = &slots[i];
        if (slot->used && slot->fn == fn && slot->context == context && slot->target == target && slot->kind == kind) {
            *index = i;
            return slot;
        }
    }
    return NULL;
}

static int32_t stream_callback_add(uint64_t stream_handle, unsigned int sampleSize, void *fn, void *context) {
    RKM_REQUIRE_AUDIO();
    AudioStream stream;
    if (!target_stream(stream_handle, RKM_AUDIO_TARGET_STREAM, &stream)) {
        return RKM_STATUS_INVALID_RESOURCE;
    }
    if (stream.sampleSize != sampleSize) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    // A stream has one callback.
    for (size_t i = 0; i < RKM_STREAM_CALLBACK_SLOTS; i++) {
        if (stream_callbacks[i].attached && stream_callbacks[i].stream.buffer == stream.buffer) {
            return RKM_STATUS_INVALID_ARGUMENT;
        }
    }
    size_t index;
    RkmAudioSlot *slot = free_slot(stream_callbacks, RKM_STREAM_CALLBACK_SLOTS, &index);
    if (slot == NULL) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    *slot = (RkmAudioSlot){ true, true, sampleSize, fn, context, stream_handle, RKM_AUDIO_TARGET_STREAM, stream };
    SetAudioStreamCallback(stream, stream_callback_functions[index]);
    return RKM_STATUS_OK;
}

static int32_t stream_callback_remove(uint64_t stream_handle, void *fn, void *context) {
    RKM_REQUIRE_THREAD();
    size_t index;
    RkmAudioSlot *slot = find_slot(stream_callbacks, RKM_STREAM_CALLBACK_SLOTS, stream_handle, RKM_AUDIO_TARGET_STREAM, fn, context, &index);
    if (slot == NULL) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    if (slot->attached) {
        SetAudioStreamCallback(slot->stream, NULL);
    }
    *slot = (RkmAudioSlot){ 0 };
    return RKM_STATUS_OK;
}

int32_t rkm_audio_stream_callback_float_add(uint64_t stream, RkmAudioFloatFn fn, void *context) {
    return stream_callback_add(stream, 32, (void *)fn, context);
}

int32_t rkm_audio_stream_callback_float_remove(uint64_t stream, RkmAudioFloatFn fn, void *context) {
    return stream_callback_remove(stream, (void *)fn, context);
}

int32_t rkm_audio_stream_callback_int16_add(uint64_t stream, RkmAudioInt16Fn fn, void *context) {
    return stream_callback_add(stream, 16, (void *)fn, context);
}

int32_t rkm_audio_stream_callback_int16_remove(uint64_t stream, RkmAudioInt16Fn fn, void *context) {
    return stream_callback_remove(stream, (void *)fn, context);
}

int32_t rkm_audio_stream_callback_uint8_add(uint64_t stream, RkmAudioUint8Fn fn, void *context) {
    return stream_callback_add(stream, 8, (void *)fn, context);
}

int32_t rkm_audio_stream_callback_uint8_remove(uint64_t stream, RkmAudioUint8Fn fn, void *context) {
    return stream_callback_remove(stream, (void *)fn, context);
}

int32_t rkm_audio_stream_processor_add(uint64_t target, int32_t kind, RkmAudioFloatFn fn, void *context) {
    RKM_REQUIRE_AUDIO();
    AudioStream stream;
    if (kind < RKM_AUDIO_TARGET_STREAM || kind > RKM_AUDIO_TARGET_SOUND) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    if (!target_stream(target, kind, &stream)) {
        return RKM_STATUS_INVALID_RESOURCE;
    }
    size_t index;
    RkmAudioSlot *slot = free_slot(stream_processors, RKM_STREAM_PROCESSOR_SLOTS, &index);
    if (slot == NULL) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    *slot = (RkmAudioSlot){ true, true, 32, (void *)fn, context, target, kind, stream };
    AttachAudioStreamProcessor(stream, stream_processor_functions[index]);
    return RKM_STATUS_OK;
}

int32_t rkm_audio_stream_processor_remove(uint64_t target, int32_t kind, RkmAudioFloatFn fn, void *context) {
    RKM_REQUIRE_THREAD();
    size_t index;
    RkmAudioSlot *slot = find_slot(stream_processors, RKM_STREAM_PROCESSOR_SLOTS, target, kind, (void *)fn, context, &index);
    if (slot == NULL) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    if (slot->attached) {
        DetachAudioStreamProcessor(slot->stream, stream_processor_functions[index]);
    }
    *slot = (RkmAudioSlot){ 0 };
    return RKM_STATUS_OK;
}

int32_t rkm_audio_mixed_processor_add(RkmAudioFloatFn fn, void *context) {
    RKM_REQUIRE_AUDIO();
    size_t index;
    RkmAudioSlot *slot = free_slot(mixed_processors, RKM_MIXED_PROCESSOR_SLOTS, &index);
    if (slot == NULL) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    *slot = (RkmAudioSlot){ true, true, 32, (void *)fn, context, 0, 0, { 0 } };
    AttachAudioMixedProcessor(mixed_processor_functions[index]);
    return RKM_STATUS_OK;
}

int32_t rkm_audio_mixed_processor_remove(RkmAudioFloatFn fn, void *context) {
    RKM_REQUIRE_THREAD();
    size_t index;
    RkmAudioSlot *slot = find_slot(mixed_processors, RKM_MIXED_PROCESSOR_SLOTS, 0, 0, (void *)fn, context, &index);
    if (slot == NULL) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    if (slot->attached) {
        DetachAudioMixedProcessor(mixed_processor_functions[index]);
    }
    *slot = (RkmAudioSlot){ 0 };
    return RKM_STATUS_OK;
}

void rkm_audio_callbacks_release(AudioStream stream) {
    for (size_t i = 0; i < RKM_STREAM_CALLBACK_SLOTS; i++) {
        RkmAudioSlot *slot = &stream_callbacks[i];
        if (slot->attached && slot->stream.buffer == stream.buffer) {
            SetAudioStreamCallback(slot->stream, NULL);
            slot->attached = false;
        }
    }
    for (size_t i = 0; i < RKM_STREAM_PROCESSOR_SLOTS; i++) {
        RkmAudioSlot *slot = &stream_processors[i];
        if (slot->attached && slot->stream.buffer == stream.buffer) {
            DetachAudioStreamProcessor(slot->stream, stream_processor_functions[i]);
            slot->attached = false;
        }
    }
}

void rkm_audio_callbacks_reset(void) {
    for (size_t i = 0; i < RKM_STREAM_CALLBACK_SLOTS; i++) {
        if (stream_callbacks[i].attached) {
            rkm_audio_callbacks_release(stream_callbacks[i].stream);
        }
    }
    for (size_t i = 0; i < RKM_STREAM_PROCESSOR_SLOTS; i++) {
        if (stream_processors[i].attached) {
            rkm_audio_callbacks_release(stream_processors[i].stream);
        }
    }
    for (size_t i = 0; i < RKM_MIXED_PROCESSOR_SLOTS; i++) {
        RkmAudioSlot *slot = &mixed_processors[i];
        if (slot->attached) {
            DetachAudioMixedProcessor(mixed_processor_functions[i]);
            slot->attached = false;
        }
    }
}
