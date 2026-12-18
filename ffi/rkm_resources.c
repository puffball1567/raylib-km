#include "rkm_resources.h"

#include <stdlib.h>

#include "raylib/src/rlgl.h"
#include "rkm_shim.h"

typedef struct RkmTextureEntry {
    Texture value;
    bool owned;
} RkmTextureEntry;

static RkmTextureEntry *textures;
static size_t texture_count;
static size_t texture_capacity;

typedef struct RkmRenderTextureEntry {
    RenderTexture value;
    bool owned;
} RkmRenderTextureEntry;

static RkmRenderTextureEntry *render_textures;
static size_t render_texture_count;
static size_t render_texture_capacity;

static bool has_active_render_texture;
static RenderTexture active_render_texture;

static uint64_t active_shader;

typedef struct RkmMapEntry {
    const MaterialMap *maps;
    int index;
    unsigned int texture;
} RkmMapEntry;

static RkmMapEntry *map_entries;
static size_t map_entry_count;
static size_t map_entry_capacity;

static bool same_texture(Texture a, Texture b) {
    return a.id == b.id && a.width == b.width && a.height == b.height &&
        a.mipmaps == b.mipmaps && a.format == b.format;
}

static bool same_render_texture(RenderTexture a, RenderTexture b) {
    return a.id == b.id && same_texture(a.texture, b.texture) && same_texture(a.depth, b.depth);
}

static bool grow(void **items, size_t *capacity, size_t item_size) {
    size_t next = *capacity == 0 ? 16 : *capacity * 2;
    if (next <= *capacity || next > SIZE_MAX / item_size) {
        return false;
    }
    void *grown = realloc(*items, next * item_size);
    if (grown == NULL) {
        return false;
    }
    *items = grown;
    *capacity = next;
    return true;
}

static long find_texture(Texture texture) {
    for (size_t i = 0; i < texture_count; i++) {
        if (same_texture(textures[i].value, texture)) {
            return (long)i;
        }
    }
    return -1;
}

static long find_render_texture(RenderTexture target) {
    for (size_t i = 0; i < render_texture_count; i++) {
        if (same_render_texture(render_textures[i].value, target)) {
            return (long)i;
        }
    }
    return -1;
}

bool rkm_texture_is_live(Texture texture) {
    return texture.id != 0 && find_texture(texture) >= 0;
}

bool rkm_texture_size_is(unsigned int id, int width, int height) {
    bool found = false;
    for (size_t i = 0; i < texture_count; i++) {
        if (textures[i].value.id == id) {
            if (textures[i].value.width != width || textures[i].value.height != height) {
                return false;
            }
            found = true;
        }
    }
    return found;
}

bool rkm_render_texture_is_live(RenderTexture target) {
    return target.id != 0 && find_render_texture(target) >= 0;
}

int32_t rkm_register_texture(Texture texture, bool owned) {
    if (texture.id == 0) {
        return RKM_STATUS_INVALID_RESOURCE;
    }
    if (find_texture(texture) >= 0) {
        return RKM_STATUS_OK;
    }
    if (texture_count == texture_capacity &&
        !grow((void **)&textures, &texture_capacity, sizeof(*textures))) {
        return RKM_STATUS_OUT_OF_MEMORY;
    }
    textures[texture_count].value = texture;
    textures[texture_count].owned = owned;
    texture_count++;
    return RKM_STATUS_OK;
}

static void remove_texture_at(size_t index) {
    textures[index] = textures[texture_count - 1];
    texture_count--;
}

int32_t rkm_register_render_texture(RenderTexture target, bool owned) {
    if (target.id == 0) {
        return RKM_STATUS_INVALID_RESOURCE;
    }
    if (find_render_texture(target) >= 0) {
        return RKM_STATUS_OK;
    }
    if (render_texture_count == render_texture_capacity &&
        !grow((void **)&render_textures, &render_texture_capacity, sizeof(*render_textures))) {
        return RKM_STATUS_OUT_OF_MEMORY;
    }
    // The color attachment can be drawn as a texture while the render texture
    // is alive. It is released together with the render texture.
    int32_t status = rkm_register_texture(target.texture, false);
    if (status != RKM_STATUS_OK) {
        return status;
    }
    render_textures[render_texture_count].value = target;
    render_textures[render_texture_count].owned = owned;
    render_texture_count++;
    return RKM_STATUS_OK;
}

int32_t rkm_release_texture(Texture texture) {
    long index = find_texture(texture);
    if (texture.id == 0 || index < 0 || !textures[index].owned) {
        return RKM_STATUS_INVALID_RESOURCE;
    }
    if (rkm_texture_in_use(texture.id)) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    remove_texture_at((size_t)index);
    return RKM_STATUS_OK;
}

bool rkm_texture_is_owned(Texture texture) {
    long index = find_texture(texture);
    return texture.id != 0 && index >= 0 && textures[index].owned;
}

int32_t rkm_replace_texture(Texture texture, Texture updated) {
    long index = find_texture(texture);
    if (texture.id == 0 || index < 0 || !textures[index].owned || updated.id != texture.id) {
        return RKM_STATUS_INVALID_RESOURCE;
    }
    textures[index].value = updated;
    return RKM_STATUS_OK;
}

int32_t rkm_release_render_texture(RenderTexture target) {
    long index = find_render_texture(target);
    if (target.id == 0 || index < 0 || !render_textures[index].owned) {
        return RKM_STATUS_INVALID_RESOURCE;
    }
    if ((has_active_render_texture && same_render_texture(active_render_texture, target)) ||
        rkm_texture_in_use(target.texture.id)) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    long color = find_texture(target.texture);
    if (color >= 0) {
        remove_texture_at((size_t)color);
    }
    render_textures[index] = render_textures[render_texture_count - 1];
    render_texture_count--;
    return RKM_STATUS_OK;
}

void rkm_render_texture_activate(RenderTexture target) {
    has_active_render_texture = true;
    active_render_texture = target;
}

void rkm_render_texture_deactivate(void) {
    has_active_render_texture = false;
}

void rkm_shader_mode_begin(uint64_t shader) {
    active_shader = shader;
}

void rkm_shader_mode_end(void) {
    active_shader = 0;
}

bool rkm_shader_mode_is(uint64_t shader) {
    return shader != 0 && shader == active_shader;
}

static long find_map_entry(const MaterialMap *maps, int index) {
    for (size_t i = 0; i < map_entry_count; i++) {
        if (map_entries[i].maps == maps && map_entries[i].index == index) {
            return (long)i;
        }
    }
    return -1;
}

static void remove_map_entry_at(size_t index) {
    map_entries[index] = map_entries[map_entry_count - 1];
    map_entry_count--;
}

int32_t rkm_material_map_attach(const MaterialMap *maps, int index, unsigned int texture) {
    long found = find_map_entry(maps, index);
    if (found >= 0) {
        map_entries[found].texture = texture;
        return RKM_STATUS_OK;
    }
    if (map_entry_count == map_entry_capacity &&
        !grow((void **)&map_entries, &map_entry_capacity, sizeof(*map_entries))) {
        return RKM_STATUS_OUT_OF_MEMORY;
    }
    map_entries[map_entry_count].maps = maps;
    map_entries[map_entry_count].index = index;
    map_entries[map_entry_count].texture = texture;
    map_entry_count++;
    return RKM_STATUS_OK;
}

bool rkm_material_map_detach(const MaterialMap *maps, int index) {
    long found = find_map_entry(maps, index);
    if (found < 0) {
        return false;
    }
    remove_map_entry_at((size_t)found);
    return true;
}

bool rkm_material_map_is_borrowed(const MaterialMap *maps, int index) {
    return find_map_entry(maps, index) >= 0;
}

void rkm_material_maps_release(MaterialMap *maps) {
    size_t i = 0;
    while (i < map_entry_count) {
        if (map_entries[i].maps == maps) {
            maps[map_entries[i].index].texture.id = rlGetTextureIdDefault();
            remove_map_entry_at(i);
        } else {
            i++;
        }
    }
}

// raylib keeps the texture passed to SetShapesTexture and draws every shape
// with it until another texture is set.
static unsigned int shapes_texture;

void rkm_shapes_texture_set(unsigned int texture) {
    shapes_texture = texture;
}

bool rkm_texture_in_use(unsigned int texture) {
    if (shapes_texture != 0 && shapes_texture == texture) {
        return true;
    }
    for (size_t i = 0; i < map_entry_count; i++) {
        if (map_entries[i].texture == texture) {
            return true;
        }
    }
    return false;
}

void rkm_resources_reset(void) {
    map_entry_count = 0;
    shapes_texture = 0;
    texture_count = 0;
    render_texture_count = 0;
    has_active_render_texture = false;
    active_shader = 0;
}
