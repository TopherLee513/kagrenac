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
# Compile by responsibility. Each group has a build-tree static component
# archive backed by the same object files; `sunder` remains the compatibility
# aggregate used by existing executables and the Godot extension. Keeping the
# object targets avoids compiling a source file twice when both forms are
# requested in one build.
set(SUNDER_COMPONENT_TARGETS)
set(SUNDER_COMPONENT_OBJECTS)
foreach(_component IN ITEMS core archive)
    string(TOUPPER "${_component}" _component_upper)
    add_library(sunder_${_component}_obj OBJECT ${SUNDER_${_component_upper}_SOURCES})
    list(APPEND SUNDER_COMPONENT_TARGETS sunder_${_component}_obj)
    list(APPEND SUNDER_COMPONENT_OBJECTS $<TARGET_OBJECTS:sunder_${_component}_obj>)

    add_library(sunder_${_component}_lib STATIC $<TARGET_OBJECTS:sunder_${_component}_obj>)
    add_library(Kagrenac::sunder_${_component} ALIAS sunder_${_component}_lib)
    string(REPLACE "_" "-" _output_component "${_component}")
    set_target_properties(sunder_${_component}_lib PROPERTIES
        OUTPUT_NAME "sunder-${_output_component}"
        POSITION_INDEPENDENT_CODE ON
    )
    target_include_directories(sunder_${_component}_lib PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    )
    target_link_libraries(sunder_${_component}_lib PUBLIC
        ZLIB::ZLIB
    )
    if(TARGET nlohmann_json)
        target_link_libraries(sunder_${_component}_lib PUBLIC nlohmann_json)
    elseif(TARGET nlohmann_json::nlohmann_json)
        target_link_libraries(sunder_${_component}_lib PUBLIC nlohmann_json::nlohmann_json)
    endif()
    if(TARGET tinygltf)
        target_link_libraries(sunder_${_component}_lib PUBLIC tinygltf)
    elseif(TARGET tinygltf::tinygltf)
        target_link_libraries(sunder_${_component}_lib PUBLIC tinygltf::tinygltf)
    endif()
    if(TARGET stb)
        target_link_libraries(sunder_${_component}_lib PUBLIC stb)
    endif()
    if(TARGET rapidxml)
        target_link_libraries(sunder_${_component}_lib PUBLIC rapidxml)
    endif()
endforeach()

add_subdirectory(sunder-mesh)
add_subdirectory(sunder-image)
add_subdirectory(sunder-video)
list(APPEND SUNDER_COMPONENT_TARGETS
    sunder_mesh_obj
    sunder_tes3_mesh_obj
    sunder_tes4plus_mesh_obj
    sunder_image_obj
    sunder_video_obj
)
list(APPEND SUNDER_COMPONENT_OBJECTS
    $<TARGET_OBJECTS:sunder_mesh_obj>
    $<TARGET_OBJECTS:sunder_tes3_mesh_obj>
    $<TARGET_OBJECTS:sunder_tes4plus_mesh_obj>
    $<TARGET_OBJECTS:sunder_image_obj>
)
list(APPEND SUNDER_COMPONENT_OBJECTS $<TARGET_OBJECTS:sunder_video_obj>)

add_library(sunder STATIC ${SUNDER_COMPONENT_OBJECTS})

# Component archives are useful to in-tree consumers that need one handler.
# Preserve lower-level dependencies as transitive links while leaving the
# aggregate archive unchanged for current downstream link lines.
target_link_libraries(sunder_core_lib PUBLIC sunder_archive_lib)
target_link_libraries(sunder_mesh_lib PUBLIC sunder_core_lib)
target_link_libraries(sunder_tes3_mesh_lib PUBLIC sunder_mesh_lib sunder_core_lib)
target_link_libraries(sunder_tes4plus_mesh_lib PUBLIC sunder_mesh_lib sunder_core_lib)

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

if(SUNDER_EMBED_FFMPEG AND TARGET ffmpeg_static)
    target_link_libraries(sunder PUBLIC ffmpeg_static)
endif()

# ─── Thread Safety ────────────────────────────────────────────────────────
# nxdk provides Win32 synchronization through its C++ runtime. The portable
# single-threaded WebAssembly preset has no pthread runtime; std::mutex remains
# available as a single-threaded no-op in the Emscripten C++ runtime. Threaded
# Threaded Web builds enable pthread support in the root configuration.
if(NOT NXDK AND NOT EMSCRIPTEN)
    find_package(Threads REQUIRED)
    target_link_libraries(sunder PRIVATE Threads::Threads)
    target_link_libraries(sunder_core_lib PUBLIC Threads::Threads)
    target_link_libraries(sunder_archive_lib PUBLIC Threads::Threads)
    target_link_libraries(sunder_mesh_lib PUBLIC Threads::Threads)
    target_link_libraries(sunder_tes3_mesh_lib PUBLIC Threads::Threads)
    target_link_libraries(sunder_tes4plus_mesh_lib PUBLIC Threads::Threads)
    target_link_libraries(sunder_image_lib PUBLIC Threads::Threads)
    target_link_libraries(sunder_video_lib PUBLIC Threads::Threads)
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
