#!/usr/bin/env bash
# Builds raylib-km.mjs and raylib-km.wasm, the browser half of a raylib-km
# program: raylib and the checked shim, compiled with Emscripten. Requires
# emcc on PATH.
#
# Usage: scripts/build_web.sh <output-directory>
#
# The output directory also receives loader.js and signatures.js. Serve them
# with the program's app.wasm, the Go toolchain's wasm_exec.js and a page; see
# docs/web.md.
set -euo pipefail

if [ "$#" -ne 1 ]; then
  echo "usage: scripts/build_web.sh <output-directory>" >&2
  exit 2
fi
mkdir -p "$1"
out="$(cd "$1" && pwd)"
cd "$(dirname "$0")/.."
objects="$(mktemp -d)"
trap 'rm -rf "$objects"' EXIT

flags=(-O2 -std=gnu99 -Wno-missing-braces -Wno-unused-result -Wno-tautological-compare
  -DPLATFORM_WEB -DGRAPHICS_API_OPENGL_ES2
  -Iffi/raylib/src -Iffi/raylib/src/external/glfw/include)

# Emscripten provides GLFW, so raylib's copy (raylib_rglfw.c) is left out.
sources=(ffi/raylib_rcore.c ffi/raylib_rshapes.c ffi/raylib_rtextures.c
  ffi/raylib_rtext.c ffi/raylib_rmodels.c ffi/raylib_raudio.c
  ffi/rkm_*.c web/rkm_web.c)
pids=()
for source in "${sources[@]}"; do
  emcc "${flags[@]}" -c "$source" -o "$objects/$(basename "${source%.c}").o" &
  pids+=("$!")
done
for pid in "${pids[@]}"; do
  wait "$pid"
done

emcc -O2 "$objects"/*.o -o "$out/raylib-km.mjs" \
  -sUSE_GLFW=3 -sMODULARIZE=1 -sEXPORT_ES6=1 -sEXPORT_NAME=createRaylib \
  -sENVIRONMENT=web -sALLOW_MEMORY_GROWTH=1 \
  -sWASM_BIGINT=1 -sFORCE_FILESYSTEM=1 \
  -sEXPORTED_FUNCTIONS=_malloc,_free,_rkm_thread_bind,_rkm_files_install \
  -sEXPORTED_RUNTIME_METHODS=HEAPU8,FS,requestFullscreen

cp web/loader.js web/signatures.js "$out/"
echo "wrote $out/raylib-km.mjs, raylib-km.wasm, loader.js and signatures.js"
