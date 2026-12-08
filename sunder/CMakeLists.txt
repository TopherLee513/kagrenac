# sunder/CMakeLists.txt
project(sunder VERSION 0.2.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# ─── Options ──────────────────────────────────────────────────────────────
# Defaults match the root CMakeLists / desktop presets. Embedded FFmpeg is
# Android arm64-only; desktop builds should use the system ffmpeg CLI.
option(SUNDER_BUILD_VIDEO "Build video conversion support" ON)
option(SUNDER_EMBED_FFMPEG "Link Android FFmpeg prebuilt (Android/Termux only)" OFF)
option(SUNDER_USE_SYSTEM_FFMPEG "Allow fallback to system ffmpeg executable" ON)

if(CMAKE_SYSTEM_NAME STREQUAL "Android" OR DEFINED ENV{TERMUX_VERSION})
    set(TERMUX_BUILD TRUE)
endif()

# ─── Sources ──────────────────────────────────────────────────────────────
set(SUNDER_SOURCES
    src/asset_format.cpp
    src/asset_exporter.cpp
    src/asset_manager.cpp
    src/asset_resolver.cpp
    src/bik_converter.cpp
    src/bsa_reader.cpp
    src/dds_decoder.cpp
    src/gltf_exporter.cpp
    src/gltf_writer.cpp
    src/image_converter.cpp
    src/kf_converter.cpp
    src/nif_reader.cpp
    src/nif_document.cpp
    src/nif_scene.cpp
    src/nif_schema.cpp
    src/nif_converter.cpp
    src/sky_converter.cpp
    src/stb_impl.cpp
    src/stream_loader.cpp
    src/scene_json.cpp
    src/stream.cpp
    src/terrain.cpp          # ADDED: New terrain processing
    src/tga_decoder.cpp
    src/tinygltf_impl.cpp
)

# ─── Library ──────────────────────────────────────────────────────────────
add_library(sunder ${SUNDER_SOURCES})

target_include_directories(sunder
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

# nif.xml schema (NifTools) — authoritative block layouts for TES3+
set(KAGRENAC_NIF_XML_PATH "${CMAKE_SOURCE_DIR}/third_party/nif.xml")
if(EXISTS "${KAGRENAC_NIF_XML_PATH}")
    # Must be a C string literal: -DKAGRENAC_NIF_XML="/abs/path/nif.xml"
    target_compile_definitions(sunder PRIVATE
        "KAGRENAC_NIF_XML=\"${KAGRENAC_NIF_XML_PATH}\"")
    message(STATUS "Sunder: nif.xml schema at ${KAGRENAC_NIF_XML_PATH}")
else()
    message(WARNING "Sunder: third_party/nif.xml missing — unknown NIF blocks cannot be schema-skipped")
endif()

# ─── Dependencies ─────────────────────────────────────────────────────────
if(TARGET nlohmann_json)
    target_link_libraries(sunder PUBLIC nlohmann_json)
elseif(TARGET nlohmann_json::nlohmann_json)
    target_link_libraries(sunder PUBLIC nlohmann_json::nlohmann_json)
endif()

if(TARGET tinygltf)
    target_link_libraries(sunder PUBLIC tinygltf)
elseif(TARGET tinygltf::tinygltf)
    target_link_libraries(sunder PUBLIC tinygltf::tinygltf)
endif()

if(TARGET stb)
    target_link_libraries(sunder PUBLIC stb)
endif()



if(TARGET rapidxml)
    target_link_libraries(sunder PUBLIC rapidxml)
endif()

# ─── FFmpeg ───────────────────────────────────────────────────────────────
# The Android GDExtension bundles libffmpeg.so so .bik conversion works inside
# the Godot editor, which cannot see Termux's binaries or libraries. A Termux
# CLI build leaves that library out and runs the ffmpeg package instead.
# When both are enabled, conversion prefers the executable and falls back to
# the bundled library.
if(SUNDER_BUILD_VIDEO)
    set(_SUNDER_HAVE_FFMPEG FALSE)
    if(SUNDER_EMBED_FFMPEG AND TARGET ffmpeg_static)
        target_link_libraries(sunder PUBLIC ffmpeg_static)
        target_compile_definitions(sunder PUBLIC SUNDER_EMBED_FFMPEG=1)
        if(FFMPEG_HAS_THEORA)
            target_compile_definitions(sunder PUBLIC FFMPEG_HAS_THEORA=1)
        endif()
        set(_SUNDER_HAVE_FFMPEG TRUE)
        message(STATUS "Sunder: bundling Android FFmpeg for the GDExtension")
    endif()
    if(SUNDER_USE_SYSTEM_FFMPEG AND KAGRENAC_SYSTEM_FFMPEG_ALLOWED AND FFMPEG_EXECUTABLE)
        target_compile_definitions(sunder PRIVATE SUNDER_USE_FFMPEG_EXECUTABLE=1)
        target_compile_definitions(sunder PRIVATE FFMPEG_EXECUTABLE="${FFMPEG_EXECUTABLE}")
        set(_SUNDER_HAVE_FFMPEG TRUE)
        message(STATUS "Sunder: system ffmpeg executable: ${FFMPEG_EXECUTABLE}")
    endif()
    if(NOT _SUNDER_HAVE_FFMPEG)
        target_compile_definitions(sunder PRIVATE SUNDER_NO_VIDEO=1)
        message(WARNING "Sunder: no bundled or system FFmpeg — BIK convert will fail at runtime")
    endif()
endif()

# ─── Thread Safety ────────────────────────────────────────────────────────
# nxdk provides Win32 synchronization through its C++ runtime. The portable
# single-threaded WebAssembly preset has no pthread runtime; std::mutex remains
# available as a single-threaded no-op in the Emscripten C++ runtime. Threaded
# Godot Web builds enable pthread support in the root configuration.
if(NOT NXDK AND NOT EMSCRIPTEN)
    find_package(Threads REQUIRED)
    target_link_libraries(sunder PRIVATE Threads::Threads)
endif()

# PRIVATE so shared libz.so.1 is not forced into GDExtension link lines.
# Godowind links zlib itself (static on Android).
target_include_directories(sunder PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../common")
target_link_libraries(sunder PRIVATE ZLIB::ZLIB)
if(TARGET ZLIB::ZLIB)
    target_include_directories(sunder PUBLIC $<TARGET_PROPERTY:ZLIB::ZLIB,INTERFACE_INCLUDE_DIRECTORIES>)
endif()

if(NOT MSVC)
    target_compile_options(sunder PRIVATE -Wall -Wextra -Wpedantic)
endif()

install(TARGETS sunder
    EXPORT KagrenacTargets
    LIBRARY DESTINATION lib
    ARCHIVE DESTINATION lib
    INCLUDES DESTINATION include
)

install(DIRECTORY include/sunder
    DESTINATION include
    FILES_MATCHING
        PATTERN "*.hpp"
)
