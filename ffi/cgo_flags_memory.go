//go:build raylib_memory

package ffi

// The raylib_memory build tag selects raylib's memory framebuffer platform
// with the rlsw software renderer. It needs no window system or GPU and is
// used to verify rendering output on headless machines.

// rlsw swaps red and blue on every framebuffer read by default so that its
// output can be blitted to BGRA window surfaces. That swap also applies to
// glReadPixels with GL_RGBA, which makes LoadImageFromScreen return BGRA data
// labeled as RGBA. The memory platform has no window surface, so the swap is
// disabled.
//
// Audio uses only miniaudio's null backend (cgo_flags_null_audio.go).

/*
#cgo CFLAGS: -DPLATFORM_MEMORY -DGRAPHICS_API_OPENGL_SOFTWARE
#cgo CFLAGS: -DRLSW_FRAMEBUFFER_OUTPUT_BGRA=0
*/
import "C"
