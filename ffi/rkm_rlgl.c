// Handwritten entry points for rlgl.h: the functions that take or return
// data, render batches and shader locations. The others are generated.

#include <limits.h>
#include <stdlib.h>
#include <string.h>

#include "rkm_shim.h"
#include "rkm_internal.h"
#include "rkm_resources.h"

// Render batches. rlgl keeps a pointer to the active batch, so each batch is
// allocated separately and its address does not change.

typedef struct {
    uint32_t generation;
    rlRenderBatch *batch;
} BatchSlot;

static BatchSlot *batch_slots;
static uint32_t batch_capacity;
static rlRenderBatch *active_batch;

static BatchSlot *find_batch(uint64_t handle) {
    uint32_t index = (uint32_t)handle;
    uint32_t generation = (uint32_t)(handle >> 32);
    if (index == 0 || index > batch_capacity) {
        return NULL;
    }
    BatchSlot *slot = &batch_slots[index - 1];
    return slot->batch != NULL && slot->generation == generation ? slot : NULL;
}

static void unload_batch(BatchSlot *slot) {
    if (slot->batch == active_batch) {
        rlSetRenderBatchActive(NULL);
        active_batch = NULL;
    }
    rlUnloadRenderBatch(*slot->batch);
    free(slot->batch);
    slot->batch = NULL;
    slot->generation++;
}

void rkm_rlgl_batches_clear(void) {
    for (uint32_t i = 0; i < batch_capacity; i++) {
        if (batch_slots[i].batch != NULL) {
            unload_batch(&batch_slots[i]);
        }
    }
}

// rlLoadRenderBatch resets rlgl's vertex counter, so the vertices waiting in
// the active batch are drawn first. Browser builds index vertices with 16
// bits, which limits a buffer to 16384 quads; the limit is the same here.
int32_t rkm_rlLoadRenderBatch(int32_t numBuffers, int32_t bufferElements, uint64_t *result) {
    RKM_REQUIRE_WINDOW();
    if (numBuffers < 1 || numBuffers > 16 || bufferElements < 1 || bufferElements > 16384) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    uint32_t index = 0;
    while (index < batch_capacity && batch_slots[index].batch != NULL) {
        index++;
    }
    if (index == batch_capacity) {
        uint32_t capacity = batch_capacity == 0 ? 8 : batch_capacity * 2;
        BatchSlot *slots = realloc(batch_slots, capacity * sizeof(*slots));
        if (slots == NULL) {
            return RKM_STATUS_OUT_OF_MEMORY;
        }
        for (uint32_t i = batch_capacity; i < capacity; i++) {
            slots[i] = (BatchSlot){ .generation = 1, .batch = NULL };
        }
        batch_slots = slots;
        batch_capacity = capacity;
    }
    rlRenderBatch *batch = malloc(sizeof(*batch));
    if (batch == NULL) {
        return RKM_STATUS_OUT_OF_MEMORY;
    }
    rlDrawRenderBatchActive();
    *batch = rlLoadRenderBatch(numBuffers, bufferElements);
    batch_slots[index].batch = batch;
    *result = ((uint64_t)batch_slots[index].generation << 32) | (index + 1);
    return RKM_STATUS_OK;
}

int32_t rkm_rlUnloadRenderBatch(uint64_t batch) {
    RKM_REQUIRE_WINDOW();
    BatchSlot *slot = find_batch(batch);
    if (slot == NULL) {
        return RKM_STATUS_INVALID_RESOURCE;
    }
    unload_batch(slot);
    return RKM_STATUS_OK;
}

// rlDrawRenderBatch copies as many vertices as rlgl has counted for the
// active batch. Drawing the active batch first resets the count, so that a
// smaller batch is not read past its end.
int32_t rkm_rlDrawRenderBatch(uint64_t batch) {
    RKM_REQUIRE_WINDOW();
    BatchSlot *slot = find_batch(batch);
    if (slot == NULL) {
        return RKM_STATUS_INVALID_RESOURCE;
    }
    if (slot->batch != active_batch) {
        rlDrawRenderBatchActive();
    }
#if !defined(GRAPHICS_API_OPENGL_SOFTWARE)
    rlDrawRenderBatch(slot->batch);
#endif
    return RKM_STATUS_OK;
}

// Handle 0 selects rlgl's own batch.
int32_t rkm_rlSetRenderBatchActive(uint64_t batch) {
    RKM_REQUIRE_WINDOW();
    rlRenderBatch *value = NULL;
    if (batch != 0) {
        BatchSlot *slot = find_batch(batch);
        if (slot == NULL) {
            return RKM_STATUS_INVALID_RESOURCE;
        }
        value = slot->batch;
    }
    rlSetRenderBatchActive(value);
    active_batch = value;
    return RKM_STATUS_OK;
}

// Shader locations. rlSetShader keeps the pointer it is given, so each
// shader's locations are copied to memory that stays until the window closes.

typedef struct ShaderLocations {
    struct ShaderLocations *next;
    uint32_t id;
    int values[RL_MAX_SHADER_LOCATIONS];
} ShaderLocations;

static ShaderLocations *shader_locations;

void rkm_rlgl_locations_clear(void) {
    while (shader_locations != NULL) {
        ShaderLocations *next = shader_locations->next;
        free(shader_locations);
        shader_locations = next;
    }
}

int32_t rkm_rlSetShader(uint32_t id, const int32_t *locs, size_t locs_length) {
    RKM_REQUIRE_WINDOW();
    if (!rkm_gl_id_ok(id)) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    if (locs_length != RL_MAX_SHADER_LOCATIONS) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    ShaderLocations *entry = shader_locations;
    while (entry != NULL && entry->id != id) {
        entry = entry->next;
    }
    if (entry == NULL) {
        entry = malloc(sizeof(*entry));
        if (entry == NULL) {
            return RKM_STATUS_OUT_OF_MEMORY;
        }
        entry->id = id;
        entry->next = shader_locations;
        shader_locations = entry;
    }
    for (int i = 0; i < RL_MAX_SHADER_LOCATIONS; i++) {
        entry->values[i] = locs[i];
    }
    rlSetShader(id, entry->values);
    return RKM_STATUS_OK;
}

// Returns an empty array with the software renderer, which has no shaders.
int32_t rkm_rlGetShaderLocsDefault(int32_t **result, size_t *result_length) {
    RKM_REQUIRE_WINDOW();
    *result = NULL;
    *result_length = 0;
    const int *locs = rlGetShaderLocsDefault();
    if (locs == NULL) {
        return RKM_STATUS_OK;
    }
    int32_t *copy = MemAlloc(RL_MAX_SHADER_LOCATIONS * sizeof(*copy));
    if (copy == NULL) {
        return RKM_STATUS_OUT_OF_MEMORY;
    }
    for (int i = 0; i < RL_MAX_SHADER_LOCATIONS; i++) {
        copy[i] = locs[i];
    }
    *result = copy;
    *result_length = RL_MAX_SHADER_LOCATIONS;
    return RKM_STATUS_OK;
}

int32_t rkm_rlMultMatrixf(const float *matf, size_t matf_length) {
    RKM_REQUIRE_WINDOW();
    if (matf_length != 16 || !rkm_finite_float_array(matf, matf_length)) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    rlMultMatrixf(matf);
    return RKM_STATUS_OK;
}

int32_t rkm_rlSetVertexAttributeDefault(int32_t locIndex, const float *value, size_t value_length, int32_t attribType) {
    RKM_REQUIRE_WINDOW();
    if (attribType < RL_SHADER_ATTRIB_FLOAT || attribType > RL_SHADER_ATTRIB_VEC4 ||
        value_length != (size_t)(attribType - RL_SHADER_ATTRIB_FLOAT) + 1) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    rlSetVertexAttributeDefault(locIndex, value, attribType, (int)value_length);
    return RKM_STATUS_OK;
}

// The indices come from the element buffer of the active vertex array, so
// rlgl's pointer argument, for indices in the program's memory, is NULL.
int32_t rkm_rlDrawVertexArrayElements(int32_t offset, int32_t count) {
    RKM_REQUIRE_WINDOW();
    if (offset < 0 || count < 0) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
#if !defined(GRAPHICS_API_OPENGL_SOFTWARE)
    rlDrawVertexArrayElements(offset, count, NULL);
#endif
    return RKM_STATUS_OK;
}

int32_t rkm_rlDrawVertexArrayElementsInstanced(int32_t offset, int32_t count, int32_t instances) {
    RKM_REQUIRE_WINDOW();
    if (offset < 0 || count < 0 || instances < 0) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    rlDrawVertexArrayElementsInstanced(offset, count, NULL, instances);
    return RKM_STATUS_OK;
}

// Textures. OpenGL writes a texture's real size when it is read back, so the
// sizes of textures loaded here are recorded.

typedef struct LoadedTexture {
    struct LoadedTexture *next;
    uint32_t id;
    int32_t width;
    int32_t height;
} LoadedTexture;

static LoadedTexture *loaded_textures;

void rkm_rlgl_texture_forget(uint32_t id) {
    for (LoadedTexture **link = &loaded_textures; *link != NULL; link = &(*link)->next) {
        if ((*link)->id == id) {
            LoadedTexture *entry = *link;
            *link = entry->next;
            free(entry);
            return;
        }
    }
}

void rkm_rlgl_textures_clear(void) {
    while (loaded_textures != NULL) {
        rkm_rlgl_texture_forget(loaded_textures->id);
    }
}

static bool texture_has_size(uint32_t id, int32_t width, int32_t height) {
    for (const LoadedTexture *entry = loaded_textures; entry != NULL; entry = entry->next) {
        if (entry->id == id) {
            return entry->width == width && entry->height == height;
        }
    }
    // raylib registers textures it loads with its own functions.
    return rkm_texture_size_is(id, width, height);
}

// Size of a texture's data with the given number of mipmap levels, or -1 when
// the arguments are not valid.
static int64_t texture_bytes(int32_t width, int32_t height, int32_t format, int32_t mipmapCount) {
    if (width > 16384 || height > 16384 || mipmapCount < 1 || !rkm_pixel_bytes_ok(width, height, format)) {
        return -1;
    }
    int64_t total = 0;
    for (int32_t level = 0; level < mipmapCount; level++) {
        if (level > 0 && width == 1 && height == 1) {
            return -1;
        }
        if (level > 0) {
            width = width > 1 ? width / 2 : 1;
            height = height > 1 ? height / 2 : 1;
        }
        total += GetPixelDataSize(width, height, format);
    }
    return total;
}

// Empty data allocates a texture without setting its pixels.
int32_t rkm_rlLoadTexture(const uint8_t *data, size_t data_length, int32_t width, int32_t height, int32_t format, int32_t mipmapCount, uint32_t *result) {
    RKM_REQUIRE_WINDOW();
    int64_t size = texture_bytes(width, height, format, mipmapCount);
    if (size < 0 || (data_length != 0 && (uint64_t)size != data_length)) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    LoadedTexture *entry = malloc(sizeof(*entry));
    if (entry == NULL) {
        return RKM_STATUS_OUT_OF_MEMORY;
    }
    uint32_t id = rlLoadTexture(data_length != 0 ? data : NULL, width, height, format, mipmapCount);
    if (id == 0) {
        free(entry);
    } else {
        rkm_rlgl_texture_forget(id);
        *entry = (LoadedTexture){ .next = loaded_textures, .id = id, .width = width, .height = height };
        loaded_textures = entry;
    }
    *result = id;
    return RKM_STATUS_OK;
}

// The data holds the six faces of each mipmap level in turn.
int32_t rkm_rlLoadTextureCubemap(const uint8_t *data, size_t data_length, int32_t size, int32_t format, int32_t mipmapCount, uint32_t *result) {
    RKM_REQUIRE_WINDOW();
    int64_t face = texture_bytes(size, size, format, mipmapCount);
    if (face < 0 || face > INT32_MAX / 6 || (data_length != 0 && (uint64_t)face * 6 != data_length)) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    *result = rlLoadTextureCubemap(data_length != 0 ? data : NULL, size, format, mipmapCount);
    return RKM_STATUS_OK;
}

int32_t rkm_rlUpdateTexture(uint32_t id, int32_t offsetX, int32_t offsetY, int32_t width, int32_t height, int32_t format, const uint8_t *data, size_t data_length) {
    RKM_REQUIRE_WINDOW();
    if (!rkm_gl_id_ok(id)) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    int64_t size = texture_bytes(width, height, format, 1);
    if (offsetX < 0 || offsetY < 0 || size < 0 || (uint64_t)size != data_length) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    rlUpdateTexture(id, offsetX, offsetY, width, height, format, data);
    return RKM_STATUS_OK;
}

int32_t rkm_rlGetGlTextureFormats(int32_t format, uint32_t **result, size_t *result_length) {
    RKM_REQUIRE_WINDOW();
    uint32_t *values = MemAlloc(3 * sizeof(*values));
    if (values == NULL) {
        return RKM_STATUS_OUT_OF_MEMORY;
    }
    rlGetGlTextureFormats(format, &values[0], &values[1], &values[2]);
    *result = values;
    *result_length = 3;
    return RKM_STATUS_OK;
}

// Returns 0 when the mipmaps could not be generated.
int32_t rkm_rlGenTextureMipmaps(uint32_t id, int32_t width, int32_t height, int32_t format, int32_t *result) {
    RKM_REQUIRE_WINDOW();
    if (!rkm_gl_id_ok(id)) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    if (width < 1 || height < 1) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    int mipmaps = 0;
    rlGenTextureMipmaps(id, width, height, format, &mipmaps);
    *result = mipmaps;
    return RKM_STATUS_OK;
}

// Only textures whose size is known can be read: those loaded with
// rlLoadTexture or by raylib.
int32_t rkm_rlReadTexturePixels(uint32_t id, int32_t width, int32_t height, int32_t format, uint8_t **result, size_t *result_length) {
    RKM_REQUIRE_WINDOW();
    if (!rkm_gl_id_ok(id)) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    *result = NULL;
    *result_length = 0;
    int64_t size = texture_bytes(width, height, format, 1);
    if (size < 0 || format >= RL_PIXELFORMAT_COMPRESSED_DXT1_RGB) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    if (!texture_has_size(id, width, height)) {
        return RKM_STATUS_INVALID_RESOURCE;
    }
    *result = rlReadTexturePixels(id, width, height, format);
    if (*result != NULL) {
        *result_length = (size_t)size;
    }
    return RKM_STATUS_OK;
}

int32_t rkm_rlReadScreenPixels(int32_t width, int32_t height, uint8_t **result, size_t *result_length) {
    RKM_REQUIRE_WINDOW();
    *result = NULL;
    *result_length = 0;
    if (width < 1 || height < 1 || width > 16384 || height > 16384) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    *result = rlReadScreenPixels(width, height);
    if (*result != NULL) {
        *result_length = (size_t)width * (size_t)height * 4;
    }
    return RKM_STATUS_OK;
}

// rlgl implements rlCopyFramebuffer only for its software renderer; with
// OpenGL the result is empty.
int32_t rkm_rlCopyFramebuffer(int32_t x, int32_t y, int32_t width, int32_t height, int32_t format, uint8_t **result, size_t *result_length) {
    RKM_REQUIRE_WINDOW();
    *result = NULL;
    *result_length = 0;
    int64_t size = texture_bytes(width, height, format, 1);
    if (size < 0 || format >= RL_PIXELFORMAT_COMPRESSED_DXT1_RGB || x < 0 || y < 0) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
#if defined(GRAPHICS_API_OPENGL_SOFTWARE)
    uint8_t *pixels = MemAlloc((unsigned int)size);
    if (pixels == NULL) {
        return RKM_STATUS_OUT_OF_MEMORY;
    }
    rlCopyFramebuffer(x, y, width, height, format, pixels);
    *result = pixels;
    *result_length = (size_t)size;
#endif
    return RKM_STATUS_OK;
}

// rlSetUniform reads count values of the uniform type, so the array must hold
// exactly that many components.
static int32_t set_uniform(int32_t locIndex, const void *value, size_t length, int32_t uniformType, int32_t count, int element) {
    RKM_REQUIRE_WINDOW();
    int components = rkm_uniform_components(uniformType, element);
    if (components == 0 || count <= 0 || length > RKM_MAX_ARRAY_LENGTH ||
        length != (size_t)components * (size_t)count) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    rlSetUniform(locIndex, value, uniformType, count);
    return RKM_STATUS_OK;
}

int32_t rkm_rlSetUniform(int32_t locIndex, const float *value, size_t value_length, int32_t uniformType, int32_t count) {
    return set_uniform(locIndex, value, value_length, uniformType, count, RKM_UNIFORM_FLOAT);
}

int32_t rkm_rlSetUniformInt(int32_t locIndex, const int32_t *value, size_t value_length, int32_t uniformType, int32_t count) {
    return set_uniform(locIndex, value, value_length, uniformType, count, RKM_UNIFORM_INT);
}

int32_t rkm_rlSetUniformUint(int32_t locIndex, const uint32_t *value, size_t value_length, int32_t uniformType, int32_t count) {
    return set_uniform(locIndex, value, value_length, uniformType, count, RKM_UNIFORM_UINT);
}

int32_t rkm_rlLoadShaderBuffer(const uint8_t *data, size_t data_length, int32_t usageHint, uint32_t *result) {
    RKM_REQUIRE_WINDOW();
    if (data_length == 0 || data_length > RKM_MAX_BUFFER_BYTES) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    *result = rlLoadShaderBuffer((unsigned int)data_length, data, usageHint);
    return RKM_STATUS_OK;
}

int32_t rkm_rlReadShaderBuffer(uint32_t id, uint32_t count, uint32_t offset, uint8_t **result, size_t *result_length) {
    RKM_REQUIRE_WINDOW();
    if (!rkm_gl_id_ok(id)) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    *result = NULL;
    *result_length = 0;
    if (count == 0 || count > RKM_MAX_BUFFER_BYTES) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    uint8_t *data = MemAlloc(count);
    if (data == NULL) {
        return RKM_STATUS_OUT_OF_MEMORY;
    }
    rlReadShaderBuffer(id, data, count, offset);
    *result = data;
    *result_length = count;
    return RKM_STATUS_OK;
}
