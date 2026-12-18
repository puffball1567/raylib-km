#ifndef RKM_SHIM_H
#define RKM_SHIM_H

// Checked entry points between the generated cgo package and raylib. This is
// the header named by manifest.json.
//
// Every function returns an int32_t status. Results are written through a
// final out parameter. The shim never passes an unchecked resource or a call
// from an unexpected thread through to raylib.

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "raylib/src/raylib.h"

#define RKM_STATUS_OK 0
// The call was made from a thread other than the bound main thread.
#define RKM_STATUS_WRONG_THREAD 10
// The resource ID is unknown, already released, or of another kind.
#define RKM_STATUS_INVALID_RESOURCE 11
// An argument is outside the range accepted by the binding.
#define RKM_STATUS_INVALID_ARGUMENT 12
// Memory for binding bookkeeping could not be allocated.
#define RKM_STATUS_OUT_OF_MEMORY 13
// The window has not been initialized.
#define RKM_STATUS_NO_WINDOW 14
// A window is already open.
#define RKM_STATUS_WINDOW_ALREADY_OPEN 15
// raylib could not create the window, the graphics context or the audio device.
#define RKM_STATUS_INIT_FAILED 16
// raylib could not load the requested resource.
#define RKM_STATUS_LOAD_FAILED 17
// The audio device has not been initialized.
#define RKM_STATUS_NO_AUDIO_DEVICE 18
// The audio device is already initialized.
#define RKM_STATUS_AUDIO_ALREADY_OPEN 19

// Generated entry points for the raylib API.
#include "rkm_api.h"

// Handwritten entry points.
int32_t rkm_InitWindow(int32_t width, int32_t height, const char *title);
int32_t rkm_InitAudioDevice(void);
int32_t rkm_LoadDirectoryFiles(const char *dirPath, uint8_t **result, size_t *result_length);
int32_t rkm_LoadDirectoryFilesEx(const char *basePath, const char *filter, bool scanSubdirs, uint8_t **result, size_t *result_length);
int32_t rkm_LoadDroppedFiles(uint8_t **result, size_t *result_length);
int32_t rkm_LoadTextLines(const char *text, uint8_t **result, size_t *result_length);
int32_t rkm_TextSplit(const char *text, uint8_t delimiter, uint8_t **result, size_t *result_length);
int32_t rkm_TextJoin(const uint8_t *textList, size_t textList_length, const char *delimiter, char **result);
int32_t rkm_TextCopy(const char *text, char **result);
int32_t rkm_TextAppend(const char *text, const char *append, char **result);
int32_t rkm_GetCodepoint(const char *text, uint64_t *result);
int32_t rkm_GetCodepointNext(const char *text, uint64_t *result);
int32_t rkm_CodepointToUTF8(int32_t codepoint, uint8_t **result, size_t *result_length);
int32_t rkm_LoadImageAnim(const char *fileName, uint64_t **result, size_t *result_length);
int32_t rkm_LoadImageAnimFromMemory(const char *fileType, const uint8_t *fileData, size_t fileData_length, uint64_t **result, size_t *result_length);
void rkm_free_uint64(uint64_t *value);
int32_t rkm_UpdateAudioStreamFloat(uint64_t stream, const float *data, size_t data_length);
int32_t rkm_UpdateAudioStreamInt16(uint64_t stream, const int16_t *data, size_t data_length);
int32_t rkm_UpdateAudioStreamUint8(uint64_t stream, const uint8_t *data, size_t data_length);
int32_t rkm_UpdateSound(uint64_t sound, const float *data, size_t data_length);
int32_t rkm_UpdateTexture(Texture texture, const uint8_t *pixels, size_t pixels_length);
int32_t rkm_UpdateTextureRec(Texture texture, Rectangle rec, const uint8_t *pixels, size_t pixels_length);
int32_t rkm_UpdateCamera(Camera3D camera, int32_t mode, Camera3D *result);
int32_t rkm_UpdateCameraPro(Camera3D camera, Vector3 movement, Vector3 rotation, float zoom, Camera3D *result);
int32_t rkm_CheckCollisionLines(Vector2 startPos1, Vector2 endPos1, Vector2 startPos2, Vector2 endPos2, Vector3 *result);
int32_t rkm_UpdateMeshBuffer(uint64_t mesh, int32_t index, const uint8_t *data, size_t data_length, int32_t offset);
int32_t rkm_LoadMaterials(const char *fileName, uint64_t **result, size_t *result_length);
int32_t rkm_LoadModelAnimations(const char *fileName, uint64_t **result, size_t *result_length);
int32_t rkm_UnloadModelAnimations(uint64_t animation);
int32_t rkm_SetWindowIcons(const uint64_t *images, size_t images_length);
int32_t rkm_GetCodepointPrevious(const char *text, int32_t index, uint64_t *result);
int32_t rkm_GetWindowHandle(uint64_t *result);
int32_t rkm_GetModelAnimationName(uint64_t animation, char **result);
int32_t rkm_SetAutomationEventList(uint64_t list);
int32_t rkm_LoadAutomationEventList(const char *fileName, uint64_t *result);
int32_t rkm_GetAutomationEvents(uint64_t list, int32_t **result, size_t *result_length);
int32_t rkm_PlayAutomationEvent(int32_t frame, int32_t eventType, int32_t param0, int32_t param1, int32_t param2, int32_t param3);
int32_t rkm_LoadVrStereoConfig(int32_t hResolution, int32_t vResolution, const float *values, size_t values_length, float **result, size_t *result_length);
int32_t rkm_BeginVrStereoMode(const float *values, size_t values_length);
int32_t rkm_UnloadVrStereoConfig(const float *values, size_t values_length);
int32_t rkm_GetGlyphInfo(uint64_t font, int32_t codepoint, uint64_t **result, size_t *result_length);
int32_t rkm_LoadFontData(const uint8_t *fileData, size_t fileData_length, int32_t fontSize, const int32_t *codepoints, size_t codepoints_length, int32_t fontType, uint64_t **result, size_t *result_length);
int32_t rkm_GenImageFontAtlas(const uint64_t *images, size_t images_length, const int32_t *values, size_t values_length, int32_t fontSize, int32_t padding, int32_t packMethod, uint64_t **result, size_t *result_length);
int32_t rkm_LoadMusicStreamFromMemory(const char *fileType, const uint8_t *data, size_t data_length, uint64_t *result);
int32_t rkm_LoadSoundAlias(uint64_t source, uint64_t *result);
// File access hooks (rkm_files.c). The function types match the callbacks
// that the generated FFI package declares for handwritten_callbacks.json.
typedef uint8_t *(*RkmFileDataLoaderFn)(const char *fileName, size_t *length, void *context);
typedef void (*RkmFileDataLoaderReleaseFn)(uint8_t *value);
typedef bool (*RkmFileDataSaverFn)(const char *fileName, const uint8_t *data, size_t length, void *context);
typedef char *(*RkmFileTextLoaderFn)(const char *fileName, void *context);
typedef void (*RkmFileTextLoaderReleaseFn)(char *value);
typedef bool (*RkmFileTextSaverFn)(const char *fileName, const char *text, void *context);
int32_t rkm_file_data_loader_add(RkmFileDataLoaderFn fn, RkmFileDataLoaderReleaseFn release, void *context);
int32_t rkm_file_data_loader_remove(RkmFileDataLoaderFn fn, RkmFileDataLoaderReleaseFn release, void *context);
int32_t rkm_file_data_saver_add(RkmFileDataSaverFn fn, void *context);
int32_t rkm_file_data_saver_remove(RkmFileDataSaverFn fn, void *context);
int32_t rkm_file_text_loader_add(RkmFileTextLoaderFn fn, RkmFileTextLoaderReleaseFn release, void *context);
int32_t rkm_file_text_loader_remove(RkmFileTextLoaderFn fn, RkmFileTextLoaderReleaseFn release, void *context);
int32_t rkm_file_text_saver_add(RkmFileTextSaverFn fn, void *context);
int32_t rkm_file_text_saver_remove(RkmFileTextSaverFn fn, void *context);
// Installs the shim's file loaders in raylib; called once at package
// initialization.
void rkm_files_install(void);

// raylib's log output (rkm_log.c).
typedef void (*RkmTraceLogFn)(int32_t logLevel, const char *text, void *context);
int32_t rkm_trace_log_add(RkmTraceLogFn fn, void *context);
int32_t rkm_trace_log_remove(RkmTraceLogFn fn, void *context);
int32_t rkm_TraceLog(int32_t logLevel, const char *text);

// Audio callbacks (rkm_audio_callbacks.c). The stream callbacks take an
// AudioStream handle; the stream processors take a handle and its kind
// (0 AudioStream, 1 Music, 2 Sound).
typedef void (*RkmAudioFloatFn)(float *samples, size_t length, void *context);
typedef void (*RkmAudioInt16Fn)(int16_t *samples, size_t length, void *context);
typedef void (*RkmAudioUint8Fn)(uint8_t *samples, size_t length, void *context);
int32_t rkm_audio_stream_callback_float_add(uint64_t stream, RkmAudioFloatFn fn, void *context);
int32_t rkm_audio_stream_callback_float_remove(uint64_t stream, RkmAudioFloatFn fn, void *context);
int32_t rkm_audio_stream_callback_int16_add(uint64_t stream, RkmAudioInt16Fn fn, void *context);
int32_t rkm_audio_stream_callback_int16_remove(uint64_t stream, RkmAudioInt16Fn fn, void *context);
int32_t rkm_audio_stream_callback_uint8_add(uint64_t stream, RkmAudioUint8Fn fn, void *context);
int32_t rkm_audio_stream_callback_uint8_remove(uint64_t stream, RkmAudioUint8Fn fn, void *context);
int32_t rkm_audio_stream_processor_add(uint64_t target, int32_t kind, RkmAudioFloatFn fn, void *context);
int32_t rkm_audio_stream_processor_remove(uint64_t target, int32_t kind, RkmAudioFloatFn fn, void *context);
int32_t rkm_audio_mixed_processor_add(RkmAudioFloatFn fn, void *context);
int32_t rkm_audio_mixed_processor_remove(RkmAudioFloatFn fn, void *context);

// Audio effects and capture (rkm_audio.c).
int32_t rkm_SetMusicEffects(uint64_t music, const float *values, size_t values_length);
int32_t rkm_ClearMusicEffects(uint64_t music);
int32_t rkm_SetMasterEffects(const float *values, size_t values_length);
int32_t rkm_ClearMasterEffects(void);
int32_t rkm_StartAudioCapture(int32_t frames);
int32_t rkm_StopAudioCapture(void);
int32_t rkm_ReadAudioCapture(float **result, size_t *result_length);
int32_t rkm_UploadMesh(const float *vertices, size_t vertices_length, const float *texcoords, size_t texcoords_length,
                       const float *texcoords2, size_t texcoords2_length, const float *normals, size_t normals_length,
                       const float *tangents, size_t tangents_length, const uint8_t *colors, size_t colors_length,
                       const uint16_t *indices, size_t indices_length, bool dynamic, uint64_t *result);
int32_t rkm_SetMaterialTexture(uint64_t material, int32_t mapType, Texture texture);
int32_t rkm_SetModelMaterialTexture(uint64_t model, int32_t materialIndex, int32_t mapType, Texture texture);
int32_t rkm_GenTextureMipmaps(Texture texture, Texture *result);
int32_t rkm_GetPixelColor(const uint8_t *src, size_t src_length, int32_t format, Color *result);
int32_t rkm_SetPixelColor(Color color, int32_t format, uint8_t **result, size_t *result_length);
int32_t rkm_SetShaderValueFloat(uint64_t shader, int32_t locIndex, const float *values, size_t values_length, int32_t uniformType, int32_t count);
int32_t rkm_SetShaderValueInt(uint64_t shader, int32_t locIndex, const int32_t *values, size_t values_length, int32_t uniformType, int32_t count);
int32_t rkm_SetShaderValueUint(uint64_t shader, int32_t locIndex, const uint32_t *values, size_t values_length, int32_t uniformType, int32_t count);

// Handwritten entry points for rlgl.h, in rkm_rlgl.c.
int32_t rkm_rlLoadRenderBatch(int32_t numBuffers, int32_t bufferElements, uint64_t *result);
int32_t rkm_rlUnloadRenderBatch(uint64_t batch);
int32_t rkm_rlDrawRenderBatch(uint64_t batch);
int32_t rkm_rlSetRenderBatchActive(uint64_t batch);
int32_t rkm_rlSetShader(uint32_t id, const int32_t *locs, size_t locs_length);
int32_t rkm_rlGetShaderLocsDefault(int32_t **result, size_t *result_length);
int32_t rkm_rlMultMatrixf(const float *matf, size_t matf_length);
int32_t rkm_rlSetVertexAttributeDefault(int32_t locIndex, const float *value, size_t value_length, int32_t attribType);
int32_t rkm_rlDrawVertexArrayElements(int32_t offset, int32_t count);
int32_t rkm_rlDrawVertexArrayElementsInstanced(int32_t offset, int32_t count, int32_t instances);
int32_t rkm_rlLoadTexture(const uint8_t *data, size_t data_length, int32_t width, int32_t height, int32_t format, int32_t mipmapCount, uint32_t *result);
int32_t rkm_rlLoadTextureCubemap(const uint8_t *data, size_t data_length, int32_t size, int32_t format, int32_t mipmapCount, uint32_t *result);
int32_t rkm_rlUpdateTexture(uint32_t id, int32_t offsetX, int32_t offsetY, int32_t width, int32_t height, int32_t format, const uint8_t *data, size_t data_length);
int32_t rkm_rlGetGlTextureFormats(int32_t format, uint32_t **result, size_t *result_length);
int32_t rkm_rlGenTextureMipmaps(uint32_t id, int32_t width, int32_t height, int32_t format, int32_t *result);
int32_t rkm_rlReadTexturePixels(uint32_t id, int32_t width, int32_t height, int32_t format, uint8_t **result, size_t *result_length);
int32_t rkm_rlReadScreenPixels(int32_t width, int32_t height, uint8_t **result, size_t *result_length);
int32_t rkm_rlCopyFramebuffer(int32_t x, int32_t y, int32_t width, int32_t height, int32_t format, uint8_t **result, size_t *result_length);
int32_t rkm_rlSetUniform(int32_t locIndex, const float *value, size_t value_length, int32_t uniformType, int32_t count);
int32_t rkm_rlSetUniformInt(int32_t locIndex, const int32_t *value, size_t value_length, int32_t uniformType, int32_t count);
int32_t rkm_rlSetUniformUint(int32_t locIndex, const uint32_t *value, size_t value_length, int32_t uniformType, int32_t count);
int32_t rkm_rlLoadShaderBuffer(const uint8_t *data, size_t data_length, int32_t usageHint, uint32_t *result);
int32_t rkm_rlReadShaderBuffer(uint32_t id, uint32_t count, uint32_t offset, uint8_t **result, size_t *result_length);

// Release functions for owned results, named by manifest.json.
void rkm_free_text(char *value);
void rkm_free_bytes(uint8_t *value);
void rkm_free_int32(int32_t *value);
void rkm_free_uint32(uint32_t *value);
void rkm_free_float32(float *value);
void rkm_free_Color(Color *value);
void rkm_unload_file_data(uint8_t *value);
void rkm_unload_file_text(char *value);
void rkm_unload_image_colors(Color *value);
void rkm_unload_image_palette(Color *value);
void rkm_unload_random_sequence(int32_t *value);
void rkm_unload_codepoints(int32_t *value);
void rkm_unload_utf8(char *value);
void rkm_unload_wave_samples(float *value);

#endif
