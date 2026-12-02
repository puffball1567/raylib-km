// raylib's log output.
//
// SetTraceLogCallback receives raylib's TraceLogCallback, which gets the
// unformatted message and its va_list and no user data. The shim installs a
// fixed function that formats the message and forwards it, with the level,
// to the Kinmokusei callback registered through the generated FFI package
// (handwritten_callbacks.json).
//
// raylib logs from the main thread inside binding calls, and occasionally
// from miniaudio's audio thread. The callback may therefore run on either
// thread, and concurrently. A spinlock guards the registration and counts the
// calls in progress, so that removal returns only after every call that
// started has finished.
//
// TraceLog takes a format string and variadic arguments; the binding passes
// the text as the argument of "%s", so the text is never read as a format.

#include <stdarg.h>
#include <stdio.h>

#include "rkm_internal.h"
#include "rkm_shim.h"

#define RKM_LOG_MESSAGE_SIZE 4096

static struct {
    RkmTraceLogFn fn;
    void *context;
} logger;
static char lock;
static int in_flight;

static void lock_acquire(void) {
    while (__atomic_test_and_set(&lock, __ATOMIC_ACQUIRE)) {
    }
}

static void lock_release(void) {
    __atomic_clear(&lock, __ATOMIC_RELEASE);
}

static void trace_log(int logLevel, const char *text, va_list args) {
    lock_acquire();
    RkmTraceLogFn fn = logger.fn;
    void *context = logger.context;
    if (fn != NULL) {
        __atomic_add_fetch(&in_flight, 1, __ATOMIC_ACQ_REL);
    }
    lock_release();
    if (fn == NULL) {
        return;
    }
    char message[RKM_LOG_MESSAGE_SIZE];
    vsnprintf(message, sizeof message, text, args);
    fn(logLevel, message, context);
    __atomic_sub_fetch(&in_flight, 1, __ATOMIC_ACQ_REL);
}

int32_t rkm_trace_log_add(RkmTraceLogFn fn, void *context) {
    RKM_REQUIRE_THREAD();
    lock_acquire();
    if (logger.fn != NULL) {
        lock_release();
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    logger.fn = fn;
    logger.context = context;
    lock_release();
    SetTraceLogCallback(trace_log);
    return RKM_STATUS_OK;
}

int32_t rkm_trace_log_remove(RkmTraceLogFn fn, void *context) {
    RKM_REQUIRE_THREAD();
    lock_acquire();
    if (logger.fn != fn || logger.context != context) {
        lock_release();
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    logger.fn = NULL;
    logger.context = NULL;
    lock_release();
    SetTraceLogCallback(NULL);
    while (__atomic_load_n(&in_flight, __ATOMIC_ACQUIRE) != 0) {
    }
    return RKM_STATUS_OK;
}

int32_t rkm_TraceLog(int32_t logLevel, const char *text) {
    RKM_REQUIRE_THREAD();
    if (logLevel < LOG_TRACE || logLevel > LOG_FATAL) {
        return RKM_STATUS_INVALID_ARGUMENT;
    }
    TraceLog(logLevel, "%s", text);
    return RKM_STATUS_OK;
}
