#!/usr/bin/env bash
# Build portable PS3 libraries with PS3DEV.
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
if [[ -z "${PS3DEV:-}" || ! -f "$PS3DEV/ps3.toolchain.cmake" ]]; then
    echo "Set PS3DEV to the PS3 SDK containing ps3.toolchain.cmake." >&2
    exit 1
fi
exec "$root/scripts/build.sh" --preset library-ps3 "$@"
