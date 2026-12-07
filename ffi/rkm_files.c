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
// file: the shim then reads it from the file system. The savers handle every
// write while they are registered.
//
// The loaders stay installed even without a registered callback, so raylib
// never reads files with its own LoadFileData and LoadFileText. Those size the
// buffer with ftell, which is meaningless for a directory: LoadFileText then
// allocates one byte and asks fread for 4 GiB. The shim's reader accepts only
// regular files, sizes the buffer from fstat and reads at most that much,
// logging the same messages as raylib.
//
// One callback of each kind can be registered at a time. Registration and
// removal happen on the main thread, as do the calls that read and write
// files, so the callbacks run on the main thread.

#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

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

// Reads a regular file. Text is read in text mode, which on Windows converts
// CRLF to LF and so can return fewer bytes than the file holds, and is
// terminated with NUL. Returns NULL for files that cannot be opened, are not
// regular files, are empty or are larger than INT_MAX bytes.
static unsigned char *read_file(const char *fileName, bool text, int *dataSize) {
    *dataSize = 0;
    const char *kind = text ? "text file" : "file";
    FILE *file = fopen(fileName, text ? "rt" : "rb");
    if (file == NULL) {
        TraceLog(LOG_WARNING, "FILEIO: [%s] Failed to open %s", fileName, kind);
        return NULL;
    }
    struct stat info;
    if (fstat(fileno(file), &info) != 0 || !S_ISREG(info.st_mode) || info.st_size <= 0 ||
        info.st_size > (text ? INT_MAX - 1 : INT_MAX)) {
        TraceLog(LOG_WARNING, "FILEIO: [%s] Failed to read %s", fileName, kind);
        fclose(file);
        return NULL;
    }
    size_t size = (size_t)info.st_size;
    unsigned char *data = MemAlloc((unsigned int)(text ? size + 1 : size));
    if (data == NULL) {
        TraceLog(LOG_WARNING, "FILEIO: [%s] Failed to allocated memory for file reading", fileName);
        fclose(file);
        return NULL;
    }
    size_t count = fread(data, 1, size, file);
    fclose(file);
    if (text) {
        data[count] = '\0';
        TraceLog(LOG_INFO, "FILEIO: [%s] Text file loaded successfully", fileName);
    } else if (count != size) {
        TraceLog(LOG_WARNING, "FILEIO: [%s] File partially loaded (%i bytes out of %i)", fileName, (int)count, (int)size);
    } else {
        TraceLog(LOG_INFO, "FILEIO: [%s] File loaded successfully", fileName);
    }
    *dataSize = (int)count;
    return data;
}

static unsigned char *load_file_data(const char *fileName, int *dataSize) {
    *dataSize = 0;
    if (data_loader.fn == NULL) {
        return read_file(fileName, false, dataSize);
    }
    size_t length = 0;
    uint8_t *data = data_loader.fn(fileName, &length, data_loader.context);
    if (data == NULL || length == 0) {
        if (data != NULL) {
            data_loader.release(data);
        }
        return read_file(fileName, false, dataSize);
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
    if (text_loader.fn == NULL) {
        int size = 0;
        return (char *)read_file(fileName, true, &size);
    }
    char *text = text_loader.fn(fileName, text_loader.context);
    if (text == NULL || text[0] == '\0') {
        if (text != NULL) {
            text_loader.release(text);
        }
        int size = 0;
        return (char *)read_file(fileName, true, &size);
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
    return RKM_STATUS_OK;
}

int32_t rkm_file_data_loader_remove(RkmFileDataLoaderFn fn, RkmFileDataLoaderReleaseFn release, void *context) {
    RKM_REQUIRE_THREAD();
    if (data_loader.fn != fn || data_loader.release != release || data_loader.context != context) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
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
    return RKM_STATUS_OK;
}

int32_t rkm_file_text_loader_remove(RkmFileTextLoaderFn fn, RkmFileTextLoaderReleaseFn release, void *context) {
    RKM_REQUIRE_THREAD();
    if (text_loader.fn != fn || text_loader.release != release || text_loader.context != context) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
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

void rkm_files_install(void) {
    SetLoadFileDataCallback(load_file_data);
    SetLoadFileTextCallback(load_file_text);
}
