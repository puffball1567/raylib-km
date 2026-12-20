#!/bin/sh
# Checks browser builds in headless Chrome:
#
# - tests/web/main.km runs on the desktop build and in the browser, and both
#   must print the same results.
# - tests/api/, the behavior checks of the public API, runs in the browser
#   with its checks for a real window.
#
# Needs emcc (Emscripten), Node.js, Chrome or Chromium, and Go 1.24 or later
# as the go command keika runs. Chrome runs headless with its software
# renderer and muted, so no display is needed. Each browser run stops after
# RAYLIB_KM_TIMEOUT seconds (default 60).
set -eu

project_dir=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
test_dir=$(mktemp -d)
trap 'rm -rf "$test_dir"' EXIT HUP INT TERM

keika_command=${KEIKA:-keika}
export GOCACHE="${GOCACHE:-$test_dir/go-cache}"
export GOFLAGS=-buildvcs=false
timeout_seconds=${RAYLIB_KM_TIMEOUT:-60}

cd "$project_dir"

# raylib's log lines differ between the platforms; the comparison uses the
# program's own output.
results() {
  grep -v -e '^INFO:' -e '^WARNING:' "$1"
}

echo "== Desktop build"
native_dir="$test_dir/native"
mkdir "$native_dir"
"$keika_command" emit-go -o "$native_dir/main.go" tests/web/main.km
{
  echo "module example.com/raylib-km-web-check"
  echo
  echo "go 1.23"
  echo
  echo "require github.com/puffball1567/raylib-km/ffi v0.4.0"
  echo
  echo "replace github.com/puffball1567/raylib-km/ffi => $project_dir/ffi"
} > "$native_dir/go.mod"
(cd "$native_dir" && go build -tags raylib_memory -o check .)
(cd tests/web && "$native_dir/check") < /dev/null > "$test_dir/native.log" 2>&1
results "$test_dir/native.log" > "$test_dir/native.txt"

echo "== Browser builds"
lib_dir="$test_dir/lib"
scripts/web_app.sh "$test_dir/app-results" tests/web/main.km
scripts/build_web.sh "$lib_dir" > /dev/null &
lib_build=$!
scripts/web_app.sh "$test_dir/app-api" tests/api/main.km
wait "$lib_build"

# Assembles the page of a program: make_site <name> <loader's files option>
make_site() {
  site_dir="$test_dir/site-$1"
  cp -r "$lib_dir" "$site_dir"
  cp "$test_dir/app-$1/app.wasm" "$(go env GOROOT)/lib/wasm/wasm_exec.js" "$site_dir/"
  cat > "$site_dir/index.html" <<EOF
<!doctype html>
<html lang="en">
<meta charset="utf-8">
<title>raylib-km browser check</title>
<canvas></canvas>
<script src="./wasm_exec.js"></script>
<script type="module">
import createRaylib from "./raylib-km.mjs";
import { run } from "./loader.js";
await run({ program: "./app.wasm", canvas: document.querySelector("canvas"), createRaylib, files: $2 });
</script>
</html>
EOF
}

echo "== Public API: behavior checks in a browser"
make_site api '[]'
if ! node scripts/web_browser.mjs "$test_dir/site-api" ok "$timeout_seconds" > "$test_dir/api.log"; then
  results "$test_dir/api.log" >&2
  exit 1
fi

echo "== Browser run"
make_site results '["assets/level 1.txt", "assets/pixels.png"]'
cp -r tests/web/assets "$test_dir/site-results/"
node scripts/web_browser.mjs "$test_dir/site-results" done "$timeout_seconds" > "$test_dir/web.log"
results "$test_dir/web.log" > "$test_dir/web.txt"

echo "== Desktop and browser results"
if ! diff -u "$test_dir/native.txt" "$test_dir/web.txt"; then
  echo "test_web.sh: the browser results differ from the desktop results" >&2
  exit 1
fi
cat "$test_dir/web.txt"
echo "all checks passed"
