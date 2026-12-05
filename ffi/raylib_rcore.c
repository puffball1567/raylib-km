// Compiles the vendored raylib rcore module as part of this package.

// raylib 6.2's memory platform reads the clock only on Windows, Linux, the
// BSDs and Emscripten. On macOS its GetTime always returns 0, so WaitTime and
// the frame limiter of EndDrawing wait forever. For that configuration the
// binding supplies GetTime: the function-like macro turns raylib's definition,
// `GetTime(void)`, into an unused function and its calls, `GetTime()`, into
// calls of rkm_memory_time.
#if defined(__APPLE__) && defined(PLATFORM_MEMORY)
#include <time.h>
static double rkm_memory_time(void);
#define GetTime(...) RKM_GETTIME_##__VA_ARGS__
#define RKM_GETTIME_ rkm_memory_time()
#define RKM_GETTIME_void rkm_memory_unused_GetTime(void)
#endif

#include "raylib/src/rcore.c"

#if defined(__APPLE__) && defined(PLATFORM_MEMORY)
#undef GetTime

// Seconds since the first call, which InitWindow makes through InitTimer.
static double rkm_memory_time(void) {
    struct timespec now = { 0 };
    clock_gettime(CLOCK_MONOTONIC, &now);
    unsigned long long nanoseconds = (unsigned long long)now.tv_sec*1000000000ULL + (unsigned long long)now.tv_nsec;
    if (CORE.Time.base == 0) {
        CORE.Time.base = nanoseconds;
    }
    return (double)(nanoseconds - CORE.Time.base)*1e-9;
}

double GetTime(void) {
    return rkm_memory_time();
}
#endif
