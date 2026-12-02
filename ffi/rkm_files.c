// File access hooks.
//
// raylib reads and writes files through LoadFileData, SaveFileData,
// LoadFileText and SaveFileText, and lets a program replace each of them with
// a callback (SetLoadFileDataCallback and the others). Its callbacks receive
// no user data, so the shim installs fixed functions that forward to the
// Kinmokusei callback registered through the generated FFI package
// (handwritten_callbacks.json), with that callback's context.
//
// The generated callbacks return their data in an allocation that must be
// released with the paired release function; raylib frees the data it
// receives with RL_FREE. The loaders therefore copy the result into memory
// from MemAlloc and release the callback's allocation.
//
// An empty result of a loader means that the callback does not provide the
// file: the shim then reads it from the file system, with raylib's own
// implementation. The savers handle every write while they are registered.
//
// One callback of each kind can be registered at a time. Registration and
// removal happen on the main thread, as do the calls that read and write
// files, so the callbacks run on the main thread.

#include <limits.h>
#include <string.h>

#include "rkm_internal.h"
#include "rkm_shim.h"

static struct {
    RkmFileDataLoaderFn fn;
    RkmFileDataLoaderReleaseFn release;
    void *context;
} data_loader;

static struct {
    RkmFileDataSaverFn fn;
    void *context;
} data_saver;

static struct {
    RkmFileTextLoaderFn fn;
    RkmFileTextLoaderReleaseFn release;
    void *context;
} text_loader;

static struct {
    RkmFileTextSaverFn fn;
    void *context;
} text_saver;

static unsigned char *load_file_data(const char *fileName, int *dataSize) {
    *dataSize = 0;
    size_t length = 0;
    uint8_t *data = data_loader.fn(fileName, &length, data_loader.context);
    if (data == NULL || length == 0) {
        if (data != NULL) {
            data_loader.release(data);
        }
        SetLoadFileDataCallback(NULL);
        unsigned char *result = LoadFileData(fileName, dataSize);
        SetLoadFileDataCallback(load_file_data);
        return result;
    }
    unsigned char *copy = NULL;
    if (length <= (size_t)INT_MAX) {
        copy = MemAlloc((unsigned int)length);
    }
    if (copy != NULL) {
        memcpy(copy, data, length);
        *dataSize = (int)length;
    }
    data_loader.release(data);
    return copy;
}

static bool save_file_data(const char *fileName, const void *data, int dataSize) {
    size_t length = dataSize > 0 ? (size_t)dataSize : 0;
    return data_saver.fn(fileName, length > 0 ? data : NULL, length, data_saver.context);
}

static char *load_file_text(const char *fileName) {
    char *text = text_loader.fn(fileName, text_loader.context);
    if (text == NULL || text[0] == '\0') {
        if (text != NULL) {
            text_loader.release(text);
        }
        SetLoadFileTextCallback(NULL);
        char *result = LoadFileText(fileName);
        SetLoadFileTextCallback(load_file_text);
        return result;
    }
    size_t length = strlen(text);
    char *copy = NULL;
    if (length < (size_t)INT_MAX) {
        copy = MemAlloc((unsigned int)length + 1);
    }
    if (copy != NULL) {
        memcpy(copy, text, length + 1);
    }
    text_loader.release(text);
    return copy;
}

static bool save_file_text(const char *fileName, const char *text) {
    return text_saver.fn(fileName, text, text_saver.context);
}

int32_t rkm_file_data_loader_add(RkmFileDataLoaderFn fn, RkmFileDataLoaderReleaseFn release, void *context) {
    RKM_REQUIRE_THREAD();
    if (data_loader.fn != NULL) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    data_loader.fn = fn;
    data_loader.release = release;
    data_loader.context = context;
    SetLoadFileDataCallback(load_file_data);
    return RKM_STATUS_OK;
}

int32_t rkm_file_data_loader_remove(RkmFileDataLoaderFn fn, RkmFileDataLoaderReleaseFn release, void *context) {
    RKM_REQUIRE_THREAD();
    if (data_loader.fn != fn || data_loader.release != release || data_loader.context != context) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    SetLoadFileDataCallback(NULL);
    data_loader.fn = NULL;
    data_loader.release = NULL;
    data_loader.context = NULL;
    return RKM_STATUS_OK;
}

int32_t rkm_file_data_saver_add(RkmFileDataSaverFn fn, void *context) {
    RKM_REQUIRE_THREAD();
    if (data_saver.fn != NULL) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    data_saver.fn = fn;
    data_saver.context = context;
    SetSaveFileDataCallback(save_file_data);
    return RKM_STATUS_OK;
}

int32_t rkm_file_data_saver_remove(RkmFileDataSaverFn fn, void *context) {
    RKM_REQUIRE_THREAD();
    if (data_saver.fn != fn || data_saver.context != context) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    SetSaveFileDataCallback(NULL);
    data_saver.fn = NULL;
    data_saver.context = NULL;
    return RKM_STATUS_OK;
}

int32_t rkm_file_text_loader_add(RkmFileTextLoaderFn fn, RkmFileTextLoaderReleaseFn release, void *context) {
    RKM_REQUIRE_THREAD();
    if (text_loader.fn != NULL) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    text_loader.fn = fn;
    text_loader.release = release;
    text_loader.context = context;
    SetLoadFileTextCallback(load_file_text);
    return RKM_STATUS_OK;
}

int32_t rkm_file_text_loader_remove(RkmFileTextLoaderFn fn, RkmFileTextLoaderReleaseFn release, void *context) {
    RKM_REQUIRE_THREAD();
    if (text_loader.fn != fn || text_loader.release != release || text_loader.context != context) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    SetLoadFileTextCallback(NULL);
    text_loader.fn = NULL;
    text_loader.release = NULL;
    text_loader.context = NULL;
    return RKM_STATUS_OK;
}

int32_t rkm_file_text_saver_add(RkmFileTextSaverFn fn, void *context) {
    RKM_REQUIRE_THREAD();
    if (text_saver.fn != NULL) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    text_saver.fn = fn;
    text_saver.context = context;
    SetSaveFileTextCallback(save_file_text);
    return RKM_STATUS_OK;
}

int32_t rkm_file_text_saver_remove(RkmFileTextSaverFn fn, void *context) {
    RKM_REQUIRE_THREAD();
    if (text_saver.fn != fn || text_saver.context != context) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    SetSaveFileTextCallback(NULL);
    text_saver.fn = NULL;
    text_saver.context = NULL;
    return RKM_STATUS_OK;
}
