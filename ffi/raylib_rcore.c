// Compiles the vendored raylib rcore module as part of this package.

// raylib 6.2's memory platform reads the clock only on Windows, Linux, the
// BSDs and Emscripten. On macOS its GetTime always returns 0, so WaitTime and
// the frame limiter of EndDrawing wait forever. For that configuration the
// binding supplies the clock without changing raylib's sources:
//
// - The function-like macros turn raylib's definitions, `GetTime(void)` and
//   `InitTimer(void)`, into differently named functions, and their calls,
//   `GetTime()` and `InitTimer()`, into calls of the functions below.
// - rkm_memory_init_timer clears the start time before raylib's InitTimer,
//   which InitWindow calls, so GetTime counts from each InitWindow as on the
//   other systems.
#if defined(__APPLE__) && defined(PLATFORM_MEMORY)
#include <time.h>
static double rkm_memory_time(void);
static void rkm_memory_init_timer(void);
#define GetTime(...) RKM_GETTIME_##__VA_ARGS__
#define RKM_GETTIME_ rkm_memory_time()
#define RKM_GETTIME_void rkm_memory_unused_GetTime(void)
#define InitTimer(...) RKM_INITTIMER_##__VA_ARGS__
#define RKM_INITTIMER_ rkm_memory_init_timer()
#define RKM_INITTIMER_void rkm_memory_raylib_InitTimer(void)
#endif

#include "raylib/src/rcore.c"

#if defined(__APPLE__) && defined(PLATFORM_MEMORY)
#undef GetTime
#undef InitTimer

// Seconds since the first call after rkm_memory_init_timer. raylib's
// InitTimer makes that call.
static double rkm_memory_time(void) {
    struct timespec now = { 0 };
    clock_gettime(CLOCK_MONOTONIC, &now);
    unsigned long long nanoseconds = (unsigned long long)now.tv_sec*1000000000ULL + (unsigned long long)now.tv_nsec;
    if (CORE.Time.base == 0) {
        CORE.Time.base = nanoseconds;
    }
    return (double)(nanoseconds - CORE.Time.base)*1e-9;
}

static void rkm_memory_init_timer(void) {
    CORE.Time.base = 0;
    rkm_memory_raylib_InitTimer();
}

double GetTime(void) {
    return rkm_memory_time();
}
#endif
