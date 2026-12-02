#!/usr/bin/env bash
# Build experimental engine-neutral C++ libraries with nxdk.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$ROOT"

if ! command -v ${NXDK}/bin/nxdk-cmake >/dev/null 2>&1; then
    echo "PS3DEV is required (powerpc64-ps3-elf-gcc was not found)." >&2
    exit 1
fi

echo "╔══════════════════════════════════════════════════╗"
echo "║              Kagrenac — XBOX                     ║"
echo "╚══════════════════════════════════════════════════╝"

BUILD_TYPE="${BUILD_TYPE:-Release}"
BUILD_DIR="${BUILD_DIR:-build}"

JOBS="${JOBS:-2}"
${NXDK}/bin/nxdk-cmake --preset xbox
${NXDK}/bin/nxdk-cmake --build --preset xbox --parallel "$JOBS"
${NXDK}/bin/nxdk-cmake --install ${ROOT}/build/xbox --prefix ${ROOT}/_app/xbox
