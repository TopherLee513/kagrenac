#!/usr/bin/env bash
set -euo pipefail

# Build a native, static FFmpeg/Theora bundle for desktop Sunder consumers.
ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
DEPS_DIR="${KAGRENAC_DEPS_DIR:-${ROOT_DIR}/_deps}"
SOURCE_CACHE="${DEPS_DIR}/video-src"
PLATFORM="$(uname -s | tr '[:upper:]' '[:lower:]')-$(uname -m | tr '[:upper:]' '[:lower:]')"
INSTALL_ROOT="${KAGRENAC_FFMPEG_ROOT:-${DEPS_DIR}/ffmpeg-${PLATFORM}}"
BUILD_ROOT="${INSTALL_ROOT}/.build"
JOBS="${JOBS:-$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 2)}"
READY_MARKER="${INSTALL_ROOT}/.kagrenac-ffmpeg-desktop-7.1.1-theora-v2"

for tool in curl tar make pkg-config; do
    if ! command -v "${tool}" >/dev/null 2>&1; then
        echo "Desktop FFmpeg build requires '${tool}' in PATH." >&2
        exit 2
    fi
done

mkdir -p "${SOURCE_CACHE}" "${BUILD_ROOT}" "${INSTALL_ROOT}"
if [[ "${KAGRENAC_FFMPEG_FORCE_REBUILD:-0}" != "1" ]] &&
   [[ -f "${READY_MARKER}" ]] &&
   [[ -f "${INSTALL_ROOT}/include/libavcodec/avcodec.h" ]] &&
   [[ -f "${INSTALL_ROOT}/lib/libavformat.a" ]] &&
   [[ -f "${INSTALL_ROOT}/lib/libavcodec.a" ]] &&
   [[ -f "${INSTALL_ROOT}/lib/libavutil.a" ]] &&
   [[ -f "${INSTALL_ROOT}/lib/libswscale.a" ]] &&
   [[ -f "${INSTALL_ROOT}/lib/libswresample.a" ]] &&
   [[ -f "${INSTALL_ROOT}/lib/pkgconfig/libavformat.pc" ]] &&
   [[ -f "${INSTALL_ROOT}/xiph/lib/libtheoraenc.a" ]] &&
   [[ -f "${INSTALL_ROOT}/xiph/lib/libvorbisenc.a" ]] &&
   [[ -f "${INSTALL_ROOT}/xiph/lib/libogg.a" ]]; then
    printf '%s\n' "ffmpeg-7.1.1-theora-v2" > "${READY_MARKER}"
    echo "Desktop FFmpeg/Theora bundle already built: ${INSTALL_ROOT}"
    exit 0
fi

fetch_source() {
    local name="$1" url="$2" sha256="$3"
    local archive="${SOURCE_CACHE}/${name}"
    local download=""
    if [[ ! -f "${archive}" ]]; then
        download="$(mktemp "${archive}.XXXXXX")"
        if ! curl --fail --location --retry 2 "${url}" --output "${download}"; then
            rm -f "${download}"
            return 1
        fi
    fi
    local input="${download:-${archive}}"
    local actual_sha
    if command -v sha256sum >/dev/null 2>&1; then
        actual_sha="$(sha256sum "${input}" | cut -d ' ' -f 1)"
    elif command -v shasum >/dev/null 2>&1; then
        actual_sha="$(shasum -a 256 "${input}" | cut -d ' ' -f 1)"
    else
        echo "sha256sum or shasum is required to verify ${archive}." >&2
        exit 2
    fi
    [[ "${actual_sha}" == "${sha256}" ]] || {
        if [[ -n "${download}" ]]; then rm -f "${download}"; fi
        echo "Checksum mismatch for ${archive}; remove it and retry." >&2
        exit 2
    }
    if [[ -n "${download}" ]]; then
        mv -f "${download}" "${archive}"
    fi
}

fetch_source ffmpeg-7.1.1.tar.xz \
    https://ffmpeg.org/releases/ffmpeg-7.1.1.tar.xz \
    733984395e0dbbe5c046abda2dc49a5544e7e0e1e2366bba849222ae9e3a03b1
fetch_source libogg-1.3.5.tar.xz \
    https://downloads.xiph.org/releases/ogg/libogg-1.3.5.tar.xz \
    c4d91be36fc8e54deae7575241e03f4211eb102afb3fc0775fbbc1b740016705
fetch_source libvorbis-1.3.7.tar.xz \
    https://downloads.xiph.org/releases/vorbis/libvorbis-1.3.7.tar.xz \
    b33cc4934322bcbf6efcbacf49e3ca01aadbea4114ec9589d1b1e9d20f72954b
fetch_source libtheora-1.1.1.tar.xz \
    https://downloads.xiph.org/releases/theora/libtheora-1.1.1.tar.xz \
    f36da409947aa2b3dcc6af0a8c2e3144bc19db2ed547d64e9171c59c66561c61

extract_source() {
    local archive="$1" directory="$2"
    if [[ ! -d "${directory}" ]]; then
        # A cancelled extraction must not look like a completed source tree.
        local staging
        staging="$(mktemp -d "${directory}.XXXXXX")"
        if ! tar -xf "${archive}" --strip-components=1 -C "${staging}"; then
            rm -rf -- "${staging}"
            return 1
        fi
        mv -- "${staging}" "${directory}"
    fi
}

XIPH_PREFIX="${INSTALL_ROOT}/xiph"
export CFLAGS="${CFLAGS:--O2 -fPIC}"
export CXXFLAGS="${CXXFLAGS:--O2 -fPIC}"
export PKG_CONFIG_PATH="${XIPH_PREFIX}/lib/pkgconfig${PKG_CONFIG_PATH:+:${PKG_CONFIG_PATH}}"

build_autotools() {
    local name="$1" archive="$2" source_folder="$3"
    shift 3
    local source="${BUILD_ROOT}/${source_folder}"
    local build="${BUILD_ROOT}/${name}"
    extract_source "${SOURCE_CACHE}/${archive}" "${source}"
    mkdir -p "${build}"
    (
        cd "${build}"
        "${source}/configure" --prefix="${XIPH_PREFIX}" \
            --disable-shared --enable-static "$@"
        make -j"${JOBS}"
        make install
    )
}

if [[ ! -f "${XIPH_PREFIX}/lib/libogg.a" ]]; then
    build_autotools ogg libogg-1.3.5.tar.xz libogg-1.3.5
fi
if [[ ! -f "${XIPH_PREFIX}/lib/libvorbisenc.a" ]]; then
    build_autotools vorbis libvorbis-1.3.7.tar.xz libvorbis-1.3.7 \
        "--with-ogg=${XIPH_PREFIX}" --disable-docs --disable-examples --disable-oggtest
fi
if [[ ! -f "${XIPH_PREFIX}/lib/libtheoraenc.a" ]]; then
    build_autotools theora libtheora-1.1.1.tar.xz libtheora-1.1.1 \
        "--with-ogg=${XIPH_PREFIX}" --disable-examples --disable-spec --disable-oggtest
fi

FFMPEG_SOURCE="${BUILD_ROOT}/ffmpeg-7.1.1"
extract_source "${SOURCE_CACHE}/ffmpeg-7.1.1.tar.xz" "${FFMPEG_SOURCE}"
FFMPEG_BUILD="${BUILD_ROOT}/ffmpeg-native"
# Resume bundles that were configured in the source directory by older scripts.
if [[ -f "${FFMPEG_SOURCE}/ffbuild/config.mak" ]]; then
    FFMPEG_BUILD="${FFMPEG_SOURCE}"
fi
mkdir -p "${FFMPEG_BUILD}"
(
    cd "${FFMPEG_BUILD}"
    "${FFMPEG_SOURCE}/configure" \
        --prefix="${INSTALL_ROOT}" \
        --pkg-config-flags=--static --pkg-config=pkg-config \
        --extra-cflags="-O2 -fPIC -fvisibility=hidden -I${XIPH_PREFIX}/include" \
        --extra-ldflags="-L${XIPH_PREFIX}/lib" \
        --extra-libs="-ltheoraenc -ltheoradec -lvorbisenc -lvorbis -logg -lz -lm" \
        --enable-pic --enable-static --disable-shared \
        --disable-programs --disable-doc --disable-debug --disable-network \
        --disable-everything --enable-avcodec --enable-avformat --enable-avutil \
        --enable-swscale --enable-swresample --enable-zlib \
        --enable-demuxer=bink --enable-muxer=ogg,mp4 --enable-protocol=file \
        --enable-decoder=bink,binkaudio_dct,binkaudio_rdft,aac,mpeg4 \
        --enable-encoder=libtheora,libvorbis,aac,mpeg4 \
        --enable-libtheora --enable-libvorbis
    make -j"${JOBS}"
    make install
)

for required in \
    "${INSTALL_ROOT}/include/libavcodec/avcodec.h" \
    "${INSTALL_ROOT}/lib/libavformat.a" \
    "${INSTALL_ROOT}/lib/libavcodec.a" \
    "${INSTALL_ROOT}/lib/libavutil.a" \
    "${INSTALL_ROOT}/lib/libswscale.a" \
    "${INSTALL_ROOT}/lib/libswresample.a" \
    "${INSTALL_ROOT}/lib/pkgconfig/libavformat.pc" \
    "${XIPH_PREFIX}/lib/libtheoraenc.a" \
    "${XIPH_PREFIX}/lib/libvorbisenc.a" \
    "${XIPH_PREFIX}/lib/libogg.a"; do
    if [[ ! -f "${required}" ]]; then
        echo "Desktop FFmpeg build did not produce required file: ${required}" >&2
        exit 2
    fi
done

printf '%s\n' "ffmpeg-7.1.1-theora-v2" > "${READY_MARKER}"
echo "Desktop FFmpeg/Theora static libraries: ${INSTALL_ROOT}"
echo "Configure with: cmake --preset cli-desktop"
