//go:build raylib_spy

package ffi

// The raylib_spy build tag records every raylib call made by the C shim
// (rkm_spy_log.h), for the convention tests in tests/spy. It is used with
// the raylib_memory tag.

/*
#cgo CFLAGS: -DRKM_SPY
#include "rkm_spy_log.h"
*/
import "C"

// SpyTake returns the raylib calls recorded since the previous call, one per
// line, and clears the record.
func SpyTake() string {
	kinmokuseiCFFIMutex.Lock()
	defer kinmokuseiCFFIMutex.Unlock()
	return C.GoString(C.rkm_spy_take())
}
