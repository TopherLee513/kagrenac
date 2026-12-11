#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
exec cmake -DFFMPEG_PLATFORM=android \
    "-DKAGRENAC_DEPS_DIR=${KAGRENAC_DEPS_DIR:-}" \
    "-DKAGRENAC_FFMPEG_ROOT=${KAGRENAC_FFMPEG_ROOT:-}" \
    "-DKAGRENAC_FFMPEG_BUILD_JOBS=${JOBS:-2}" \
    -P "${root}/cmake/build_ffmpeg.cmake"
