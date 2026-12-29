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
if(ANDROID OR DEFINED ENV{TERMUX_VERSION})
    if(ANDROID_ABI STREQUAL "armeabi-v7a")
        set(_KAGRENAC_TARGET_PLATFORM "android-armv7")
    elseif(NOT ANDROID_ABI OR ANDROID_ABI STREQUAL "arm64-v8a")
        set(_KAGRENAC_TARGET_PLATFORM "android-armv8")
    else()
        set(_KAGRENAC_TARGET_PLATFORM "android-${ANDROID_ABI}")
    endif()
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
set(KAGRENAC_PLATFORM_ROOT "${CMAKE_SOURCE_DIR}/_build/${KAGRENAC_TARGET_PLATFORM}" CACHE PATH
    "Shared install root for libraries and built dependencies on this platform")
if(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT OR
   CMAKE_INSTALL_PREFIX MATCHES "/_app/" OR
   CMAKE_INSTALL_PREFIX MATCHES "/_prefix/")
    set(CMAKE_INSTALL_PREFIX "${KAGRENAC_PLATFORM_ROOT}" CACHE PATH
        "Kagrenac local install prefix" FORCE)
endif()
# Generated dependency artifacts use the platform root for native targets.
# Android's generated artifacts are scoped by NDK major so changing
# ANDROID_NDK_ROOT cannot silently reuse Godot-C++ or FFmpeg outputs built by a
# different NDK. `_deps/` remains source/archive storage.
set(_KAGRENAC_DEFAULT_PLATFORM_DEPS_DIR "${KAGRENAC_PLATFORM_ROOT}")
if(ANDROID OR
   (KAGRENAC_TARGET_PLATFORM STREQUAL "android-armv8" AND
    DEFINED ENV{ANDROID_NDK_ROOT} AND
    EXISTS "$ENV{ANDROID_NDK_ROOT}/source.properties"))
    file(STRINGS "$ENV{ANDROID_NDK_ROOT}/source.properties" _KAGRENAC_NDK_REVISION
        REGEX "^Pkg.Revision =")
    if(_KAGRENAC_NDK_REVISION MATCHES "= *([0-9]+)\\.")
        set(_KAGRENAC_NDK_MAJOR "${CMAKE_MATCH_1}")
    else()
        message(FATAL_ERROR "Could not read NDK revision from $ENV{ANDROID_NDK_ROOT}/source.properties")
    endif()
    set(_KAGRENAC_DEFAULT_PLATFORM_DEPS_DIR
        "${KAGRENAC_PLATFORM_ROOT}/ndk-r${_KAGRENAC_NDK_MAJOR}")
endif()
if(NOT DEFINED KAGRENAC_PLATFORM_DEPS_DIR OR
   "${KAGRENAC_PLATFORM_DEPS_DIR}" STREQUAL "${KAGRENAC_DEPS_DIR}/${KAGRENAC_TARGET_PLATFORM}" OR
   "${KAGRENAC_PLATFORM_DEPS_DIR}" STREQUAL "${KAGRENAC_PLATFORM_ROOT}")
    set(KAGRENAC_PLATFORM_DEPS_DIR "${_KAGRENAC_DEFAULT_PLATFORM_DEPS_DIR}" CACHE PATH
        "Generated dependency cache for the selected platform/toolchain" FORCE)
endif()
file(MAKE_DIRECTORY "${KAGRENAC_PLATFORM_DEPS_DIR}/lib"
    "${KAGRENAC_PLATFORM_DEPS_DIR}/include")
message(STATUS "Kagrenac target platform: ${KAGRENAC_TARGET_PLATFORM}")
message(STATUS "Kagrenac install prefix: ${CMAKE_INSTALL_PREFIX}")
message(STATUS "Kagrenac platform dependency root: ${KAGRENAC_PLATFORM_DEPS_DIR}")
if(NOT CMAKE_CXX_COMPILER_LAUNCHER)
    find_program(KAGRENAC_CCACHE ccache)
    if(KAGRENAC_CCACHE)
        set(CMAKE_CXX_COMPILER_LAUNCHER
            "${CMAKE_COMMAND};-E;env;CCACHE_DIR=${CMAKE_INSTALL_PREFIX}/.ccache;CCACHE_BASEDIR=${CMAKE_SOURCE_DIR};${KAGRENAC_CCACHE}"
            CACHE STRING "Ccache launcher for this platform prefix" FORCE)
        message(STATUS "Ccache: ${KAGRENAC_CCACHE} (CCACHE_DIR=${CMAKE_INSTALL_PREFIX}/.ccache)")
    endif()
endif()

# Vendored interface targets must be part of the installed export set. Use
# build/install generator expressions so installed packages never reference the
# source checkout.
function(kagrenac_add_header_only name include_dir)
    if(NOT TARGET ${name})
        add_library(${name} INTERFACE)
        target_include_directories(${name} INTERFACE
            "$<BUILD_INTERFACE:${include_dir}>"
            "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>")
        if(KAGRENAC_INSTALL_LIBRARIES)
            install(TARGETS ${name} EXPORT KagrenacTargets)
        endif()
    endif()
endfunction()

function(kagrenac_add_system_header_only name include_dir)
    if(NOT TARGET ${name})
        add_library(${name} INTERFACE)
        target_include_directories(${name} SYSTEM INTERFACE
            "$<BUILD_INTERFACE:${include_dir}>"
            "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>")
        if(KAGRENAC_INSTALL_LIBRARIES)
            install(TARGETS ${name} EXPORT KagrenacTargets)
        endif()
    endif()
endfunction()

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
    if(KAGRENAC_INSTALL_LIBRARIES)
        install(TARGETS kagrenac_emscripten_zlib EXPORT KagrenacTargets)
    endif()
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

set(_KAGRENAC_ANDROID FALSE)
if(ANDROID OR CMAKE_SYSTEM_NAME STREQUAL "Android" OR DEFINED ENV{TERMUX_VERSION} OR
   KAGRENAC_TARGET_PLATFORM STREQUAL "android-armv8")
    set(_KAGRENAC_ANDROID TRUE)
endif()

# ---------------------------------------------------------------------------
# godot-cpp
# ---------------------------------------------------------------------------
# Drop a matching archive at `_build/<platform>/lib/libgodot-cpp.a` and keep
# generated headers at `_build/<platform>/godot-cpp/gen/include`. CMake then
# IMPORTs that archive and does not compile godot-cpp again.
option(KAGRENAC_CACHE_GODOT_CPP "Unused; compiled godot-cpp is imported from the platform prefix" OFF)
option(KAGRENAC_AUTO_FETCH_DEPS "Fetch missing dependency sources automatically" ON)
option(KAGRENAC_UNITY_GODOT_CPP_ANDROID
    "Batch Android godot-cpp generated wrappers to reduce clean-build time" ON)
set(KAGRENAC_GODOT_CPP_ANDROID_UNITY_BATCH_SIZE 8 CACHE STRING
    "Generated godot-cpp wrappers per Android unity translation unit")
if(NOT KAGRENAC_GODOT_CPP_ANDROID_UNITY_BATCH_SIZE MATCHES "^[1-9][0-9]*$")
    message(FATAL_ERROR "KAGRENAC_GODOT_CPP_ANDROID_UNITY_BATCH_SIZE must be a positive integer")
endif()
set(KAGRENAC_GODOT_CPP_TARGET godot-cpp)
if(ENABLE_GODOT)
    if(NOT GODOT_CPP_TAG)
        set(GODOT_CPP_TAG "godot-4.3-stable")
    endif()
    if(NOT GODOT_CPP_PATH)
        set(GODOT_CPP_PATH "${KAGRENAC_DEPS_DIR}/godot-cpp-src")
    endif()

    # Compiled archive: `_build/<platform>[/ndk-rN]/lib/libgodot-cpp.a`
    # Generated headers: `_build/<platform>[/ndk-rN]/godot-cpp/gen/include`
    # Source: `_deps/godot-cpp-src` (headers, and rebuilds only)
    # Discover with locals, not the empty CACHE GODOT_CPP_PREBUILT entry. A
    # previous configure that used add_subdirectory will keep compiling wrappers
    # until this path IMPORTs libgodot-cpp.a.
    set(_godot_cpp_build_dir "${KAGRENAC_PLATFORM_DEPS_DIR}/godot-cpp")
    set(_godot_cpp_installed "${KAGRENAC_PLATFORM_DEPS_DIR}/lib/libgodot-cpp.a")
    set(_godot_cpp_bin_dir "${_godot_cpp_build_dir}/bin")
    set(_godot_cpp_gen "${_godot_cpp_build_dir}/gen/include/godot_cpp/classes/node.hpp")
    set(_godot_cpp_archive "")
    set(_godot_cpp_root "")
    set(_godot_cpp_imported FALSE)

    # Older Android build trees populated GODOT_CPP_PREBUILT with a generic
    # platform archive. Do not import it after the cache root has become
    # NDK-versioned; only accept a prebuilt archive from that matching root.
    if(ANDROID AND GODOT_CPP_PREBUILT AND EXISTS "${GODOT_CPP_PREBUILT}")
        file(REAL_PATH "${GODOT_CPP_PREBUILT}" _godot_cpp_prebuilt_real)
        file(REAL_PATH "${KAGRENAC_PLATFORM_DEPS_DIR}" _godot_cpp_cache_real)
        string(FIND "${_godot_cpp_prebuilt_real}" "${_godot_cpp_cache_real}/" _godot_cpp_cache_match)
        if(NOT _godot_cpp_cache_match EQUAL 0)
            message(STATUS
                "Ignoring Android godot-cpp archive outside the selected NDK cache: ${_godot_cpp_prebuilt_real}")
            set(GODOT_CPP_PREBUILT "" CACHE FILEPATH "Optional prebuilt godot-cpp static library for verification/builds" FORCE)
            set(GODOT_CPP_PREBUILT_ROOT "" CACHE PATH "Root of a prebuilt godot-cpp build containing gen/include" FORCE)
        endif()
    endif()
    if(GODOT_CPP_PREBUILT AND EXISTS "${GODOT_CPP_PREBUILT}")
        set(_godot_cpp_archive "${GODOT_CPP_PREBUILT}")
    elseif(EXISTS "${_godot_cpp_installed}")
        set(_godot_cpp_archive "${_godot_cpp_installed}")
    else()
        if(ANDROID OR _KAGRENAC_ANDROID)
            file(GLOB _godot_cpp_found
                "${_godot_cpp_bin_dir}/libgodot-cpp.android*.a")
        elseif(EMSCRIPTEN)
            file(GLOB _godot_cpp_found "${_godot_cpp_bin_dir}/libgodot-cpp.emscripten*.a")
        else()
            file(GLOB _godot_cpp_found
                "${_godot_cpp_bin_dir}/libgodot-cpp.linux*.a"
                "${_godot_cpp_bin_dir}/libgodot-cpp.a"
                "${CMAKE_SOURCE_DIR}/_build/libgodot-cpp.linux*.a")
        endif()
        if(_godot_cpp_found)
            list(GET _godot_cpp_found 0 _godot_cpp_archive)
            file(MAKE_DIRECTORY "${KAGRENAC_PLATFORM_DEPS_DIR}/lib")
            file(COPY_FILE "${_godot_cpp_archive}" "${_godot_cpp_installed}" ONLY_IF_DIFFERENT)
            set(_godot_cpp_archive "${_godot_cpp_installed}")
        endif()
    endif()

    if(GODOT_CPP_PREBUILT_ROOT AND EXISTS "${GODOT_CPP_PREBUILT_ROOT}/gen/include/godot_cpp/classes/node.hpp")
        set(_godot_cpp_root "${GODOT_CPP_PREBUILT_ROOT}")
    elseif(EXISTS "${_godot_cpp_gen}")
        set(_godot_cpp_root "${_godot_cpp_build_dir}")
    endif()

    if(_godot_cpp_archive AND _godot_cpp_root AND
       NOT EXISTS "${GODOT_CPP_PATH}/include/godot_cpp/core/binder_common.hpp" AND
       KAGRENAC_AUTO_FETCH_DEPS)
        find_package(Git REQUIRED)
        execute_process(COMMAND "${GIT_EXECUTABLE}" clone --depth 1
            --branch "${GODOT_CPP_TAG}"
            https://github.com/godotengine/godot-cpp.git "${GODOT_CPP_PATH}"
            RESULT_VARIABLE _godot_clone_result)
        if(NOT _godot_clone_result EQUAL 0)
            message(FATAL_ERROR "Could not fetch godot-cpp headers for prebuilt library")
        endif()
    endif()
    if(_godot_cpp_archive AND _godot_cpp_root)
        add_library(godot-cpp STATIC IMPORTED GLOBAL)
        set_target_properties(godot-cpp PROPERTIES
            IMPORTED_LOCATION "${_godot_cpp_archive}"
            INTERFACE_INCLUDE_DIRECTORIES "${GODOT_CPP_PATH}/include;${_godot_cpp_root}/gen/include;${GODOT_CPP_PATH}/gdextension"
            INTERFACE_POSITION_INDEPENDENT_CODE ON)
        set(_godot_cpp_imported TRUE)
        set(GODOT_CPP_PREBUILT "${_godot_cpp_archive}" CACHE FILEPATH
            "Prebuilt godot-cpp static library" FORCE)
        set(GODOT_CPP_PREBUILT_ROOT "${_godot_cpp_root}" CACHE PATH
            "Prebuilt godot-cpp tree containing gen/include" FORCE)
        message(STATUS "Godot-cpp: importing ${_godot_cpp_archive}")
        message(STATUS "Godot-cpp: generated headers ${_godot_cpp_root}/gen/include")
    else()
        if(NOT EXISTS "${GODOT_CPP_PATH}/CMakeLists.txt" AND KAGRENAC_AUTO_FETCH_DEPS)
            find_package(Git REQUIRED)
            execute_process(COMMAND "${GIT_EXECUTABLE}" clone --depth 1
                --branch "${GODOT_CPP_TAG}"
                https://github.com/godotengine/godot-cpp.git "${GODOT_CPP_PATH}"
                RESULT_VARIABLE _godot_clone_result)
            if(NOT _godot_clone_result EQUAL 0)
                message(FATAL_ERROR "Could not fetch godot-cpp ${GODOT_CPP_TAG}; check connectivity")
            endif()
        endif()
        if(NOT EXISTS "${GODOT_CPP_PATH}/CMakeLists.txt")
            message(FATAL_ERROR
                "godot-cpp 4.3 source is missing at ${GODOT_CPP_PATH}. "
                "Use the existing checkout at _deps/godot-cpp-src (Godot v4.3). "
                "Or place libgodot-cpp.a in ${CMAKE_INSTALL_PREFIX}/lib/ and gen/include under ${CMAKE_INSTALL_PREFIX}/godot-cpp/.")
        endif()
        message(STATUS "Godot-cpp: compiling from ${GODOT_CPP_PATH}")
        message(STATUS "Godot-cpp: build directory ${_godot_cpp_build_dir}")
        if(NOT _godot_cpp_archive)
            message(STATUS "Godot-cpp: no archive at ${_godot_cpp_installed}")
        endif()
        if(NOT _godot_cpp_root)
            message(STATUS "Godot-cpp: no generated headers at ${_godot_cpp_gen}")
        endif()
        add_subdirectory("${GODOT_CPP_PATH}" "${_godot_cpp_build_dir}" EXCLUDE_FROM_ALL)
        # godot-cpp is created inside its own subdirectory, so CMake does not
        # allow TARGET POST_BUILD commands to be attached from this directory.
        # A wrapper target performs the persistent cache copy after the archive
        # is built without modifying the shared godot-cpp source checkout.
        add_custom_target(kagrenac_cache_godot_cpp
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${KAGRENAC_PLATFORM_DEPS_DIR}/lib"
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                "$<TARGET_FILE:godot-cpp>" "${_godot_cpp_installed}"
            DEPENDS godot-cpp
            COMMENT "Caching godot-cpp archive at ${_godot_cpp_installed}")
    endif()

    if(NOT TARGET godot-cpp)
        message(FATAL_ERROR "godot-cpp checkout did not create the expected godot-cpp target")
    endif()

    # The generated wrapper sources are numerous and mostly forward calls into
    # the engine. O1 keeps clean builds practical on small developer machines;
    # projects can select O3 for maximum wrapper optimization.
    if(NOT _godot_cpp_imported AND
       CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang" AND
       CMAKE_BUILD_TYPE MATCHES "Release|RelWithDebInfo|MinSizeRel")
        target_compile_options(godot-cpp PRIVATE "-O${GODOT_CPP_OPTIMIZATION_LEVEL}")
    endif()

    if(EMSCRIPTEN)
        target_compile_definitions(godot-cpp INTERFACE WEB_ENABLED UNIX_ENABLED)
        if(NOT _godot_cpp_imported)
            target_compile_definitions(godot-cpp PRIVATE WEB_ENABLED UNIX_ENABLED)
            target_compile_options(godot-cpp PRIVATE -sSUPPORT_LONGJMP=wasm)
            # Upstream 4.3 supports feature profiles in SCons only.
            if(GODOT_CPP_TAG STREQUAL "godot-4.3-stable" AND NOT GODOT_CUSTOM_API_FILE)
                find_package(Python3 REQUIRED COMPONENTS Interpreter)
                set(_profile "${CMAKE_SOURCE_DIR}/kagrenac/godowind/web_build_profile.json")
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

    if(ANDROID AND KAGRENAC_UNITY_GODOT_CPP_ANDROID AND NOT _godot_cpp_imported)
        # Android clean builds otherwise compile nearly a thousand generated
        # wrappers as separate translation units. Match the existing Web
        # strategy: batch only generated class wrappers, leaving hand-written
        # sources independent so file-local symbols cannot collide.
        get_target_property(_android_standalone_sources godot-cpp SOURCES)
        list(FILTER _android_standalone_sources EXCLUDE
            REGEX "/gen/src/classes/.*\\.cpp$")
        set_source_files_properties(${_android_standalone_sources} TARGET_DIRECTORY godot-cpp
            PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON)
        set_target_properties(godot-cpp PROPERTIES
            UNITY_BUILD ON
            UNITY_BUILD_BATCH_SIZE ${KAGRENAC_GODOT_CPP_ANDROID_UNITY_BATCH_SIZE})
        message(STATUS
            "Godot-cpp Android unity batches: ${KAGRENAC_GODOT_CPP_ANDROID_UNITY_BATCH_SIZE} generated wrappers")
    endif()

    if(NOT TARGET godot::cpp)
        add_library(godot::cpp ALIAS godot-cpp)
    endif()
    if(NOT TARGET Godot-cpp::Godot-cpp)
        add_library(Godot-cpp::Godot-cpp ALIAS godot-cpp)
    endif()

    if(SILENCE_GODOT_CPP_WARNINGS AND NOT _godot_cpp_imported)
        target_compile_options(godot-cpp PRIVATE -w)
        message(STATUS "Godot-cpp warnings: suppressed for godot-cpp only")
    endif()

    if(NOT _godot_cpp_imported)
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
    if(KAGRENAC_INSTALL_LIBRARIES AND
       KAGRENAC_TARGET_PLATFORM MATCHES "^(linux-x86_64|android-armv8)$")
        install(FILES "$<TARGET_FILE:${KAGRENAC_GODOT_CPP_TARGET}>" DESTINATION lib RENAME libgodot-cpp.a)
        if(_godot_cpp_imported)
            set(_generated_include "${_godot_cpp_root}/gen/include")
        else()
            set(_generated_include "${_godot_cpp_build_dir}/gen/include")
        endif()
        install(DIRECTORY "${GODOT_CPP_PATH}/include/" "${_generated_include}/"
            DESTINATION include FILES_MATCHING PATTERN "*.hpp" PATTERN "*.h" PATTERN "*.inc")
        install(FILES "${GODOT_CPP_PATH}/gdextension/gdextension_interface.h" DESTINATION include)
    endif()
endif()

# ---------------------------------------------------------------------------
# FFmpeg
# ---------------------------------------------------------------------------
# Embedded FFmpeg is built from pinned source archives in `_deps/ffmpeg-src`
# and installed into `_build/<platform>/ffmpeg`. Keep Android and desktop
# outputs separate because Android packages a shared arm64 library while
# desktop links static archives.
set(KAGRENAC_FFMPEG_RUNTIME_LIBRARY "")

set(KAGRENAC_FFMPEG_ROOT "" CACHE PATH "Override the platform FFmpeg bundle directory")
option(KAGRENAC_FFMPEG_FORCE_REBUILD "Reconfigure the bundled FFmpeg build" OFF)
set(KAGRENAC_FFMPEG_BUILD_JOBS "2" CACHE STRING
    "Parallel jobs used when CMake bootstraps the local FFmpeg dependency")
if(NOT KAGRENAC_FFMPEG_BUILD_JOBS MATCHES "^[1-9][0-9]*$")
    message(FATAL_ERROR "KAGRENAC_FFMPEG_BUILD_JOBS must be a positive integer")
endif()

include("${CMAKE_CURRENT_LIST_DIR}/KagrenacFFmpeg.cmake")

if(NOT KAGRENAC_FFMPEG_ROOT OR
   "${KAGRENAC_FFMPEG_ROOT}" STREQUAL "${KAGRENAC_DEPS_DIR}/${KAGRENAC_TARGET_PLATFORM}/ffmpeg" OR
   "${KAGRENAC_FFMPEG_ROOT}" STREQUAL "${KAGRENAC_PLATFORM_ROOT}/ffmpeg")
    set(KAGRENAC_FFMPEG_ROOT "${KAGRENAC_PLATFORM_DEPS_DIR}/ffmpeg" CACHE PATH
        "Override the platform FFmpeg bundle directory" FORCE)
endif()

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

    kagrenac_prepare_ffmpeg(
        "android"
        "${KAGRENAC_FFMPEG_ROOT}"
        "${KAGRENAC_FFMPEG_BUILD_JOBS}")

    set(_ffmpeg_include "${KAGRENAC_FFMPEG_ROOT}/include")
    set(_ffmpeg_library "${KAGRENAC_FFMPEG_ROOT}/lib/libffmpeg.so")

    if(NOT EXISTS "${_ffmpeg_library}")
        message(FATAL_ERROR
            "Android FFmpeg library not found: ${_ffmpeg_library}\n"
            "Check the configure output or set KAGRENAC_FFMPEG_ROOT to a compatible local build.")
    endif()

    if(NOT EXISTS "${_ffmpeg_include}/libavcodec/avcodec.h")
        message(FATAL_ERROR "Android FFmpeg headers not found under ${_ffmpeg_include}")
    endif()
    add_library(ffmpeg_static INTERFACE)
    target_include_directories(ffmpeg_static INTERFACE
        "$<BUILD_INTERFACE:${_ffmpeg_include}>" "$<INSTALL_INTERFACE:include>")
    target_link_libraries(ffmpeg_static INTERFACE
        "$<BUILD_INTERFACE:${_ffmpeg_library}>"
        "$<INSTALL_INTERFACE:ffmpeg>")
    target_link_directories(ffmpeg_static INTERFACE "$<INSTALL_INTERFACE:lib>")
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
    target_link_libraries(ffmpeg_static INTERFACE
        "$<BUILD_INTERFACE:PkgConfig::${_ffmpeg_query}>"
        "$<INSTALL_INTERFACE:avformat;avcodec;swresample;swscale;avutil;theoraenc;theoradec;vorbisenc;vorbis;ogg;z;m>")
    target_link_directories(ffmpeg_static INTERFACE
        "$<INSTALL_INTERFACE:lib>")
    set(FFMPEG_HAS_THEORA TRUE)
    message(STATUS "Desktop FFmpeg: statically linked local bundle")
    message(STATUS "Desktop FFmpeg root: ${KAGRENAC_FFMPEG_ROOT}")
endif()

if(KAGRENAC_INSTALL_LIBRARIES AND SUNDER_BUILD_VIDEO AND SUNDER_EMBED_FFMPEG AND TARGET ffmpeg_static)
    install(TARGETS ffmpeg_static EXPORT KagrenacTargets)
    install(DIRECTORY "${KAGRENAC_FFMPEG_ROOT}/include/" DESTINATION include)
    if(_KAGRENAC_ANDROID)
        install(FILES "${_ffmpeg_library}" DESTINATION lib)
    else()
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
