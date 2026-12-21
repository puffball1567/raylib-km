#!/bin/sh
# Builds the browser demos of the documentation site: the Pong example
# (examples/pong) and the tutorial's game (docs/snippets/coin-catcher/step-7.km),
# from this working tree. The site's demo pages and the tutorial show them.
#
# Usage: scripts/web_demos.sh <output-directory>
#
# The directory receives raylib, compiled once for both demos, and a
# subdirectory for each demo with its page, its app.wasm and the license
# notices of app.wasm. Needs keika, Go 1.24 or later as the go command, and
# Emscripten's emcc; see docs/web.md.
set -eu

if [ "$#" -ne 1 ]; then
  echo "usage: scripts/web_demos.sh <output-directory>" >&2
  exit 2
fi
project_dir=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
mkdir -p "$1"
out=$(CDPATH= cd -- "$1" && pwd)
work_dir=$(mktemp -d)
trap 'rm -rf "$work_dir"' EXIT HUP INT TERM
export GOFLAGS=-buildvcs=false

cd "$project_dir"

# web_app.sh copies every .km file of the program's directory, so the
# tutorial's last step is copied alone.
mkdir "$work_dir/coin-catcher-source"
cp docs/snippets/coin-catcher/step-7.km "$work_dir/coin-catcher-source/main.km"

# raylib and the two programs are built in parallel.
scripts/build_web.sh "$out" > "$work_dir/raylib.log" 2>&1 &
raylib_pid=$!
scripts/web_app.sh "$work_dir/pong" examples/pong/main.km > "$work_dir/pong.log" 2>&1 &
pong_pid=$!
scripts/web_app.sh "$work_dir/coin-catcher" "$work_dir/coin-catcher-source/main.km" > "$work_dir/coin-catcher.log" 2>&1 &
coin_pid=$!
failed=
for job in raylib:$raylib_pid pong:$pong_pid coin-catcher:$coin_pid; do
  if ! wait "${job#*:}"; then
    cat "$work_dir/${job%%:*}.log" >&2
    failed=1
  fi
done
if [ -n "$failed" ]; then
  exit 1
fi
# The toolchain's copy is read-only, so an earlier copy is replaced, not
# overwritten.
rm -f "$out/wasm_exec.js"
cp "$(go env GOROOT)/lib/wasm/wasm_exec.js" "$out/"
chmod u+w "$out/wasm_exec.js"

# page <name> <title>
page() {
  rm -rf "${out:?}/$1"
  mkdir "$out/$1"
  cp "$work_dir/$1/app.wasm" "$out/$1/"
  cp -R "$work_dir/$1/app.wasm-licenses" "$out/$1/"
  cat > "$out/$1/index.html" <<EOF
<!doctype html>
<html lang="en">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>$2 · raylib-km</title>
<style>
  html, body { margin: 0; height: 100%; overflow: hidden; background: #000; }
  canvas { display: block; width: 100% !important; height: 100% !important; object-fit: contain; outline: none; }
</style>
<canvas id="canvas" tabindex="0"></canvas>
<script src="../wasm_exec.js"></script>
<script type="module">
import createRaylib from "../raylib-km.mjs";
import { run } from "../loader.js";

// The games use the arrow keys; keep them from scrolling the page that shows
// the demo.
addEventListener("keydown", (event) => {
  if (["ArrowUp", "ArrowDown", "ArrowLeft", "ArrowRight"].includes(event.key)) {
    event.preventDefault();
  }
});
const canvas = document.querySelector("#canvas");
canvas.focus();
await run({ program: "./app.wasm", canvas, createRaylib });
</script>
</html>
EOF
}
page pong Pong
page coin-catcher "Coin catcher"
