# KagrenacDependencies.cmake
#
# This is the single owner of external dependencies. Component CMakeLists files
# only define their own targets and consume the dependency targets created here.

include(FetchContent)

set(KAGRENAC_DEPS_DIR "${CMAKE_SOURCE_DIR}/_deps" CACHE PATH
    "Persistent directory for dependency source checkouts and source archives")
# Fetched sources may be shared, but FetchContent's generated projects and
# outputs must be private to this configured target/toolchain build tree. Old
# build trees may still cache _deps directly; migrate those to the per-build
# location while respecting explicit caller overrides.
if(NOT FETCHCONTENT_BASE_DIR OR
   "${FETCHCONTENT_BASE_DIR}" STREQUAL "${KAGRENAC_DEPS_DIR}")
    set(FETCHCONTENT_BASE_DIR "${CMAKE_BINARY_DIR}/_fetchcontent" CACHE PATH
        "FetchContent state isolated to this configured target build" FORCE)
endif()
file(MAKE_DIRECTORY "${KAGRENAC_DEPS_DIR}")

# Make the target identity visible in configure logs and to platform-specific
# dependency checks. CMake's toolchain still owns compiler/sysroot selection.
if(ANDROID AND NOT ANDROID_ABI STREQUAL "arm64-v8a")
    set(_KAGRENAC_TARGET_PLATFORM "android-${ANDROID_ABI}")
elseif(ANDROID OR DEFINED ENV{TERMUX_VERSION})
    set(_KAGRENAC_TARGET_PLATFORM "android-armv8")
elseif(EMSCRIPTEN)
    set(_KAGRENAC_TARGET_PLATFORM "wasm32-emscripten")
elseif(NXDK)
    set(_KAGRENAC_TARGET_PLATFORM "xbox-original-nxdk")
elseif(CMAKE_SYSTEM_NAME MATCHES "[Ww]ii[Uu]")
    set(_KAGRENAC_TARGET_PLATFORM "wiiu-devkitppc")
elseif(CMAKE_SYSTEM_NAME MATCHES "[Pp][Ss]3")
    set(_KAGRENAC_TARGET_PLATFORM "ps3-pspdev")
else()
    string(TOLOWER "${CMAKE_SYSTEM_NAME}-${CMAKE_SYSTEM_PROCESSOR}" _KAGRENAC_TARGET_PLATFORM)
endif()
set(KAGRENAC_TARGET_PLATFORM "${_KAGRENAC_TARGET_PLATFORM}" CACHE STRING
    "Target platform identifier used to scope dependency builds")
set(KAGRENAC_PLATFORM_DEPS_DIR
    "${KAGRENAC_DEPS_DIR}/${KAGRENAC_TARGET_PLATFORM}" CACHE PATH
    "Prebuilt or generated dependencies for this target platform")
if(KAGRENAC_PLATFORM_DEPS_DIR STREQUAL "${KAGRENAC_DEPS_DIR}/targets/${KAGRENAC_TARGET_PLATFORM}")
    set(KAGRENAC_PLATFORM_DEPS_DIR "${KAGRENAC_DEPS_DIR}/${KAGRENAC_TARGET_PLATFORM}" CACHE PATH
        "Prebuilt or generated dependencies for this target platform" FORCE)
endif()
message(STATUS "Kagrenac target platform: ${KAGRENAC_TARGET_PLATFORM}")
message(STATUS "Kagrenac platform dependency root: ${KAGRENAC_PLATFORM_DEPS_DIR}")

macro(kagrenac_add_header_only name include_dir)
    if(NOT TARGET ${name})
        add_library(${name} INTERFACE)
        target_include_directories(${name} INTERFACE "${include_dir}")
    endif()
endmacro()

macro(kagrenac_add_system_header_only name include_dir)
    if(NOT TARGET ${name})
        add_library(${name} INTERFACE)
        target_include_directories(${name} SYSTEM INTERFACE "${include_dir}")
    endif()
endmacro()

# ---------------------------------------------------------------------------
# Header-only dependencies
# ---------------------------------------------------------------------------
if(KAGRENAC_USE_VENDORED AND EXISTS "${CMAKE_SOURCE_DIR}/third_party/nlohmann/json.hpp")
    kagrenac_add_header_only(nlohmann_json "${CMAKE_SOURCE_DIR}/third_party")
else()
    find_package(nlohmann_json QUIET)
    if(nlohmann_json_FOUND AND TARGET nlohmann_json::nlohmann_json)
        add_library(nlohmann_json ALIAS nlohmann_json::nlohmann_json)
    else()
        message(FATAL_ERROR "nlohmann_json not found")
    endif()
endif()


if(EXISTS "${CMAKE_SOURCE_DIR}/third_party/rapidxml/rapidxml.hpp")
    kagrenac_add_header_only(rapidxml "${CMAKE_SOURCE_DIR}/third_party/rapidxml")
else()
    message(FATAL_ERROR "RapidXML not found; expected third_party/rapidxml/rapidxml.hpp")
endif()

if(EXISTS "${CMAKE_SOURCE_DIR}/third_party/tinygltf/tiny_gltf.h")
    kagrenac_add_header_only(tinygltf "${CMAKE_SOURCE_DIR}/third_party/tinygltf")
else()
    find_path(TINYGLTF_INCLUDE_DIR NAMES tiny_gltf.h)
    if(TINYGLTF_INCLUDE_DIR)
        kagrenac_add_header_only(tinygltf "${TINYGLTF_INCLUDE_DIR}")
    else()
        message(FATAL_ERROR "tinygltf not found; provide third_party/tinygltf/tiny_gltf.h")
    endif()
endif()

# stb is deliberately the only vendor tree marked SYSTEM. This suppresses
# warnings from stb itself without suppressing warnings from Kagrenac code.
if(EXISTS "${CMAKE_SOURCE_DIR}/third_party/stb/stb_image.h")
    kagrenac_add_system_header_only(stb "${CMAKE_SOURCE_DIR}/third_party/stb")
else()
    find_path(STB_INCLUDE_DIR NAMES stb_image.h)
    if(STB_INCLUDE_DIR)
        kagrenac_add_system_header_only(stb "${STB_INCLUDE_DIR}")
    else()
        message(WARNING "stb not found; image compilation may fail")
        add_library(stb INTERFACE)
    endif()
endif()

# zlib is used by TES3/TES4 compressed records and BSA/NIF paths. Emscripten
# supplies it through its zlib port; other targets use the platform package.
if(EMSCRIPTEN)
    add_library(kagrenac_emscripten_zlib INTERFACE)
    target_compile_options(kagrenac_emscripten_zlib INTERFACE "-sUSE_ZLIB=1")
    target_link_options(kagrenac_emscripten_zlib INTERFACE "-sUSE_ZLIB=1")
    # Emscripten's port injects its target archive through USE_ZLIB; a Unix
    # `-lz` would instead ask wasm-ld for a standalone library it cannot find.
    add_library(ZLIB::ZLIB ALIAS kagrenac_emscripten_zlib)
elseif(NXDK)
    find_file(NXDK_ZLIB_ARCHIVE libzlib.lib PATHS "${NXDK_DIR}/lib"
        NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH REQUIRED)
    find_path(NXDK_ZLIB_INCLUDE_DIR zlib.h PATHS "${NXDK_DIR}/lib/zlib/zlib"
        NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH REQUIRED)
    add_library(ZLIB::ZLIB STATIC IMPORTED)
    set_target_properties(ZLIB::ZLIB PROPERTIES
        IMPORTED_LOCATION "${NXDK_ZLIB_ARCHIVE}"
        INTERFACE_INCLUDE_DIRECTORIES "${NXDK_ZLIB_INCLUDE_DIR}"
        INTERFACE_COMPILE_DEFINITIONS Z_SOLO)
else()
    find_package(ZLIB REQUIRED)
endif()

# ---------------------------------------------------------------------------
# godot-cpp
# ---------------------------------------------------------------------------
option(KAGRENAC_CACHE_GODOT_CPP "Reuse compatible compiled Godot bindings across presets" ON)
set(KAGRENAC_GODOT_CPP_TARGET godot-cpp)
if(ENABLE_GODOT)
    if(NOT GODOT_CPP_TAG)
        set(GODOT_CPP_TAG "godot-4.3-stable")
    endif()
    if(NOT GODOT_CPP_PATH OR GODOT_CPP_PATH STREQUAL "${KAGRENAC_DEPS_DIR}/godot-cpp-${GODOT_CPP_TAG}")
        set(_legacy_godot_cpp "${KAGRENAC_DEPS_DIR}/godot-cpp-${GODOT_CPP_TAG}")
        if(GODOT_CPP_TAG STREQUAL "godot-4.3-stable")
            set(GODOT_CPP_PATH "${KAGRENAC_DEPS_DIR}/godot-cpp-src")
        else()
            string(MAKE_C_IDENTIFIER "${GODOT_CPP_TAG}" _godot_tag_id)
            set(GODOT_CPP_PATH "${KAGRENAC_DEPS_DIR}/godot-cpp-src-${_godot_tag_id}")
        endif()
        # Existing offline checkouts remain usable during migration.
        if(NOT EXISTS "${GODOT_CPP_PATH}/CMakeLists.txt" AND
           EXISTS "${_legacy_godot_cpp}/CMakeLists.txt")
            set(GODOT_CPP_PATH "${_legacy_godot_cpp}")
        endif()
    endif()
    # Generated bindings and compiler flags belong to the configured build tree.
    set(_godot_cpp_build_dir "${CMAKE_BINARY_DIR}/_deps/godot-cpp")

    if(GODOT_CPP_PREBUILT)
        if(NOT EXISTS "${GODOT_CPP_PREBUILT}")
            message(FATAL_ERROR "GODOT_CPP_PREBUILT does not exist: ${GODOT_CPP_PREBUILT}")
        endif()
        add_library(godot-cpp STATIC IMPORTED GLOBAL)
        set_target_properties(godot-cpp PROPERTIES
            IMPORTED_LOCATION "${GODOT_CPP_PREBUILT}"
            INTERFACE_INCLUDE_DIRECTORIES "${GODOT_CPP_PATH}/include;${GODOT_CPP_PREBUILT_ROOT}/gen/include;${GODOT_CPP_PATH}/gdextension")
        message(STATUS "Godot-cpp: using prebuilt ${GODOT_CPP_PREBUILT}")
    else()
        file(LOCK "${GODOT_CPP_PATH}.lock" TIMEOUT 600)
        if(NOT EXISTS "${GODOT_CPP_PATH}/CMakeLists.txt")
            if(NOT GODOT_CPP_FETCH)
                message(FATAL_ERROR "godot-cpp is unavailable at ${GODOT_CPP_PATH}. Enable GODOT_CPP_FETCH or set GODOT_CPP_PATH.")
            endif()
            message(STATUS "Godot-cpp: fetching ${GODOT_CPP_TAG} into ${GODOT_CPP_PATH}")
            FetchContent_Populate(godot_cpp
                SUBBUILD_DIR   "${FETCHCONTENT_BASE_DIR}/godot-cpp-subbuild"
                GIT_REPOSITORY https://github.com/godotengine/godot-cpp.git
                GIT_TAG        ${GODOT_CPP_TAG}
                GIT_SHALLOW    TRUE
                SOURCE_DIR     "${GODOT_CPP_PATH}"
                BINARY_DIR     "${_godot_cpp_build_dir}"
            )
        endif()
        file(LOCK "${GODOT_CPP_PATH}.lock" RELEASE)
        message(STATUS "Godot-cpp: using ${GODOT_CPP_PATH}")
        add_subdirectory("${GODOT_CPP_PATH}" "${_godot_cpp_build_dir}" EXCLUDE_FROM_ALL)
    endif()

    if(NOT TARGET godot-cpp)
        message(FATAL_ERROR "godot-cpp checkout did not create the expected godot-cpp target")
    endif()

    # The generated wrapper sources are numerous and mostly forward calls into
    # the engine. O1 keeps clean builds practical on small developer machines;
    # projects can select O3 for maximum wrapper optimization.
    if(NOT GODOT_CPP_PREBUILT AND
       CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang" AND
       CMAKE_BUILD_TYPE MATCHES "Release|RelWithDebInfo|MinSizeRel")
        target_compile_options(godot-cpp PRIVATE "-O${GODOT_CPP_OPTIMIZATION_LEVEL}")
    endif()

    if(EMSCRIPTEN)
        target_compile_definitions(godot-cpp INTERFACE WEB_ENABLED UNIX_ENABLED)
        if(NOT GODOT_CPP_PREBUILT)
            target_compile_definitions(godot-cpp PRIVATE WEB_ENABLED UNIX_ENABLED)
            target_compile_options(godot-cpp PRIVATE -sSUPPORT_LONGJMP=wasm)
            # Upstream 4.3 supports feature profiles in SCons only.
            if(GODOT_CPP_TAG STREQUAL "godot-4.3-stable" AND NOT GODOT_CUSTOM_API_FILE)
                find_package(Python3 REQUIRED COMPONENTS Interpreter)
                set(_profile "${CMAKE_SOURCE_DIR}/godowind/web_build_profile.json")
                set(_profile_script "${CMAKE_SOURCE_DIR}/cmake/godot_web_bindings.py")
                set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
                    "${_profile}" "${_profile_script}")
                execute_process(
                    COMMAND "${Python3_EXECUTABLE}" "${_profile_script}"
                        "${GODOT_CPP_PATH}" "${_godot_cpp_build_dir}"
                        "${GODOT_CPP_PATH}/${GODOT_GDEXTENSION_DIR}/extension_api.json" "${_profile}"
                    OUTPUT_VARIABLE _unused_wrappers OUTPUT_STRIP_TRAILING_WHITESPACE
                    COMMAND_ERROR_IS_FATAL ANY)
                get_target_property(_sources godot-cpp SOURCES)
                list(REMOVE_ITEM _sources ${_unused_wrappers})
                set_property(TARGET godot-cpp PROPERTY SOURCES "${_sources}")
            endif()
            # Batch generated wrappers to amortize Emscripten header parsing.
            # Keep hand-written sources separate to preserve file-local symbols.
            get_target_property(_standalone_sources godot-cpp SOURCES)
            list(FILTER _standalone_sources EXCLUDE REGEX "/gen/src/classes/.*\\.cpp$")
            set_source_files_properties(${_standalone_sources} TARGET_DIRECTORY godot-cpp
                PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON)
            set_target_properties(godot-cpp PROPERTIES UNITY_BUILD ON UNITY_BUILD_BATCH_SIZE 16)
        endif()
    endif()

    if(NOT TARGET godot::cpp)
        add_library(godot::cpp ALIAS godot-cpp)
    endif()
    if(NOT TARGET Godot-cpp::Godot-cpp)
        add_library(Godot-cpp::Godot-cpp ALIAS godot-cpp)
    endif()

    if(SILENCE_GODOT_CPP_WARNINGS AND NOT GODOT_CPP_PREBUILT)
        target_compile_options(godot-cpp PRIVATE -w)
        message(STATUS "Godot-cpp warnings: suppressed for godot-cpp only")
    endif()

    if(NOT GODOT_CPP_PREBUILT)
        if(NOT CMAKE_CXX_COMPILER_LAUNCHER)
            find_program(KAGRENAC_CCACHE ccache)
            if(KAGRENAC_CCACHE)
                set_property(TARGET godot-cpp PROPERTY CXX_COMPILER_LAUNCHER
                    "${CMAKE_COMMAND};-E;env;CCACHE_DIR=${KAGRENAC_PLATFORM_DEPS_DIR}/ccache;CCACHE_BASEDIR=${CMAKE_BINARY_DIR};${KAGRENAC_CCACHE}")
            endif()
        endif()
        set_target_properties(godot-cpp PROPERTIES
            POSITION_INDEPENDENT_CODE ON
            FOLDER "dependencies/godot-cpp")
    endif()
    if(NOT GODOT_CPP_PREBUILT)
        include("${CMAKE_CURRENT_LIST_DIR}/KagrenacGodotCppCache.cmake")
        kagrenac_select_godot_cpp("${GODOT_CPP_PATH}" "${_godot_cpp_build_dir}")
    endif()
    if(KAGRENAC_TARGET_PLATFORM MATCHES "^(linux-x86_64|android-armv8)$")
        install(FILES "$<TARGET_FILE:${KAGRENAC_GODOT_CPP_TARGET}>" DESTINATION lib RENAME libgodot-cpp.a)
        get_target_property(_godot_headers ${KAGRENAC_GODOT_CPP_TARGET} INTERFACE_INCLUDE_DIRECTORIES)
        foreach(_header_dir IN LISTS _godot_headers)
            if(IS_ABSOLUTE "${_header_dir}")
                install(DIRECTORY "${_header_dir}/" DESTINATION include
                    FILES_MATCHING PATTERN "*.h" PATTERN "*.hpp" PATTERN "*.inc")
            endif()
        endforeach()
    endif()
endif()

# ---------------------------------------------------------------------------
# FFmpeg
# ---------------------------------------------------------------------------
# Embedded FFmpeg is built from pinned source archives into _deps before Sunder
# is configured. Keep Android and desktop outputs separate because Android
# packages a shared arm64 library while desktop links static archives.
set(KAGRENAC_FFMPEG_RUNTIME_LIBRARY "")
set(_KAGRENAC_ANDROID FALSE)
if(ANDROID OR CMAKE_SYSTEM_NAME STREQUAL "Android" OR DEFINED ENV{TERMUX_VERSION} OR
   KAGRENAC_TARGET_PLATFORM STREQUAL "android-armv8")
    set(_KAGRENAC_ANDROID TRUE)
endif()

set(KAGRENAC_FFMPEG_ROOT "" CACHE PATH "Override the platform FFmpeg bundle directory")
option(KAGRENAC_FFMPEG_FORCE_REBUILD "Reconfigure the bundled FFmpeg build" OFF)
set(KAGRENAC_FFMPEG_BUILD_JOBS "2" CACHE STRING
    "Parallel jobs used when CMake bootstraps the local FFmpeg dependency")
if(NOT KAGRENAC_FFMPEG_BUILD_JOBS MATCHES "^[1-9][0-9]*$")
    message(FATAL_ERROR "KAGRENAC_FFMPEG_BUILD_JOBS must be a positive integer")
endif()

include("${CMAKE_CURRENT_LIST_DIR}/KagrenacFFmpeg.cmake")

if(SUNDER_BUILD_VIDEO AND SUNDER_EMBED_FFMPEG AND _KAGRENAC_ANDROID)
    if(ANDROID AND NOT ANDROID_ABI STREQUAL "arm64-v8a")
        message(FATAL_ERROR
            "The bundled FFmpeg library is built for Android arm64-v8a, but ANDROID_ABI=${ANDROID_ABI}. "
            "Disable SUNDER_EMBED_FFMPEG or provide a matching platform build.")
    elseif(NOT ANDROID AND NOT CMAKE_HOST_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64)$")
        message(FATAL_ERROR
            "The bundled FFmpeg library is built for Termux arm64, but the target processor is "
            "${CMAKE_HOST_SYSTEM_PROCESSOR}.")
    endif()

    if(NOT KAGRENAC_FFMPEG_ROOT)
        set(KAGRENAC_FFMPEG_ROOT "${KAGRENAC_PLATFORM_DEPS_DIR}/ffmpeg")
    endif()

    kagrenac_prepare_ffmpeg(
        "android"
        "${KAGRENAC_FFMPEG_ROOT}"
        "${KAGRENAC_FFMPEG_BUILD_JOBS}")

    set(_ffmpeg_include "${KAGRENAC_FFMPEG_ROOT}/include")
    set(_ffmpeg_library "${KAGRENAC_FFMPEG_ROOT}/libffmpeg.so")

    if(NOT EXISTS "${_ffmpeg_library}")
        message(FATAL_ERROR
            "Android FFmpeg library not found: ${_ffmpeg_library}\n"
            "Check the configure output or set KAGRENAC_FFMPEG_ROOT to a compatible local build.")
    endif()

    if(NOT EXISTS "${_ffmpeg_include}/libavcodec/avcodec.h")
        message(FATAL_ERROR "Android FFmpeg headers not found under ${_ffmpeg_include}")
    endif()
    add_library(ffmpeg_static INTERFACE)
    target_include_directories(ffmpeg_static INTERFACE "${_ffmpeg_include}")
    target_link_libraries(ffmpeg_static INTERFACE "${_ffmpeg_library}")
    set_target_properties(ffmpeg_static PROPERTIES
        INTERFACE_POSITION_INDEPENDENT_CODE ON)

    # Shared Android library under the historical ffmpeg_static target name.
    # Keep the staged/runtime path in sync when callers switch FFmpeg roots.
    # A stale cached library can otherwise be bundled beside an extension
    # linked against a different FFmpeg ABI.
    set(KAGRENAC_FFMPEG_RUNTIME_LIBRARY "${_ffmpeg_library}")
    message(STATUS "Android FFmpeg: locally built library")
    message(STATUS "Android FFmpeg root: ${KAGRENAC_FFMPEG_ROOT}")
    message(STATUS "Android FFmpeg library: ${_ffmpeg_library}")
elseif(SUNDER_BUILD_VIDEO AND SUNDER_EMBED_FFMPEG AND NOT _KAGRENAC_ANDROID)
    if(CMAKE_CROSSCOMPILING OR EMSCRIPTEN OR NXDK OR
       CMAKE_SYSTEM_NAME MATCHES "[Ww]ii[Uu]|[Pp][Ss]3")
        message(FATAL_ERROR
            "SUNDER_EMBED_FFMPEG=ON requires a native desktop FFmpeg build or the Android arm64 build. "
            "Supply a target-matched backend or disable embedded FFmpeg for ${KAGRENAC_TARGET_PLATFORM}.")
    endif()

    if(NOT KAGRENAC_FFMPEG_ROOT)
        set(KAGRENAC_FFMPEG_ROOT "${KAGRENAC_PLATFORM_DEPS_DIR}/ffmpeg")
    endif()

    kagrenac_prepare_ffmpeg(
        "desktop"
        "${KAGRENAC_FFMPEG_ROOT}"
        "${KAGRENAC_FFMPEG_BUILD_JOBS}")

    set(_ffmpeg_pc_dir "${KAGRENAC_FFMPEG_ROOT}/lib/pkgconfig")
    if(NOT EXISTS "${_ffmpeg_pc_dir}/libavformat.pc")
        message(FATAL_ERROR
            "Local desktop FFmpeg pkg-config files were not found under ${_ffmpeg_pc_dir}. "
            "Build/install the FFmpeg Theora bundle into ${KAGRENAC_FFMPEG_ROOT}, "
            "or disable SUNDER_EMBED_FFMPEG to use system ffmpeg.")
    endif()
    foreach(_ffmpeg_archive IN ITEMS
            libavformat.a libavcodec.a libavutil.a libswscale.a libswresample.a)
        if(NOT EXISTS "${KAGRENAC_FFMPEG_ROOT}/lib/${_ffmpeg_archive}")
            message(FATAL_ERROR
                "Embedded desktop FFmpeg is missing ${KAGRENAC_FFMPEG_ROOT}/lib/${_ffmpeg_archive}")
        endif()
    endforeach()

    find_package(PkgConfig REQUIRED)
    # Use a distinct query key when switching bundle roots. FindPkgConfig caches
    # library locations under this prefix, even across CMake reconfiguration.
    string(SHA256 _ffmpeg_query_hash "${KAGRENAC_FFMPEG_ROOT}")
    string(SUBSTRING "${_ffmpeg_query_hash}" 0 12 _ffmpeg_query_hash)
    set(_ffmpeg_query "KAGRENAC_DESKTOP_FFMPEG_${_ffmpeg_query_hash}")

    set(_ffmpeg_saved_pkg_config_path "$ENV{PKG_CONFIG_PATH}")
    set(_ffmpeg_saved_pkg_config_argn "${PKG_CONFIG_ARGN}")
    set(ENV{PKG_CONFIG_PATH}
        "${_ffmpeg_pc_dir}:${KAGRENAC_FFMPEG_ROOT}/xiph/lib/pkgconfig:${_ffmpeg_saved_pkg_config_path}")
    set(PKG_CONFIG_ARGN --static)
    pkg_check_modules(${_ffmpeg_query} REQUIRED IMPORTED_TARGET
        libavformat libavcodec libavutil libswscale libswresample)
    set(PKG_CONFIG_ARGN "${_ffmpeg_saved_pkg_config_argn}")
    set(ENV{PKG_CONFIG_PATH} "${_ffmpeg_saved_pkg_config_path}")

    add_library(ffmpeg_static INTERFACE)
    target_link_libraries(ffmpeg_static INTERFACE PkgConfig::${_ffmpeg_query})
    set(FFMPEG_HAS_THEORA TRUE)
    message(STATUS "Desktop FFmpeg: statically linked local bundle")
    message(STATUS "Desktop FFmpeg root: ${KAGRENAC_FFMPEG_ROOT}")
endif()

if(SUNDER_BUILD_VIDEO AND SUNDER_EMBED_FFMPEG AND TARGET ffmpeg_static)
    install(DIRECTORY "${KAGRENAC_FFMPEG_ROOT}/include/" DESTINATION include)
    if(NOT _KAGRENAC_ANDROID)
        install(DIRECTORY "${KAGRENAC_FFMPEG_ROOT}/lib/" "${KAGRENAC_FFMPEG_ROOT}/xiph/lib/"
            DESTINATION lib FILES_MATCHING PATTERN "*.a")
    endif()
endif()

if(SUNDER_BUILD_VIDEO AND SUNDER_USE_SYSTEM_FFMPEG)
    set(KAGRENAC_SYSTEM_FFMPEG_ALLOWED TRUE)
    if(CMAKE_CROSSCOMPILING OR ANDROID OR EMSCRIPTEN OR NXDK OR
       CMAKE_SYSTEM_NAME MATCHES "[Ww]ii[Uu]|[Pp][Ss]3" OR
       (DEFINED ENV{TERMUX_VERSION} AND ENABLE_GODOT))
        set(KAGRENAC_SYSTEM_FFMPEG_ALLOWED FALSE)
    endif()

    if(KAGRENAC_SYSTEM_FFMPEG_ALLOWED)
        find_program(FFMPEG_EXECUTABLE ffmpeg)
    else()
        message(STATUS "FFmpeg CLI: disabled for ${KAGRENAC_TARGET_PLATFORM} target")
    endif()
    if(FFMPEG_EXECUTABLE)
        message(STATUS "FFmpeg CLI: ${FFMPEG_EXECUTABLE}")
    elseif(KAGRENAC_SYSTEM_FFMPEG_ALLOWED)
        message(WARNING "FFmpeg CLI not found; video conversion will be unavailable")
    endif()
else()
    set(KAGRENAC_SYSTEM_FFMPEG_ALLOWED FALSE)
endif()
