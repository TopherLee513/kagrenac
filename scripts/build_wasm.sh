#!/usr/bin/env bash
# Build portable Wasm libraries or the threaded Godot Web extension.
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
if [[ -z "${EMSDK:-}" || ! -x "$EMSDK/upstream/emscripten/emcc" ]]; then
    echo "Activate the Emscripten SDK before building for Wasm." >&2
    exit 1
fi

preset=library-wasm
if [[ "${1:-}" == "--godot" ]]; then
    preset=godot-wasm
    shift
fi
exec "$root/scripts/build.sh" --preset "$preset" "$@"
