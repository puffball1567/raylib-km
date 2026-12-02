//go:build !raylib_spy

package ffi

// SpyTake returns the raylib calls recorded by the raylib_spy build; without
// that build tag nothing is recorded and it returns an empty string.
func SpyTake() string {
	return ""
}
