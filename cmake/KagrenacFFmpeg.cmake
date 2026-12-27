include_guard(GLOBAL)

function(kagrenac_ffmpeg_run directory)
    execute_process(
        COMMAND ${ARGN}
        WORKING_DIRECTORY "${directory}"
        COMMAND_ERROR_IS_FATAL ANY)
endfunction()

function(kagrenac_ffmpeg_source name url checksum source_cache)
    set(archive "${source_cache}/${name}.tar.xz")
    file(LOCK "${archive}.lock" GUARD FUNCTION TIMEOUT 600)
    if(NOT EXISTS "${archive}")
        file(DOWNLOAD "${url}" "${archive}.download"
            TLS_VERIFY ON
            STATUS download_status INACTIVITY_TIMEOUT 60 TIMEOUT 600)
        list(GET download_status 0 download_code)
        if(NOT download_code EQUAL 0)
            file(REMOVE "${archive}.download")
            message(FATAL_ERROR "Could not download ${name}: ${download_status}")
        endif()
        file(SHA256 "${archive}.download" actual_checksum)
        if(NOT actual_checksum STREQUAL checksum)
            file(REMOVE "${archive}.download")
            message(FATAL_ERROR "Checksum mismatch for downloaded ${name}.")
        endif()
        file(RENAME "${archive}.download" "${archive}")
    else()
        file(SHA256 "${archive}" actual_checksum)
        if(NOT actual_checksum STREQUAL checksum)
            message(FATAL_ERROR "Checksum mismatch for ${archive}. Remove it and retry.")
        endif()
    endif()
    if(NOT EXISTS "${source_cache}/${name}/configure")
        string(RANDOM LENGTH 12 nonce)
        set(unpack "${source_cache}/unpack-${nonce}")
        file(MAKE_DIRECTORY "${unpack}")
        file(ARCHIVE_EXTRACT INPUT "${archive}" DESTINATION "${unpack}")
        file(RENAME "${unpack}/${name}" "${source_cache}/${name}")
        file(REMOVE_RECURSE "${unpack}")
    endif()
endfunction()

function(kagrenac_ffmpeg_xiph name version)
    set(source "${source_cache}/${name}-${version}")
    set(binary "${build_dir}/${name}")
    file(MAKE_DIRECTORY "${binary}")
    kagrenac_ffmpeg_run("${binary}" ${build_env} "${shell}" "${source}/configure"
        ${xiph_host_args} "--prefix=${xiph_prefix}" --disable-shared --enable-static ${ARGN})
    kagrenac_ffmpeg_run("${binary}" ${build_env} "${make_tool}" "-j${jobs}")
    kagrenac_ffmpeg_run("${binary}" ${build_env} "${make_tool}" install)
endfunction()

function(kagrenac_prepare_ffmpeg platform root jobs)
    if(NOT platform MATCHES "^(android|desktop)$" OR NOT jobs MATCHES "^[1-9][0-9]*$")
        message(FATAL_ERROR "Expected FFmpeg platform android or desktop and a positive job count")
    endif()

    file(REAL_PATH "${root}" root)
    file(MAKE_DIRECTORY "${KAGRENAC_DEPS_DIR}")
    string(SHA256 bundle_id "${root}")
    file(LOCK "${KAGRENAC_DEPS_DIR}/.kagrenac-ffmpeg-${bundle_id}.lock" GUARD FUNCTION TIMEOUT 3600)

    set(xiph_prefix "${root}/xiph")
    set(required_files include/libavcodec/avcodec.h)
    if(platform STREQUAL "android")
        list(APPEND required_files lib/libffmpeg.so)
        set(marker ".kagrenac-ffmpeg-android-7.1.1-theora-v2")
    else()
        list(APPEND required_files lib/pkgconfig/libavformat.pc
            lib/libavformat.a lib/libavcodec.a lib/libavutil.a lib/libswscale.a lib/libswresample.a
            xiph/lib/libtheoraenc.a xiph/lib/libvorbisenc.a xiph/lib/libogg.a)
        set(marker ".kagrenac-ffmpeg-desktop-7.1.1-theora-v2")
    endif()
    # Reuse the previous layout without recompiling its completed libraries.
    get_filename_component(platform_dir "${root}" DIRECTORY)
    get_filename_component(platform_name "${platform_dir}" NAME)
    set(legacy "${KAGRENAC_DEPS_DIR}/ffmpeg-${platform_name}")
    if(root STREQUAL "${KAGRENAC_DEPS_DIR}/${platform_name}/ffmpeg" AND
       NOT EXISTS "${root}" AND EXISTS "${legacy}/${marker}")
        string(RANDOM LENGTH 12 nonce)
        set(staging "${root}.tmp-${nonce}")
        file(MAKE_DIRECTORY "${staging}")
        file(COPY "${legacy}/include" "${legacy}/${marker}" DESTINATION "${staging}")
        if(platform STREQUAL "android")
            file(COPY "${legacy}/libffmpeg.so" DESTINATION "${staging}")
        else()
            file(COPY "${legacy}/lib" "${legacy}/xiph" DESTINATION "${staging}")
            file(GLOB_RECURSE pc_files "${staging}/lib/*.pc" "${staging}/xiph/*.pc")
            foreach(pc_file IN LISTS pc_files)
                file(READ "${pc_file}" contents)
                string(REPLACE "${legacy}" "${root}" contents "${contents}")
                file(WRITE "${pc_file}" "${contents}")
            endforeach()
        endif()
        file(RENAME "${staging}" "${root}")
        message(STATUS "Migrated completed FFmpeg bundle from ${legacy}")
    endif()
    set(bundle_ready TRUE)
    foreach(relative_path IN LISTS required_files)
        if(NOT EXISTS "${root}/${relative_path}")
            set(bundle_ready FALSE)
        endif()
    endforeach()
    if(bundle_ready AND NOT KAGRENAC_FFMPEG_FORCE_REBUILD AND NOT "$ENV{KAGRENAC_FFMPEG_FORCE_REBUILD}" STREQUAL "1")
        message(STATUS "${platform} FFmpeg bundle already built: ${root}")
        return()
    endif()

    find_program(shell NAMES sh REQUIRED NO_CACHE NO_CMAKE_FIND_ROOT_PATH)
    find_program(make_tool NAMES gmake make REQUIRED NO_CACHE NO_CMAKE_FIND_ROOT_PATH)
    find_program(pkgconf NAMES pkg-config pkgconf REQUIRED NO_CACHE NO_CMAKE_FIND_ROOT_PATH)
    set(build_env "${CMAKE_COMMAND}" -E env)
    set(pc_path "${xiph_prefix}/lib/pkgconfig")
    set(ffmpeg_platform_args)
    set(xiph_host_args)
    set(extra_libs "-ltheoraenc -ltheoradec -lvorbisenc -lvorbis -logg -lz -lm")

    if(platform STREQUAL "android")
        set(ndk "${CMAKE_ANDROID_NDK}")
        if(NOT ndk)
            set(ndk "$ENV{ANDROID_NDK_ROOT}")
        endif()
        if(NOT ndk)
            find_program(ndk_build NAMES ndk-build NO_CACHE NO_CMAKE_FIND_ROOT_PATH)
            if(ndk_build)
                get_filename_component(ndk "${ndk_build}" DIRECTORY)
            endif()
        endif()
        if(NOT EXISTS "${ndk}/build/cmake/android.toolchain.cmake")
            message(FATAL_ERROR "A completed Android FFmpeg bundle or ANDROID_NDK_ROOT is required.")
        endif()
        cmake_host_system_information(RESULT host_system QUERY OS_NAME)
        cmake_host_system_information(RESULT host_arch QUERY OS_PLATFORM)
        string(TOLOWER "${host_system}" host_system)
        if(host_arch STREQUAL "arm64")
            set(host_arch aarch64)
        endif()
        set(host_prebuilt "${ndk}/toolchains/llvm/prebuilt")
        file(GLOB prebuilt_candidates LIST_DIRECTORIES TRUE "${host_prebuilt}/${host_system}-*")
        set(host_candidates "${host_prebuilt}/$ENV{ANDROID_NDK_HOST_TAG}"
            "${host_prebuilt}/${host_system}-${host_arch}" ${prebuilt_candidates})
        foreach(host_path IN LISTS host_candidates)
            if(EXISTS "${host_path}/bin/aarch64-linux-android28-clang")
                set(toolchain "${host_path}/bin")
                set(sysroot "${host_path}/sysroot")
                break()
            endif()
        endforeach()
        if(NOT toolchain)
            message(FATAL_ERROR "Android arm64 API 28 compiler was not found in ${host_prebuilt}")
        endif()
        set(cc "${toolchain}/aarch64-linux-android28-clang")
        set(strip "${toolchain}/llvm-strip")
        list(APPEND build_env
            "CC=${cc}" "CXX=${cc}++" "AR=${toolchain}/llvm-ar"
            "RANLIB=${toolchain}/llvm-ranlib" "STRIP=${strip}"
            "CFLAGS=-O2 -fPIC --sysroot=${sysroot}" "CXXFLAGS=-O2 -fPIC --sysroot=${sysroot}"
            "LDFLAGS=--sysroot=${sysroot} -target aarch64-linux-android28"
            "PKG_CONFIG_PATH=${pc_path}" "PKG_CONFIG_LIBDIR=${pc_path}")
        set(build_triplet "$ENV{ANDROID_NDK_BUILD_TRIPLET}")
        if(NOT build_triplet)
            if(host_system STREQUAL "darwin")
                set(build_triplet "${host_arch}-apple-darwin")
            else()
                set(build_triplet "${host_arch}-unknown-linux-gnu")
            endif()
        endif()
        set(xiph_host_args "--build=${build_triplet}" --host=aarch64-linux-android28)
        set(ffmpeg_platform_args --target-os=android --arch=aarch64 --cpu=armv8-a
            "--cc=${cc}" "--cxx=${cc}++" "--ar=${toolchain}/llvm-ar"
            "--ranlib=${toolchain}/llvm-ranlib" "--nm=${toolchain}/llvm-nm" "--strip=${strip}"
            --enable-cross-compile --disable-asm --disable-avdevice --disable-avfilter --disable-postproc)
        string(APPEND extra_libs " -ldl -llog -landroid")
    else()
        foreach(flag CFLAGS CXXFLAGS)
            if("$ENV{${flag}}" STREQUAL "")
                list(APPEND build_env "${flag}=-O2 -fPIC")
            endif()
        endforeach()
        if(NOT "$ENV{PKG_CONFIG_PATH}" STREQUAL "")
            string(APPEND pc_path ":$ENV{PKG_CONFIG_PATH}")
        endif()
        list(APPEND build_env "PKG_CONFIG_PATH=${pc_path}")
        set(ffmpeg_visibility " -fvisibility=hidden")
    endif()

    set(source_cache "${KAGRENAC_DEPS_DIR}/ffmpeg-src")
    file(MAKE_DIRECTORY "${source_cache}")
    foreach(name ffmpeg-7.1.1 libogg-1.3.5 libvorbis-1.3.7 libtheora-1.1.1)
        if(NOT EXISTS "${source_cache}/${name}.tar.xz" AND
           EXISTS "${KAGRENAC_DEPS_DIR}/video-src/${name}.tar.xz")
            file(LOCK "${source_cache}/${name}.tar.xz.lock" TIMEOUT 600)
            if(NOT EXISTS "${source_cache}/${name}.tar.xz")
                file(COPY_FILE "${KAGRENAC_DEPS_DIR}/video-src/${name}.tar.xz" "${source_cache}/${name}.tar.xz")
            endif()
            file(LOCK "${source_cache}/${name}.tar.xz.lock" RELEASE)
        endif()
    endforeach()
    set(build_dir "${root}/.build")
    file(MAKE_DIRECTORY "${source_cache}")
    kagrenac_ffmpeg_source(ffmpeg-7.1.1 https://ffmpeg.org/releases/ffmpeg-7.1.1.tar.xz
        733984395e0dbbe5c046abda2dc49a5544e7e0e1e2366bba849222ae9e3a03b1 "${source_cache}")
    if(NOT EXISTS "${xiph_prefix}/lib/libogg.a")
        kagrenac_ffmpeg_source(libogg-1.3.5 https://downloads.xiph.org/releases/ogg/libogg-1.3.5.tar.xz
            c4d91be36fc8e54deae7575241e03f4211eb102afb3fc0775fbbc1b740016705 "${source_cache}")
        kagrenac_ffmpeg_xiph(libogg 1.3.5)
    endif()
    if(NOT EXISTS "${xiph_prefix}/lib/libvorbisenc.a")
        kagrenac_ffmpeg_source(libvorbis-1.3.7 https://downloads.xiph.org/releases/vorbis/libvorbis-1.3.7.tar.xz
            b33cc4934322bcbf6efcbacf49e3ca01aadbea4114ec9589d1b1e9d20f72954b "${source_cache}")
        kagrenac_ffmpeg_xiph(libvorbis 1.3.7
            "--with-ogg=${xiph_prefix}" --disable-docs --disable-examples --disable-oggtest)
    endif()
    if(NOT EXISTS "${xiph_prefix}/lib/libtheoraenc.a")
        kagrenac_ffmpeg_source(libtheora-1.1.1 https://downloads.xiph.org/releases/theora/libtheora-1.1.1.tar.xz
            f36da409947aa2b3dcc6af0a8c2e3144bc19db2ed547d64e9171c59c66561c61 "${source_cache}")
        if(platform STREQUAL "android")
            set(xiph_host_args "--build=${build_triplet}" --host=aarch64-unknown-linux-gnu)
        endif()
        kagrenac_ffmpeg_xiph(libtheora 1.1.1
            "--with-ogg=${xiph_prefix}" --disable-examples --disable-spec --disable-oggtest)
    endif()

    set(source "${source_cache}/ffmpeg-7.1.1")
    if(platform STREQUAL "android")
        set(binary "${build_dir}/ffmpeg-arm64")
    else()
        set(binary "${build_dir}/ffmpeg-native")
    endif()
    set(legacy_in_tree "${build_dir}/ffmpeg-7.1.1")
    if(EXISTS "${legacy_in_tree}/ffbuild/config.mak")
        set(source "${legacy_in_tree}")
        set(binary "${legacy_in_tree}")
    endif()
    file(MAKE_DIRECTORY "${binary}")
    kagrenac_ffmpeg_run("${binary}" ${build_env} "${shell}" "${source}/configure"
        "--prefix=${root}" ${ffmpeg_platform_args}
        --pkg-config-flags=--static "--pkg-config=${pkgconf}"
        "--extra-cflags=-O2 -fPIC${ffmpeg_visibility} -I${xiph_prefix}/include"
        "--extra-ldflags=-L${xiph_prefix}/lib" "--extra-libs=${extra_libs}"
        --enable-pic --enable-static --disable-shared
        --disable-programs --disable-doc --disable-debug --disable-network
        --disable-everything --disable-hwaccels --disable-vulkan
        --enable-avcodec --enable-avformat --enable-avutil
        --enable-swscale --enable-swresample --enable-zlib
        --enable-demuxer=bink --enable-muxer=ogg,mp4 --enable-protocol=file
        --enable-decoder=bink,binkaudio_dct,binkaudio_rdft,aac,mpeg4
        --enable-encoder=libtheora,libvorbis,aac,mpeg4 --enable-libtheora --enable-libvorbis)
    kagrenac_ffmpeg_run("${binary}" ${build_env} "${make_tool}" "-j${jobs}")
    kagrenac_ffmpeg_run("${binary}" ${build_env} "${make_tool}" install)

    if(platform STREQUAL "android")
        set(shared_library "${root}/lib/libffmpeg.so")
        kagrenac_ffmpeg_run("${binary}" "${cc}" -shared -Wl,-soname,libffmpeg.so -Wl,--no-undefined
            -Wl,--whole-archive "${root}/lib/libavformat.a" "${root}/lib/libavcodec.a"
            "${root}/lib/libswresample.a" "${root}/lib/libswscale.a" "${root}/lib/libavutil.a"
            -Wl,--no-whole-archive "${xiph_prefix}/lib/libtheoraenc.a" "${xiph_prefix}/lib/libtheoradec.a"
            "${xiph_prefix}/lib/libvorbisenc.a" "${xiph_prefix}/lib/libvorbis.a" "${xiph_prefix}/lib/libogg.a"
            -landroid -llog -ldl -lz -lm -latomic -lc++_static -o "${shared_library}.tmp")
        kagrenac_ffmpeg_run("${binary}" "${strip}" --strip-unneeded "${shared_library}.tmp")
        file(RENAME "${shared_library}.tmp" "${shared_library}")
    endif()
    foreach(relative_path IN LISTS required_files)
        if(NOT EXISTS "${root}/${relative_path}")
            message(FATAL_ERROR "Bundled FFmpeg did not produce ${root}/${relative_path}")
        endif()
    endforeach()
    file(WRITE "${root}/${marker}" "ffmpeg-7.1.1\n")
    message(STATUS "${platform} FFmpeg bundle built: ${root}")
endfunction()
