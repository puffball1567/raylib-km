#!/bin/sh
# Regenerates docs/public/images/pong.gif, the Pong animation shown in the
# README and the documentation.
#
# tools/pong_gif/main.km plays the Pong example with two computer players and
# writes each frame. It is built with raylib's memory framebuffer platform and
# software renderer, so no window or GPU is needed. ffmpeg turns the frames
# into the GIF.
set -eu

project_dir=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
work_dir=$(mktemp -d)
trap 'rm -rf "$work_dir"' EXIT HUP INT TERM

keika_command=${KEIKA:-keika}
export GOFLAGS=-buildvcs=false

cd "$project_dir"

program_dir="$work_dir/program"
mkdir "$program_dir" "$work_dir/frames"
"$keika_command" emit-go -o "$program_dir/main.go" tools/pong_gif/main.km
{
  echo "module example.com/raylib-km-pong-gif"
  echo
  echo "go 1.23"
  echo
  echo "require github.com/puffball1567/raylib-km/ffi v0.1.2"
  echo
  echo "replace github.com/puffball1567/raylib-km/ffi => $project_dir/ffi"
} > "$program_dir/go.mod"
(cd "$program_dir" && go build -tags raylib_memory -o pong_gif .)
"$program_dir/pong_gif" "$work_dir/frames" > "$work_dir/run.log" 2>&1 || {
  cat "$work_dir/run.log" >&2
  exit 1
}

# Half size keeps the file small; the palette is built from the frames.
mkdir -p docs/public/images
ffmpeg -loglevel error -y -framerate 30 -i "$work_dir/frames/frame-%04d.png" \
  -vf "scale=400:-1:flags=lanczos,split[a][b];[a]palettegen=max_colors=32[p];[b][p]paletteuse=dither=none" \
  -loop 0 docs/public/images/pong.gif
echo "wrote docs/public/images/pong.gif"
