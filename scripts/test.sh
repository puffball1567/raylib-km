#!/bin/sh
# Runs the raylib-km checks that need no window system or GPU.
#
# Rendering is verified with raylib's software renderer and memory
# framebuffer platform (the raylib_memory build tag). Set RAYLIB_KM_FRAME to
# a PNG path to keep the frame rendered by the Pong verification. Set
# RAYLIB_KM_SKIP_ASAN=1 to skip the AddressSanitizer run. Go supports
# AddressSanitizer only on Linux, so the run is skipped on other systems.
#
# On Windows, run the script from a POSIX shell such as Git Bash.
set -eu

# Go on Windows takes native paths, not the shell's /c/... form, and its
# executables end in .exe.
case $(uname -s) in
  MINGW* | MSYS* | CYGWIN*)
    native_path() { cygpath -m "$1"; }
    exe=.exe
    ;;
  *)
    native_path() { printf '%s\n' "$1"; }
    exe=
    ;;
esac

project_dir=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
test_dir=$(mktemp -d)
trap 'rm -rf "$test_dir"' EXIT HUP INT TERM

keika_command=${KEIKA:-keika}
export GOCACHE="${GOCACHE:-$(native_path "$test_dir/go-cache")}"
export GOFLAGS=-buildvcs=false

if [ "$(go env GOOS)" != linux ]; then
  RAYLIB_KM_SKIP_ASAN=1
fi

# Runs a command, hiding raylib's INFO and WARNING log lines, and fails with
# the command's status. Pass a built program, not a build command. A command
# that runs longer than RAYLIB_KM_TEST_TIMEOUT seconds (default 300) is
# stopped with SIGQUIT, which makes Go programs print the stack of every
# goroutine, and its whole output is shown.
test_timeout=${RAYLIB_KM_TEST_TIMEOUT:-300}
run_quiet() {
  log="$test_dir/run.log"
  "$@" > "$log" 2>&1 &
  pid=$!
  waited=0
  while kill -0 "$pid" 2>/dev/null; do
    if [ "$waited" -ge "$test_timeout" ]; then
      echo "timed out after ${test_timeout}s: $*" >&2
      kill -QUIT "$pid" 2>/dev/null || true
      sleep 5
      kill -KILL "$pid" 2>/dev/null || true
      wait "$pid" 2>/dev/null || true
      cat "$log" >&2
      return 1
    fi
    sleep 1
    waited=$((waited + 1))
  done
  if wait "$pid"; then
    grep -v -e '^INFO:' -e '^WARNING:' "$log" || true
  else
    status=$?
    grep -v -e '^INFO:' -e '^WARNING:' "$log" >&2 || true
    return "$status"
  fi
}

cd "$project_dir"

echo "== Generated files match the generator"
generator_dir="$test_dir/generator-project"
mkdir -p "$generator_dir/ffi/raylib/src" "$generator_dir/docs" "$generator_dir/tests/pong" "$generator_dir/tests/raymath" "$generator_dir/web"
cp ffi/raylib/src/raylib.h ffi/raylib/src/raymath.h ffi/raylib/src/rcamera.h ffi/raylib/src/rlgl.h "$generator_dir/ffi/raylib/src/"
cp raymath.km rcamera.km "$generator_dir/"
cp -r generator "$generator_dir/generator"
cp tests/verified.txt tests/verified_desktop.txt "$generator_dir/tests/"
cp tests/pong/main.km "$generator_dir/tests/pong/"
cp -r tests/api "$generator_dir/tests/api"
cp -r tests/spy "$generator_dir/tests/spy"
cp ffi/shim_test.go "$generator_dir/ffi/"
"$keika_command" build -o "$test_dir/generator$exe" generator/main.km
"$test_dir/generator$exe" "$generator_dir" > /dev/null
for file in raylib.km rlgl.km ffi_web.km tests/spy/rlgl_cases.km ffi/manifest.json ffi/rkm_api.h ffi/rkm_api.c ffi/rkm_spy.h ffi/generated_boundary_test.go docs/coverage.md docs/api/*.md web/rkm_web.c web/signatures.js tests/raymath/cases.km tests/raymath/reference_cases.h; do
  if ! cmp -s "$generator_dir/$file" "$file"; then
    echo "$file is out of date; run the generator (see generator/main.km)" >&2
    exit 1
  fi
done
for file in "$generator_dir"/docs/api/*.md; do
  if [ ! -f "docs/api/$(basename "$file")" ]; then
    echo "docs/api/$(basename "$file") is missing; run the generator (see generator/main.km)" >&2
    exit 1
  fi
done

echo "== Package modules"
# Each module besides the entry must be exported, or applications cannot
# import it; the tests import the modules by relative paths instead.
# ffi_web.km is internal to the package.
for module in *.km; do
  name=${module%.km}
  if [ "$module" != raylib.km ] && [ "$module" != ffi_web.km ] && ! grep -q "^\"$name\" = \"$module\"$" kinmokusei.toml; then
    echo "kinmokusei.toml does not export $module" >&2
    exit 1
  fi
done

echo "== Kinmokusei sources"
"$keika_command" check raylib.km
"$keika_command" check raymath.km
"$keika_command" check rcamera.km
"$keika_command" check rlgl.km
"$keika_command" check examples/pong/main.km
"$keika_command" check examples/basic_window/main.km
"$keika_command" check tools/pong_gif/main.km
"$keika_command" check tests/pong/main.km
"$keika_command" check tests/api/main.km
"$keika_command" check tests/spy/main.km
"$keika_command" check tests/web/main.km

echo "== Documentation code"
# The documentation's programs import the package as "raylib-km", as an
# application does. Each is checked from a directory inside the project that
# imports the package's modules by their relative paths instead.
snippet_dir="$project_dir/.build/docs-snippets"
rm -rf "$snippet_dir"
for snippet in docs/snippets/*/*.km; do
  name=$(basename "$(dirname "$snippet")")-$(basename "$snippet" .km)
  mkdir -p "$snippet_dir/$name"
  sed -e 's#from "raylib-km"#from "../../../raylib"#' -e 's#from "raylib-km/#from "../../../#' "$snippet" > "$snippet_dir/$name/main.km"
  "$keika_command" check "$snippet_dir/$name/main.km"
done
rm -rf "$snippet_dir"

echo "== Browser build"
# The browser branches of raylib.km and rlgl.km, built for js/wasm.
# scripts/test_web.sh runs the programs in a browser; that needs Emscripten
# and Chrome and is not run here.
scripts/web_app.sh "$test_dir/web-app" tests/web/main.km
scripts/web_app.sh "$test_dir/web-api" tests/api/main.km

echo "== Generated FFI matches the manifest"
mkdir "$test_dir/ffi"
cp ffi/manifest.json ffi/rkm_shim.h "$test_dir/ffi/"
(cd "$test_dir/ffi" && "$keika_command" ffi generate --manifest manifest.json -o .)
if ! cmp -s "$test_dir/ffi/generated_ffi.go" ffi/generated_ffi.go; then
  echo "ffi/generated_ffi.go is out of date; run: (cd ffi && keika ffi generate --manifest manifest.json -o .)" >&2
  exit 1
fi

echo "== FFI module: desktop, memory and call-recording builds"
(cd ffi && go vet ./... && go vet -tags raylib_memory ./... && go vet -tags "raylib_memory raylib_spy" ./...)

# The test binary is built first, so that the time limit of run_quiet covers
# only the checks and not the compilation of raylib.
echo "== FFI module: shim and boundary-value checks"
(cd ffi && go test -c -o "$test_dir/ffi.test$exe" -tags raylib_memory . && run_quiet "$test_dir/ffi.test$exe")

if [ "${RAYLIB_KM_SKIP_ASAN:-}" != 1 ]; then
  echo "== FFI module: shim and boundary-value checks with AddressSanitizer"
  (cd ffi && go test -c -o "$test_dir/ffi-asan.test$exe" -asan -tags raylib_memory . && run_quiet "$test_dir/ffi-asan.test$exe")
fi

echo "== Pong example: desktop build"
"$keika_command" build -o "$test_dir/pong$exe" examples/pong/main.km

# Converts a Kinmokusei program to Go, builds it with the memory framebuffer
# platform and software renderer, and any further build tags given, and runs
# it. A fourth argument adds go build flags, such as -asan.
run_memory_program() {
  name=$1
  source=$2
  tags="raylib_memory${3:+ $3}"
  build_flags=${4:-}
  program_dir="$test_dir/$name"
  mkdir "$program_dir"
  "$keika_command" emit-go -o "$program_dir/main.go" "$source"
  {
    echo "module example.com/raylib-km-$name"
    echo
    echo "go 1.23"
    echo
    echo "require github.com/puffball1567/raylib-km/ffi v0.3.1"
    echo
    echo "replace github.com/puffball1567/raylib-km/ffi => $(native_path "$project_dir/ffi")"
  } > "$program_dir/go.mod"
  (cd "$program_dir" && go build $build_flags -tags "$tags" -o "$name$exe" .)
  run_quiet "$program_dir/$name$exe"
}

echo "== Pong example: rules and rendered frame"
run_memory_program pong-test tests/pong/main.km

echo "== raymath and rcamera: results compared with raylib's C functions"
# go env CC is the C compiler cgo uses; it may include flags.
cc=$(go env CC)
$cc -O1 -I ffi/raylib/src -o "$test_dir/raymath-reference$exe" tests/raymath/reference.c -lm
"$test_dir/raymath-reference$exe" > "$test_dir/raymath-reference.txt"
RAYLIB_KM_REFERENCE=$(native_path "$test_dir/raymath-reference.txt")
export RAYLIB_KM_REFERENCE
run_memory_program raymath-test tests/raymath/main.km

echo "== Public API: behavior checks"
run_memory_program api-test tests/api/main.km

if [ "${RAYLIB_KM_SKIP_ASAN:-}" != 1 ]; then
  echo "== Public API: behavior checks with AddressSanitizer"
  run_memory_program api-asan-test tests/api/main.km "" -asan
fi

echo "== Public API: arguments passed to raylib"
run_memory_program spy-test tests/spy/main.km raylib_spy

echo "all checks passed"
