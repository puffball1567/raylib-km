#!/bin/sh
# Regenerates docs/public/images/coin-catcher.gif, the animation of the game
# built in the tutorial.
#
# The program is the tutorial's final step (docs/snippets/coin-catcher/step-7.km)
# with its run and main functions replaced by tools/coin_catcher_gif/record.km,
# which plays the game with a computer player and writes each frame. It is
# built with raylib's memory framebuffer platform and software renderer, so no
# window or GPU is needed. ffmpeg turns the frames into the GIF.
set -eu

project_dir=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
work_dir=$(mktemp -d)
source_dir="$project_dir/.build/coin_catcher_gif"
trap 'rm -rf "$work_dir" "$source_dir"' EXIT HUP INT TERM

keika_command=${KEIKA:-keika}
export GOFLAGS=-buildvcs=false

cd "$project_dir"

# The source stays inside the project so that it can import ../../raylib.
mkdir -p "$source_dir"
{
  awk '
    /^function run\(/ { exit }
    /^  beginDrawing,$/ {
      print
      print "  exportImage,"
      print "  loadImageFromScreen,"
      print "  setRandomSeed,"
      next
    }
    { sub(/from "raylib-km"/, "from \"../../raylib\""); print }
  ' docs/snippets/coin-catcher/step-7.km
  cat tools/coin_catcher_gif/record.km
} > "$source_dir/main.km"

program_dir="$work_dir/program"
mkdir "$program_dir" "$work_dir/frames"
"$keika_command" emit-go -o "$program_dir/main.go" "$source_dir/main.km"
{
  echo "module example.com/raylib-km-coin-catcher-gif"
  echo
  echo "go 1.23"
  echo
  echo "require github.com/puffball1567/raylib-km/ffi v0.1.2"
  echo
  echo "replace github.com/puffball1567/raylib-km/ffi => $project_dir/ffi"
} > "$program_dir/go.mod"
(cd "$program_dir" && go build -tags raylib_memory -o coin_catcher_gif .)
"$program_dir/coin_catcher_gif" "$work_dir/frames" > "$work_dir/run.log" 2>&1 || {
  cat "$work_dir/run.log" >&2
  exit 1
}

# Half size keeps the file small; the palette is built from the frames.
mkdir -p docs/public/images
ffmpeg -loglevel error -y -framerate 30 -i "$work_dir/frames/frame-%04d.png" \
  -vf "scale=400:-1:flags=lanczos,split[a][b];[a]palettegen=max_colors=32[p];[b][p]paletteuse=dither=none" \
  -loop 0 docs/public/images/coin-catcher.gif
echo "wrote docs/public/images/coin-catcher.gif"
