#!/usr/bin/env bash
# Build portable Wii U libraries with devkitPPC.
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
if [[ -z "${DEVKITPRO:-}" || ! -f "$DEVKITPRO/wiiuvars.sh" ]]; then
    echo "Set DEVKITPRO to the devkitPro installation with Wii U support." >&2
    exit 1
fi
source "$DEVKITPRO/wiiuvars.sh"
exec "$root/scripts/build.sh" --preset library-wiiu "$@"
