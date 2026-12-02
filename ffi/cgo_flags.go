package ffi

// Build settings shared by every configuration. The vendored raylib sources
// are compiled into this package; no system raylib installation is used.

/*
#cgo CFLAGS: -std=gnu99 -Wno-missing-braces -Wno-unused-result
#cgo CFLAGS: -I${SRCDIR}/raylib/src -I${SRCDIR}/raylib/src/external/glfw/include
#cgo linux LDFLAGS: -lm -lpthread -ldl -lrt
#cgo windows LDFLAGS: -lwinmm -lgdi32 -lole32
*/
import "C"
