#!/usr/bin/env bash
# Build portable original Xbox libraries with nxdk.
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
if [[ -z "${NXDK:-}" || ! -f "$NXDK/share/toolchain-nxdk.cmake" ]]; then
    echo "Set NXDK to the nxdk installation for the original Xbox." >&2
    exit 1
fi
exec "$root/scripts/build.sh" --preset library-xbox "$@"
