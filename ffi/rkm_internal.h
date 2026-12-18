#ifndef RKM_INTERNAL_H
#define RKM_INTERNAL_H

// Checks shared by the handwritten and generated shim functions.

#include <ctype.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "raylib/src/raylib.h"
#include "raylib/src/rlgl.h"
#include "rkm_resources.h"
#include "rkm_thread.h"
#include "rkm_spy.h"

#define RKM_REQUIRE_THREAD()                          \
    do {                                              \
        if (!rkm_thread_is_bound()) {                 \
            return RKM_STATUS_WRONG_THREAD;           \
        }                                             \
    } while (0)

#define RKM_REQUIRE_WINDOW()                          \
    do {                                              \
        RKM_REQUIRE_THREAD();                         \
        if (!IsWindowReady()) {                       \
            return RKM_STATUS_NO_WINDOW;              \
        }                                             \
    } while (0)

#define RKM_REQUIRE_AUDIO()                           \
    do {                                              \
        RKM_REQUIRE_THREAD();                         \
        if (!IsAudioDeviceReady()) {                  \
            return RKM_STATUS_NO_AUDIO_DEVICE;        \
        }                                             \
    } while (0)

// raylib copies paths into static buffers of MAX_FILEPATH_LENGTH bytes, which
// rcore.c sets to 256 on Windows and 4096 elsewhere. Paths must be shorter.
#if defined(_WIN32)
#define RKM_MAX_PATH 256
#else
#define RKM_MAX_PATH 4096
#endif

// Bound for coordinates passed to the CPU image functions.
#define RKM_MAX_COORDINATE 65536

// Maximum number of elements in an array argument. raylib takes array lengths
// as int; this keeps every count, and byte sizes derived from it, far from the
// int limit.
#define RKM_MAX_ARRAY_LENGTH (1 << 20)

// Element types of the arrays accepted by the SetShaderValue functions.
enum {
    RKM_UNIFORM_FLOAT,
    RKM_UNIFORM_INT,
    RKM_UNIFORM_UINT,
};

// Number of components of a uniform type, or 0 when its values have another
// element type. Defined in rkm_shim.c.
int rkm_uniform_components(int32_t uniformType, int element);

// State kept for rlgl functions, in rkm_rlgl.c. The render batches are
// unloaded before the window closes and the shader locations after it. A
// texture's recorded size is forgotten when rlUnloadTexture unloads it.
void rkm_rlgl_batches_clear(void);
void rkm_rlgl_locations_clear(void);
void rkm_rlgl_textures_clear(void);
void rkm_rlgl_texture_forget(uint32_t id);

// rlgl's software renderer looks up objects by converting their IDs to int
// and comparing them with its pool's capacity, so IDs from 2^31 are read past
// the pool (raylib 6.2's rlsw.h, sw_pool_get). Its builds accept only smaller
// IDs; OpenGL reports unknown IDs as errors.
static inline bool rkm_gl_id_ok(uint32_t id) {
#if defined(GRAPHICS_API_OPENGL_SOFTWARE)
    return id <= INT32_MAX;
#else
    (void)id;
    return true;
#endif
}

// Maximum number of bytes in an OpenGL buffer argument.
#define RKM_MAX_BUFFER_BYTES (INT32_MAX / 2)

// Maximum length of a text argument or result of the text replacement
// functions.
#define RKM_MAX_TEXT_LENGTH (1 << 20)

// Length of the result of TextReplace and TextReplaceAlloc, counted the way
// raylib finds the matches, or -1 when an argument is longer than
// RKM_MAX_TEXT_LENGTH. raylib computes this length in int and would overflow
// for long arguments.
static inline int64_t rkm_replace_length(const char *text, const char *search, const char *replacement) {
    size_t textLength = strlen(text);
    size_t searchLength = strlen(search);
    size_t replacementLength = strlen(replacement);
    if (textLength > RKM_MAX_TEXT_LENGTH || searchLength > RKM_MAX_TEXT_LENGTH || replacementLength > RKM_MAX_TEXT_LENGTH) {
        return -1;
    }
    if (searchLength == 0) {
        return 0;
    }
    int64_t count = 0;
    for (const char *match = strstr(text, search); match != NULL; match = strstr(match + searchLength, search)) {
        count++;
    }
    return (int64_t)textLength + count * ((int64_t)replacementLength - (int64_t)searchLength);
}

// Length of the result of TextReplaceBetween and TextReplaceBetweenAlloc, or
// -1 when an argument is longer than RKM_MAX_TEXT_LENGTH. Without a match the
// result is empty.
static inline int64_t rkm_replace_between_length(const char *text, const char *begin, const char *end, const char *replacement) {
    size_t textLength = strlen(text);
    size_t beginLength = strlen(begin);
    size_t replacementLength = strlen(replacement);
    if (textLength > RKM_MAX_TEXT_LENGTH || beginLength > RKM_MAX_TEXT_LENGTH || strlen(end) > RKM_MAX_TEXT_LENGTH || replacementLength > RKM_MAX_TEXT_LENGTH) {
        return -1;
    }
    const char *beginMatch = strstr(text, begin);
    if (beginMatch == NULL) {
        return 0;
    }
    const char *endMatch = strstr(beginMatch + beginLength, end);
    if (endMatch == NULL) {
        return 0;
    }
    int64_t prefix = (int64_t)(beginMatch - text) + (int64_t)beginLength;
    int64_t suffix = (int64_t)textLength - (int64_t)(endMatch - text);
    return prefix + (int64_t)replacementLength + suffix;
}

static inline bool rkm_finite_float_array(const float *values, size_t length) {
    for (size_t i = 0; i < length; i++) {
        if (!isfinite(values[i])) {
            return false;
        }
    }
    return true;
}

static inline bool rkm_bounded_float_array(const float *values, size_t length) {
    for (size_t i = 0; i < length; i++) {
        if (fabsf(values[i]) > RKM_MAX_COORDINATE) {
            return false;
        }
    }
    return true;
}

// Limits image dimensions for RGBA8 images. raylib computes buffer sizes as
// width*height*bytesPerPixel in int, which overflows for large images.
static inline bool rkm_image_size_ok(int width, int height) {
    return width > 0 && height > 0 && (int64_t)width * (int64_t)height <= 16384LL * 16384LL;
}

// Checks that an image of the given size and pixel format fits in the int byte
// counts raylib uses, with headroom for header offsets. The bits per pixel are
// taken from an 8x8 block so that compressed formats are not rounded to zero.
static inline bool rkm_pixel_bytes_ok(int width, int height, int format) {
    if (format < PIXELFORMAT_UNCOMPRESSED_GRAYSCALE || format > PIXELFORMAT_COMPRESSED_ASTC_8x8_RGBA) {
        return false;
    }
    int64_t bits = (int64_t)GetPixelDataSize(8, 8, format) * 8 / 64;
    return width > 0 && height > 0 && bits > 0 &&
        (int64_t)width * (int64_t)height * bits / 8 <= INT32_MAX / 2;
}

// Checks the size of the image ImageRotate allocates, computed with the same
// expressions raylib uses. The rotated bounding box of a long, thin image can
// be far larger than the image; raylib computes its pixel offsets in int.
// raylib leaves compressed images unchanged.
static inline bool rkm_rotated_size_ok(const Image *image, int degrees) {
    if (image->format >= PIXELFORMAT_COMPRESSED_DXT1_RGB) {
        return true;
    }
    float rad = degrees * PI / 180.0f;
    float width = fabsf(image->width * cosf(rad)) + fabsf(image->height * sinf(rad));
    float height = fabsf(image->height * cosf(rad)) + fabsf(image->width * sinf(rad));
    return width < 65536.0f && height < 65536.0f &&
        rkm_image_size_ok((int)width, (int)height) && rkm_pixel_bytes_ok((int)width, (int)height, image->format);
}

// Maximum number of samples (frames times channels) in a wave passed to the
// wave functions. raylib computes sample and byte counts in 32-bit arithmetic;
// LoadWaveSamples needs four bytes per sample, which this keeps within
// INT32_MAX / 2.
#define RKM_MAX_WAVE_SAMPLES (1 << 28)

// Checks that a wave has a sample size the wave functions handle (8-bit
// unsigned, 16-bit signed or 32-bit float) and at most RKM_MAX_WAVE_SAMPLES
// samples. The loaders accept files with more samples.
static inline bool rkm_wave_ok(const Wave *wave) {
    return (wave->sampleSize == 8 || wave->sampleSize == 16 || wave->sampleSize == 32) &&
        wave->channels > 0 && wave->channels <= 254 &&
        (uint64_t)wave->frameCount * wave->channels <= RKM_MAX_WAVE_SAMPLES;
}

// Size of a wave's sample data in bytes.
static inline int64_t rkm_wave_bytes(const Wave *wave) {
    return (int64_t)wave->frameCount * wave->channels * wave->sampleSize / 8;
}

// Checks the target format of WaveFormat: the sample sizes rkm_wave_ok
// accepts, the channel count and sample rate range of miniaudio, and a
// converted wave that rkm_wave_ok accepts. raylib reads the sample size of the
// input wave as 32-bit float unless it is 8 or 16.
static inline bool rkm_wave_format_ok(const Wave *wave, int sampleRate, int sampleSize, int channels) {
    if (!rkm_wave_ok(wave) || wave->sampleRate == 0) {
        return false;
    }
    if (sampleSize != 8 && sampleSize != 16 && sampleSize != 32) {
        return false;
    }
    if (channels < 1 || channels > 254 || sampleRate < 1 || sampleRate > 384000) {
        return false;
    }
    uint64_t frames = (uint64_t)wave->frameCount * (uint64_t)sampleRate / wave->sampleRate + 1;
    return frames * (uint64_t)channels <= RKM_MAX_WAVE_SAMPLES;
}

// Checks that ExportWaveAsCode can format a wave. raylib allocates
// 12 characters per data byte plus 2000 in int, and writes each 32-bit sample
// with "%.4f" into the 48 characters of its four bytes, which holds values up
// to 1e30 in magnitude.
static inline bool rkm_wave_code_ok(const Wave *wave) {
    if (!rkm_wave_ok(wave) || rkm_wave_bytes(wave) > (INT32_MAX - 2000) / 12) {
        return false;
    }
    if (wave->sampleSize == 32) {
        const float *samples = (const float *)wave->data;
        size_t count = (size_t)wave->frameCount * wave->channels;
        for (size_t i = 0; i < count; i++) {
            if (fabsf(samples[i]) > 1e30f) {
                return false;
            }
        }
    }
    return true;
}

// Checks that LoadSoundFromWave can convert a wave to the device format
// (32-bit float stereo). The device sample rate is not exposed, so the
// converted length is bounded for the highest rate miniaudio supports,
// 384000 Hz: at most RKM_MAX_WAVE_SAMPLES frames, about 11 minutes of
// 44100 Hz audio. raylib computes the buffer size in 32-bit arithmetic.
static inline bool rkm_sound_wave_ok(const Wave *wave) {
    return rkm_wave_ok(wave) && wave->sampleRate > 0 &&
        (uint64_t)wave->frameCount * 384000u / wave->sampleRate <= RKM_MAX_WAVE_SAMPLES;
}

// Detaches and frees the effects of a music stream (rkm_audio.c), if it has
// any. raylib does not free the processors of a stream that is unloaded.
void rkm_music_effects_release(AudioStream stream);
// Detaches and frees the effects of the final mix and the capture, before
// the audio device closes.
void rkm_audio_effects_reset(void);

// Frees the copy of the file data that rkm_LoadMusicStreamFromMemory keeps
// for the music stream with the given decoder, if there is one.
void rkm_music_data_release(const void *ctxData);

// Returns a copy of a window title that stays valid until the next call
// (rkm_shim.c), or NULL when memory runs out. raylib keeps the title pointer.
const char *rkm_window_title_keep(const char *title);

// Restores the texture and rectangle that InitWindow set for drawing shapes
// (rkm_shim.c).
void rkm_shapes_texture_restore(void);

// Detaches the audio callbacks and processors installed on a stream
// (rkm_audio_callbacks.c), before the stream is unloaded.
void rkm_audio_callbacks_release(AudioStream stream);
// Detaches every audio callback and processor, before the audio device
// closes.
void rkm_audio_callbacks_reset(void);

// Unloads an audio stream after detaching its callbacks and processors.
static inline void rkm_unload_audio_stream(AudioStream stream) {
    rkm_audio_callbacks_release(stream);
    UnloadAudioStream(stream);
}

// Unloads a sound. A sound that shares its sample data with aliases
// (rkm_LoadSoundAlias) leaves the data to the sounds that remain.
void rkm_unload_sound(Sound sound);

// Unloads a music stream with its effects, callbacks and processors, and the
// file data that rkm_LoadMusicStreamFromMemory keeps for it.
static inline void rkm_unload_music(Music music) {
    rkm_audio_callbacks_release(music.stream);
    rkm_music_effects_release(music.stream);
    UnloadMusicStream(music);
    rkm_music_data_release(music.ctxData);
}

// Upper limit for SetAudioStreamBufferSizeDefault, in frames. raylib sizes a
// stream's buffer as twice this many frames of 32-bit samples per channel and
// computes the byte count in 32 bits; 2^20 frames keep it below 2^32 bytes
// for 254 channels.
#define RKM_MAX_STREAM_BUFFER_FRAMES (1 << 20)

// Checks the format of LoadAudioStream. raylib treats sample sizes other
// than 8 and 16 as 32-bit float but copies sampleSize / 8 bytes per sample,
// so other sizes write past the buffer. The channel limit is miniaudio's.
static inline bool rkm_audio_stream_format_ok(unsigned int sampleRate, unsigned int sampleSize, unsigned int channels) {
    return sampleRate >= 1 && sampleRate <= 384000 &&
        (sampleSize == 8 || sampleSize == 16 || sampleSize == 32) &&
        channels >= 1 && channels <= 254;
}

// Checks a pitch for SetSoundPitch and SetMusicPitch. raylib ignores values
// that are not positive, and converts the device sample rate divided by the
// pitch to an unsigned int, which is undefined for very small pitches.
static inline bool rkm_pitch_ok(float pitch) {
    return !(pitch > 0.0f) || (pitch >= 0.001f && pitch <= 1000.0f);
}

// Checks a seek position in seconds: raylib converts position * sampleRate to
// an unsigned int without checking it.
static inline bool rkm_music_position_ok(const Music *music, float position) {
    return position >= 0.0f &&
        (double)position * (double)music->stream.sampleRate <= (double)music->frameCount;
}

// Checks the glyph layout of an image font before LoadFontFromImage
// (rkm_shim.c). raylib reads past the image and writes past its fixed-size
// arrays for some layouts.
bool rkm_font_image_ok(const Image *image, Color key, int firstChar);

// Checks a font file before LoadFont. raylib loads every extension other
// than .ttf, .otf and .fnt as an image font with LoadFontFromImage, the key
// color MAGENTA and the first character 32; the image must pass
// rkm_font_image_ok. A file that is not an image is left to LoadFont, which
// fails.
bool rkm_font_file_ok(const char *fileName);

// Checks the glyph size and count that LoadFontEx and LoadFontFromMemory
// render. raylib packs the glyphs into one atlas whose size it computes in
// 32-bit arithmetic; a count of 0 selects the 95 ASCII glyphs. The padded
// glyph area is limited to 2^27 pixels, which allows the ASCII glyphs at
// 1024 pixels or 65536 glyphs at 32 pixels.
static inline bool rkm_font_size_ok(int fontSize, size_t count) {
    if (fontSize <= 0 || fontSize > 1024 || count > 65536) {
        return false;
    }
    uint64_t glyphs = count == 0 ? 95 : (uint64_t)count;
    uint64_t padded = (uint64_t)fontSize + 8;
    return glyphs * padded * padded <= ((uint64_t)1 << 27);
}

// Checks the table directory of TrueType and OpenType data (and of the first
// font of a collection). stb_truetype reads the directory and the tables it
// names without comparing their offsets with the size of the data; the shim
// requires the directory and every table to lie inside the data. The
// contents of the tables are not checked.
static inline uint32_t rkm_be32(const unsigned char *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static inline bool rkm_truetype_ok(const unsigned char *data, size_t size) {
    size_t start = 0;
    if (size >= 4 && memcmp(data, "ttcf", 4) == 0) {
        if (size < 16) {
            return false;
        }
        start = rkm_be32(data + 12);
    }
    if (start > size || size - start < 12) {
        return false;
    }
    const unsigned char *font = data + start;
    size_t tables = ((size_t)font[4] << 8) | font[5];
    if ((size - start - 12) / 16 < tables) {
        return false;
    }
    for (size_t i = 0; i < tables; i++) {
        const unsigned char *entry = font + 12 + 16 * i;
        uint64_t offset = rkm_be32(entry + 8);
        uint64_t length = rkm_be32(entry + 12);
        if (offset + length > size) {
            return false;
        }
    }
    return true;
}

// Checks that every codepoint is a Unicode scalar range value. stb_truetype
// indexes the font's byte-encoding table with the codepoint after checking
// only the upper bound, so a negative codepoint reads before the table.
static inline bool rkm_codepoints_ok(const int32_t *codepoints, size_t count) {
    for (size_t i = 0; i < count; i++) {
        if (codepoints[i] < 0 || codepoints[i] > 0x10FFFF) {
            return false;
        }
    }
    return true;
}

// raylib returns its default font when a font file cannot be loaded. The
// binding reports that as a failed load: clearing baseSize makes
// IsFontValid reject the value, and UnloadFont leaves the default font alone.
static inline void rkm_reject_default_font(Font *font) {
    if (font->texture.id == GetFontDefault().texture.id) {
        font->baseSize = 0;
    }
}

// Checks one side of an image that ImageTextEx creates from a float size.
static inline bool rkm_text_image_side_ok(float side) {
    return side >= 1.0f && side <= 16384.0f;
}

// Checks the image that ImageTextEx creates for a text. raylib draws the text
// at the font's base size and then resizes the image to fontSize; it does
// not check the sizes, and resizing to a width or height of 0 divides by
// zero. Text that measures 0x0, such as an empty string, would create an
// empty image, which is not a valid image.
// OpenURL passes the URL to a shell command (xdg-open '...', open '...' or
// explorer "..."). The URL must start with http:// or https:// and use only
// the characters of RFC 3986 without quotes; '%' must start a %XX escape, so
// that the Windows command processor finds no %VAR% to expand.
static inline bool rkm_url_ok(const char *url) {
    static const char allowed[] = "-._~:/?#[]@!$&()*+,;=";
    size_t length = strlen(url);
    if (length > 2048 || (strncmp(url, "http://", 7) != 0 && strncmp(url, "https://", 8) != 0)) {
        return false;
    }
    for (size_t i = 0; i < length; i++) {
        unsigned char c = (unsigned char)url[i];
        if (c == '%') {
            if (i + 2 >= length || !isxdigit((unsigned char)url[i + 1]) || !isxdigit((unsigned char)url[i + 2])) {
                return false;
            }
            i += 2;
            continue;
        }
        if (!isalnum(c) && strchr(allowed, c) == NULL) {
            return false;
        }
    }
    return true;
}

static inline bool rkm_text_image_ok(const Font *font, const char *text, float fontSize, float spacing) {
    if (!(fontSize > 0.0f && fontSize <= 1024.0f)) {
        return false;
    }
    Vector2 base = MeasureTextEx(*font, text, (float)font->baseSize, spacing);
    if (!rkm_text_image_side_ok(base.x) || !rkm_text_image_side_ok(base.y) ||
        !rkm_image_size_ok((int)base.x, (int)base.y)) {
        return false;
    }
    Vector2 size = MeasureTextEx(*font, text, fontSize, spacing);
    if (size.y == base.y) {
        return true;
    }
    float scale = size.y / base.y;
    float width = base.x * scale;
    float height = base.y * scale;
    return rkm_text_image_side_ok(width) && rkm_text_image_side_ok(height) &&
        rkm_image_size_ok((int)width, (int)height);
}

// Unloads a shader. raylib 6.2 skips shaders whose ID is the default
// shader's, which includes the ID 0 of a shader that failed to load when the
// renderer has no default shader (the software renderer); the location array
// raylib allocated for it would leak.
static inline void rkm_unload_shader(Shader shader) {
    if (shader.id == rlGetShaderIdDefault()) {
        if (shader.locs != rlGetShaderLocsDefault()) {
            MemFree(shader.locs);
        }
        return;
    }
    UnloadShader(shader);
}

// Validity checks for mesh, material and model handles. raylib's IsModelValid
// also requires GPU vertex buffers, which the software renderer does not
// create, and IsMaterialValid requires a shader, which it does not have. A
// mesh needs its vertices and the buffer ID array that UploadMesh allocates,
// which IsModelValid reads.
static inline bool rkm_mesh_ok(Mesh mesh) {
    return mesh.vertexCount > 0 && mesh.vertices != NULL && mesh.vboId != NULL;
}

static inline bool rkm_material_ok(Material material) {
    return material.maps != NULL;
}

static inline bool rkm_model_ok(Model model) {
    if (model.meshes == NULL || model.materials == NULL || model.meshMaterial == NULL ||
        model.meshCount <= 0 || model.materialCount <= 0) {
        return false;
    }
    for (int i = 0; i < model.meshCount; i++) {
        if (!rkm_mesh_ok(model.meshes[i]) || model.meshMaterial[i] < 0 ||
            model.meshMaterial[i] >= model.materialCount) {
            return false;
        }
    }
    for (int i = 0; i < model.materialCount; i++) {
        if (!rkm_material_ok(model.materials[i])) {
            return false;
        }
    }
    // A skinned model needs its skeleton and the runtime pose arrays that
    // the animation functions write, one entry per bone.
    if (model.skeleton.boneCount < 0 || (model.skeleton.boneCount > 0 &&
        (model.skeleton.bones == NULL || model.skeleton.bindPose == NULL ||
         model.currentPose == NULL || model.boneMatrices == NULL))) {
        return false;
    }
    return true;
}

// raylib's UnloadMaterial unloads every texture of the material except the
// default one. Maps that show a texture of the binding are reset first, so
// the texture stays with its owner.
static inline void rkm_unload_material(Material material) {
    rkm_material_maps_release(material.maps);
    UnloadMaterial(material);
}

// Material maps that show a texture of the binding are reset first, as in
// rkm_unload_material.
static inline void rkm_unload_model(Model model) {
    for (int i = 0; i < model.materialCount; i++) {
        rkm_material_maps_release(model.materials[i].maps);
    }
    UnloadModel(model);
}

// A model animation holds one array of bone transforms per keyframe.
static inline bool rkm_model_animation_ok(ModelAnimation animation) {
    if (animation.boneCount <= 0 || animation.keyframeCount <= 0 || animation.keyframePoses == NULL) {
        return false;
    }
    for (int i = 0; i < animation.keyframeCount; i++) {
        if (animation.keyframePoses[i] == NULL) {
            return false;
        }
    }
    return true;
}

// Frees one animation of the array that LoadModelAnimations returns. raylib's
// UnloadModelAnimations frees the whole array; the binding keeps each
// animation on its own and frees the array when it stores them.
static inline void rkm_unload_model_animation(ModelAnimation animation) {
    for (int i = 0; i < animation.keyframeCount; i++) {
        MemFree(animation.keyframePoses[i]);
    }
    MemFree(animation.keyframePoses);
}

// raylib's UpdateModelAnimation and UpdateModelAnimationEx read the
// animation's pose of every bone of the model without comparing the bone
// counts.
static inline bool rkm_animation_fits(const Model *model, const ModelAnimation *animation) {
    return animation->boneCount == model->skeleton.boneCount;
}

// raylib converts animation frames to int and indexes the keyframes with the
// result, so a frame must be non-negative and within int range.
static inline bool rkm_animation_frame_ok(float frame) {
    return frame >= 0.0f && frame < 2147483648.0f;
}

// Event types of raylib's AutomationEventType, which rcore.c declares
// privately.
enum {
    RKM_EVENT_NONE,
    RKM_INPUT_KEY_UP,
    RKM_INPUT_KEY_DOWN,
    RKM_INPUT_KEY_PRESSED,
    RKM_INPUT_KEY_RELEASED,
    RKM_INPUT_MOUSE_BUTTON_UP,
    RKM_INPUT_MOUSE_BUTTON_DOWN,
    RKM_INPUT_MOUSE_POSITION,
    RKM_INPUT_MOUSE_WHEEL_MOTION,
    RKM_INPUT_GAMEPAD_CONNECT,
    RKM_INPUT_GAMEPAD_DISCONNECT,
    RKM_INPUT_GAMEPAD_BUTTON_UP,
    RKM_INPUT_GAMEPAD_BUTTON_DOWN,
    RKM_INPUT_GAMEPAD_AXIS_MOTION,
    RKM_INPUT_TOUCH_UP,
    RKM_INPUT_TOUCH_DOWN,
    RKM_INPUT_TOUCH_POSITION,
    RKM_INPUT_GESTURE,
    RKM_WINDOW_CLOSE,
    RKM_WINDOW_MAXIMIZE,
    RKM_WINDOW_MINIMIZE,
    RKM_WINDOW_RESIZE,
    RKM_ACTION_TAKE_SCREENSHOT,
    RKM_ACTION_SETTARGETFPS,
};

// An automation event list holds capacity events, of which count are used.
// ExportAutomationEventList looks up the name of each event's type.
static inline bool rkm_automation_list_ok(AutomationEventList list) {
    if (list.events == NULL || list.capacity == 0 || list.count > list.capacity) {
        return false;
    }
    for (unsigned int i = 0; i < list.count; i++) {
        if (list.events[i].type > RKM_ACTION_SETTARGETFPS) {
            return false;
        }
    }
    return true;
}

// The recording target of SetAutomationEventList, implemented in rkm_shim.c.
// raylib keeps a pointer to the list and adds events to it in EndDrawing;
// rkm_automation_sync copies the new event count to the stored list.
void rkm_automation_sync(void);
bool rkm_automation_list_active(void);
void rkm_unload_automation_list(AutomationEventList list);

// Checks the segment counts of the GenMesh functions built with par_shapes,
// which numbers the (a + 1) * (b + 1) points of its grid with 16-bit indices.
static inline bool rkm_grid_points_ok(int a, int b) {
    return a >= 0 && b >= 0 && ((int64_t)a + 1) * ((int64_t)b + 1) <= 65535;
}

// Checks the image of GenMeshHeightmap and GenMeshCubicmap: raylib reads its
// pixels as colors, which compressed formats do not have, and sizes the
// vertex arrays from the pixel count in 32-bit arithmetic.
static inline bool rkm_mesh_image_ok(const Image *image, int64_t maxPixels) {
    return image->format < PIXELFORMAT_COMPRESSED_DXT1_RGB &&
        (int64_t)image->width * (int64_t)image->height <= maxPixels;
}

static inline bool rkm_bounded_floats(const float *values, size_t count, float limit) {
    for (size_t i = 0; i < count; i++) {
        if (!(fabsf(values[i]) < limit)) {
            return false;
        }
    }
    return true;
}

// Checks a mesh for ExportMeshAsCode. raylib writes every vertex array into a
// fixed 64 MB buffer without checking the length, and reads the element
// before each array when the vertex or triangle count is 0. The shim measures
// the text with the formats raylib uses; the header and the variable names
// (at most 255 bytes each) take less than 8192 bytes.
#define RKM_MESH_CODE_BUFFER (64 * 1024 * 1024)

static inline size_t rkm_mesh_code_floats(const float *values, size_t count) {
    size_t total = 0;
    for (size_t i = 0; values != NULL && i < count; i++) {
        total += (size_t)snprintf(NULL, 0, "%.3ff, ", values[i]);
    }
    return total;
}

static inline bool rkm_mesh_code_export_ok(const Mesh *mesh) {
    if (mesh->vertexCount <= 0 || mesh->vertexCount > (1 << 24) || mesh->triangleCount < 0 ||
        (mesh->indices != NULL && mesh->triangleCount == 0)) {
        return false;
    }
    size_t count = (size_t)mesh->vertexCount;
    size_t total = 8192;
    total += rkm_mesh_code_floats(mesh->vertices, count * 3);
    total += rkm_mesh_code_floats(mesh->texcoords, count * 2);
    total += rkm_mesh_code_floats(mesh->texcoords2, count * 2);
    total += rkm_mesh_code_floats(mesh->normals, count * 3);
    total += rkm_mesh_code_floats(mesh->tangents, count * 4);
    for (size_t i = 0; mesh->colors != NULL && i < count * 4; i++) {
        total += (size_t)snprintf(NULL, 0, "0x%x, ", mesh->colors[i]);
    }
    for (size_t i = 0; mesh->indices != NULL && i < (size_t)mesh->triangleCount * 3; i++) {
        total += (size_t)snprintf(NULL, 0, "%i, ", mesh->indices[i]);
    }
    return total < RKM_MESH_CODE_BUFFER;
}

// Checks a mesh for ExportMesh. raylib writes the vertices, texture
// coordinates and normals without checking that they exist, into a buffer
// sized for vertex coordinates below 10000 and other values below 10, and
// face indices no longer than the vertex count.
static inline bool rkm_mesh_export_ok(const Mesh *mesh) {
    if (mesh->vertices == NULL || mesh->texcoords == NULL || mesh->normals == NULL ||
        mesh->vertexCount <= 0 || mesh->vertexCount > (1 << 20) || mesh->triangleCount < 0) {
        return false;
    }
    size_t count = (size_t)mesh->vertexCount;
    if (!rkm_bounded_floats(mesh->vertices, count * 3, 10000.0f) ||
        !rkm_bounded_floats(mesh->texcoords, count * 2, 10.0f) ||
        !rkm_bounded_floats(mesh->normals, count * 3, 10.0f)) {
        return false;
    }
    if (mesh->indices == NULL) {
        return (int64_t)mesh->triangleCount * 3 <= mesh->vertexCount;
    }
    for (int64_t i = 0; i < (int64_t)mesh->triangleCount * 3; i++) {
        if (mesh->indices[i] >= mesh->vertexCount) {
            return false;
        }
    }
    return true;
}

// The software renderer returns screen images upside down: rlsw's
// glReadPixels returns rows from the top, unlike OpenGL, and
// rlReadScreenPixels flips them again. Other renderers return them in the
// expected order.
static inline void rkm_fix_screen_image(Image *image) {
#if defined(GRAPHICS_API_OPENGL_SOFTWARE)
    ImageFlipVertical(image);
#else
    (void)image;
#endif
}

// Returns the length of the last path component.
static inline size_t rkm_base_name_length(const char *path) {
    const char *base = path;
    for (const char *p = path; *p != '\0'; p++) {
        if (*p == '/' || *p == '\\') {
            base = p + 1;
        }
    }
    return strlen(base);
}

// Limits the number of dashes DrawLineDashed draws, which is proportional to
// the line length.
static inline bool rkm_dash_count_ok(Vector2 start, Vector2 end, int dashSize, int spaceSize) {
    if (dashSize <= 0 || spaceSize < 0) {
        return false;
    }
    double dx = (double)end.x - (double)start.x;
    double dy = (double)end.y - (double)start.y;
    return sqrt(dx * dx + dy * dy) / ((double)dashSize + (double)spaceSize) <= 100000.0;
}

#endif
