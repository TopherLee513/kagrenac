# wraithguard/CMakeLists.txt
project(wraithguard VERSION 1.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(NOT ENABLE_GODOT)
    message(FATAL_ERROR "Wraithguard requires ENABLE_GODOT=ON")
endif()

# ─── Sources ──────────────────────────────────────────────────────────────
set(WRAITHGUARD_SOURCES
    src/pipeline.cpp
    src/resource_writer.cpp
    src/scene_builder.cpp
    src/texture_resolver.cpp
    src/asset_builder.cpp
    src/nif_sidecar_importer.cpp
)

# ─── Library ──────────────────────────────────────────────────────────────
add_library(wraithguard ${WRAITHGUARD_SOURCES})

target_include_directories(wraithguard
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(wraithguard
    PUBLIC
        keening
        sunder
)

# ─── Thread Safety ────────────────────────────────────────────────────────
find_package(Threads REQUIRED)
target_link_libraries(wraithguard PRIVATE Threads::Threads)

if(TARGET godot-cpp)
    target_link_libraries(wraithguard PRIVATE godot-cpp)
elseif(TARGET godot::cpp)
    target_link_libraries(wraithguard PRIVATE godot::cpp)
else()
    message(FATAL_ERROR "Wraithguard requires the godot-cpp target")
endif()

if(NOT MSVC)
    target_compile_options(wraithguard PRIVATE -Wall -Wextra -Wpedantic)
endif()

install(TARGETS wraithguard
    LIBRARY DESTINATION lib
    ARCHIVE DESTINATION lib
)

install(DIRECTORY include/wraithguard
    DESTINATION include
    FILES_MATCHING
        PATTERN "*.hpp"
        PATTERN "*.bak" EXCLUDE
)
