// Audio effects and capture that run on the audio thread.
//
// raylib calls audio processors (AttachAudioStreamProcessor and
// AttachAudioMixedProcessor) from miniaudio's audio thread, with the samples
// in the device format: 32-bit float, two interleaved channels, at the device
// sample rate. The binding only calls into Kinmokusei from the main thread,
// so the processors are implemented here in C:
//
// - effects: a low-pass and a high-pass filter (second-order, Q = 1/sqrt(2))
//   followed by a feedback delay, applied to a music stream or to the final
//   mix;
// - capture: a ring buffer that keeps the latest frames of the final mix for
//   the main thread to read, for visualizers.
//
// raylib's processor callbacks receive no user data, so each music stream
// with effects takes one of RKM_EFFECT_SLOTS slots, each with its own
// callback function. The main thread changes effect parameters with atomic
// stores guarded by a sequence counter; the audio thread picks up a
// consistent set at the start of a block. Buffers are allocated before a
// processor is attached and freed after it is detached: raylib attaches and
// detaches under the lock that it holds while it runs the processors, so the
// audio thread never sees a buffer that is being allocated or freed.
// Samples of the capture buffer are stored as atomic 32-bit values, so a
// read during playback is free of data races; frames that the audio thread
// overwrites during a read come from the newer block.

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "rkm_internal.h"
#include "rkm_shim.h"

#define RKM_EFFECT_SLOTS 16
#define RKM_MAX_DELAY_SECONDS 1.0f
#define RKM_MAX_CAPTURE_FRAMES 65536

#define LOAD32(p) __atomic_load_n((p), __ATOMIC_RELAXED)
#define STORE32(p, v) __atomic_store_n((p), (v), __ATOMIC_RELAXED)

static uint32_t float_bits(float value) {
    uint32_t bits;
    memcpy(&bits, &value, sizeof(bits));
    return bits;
}

static float bits_float(uint32_t bits) {
    float value;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

enum { PARAM_LOW_PASS, PARAM_HIGH_PASS, PARAM_DELAY, PARAM_FEEDBACK, PARAM_MIX, PARAM_COUNT };

typedef struct RkmBiquad {
    float b0, b1, b2, a1, a2;
    float x1[2], x2[2], y1[2], y2[2];
} RkmBiquad;

typedef struct RkmEffects {
    bool used;
    const void *buffer; // the audio buffer of the music stream; NULL for the mix
    float sampleRate;
    // Written by the main thread.
    uint32_t sequence;
    uint32_t params[PARAM_COUNT];
    // Owned by the audio thread while the processor is attached.
    uint32_t appliedSequence;
    float current[PARAM_COUNT];
    RkmBiquad lowPass;
    RkmBiquad highPass;
    float *delay;           // two channels, delayFrames frames
    uint32_t delayCapacity; // frames
    uint32_t delayFrames;
    uint32_t delayPosition;
} RkmEffects;

static RkmEffects slots[RKM_EFFECT_SLOTS];
static RkmEffects master;
static bool master_attached;

static void biquad_set(RkmBiquad *filter, float cutoff, float sampleRate, bool high) {
    float w = 2.0f * PI * cutoff / sampleRate;
    float cw = cosf(w);
    float alpha = sinf(w) / (2.0f * 0.70710678f);
    float a0 = 1.0f + alpha;
    float b1 = high ? -(1.0f + cw) : 1.0f - cw;
    float b0 = high ? (1.0f + cw) / 2.0f : (1.0f - cw) / 2.0f;
    filter->b0 = b0 / a0;
    filter->b1 = b1 / a0;
    filter->b2 = b0 / a0;
    filter->a1 = -2.0f * cw / a0;
    filter->a2 = (1.0f - alpha) / a0;
}

static float biquad_run(RkmBiquad *f, int channel, float x) {
    float y = f->b0 * x + f->b1 * f->x1[channel] + f->b2 * f->x2[channel] -
        f->a1 * f->y1[channel] - f->a2 * f->y2[channel];
    f->x2[channel] = f->x1[channel];
    f->x1[channel] = x;
    f->y2[channel] = f->y1[channel];
    f->y1[channel] = y;
    return y;
}

// Takes the latest consistent parameters, on the audio thread.
static void effects_update(RkmEffects *fx) {
    uint32_t before = __atomic_load_n(&fx->sequence, __ATOMIC_ACQUIRE);
    if (before == fx->appliedSequence || (before & 1u) != 0) {
        return;
    }
    float next[PARAM_COUNT];
    for (int i = 0; i < PARAM_COUNT; i++) {
        next[i] = bits_float(LOAD32(&fx->params[i]));
    }
    __atomic_thread_fence(__ATOMIC_ACQUIRE);
    if (LOAD32(&fx->sequence) != before) {
        return;
    }
    if (next[PARAM_LOW_PASS] != fx->current[PARAM_LOW_PASS] && next[PARAM_LOW_PASS] > 0.0f) {
        biquad_set(&fx->lowPass, next[PARAM_LOW_PASS], fx->sampleRate, false);
    }
    if (next[PARAM_HIGH_PASS] != fx->current[PARAM_HIGH_PASS] && next[PARAM_HIGH_PASS] > 0.0f) {
        biquad_set(&fx->highPass, next[PARAM_HIGH_PASS], fx->sampleRate, true);
    }
    uint32_t frames = (uint32_t)(next[PARAM_DELAY] * fx->sampleRate);
    if (frames > fx->delayCapacity) {
        frames = fx->delayCapacity;
    }
    if (frames != fx->delayFrames) {
        fx->delayFrames = frames;
        fx->delayPosition = 0;
        if (fx->delay != NULL) {
            memset(fx->delay, 0, (size_t)fx->delayCapacity * 2 * sizeof(float));
        }
    }
    memcpy(fx->current, next, sizeof(next));
    fx->appliedSequence = before;
}

static void effects_run(RkmEffects *fx, float *samples, unsigned int frames) {
    effects_update(fx);
    bool lowPass = fx->current[PARAM_LOW_PASS] > 0.0f;
    bool highPass = fx->current[PARAM_HIGH_PASS] > 0.0f;
    bool delay = fx->delayFrames > 0 && fx->delay != NULL;
    float feedback = fx->current[PARAM_FEEDBACK];
    float mix = fx->current[PARAM_MIX];
    for (unsigned int i = 0; i < frames; i++) {
        for (int c = 0; c < 2; c++) {
            float x = samples[2 * i + c];
            if (lowPass) {
                x = biquad_run(&fx->lowPass, c, x);
            }
            if (highPass) {
                x = biquad_run(&fx->highPass, c, x);
            }
            if (delay) {
                float *cell = &fx->delay[2 * fx->delayPosition + c];
                float delayed = *cell;
                *cell = x + feedback * delayed;
                x += mix * delayed;
            }
            samples[2 * i + c] = x;
        }
        if (delay && ++fx->delayPosition == fx->delayFrames) {
            fx->delayPosition = 0;
        }
    }
}

#define RKM_SLOT_PROCESSOR(n) \
    static void slot_process_##n(void *buffer, unsigned int frames) { effects_run(&slots[n], (float *)buffer, frames); }
RKM_SLOT_PROCESSOR(0) RKM_SLOT_PROCESSOR(1) RKM_SLOT_PROCESSOR(2) RKM_SLOT_PROCESSOR(3)
RKM_SLOT_PROCESSOR(4) RKM_SLOT_PROCESSOR(5) RKM_SLOT_PROCESSOR(6) RKM_SLOT_PROCESSOR(7)
RKM_SLOT_PROCESSOR(8) RKM_SLOT_PROCESSOR(9) RKM_SLOT_PROCESSOR(10) RKM_SLOT_PROCESSOR(11)
RKM_SLOT_PROCESSOR(12) RKM_SLOT_PROCESSOR(13) RKM_SLOT_PROCESSOR(14) RKM_SLOT_PROCESSOR(15)

static AudioCallback const slot_processors[RKM_EFFECT_SLOTS] = {
    slot_process_0, slot_process_1, slot_process_2, slot_process_3,
    slot_process_4, slot_process_5, slot_process_6, slot_process_7,
    slot_process_8, slot_process_9, slot_process_10, slot_process_11,
    slot_process_12, slot_process_13, slot_process_14, slot_process_15,
};

// Capture of the final mix.
static uint32_t *capture;          // float bits, two channels
static uint32_t capture_frames;    // capacity in frames
static uint64_t capture_written;   // frames written in total, atomic
static bool capture_attached;

static void capture_process(void *buffer, unsigned int frames) {
    const float *samples = (const float *)buffer;
    uint64_t written = __atomic_load_n(&capture_written, __ATOMIC_RELAXED);
    for (unsigned int i = 0; i < frames; i++) {
        uint32_t at = (uint32_t)((written + i) % capture_frames);
        STORE32(&capture[2 * at], float_bits(samples[2 * i]));
        STORE32(&capture[2 * at + 1], float_bits(samples[2 * i + 1]));
    }
    __atomic_store_n(&capture_written, written + frames, __ATOMIC_RELEASE);
}

static void master_process(void *buffer, unsigned int frames) {
    effects_run(&master, (float *)buffer, frames);
}

// The device sample rate, which raylib does not expose: a sound is converted
// to the device format when it is loaded.
static float device_sample_rate(void) {
    float sample = 0.0f;
    Wave wave = { .frameCount = 1, .sampleRate = 44100, .sampleSize = 32, .channels = 1, .data = &sample };
    Sound probe = LoadSoundFromWave(wave);
    float rate = (float)probe.stream.sampleRate;
    UnloadSound(probe);
    return rate;
}

// Checks the parameters: cutoffs are 0 (off) or from 10 Hz to just below
// half the sample rate, the delay is from 0 (off) to RKM_MAX_DELAY_SECONDS,
// the feedback from 0 to 0.95 and the delay mix from 0 to 1.
static bool params_ok(const float *values, float sampleRate) {
    for (int i = 0; i < PARAM_COUNT; i++) {
        if (!isfinite(values[i]) || values[i] < 0.0f) {
            return false;
        }
    }
    float nyquist = sampleRate * 0.49f;
    return (values[PARAM_LOW_PASS] == 0.0f || (values[PARAM_LOW_PASS] >= 10.0f && values[PARAM_LOW_PASS] <= nyquist)) &&
        (values[PARAM_HIGH_PASS] == 0.0f || (values[PARAM_HIGH_PASS] >= 10.0f && values[PARAM_HIGH_PASS] <= nyquist)) &&
        values[PARAM_DELAY] <= RKM_MAX_DELAY_SECONDS && values[PARAM_FEEDBACK] <= 0.95f && values[PARAM_MIX] <= 1.0f;
}

static void params_publish(RkmEffects *fx, const float *values) {
    uint32_t sequence = LOAD32(&fx->sequence);
    __atomic_store_n(&fx->sequence, sequence + 1, __ATOMIC_RELAXED);
    __atomic_thread_fence(__ATOMIC_RELEASE);
    for (int i = 0; i < PARAM_COUNT; i++) {
        STORE32(&fx->params[i], float_bits(values[i]));
    }
    __atomic_store_n(&fx->sequence, sequence + 2, __ATOMIC_RELEASE);
}

// Prepares unattached effects. Returns a status code.
static int32_t effects_init(RkmEffects *fx, const void *buffer, float sampleRate, const float *values) {
    memset(fx, 0, sizeof(*fx));
    fx->buffer = buffer;
    fx->sampleRate = sampleRate;
    fx->delayCapacity = (uint32_t)(RKM_MAX_DELAY_SECONDS * sampleRate);
    fx->delay = calloc((size_t)fx->delayCapacity * 2, sizeof(float));
    if (fx->delay == NULL) {
        return RKM_STATUS_OUT_OF_MEMORY;
    }
    fx->used = true;
    params_publish(fx, values);
    return RKM_STATUS_OK;
}

static void effects_free(RkmEffects *fx) {
    free(fx->delay);
    memset(fx, 0, sizeof(*fx));
}

static long find_slot(const void *buffer) {
    for (int i = 0; i < RKM_EFFECT_SLOTS; i++) {
        if (slots[i].used && slots[i].buffer == buffer) {
            return i;
        }
    }
    return -1;
}

int32_t rkm_SetMusicEffects(uint64_t music, const float *values, size_t values_length) {
    RKM_REQUIRE_AUDIO();
    Music *music_ref = rkm_music_find(music);
    if (music_ref == NULL) {
        return RKM_STATUS_INVALID_RESOURCE;
    }
    long index = find_slot(music_ref->stream.buffer);
    float rate = index >= 0 ? slots[index].sampleRate : device_sample_rate();
    if (values_length != PARAM_COUNT || rate <= 0.0f || !params_ok(values, rate)) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    if (index >= 0) {
        params_publish(&slots[index], values);
        return RKM_STATUS_OK;
    }
    for (int i = 0; i < RKM_EFFECT_SLOTS; i++) {
        if (!slots[i].used) {
            int32_t status = effects_init(&slots[i], music_ref->stream.buffer, rate, values);
            if (status != RKM_STATUS_OK) {
                return status;
            }
            AttachAudioStreamProcessor(music_ref->stream, slot_processors[i]);
            return RKM_STATUS_OK;
        }
    }
    return RKM_STATUS_INVALID_ARGUMENT;
}

void rkm_music_effects_release(AudioStream stream) {
    long index = find_slot(stream.buffer);
    if (index >= 0) {
        DetachAudioStreamProcessor(stream, slot_processors[index]);
        effects_free(&slots[index]);
    }
}

int32_t rkm_ClearMusicEffects(uint64_t music) {
    RKM_REQUIRE_AUDIO();
    Music *music_ref = rkm_music_find(music);
    if (music_ref == NULL) {
        return RKM_STATUS_INVALID_RESOURCE;
    }
    rkm_music_effects_release(music_ref->stream);
    return RKM_STATUS_OK;
}

int32_t rkm_SetMasterEffects(const float *values, size_t values_length) {
    RKM_REQUIRE_AUDIO();
    float rate = master_attached ? master.sampleRate : device_sample_rate();
    if (values_length != PARAM_COUNT || rate <= 0.0f || !params_ok(values, rate)) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    if (master_attached) {
        params_publish(&master, values);
        return RKM_STATUS_OK;
    }
    int32_t status = effects_init(&master, NULL, rate, values);
    if (status != RKM_STATUS_OK) {
        return status;
    }
    // Effects run before the capture, which records what is played.
    if (capture_attached) {
        DetachAudioMixedProcessor(capture_process);
    }
    AttachAudioMixedProcessor(master_process);
    if (capture_attached) {
        AttachAudioMixedProcessor(capture_process);
    }
    master_attached = true;
    return RKM_STATUS_OK;
}

static void master_release(void) {
    if (master_attached) {
        DetachAudioMixedProcessor(master_process);
        effects_free(&master);
        master_attached = false;
    }
}

int32_t rkm_ClearMasterEffects(void) {
    RKM_REQUIRE_AUDIO();
    master_release();
    return RKM_STATUS_OK;
}

static void capture_release(void) {
    if (capture_attached) {
        DetachAudioMixedProcessor(capture_process);
        free(capture);
        capture = NULL;
        capture_frames = 0;
        capture_attached = false;
    }
}

int32_t rkm_StartAudioCapture(int32_t frames) {
    RKM_REQUIRE_AUDIO();
    if (frames < 1 || frames > RKM_MAX_CAPTURE_FRAMES) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    capture_release();
    capture = calloc((size_t)frames * 2, sizeof(uint32_t));
    if (capture == NULL) {
        return RKM_STATUS_OUT_OF_MEMORY;
    }
    capture_frames = (uint32_t)frames;
    __atomic_store_n(&capture_written, 0, __ATOMIC_RELAXED);
    AttachAudioMixedProcessor(capture_process);
    capture_attached = true;
    return RKM_STATUS_OK;
}

int32_t rkm_StopAudioCapture(void) {
    RKM_REQUIRE_AUDIO();
    capture_release();
    return RKM_STATUS_OK;
}

// Returns the captured frames, oldest first, as interleaved stereo samples:
// all frames since the capture started, up to the capacity.
int32_t rkm_ReadAudioCapture(float **result, size_t *result_length) {
    RKM_REQUIRE_AUDIO();
    *result = NULL;
    *result_length = 0;
    if (!capture_attached) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    uint64_t written = __atomic_load_n(&capture_written, __ATOMIC_ACQUIRE);
    uint32_t count = written < capture_frames ? (uint32_t)written : capture_frames;
    if (count == 0) {
        return RKM_STATUS_OK;
    }
    // Released with rkm_free_float32, which uses MemFree.
    float *samples = MemAlloc((unsigned int)((size_t)count * 2 * sizeof(float)));
    if (samples == NULL) {
        return RKM_STATUS_OUT_OF_MEMORY;
    }
    uint64_t first = written - count;
    for (uint32_t i = 0; i < count; i++) {
        uint32_t at = (uint32_t)((first + i) % capture_frames);
        samples[2 * i] = bits_float(LOAD32(&capture[2 * at]));
        samples[2 * i + 1] = bits_float(LOAD32(&capture[2 * at + 1]));
    }
    *result = samples;
    *result_length = (size_t)count * 2;
    return RKM_STATUS_OK;
}

void rkm_audio_effects_reset(void) {
    capture_release();
    master_release();
}
