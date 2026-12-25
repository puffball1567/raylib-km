#!/bin/sh
# Regenerates docs/public/images/web-pong.gif, the animation shown in
# docs/web.md: on the documentation site's Pong page, the game is started with
# its Play button and played with the arrow keys.
#
# Builds the demos (scripts/web_demos.sh) and the site, then records the page
# in headless Chrome (scripts/web_pong_record.mjs); ffmpeg turns the frames
# into the GIF. Needs what web_demos.sh needs, Node.js, Chrome and ffmpeg.
set -eu

project_dir=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
work_dir=$(mktemp -d)
trap 'rm -rf "$work_dir"' EXIT HUP INT TERM

cd "$project_dir"
scripts/web_demos.sh docs/public/play
# docs/web.md shows the GIF, so the site builds only with a file in its place.
if [ ! -f docs/public/images/web-pong.gif ]; then
  cp docs/public/images/pong.gif docs/public/images/web-pong.gif
fi
(cd docs && npm run docs:build > "$work_dir/site.log" 2>&1) || {
  cat "$work_dir/site.log" >&2
  exit 1
}
mkdir "$work_dir/frames"
node scripts/web_pong_record.mjs docs/.vitepress/dist "$work_dir/frames"

# The palette is built from the frames.
ffmpeg -loglevel error -y -f concat -safe 0 -i "$work_dir/frames/list.txt" \
  -vf "$(cat "$work_dir/frames/crop.txt"),fps=15,scale=560:-1:flags=lanczos,split[a][b];[a]palettegen=max_colors=64[p];[b][p]paletteuse=dither=none" \
  -loop 0 docs/public/images/web-pong.gif
echo "wrote docs/public/images/web-pong.gif"
