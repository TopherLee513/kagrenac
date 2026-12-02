#!/usr/bin/env bash
# Build experimental engine-neutral C++ libraries with DevKitPRO.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$ROOT"

if ! command -v ${DEVKITPRO}/portlibs/wiiu/bin/powerpc-eabi-cmake >/dev/null 2>&1; then
    echo "DevKitPRO/DevKitPPC is required (powerpc-eabi-cmake was not found)." >&2
    exit 1
fi

echo "╔══════════════════════════════════════════════════╗"
echo "║              Kagrenac — WiiU                     ║"
echo "╚══════════════════════════════════════════════════╝"

BUILD_TYPE="${BUILD_TYPE:-Release}"
BUILD_DIR="${BUILD_DIR:-build}"

JOBS="${JOBS:-2}"
. ${DEVKITPRO}/wiiuvars.sh

${DEVKITPRO}/portlibs/wiiu/bin/powerpc-eabi-cmake --preset wiiu
${DEVKITPRO}/portlibs/wiiu/bin/powerpc-eabi-cmake --build --preset wiiu --parallel "$JOBS"
${DEVKITPRO}/portlibs/wiiu/bin/powerpc-eabi-cmake --install ${ROOT}/build/wiiu --prefix ${ROOT}/_app/wiiu
