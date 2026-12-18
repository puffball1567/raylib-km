package ffi

/*
#include "rkm_shim.h"
*/
import "C"

import (
	"errors"
	"fmt"
	"strings"
)

// raylib reads files through the shim's loaders, which accept only regular
// files (rkm_files.c).
func init() {
	C.rkm_files_install()
}

// Status codes reported by the checked shim. The values come from
// rkm_shim.h so that the C and Go definitions cannot diverge.
const (
	StatusWrongThread       = int32(C.RKM_STATUS_WRONG_THREAD)
	StatusInvalidResource   = int32(C.RKM_STATUS_INVALID_RESOURCE)
	StatusInvalidArgument   = int32(C.RKM_STATUS_INVALID_ARGUMENT)
	StatusOutOfMemory       = int32(C.RKM_STATUS_OUT_OF_MEMORY)
	StatusNoWindow          = int32(C.RKM_STATUS_NO_WINDOW)
	StatusWindowAlreadyOpen = int32(C.RKM_STATUS_WINDOW_ALREADY_OPEN)
	StatusInitFailed        = int32(C.RKM_STATUS_INIT_FAILED)
	StatusLoadFailed        = int32(C.RKM_STATUS_LOAD_FAILED)
	StatusNoAudioDevice     = int32(C.RKM_STATUS_NO_AUDIO_DEVICE)
	StatusAudioAlreadyOpen  = int32(C.RKM_STATUS_AUDIO_ALREADY_OPEN)
)

// HasStatus reports whether err was returned by the shim with the given status.
func HasStatus(err error, code int32) bool {
	var status *StatusError
	return errors.As(err, &status) && status.Code == code
}

// Describe returns a message for an error returned by this package.
func Describe(err error) string {
	var status *StatusError
	if !errors.As(err, &status) {
		return err.Error()
	}
	var reason string
	switch status.Code {
	case StatusWrongThread:
		reason = "raylib must be called from the main goroutine"
	case StatusInvalidResource:
		reason = "the resource has been released or does not belong to this call"
	case StatusInvalidArgument:
		reason = "an argument is outside the accepted range"
	case StatusOutOfMemory:
		reason = "memory could not be allocated"
	case StatusNoWindow:
		reason = "the window has not been initialized"
	case StatusWindowAlreadyOpen:
		reason = "a window is already open"
	case StatusInitFailed:
		reason = "the window, graphics context or audio device could not be created"
	case StatusLoadFailed:
		reason = "the resource could not be loaded"
	case StatusNoAudioDevice:
		reason = "the audio device has not been initialized"
	case StatusAudioAlreadyOpen:
		reason = "the audio device is already initialized"
	default:
		reason = fmt.Sprintf("unknown status %d", status.Code)
	}
	// rlgl's functions start with a lowercase rl, which Go names cannot.
	name := status.Function
	if strings.HasPrefix(name, "Rl") {
		name = "rl" + name[2:]
	}
	return name + ": " + reason
}
