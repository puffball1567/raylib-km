package ffi

/*
#include "rkm_thread.h"
*/
import "C"

import "runtime"

// raylib must be called from the thread that created its window, and macOS
// requires that thread to be the process main thread. Package initialization
// runs on the main goroutine, so locking it here keeps the program's main
// function on the main thread. The shim rejects raylib calls from any other
// thread.
func init() {
	runtime.LockOSThread()
	C.rkm_thread_bind()
}
