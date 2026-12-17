#!/bin/sh
# Builds a program that uses this working tree's raylib-km for the browser,
# as an application depending on raylib-km does. The program imports the
# package as "raylib-km"; imports of "../../raylib" and the package's other
# modules, as in tests/, are rewritten to it.
#
# Usage: scripts/web_app.sh <new-directory> <program.km>
#
# Writes <new-directory>/app.wasm. The package's files and its ffi module are
# copied into the application, which replaces both dependencies with the
# copies, so the check also works before the version is tagged. Needs Go 1.24
# or later as the go command keika runs.
set -eu

if [ "$#" -ne 2 ]; then
  echo "usage: scripts/web_app.sh <new-directory> <program.km>" >&2
  exit 2
fi
project_dir=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
keika_command=${KEIKA:-keika}
app_dir=$1
program=$2

"$keika_command" new app "$app_dir" > /dev/null
mkdir "$app_dir/raylib-km"
cp "$project_dir/kinmokusei.toml" "$project_dir/kinmokusei.lock" "$project_dir"/*.km "$project_dir/LICENSE" "$app_dir/raylib-km/"
# A browser build compiles none of the ffi module's packages; its go.mod is
# enough for resolving the module graph.
mkdir "$app_dir/ffi"
cp "$project_dir/ffi/go.mod" "$app_dir/ffi/"
cat > "$app_dir/kinmokusei.toml" <<'EOF'
[project]
name = "web-app"
version = "0.1.0"
go-module = "example.com/web-app"
go-version = "1.24"

[target]
goos = "js"
goarch = "wasm"
cgo = "disabled"
EOF
sed -e 's#from "../../raylib"#from "raylib-km"#' -e 's#from "../../\(ray[a-z]*\|rcamera\)"#from "raylib-km/\1"#' "$program" > "$app_dir/main.km"
cd "$app_dir"
"$keika_command" deps lock > /dev/null
version=$(sed -n 's/^version = "\(.*\)"$/\1/p' "$project_dir/kinmokusei.toml")
"$keika_command" deps add --replace ./ffi "github.com/puffball1567/raylib-km/ffi@v$version" > /dev/null
"$keika_command" deps add --replace ./raylib-km "github.com/puffball1567/raylib-km@v$version" > /dev/null
"$keika_command" build -o app.wasm
