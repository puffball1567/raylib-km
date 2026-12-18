#!/bin/sh
# Runs tests/web/main.km on the desktop build and in a browser, and checks
# that both print the same results. The browser build uses the generated
# browser branch of raylib.km, web/loader.js and raylib-km.wasm.
#
# Needs emcc (Emscripten), Node.js, Chrome or Chromium, and Go 1.24 or later
# as the go command keika runs. Chrome runs headless with its software
# renderer, so no display is needed. The browser run stops after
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
  echo "require github.com/puffball1567/raylib-km/ffi v0.3.0"
  echo
  echo "replace github.com/puffball1567/raylib-km/ffi => $project_dir/ffi"
} > "$native_dir/go.mod"
(cd "$native_dir" && go build -tags raylib_memory -o check .)
"$native_dir/check" < /dev/null > "$test_dir/native.log" 2>&1
results "$test_dir/native.log" > "$test_dir/native.txt"

echo "== Browser build"
app_dir="$test_dir/app"
scripts/web_app.sh "$app_dir" tests/web/main.km

site_dir="$test_dir/site"
scripts/build_web.sh "$site_dir" > /dev/null
cp "$app_dir/app.wasm" "$site_dir/"
cp "$(go env GOROOT)/lib/wasm/wasm_exec.js" "$site_dir/"
cat > "$site_dir/index.html" <<'EOF'
<!doctype html>
<html lang="en">
<meta charset="utf-8">
<title>raylib-km browser check</title>
<canvas id="canvas"></canvas>
<script src="./wasm_exec.js"></script>
<script type="module">
import createRaylib from "./raylib-km.mjs";
import { run } from "./loader.js";
await run({ program: "./app.wasm", canvas: document.querySelector("#canvas"), createRaylib });
</script>
</html>
EOF

echo "== Browser run"
node scripts/web_browser.mjs "$site_dir" done "$timeout_seconds" > "$test_dir/web.log"
results "$test_dir/web.log" > "$test_dir/web.txt"

echo "== Desktop and browser results"
if ! diff -u "$test_dir/native.txt" "$test_dir/web.txt"; then
  echo "test_web.sh: the browser results differ from the desktop results" >&2
  exit 1
fi
cat "$test_dir/web.txt"
echo "all checks passed"
