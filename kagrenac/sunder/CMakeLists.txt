# sunder/CMakeLists.txt
project(sunder VERSION 0.2.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# ─── Options ──────────────────────────────────────────────────────────────
# Defaults match the root CMakeLists / desktop presets. Local FFmpeg embedding
# is optional; otherwise native desktop builds can use the system ffmpeg CLI.
option(SUNDER_BUILD_VIDEO "Build video conversion support" ON)
option(SUNDER_EMBED_FFMPEG "Link Kagrenac's locally built FFmpeg libraries" OFF)
option(SUNDER_USE_SYSTEM_FFMPEG "Allow fallback to system ffmpeg executable" ON)

if(CMAKE_SYSTEM_NAME STREQUAL "Android" OR DEFINED ENV{TERMUX_VERSION})
    set(TERMUX_BUILD TRUE)
endif()

# ─── Sources ──────────────────────────────────────────────────────────────
set(SUNDER_CORE_SOURCES
    src/asset_format.cpp
    src/asset_exporter.cpp
    src/asset_manager.cpp
    src/asset_resolver.cpp
    src/stream_loader.cpp
    src/stream.cpp
)
set(SUNDER_ARCHIVE_SOURCES src/bsa_reader.cpp)
set(SUNDER_MESH_SOURCES
    src/gltf_writer.cpp
    src/nif_reader.cpp
    src/nif_document.cpp
    src/nif_scene.cpp
    src/nif_scene_convert.cpp
    src/nif_schema.cpp
    src/nif_converter.cpp
    src/scene_json.cpp
    src/tinygltf_impl.cpp
)
set(SUNDER_TES3_MESH_SOURCES
    src/gltf_exporter.cpp
    src/kf_converter.cpp
    src/nif_scene_tes3.cpp
    src/sky_converter.cpp
    src/terrain.cpp
)
set(SUNDER_TES4PLUS_MESH_SOURCES
    src/kf_tes4plus.cpp
    src/nif_scene_tes4plus.cpp
)
set(SUNDER_IMAGE_SOURCES
    src/dds_decoder.cpp
    src/image_converter.cpp
    src/stb_impl.cpp
    src/tga_decoder.cpp
)
set(SUNDER_VIDEO_SOURCES src/bik_converter.cpp)

# Compile by responsibility, while preserving the single public archive.
set(SUNDER_COMPONENT_TARGETS)
set(SUNDER_COMPONENT_OBJECTS)
foreach(_component IN ITEMS core archive mesh tes3_mesh tes4plus_mesh image video)
    string(TOUPPER "${_component}" _component_upper)
    add_library(sunder_${_component}_obj OBJECT ${SUNDER_${_component_upper}_SOURCES})
    list(APPEND SUNDER_COMPONENT_TARGETS sunder_${_component}_obj)
    list(APPEND SUNDER_COMPONENT_OBJECTS $<TARGET_OBJECTS:sunder_${_component}_obj>)
endforeach()
add_library(sunder STATIC ${SUNDER_COMPONENT_OBJECTS})

target_include_directories(sunder
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
)

foreach(_component IN LISTS SUNDER_COMPONENT_TARGETS)
    set_target_properties(${_component} PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_include_directories(${_component} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${CMAKE_SOURCE_DIR}/common
    )
    if(NOT MSVC)
        target_compile_options(${_component} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    if(TARGET nlohmann_json)
        target_link_libraries(${_component} PRIVATE nlohmann_json)
    elseif(TARGET nlohmann_json::nlohmann_json)
        target_link_libraries(${_component} PRIVATE nlohmann_json::nlohmann_json)
    endif()
    if(TARGET tinygltf)
        target_link_libraries(${_component} PRIVATE tinygltf)
    elseif(TARGET tinygltf::tinygltf)
        target_link_libraries(${_component} PRIVATE tinygltf::tinygltf)
    endif()
    if(TARGET stb)
        target_link_libraries(${_component} PRIVATE stb)
    endif()
    if(TARGET rapidxml)
        target_link_libraries(${_component} PRIVATE rapidxml)
    endif()
    target_link_libraries(${_component} PRIVATE ZLIB::ZLIB)
endforeach()

# nif.xml schema (NifTools) — current shared NIF parser uses file-version rules;
# it does not require a game/product identifier from its callers.
set(KAGRENAC_NIF_XML_PATH "${CMAKE_SOURCE_DIR}/third_party/nif.xml")
if(EXISTS "${KAGRENAC_NIF_XML_PATH}")
    # Must be a C string literal: -DKAGRENAC_NIF_XML="/abs/path/nif.xml"
    target_compile_definitions(sunder_mesh_obj PRIVATE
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
# Local FFmpeg can be linked into desktop tools or bundled beside Android
# consumers. The system executable remains an alternative
# backend for native desktop and Termux builds.
if(SUNDER_BUILD_VIDEO)
    set(_SUNDER_HAVE_FFMPEG FALSE)
    if(SUNDER_EMBED_FFMPEG AND TARGET ffmpeg_static)
        target_link_libraries(sunder PUBLIC ffmpeg_static)
        target_link_libraries(sunder_video_obj PRIVATE ffmpeg_static)
        target_compile_definitions(sunder_video_obj PRIVATE SUNDER_EMBED_FFMPEG=1)
        if(FFMPEG_HAS_THEORA)
            target_compile_definitions(sunder_video_obj PRIVATE FFMPEG_HAS_THEORA=1)
        endif()
        set(_SUNDER_HAVE_FFMPEG TRUE)
        message(STATUS "Sunder: using locally built FFmpeg libraries")
    endif()
    if(SUNDER_USE_SYSTEM_FFMPEG AND KAGRENAC_SYSTEM_FFMPEG_ALLOWED)
        target_compile_definitions(sunder_video_obj PRIVATE SUNDER_USE_FFMPEG_EXECUTABLE=1)
        if(FFMPEG_EXECUTABLE)
            target_compile_definitions(sunder_video_obj PRIVATE FFMPEG_EXECUTABLE="${FFMPEG_EXECUTABLE}")
            set(_SUNDER_HAVE_FFMPEG TRUE)
            message(STATUS "Sunder: system ffmpeg executable: ${FFMPEG_EXECUTABLE}")
        endif()
    endif()
    if(NOT _SUNDER_HAVE_FFMPEG)
        target_compile_definitions(sunder_video_obj PRIVATE SUNDER_NO_VIDEO=1)
        message(WARNING "Sunder: no bundled or system FFmpeg — BIK convert will fail at runtime")
    endif()
endif()

# ─── Thread Safety ────────────────────────────────────────────────────────
# nxdk provides Win32 synchronization through its C++ runtime. The portable
# single-threaded WebAssembly preset has no pthread runtime; std::mutex remains
# available as a single-threaded no-op in the Emscripten C++ runtime. Threaded
# Threaded Web builds enable pthread support in the root configuration.
if(NOT NXDK AND NOT EMSCRIPTEN)
    find_package(Threads REQUIRED)
    target_link_libraries(sunder PRIVATE Threads::Threads)
endif()

# PRIVATE so shared libz.so.1 is not forced into GDExtension link lines.
# Godowind links zlib itself (static on Android).
target_link_libraries(sunder PRIVATE ZLIB::ZLIB)
if(TARGET ZLIB::ZLIB)
    target_include_directories(sunder PUBLIC $<TARGET_PROPERTY:ZLIB::ZLIB,INTERFACE_INCLUDE_DIRECTORIES>)
endif()

if(KAGRENAC_INSTALL_LIBRARIES)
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
endif()
