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
if(ANDROID)
    set(_KAGRENAC_TARGET_PLATFORM "android-${ANDROID_ABI}")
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
    "${KAGRENAC_DEPS_DIR}/targets/${KAGRENAC_TARGET_PLATFORM}" CACHE PATH
    "Prebuilt or generated dependencies for this target platform")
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
if(ENABLE_GODOT)
    if(NOT GODOT_CPP_TAG)
        set(GODOT_CPP_TAG "godot-4.3-stable")
    endif()
    if(NOT GODOT_CPP_PATH)
        set(GODOT_CPP_PATH "${KAGRENAC_DEPS_DIR}/godot-cpp-${GODOT_CPP_TAG}" CACHE PATH
            "Existing tag-specific godot-cpp checkout; empty selects FetchContent")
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
    elseif(EXISTS "${GODOT_CPP_PATH}/CMakeLists.txt")
        message(STATUS "Godot-cpp: using ${GODOT_CPP_PATH}")
        add_subdirectory("${GODOT_CPP_PATH}" "${_godot_cpp_build_dir}")
    elseif(GODOT_CPP_FETCH)
        # Prefer GODOT_CPP_TAG (root cache); accept legacy GODOT_CPP_GIT_TAG from older build.sh.
        if(NOT GODOT_CPP_TAG AND GODOT_CPP_GIT_TAG)
            set(GODOT_CPP_TAG "${GODOT_CPP_GIT_TAG}")
        endif()
        message(STATUS "Godot-cpp: fetching ${GODOT_CPP_TAG} into ${GODOT_CPP_PATH}")
        FetchContent_Declare(godot_cpp
            GIT_REPOSITORY https://github.com/godotengine/godot-cpp.git
            GIT_TAG        ${GODOT_CPP_TAG}
            GIT_SHALLOW    TRUE
            SOURCE_DIR     "${GODOT_CPP_PATH}"
            BINARY_DIR     "${_godot_cpp_build_dir}"
        )
        FetchContent_MakeAvailable(godot_cpp)
    else()
        message(FATAL_ERROR
            "ENABLE_GODOT=ON but godot-cpp is unavailable.\n"
            "Expected: ${GODOT_CPP_PATH}\n"
            "Or enable GODOT_CPP_FETCH=ON.")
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
        set_target_properties(godot-cpp PROPERTIES
            POSITION_INDEPENDENT_CODE ON
            FOLDER "dependencies/godot-cpp")
    endif()
endif()

# ---------------------------------------------------------------------------
# FFmpeg
# ---------------------------------------------------------------------------
# Embedded FFmpeg is Android/Termux only: the vendored prebuilt is arm64-v8a
# (libffmpeg.so). Linking it on desktop Linux/macOS fails with
# "file in wrong format". Desktop builds use the system ffmpeg executable.
#
# Upstream Android prebuilt: https://github.com/hzw1199/Android-FFmpeg-Prebuilt
# FFmpeg 9.0, arm64-v8a, LGPL, minSdk 28.
set(_KAGRENAC_ANDROID FALSE)
if(ANDROID OR CMAKE_SYSTEM_NAME STREQUAL "Android" OR DEFINED ENV{TERMUX_VERSION})
    set(_KAGRENAC_ANDROID TRUE)
endif()

if(SUNDER_BUILD_VIDEO AND SUNDER_EMBED_FFMPEG AND _KAGRENAC_ANDROID)
    if(ANDROID AND NOT ANDROID_ABI STREQUAL "arm64-v8a")
        message(FATAL_ERROR
            "The bundled FFmpeg library is built for Android arm64-v8a, but ANDROID_ABI=${ANDROID_ABI}. "
            "Disable SUNDER_EMBED_FFMPEG or provide a matching platform build.")
    elseif(DEFINED ENV{TERMUX_VERSION} AND
           NOT CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64)$")
        message(FATAL_ERROR
            "The bundled FFmpeg library is built for Termux arm64, but the target processor is "
            "${CMAKE_SYSTEM_PROCESSOR}.")
    endif()

    set(KAGRENAC_FFMPEG_ROOT "" CACHE PATH
        "Existing Android FFmpeg prebuilt root (contains include/ and libffmpeg.so)")
    set(KAGRENAC_FFMPEG_VERSION "9.0" CACHE STRING
        "Android FFmpeg prebuilt version")
    set(KAGRENAC_FFMPEG_PREBUILT_URL
        "https://github.com/hzw1199/Android-FFmpeg-Prebuilt/archive/refs/heads/main.zip"
        CACHE STRING "Android FFmpeg prebuilt archive URL")

    if(NOT KAGRENAC_FFMPEG_ROOT)
        set(KAGRENAC_FFMPEG_ROOT
            "${KAGRENAC_PLATFORM_DEPS_DIR}/ffmpeg-${KAGRENAC_FFMPEG_VERSION}" CACHE PATH
            "Existing FFmpeg build matching this target platform" FORCE)
    endif()

    set(_ffmpeg_include "${KAGRENAC_FFMPEG_ROOT}/include")
    set(_ffmpeg_library "${KAGRENAC_FFMPEG_ROOT}/libffmpeg.so")

    if(NOT EXISTS "${_ffmpeg_library}")
        set(_ffmpeg_archive "${KAGRENAC_PLATFORM_DEPS_DIR}/ffmpeg-prebuilt.zip")
        set(_ffmpeg_unpack "${KAGRENAC_PLATFORM_DEPS_DIR}/ffmpeg-prebuilt-unpack")
        file(MAKE_DIRECTORY "${_ffmpeg_unpack}")

        message(STATUS "Android FFmpeg: downloading ${KAGRENAC_FFMPEG_PREBUILT_URL}")
        file(DOWNLOAD
            "${KAGRENAC_FFMPEG_PREBUILT_URL}"
            "${_ffmpeg_archive}"
            SHOW_PROGRESS
            STATUS _ffmpeg_download_status
            TLS_VERIFY ON
        )
        list(GET _ffmpeg_download_status 0 _ffmpeg_download_code)
        list(GET _ffmpeg_download_status 1 _ffmpeg_download_message)
        if(NOT _ffmpeg_download_code EQUAL 0)
            message(FATAL_ERROR
                "Failed to download Android FFmpeg prebuilt: ${_ffmpeg_download_message}\n"
                "URL: ${KAGRENAC_FFMPEG_PREBUILT_URL}")
        endif()

        file(ARCHIVE_EXTRACT INPUT "${_ffmpeg_archive}" DESTINATION "${_ffmpeg_unpack}")
        file(GLOB _ffmpeg_roots LIST_DIRECTORIES TRUE "${_ffmpeg_unpack}/Android-FFmpeg-Prebuilt-*")
        list(LENGTH _ffmpeg_roots _ffmpeg_root_count)
        if(_ffmpeg_root_count LESS 1)
            message(FATAL_ERROR "Downloaded Android FFmpeg archive has an unexpected layout")
        endif()
        list(GET _ffmpeg_roots 0 _ffmpeg_repo_root)

        set(_ffmpeg_version_dir "${_ffmpeg_repo_root}/ffmpeg-${KAGRENAC_FFMPEG_VERSION}")
        if(NOT EXISTS "${_ffmpeg_version_dir}/libffmpeg.so")
            message(FATAL_ERROR
                "Downloaded Android FFmpeg archive does not contain ffmpeg-${KAGRENAC_FFMPEG_VERSION}/libffmpeg.so")
        endif()

        file(MAKE_DIRECTORY "${KAGRENAC_PLATFORM_DEPS_DIR}")
        file(COPY "${_ffmpeg_version_dir}/" DESTINATION "${KAGRENAC_FFMPEG_ROOT}")
    endif()

    if(NOT EXISTS "${_ffmpeg_include}/libavcodec/avcodec.h")
        message(FATAL_ERROR "Android FFmpeg headers not found under ${_ffmpeg_include}")
    endif()
    if(NOT EXISTS "${_ffmpeg_library}")
        message(FATAL_ERROR "Android FFmpeg library not found: ${_ffmpeg_library}")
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
    set(KAGRENAC_FFMPEG_RUNTIME_LIBRARY "${_ffmpeg_library}" CACHE FILEPATH
        "Android FFmpeg runtime shared library" FORCE)
    message(STATUS "Android FFmpeg: ${KAGRENAC_FFMPEG_VERSION} prebuilt")
    message(STATUS "Android FFmpeg root: ${KAGRENAC_FFMPEG_ROOT}")
    message(STATUS "Android FFmpeg library: ${_ffmpeg_library}")
elseif(SUNDER_BUILD_VIDEO AND SUNDER_EMBED_FFMPEG AND NOT _KAGRENAC_ANDROID)
    message(WARNING
        "SUNDER_EMBED_FFMPEG=ON is Android/Termux only (arm64 prebuilt). "
        "This host will use the system ffmpeg executable instead.")
endif()

if(SUNDER_BUILD_VIDEO AND SUNDER_USE_SYSTEM_FFMPEG AND NOT TARGET ffmpeg_static)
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
