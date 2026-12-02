#!/usr/bin/env bash
# Build experimental engine-neutral C++ libraries with PS3DEV.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$ROOT"

if ! command -v ${PS3DEV}/ppu/bin/powerpc64-ps3-elf-gcc >/dev/null 2>&1; then
    echo "PS3DEV is required (powerpc64-ps3-elf-gcc was not found)." >&2
    exit 1
fi

echo "╔══════════════════════════════════════════════════╗"
echo "║              Kagrenac — PS3                      ║"
echo "╚══════════════════════════════════════════════════╝"

BUILD_TYPE="${BUILD_TYPE:-Release}"
BUILD_DIR="${BUILD_DIR:-build}"

JOBS="${JOBS:-2}"
cmake --preset ps3
cmake --build --preset ps3 --parallel "$JOBS"
cmake --install ${ROOT}/build/ps3 --prefix ${ROOT}/_app/ps3
