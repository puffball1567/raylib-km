#!/bin/sh
# Regenerates the animations of the browser demos, docs/public/images/<demo>.gif,
# for the examples whose demo.json lists inputs.
#
# Usage: scripts/demo_gifs.sh [demo...]
#
# Builds the demos (scripts/web_demos.sh), then records each one in headless
# Chrome while its inputs are played (scripts/demo_record.mjs); ffmpeg turns
# the recording into the GIF. Without arguments, every demo with inputs is
# recorded. Needs what web_demos.sh needs, Node.js, Chrome and ffmpeg.
set -eu

project_dir=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
work_dir=$(mktemp -d)
trap 'rm -rf "$work_dir"' EXIT HUP INT TERM

cd "$project_dir"
if [ "$#" -eq 0 ]; then
  for config in examples/*/demo.json; do
    if grep -q '"inputs"' "$config"; then
      set -- "$@" "$(basename "$(dirname "$config")")"
    fi
  done
fi
scripts/web_demos.sh docs/public/play
for demo in "$@"; do
  node -e 'const demo = JSON.parse(require("fs").readFileSync(process.argv[1], "utf8")); process.stdout.write(JSON.stringify(demo.inputs))' \
    "examples/$demo/demo.json" > "$work_dir/$demo.json"
  # demo.json's gifFps sets the animation's frame rate, 20 by default; a
  # lower rate keeps a long animation small.
  fps=$(node -e 'process.stdout.write(String(JSON.parse(require("fs").readFileSync(process.argv[1], "utf8")).gifFps ?? 20))' "examples/$demo/demo.json")
  node scripts/demo_record.mjs docs/public/play "$demo" "$work_dir/$demo.json" "$work_dir/$demo.webm"
  # Half size keeps the file small; the palette is built from the frames.
  ffmpeg -loglevel error -y -i "$work_dir/$demo.webm" \
    -vf "fps=$fps,scale=400:-1:flags=lanczos,split[a][b];[a]palettegen=max_colors=48[p];[b][p]paletteuse=dither=none" \
    -loop 0 "docs/public/images/$demo.gif"
  echo "wrote docs/public/images/$demo.gif"
done
