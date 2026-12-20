# Known raylib 6.2 issues

raylib-km includes raylib 6.2 unmodified. Where raylib would crash, corrupt
memory or behave undefinedly for some arguments, the binding checks the
arguments first or does the work itself. Where raylib returns a surprising but
harmless result, the binding returns it unchanged and notes it here and in
the [API reference](api/index.md).

The binding guarantees that the values it passes do not cause crashes or
undefined behavior. It does not check the contents of files and data that
raylib parses (images, sounds, fonts beyond their table layout). Malformed
files can still reach raylib bugs; do not load untrusted files.

## Handled by the binding

| Functions | raylib 6.2 behavior | raylib-km |
|---|---|---|
| `LoadFileText`, `LoadFileData` and every function that loads a file | Sizes the buffer with `ftell`, which is meaningless for a directory: `LoadFileText` allocates one byte and asks `fread` for 4 GiB | Reads files itself, accepting only regular files and sizing the buffer from the file system |
| `GetDirectoryPath` | Reads out of bounds for empty text; overflows a static buffer for long paths | Rejects empty text and long paths |
| `IsGamepadButtonPressed`, `GetTouchPosition` and other input functions | Negative indices read out of bounds | Checks indices |
| `LoadImageRaw` | The header size check overflows `int`, so a large header size reads out of bounds | Checks sizes in 64 bits |
| `ExportDataAsCode`, `ExportImageAsCode` | Empty data reads before the buffer; long file names overflow the output buffer | Rejects empty data; limits the file name part to 127 characters |
| `ImageBlurGaussian` | A negative blur size reads out of bounds | Limits the blur size to 0 to 256 |
| `ImageDrawImageRec`, `ImageDrawImagePro` | A rectangle with zero or negative width or height divides by zero | Requires width and height of at least 1 |
| `ImageDrawText` | A font size below 10 divides by zero | Limits the font size to 10 to 1024 |
| `ImageTextEx`, `ImageDrawTextEx` | Scaling to a zero-size image divides by zero; negative spacing gives a negative width | Limits image sizes to 1 to 16384 pixels |
| `GenMeshSphere`, `GenMeshHemiSphere`, `GenMeshTorus`, `GenMeshKnot`, `GenMeshPlane` | Vertex indices are 16-bit and overflow for fine subdivisions | Limits the vertex count to 65535; `GenMeshPlane` needs at least 1 subdivision |
| `GenMeshHeightmap`, `GenMeshCubicmap` | Array sizes are computed in 32 bits; compressed images cannot be read | Rejects compressed images; limits the pixel count |
| `ExportMesh` | The output buffer assumes coordinates below 10000 and texture coordinates and normals present | Limits coordinates; rejects meshes without texture coordinates or normals |
| `ExportMeshAsCode` | Writes into a fixed 64 MB buffer without checking; reads before the arrays for empty meshes | Rejects meshes whose output does not fit, and empty meshes |
| `LoadImageAnim`, `LoadImageAnimFromMemory` | Stores every GIF frame but sets the image height to one frame | Returns all frames stacked vertically with the frame count |
| `LoadAudioStream` | Sample sizes other than 8, 16 and 32 write past the buffer | Limits sample size, channels and sample rate |
| `SetAudioStreamBufferSizeDefault` | Buffer sizes overflow 32 bits | Limits the size to 2^20 frames |
| `UpdateSound` | Copies without comparing with the sound's length | Rejects data longer than the sound |
| `LoadAutomationEventList` | Skips or loads events beyond the capacity and invalid lines without failing | Reads the format itself; such files are load failures |
| `StartAutomationEventRecording` | Starts without a target list and dereferences NULL in `EndDrawing` | Rejects the call without a target list |
| `PlayAutomationEvent` | Uses event parameters as array indices without checks | Checks the type and indices |
| `UpdateModelAnimation`, `UpdateModelAnimationEx` | Does not compare bone counts; negative or huge frames read out of bounds or convert undefinedly | Checks bone counts and frame range |
| `UpdateTexture`, `UpdateTextureRec` | Reads as many bytes as the area needs from an untyped pointer; does not check the rectangle | Takes `byte[]` of exactly the right size; limits the rectangle to the texture |
| `GetPixelColor` | Floating-point components outside 0 to 1 convert undefinedly | Rejects them |
| `SetPixelColor` | Writes nothing for floating-point formats | Returns the pixel's bytes; limited to the formats raylib writes |
| `TextJoin`, `TextSplit`, `TextInsert` | Silently drop or truncate text that does not fit the 1024-byte buffer | Rejects such text |
| `GetCodepointPrevious` | Reads backwards without a lower bound | Takes the text and a position and checks them |
| `OpenURL` | Embeds the URL in a shell command; Windows expands `%VAR%` inside quotes | Accepts only `http` and `https` URLs of RFC 3986 characters |
| `WaitTime` | NaN and huge values convert undefinedly | Limits the time to 0 to 86400 seconds |
| `LoadFont`, `LoadFontEx`, `LoadFontFromMemory`, `LoadFontData` | stb_truetype reads the table directory and tables without comparing with the data size | Checks that the directory and every table are inside the data |
| `LoadFontEx`, `LoadFontFromMemory`, `LoadFontData` | Atlas sizes overflow 32 bits; negative codepoints read before a table | Limits font size, glyph count, glyph area and codepoints |
| `GenImageFontAtlas` | Reads glyph images as one byte per pixel; treats 0 glyphs as 95 | Requires grayscale images and at least one glyph; checks the atlas size |
| `LoadFontFromImage`, `LoadFont` with an image | Some layouts read out of bounds or write past a fixed array | Scans the image as raylib does and fails on such layouts |
| `ImageRotate` | The rotated image can overflow the size limits | Checks the rotated size |
| `ImageDither` | Unsupported bit combinations produce an invalid format | Limits the combinations to R5G6B5, R5G5B5A1 and R4G4B4A4 |
| `GenImageChecked`, `GenImageCellular` | Zero divisions divide by zero | Requires at least 1 |
| `LoadWave`, `LoadSound` | File names without an extension crash | Rejects them |
| `LoadSoundFromWave` | Converted sizes overflow 32 bits | Limits the length |
| `SetSoundPitch`, `SetMusicPitch` | Pitches near 0 convert undefinedly | Limits positive pitches to 0.001 to 1000 |
| `SeekMusicStream` | Positions convert undefinedly | Limits the position to the stream's length |
| `InitWindow`, `SetWindowTitle` | Keeps the title pointer and reads it after it is freed | Keeps a copy of the title |
| `InitAudioDevice` | Reinitializing an open device loses it; failures are only logged | Rejects an open device; returns failures as `Result` |
| `CloseAudioDevice` | Destroys the mutex that later unloads use | Releases sounds and music first |
| `WaveFormat`, `WaveCopy`, `LoadWaveSamples` | Sizes overflow 32 bits; unusual sample sizes mismatch the buffer | Limits sample size, length, channels and sample rate |
| `ExportWaveAsCode` | The output buffer can overflow for huge values or long names | Limits the data, sample values and file name |
| `UnloadShader` | Leaks the location array of a shader with the default shader's ID | Releases it |

### rlgl

| Functions | rlgl 6.2 behavior | raylib-km |
|---|---|---|
| `rlGetMatrixProjectionStereo`, `rlGetMatrixViewOffsetStereo` | An eye other than 0 or 1 reads past a two-element array | Accepts only 0 and 1 |
| `rlBegin` | Draw modes other than lines, triangles and quads make later vertices skip the batch's limit checks | Accepts only `RL_LINES`, `RL_TRIANGLES` and `RL_QUADS` |
| `rlDrawRenderBatch` | Copies as many vertices as counted for the active batch, which reads past a smaller batch | Draws the active batch first, which resets the count |
| `rlLoadRenderBatch` | Resets the vertex count, losing vertices waiting in the active batch | Draws the active batch first; limits a batch to 16 buffers of 16384 quads |
| `rlSetShader` | Keeps the location array it is given | Copies the 32 locations to memory kept until `closeWindow` |
| `rlReadTexturePixels` | Allocates for the size given but receives the texture's real size | Reads only textures whose size is known, loaded by `rlLoadTexture` or raylib-km |
| `rlLoadTexture`, `rlLoadTextureCubemap`, `rlUpdateTexture`, `rlSetUniform`, `rlSetVertexAttributeDefault` | Read as many bytes as the size, format and count imply | Require data of exactly that length |
| Functions taking an OpenGL object ID, with the software renderer | IDs of 2^31 and above become negative and pass the bounds check of rlsw's object pool | Accept smaller IDs only with the software renderer |

## Returned unchanged

| Function | raylib 6.2 behavior |
|---|---|
| `FileCopy` | Returns 0 (success) when the source does not exist if the destination directory exists |
| `IsPathDirectory` | Returns the negation of `IsPathFile`, so it is true for paths that do not exist |
| `ImageDrawImagePro` | Ignores `origin` and `rotation` |
| `ImageDrawTextPro` | Not implemented; draws nothing |
| `LoadFontData` | Leaves the advance of glyphs without pixels (other than space) at 0 |
| `DecompressData` | Does not fail on invalid data; returns the output before the first invalid block |
| `DrawRingLinesEx` | Draws an edge line at 0 degrees even for a full ring |
| `DrawPoint3D` | Draws a point as a short line along the z axis, invisible when viewed along that axis |
| `IsMouseButtonUp` | Returns the OR with the touch of the same index, so it is true while the button is down if that touch is absent |

## Software renderer

These affect only the memory configuration (`raylib_memory`).

| Issue | raylib-km |
|---|---|
| On macOS, `GetTime` always returns 0, so `WaitTime` and the frame limit of `EndDrawing` wait forever | Reads the monotonic clock itself |
| Read-back images have red and blue swapped | Builds with `RLSW_FRAMEBUFFER_OUTPUT_BGRA=0` |
| Read-back screen images are upside down | Flips them back |
| The scissor area is flipped vertically | Not corrected |
| `DrawPoly` draws nothing | Not corrected |
| Shaders do not run, cubemaps cannot be created, blend modes and texture wrapping are ignored, textures cannot be read back | Not corrected |

## Browser builds

| Issue | raylib-km |
|---|---|
| `closeAudioDevice` closes the browser's audio context while it is being suspended, and the browser logs `InvalidStateError: AudioContext is closed` | Harmless; not corrected |
| `getClipboardText` does not wait for the browser to read the clipboard | Not corrected; see [Web](web.md#differences-from-desktop-builds) |
