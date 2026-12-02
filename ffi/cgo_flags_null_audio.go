//go:build raylib_memory || raylib_null_audio

package ffi

// Audio uses only miniaudio's null backend, which consumes samples in real
// time without a sound device. Playback then behaves the same on machines
// with and without audio hardware, and tests make no sound.
//
// The memory platform always uses it. The raylib_null_audio build tag selects
// it for the desktop build, for running the tests in a real window without
// sound.

/*
#cgo CFLAGS: -DMA_ENABLE_ONLY_SPECIFIC_BACKENDS -DMA_ENABLE_NULL
*/
import "C"
