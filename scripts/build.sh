#!/usr/bin/env bash
# Kagrenac build driver. Configure/build/install output is always captured in
# build-logs/latest.log and a timestamped companion log.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

# Desktop vs Termux/Android — embedded FFmpeg is built from pinned local sources.
_IS_ANDROID=0
if [[ -n "${TERMUX_VERSION:-}" ]] || [[ "${ANDROID_ROOT:-}" == /system ]] || \
   [[ -d /data/data/com.termux/files/usr ]]; then
    _IS_ANDROID=1
fi

BUILD_TYPE="${BUILD_TYPE:-Release}"
BUILD_DIR="${BUILD_DIR:-_build}"
INSTALL_PREFIX_OVERRIDE="${INSTALL_PREFIX:-}"
if [[ -n "$INSTALL_PREFIX_OVERRIDE" ]]; then
    INSTALL_PREFIX="$INSTALL_PREFIX_OVERRIDE"
elif [[ "$_IS_ANDROID" -eq 1 ]]; then
    INSTALL_PREFIX="$ROOT/_prefix/android-arm64"
else
    INSTALL_PREFIX="$ROOT/_prefix/linux-x86_64"
fi
ENABLE_GODOT="${ENABLE_GODOT:-ON}"
ENABLE_CLI="${ENABLE_CLI:-ON}"
ENABLE_TESTS="${ENABLE_TESTS:-ON}"
SUNDER_BUILD_VIDEO="${SUNDER_BUILD_VIDEO:-ON}"
KEENING_ENABLE_TES3="${KEENING_ENABLE_TES3:-ON}"
KEENING_ENABLE_TES4="${KEENING_ENABLE_TES4:-ON}"
KAGRENAC_BUILD_DOCS="${KAGRENAC_BUILD_DOCS:-ON}"
GODOT_CPP_FETCH="${GODOT_CPP_FETCH:-ON}"
GODOT_CPP_TAG="${GODOT_CPP_TAG:-${GODOT_CPP_GIT_TAG:-godot-4.3-stable}}"
GODOT_CPP_PATH="${GODOT_CPP_PATH:-$ROOT/_deps/godot-cpp-$GODOT_CPP_TAG}"
FETCHCONTENT_BASE_DIR="${FETCHCONTENT_BASE_DIR:-$BUILD_DIR/_fetchcontent}"
GODOTCPP_API_VERSION="${GODOTCPP_API_VERSION:-}"
KAGRENAC_GODOT_COMPATIBILITY_MINIMUM="${KAGRENAC_GODOT_COMPATIBILITY_MINIMUM:-}"
GODOT_CPP_OPTIMIZATION_LEVEL="${GODOT_CPP_OPTIMIZATION_LEVEL:-1}"
if [[ -z "${ENABLE_RAYLIB_GUI:-}" ]]; then
    if [[ "$_IS_ANDROID" -eq 1 ]]; then
        ENABLE_RAYLIB_GUI=OFF
    else
        ENABLE_RAYLIB_GUI=ON
    fi
fi
# Termux CLI (`--preset cli-termux`, or ENABLE_GODOT=OFF) uses `pkg install ffmpeg`.
# A Termux build of the GDExtension bundles libffmpeg.so so the Android Godot
# editor can convert .bik without seeing Termux's libraries.
if [[ -z "${SUNDER_EMBED_FFMPEG:-}" ]]; then
    if [[ "$_IS_ANDROID" -eq 1 && "${ENABLE_GODOT}" == "ON" ]]; then
        SUNDER_EMBED_FFMPEG=ON
    else
        SUNDER_EMBED_FFMPEG=OFF
    fi
fi
SUNDER_USE_SYSTEM_FFMPEG="${SUNDER_USE_SYSTEM_FFMPEG:-ON}"
if [[ -z "${KAGRENAC_FFMPEG_ROOT:-}" ]]; then
    if [[ "$_IS_ANDROID" -eq 1 ]]; then
        KAGRENAC_FFMPEG_ROOT="$ROOT/_deps/ffmpeg-android-theora"
    else
        KAGRENAC_FFMPEG_ROOT="$ROOT/_deps/ffmpeg-theora"
    fi
fi
FFMPEG_ROOT_ARGS=()
if [[ "$SUNDER_EMBED_FFMPEG" == "ON" ]]; then
    FFMPEG_ROOT_ARGS+=("-DKAGRENAC_FFMPEG_ROOT=$KAGRENAC_FFMPEG_ROOT")
fi
SILENCE_GODOT_CPP_WARNINGS="${SILENCE_GODOT_CPP_WARNINGS:-ON}"
PRESET_JOBS="${JOBS:-}"
JOBS="${JOBS:-$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 4)}"
VERBOSE_BUILD="${VERBOSE_BUILD:-OFF}"
PRESET=""

# Explicit preset mode. This keeps cross-compilation policy in CMakePresets.json
# instead of duplicating it in this shell script.
if [[ "${1:-}" == "--preset" ]]; then
    PRESET="${2:-}"
    if [[ -z "$PRESET" ]]; then
        echo "Usage: ./scripts/build.sh --preset <name>" >&2
        exit 2
    fi
    shift 2
fi

LOG_DIR="${BUILD_LOG_DIR:-$ROOT/build-logs}"
mkdir -p "$LOG_DIR"
STAMP="$(date '+%Y%m%d-%H%M%S')"
LOG_FILE="$LOG_DIR/kagrenac-build-$STAMP.log"
LATEST_LOG="$LOG_DIR/latest.log"
exec > >(tee "$LOG_FILE" "$LATEST_LOG") 2>&1

finish() {
    local rc=$?
    printf '\n===== KAGRENAC BUILD EXIT =====\n'
    printf 'exit_code=%s\n' "$rc"
    printf 'log=%s\n' "$LOG_FILE"
    printf 'latest_log=%s\n' "$LATEST_LOG"
    if [[ $rc -ne 0 ]]; then
        printf '\n===== LAST COMPILER ERRORS =====\n'
        grep -E '(^| )(error:|fatal error:|undefined reference|ld: error|collect2: error|file in wrong format)' "$LOG_FILE" | tail -100 || true
    fi
    exit "$rc"
}
trap finish EXIT

echo "╔══════════════════════════════════════════════════╗"
echo "║           Kagrenac — build                       ║"
echo "╚══════════════════════════════════════════════════╝"
if [[ -n "$PRESET" ]]; then
    echo "  PRESET=$PRESET  JOBS=${PRESET_JOBS:-preset default}"
    echo "  CMake dependency directory: $ROOT/_deps"
else
    echo "  BUILD_TYPE=$BUILD_TYPE  BUILD_DIR=$BUILD_DIR  JOBS=$JOBS"
    echo "  ENABLE_CLI=$ENABLE_CLI  ENABLE_GODOT=$ENABLE_GODOT"
    echo "  ENABLE_RAYLIB_GUI=$ENABLE_RAYLIB_GUI  ENABLE_TESTS=$ENABLE_TESTS"
    echo "  SUNDER_BUILD_VIDEO=$SUNDER_BUILD_VIDEO  EMBED_FFMPEG=$SUNDER_EMBED_FFMPEG"
    echo "  GODOT_CPP_TAG=$GODOT_CPP_TAG"
    echo "  CMake dependency directory: $ROOT/_deps"
fi
if [[ "$SUNDER_EMBED_FFMPEG" == "ON" ]]; then
    echo "  FFmpeg backend: embedded local bundle ($KAGRENAC_FFMPEG_ROOT)"
elif [[ "$SUNDER_USE_SYSTEM_FFMPEG" == "ON" ]]; then
    echo "  FFmpeg backend: system executable"
else
    echo "  FFmpeg backend: disabled"
fi
echo "  Godot-cpp warnings: $SILENCE_GODOT_CPP_WARNINGS (godot-cpp only)"
echo "  Build log: $LOG_FILE"

build_flags=()
if [[ "$VERBOSE_BUILD" == "ON" || "$VERBOSE_BUILD" == "1" || "$VERBOSE_BUILD" == "TRUE" ]]; then
    build_flags+=(--verbose)
fi

if [[ -n "$PRESET" ]]; then
    preset_configure_args=()
    if [[ -n "$INSTALL_PREFIX_OVERRIDE" ]]; then
        preset_configure_args+=("-DCMAKE_INSTALL_PREFIX=$INSTALL_PREFIX_OVERRIDE")
    fi
    cmake --preset "$PRESET" "${preset_configure_args[@]}" "${FFMPEG_ROOT_ARGS[@]}" "$@"
    if [[ -n "$PRESET_JOBS" ]]; then
        build_flags+=(--parallel "$PRESET_JOBS")
    fi
    cmake --build --preset "$PRESET" "${build_flags[@]}"
else
    GENERATOR="${CMAKE_GENERATOR:-}"
    if [[ -z "$GENERATOR" ]]; then
        if command -v ninja >/dev/null 2>&1; then
            GENERATOR="Ninja"
        else
            GENERATOR="Unix Makefiles"
        fi
    fi
    echo "  CMake generator: $GENERATOR"

    cmake -S . -B "$BUILD_DIR" -G "$GENERATOR" \
        -DCMAKE_BUILD_TYPE="$BUILD_TYPE" \
        -DENABLE_CLI="$ENABLE_CLI" \
        -DENABLE_GODOT="$ENABLE_GODOT" \
        -DENABLE_RAYLIB_GUI="$ENABLE_RAYLIB_GUI" \
        -DENABLE_TESTS="$ENABLE_TESTS" \
        -DKEENING_ENABLE_TES3="$KEENING_ENABLE_TES3" \
        -DKEENING_ENABLE_TES4="$KEENING_ENABLE_TES4" \
        -DKAGRENAC_BUILD_DOCS="$KAGRENAC_BUILD_DOCS" \
        -DSUNDER_BUILD_VIDEO="$SUNDER_BUILD_VIDEO" \
        -DSUNDER_EMBED_FFMPEG="$SUNDER_EMBED_FFMPEG" \
        -DSUNDER_USE_SYSTEM_FFMPEG="$SUNDER_USE_SYSTEM_FFMPEG" \
        "${FFMPEG_ROOT_ARGS[@]}" \
        -DGODOT_CPP_TAG="$GODOT_CPP_TAG" \
        -DGODOT_CPP_PATH="$GODOT_CPP_PATH" \
        -DGODOT_CPP_FETCH="$GODOT_CPP_FETCH" \
        -DGODOTCPP_API_VERSION="$GODOTCPP_API_VERSION" \
        -DKAGRENAC_GODOT_COMPATIBILITY_MINIMUM="$KAGRENAC_GODOT_COMPATIBILITY_MINIMUM" \
        -DGODOT_CPP_OPTIMIZATION_LEVEL="$GODOT_CPP_OPTIMIZATION_LEVEL" \
        -DSILENCE_GODOT_CPP_WARNINGS="$SILENCE_GODOT_CPP_WARNINGS" \
        -DKAGRENAC_DEPS_DIR="$ROOT/_deps" \
        -DFETCHCONTENT_BASE_DIR="$FETCHCONTENT_BASE_DIR" \
        -DCMAKE_INSTALL_PREFIX="$INSTALL_PREFIX" "$@"

    cmake --build "$BUILD_DIR" --parallel "$JOBS" "${build_flags[@]}"
    cmake --install "$BUILD_DIR" --prefix "$INSTALL_PREFIX"
fi

echo ""
echo "✅ Build complete"
echo "   Log: $LOG_FILE"
echo "   Latest: $LATEST_LOG"
