#include "rkm_shim.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include "rkm_internal.h"
#include "rkm_resources.h"

_Static_assert(sizeof(int) == 4, "raylib-km requires a 32-bit C int");

// The texture and rectangle that InitWindow sets for drawing shapes: a white
// area of the default font. raylib's SetShapesTexture resets to the texture
// with ID 1, which is not the default texture with every renderer, so the
// binding restores this pair instead.
static Texture2D default_shapes_texture;
static Rectangle default_shapes_rec;

// raylib keeps the title pointer passed to InitWindow and SetWindowTitle,
// and creates the next window with it when InitWindow gets an empty title.
// The FFI frees its copy of a string argument after the call, so the shim
// passes a copy that it keeps until raylib holds another title.
static char *window_title;

const char *rkm_window_title_keep(const char *title) {
    size_t length = strlen(title);
    char *copy = malloc(length + 1);
    if (copy == NULL) {
        return NULL;
    }
    memcpy(copy, title, length + 1);
    // The previous copy can be freed at once: the caller passes the new one
    // to raylib right away, and raylib reads the title only when it creates
    // a window.
    char *previous = window_title;
    window_title = copy;
    free(previous);
    return copy;
}

int32_t rkm_InitWindow(int32_t width, int32_t height, const char *title) {
    RKM_REQUIRE_THREAD();
    if (IsWindowReady()) {
        return RKM_STATUS_WINDOW_ALREADY_OPEN;
    }
    if (width < 0 || height < 0) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    // raylib ignores an empty title and keeps the previous one.
    if (title[0] != '\0') {
        title = rkm_window_title_keep(title);
        if (title == NULL) {
            return RKM_STATUS_OUT_OF_MEMORY;
        }
    }
    InitWindow(width, height, title);
    if (!IsWindowReady()) {
        return RKM_STATUS_INIT_FAILED;
    }
    default_shapes_texture = GetShapesTexture();
    default_shapes_rec = GetShapesTextureRectangle();
    return RKM_STATUS_OK;
}

void rkm_shapes_texture_restore(void) {
    SetShapesTexture(default_shapes_texture, default_shapes_rec);
    rkm_shapes_texture_set(0);
}

// raylib 6.2 initializes the audio context again when the device is already
// open, losing the running device. It reports a failure only in its log.
int32_t rkm_InitAudioDevice(void) {
    RKM_REQUIRE_THREAD();
    if (IsAudioDeviceReady()) {
        return RKM_STATUS_AUDIO_ALREADY_OPEN;
    }
    InitAudioDevice();
    return IsAudioDeviceReady() ? RKM_STATUS_OK : RKM_STATUS_INIT_FAILED;
}

// Lists of strings cross the FFI as one byte buffer in which every string is
// followed by a NUL byte: the FFI has no array of strings, and the strings
// raylib returns cannot contain NUL. The buffer is allocated with MemAlloc and
// released by rkm_free_bytes; an empty list is an empty buffer.
static int32_t pack_strings(char **list, int count, uint8_t **result, size_t *result_length) {
    size_t length = 0;
    for (int i = 0; i < count; i++) {
        length += strlen(list[i]) + 1;
    }
    uint8_t *packed = MemAlloc((unsigned int)(length > 0 ? length : 1));
    if (packed == NULL) {
        return RKM_STATUS_OUT_OF_MEMORY;
    }
    size_t offset = 0;
    for (int i = 0; i < count; i++) {
        size_t size = strlen(list[i]) + 1;
        memcpy(packed + offset, list[i], size);
        offset += size;
    }
    *result = packed;
    *result_length = length;
    return RKM_STATUS_OK;
}

int32_t rkm_LoadDirectoryFiles(const char *dirPath, uint8_t **result, size_t *result_length) {
    RKM_REQUIRE_THREAD();
    if (strlen(dirPath) >= RKM_MAX_PATH) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    FilePathList list = LoadDirectoryFiles(dirPath);
    int32_t status = pack_strings(list.paths, (int)list.count, result, result_length);
    UnloadDirectoryFiles(list);
    return status;
}

int32_t rkm_LoadDirectoryFilesEx(const char *basePath, const char *filter, bool scanSubdirs, uint8_t **result, size_t *result_length) {
    RKM_REQUIRE_THREAD();
    if (strlen(basePath) >= RKM_MAX_PATH) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    FilePathList list = LoadDirectoryFilesEx(basePath, filter, scanSubdirs);
    int32_t status = pack_strings(list.paths, (int)list.count, result, result_length);
    UnloadDirectoryFiles(list);
    return status;
}

int32_t rkm_LoadDroppedFiles(uint8_t **result, size_t *result_length) {
    RKM_REQUIRE_WINDOW();
    FilePathList list = LoadDroppedFiles();
    int32_t status = pack_strings(list.paths, (int)list.count, result, result_length);
    UnloadDroppedFiles(list);
    return status;
}

int32_t rkm_LoadTextLines(const char *text, uint8_t **result, size_t *result_length) {
    RKM_REQUIRE_THREAD();
    int count = 0;
    char **lines = LoadTextLines(text, &count);
    if (lines == NULL) {
        return RKM_STATUS_OUT_OF_MEMORY;
    }
    int32_t status = pack_strings(lines, count, result, result_length);
    UnloadTextLines(lines, count);
    return status;
}

// raylib copies the text into a static buffer of MAX_TEXT_BUFFER_LENGTH
// (1024) bytes and drops the bytes past the first 1023, so longer texts are
// rejected. raylib returns at most 128
// parts; the last one ends at the 128th delimiter.
int32_t rkm_TextSplit(const char *text, uint8_t delimiter, uint8_t **result, size_t *result_length) {
    RKM_REQUIRE_THREAD();
    if (strlen(text) >= 1024) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    int count = 0;
    char **parts = TextSplit(text, (char)delimiter, &count);
    return pack_strings(parts, count, result, result_length);
}

// textList holds the strings in the packed form described above. raylib
// joins into a static buffer of 1024 bytes and skips a string unless the
// string and one delimiter fit after the text joined so far, also for the
// last string, which is not followed by a delimiter. A list is rejected
// unless the joined text and one more delimiter fit in 1023 bytes, so that no
// string is skipped.
int32_t rkm_TextJoin(const uint8_t *textList, size_t textList_length, const char *delimiter, char **result) {
    RKM_REQUIRE_THREAD();
    if (textList_length > RKM_MAX_ARRAY_LENGTH || (textList_length > 0 && textList[textList_length - 1] != '\0')) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    size_t count = 0;
    for (size_t i = 0; i < textList_length; i++) {
        if (textList[i] == '\0') {
            count++;
        }
    }
    size_t delimiterLength = strlen(delimiter);
    size_t joined = textList_length - count;
    if (count > 1) {
        joined += delimiterLength * (count - 1);
    }
    if (delimiterLength >= 1024 || joined + delimiterLength >= 1024) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    char **list = MemAlloc((unsigned int)((count > 0 ? count : 1) * sizeof(char *)));
    if (list == NULL) {
        return RKM_STATUS_OUT_OF_MEMORY;
    }
    size_t index = 0;
    for (size_t offset = 0; offset < textList_length; offset += strlen((const char *)textList + offset) + 1) {
        list[index++] = (char *)textList + offset;
    }
    *result = TextJoin(list, (int)count, delimiter);
    MemFree(list);
    return RKM_STATUS_OK;
}

// TextCopy writes into a buffer the caller provides and does not know its
// size. The shim allocates one that holds the text and its terminator.
int32_t rkm_TextCopy(const char *text, char **result) {
    RKM_REQUIRE_THREAD();
    size_t length = strlen(text);
    if (length > RKM_MAX_ARRAY_LENGTH) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    char *copy = MemAlloc((unsigned int)length + 1);
    if (copy == NULL) {
        return RKM_STATUS_OUT_OF_MEMORY;
    }
    TextCopy(copy, text);
    *result = copy;
    return RKM_STATUS_OK;
}

// TextAppend writes append at *position in a buffer the caller provides and
// advances the position. The shim allocates a buffer that holds both texts
// and the terminator, copies text into it, and appends at its end.
int32_t rkm_TextAppend(const char *text, const char *append, char **result) {
    RKM_REQUIRE_THREAD();
    size_t textLength = strlen(text);
    size_t appendLength = strlen(append);
    if (textLength > RKM_MAX_ARRAY_LENGTH || appendLength > RKM_MAX_ARRAY_LENGTH - textLength) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    char *buffer = MemAlloc((unsigned int)(textLength + appendLength) + 1);
    if (buffer == NULL) {
        return RKM_STATUS_OUT_OF_MEMORY;
    }
    memcpy(buffer, text, textLength + 1);
    int position = (int)textLength;
    TextAppend(buffer, append, &position);
    *result = buffer;
    return RKM_STATUS_OK;
}

// GetCodepoint and GetCodepointNext return the codepoint and write its size
// in bytes. The shim returns both in one value: the codepoint in the low 32
// bits and the size in the high 32 bits.
int32_t rkm_GetCodepoint(const char *text, uint64_t *result) {
    RKM_REQUIRE_THREAD();
    int size = 0;
    int codepoint = GetCodepoint(text, &size);
    *result = (uint64_t)(uint32_t)codepoint | ((uint64_t)(uint32_t)size << 32);
    return RKM_STATUS_OK;
}

int32_t rkm_GetCodepointNext(const char *text, uint64_t *result) {
    RKM_REQUIRE_THREAD();
    int size = 0;
    int codepoint = GetCodepointNext(text, &size);
    *result = (uint64_t)(uint32_t)codepoint | ((uint64_t)(uint32_t)size << 32);
    return RKM_STATUS_OK;
}

// raylib moves back from the given position until it finds a byte that is not
// a UTF-8 continuation byte, without a lower bound. The shim passes a position
// inside the text and requires such a byte before it.
int32_t rkm_GetCodepointPrevious(const char *text, int32_t index, uint64_t *result) {
    RKM_REQUIRE_THREAD();
    size_t length = strlen(text);
    if (index < 1 || (size_t)index > length) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    bool lead = false;
    for (int32_t i = index - 1; i >= 0 && !lead; i--) {
        lead = ((unsigned char)text[i] & 0xc0) != 0x80;
    }
    if (!lead) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    int size = 0;
    int codepoint = GetCodepointPrevious(text + index, &size);
    *result = (uint64_t)(uint32_t)codepoint | ((uint64_t)(uint32_t)size << 32);
    return RKM_STATUS_OK;
}

// The UTF-8 encoding of codepoint 0 is one NUL byte, which a C string cannot
// carry, so the shim copies the number of bytes CodepointToUTF8 reports.
int32_t rkm_CodepointToUTF8(int32_t codepoint, uint8_t **result, size_t *result_length) {
    RKM_REQUIRE_THREAD();
    int size = 0;
    const char *utf8 = CodepointToUTF8(codepoint, &size);
    uint8_t *copy = MemAlloc(size > 0 ? (unsigned int)size : 1);
    if (copy == NULL) {
        return RKM_STATUS_OUT_OF_MEMORY;
    }
    memcpy(copy, utf8, size > 0 ? (size_t)size : 0);
    *result = copy;
    *result_length = size > 0 ? (size_t)size : 0;
    return RKM_STATUS_OK;
}

// LoadImageAnim and LoadImageAnimFromMemory return the frames of a GIF one
// after another in the image data, but set the image height to that of one
// frame. The shim sets the height to cover every frame, so the binding's
// image is the frames stacked vertically, and returns the image handle and
// the frame count as a two-element array.
static int32_t store_image_anim(Image image, int frames, uint64_t **result, size_t *result_length) {
    if (frames < 1 || !IsImageValid(image)) {
        UnloadImage(image);
        return RKM_STATUS_LOAD_FAILED;
    }
    int64_t height = (int64_t)image.height * frames;
    if (height > INT32_MAX || !rkm_image_size_ok(image.width, (int)height) ||
        !rkm_pixel_bytes_ok(image.width, (int)height, image.format)) {
        UnloadImage(image);
        return RKM_STATUS_LOAD_FAILED;
    }
    image.height = (int)height;
    uint64_t *values = MemAlloc(2 * sizeof(uint64_t));
    if (values == NULL) {
        UnloadImage(image);
        return RKM_STATUS_OUT_OF_MEMORY;
    }
    int32_t status = rkm_image_store(image, &values[0]);
    if (status != RKM_STATUS_OK) {
        UnloadImage(image);
        MemFree(values);
        return status;
    }
    values[1] = (uint64_t)frames;
    *result = values;
    *result_length = 2;
    return RKM_STATUS_OK;
}

int32_t rkm_LoadImageAnim(const char *fileName, uint64_t **result, size_t *result_length) {
    RKM_REQUIRE_THREAD();
    if (strlen(fileName) >= RKM_MAX_PATH) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    int frames = 0;
    Image image = LoadImageAnim(fileName, &frames);
    return store_image_anim(image, frames, result, result_length);
}

int32_t rkm_LoadImageAnimFromMemory(const char *fileType, const uint8_t *fileData, size_t fileData_length, uint64_t **result, size_t *result_length) {
    RKM_REQUIRE_THREAD();
    if (fileData_length > RKM_MAX_ARRAY_LENGTH) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    int frames = 0;
    Image image = LoadImageAnimFromMemory(fileType, fileData, (int)fileData_length, &frames);
    return store_image_anim(image, frames, result, result_length);
}

// raylib's UpdateAudioStream reads frameCount frames of the stream's format
// through a void pointer. The shim takes an array of the stream's sample
// type, interleaved by channel, and passes its length in frames.
static int32_t update_audio_stream(uint64_t stream, const void *data, size_t length, unsigned int sampleSize) {
    RKM_REQUIRE_AUDIO();
    AudioStream *ref = rkm_audio_stream_find(stream);
    if (ref == NULL) {
        return RKM_STATUS_INVALID_RESOURCE;
    }
    if (ref->sampleSize != sampleSize || length > RKM_MAX_ARRAY_LENGTH || length % ref->channels != 0) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    UpdateAudioStream(*ref, data, (int)(length / ref->channels));
    return RKM_STATUS_OK;
}

int32_t rkm_UpdateAudioStreamFloat(uint64_t stream, const float *data, size_t data_length) {
    return update_audio_stream(stream, data, data_length, 32);
}

int32_t rkm_UpdateAudioStreamInt16(uint64_t stream, const int16_t *data, size_t data_length) {
    return update_audio_stream(stream, data, data_length, 16);
}

int32_t rkm_UpdateAudioStreamUint8(uint64_t stream, const uint8_t *data, size_t data_length) {
    return update_audio_stream(stream, data, data_length, 8);
}

// raylib's UpdateSound copies frameCount frames into the sound's buffer
// without checking its length. Sounds hold 32-bit float samples in the
// device's channel layout (stereo), so the shim takes float samples and
// accepts at most the sound's frame count.
int32_t rkm_UpdateSound(uint64_t sound, const float *data, size_t data_length) {
    RKM_REQUIRE_AUDIO();
    Sound *ref = rkm_sound_find(sound);
    if (ref == NULL) {
        return RKM_STATUS_INVALID_RESOURCE;
    }
    unsigned int channels = ref->stream.channels;
    if (ref->stream.sampleSize != 32 || channels == 0 || data_length % channels != 0 ||
        data_length / channels > ref->frameCount) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    UpdateSound(*ref, data, (int)(data_length / channels));
    return RKM_STATUS_OK;
}

// raylib's UpdateTexture and UpdateTextureRec read the pixels of the updated
// area in the texture's format without knowing the length of the data, and
// UpdateTextureRec truncates the rectangle to int without checking that it
// lies within the texture. The shim requires a whole-pixel rectangle inside
// the texture, an uncompressed format (raylib updates only those), and
// exactly the bytes of the area.
static int32_t update_texture(Texture texture, Rectangle rec, const uint8_t *pixels, size_t pixels_length) {
    RKM_REQUIRE_WINDOW();
    if (!isfinite(rec.x) || !isfinite(rec.y) || !isfinite(rec.width) || !isfinite(rec.height) ||
        floorf(rec.x) != rec.x || floorf(rec.y) != rec.y ||
        floorf(rec.width) != rec.width || floorf(rec.height) != rec.height ||
        rec.x < 0 || rec.y < 0 || rec.width < 1 || rec.height < 1) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    if (!rkm_texture_is_live(texture)) {
        return RKM_STATUS_INVALID_RESOURCE;
    }
    if (texture.format < PIXELFORMAT_UNCOMPRESSED_GRAYSCALE || texture.format >= PIXELFORMAT_COMPRESSED_DXT1_RGB ||
        (double)rec.x + rec.width > texture.width || (double)rec.y + rec.height > texture.height) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    int width = (int)rec.width;
    int height = (int)rec.height;
    if (!rkm_pixel_bytes_ok(width, height, texture.format) ||
        pixels_length != (size_t)GetPixelDataSize(width, height, texture.format)) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    UpdateTextureRec(texture, rec, pixels);
    return RKM_STATUS_OK;
}

int32_t rkm_UpdateTexture(Texture texture, const uint8_t *pixels, size_t pixels_length) {
    Rectangle whole = { 0, 0, (float)texture.width, (float)texture.height };
    return update_texture(texture, whole, pixels, pixels_length);
}

int32_t rkm_UpdateTextureRec(Texture texture, Rectangle rec, const uint8_t *pixels, size_t pixels_length) {
    return update_texture(texture, rec, pixels, pixels_length);
}

// raylib's GetPixelColor and SetPixelColor read and write one pixel through
// a void pointer, in as many bytes as the format takes, and read the 16- and
// 32-bit formats as aligned values. The shim requires the bytes of exactly
// one pixel and copies them through an aligned buffer. GetPixelColor converts
// the components of the floating-point formats with value*255 to unsigned
// char, which is undefined outside [0, 256), so the shim requires components
// from 0 to 1 (half-precision bit patterns up to 0x3c00). SetPixelColor writes
// only the 8-bit and packed 16-bit formats, so the shim rejects the others
// instead of returning bytes that were never written.
typedef union {
    uint8_t bytes[16];
    float alignment;
} pixel_buffer;

int32_t rkm_GetPixelColor(const uint8_t *src, size_t src_length, int32_t format, Color *result) {
    RKM_REQUIRE_THREAD();
    if (format < PIXELFORMAT_UNCOMPRESSED_GRAYSCALE || format > PIXELFORMAT_UNCOMPRESSED_R16G16B16A16 ||
        src_length != (size_t)GetPixelDataSize(1, 1, format)) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    pixel_buffer pixel = { 0 };
    memcpy(pixel.bytes, src, src_length);
    if (format >= PIXELFORMAT_UNCOMPRESSED_R32 && format <= PIXELFORMAT_UNCOMPRESSED_R32G32B32A32) {
        float components[4];
        memcpy(components, pixel.bytes, src_length);
        for (size_t i = 0; i < src_length / sizeof(float); i++) {
            if (!(components[i] >= 0.0f && components[i] <= 1.0f)) {
                return RKM_STATUS_INVALID_ARGUMENT;
            }
        }
    } else if (format >= PIXELFORMAT_UNCOMPRESSED_R16) {
        uint16_t components[4];
        memcpy(components, pixel.bytes, src_length);
        for (size_t i = 0; i < src_length / sizeof(uint16_t); i++) {
            if (components[i] > 0x3c00) {
                return RKM_STATUS_INVALID_ARGUMENT;
            }
        }
    }
    *result = GetPixelColor(pixel.bytes, format);
    return RKM_STATUS_OK;
}

int32_t rkm_SetPixelColor(Color color, int32_t format, uint8_t **result, size_t *result_length) {
    RKM_REQUIRE_THREAD();
    if (format < PIXELFORMAT_UNCOMPRESSED_GRAYSCALE || format > PIXELFORMAT_UNCOMPRESSED_R8G8B8A8) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    size_t size = (size_t)GetPixelDataSize(1, 1, format);
    pixel_buffer pixel = { 0 };
    SetPixelColor(pixel.bytes, color, format);
    uint8_t *copy = MemAlloc((unsigned int)size);
    if (copy == NULL) {
        return RKM_STATUS_OUT_OF_MEMORY;
    }
    memcpy(copy, pixel.bytes, size);
    *result = copy;
    *result_length = size;
    return RKM_STATUS_OK;
}

// Returns the size in bytes of a mesh's vertex buffer as UploadMesh creates
// it, or -1 when the mesh has no such buffer.
static int64_t mesh_buffer_size(const Mesh *mesh, int index) {
    int64_t vertices = mesh->vertexCount;
    switch (index) {
        case RL_DEFAULT_SHADER_ATTRIB_LOCATION_POSITION: return mesh->vertices != NULL ? vertices * 3 * 4 : -1;
        case RL_DEFAULT_SHADER_ATTRIB_LOCATION_TEXCOORD: return mesh->texcoords != NULL ? vertices * 2 * 4 : -1;
        case RL_DEFAULT_SHADER_ATTRIB_LOCATION_NORMAL: return mesh->normals != NULL ? vertices * 3 * 4 : -1;
        case RL_DEFAULT_SHADER_ATTRIB_LOCATION_COLOR: return mesh->colors != NULL ? vertices * 4 : -1;
        case RL_DEFAULT_SHADER_ATTRIB_LOCATION_TANGENT: return mesh->tangents != NULL ? vertices * 4 * 4 : -1;
        case RL_DEFAULT_SHADER_ATTRIB_LOCATION_TEXCOORD2: return mesh->texcoords2 != NULL ? vertices * 2 * 4 : -1;
        case RL_DEFAULT_SHADER_ATTRIB_LOCATION_INDICES:
            return mesh->indices != NULL ? (int64_t)mesh->triangleCount * 3 * 2 : -1;
        // raylib's config.h disables GPU skinning unless the build defines it.
#if defined(SUPPORT_GPU_SKINNING) && SUPPORT_GPU_SKINNING
        case RL_DEFAULT_SHADER_ATTRIB_LOCATION_BONEINDICES: return mesh->boneIndices != NULL ? vertices * 4 : -1;
        case RL_DEFAULT_SHADER_ATTRIB_LOCATION_BONEWEIGHTS: return mesh->boneWeights != NULL ? vertices * 4 * 4 : -1;
#endif
        default: return -1;
    }
}

// raylib's UpdateMeshBuffer indexes the mesh's array of vertex buffer IDs
// without checking the index, and passes the data and its offset to the GPU
// without comparing them with the buffer. The shim requires a buffer that the
// mesh has, and data that fits in it at the offset. Only the GPU buffer
// changes; the mesh's vertex arrays keep their values.
int32_t rkm_UpdateMeshBuffer(uint64_t mesh, int32_t index, const uint8_t *data, size_t data_length, int32_t offset) {
    RKM_REQUIRE_WINDOW();
    Mesh *ref = rkm_mesh_find(mesh);
    if (ref == NULL) {
        return RKM_STATUS_INVALID_RESOURCE;
    }
    if (ref->vboId == NULL || index < 0) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    int64_t size = mesh_buffer_size(ref, index);
    if (size < 0 || offset < 0 || data_length == 0 || data_length > (uint64_t)INT32_MAX ||
        (int64_t)offset + (int64_t)data_length > size) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    UpdateMeshBuffer(*ref, index, data, (int)data_length, offset);
    return RKM_STATUS_OK;
}

// raylib's LoadMaterials returns an array of materials and writes their count
// through a pointer. The shim stores each material in the handle table and
// returns the handles. A file without materials is a load failure.
int32_t rkm_LoadMaterials(const char *fileName, uint64_t **result, size_t *result_length) {
    RKM_REQUIRE_WINDOW();
    if (strlen(fileName) >= RKM_MAX_PATH) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    int count = 0;
    Material *materials = LoadMaterials(fileName, &count);
    if (materials == NULL || count <= 0) {
        MemFree(materials);
        return RKM_STATUS_LOAD_FAILED;
    }
    uint64_t *handles = MemAlloc((unsigned int)count * sizeof(uint64_t));
    int stored = 0;
    int32_t status = handles == NULL ? RKM_STATUS_OUT_OF_MEMORY : RKM_STATUS_OK;
    while (status == RKM_STATUS_OK && stored < count) {
        status = rkm_material_store(materials[stored], &handles[stored]);
        if (status == RKM_STATUS_OK) {
            stored++;
        }
    }
    if (status != RKM_STATUS_OK) {
        for (int i = 0; i < stored; i++) {
            rkm_material_remove(handles[i]);
        }
        for (int i = 0; i < count; i++) {
            UnloadMaterial(materials[i]);
        }
        MemFree(handles);
        MemFree(materials);
        return status;
    }
    MemFree(materials);
    *result = handles;
    *result_length = (size_t)count;
    return RKM_STATUS_OK;
}

// raylib's LoadModelAnimations returns an array of animations and writes their
// count through a pointer; UnloadModelAnimations frees them all at once. The
// shim stores each animation in the handle table, so that each one is
// released on its own, and frees the array. A file without animations, or
// with an animation that has no keyframes, is a load failure.
int32_t rkm_LoadModelAnimations(const char *fileName, uint64_t **result, size_t *result_length) {
    RKM_REQUIRE_THREAD();
    if (strlen(fileName) >= RKM_MAX_PATH) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    int count = 0;
    ModelAnimation *animations = LoadModelAnimations(fileName, &count);
    if (animations == NULL || count <= 0) {
        MemFree(animations);
        return RKM_STATUS_LOAD_FAILED;
    }
    int32_t status = RKM_STATUS_OK;
    for (int i = 0; i < count; i++) {
        if (!rkm_model_animation_ok(animations[i])) {
            status = RKM_STATUS_LOAD_FAILED;
        }
    }
    uint64_t *handles = NULL;
    if (status == RKM_STATUS_OK) {
        handles = MemAlloc((unsigned int)count * sizeof(uint64_t));
        if (handles == NULL) {
            status = RKM_STATUS_OUT_OF_MEMORY;
        }
    }
    int stored = 0;
    while (status == RKM_STATUS_OK && stored < count) {
        status = rkm_model_animation_store(animations[stored], &handles[stored]);
        if (status == RKM_STATUS_OK) {
            stored++;
        }
    }
    if (status != RKM_STATUS_OK) {
        for (int i = 0; i < stored; i++) {
            rkm_model_animation_remove(handles[i]);
        }
        UnloadModelAnimations(animations, count);
        MemFree(handles);
        return status;
    }
    MemFree(animations);
    *result = handles;
    *result_length = (size_t)count;
    return RKM_STATUS_OK;
}

int32_t rkm_UnloadModelAnimations(uint64_t animation) {
    RKM_REQUIRE_THREAD();
    ModelAnimation *ref = rkm_model_animation_find(animation);
    if (ref == NULL) {
        return RKM_STATUS_INVALID_RESOURCE;
    }
    ModelAnimation value = *ref;
    rkm_model_animation_remove(animation);
    rkm_unload_model_animation(value);
    return RKM_STATUS_OK;
}

// Returns the animation's name. raylib stores it in a 32-byte array that the
// loaders fill without guaranteeing a terminating NUL.
int32_t rkm_GetModelAnimationName(uint64_t animation, char **result) {
    RKM_REQUIRE_THREAD();
    static char name[sizeof(((ModelAnimation *)0)->name) + 1];
    ModelAnimation *ref = rkm_model_animation_find(animation);
    if (ref == NULL) {
        return RKM_STATUS_INVALID_RESOURCE;
    }
    memcpy(name, ref->name, sizeof(ref->name));
    name[sizeof(ref->name)] = '\0';
    *result = name;
    return RKM_STATUS_OK;
}

// raylib keeps the pointer passed to SetAutomationEventList and writes
// recorded events through it in EndDrawing. The stored lists move when the
// handle table grows, so raylib gets a pointer to this copy instead, which
// shares the event array with the stored list. EndDrawing calls
// rkm_automation_sync to copy the event count back.
static AutomationEventList recording_list;
static uint64_t recording_handle;

void rkm_automation_sync(void) {
    if (recording_handle == 0) {
        return;
    }
    AutomationEventList *ref = rkm_automation_event_list_find(recording_handle);
    if (ref != NULL && ref->events == recording_list.events) {
        ref->count = recording_list.count;
    }
}

bool rkm_automation_list_active(void) {
    return recording_handle != 0;
}

// Unloading the recording target first stops recording and clears raylib's
// pointer to it.
void rkm_unload_automation_list(AutomationEventList list) {
    if (recording_handle != 0 && list.events == recording_list.events) {
        StopAutomationEventRecording();
        SetAutomationEventList(NULL);
        recording_handle = 0;
        recording_list = (AutomationEventList){ 0 };
    }
    UnloadAutomationEventList(list);
}

int32_t rkm_SetAutomationEventList(uint64_t list) {
    RKM_REQUIRE_THREAD();
    AutomationEventList *ref = rkm_automation_event_list_find(list);
    if (ref == NULL) {
        return RKM_STATUS_INVALID_RESOURCE;
    }
    rkm_automation_sync();
    recording_list = *ref;
    recording_handle = list;
    SetAutomationEventList(&recording_list);
    return RKM_STATUS_OK;
}

// Parses one integer of an event line, advancing past it.
static bool parse_event_int(const char **cursor, long min, long max, long *value) {
    char *end = NULL;
    errno = 0;
    long parsed = strtol(*cursor, &end, 10);
    if (end == *cursor || errno != 0 || parsed < min || parsed > max) {
        return false;
    }
    *cursor = end;
    *value = parsed;
    return true;
}

// raylib's LoadAutomationEventList skips events beyond the list's capacity
// and reads malformed event lines without reporting a failure. The shim reads the same text format: lines "e <frame>
// <type> <param0> <param1> <param2> <param3> ..." are events, and the rest of
// such a line and all other lines are ignored. A file with more events than
// the list holds, an unknown event type or a malformed event line is a load
// failure. An empty file name gives an empty list.
int32_t rkm_LoadAutomationEventList(const char *fileName, uint64_t *result) {
    RKM_REQUIRE_THREAD();
    if (strlen(fileName) >= RKM_MAX_PATH) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    AutomationEventList list = LoadAutomationEventList(NULL);
    if (list.events == NULL) {
        return RKM_STATUS_OUT_OF_MEMORY;
    }
    if (fileName[0] != '\0') {
        // LoadFileText returns NULL for an empty file as well as a missing one.
        char *text = LoadFileText(fileName);
        bool parsed = text != NULL || (FileExists(fileName) && GetFileLength(fileName) == 0);
        for (const char *line = text; parsed && line != NULL && *line != '\0';) {
            if (line[0] == 'e' && (line[1] == ' ' || line[1] == '\t')) {
                const char *cursor = line + 1;
                long values[6] = { 0 };
                parsed = list.count < list.capacity &&
                    parse_event_int(&cursor, 0, INT32_MAX, &values[0]) &&
                    parse_event_int(&cursor, 0, RKM_ACTION_SETTARGETFPS, &values[1]);
                for (int i = 2; parsed && i < 6; i++) {
                    parsed = parse_event_int(&cursor, INT32_MIN, INT32_MAX, &values[i]);
                }
                if (parsed) {
                    AutomationEvent *event = &list.events[list.count++];
                    event->frame = (unsigned int)values[0];
                    event->type = (unsigned int)values[1];
                    for (int i = 0; i < 4; i++) {
                        event->params[i] = (int)values[i + 2];
                    }
                }
            }
            line = strchr(line, '\n');
            if (line != NULL) {
                line++;
            }
        }
        UnloadFileText(text);
        if (!parsed) {
            UnloadAutomationEventList(list);
            return RKM_STATUS_LOAD_FAILED;
        }
    }
    int32_t status = rkm_automation_event_list_store(list, result);
    if (status != RKM_STATUS_OK) {
        UnloadAutomationEventList(list);
    }
    return status;
}

// Returns the events of a list as six values each: frame, type and the four
// parameters.
int32_t rkm_GetAutomationEvents(uint64_t list, int32_t **result, size_t *result_length) {
    RKM_REQUIRE_THREAD();
    AutomationEventList *ref = rkm_automation_event_list_find(list);
    if (ref == NULL) {
        return RKM_STATUS_INVALID_RESOURCE;
    }
    size_t length = (size_t)ref->count * 6;
    int32_t *values = MemAlloc((unsigned int)(length > 0 ? length : 1) * sizeof(int32_t));
    if (values == NULL) {
        return RKM_STATUS_OUT_OF_MEMORY;
    }
    for (unsigned int i = 0; i < ref->count; i++) {
        const AutomationEvent *event = &ref->events[i];
        values[i * 6] = (int32_t)event->frame;
        values[i * 6 + 1] = (int32_t)event->type;
        for (int j = 0; j < 4; j++) {
            values[i * 6 + 2 + j] = event->params[j];
        }
    }
    *result = values;
    *result_length = length;
    return RKM_STATUS_OK;
}

// raylib's PlayAutomationEvent indexes its input state arrays with the event
// parameters without checking them. The shim checks the key, button, touch
// point, gamepad and axis numbers against the sizes of those arrays in
// rcore.c, and rejects unknown event types.
static bool event_params_ok(int32_t type, const int32_t *params) {
    switch (type) {
        case RKM_INPUT_KEY_UP:
        case RKM_INPUT_KEY_DOWN:
        case RKM_INPUT_KEY_PRESSED:
        case RKM_INPUT_KEY_RELEASED:
            return params[0] >= 0 && params[0] < 512;
        case RKM_INPUT_MOUSE_BUTTON_UP:
        case RKM_INPUT_MOUSE_BUTTON_DOWN:
        case RKM_INPUT_TOUCH_UP:
        case RKM_INPUT_TOUCH_DOWN:
        case RKM_INPUT_TOUCH_POSITION:
            return params[0] >= 0 && params[0] < 8;
        case RKM_INPUT_GAMEPAD_CONNECT:
        case RKM_INPUT_GAMEPAD_DISCONNECT:
            return params[0] >= 0 && params[0] < 4;
        case RKM_INPUT_GAMEPAD_BUTTON_UP:
        case RKM_INPUT_GAMEPAD_BUTTON_DOWN:
            return params[0] >= 0 && params[0] < 4 && params[1] >= 0 && params[1] < 32;
        case RKM_INPUT_GAMEPAD_AXIS_MOTION:
            return params[0] >= 0 && params[0] < 4 && params[1] >= 0 && params[1] < 8;
        default:
            return type >= RKM_EVENT_NONE && type <= RKM_ACTION_SETTARGETFPS;
    }
}

int32_t rkm_PlayAutomationEvent(int32_t frame, int32_t eventType, int32_t param0, int32_t param1, int32_t param2, int32_t param3) {
    RKM_REQUIRE_WINDOW();
    int32_t params[4] = { param0, param1, param2, param3 };
    if (frame < 0 || !event_params_ok(eventType, params)) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    AutomationEvent event = { .frame = (unsigned int)frame, .type = (unsigned int)eventType };
    memcpy(event.params, params, sizeof(params));
    PlayAutomationEvent(event);
    return RKM_STATUS_OK;
}

// VrDeviceInfo and VrStereoConfig hold fixed-size float arrays, which FFI
// structs cannot express. They cross the FFI as float arrays: the device's
// float fields in declaration order, and the stereo config in its C memory
// order (76 floats). LoadVrStereoConfig divides by the vertical resolution,
// the screen size and the lens distortion scale; the shim requires positive
// resolutions and screen sizes, finite values, and a finite result.
#define RKM_VR_DEVICE_FLOATS 13
#define RKM_VR_CONFIG_FLOATS (sizeof(VrStereoConfig) / sizeof(float))
_Static_assert(sizeof(VrStereoConfig) == 76 * sizeof(float), "VrStereoConfig holds only floats");

static bool finite_floats(const float *values, size_t count) {
    for (size_t i = 0; i < count; i++) {
        if (!isfinite(values[i])) {
            return false;
        }
    }
    return true;
}

int32_t rkm_LoadVrStereoConfig(int32_t hResolution, int32_t vResolution, const float *values, size_t values_length, float **result, size_t *result_length) {
    RKM_REQUIRE_WINDOW();
    if (hResolution <= 0 || vResolution <= 0 || values_length != RKM_VR_DEVICE_FLOATS ||
        !finite_floats(values, values_length) || !(values[0] > 0.0f) || !(values[1] > 0.0f)) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    VrDeviceInfo device = {
        .hResolution = hResolution,
        .vResolution = vResolution,
        .hScreenSize = values[0],
        .vScreenSize = values[1],
        .eyeToScreenDistance = values[2],
        .lensSeparationDistance = values[3],
        .interpupillaryDistance = values[4],
    };
    memcpy(device.lensDistortionValues, values + 5, sizeof(device.lensDistortionValues));
    memcpy(device.chromaAbCorrection, values + 9, sizeof(device.chromaAbCorrection));
    VrStereoConfig config = LoadVrStereoConfig(device);
    float *floats = MemAlloc(sizeof(config));
    if (floats == NULL) {
        return RKM_STATUS_OUT_OF_MEMORY;
    }
    memcpy(floats, &config, sizeof(config));
    if (!finite_floats(floats, RKM_VR_CONFIG_FLOATS)) {
        MemFree(floats);
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    *result = floats;
    *result_length = RKM_VR_CONFIG_FLOATS;
    return RKM_STATUS_OK;
}

static bool vr_config_from(const float *values, size_t values_length, VrStereoConfig *config) {
    if (values_length != RKM_VR_CONFIG_FLOATS || !finite_floats(values, values_length)) {
        return false;
    }
    memcpy(config, values, sizeof(*config));
    return true;
}

int32_t rkm_BeginVrStereoMode(const float *values, size_t values_length) {
    RKM_REQUIRE_WINDOW();
    VrStereoConfig config;
    if (!vr_config_from(values, values_length, &config)) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    BeginVrStereoMode(config);
    return RKM_STATUS_OK;
}

int32_t rkm_UnloadVrStereoConfig(const float *values, size_t values_length) {
    RKM_REQUIRE_THREAD();
    VrStereoConfig config;
    if (!vr_config_from(values, values_length, &config)) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    UnloadVrStereoConfig(config);
    return RKM_STATUS_OK;
}

// raylib's GenTextureMipmaps sets the mipmap count of the texture in place.
// The binding identifies textures by their whole value, so the shim updates
// the registered value and returns the updated texture. Only textures owned
// by the binding are accepted: the color texture of a render texture is
// registered with the render texture, and raylib owns the shapes texture.
int32_t rkm_GenTextureMipmaps(Texture texture, Texture *result) {
    RKM_REQUIRE_WINDOW();
    if (!rkm_texture_is_owned(texture)) {
        return RKM_STATUS_INVALID_RESOURCE;
    }
    Texture updated = texture;
    GenTextureMipmaps(&updated);
    int32_t status = rkm_replace_texture(texture, updated);
    if (status != RKM_STATUS_OK) {
        return status;
    }
    *result = updated;
    return RKM_STATUS_OK;
}

static bool finite_vector3(Vector3 value) {
    return isfinite(value.x) && isfinite(value.y) && isfinite(value.z);
}

static bool finite_camera(Camera3D camera) {
    return finite_vector3(camera.position) && finite_vector3(camera.target) &&
        finite_vector3(camera.up) && isfinite(camera.fovy);
}

// raylib's UpdateCamera and UpdateCameraPro change the camera in place. The
// shim takes the camera by value and returns the updated copy.
int32_t rkm_UpdateCamera(Camera3D camera, int32_t mode, Camera3D *result) {
    RKM_REQUIRE_WINDOW();
    if (!finite_camera(camera) || mode < CAMERA_CUSTOM || mode > CAMERA_THIRD_PERSON) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    UpdateCamera(&camera, mode);
    *result = camera;
    return RKM_STATUS_OK;
}

int32_t rkm_UpdateCameraPro(Camera3D camera, Vector3 movement, Vector3 rotation, float zoom, Camera3D *result) {
    RKM_REQUIRE_THREAD();
    if (!finite_camera(camera) || !finite_vector3(movement) || !finite_vector3(rotation) || !isfinite(zoom)) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    UpdateCameraPro(&camera, movement, rotation, zoom);
    *result = camera;
    return RKM_STATUS_OK;
}

// raylib's CheckCollisionLines writes the collision point through a pointer
// only when the lines collide. The shim returns both results in one value:
// x and y are the point, and z is 1 when the lines collide and 0 otherwise.
int32_t rkm_CheckCollisionLines(Vector2 startPos1, Vector2 endPos1, Vector2 startPos2, Vector2 endPos2, Vector3 *result) {
    RKM_REQUIRE_THREAD();
    Vector2 ends[] = { startPos1, endPos1, startPos2, endPos2 };
    for (size_t i = 0; i < sizeof(ends) / sizeof(ends[0]); i++) {
        if (!isfinite(ends[i].x) || !isfinite(ends[i].y)) {
            return RKM_STATUS_INVALID_ARGUMENT;
        }
    }
    Vector2 point = { 0, 0 };
    bool hit = CheckCollisionLines(startPos1, endPos1, startPos2, endPos2, &point);
    *result = (Vector3){ point.x, point.y, hit ? 1.0f : 0.0f };
    return RKM_STATUS_OK;
}

// Element types of the arrays accepted by the SetShaderValue functions.
enum {
    RKM_UNIFORM_FLOAT,
    RKM_UNIFORM_INT,
    RKM_UNIFORM_UINT,
};

// Returns the number of components of a uniform type whose values have the
// given element type, or 0 when the type takes other values.
static int uniform_components(int32_t uniformType, int element) {
    switch (uniformType) {
        case SHADER_UNIFORM_FLOAT: return element == RKM_UNIFORM_FLOAT ? 1 : 0;
        case SHADER_UNIFORM_VEC2: return element == RKM_UNIFORM_FLOAT ? 2 : 0;
        case SHADER_UNIFORM_VEC3: return element == RKM_UNIFORM_FLOAT ? 3 : 0;
        case SHADER_UNIFORM_VEC4: return element == RKM_UNIFORM_FLOAT ? 4 : 0;
        case SHADER_UNIFORM_INT: return element == RKM_UNIFORM_INT ? 1 : 0;
        case SHADER_UNIFORM_IVEC2: return element == RKM_UNIFORM_INT ? 2 : 0;
        case SHADER_UNIFORM_IVEC3: return element == RKM_UNIFORM_INT ? 3 : 0;
        case SHADER_UNIFORM_IVEC4: return element == RKM_UNIFORM_INT ? 4 : 0;
        case SHADER_UNIFORM_SAMPLER2D: return element == RKM_UNIFORM_INT ? 1 : 0;
        case SHADER_UNIFORM_UINT: return element == RKM_UNIFORM_UINT ? 1 : 0;
        case SHADER_UNIFORM_UIVEC2: return element == RKM_UNIFORM_UINT ? 2 : 0;
        case SHADER_UNIFORM_UIVEC3: return element == RKM_UNIFORM_UINT ? 3 : 0;
        case SHADER_UNIFORM_UIVEC4: return element == RKM_UNIFORM_UINT ? 4 : 0;
        default: return 0;
    }
}

// raylib's SetShaderValue and SetShaderValueV read count values of the
// uniform type through a void pointer. The shim takes a typed array and
// requires it to hold exactly that many components, so raylib never reads
// past it. SetShaderValueV uses only the shader's program ID.
static int32_t set_shader_values(uint64_t shader, int32_t locIndex, const void *values, size_t length, int32_t uniformType, int32_t count, int element) {
    RKM_REQUIRE_WINDOW();
    uint32_t id = 0;
    int32_t status = rkm_GetShaderId(shader, &id);
    if (status != RKM_STATUS_OK) {
        return status;
    }
    int components = uniform_components(uniformType, element);
    if (components == 0 || count <= 0 || length > RKM_MAX_ARRAY_LENGTH ||
        length != (size_t)components * (size_t)count) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    Shader value = { .id = id, .locs = NULL };
    SetShaderValueV(value, locIndex, values, uniformType, count);
    return RKM_STATUS_OK;
}

int32_t rkm_SetShaderValueFloat(uint64_t shader, int32_t locIndex, const float *values, size_t values_length, int32_t uniformType, int32_t count) {
    return set_shader_values(shader, locIndex, values, values_length, uniformType, count, RKM_UNIFORM_FLOAT);
}

int32_t rkm_SetShaderValueInt(uint64_t shader, int32_t locIndex, const int32_t *values, size_t values_length, int32_t uniformType, int32_t count) {
    return set_shader_values(shader, locIndex, values, values_length, uniformType, count, RKM_UNIFORM_INT);
}

int32_t rkm_SetShaderValueUint(uint64_t shader, int32_t locIndex, const uint32_t *values, size_t values_length, int32_t uniformType, int32_t count) {
    return set_shader_values(shader, locIndex, values, values_length, uniformType, count, RKM_UNIFORM_UINT);
}

// Glyphs cross the FFI as five 64-bit values each: the image handle (0 when
// the glyph has no pixels), the codepoint, offsetX, offsetY and advanceX. The
// integers are stored sign-extended.
#define RKM_GLYPH_VALUES 5

static void put_glyph(uint64_t *out, uint64_t image, GlyphInfo glyph) {
    out[0] = image;
    out[1] = (uint64_t)(int64_t)glyph.value;
    out[2] = (uint64_t)(int64_t)glyph.offsetX;
    out[3] = (uint64_t)(int64_t)glyph.offsetY;
    out[4] = (uint64_t)(int64_t)glyph.advanceX;
}

// Stores a glyph image in the image table. A glyph without pixel data (such
// as one with an empty outline) gets the handle 0.
static int32_t store_glyph_image(Image image, uint64_t *handle) {
    if (image.data == NULL) {
        *handle = 0;
        return RKM_STATUS_OK;
    }
    if (!rkm_image_size_ok(image.width, image.height) || !rkm_pixel_bytes_ok(image.width, image.height, image.format)) {
        return RKM_STATUS_LOAD_FAILED;
    }
    return rkm_image_store(image, handle);
}

// raylib's GetGlyphInfo returns the font's own glyph, whose image the font
// frees. The shim returns a copy of the image as a new handle.
int32_t rkm_GetGlyphInfo(uint64_t font, int32_t codepoint, uint64_t **result, size_t *result_length) {
    RKM_REQUIRE_THREAD();
    Font *ref = rkm_font_find(font);
    if (ref == NULL) {
        return RKM_STATUS_INVALID_RESOURCE;
    }
    GlyphInfo glyph = GetGlyphInfo(*ref, codepoint);
    uint64_t *values = MemAlloc(RKM_GLYPH_VALUES * sizeof(uint64_t));
    if (values == NULL) {
        return RKM_STATUS_OUT_OF_MEMORY;
    }
    uint64_t image = 0;
    if (glyph.image.data != NULL) {
        Image copy = ImageCopy(glyph.image);
        if (copy.data == NULL) {
            MemFree(values);
            return RKM_STATUS_OUT_OF_MEMORY;
        }
        int32_t status = store_glyph_image(copy, &image);
        if (status != RKM_STATUS_OK) {
            UnloadImage(copy);
            MemFree(values);
            return status;
        }
    }
    put_glyph(values, image, glyph);
    *result = values;
    *result_length = RKM_GLYPH_VALUES;
    return RKM_STATUS_OK;
}

// raylib's LoadFontData returns an array of glyphs, each with its own image,
// and UnloadFontData frees them together. The shim stores each image in the
// image table, so that each one is released on its own, and frees the array.
// A file that yields no glyphs is a failed load.
int32_t rkm_LoadFontData(const uint8_t *fileData, size_t fileData_length, int32_t fontSize, const int32_t *codepoints, size_t codepoints_length, int32_t fontType, uint64_t **result, size_t *result_length) {
    RKM_REQUIRE_THREAD();
    if (fileData_length > RKM_MAX_ARRAY_LENGTH || codepoints_length > RKM_MAX_ARRAY_LENGTH ||
        !rkm_font_size_ok(fontSize, codepoints_length) || !rkm_codepoints_ok(codepoints, codepoints_length) ||
        fontType < FONT_DEFAULT || fontType > FONT_SDF) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    if (fileData_length == 0 || !rkm_truetype_ok(fileData, fileData_length)) {
        return RKM_STATUS_LOAD_FAILED;
    }
    int count = 0;
    GlyphInfo *glyphs = LoadFontData(fileData, (int)fileData_length, fontSize,
        codepoints_length == 0 ? NULL : (const int *)codepoints, (int)codepoints_length, fontType, &count);
    if (glyphs == NULL || count <= 0) {
        MemFree(glyphs);
        return RKM_STATUS_LOAD_FAILED;
    }
    uint64_t *values = MemAlloc((unsigned int)count * RKM_GLYPH_VALUES * sizeof(uint64_t));
    int stored = 0;
    int32_t status = values == NULL ? RKM_STATUS_OUT_OF_MEMORY : RKM_STATUS_OK;
    while (status == RKM_STATUS_OK && stored < count) {
        uint64_t image = 0;
        status = store_glyph_image(glyphs[stored].image, &image);
        if (status == RKM_STATUS_OK) {
            put_glyph(&values[stored * RKM_GLYPH_VALUES], image, glyphs[stored]);
            stored++;
        }
    }
    if (status != RKM_STATUS_OK) {
        for (int i = 0; i < stored; i++) {
            if (values[i * RKM_GLYPH_VALUES] != 0) {
                rkm_image_remove(values[i * RKM_GLYPH_VALUES]);
            }
        }
        UnloadFontData(glyphs, count);
        MemFree(values);
        return status;
    }
    MemFree(glyphs);
    *result = values;
    *result_length = (size_t)count * RKM_GLYPH_VALUES;
    return RKM_STATUS_OK;
}

// Computes the size of the atlas GenImageFontAtlas will allocate, with the
// same expressions raylib uses. raylib computes the area and the pixel
// offsets in 32-bit arithmetic; the padded glyph area is limited to 2^27
// pixels as for LoadFontEx. With the basic packing method raylib doubles the
// height when a row does not fit, so the method is replayed to find the final
// height.
static bool font_atlas_size(const GlyphInfo *glyphs, int count, int fontSize, int padding, int packMethod, int *width, int *height) {
    int64_t totalWidth = 0;
    for (int i = 0; i < count; i++) {
        totalWidth += glyphs[i].image.width + 2 * padding;
    }
    int64_t paddedFontSize = fontSize + 2 * padding;
    if (totalWidth <= 0 || totalWidth * paddedFontSize > ((int64_t)1 << 27)) {
        return false;
    }
    float totalArea = (int)(totalWidth * paddedFontSize) * 1.2f;
    float imageMinSize = sqrtf(totalArea);
    int imageSize = (int)powf(2, ceilf(logf(imageMinSize) / logf(2)));
    int atlasWidth = imageSize;
    int atlasHeight = totalArea < ((imageSize * imageSize) / 2) ? imageSize / 2 : imageSize;
    if (!rkm_image_size_ok(atlasWidth, atlasHeight)) {
        return false;
    }
    if (packMethod == 0) {
        int offsetX = padding;
        int offsetY = padding;
        for (int i = 0; i < count; i++) {
            if (offsetX >= atlasWidth - glyphs[i].image.width - 2 * padding) {
                offsetX = padding;
                offsetY += fontSize + 2 * padding;
                if (offsetY > atlasHeight - fontSize - padding) {
                    if (!rkm_image_size_ok(atlasWidth, atlasHeight * 2)) {
                        return false;
                    }
                    atlasHeight *= 2;
                }
            }
            offsetX += glyphs[i].image.width + 2 * padding;
        }
    }
    if (!rkm_pixel_bytes_ok(atlasWidth, atlasHeight, PIXELFORMAT_UNCOMPRESSED_GRAY_ALPHA)) {
        return false;
    }
    *width = atlasWidth;
    *height = atlasHeight;
    return true;
}

// raylib's GenImageFontAtlas reads each glyph image as one byte per pixel and
// returns the glyph rectangles through a pointer. The shim takes the glyph
// image handles (0 for a glyph without pixels) and codepoints, requires
// grayscale images, and returns the atlas handle followed by x, y, width and
// height of each rectangle. raylib computes the rectangles from integers, so
// they are returned as integers.
int32_t rkm_GenImageFontAtlas(const uint64_t *images, size_t images_length, const int32_t *values, size_t values_length, int32_t fontSize, int32_t padding, int32_t packMethod, uint64_t **result, size_t *result_length) {
    RKM_REQUIRE_THREAD();
    if (images_length == 0 || images_length > 65536 || values_length != images_length ||
        fontSize <= 0 || fontSize > 1024 || padding < 0 || padding > 1024 || (packMethod != 0 && packMethod != 1)) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    int count = (int)images_length;
    GlyphInfo *glyphs = MemAlloc((unsigned int)count * sizeof(GlyphInfo));
    if (glyphs == NULL) {
        return RKM_STATUS_OUT_OF_MEMORY;
    }
    for (int i = 0; i < count; i++) {
        glyphs[i] = (GlyphInfo){ .value = values[i] };
        if (images[i] == 0) {
            continue;
        }
        Image *image = rkm_image_find(images[i]);
        if (image == NULL) {
            MemFree(glyphs);
            return RKM_STATUS_INVALID_RESOURCE;
        }
        if (image->format != PIXELFORMAT_UNCOMPRESSED_GRAYSCALE) {
            MemFree(glyphs);
            return RKM_STATUS_INVALID_ARGUMENT;
        }
        glyphs[i].image = *image;
    }
    int width = 0;
    int height = 0;
    if (!font_atlas_size(glyphs, count, fontSize, padding, packMethod, &width, &height)) {
        MemFree(glyphs);
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    Rectangle *recs = NULL;
    Image atlas = GenImageFontAtlas(glyphs, &recs, count, fontSize, padding, packMethod);
    MemFree(glyphs);
    uint64_t *out = NULL;
    int32_t status = RKM_STATUS_OK;
    if (atlas.data == NULL || recs == NULL) {
        status = RKM_STATUS_OUT_OF_MEMORY;
    } else if (atlas.width != width || atlas.height != height) {
        status = RKM_STATUS_INVALID_ARGUMENT;
    } else {
        out = MemAlloc((unsigned int)(1 + 4 * count) * sizeof(uint64_t));
        status = out == NULL ? RKM_STATUS_OUT_OF_MEMORY : rkm_image_store(atlas, &out[0]);
    }
    if (status != RKM_STATUS_OK) {
        UnloadImage(atlas);
        MemFree(recs);
        MemFree(out);
        return status;
    }
    for (int i = 0; i < count; i++) {
        out[1 + 4 * i] = (uint64_t)(int64_t)recs[i].x;
        out[2 + 4 * i] = (uint64_t)(int64_t)recs[i].y;
        out[3 + 4 * i] = (uint64_t)(int64_t)recs[i].width;
        out[4 + 4 * i] = (uint64_t)(int64_t)recs[i].height;
    }
    MemFree(recs);
    *result = out;
    *result_length = (size_t)(1 + 4 * count);
    return RKM_STATUS_OK;
}

// Music from memory. raylib's LoadMusicStreamFromMemory keeps reading the
// file data while the stream plays, so the data must outlive the call. raylib
// takes the size as int, which limits the data to INT32_MAX bytes. The shim
// copies it and keeps the copy, keyed by the stream's decoder, until
// rkm_unload_music frees it.
typedef struct RkmMusicData {
    const void *ctxData;
    unsigned char *data;
} RkmMusicData;

static RkmMusicData *music_data;
static size_t music_data_count;
static size_t music_data_capacity;

void rkm_music_data_release(const void *ctxData) {
    for (size_t i = 0; i < music_data_count; i++) {
        if (music_data[i].ctxData == ctxData) {
            MemFree(music_data[i].data);
            music_data[i] = music_data[music_data_count - 1];
            music_data_count--;
            return;
        }
    }
}

static bool reserve(void **items, size_t count, size_t *capacity, size_t extra, size_t item_size) {
    if (count + extra <= *capacity) {
        return true;
    }
    size_t next = *capacity == 0 ? 16 : *capacity * 2;
    while (next < count + extra) {
        next *= 2;
    }
    void *grown = realloc(*items, next * item_size);
    if (grown == NULL) {
        return false;
    }
    *items = grown;
    *capacity = next;
    return true;
}

int32_t rkm_LoadMusicStreamFromMemory(const char *fileType, const uint8_t *data, size_t data_length, uint64_t *result) {
    RKM_REQUIRE_AUDIO();
    if (data_length == 0 || data_length > (size_t)INT32_MAX || strlen(fileType) >= RKM_MAX_PATH) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    if (!reserve((void **)&music_data, music_data_count, &music_data_capacity, 1, sizeof(*music_data))) {
        return RKM_STATUS_OUT_OF_MEMORY;
    }
    unsigned char *copy = MemAlloc((unsigned int)data_length);
    if (copy == NULL) {
        return RKM_STATUS_OUT_OF_MEMORY;
    }
    memcpy(copy, data, data_length);
    Music music = LoadMusicStreamFromMemory(fileType, copy, (int)data_length);
    if (!IsMusicValid(music)) {
        rkm_unload_music(music);
        MemFree(copy);
        return RKM_STATUS_LOAD_FAILED;
    }
    music_data[music_data_count].ctxData = music.ctxData;
    music_data[music_data_count].data = copy;
    music_data_count++;
    int32_t status = rkm_music_store(music, result);
    if (status != RKM_STATUS_OK) {
        rkm_unload_music(music);
    }
    return status;
}

// Image fonts. LoadFontFromImage finds the glyphs of an image laid out as a
// grid separated by the key color: the key-colored rows and columns before
// the first other pixel give the line and character spacing, the column of
// that pixel gives the glyph height, and each line is scanned for glyphs from
// left to right. rkm_font_image_ok repeats the scan and rejects the layouts
// that raylib does not handle:
// - an image of the key color only, for which raylib reads one pixel past
//   the image;
// - a key-colored row followed by a row that starts with another color, for
//   which raylib takes the image width as the character spacing and finds no
//   glyphs, then reads the first glyph of an empty array;
// - no key-colored row or column before the first glyph, for which raylib
//   returns the default font;
// - more than 256 glyphs, the size of raylib's arrays;
// - a line that extends below the image, whose glyph rectangles raylib
//   takes partly from outside the font texture, without glyph images;
// - character values past 0x10FFFF.
#define RKM_MAX_IMAGE_GLYPHS 256

static bool key_color(Color pixel, Color key) {
    return pixel.r == key.r && pixel.g == key.g && pixel.b == key.b && pixel.a == key.a;
}

bool rkm_font_image_ok(const Image *image, Color key, int firstChar) {
    int width = image->width;
    int height = image->height;
    if (image->data == NULL || width <= 0 || height <= 0 ||
        image->format >= PIXELFORMAT_COMPRESSED_DXT1_RGB || firstChar < 0 || firstChar > 0x10FFFF) {
        return false;
    }
    Color *pixels = LoadImageColors(*image);
    if (pixels == NULL) {
        return false;
    }
    bool ok = false;
    int x = 0;
    int y = 0;
    for (y = 0; y < height; y++) {
        for (x = 0; x < width; x++) {
            if (!key_color(pixels[y * width + x], key)) {
                break;
            }
        }
        if (x < width) {
            break;
        }
        // raylib reads pixels[y * width + width], the first pixel of the next
        // row, and stops at a row that starts with another color.
        if (y == height - 1 || !key_color(pixels[(y + 1) * width], key)) {
            goto done;
        }
    }
    if (x == 0 || y == 0) {
        goto done;
    }
    int charSpacing = x;
    int lineSpacing = y;
    int charHeight = 0;
    while (lineSpacing + charHeight < height &&
           !key_color(pixels[(lineSpacing + charHeight) * width + charSpacing], key)) {
        charHeight++;
    }
    int count = 0;
    for (int line = 0; lineSpacing + line * (charHeight + lineSpacing) < height; line++) {
        int top = lineSpacing + line * (charHeight + lineSpacing);
        int position = charSpacing;
        while (position < width && !key_color(pixels[top * width + position], key)) {
            int charWidth = 0;
            while (position + charWidth < width && !key_color(pixels[top * width + position + charWidth], key)) {
                charWidth++;
            }
            if (count == RKM_MAX_IMAGE_GLYPHS || top + charHeight > height) {
                goto done;
            }
            count++;
            position += charWidth + charSpacing;
        }
    }
    ok = count > 0 && (int64_t)firstChar + count - 1 <= 0x10FFFF;
done:
    UnloadImageColors(pixels);
    return ok;
}

bool rkm_font_file_ok(const char *fileName) {
    if (IsFileExtension(fileName, ".ttf;.otf")) {
        int size = 0;
        unsigned char *data = LoadFileData(fileName, &size);
        if (data == NULL) {
            return true;
        }
        bool ok = size > 0 && rkm_truetype_ok(data, (size_t)size);
        UnloadFileData(data);
        return ok;
    }
    if (IsFileExtension(fileName, ".fnt")) {
        return true;
    }
    Image image = LoadImage(fileName);
    if (image.data == NULL) {
        return true;
    }
    bool ok = rkm_font_image_ok(&image, MAGENTA, 32);
    UnloadImage(image);
    return ok;
}

// Sound aliases. LoadSoundAlias returns a Sound with its own playback buffer
// that shares the sample data of the source; UnloadSound frees the buffer and
// the sample data, UnloadSoundAlias only the buffer. The shim keeps the sounds
// that share sample data in groups, so that the sounds of a group can be
// unloaded in any order: every sound but the last is unloaded with
// UnloadSoundAlias, and the last one, source or alias, with UnloadSound,
// which frees the sample data. A sound without aliases is in no group.
typedef struct {
    const void *buffer;
    uint32_t group;
} RkmSoundShare;

static RkmSoundShare *sound_shares;
static size_t sound_share_count;
static size_t sound_share_capacity;
static uint32_t sound_share_next_group;

static ptrdiff_t sound_share_find(const void *buffer) {
    for (size_t i = 0; i < sound_share_count; i++) {
        if (sound_shares[i].buffer == buffer) {
            return (ptrdiff_t)i;
        }
    }
    return -1;
}

static void sound_share_remove(size_t index) {
    sound_shares[index] = sound_shares[sound_share_count - 1];
    sound_share_count--;
}

int32_t rkm_LoadSoundAlias(uint64_t source, uint64_t *result) {
    RKM_REQUIRE_AUDIO();
    Sound *source_ref = rkm_sound_find(source);
    if (source_ref == NULL) {
        return RKM_STATUS_INVALID_RESOURCE;
    }
    if (!reserve((void **)&sound_shares, sound_share_count, &sound_share_capacity, 2, sizeof(*sound_shares))) {
        return RKM_STATUS_OUT_OF_MEMORY;
    }
    Sound alias = LoadSoundAlias(*source_ref);
    if (!IsSoundValid(alias)) {
        return RKM_STATUS_LOAD_FAILED;
    }
    int32_t status = rkm_sound_store(alias, result);
    if (status != RKM_STATUS_OK) {
        UnloadSoundAlias(alias);
        return status;
    }
    ptrdiff_t index = sound_share_find(source_ref->stream.buffer);
    uint32_t group;
    if (index >= 0) {
        group = sound_shares[index].group;
    } else {
        group = ++sound_share_next_group;
        sound_shares[sound_share_count++] = (RkmSoundShare){ source_ref->stream.buffer, group };
    }
    sound_shares[sound_share_count++] = (RkmSoundShare){ alias.stream.buffer, group };
    return RKM_STATUS_OK;
}

void rkm_unload_sound(Sound sound) {
    rkm_audio_callbacks_release(sound.stream);
    ptrdiff_t index = sound_share_find(sound.stream.buffer);
    if (index < 0) {
        UnloadSound(sound);
        return;
    }
    uint32_t group = sound_shares[index].group;
    sound_share_remove((size_t)index);
    size_t others = 0;
    size_t other = 0;
    for (size_t i = 0; i < sound_share_count; i++) {
        if (sound_shares[i].group == group) {
            others++;
            other = i;
        }
    }
    if (others == 0) {
        UnloadSound(sound);
        return;
    }
    UnloadSoundAlias(sound);
    if (others == 1) {
        // The remaining sound owns the sample data alone.
        sound_share_remove(other);
    }
}

// Meshes from vertex arrays. raylib's UploadMesh sends the arrays of a Mesh
// that the caller filled in to the GPU and trusts vertexCount and
// triangleCount to describe them; the drawing, collision and export functions
// later read the arrays with those counts. The shim takes each array with its
// length and requires:
// - vertices: three finite coordinates per vertex, each within
//   RKM_MAX_COORDINATE, at most RKM_MAX_MESH_VERTICES vertices;
// - texcoords, texcoords2, normals, tangents and colors: empty, or one entry
//   (2, 2, 3, 4 and 4 values) per vertex, with finite floats;
// - indices: empty, in which case every three vertices form a triangle and
//   the vertex count must be a multiple of three, or three per triangle, each
//   naming a vertex.
// The shim copies the arrays into memory that UnloadMesh frees, uploads the
// mesh and stores it as a handle.
#define RKM_MAX_MESH_VERTICES (1 << 24)

static bool mesh_floats_ok(const float *values, size_t length, size_t perVertex, size_t vertexCount) {
    return length == 0 || (length == perVertex * vertexCount && rkm_finite_float_array(values, length));
}

// Copies length elements of size bytes into memory from MemAlloc, or leaves
// the target NULL when there are none. Returns false when allocation fails.
static bool mesh_copy(void **target, const void *values, size_t length, size_t size) {
    *target = NULL;
    if (length == 0) {
        return true;
    }
    *target = MemAlloc((unsigned int)(length * size));
    if (*target == NULL) {
        return false;
    }
    memcpy(*target, values, length * size);
    return true;
}

int32_t rkm_UploadMesh(const float *vertices, size_t vertices_length, const float *texcoords, size_t texcoords_length,
                       const float *texcoords2, size_t texcoords2_length, const float *normals, size_t normals_length,
                       const float *tangents, size_t tangents_length, const uint8_t *colors, size_t colors_length,
                       const uint16_t *indices, size_t indices_length, bool dynamic, uint64_t *result) {
    RKM_REQUIRE_WINDOW();
    if (vertices_length == 0 || vertices_length % 3 != 0 || vertices_length / 3 > RKM_MAX_MESH_VERTICES ||
        !rkm_finite_float_array(vertices, vertices_length) || !rkm_bounded_float_array(vertices, vertices_length)) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    size_t vertexCount = vertices_length / 3;
    if (!mesh_floats_ok(texcoords, texcoords_length, 2, vertexCount) ||
        !mesh_floats_ok(texcoords2, texcoords2_length, 2, vertexCount) ||
        !mesh_floats_ok(normals, normals_length, 3, vertexCount) ||
        !mesh_floats_ok(tangents, tangents_length, 4, vertexCount) ||
        (colors_length != 0 && colors_length != 4 * vertexCount)) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    size_t triangleCount;
    if (indices_length == 0) {
        if (vertexCount % 3 != 0) {
            return RKM_STATUS_INVALID_ARGUMENT;
        }
        triangleCount = vertexCount / 3;
    } else {
        if (indices_length % 3 != 0 || indices_length / 3 > RKM_MAX_MESH_VERTICES) {
            return RKM_STATUS_INVALID_ARGUMENT;
        }
        for (size_t i = 0; i < indices_length; i++) {
            if (indices[i] >= vertexCount) {
                return RKM_STATUS_INVALID_ARGUMENT;
            }
        }
        triangleCount = indices_length / 3;
    }
    Mesh mesh = { 0 };
    mesh.vertexCount = (int)vertexCount;
    mesh.triangleCount = (int)triangleCount;
    if (!mesh_copy((void **)&mesh.vertices, vertices, vertices_length, sizeof(float)) ||
        !mesh_copy((void **)&mesh.texcoords, texcoords, texcoords_length, sizeof(float)) ||
        !mesh_copy((void **)&mesh.texcoords2, texcoords2, texcoords2_length, sizeof(float)) ||
        !mesh_copy((void **)&mesh.normals, normals, normals_length, sizeof(float)) ||
        !mesh_copy((void **)&mesh.tangents, tangents, tangents_length, sizeof(float)) ||
        !mesh_copy((void **)&mesh.colors, colors, colors_length, 1) ||
        !mesh_copy((void **)&mesh.indices, indices, indices_length, sizeof(uint16_t))) {
        MemFree(mesh.vertices);
        MemFree(mesh.texcoords);
        MemFree(mesh.texcoords2);
        MemFree(mesh.normals);
        MemFree(mesh.tangents);
        MemFree(mesh.colors);
        MemFree(mesh.indices);
        return RKM_STATUS_OUT_OF_MEMORY;
    }
    UploadMesh(&mesh, dynamic);
    if (!rkm_mesh_ok(mesh)) {
        UnloadMesh(mesh);
        return RKM_STATUS_LOAD_FAILED;
    }
    int32_t status = rkm_mesh_store(mesh, result);
    if (status != RKM_STATUS_OK) {
        UnloadMesh(mesh);
    }
    return status;
}

// Material textures. raylib's SetMaterialTexture stores the texture value in
// the map, and UnloadMaterial and UnloadModel later unload it, while the
// binding's textures belong to their own owner. The shim records each map that
// shows a texture of the binding (rkm_material_map_attach). Such a texture
// cannot be released while the map shows it, and the map is reset to the
// default texture before the material is unloaded. A texture that the material
// loaded itself, such as one named by an MTL file, still belongs to the
// material: when a map replaces it and no other map shows it, the shim unloads
// it, as UnloadMaterial would have.
// The number of maps in each material (MAX_MATERIAL_MAPS in rmodels.c).
#define RKM_MATERIAL_MAPS 12

static bool maps_show(const Material *materials, int count, unsigned int texture) {
    for (int m = 0; m < count; m++) {
        for (int i = 0; i < RKM_MATERIAL_MAPS; i++) {
            if (materials[m].maps[i].texture.id == texture) {
                return true;
            }
        }
    }
    return false;
}

static int32_t set_map_texture(Material *materials, int count, int index, int mapType, Texture texture) {
    if (mapType < MATERIAL_MAP_ALBEDO || mapType > MATERIAL_MAP_BRDF) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    if (!rkm_texture_is_live(texture)) {
        return RKM_STATUS_INVALID_RESOURCE;
    }
    MaterialMap *maps = materials[index].maps;
    unsigned int previous = maps[mapType].texture.id;
    bool borrowed = rkm_material_map_is_borrowed(maps, mapType);
    unsigned int fallback = rlGetTextureIdDefault();
    if (texture.id == fallback) {
        rkm_material_map_detach(maps, mapType);
    } else {
        int32_t status = rkm_material_map_attach(maps, mapType, texture.id);
        if (status != RKM_STATUS_OK) {
            return status;
        }
    }
    maps[mapType].texture = texture;
    if (!borrowed && previous != fallback && previous != texture.id &&
        !maps_show(materials, count, previous)) {
        rlUnloadTexture(previous);
    }
    return RKM_STATUS_OK;
}

int32_t rkm_SetMaterialTexture(uint64_t material, int32_t mapType, Texture texture) {
    RKM_REQUIRE_WINDOW();
    Material *material_ref = rkm_material_find(material);
    if (material_ref == NULL) {
        return RKM_STATUS_INVALID_RESOURCE;
    }
    return set_map_texture(material_ref, 1, 0, mapType, texture);
}

// The binding's counterpart of assigning model.materials[i].maps[j].texture.
int32_t rkm_SetModelMaterialTexture(uint64_t model, int32_t materialIndex, int32_t mapType, Texture texture) {
    RKM_REQUIRE_WINDOW();
    Model *model_ref = rkm_model_find(model);
    if (model_ref == NULL) {
        return RKM_STATUS_INVALID_RESOURCE;
    }
    if (materialIndex < 0 || materialIndex >= model_ref->materialCount) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    return set_map_texture(model_ref->materials, model_ref->materialCount, materialIndex, mapType, texture);
}

// Release functions for owned results. raylib allocates them with MemAlloc
// or RL_MALLOC, which MemFree releases. Each function matches the element type
// the generated FFI wrapper passes.
void rkm_free_text(char *value) {
    MemFree(value);
}

void rkm_free_bytes(uint8_t *value) {
    MemFree(value);
}

void rkm_free_int32(int32_t *value) {
    MemFree(value);
}

void rkm_free_uint32(uint32_t *value) {
    MemFree(value);
}

void rkm_free_uint64(uint64_t *value) {
    MemFree(value);
}

void rkm_free_float32(float *value) {
    MemFree(value);
}

void rkm_free_Color(Color *value) {
    MemFree(value);
}

// Release functions for the results that raylib frees with a matching unload
// function (OWNED_RELEASES in generator/rules.km).
void rkm_unload_file_data(uint8_t *value) {
    UnloadFileData(value);
}

void rkm_unload_file_text(char *value) {
    UnloadFileText(value);
}

void rkm_unload_image_colors(Color *value) {
    UnloadImageColors(value);
}

void rkm_unload_image_palette(Color *value) {
    UnloadImagePalette(value);
}

void rkm_unload_random_sequence(int32_t *value) {
    UnloadRandomSequence(value);
}

void rkm_unload_codepoints(int32_t *value) {
    UnloadCodepoints(value);
}

void rkm_unload_utf8(char *value) {
    UnloadUTF8(value);
}

void rkm_unload_wave_samples(float *value) {
    UnloadWaveSamples(value);
}

// raylib reads count images from the array it receives. The handles are
// resolved into a temporary array of the images, so every element names a
// loaded image. An empty array restores the default icon.
#define RKM_MAX_WINDOW_ICONS 64

int32_t rkm_SetWindowIcons(const uint64_t *images, size_t images_length) {
    RKM_REQUIRE_WINDOW();
    if (images_length > RKM_MAX_WINDOW_ICONS) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    Image icons[RKM_MAX_WINDOW_ICONS];
    for (size_t i = 0; i < images_length; i++) {
        Image *ref = rkm_image_find(images[i]);
        if (ref == NULL) {
            return RKM_STATUS_INVALID_RESOURCE;
        }
        icons[i] = *ref;
    }
    SetWindowIcons(images_length > 0 ? icons : NULL, (int)images_length);
    return RKM_STATUS_OK;
}

// The native window handle as an integer, for passing to other native
// libraries. It is 0 when the platform has no window system.
int32_t rkm_GetWindowHandle(uint64_t *result) {
    RKM_REQUIRE_WINDOW();
    *result = (uint64_t)(uintptr_t)GetWindowHandle();
    return RKM_STATUS_OK;
}
