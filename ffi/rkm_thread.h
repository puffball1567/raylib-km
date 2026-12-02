#ifndef RKM_THREAD_H
#define RKM_THREAD_H

// Records the calling thread as the only thread allowed to call raylib.
// Called once during Go package initialization, after the main goroutine has
// been locked to the process main thread.
void rkm_thread_bind(void);

// Returns nonzero when the calling thread is the bound thread.
int rkm_thread_is_bound(void);

#endif
