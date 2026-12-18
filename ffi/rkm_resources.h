#ifndef RKM_RESOURCES_H
#define RKM_RESOURCES_H

// Registry of GPU resources that raylib passes around as plain structs.
//
// Texture and RenderTexture values hold GPU object IDs. raylib trusts those
// IDs, and the software renderer indexes internal arrays with them, so a
// forged or released value can corrupt memory. The shim registers every value
// it hands out and accepts only values identical to a registered one.

#include <stdbool.h>
#include <stdint.h>

#include "raylib/src/raylib.h"

// Reports whether the value was handed out by the binding and not released.
bool rkm_texture_is_live(Texture texture);
bool rkm_render_texture_is_live(RenderTexture target);
// Reports whether a texture with the given OpenGL ID is registered and every
// registered texture with the ID has the size.
bool rkm_texture_size_is(unsigned int id, int width, int height);

// Registers a value returned by raylib. Owned values may be released through
// the binding; borrowed values belong to raylib. Returns a status code.
int32_t rkm_register_texture(Texture texture, bool owned);
int32_t rkm_register_render_texture(RenderTexture target, bool owned);

// Removes an owned value from the registry before it is unloaded. Returns
// RKM_STATUS_INVALID_RESOURCE for unknown or borrowed values and
// RKM_STATUS_INVALID_ARGUMENT for a render texture that is the active target
// and for a texture that a material map shows.
int32_t rkm_release_texture(Texture texture);
int32_t rkm_release_render_texture(RenderTexture target);

// Replaces the registered value of an owned texture with an updated copy of
// it, for functions that change fields of the texture such as its mipmap
// count. Returns RKM_STATUS_INVALID_RESOURCE for unknown or borrowed values.
bool rkm_texture_is_owned(Texture texture);
int32_t rkm_replace_texture(Texture texture, Texture updated);

// Tracks the render texture selected by BeginTextureMode.
void rkm_render_texture_activate(RenderTexture target);
void rkm_render_texture_deactivate(void);

// Tracks the shader selected by BeginShaderMode, by handle. raylib keeps the
// shader's location array while the shader is active, so the active shader
// must not be unloaded.
void rkm_shader_mode_begin(uint64_t shader);
void rkm_shader_mode_end(void);
bool rkm_shader_mode_is(uint64_t shader);

// Material maps that show a texture handed out by the binding. raylib's
// UnloadMaterial and UnloadModel unload every texture of a material except
// raylib's default texture, so the shim records the maps that only borrow a
// texture, refuses to release a texture while a map shows it, and resets those
// maps to the default texture before the material is unloaded.
//
// Records that maps[index] shows the texture with the given ID, replacing any
// earlier record for the same map. Returns a status code.
int32_t rkm_material_map_attach(const MaterialMap *maps, int index, unsigned int texture);
// Forgets the record for maps[index]. Returns whether there was one.
bool rkm_material_map_detach(const MaterialMap *maps, int index);
// Reports whether maps[index] borrows its texture.
bool rkm_material_map_is_borrowed(const MaterialMap *maps, int index);
// Resets every borrowing map of the array to the default texture and forgets
// the records, before raylib unloads the material.
void rkm_material_maps_release(MaterialMap *maps);
// Records the texture that SetShapesTexture gave raylib for drawing shapes,
// or 0 when raylib uses its default texture again.
void rkm_shapes_texture_set(unsigned int texture);
// Reports whether a material map or the shape drawing shows the texture with
// the given ID.
bool rkm_texture_in_use(unsigned int texture);

// Forgets every value. Called when the window and its graphics context close.
void rkm_resources_reset(void);

#endif
