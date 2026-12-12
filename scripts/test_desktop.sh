#!/bin/sh
# Runs the public API checks in a real window with OpenGL, adding the checks
# that the software renderer of scripts/test.sh cannot make (tests/api/gpu.km).
#
# Needs a display (X11, or Wayland with XWayland). The window stays hidden,
# and audio uses miniaudio's null backend (the raylib_null_audio build tag),
# so the run makes no sound. Rendering uses Mesa's software rasterizer
# (llvmpipe) unless LIBGL_ALWAYS_SOFTWARE is already set. The run stops after
# RAYLIB_KM_TIMEOUT seconds (default 120).
set -eu

if [ -z "${DISPLAY:-}" ]; then
  echo "test_desktop.sh: no display (DISPLAY is not set); skipped" >&2
  exit 0
fi

project_dir=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
test_dir=$(mktemp -d)
trap 'rm -rf "$test_dir"' EXIT HUP INT TERM

keika_command=${KEIKA:-keika}
export GOCACHE="${GOCACHE:-$test_dir/go-cache}"
export GOFLAGS=-buildvcs=false
export LIBGL_ALWAYS_SOFTWARE="${LIBGL_ALWAYS_SOFTWARE:-1}"
timeout_seconds=${RAYLIB_KM_TIMEOUT:-120}

cd "$project_dir"

echo "== Public API: behavior checks in a real window"
program_dir="$test_dir/api-desktop"
mkdir "$program_dir"
"$keika_command" emit-go -o "$program_dir/main.go" tests/api/main.km
{
  echo "module example.com/raylib-km-api-desktop"
  echo
  echo "go 1.23"
  echo
  echo "require github.com/puffball1567/raylib-km/ffi v0.1.2"
  echo
  echo "replace github.com/puffball1567/raylib-km/ffi => $project_dir/ffi"
} > "$program_dir/go.mod"
(cd "$program_dir" && go build -tags raylib_null_audio -o api-desktop .)

log="$test_dir/run.log"
status=0
RAYLIB_KM_REAL_WINDOW=1 timeout -k 5 "$timeout_seconds" "$program_dir/api-desktop" < /dev/null > "$log" 2>&1 || status=$?
grep -v -e '^INFO:' -e '^WARNING:' "$log" || true
if [ "$status" -eq 124 ] || [ "$status" -eq 137 ]; then
  echo "test_desktop.sh: stopped after $timeout_seconds seconds" >&2
fi
if [ "$status" -ne 0 ]; then
  exit "$status"
fi
if ! grep -q 'Backend: *miniaudio | Null' "$log"; then
  echo "test_desktop.sh: audio did not use the null backend" >&2
  exit 1
fi
echo "all checks passed"
