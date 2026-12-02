// Kept separate from the raylib shim: windows.h and raylib.h declare
// conflicting names such as CloseWindow and Rectangle.
#include "rkm_thread.h"

#if defined(_WIN32)
#include <windows.h>

static DWORD bound_thread;
static int has_bound_thread;

void rkm_thread_bind(void) {
    bound_thread = GetCurrentThreadId();
    has_bound_thread = 1;
}

int rkm_thread_is_bound(void) {
    return has_bound_thread && GetCurrentThreadId() == bound_thread;
}
#else
#include <pthread.h>

static pthread_t bound_thread;
static int has_bound_thread;

void rkm_thread_bind(void) {
    bound_thread = pthread_self();
    has_bound_thread = 1;
}

int rkm_thread_is_bound(void) {
    return has_bound_thread && pthread_equal(pthread_self(), bound_thread);
}
#endif
