//go:build !raylib_memory

package ffi

// Desktop builds use the GLFW platform layer with OpenGL 3.3.

/*
#cgo CFLAGS: -DPLATFORM_DESKTOP_GLFW -DGRAPHICS_API_OPENGL_33
#cgo linux CFLAGS: -D_GLFW_X11
#cgo linux LDFLAGS: -lGL -lX11
#cgo darwin CFLAGS: -x objective-c -Wno-deprecated-declarations
#cgo darwin LDFLAGS: -framework OpenGL -framework Cocoa -framework IOKit -framework CoreVideo -framework CoreFoundation -framework QuartzCore
#cgo windows LDFLAGS: -lopengl32
*/
import "C"
