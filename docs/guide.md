# Guide

raylib-km follows raylib's C API closely, so raylib's
[cheatsheet](https://www.raylib.com/cheatsheet/cheatsheet.html) and
[examples](https://www.raylib.com/examples.html) apply. This guide covers
where the binding differs and why.

## From C to Kinmokusei

| C | Kinmokusei |
|---|---|
| `DrawText(...)` | `drawText(...)` |
| `int`, `unsigned int`, `float`, `double`, `bool`, `unsigned char` | `int32`, `uint32`, `float32`, `float64`, `boolean`, `byte` |
| `const char *` | `bstring` (see [Text](#text)) |
| `(Vector2){ 10, 20 }` | `Vector2 { x: 10, y: 20 }` |
| `RAYWHITE`, `PI`, `DEG2RAD` | the same names |
| `KEY_SPACE`, `MOUSE_BUTTON_LEFT`, `BLEND_ALPHA` | `KeyboardKey.Space`, `MouseButton.Left`, `BlendMode.Alpha` |
| `FLAG_WINDOW_RESIZABLE \| FLAG_VSYNC_HINT` | `ConfigFlags.WindowResizable \| ConfigFlags.VsyncHint` |
| `Image image = LoadImage(path)` | `const image = loadImage(path)?` (see [Errors](#errors)) |
| `UnloadImage(image)` | `image.close()` or `unloadImage(image)` |
| `image.width` | `image.width()` |
| `DrawLineStrip(points, count, color)` | `drawLineStrip(points, color)` (see [Arrays](#arrays)) |
| `UpdateCamera(&camera, mode)` | `camera = updateCamera(camera, mode)` |

Parameters that take an enum have the enum type, such as
`isKeyDown(key: KeyboardKey)`. Functions with more than one result return a
struct, such as `getCodepoint` returning `DecodedCodepoint`, and
`checkCollisionLines` returning `LineCollision`.

A few functions have one variant per element type, such as
`setShaderValue`, `setShaderValueInt` and `setShaderValueUint`. The
[API reference](api/index.md) lists them with their raylib function, and
lists the functions the binding adds, such as the audio effects, on their
own page.

## Errors

The binding separates two kinds of failure.

| Kind | Examples | How it is reported |
|---|---|---|
| Incorrect use | A call from another goroutine; a released resource; drawing before `initWindow`; NaN or infinite coordinates; an out-of-range key, button or monitor; text containing NUL | `RaylibError` is thrown. The message names the raylib function and the reason |
| Failures that correct programs must handle | Creating the window or opening the audio device; loading a file | A `Result` is returned |

Drawing functions called every frame therefore need no error handling. Load
functions return `Result`, so a failed load is not mistaken for an empty
resource as it can be in C, where raylib logs the failure and returns a zero
value:

```ts
const texture = loadTexture("assets/player.png")?;
```

## Threads

raylib must be called from the thread that created the window, and on macOS
that must be the process's main thread. The binding locks the main goroutine
to the main thread when the program starts. Run the game loop in `main` and
call raylib-km only from there; calls from other goroutines throw
`RaylibError`.

## Resources

Resources that raylib owns through pointers are classes: `Image`, `Wave`,
`Sound`, `Music`, `AudioStream`, `Font`, `Shader`, `Mesh`, `Material`,
`Model`, `ModelAnimation` and `AutomationEventList`.

- Release a resource with `close()` or the matching raylib function, such as
  `unloadImage`. Using it afterwards, or releasing it twice, throws
  `RaylibError`.
- Read fields with accessor methods: `image.width()`, `image.format()`.
  Fields that raylib reads on each call and programs set have setters, such as
  `music.setLooping(false)`.
- The binding checks every resource on every call, so a released or forged
  handle never reaches raylib.
- `closeWindow` releases the fonts, shaders, meshes, materials and models that
  are still open, and `closeAudioDevice` releases the sounds and music
  streams. Their objects stay invalid if the window or device is opened again.
- `loadModelFromMesh` moves the mesh into the model; the mesh object becomes
  invalid and the model releases the data.
- `Texture` and `RenderTexture` are plain structs, as in C, but the binding
  records every texture it returns and accepts only those, unchanged. A texture
  cannot be released while it is the shapes texture, the target of
  `beginTextureMode`, or set on a material map.
- `setMaterialTexture` and `setModelMaterialTexture` leave the texture owned
  by the program. When the material or model is released, the binding restores
  the default texture first, so the program's texture is not released twice.
- `loadSoundAlias` returns a `Sound` that shares the source's samples. The
  source and its aliases can be closed in any order.

## Text

Text arguments and results are `bstring`, because raylib treats text as
bytes and does not check UTF-8. A `string` can be passed where a `bstring` is
expected. To get verified text from a result, convert it with `string(raw)`,
which returns a `Result`.

Text containing a NUL byte is rejected. raylib's fixed-size text buffers are
checked before the call: functions such as `textSplit`, `textJoin` and
`textInsert` reject text that raylib would silently truncate.

### Text formatting

`textFormat` formats with Kinmokusei's `fmt.Sprintf` and does not call
raylib, because C variadic arguments cannot be passed through the binding.
The verbs are those of `fmt.Sprintf`, not C's `printf`. This also means a
mismatched argument produces a visible marker instead of undefined behavior,
the result is never truncated at 1024 bytes, and it is not overwritten by
later calls.

| Format | C `printf` | `textFormat` |
|---|---|---|
| `%d %o %x %X %s %e %E %g %G %%`, width, precision, flags `- + space 0 #`, `*` | | The same |
| `%i`, `%02i` | `42`, `07` | `%!i(int=42)`; write `%d` |
| `%u` | Unsigned (`-1` prints `4294967295`) | `%!u(...)`; write `%d` (`-1` prints `-1`) |
| Length modifiers: `%ld %lld %hd %hhd %zu %lf %Lf` | Formatted at the type's width | `%!l(int=42)d` and similar; leave the modifier out |
| Positional `%2$s` | The second argument | An error marker; write `%[2]s` |
| `%a %A` | Hexadecimal floating point | An error marker |
| Infinity, NaN | `inf`, `INF`, `-nan` | `+Inf`, `NaN` |
| `%#x` of 0 | `0` | `0x0` |
| `%c` of a value of 0x80 or more | One byte | The character, encoded as UTF-8 |
| `%p`, `%n` | A pointer; the byte count written | Not used: the API has no pointers |
| Mismatched or missing argument | Undefined behavior | `%!d(float64=2.5)`, `%!d(MISSING)` |
| Extra argument | Ignored | `%!(EXTRA int=2)` is appended |
| `%v %q %t %b %U %T`, `%[n]` | Not available | Available |

Arguments are `interface{}` values, so a nullable value must be checked for
null before it is passed.

### Values as text

Every struct, class and enum of raylib-km has a `String()` method, so `%v`,
`%s` and `%+v` print values readably:

| Value | Text |
|---|---|
| A struct | `Vector2{x: 1.5, y: 2}`; nested structs in the same form |
| A resource | Its fields: `Image{width: 4, height: 2, mipmaps: 1, format: UncompressedR8g8b8a8}`; `Image(closed)` once released |
| A callback registration | `AudioCallback{error: null}`; `AudioCallback(closed)` once closed |
| An enum | The member name: `Space`. `%d` prints the number. A value matching no member prints as `KeyboardKey(9999)` |
| `ConfigFlags`, `Gesture` | The flags joined with `\|`: `WindowResizable\|WindowHidden`. Zero and unknown bits print as `ConfigFlags(5)` |

Arrays of unbounded length, such as those of `MeshData`, print their length
only. `Quaternion` is an alias of `Vector4` and prints as `Vector4{...}`.

## Arrays

Functions that take a pointer and a count in C take an array:
`drawTriangleFan(points: Vector2[], color: Color)`. The count is the array's
length, so the two cannot disagree. Arrays are limited to 2^20 elements, and
floating-point elements must be finite.

Results that raylib allocates, such as `loadFileData`, `loadCodepoints` and
`loadDirectoryFiles`, are copied into Kinmokusei arrays and raylib's memory
is released immediately. There is no `unloadFileData` to call.

Untyped C buffers become typed arrays: `updateTexture` takes `byte[]` and
checks that it is exactly the size of the texture in its pixel format;
`updateAudioStream` has one function per sample type.

## Argument checks

Besides resources, the binding checks arguments that would make raylib crash
or behave undefinedly, before calling raylib:

- NaN and infinity in every floating-point argument and struct field.
- Indices into raylib's state arrays: keys, mouse and gamepad buttons, gamepad
  axes, touch points, monitors.
- Sizes that raylib computes in 32-bit integers, such as image and wave
  sizes, and the segment, side, ring and slice counts of shapes and meshes.
- Path lengths, which raylib copies into fixed buffers (256 bytes on Windows,
  4096 elsewhere).
- Function-specific limits, listed in the notes of the
  [API reference](api/index.md) and in [known issues](known-issues.md).

Coordinates are not limited, because correct programs can have large values,
such as accumulated rotation angles. The binding does not check the contents
of files and data that raylib parses, such as images, sounds and fonts beyond
their table layout. Do not load untrusted files.

## Callbacks

Callbacks are registered with a function and return an object whose `close()`
removes the registration. `callbackError()` returns the first failure of the
callback, such as an exception it threw; after a failure the callback is not
called again.

| Functions | Callback runs on | Notes |
|---|---|---|
| `setLoadFileDataCallback`, `setSaveFileDataCallback`, `setLoadFileTextCallback`, `setSaveFileTextCallback` | The main thread, inside the raylib-km call that reads or writes the file | Returning an empty result from a load callback falls back to the file system. Music streams read files directly |
| `setTraceLogCallback` | The main thread or the audio thread, possibly at the same time | Receives the level and the formatted message |
| `setAudioStreamCallback` and its typed variants, `attachAudioStreamProcessor`, `attachMusicStreamProcessor`, `attachSoundStreamProcessor`, `attachAudioMixedProcessor` | The audio thread | Up to 16 stream callbacks, 16 stream processors and 8 mixed processors at a time |

A callback must not call raylib-km functions: the binding serializes calls, so
such a call blocks forever. Releasing a stream detaches its callbacks and
processors first.

## Vector math

raylib's companion headers `raymath.h` and `rcamera.h` are modules of the
package, with all of their functions; `rlgl.h` is the module described in
[rlgl](#rlgl).

- [`raylib-km/raymath`](api/raymath.md): vector, matrix and quaternion math.
- [`raylib-km/rcamera`](api/rcamera.md): moving and rotating a `Camera3D`.

<<< @/snippets/vector-math/steer.km{ts}

They are written in Kinmokusei and do not call raylib, so they also work
before `initWindow`, on any goroutine and in browser builds. Their results
are compared with those of raylib's C functions in CI.

| C | Kinmokusei |
|---|---|
| `Vector2Add(a, b)` | `vector2Add(a, b)` |
| `CameraYaw(&camera, angle, true)` | `camera = cameraYaw(camera, angle, true)` |
| `Vector3OrthoNormalize(&a, &b)` | `[a, b] = vector3OrthoNormalize(a, b)` |
| `QuaternionToAxisAngle(q, &axis, &angle)` | `const [axis, angle] = quaternionToAxisAngle(q)` |
| `MatrixDecompose(m, &t, &r, &s)` | `const [t, r, s] = matrixDecompose(m)` |
| `Vector3ToFloatV(v).v` | `vector3ToFloatV(v)`, a `float32[]` for `setShaderValue` |

Conditions such as `vector2Equals` return `boolean`.

## rlgl

[`raylib-km/rlgl`](api/rlgl.md) is raylib's OpenGL abstraction layer,
`rlgl.h`, for drawing below raylib's shapes and models: immediate-mode
vertices, matrices, vertex buffers, shaders and framebuffers. The functions
and constants keep rlgl's names.

```ts
import { RL_QUADS, rlBegin, rlColor4ub, rlEnd, rlVertex2f } from "raylib-km/rlgl";

rlBegin(RL_QUADS);
rlColor4ub(190, 33, 55, 255);
rlVertex2f(10, 10);
rlVertex2f(10, 30);
rlVertex2f(30, 30);
rlVertex2f(30, 10);
rlEnd();
```

The binding checks rlgl's calls as it checks raylib's: they need an open
window and the main goroutine, and arguments that would make rlgl read or
write out of bounds throw `RaylibError`. Data crosses as slices, so the binding
knows their lengths:

| C | Kinmokusei |
|---|---|
| `rlLoadVertexBuffer(vertices, sizeof(vertices), false)` | `rlLoadVertexBuffer(float32Bytes(vertices), false)` |
| `rlLoadTexture(pixels, w, h, format, 1)` | `rlLoadTexture(pixels, w, h, format, 1)`, with `pixels` a `byte[]` of the texture's size |
| `rlSetUniform(loc, &value, RL_SHADER_UNIFORM_VEC4, 1)` | `rlSetUniform(loc, [r, g, b, a], ShaderUniformDataType.Vec4, 1)` |
| `rlRenderBatch batch = rlLoadRenderBatch(1, 1024)` | `const batch = rlLoadRenderBatch(1, 1024)`, released with `batch.close()` |
| `rlSetRenderBatchActive(NULL)` | `rlSetRenderBatchActive(null)` |

IDs of OpenGL objects, such as textures, buffers and shaders, are passed to
OpenGL as they are, like vertex counts and offsets. OpenGL reports mistakes in
them as errors, which `rlCheckErrors` logs. `rlglInit`, `rlglClose`,
`rlLoadExtensions` and `rlGetProcAddress` are not exposed: `initWindow` and
`closeWindow` set rlgl up and close it. The [coverage table](coverage.md#rlgl-functions)
lists every function. Browser builds use OpenGL ES 2.0, where rlgl leaves out
what it lacks, such as compute shaders.

## Audio effects and capture

raylib-km adds audio processing that runs on the audio thread:

- `setMusicEffects` and `setMasterEffects` apply `AudioEffects` (a low-pass
  and a high-pass filter and a feedback delay) to a music stream or to the
  final mix. Changes take effect with the next block of samples, so they can
  change every frame.
- `startAudioCapture(frames)` keeps the most recent frames of the final mix;
  `readAudioCapture` returns them as interleaved stereo `float32[]`.

## Build configurations

The FFI module selects raylib's platform with Go build tags.

| Configuration | Go build tags | raylib platform |
|---|---|---|
| Default | none | GLFW with OpenGL 3.3 |
| Memory | `raylib_memory` | raylib's memory framebuffer with the software renderer. Audio uses miniaudio's null backend |
| Silent | `raylib_null_audio` | GLFW with OpenGL 3.3. Audio uses the null backend and plays nothing |

The memory configuration needs no window system, GPU or sound device, which
makes it suitable for tests in CI: draw a frame, then read it back with
`loadImageFromScreen` and compare pixels. The software renderer does not run
shaders and ignores some state, such as blend modes and texture wrapping; the
[coverage table](coverage.md) notes each affected function.

To build with tags, convert the program with `keika emit-go` and build it
with `go build -tags raylib_memory`. `scripts/test.sh` in the repository does
this for the binding's own tests.

## Platforms

raylib-km builds raylib for [Linux](platforms/linux.md) (X11),
[macOS](platforms/macos.md) and [Windows](platforms/windows.md), and for
[web browsers](web.md). Each page describes the build, sharing the program and
how that platform is tested. raylib also runs on Android, which raylib-km does not build for.
raylib 6.2 lists no iOS platform.
