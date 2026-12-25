#!/bin/sh
# Builds the browser demos of the documentation site from this working tree:
# every example with a demo.json (examples/*/demo.json) and the tutorial's
# game (docs/snippets/coin-catcher/step-7.km). The site's demo pages and the
# tutorial show them.
#
# Usage: scripts/web_demos.sh <output-directory>
#
# demo.json gives the demo's title; the files it loads, such as images, which
# are copied from the example's directory; the files it saves, which the page
# keeps in the browser's local storage; and the inputs that
# scripts/demo_gifs.sh plays to record its animation. The directory receives raylib, compiled once
# for all demos, and a subdirectory for each demo with its page, its app.wasm
# and the license notices of app.wasm. Needs keika, Go 1.24 or later as the go
# command, and Emscripten's emcc; see docs/web.md.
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
printf 'coin-catcher\t%s\tCoin catcher\t[]\t[]\n' "$work_dir/coin-catcher-source/main.km" > "$work_dir/demos.tsv"
for config in examples/*/demo.json; do
  dir=$(dirname "$config")
  # The title, and the files and saves options of the loader as JSON.
  fields=$(node -e '
    const demo = JSON.parse(require("fs").readFileSync(process.argv[1], "utf8"));
    process.stdout.write([demo.title, JSON.stringify(demo.files ?? []), JSON.stringify(demo.saves ?? [])].join("\t"));
  ' "$config")
  printf '%s\t%s\t%s\n' "$(basename "$dir")" "$dir/main.km" "$fields" >> "$work_dir/demos.tsv"
done

# raylib is compiled while the programs are built, three at a time; each Go
# build uses several cores itself.
scripts/build_web.sh "$out" > "$work_dir/raylib.log" 2>&1 &
raylib_pid=$!
failed=
running=0
pids=
while IFS="$(printf '\t')" read -r name source title files saves; do
  scripts/web_app.sh "$work_dir/$name" "$source" > "$work_dir/$name.log" 2>&1 &
  pids="$pids $name:$!"
  running=$((running + 1))
  if [ "$running" -eq 3 ]; then
    for job in $pids; do
      wait "${job#*:}" || { cat "$work_dir/${job%%:*}.log" >&2; failed=1; }
    done
    running=0
    pids=
  fi
done < "$work_dir/demos.tsv"
for job in $pids raylib:$raylib_pid; do
  wait "${job#*:}" || { cat "$work_dir/${job%%:*}.log" >&2; failed=1; }
done
if [ -n "$failed" ]; then
  exit 1
fi
# The toolchain's copy is read-only, so an earlier copy is replaced, not
# overwritten.
rm -f "$out/wasm_exec.js"
cp "$(go env GOROOT)/lib/wasm/wasm_exec.js" "$out/"
chmod u+w "$out/wasm_exec.js"

# page <name> <source> <title> <files> <saves>
page() {
  rm -rf "${out:?}/$1"
  mkdir "$out/$1"
  cp "$work_dir/$1/app.wasm" "$out/$1/"
  cp -R "$work_dir/$1/app.wasm-licenses" "$out/$1/"
  node -e '
    for (const file of JSON.parse(process.argv[1])) {
      process.stdout.write(file + "\n");
    }
  ' "$4" | while IFS= read -r file; do
    mkdir -p "$out/$1/$(dirname "$file")"
    cp "$(dirname "$2")/$file" "$out/$1/$file"
  done
  cat > "$out/$1/index.html" <<EOF
<!doctype html>
<html lang="en">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>$3 · raylib-km</title>
<style>
  html, body { margin: 0; height: 100%; overflow: hidden; background: #000; }
  body { display: flex; align-items: center; justify-content: center; }
  /* The canvas element itself is scaled down to fit, keeping the game's
     shape, so that raylib maps mouse positions onto the game correctly. */
  canvas { display: block; width: auto !important; height: auto !important; max-width: 100vw; max-height: 100vh; outline: none; }
</style>
<canvas id="canvas" tabindex="0"></canvas>
<script src="../wasm_exec.js"></script>
<script type="module">
import createRaylib from "../raylib-km.mjs";
import { run } from "../loader.js";

// The games use the arrow keys, Space, Tab and the right mouse button; keep
// them from scrolling the page that shows the demo, moving the focus or
// opening the menu.
addEventListener("keydown", (event) => {
  if (["ArrowUp", "ArrowDown", "ArrowLeft", "ArrowRight", " ", "Tab"].includes(event.key)) {
    event.preventDefault();
  }
});
addEventListener("contextmenu", (event) => event.preventDefault());
const canvas = document.querySelector("#canvas");
canvas.focus();
await run({ program: "./app.wasm", canvas, createRaylib, files: $4, saves: $5 });
</script>
</html>
EOF
}
while IFS="$(printf '\t')" read -r name source title files saves; do
  page "$name" "$source" "$title" "$files" "$saves"
done < "$work_dir/demos.tsv"
