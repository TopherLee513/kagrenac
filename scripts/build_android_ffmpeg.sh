#!/usr/bin/env bash
set -euo pipefail

# Build the small Android arm64 FFmpeg backend required for Bink -> Ogg/Theora.
# Godot 4.3's VideoStreamTheora cannot play MP4, so this intentionally builds
# Theora/Vorbis encoders instead of relying on a generic FFmpeg Android bundle.

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
DEPS_DIR="${KAGRENAC_DEPS_DIR:-${ROOT_DIR}/_deps}"
SOURCE_CACHE="${DEPS_DIR}/video-src"
INSTALL_ROOT="${KAGRENAC_FFMPEG_ROOT:-${DEPS_DIR}/ffmpeg-android-armv8}"
READY_MARKER="${INSTALL_ROOT}/.kagrenac-ffmpeg-android-7.1.1-theora-v1"
BUILD_ROOT="${INSTALL_ROOT}/.build"
if [[ "${KAGRENAC_FFMPEG_FORCE_REBUILD:-0}" != "1" ]] &&
   [[ -f "${INSTALL_ROOT}/include/libavcodec/avcodec.h" ]] &&
   [[ -f "${INSTALL_ROOT}/libffmpeg.so" ]] &&
   [[ -f "${INSTALL_ROOT}/lib/libavformat.a" ]] &&
   [[ -f "${INSTALL_ROOT}/lib/libavcodec.a" ]] &&
   [[ -f "${INSTALL_ROOT}/xiph/lib/libtheoraenc.a" ]] &&
   [[ -f "${INSTALL_ROOT}/xiph/lib/libvorbisenc.a" ]] &&
   [[ -f "${INSTALL_ROOT}/xiph/lib/libogg.a" ]]; then
    printf '%s\n' "ffmpeg-7.1.1-theora-v1" > "${READY_MARKER}"
    echo "Android FFmpeg bundle already built: ${INSTALL_ROOT}"
    exit 0
fi

NDK_ROOT="${ANDROID_NDK_ROOT:-}"
if [[ -z "${NDK_ROOT}" ]]; then
    NDK_BUILD="$(command -v ndk-build || true)"
    if [[ -n "${NDK_BUILD}" ]]; then
        NDK_ROOT="$(dirname "${NDK_BUILD}")"
    fi
fi
if [[ -z "${NDK_ROOT}" || ! -f "${NDK_ROOT}/build/cmake/android.toolchain.cmake" ]]; then
    echo "Set ANDROID_NDK_ROOT to an installed Android NDK." >&2
    exit 2
fi
for tool in curl tar make pkg-config; do
    if ! command -v "${tool}" >/dev/null 2>&1; then
        echo "Android FFmpeg build requires '${tool}' in PATH." >&2
        exit 2
    fi
done

HOST_TAG="${ANDROID_NDK_HOST_TAG:-}"
if [[ -z "${HOST_TAG}" ]]; then
    case "$(uname -s):$(uname -m)" in
        Linux:aarch64|Linux:arm64) HOST_TAG="linux-aarch64" ;;
        Linux:x86_64|Linux:amd64) HOST_TAG="linux-x86_64" ;;
        *) HOST_TAG="" ;;
    esac
fi
TOOLCHAIN="${NDK_ROOT}/toolchains/llvm/prebuilt/${HOST_TAG}/bin"
if [[ ! -x "${TOOLCHAIN}/aarch64-linux-android28-clang" ]]; then
    for _ndk_host_root in "${NDK_ROOT}"/toolchains/llvm/prebuilt/linux-*; do
        if [[ -x "${_ndk_host_root}/bin/aarch64-linux-android28-clang" ]]; then
            HOST_TAG="$(basename "${_ndk_host_root}")"
            TOOLCHAIN="${_ndk_host_root}/bin"
            break
        fi
    done
fi
if [[ ! -x "${TOOLCHAIN}/aarch64-linux-android28-clang" ]]; then
    echo "Android arm64 API 28 clang was not found under ${NDK_ROOT}/toolchains/llvm/prebuilt (host tag: ${HOST_TAG:-auto})." >&2
    exit 2
fi

NDK_SYSROOT="${NDK_ROOT}/toolchains/llvm/prebuilt/${HOST_TAG}/sysroot"
BUILD_TRIPLET="${ANDROID_NDK_BUILD_TRIPLET:-$(uname -m)-unknown-linux-gnu}"
mkdir -p "${SOURCE_CACHE}" "${BUILD_ROOT}" "${INSTALL_ROOT}"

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

export CC="${TOOLCHAIN}/aarch64-linux-android28-clang"
export CXX="${TOOLCHAIN}/aarch64-linux-android28-clang++"
export AR="${TOOLCHAIN}/llvm-ar"
export RANLIB="${TOOLCHAIN}/llvm-ranlib"
export STRIP="${TOOLCHAIN}/llvm-strip"
export CFLAGS="-O2 -fPIC --sysroot=${NDK_SYSROOT}"
export CXXFLAGS="-O2 -fPIC --sysroot=${NDK_SYSROOT}"
export LDFLAGS="--sysroot=${NDK_SYSROOT} -target aarch64-linux-android28"
export PKG_CONFIG_LIBDIR="${INSTALL_ROOT}/xiph/lib/pkgconfig"
export PKG_CONFIG_PATH="${PKG_CONFIG_LIBDIR}"

build_autotools() {
    local name="$1" archive="$2" source_folder="$3" host="$4"
    shift 4
    local source="${BUILD_ROOT}/${source_folder}"
    local build="${BUILD_ROOT}/${name}"
    extract_source "${SOURCE_CACHE}/${archive}" "${source}"
    mkdir -p "${build}"
    (
        cd "${build}"
        "${source}/configure" --build="${BUILD_TRIPLET}" --host="${host}" \
            --prefix="${INSTALL_ROOT}/xiph" --disable-shared --enable-static "$@"
        make -j"${JOBS:-2}"
        make install
    )
}

if [[ ! -f "${INSTALL_ROOT}/xiph/lib/libogg.a" ]]; then
	build_autotools ogg libogg-1.3.5.tar.xz libogg-1.3.5 aarch64-linux-android28
fi
if [[ ! -f "${INSTALL_ROOT}/xiph/lib/libvorbisenc.a" ]]; then
	build_autotools vorbis libvorbis-1.3.7.tar.xz libvorbis-1.3.7 aarch64-linux-android28 \
        "--with-ogg=${INSTALL_ROOT}/xiph" --disable-docs --disable-examples --disable-oggtest
fi
# FFmpeg's libvorbis wrapper calls the encoder API, so keep vorbisenc enabled.
if ! [[ -f "${INSTALL_ROOT}/xiph/lib/libvorbisenc.a" ]]; then
    echo "libvorbisenc was not built; rebuild without --disable-vorbisenc." >&2
    exit 2
fi
if [[ ! -f "${INSTALL_ROOT}/xiph/lib/libtheoraenc.a" ]]; then
	build_autotools theora libtheora-1.1.1.tar.xz libtheora-1.1.1 aarch64-unknown-linux-gnu \
        "--with-ogg=${INSTALL_ROOT}/xiph" --disable-examples --disable-spec --disable-oggtest
fi

FFMPEG_SOURCE="${BUILD_ROOT}/ffmpeg-7.1.1"
extract_source "${SOURCE_CACHE}/ffmpeg-7.1.1.tar.xz" "${FFMPEG_SOURCE}"
FFMPEG_BUILD="${BUILD_ROOT}/ffmpeg-arm64"
# Resume bundles that were configured in the source directory by older scripts.
if [[ -f "${FFMPEG_SOURCE}/ffbuild/config.mak" ]]; then
    FFMPEG_BUILD="${FFMPEG_SOURCE}"
fi
mkdir -p "${FFMPEG_BUILD}"
XIPH_PREFIX="${INSTALL_ROOT}/xiph"
(
    cd "${FFMPEG_BUILD}"
    "${FFMPEG_SOURCE}/configure" \
        --prefix="${INSTALL_ROOT}" \
        --target-os=android --arch=aarch64 --cpu=armv8-a \
        --cc="${CC}" --cxx="${CXX}" --ar="${AR}" --ranlib="${RANLIB}" \
        --nm="${TOOLCHAIN}/llvm-nm" --strip="${STRIP}" \
        --pkg-config-flags=--static --pkg-config=pkg-config \
        --extra-cflags="-O2 -fPIC -I${XIPH_PREFIX}/include" \
        --extra-ldflags="-L${XIPH_PREFIX}/lib" \
        --extra-libs="-ltheoraenc -ltheoradec -lvorbisenc -lvorbis -logg -lz -ldl -llog -landroid -lm" \
        --enable-cross-compile --enable-pic --enable-static --disable-shared \
        --disable-programs --disable-doc --disable-debug --disable-network \
        --disable-asm \
        --disable-avdevice --disable-avfilter --disable-postproc \
        --disable-everything --enable-avcodec --enable-avformat --enable-avutil \
        --enable-swscale --enable-swresample --enable-zlib \
        --enable-demuxer=bink --enable-muxer=ogg,mp4 --enable-protocol=file \
        --enable-decoder=bink,binkaudio_dct,binkaudio_rdft,aac,mpeg4 \
        --enable-encoder=libtheora,libvorbis,aac,mpeg4 \
        --enable-libtheora --enable-libvorbis
    make -j"${JOBS:-2}"
    make install
)

FFMPEG_LIB="${INSTALL_ROOT}/libffmpeg.so"
"${CC}" -shared -Wl,-soname,libffmpeg.so -Wl,--no-undefined \
    -Wl,--whole-archive \
    "${INSTALL_ROOT}/lib/libavformat.a" \
    "${INSTALL_ROOT}/lib/libavcodec.a" \
    "${INSTALL_ROOT}/lib/libswresample.a" \
    "${INSTALL_ROOT}/lib/libswscale.a" \
    "${INSTALL_ROOT}/lib/libavutil.a" \
    -Wl,--no-whole-archive \
    "${XIPH_PREFIX}/lib/libtheoraenc.a" \
    "${XIPH_PREFIX}/lib/libtheoradec.a" \
    "${XIPH_PREFIX}/lib/libvorbisenc.a" \
    "${XIPH_PREFIX}/lib/libvorbis.a" \
    "${XIPH_PREFIX}/lib/libogg.a" \
    -landroid -llog -ldl -lz -lm -latomic -lc++_static \
    -o "${FFMPEG_LIB}"

"${STRIP}" --strip-unneeded "${FFMPEG_LIB}"
printf '%s\n' "ffmpeg-7.1.1-theora-v1" > "${READY_MARKER}"
echo "Android FFmpeg with Bink + Theora/Vorbis support: ${FFMPEG_LIB}"
echo "Configure Kagrenac with: cmake --preset godot-android -DKAGRENAC_FFMPEG_ROOT=${INSTALL_ROOT}"
