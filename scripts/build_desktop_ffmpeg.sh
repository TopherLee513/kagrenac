#!/usr/bin/env bash
set -euo pipefail

# Build a native, static FFmpeg/Theora bundle for desktop Sunder consumers.
ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SOURCE_CACHE="${ROOT_DIR}/_deps/desktop-video-src"
BUILD_ROOT="${ROOT_DIR}/_deps/desktop-video-build"
INSTALL_ROOT="${ROOT_DIR}/_deps/ffmpeg-theora"
JOBS="${JOBS:-$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 2)}"

mkdir -p "${SOURCE_CACHE}" "${BUILD_ROOT}" "${INSTALL_ROOT}"
fetch_source() {
    local name="$1" url="$2" sha256="$3"
    local archive="${SOURCE_CACHE}/${name}"
    if [[ ! -f "${archive}" ]]; then
        curl --fail --location --retry 2 "${url}" --output "${archive}"
    fi
    echo "${sha256}  ${archive}" | sha256sum --check --status || {
        echo "Checksum mismatch for ${archive}; remove it and retry." >&2
        exit 2
    }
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
        mkdir -p "${directory}"
        tar -xf "${archive}" --strip-components=1 -C "${directory}"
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
mkdir -p "${BUILD_ROOT}/ffmpeg-native"
(
    cd "${FFMPEG_SOURCE}"
    ./configure \
        --prefix="${INSTALL_ROOT}" \
        --pkg-config-flags=--static --pkg-config=pkg-config \
        --extra-cflags="-O2 -fPIC -I${XIPH_PREFIX}/include" \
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

echo "Desktop FFmpeg/Theora static libraries: ${INSTALL_ROOT}"
echo "Configure with: cmake --preset cli-desktop -DSUNDER_EMBED_FFMPEG=ON -DSUNDER_USE_SYSTEM_FFMPEG=OFF"
