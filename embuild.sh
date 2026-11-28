#!/usr/bin/env bash
# Build experimental engine-neutral C++ libraries with Emscripten.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$ROOT"

if ! command -v emcmake >/dev/null 2>&1; then
    echo "Emscripten SDK is required (emcmake was not found)." >&2
    exit 1
fi

JOBS="${JOBS:-2}"
emcmake cmake --preset morroweb
cmake --build --preset morroweb --parallel "$JOBS"

cmake --install embuild --prefix _wasm
