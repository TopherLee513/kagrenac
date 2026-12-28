project(wraithguard-gd VERSION 0.1.0 LANGUAGES CXX)

# ─── Sources ──────────────────────────────────────────────────────────────
set(WRAITHGUARD_SOURCES
    src/pipeline.cpp
    src/resource_writer.cpp
    src/scene_builder.cpp
    src/tes3_transform.cpp
    src/texture_resolver.cpp
    src/asset_builder.cpp
    src/nif_sidecar_importer.cpp
    src/tes4_environment_builder.cpp
)

# ─── Library ──────────────────────────────────────────────────────────────
add_library(wraithguard_godot ${WRAITHGUARD_SOURCES})
add_library(wraithguard ALIAS wraithguard_godot)
set_target_properties(wraithguard_godot PROPERTIES OUTPUT_NAME wraithguard)

target_include_directories(wraithguard_godot
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(wraithguard_godot
    PUBLIC
        wraithguard_core
)

# ─── Thread Safety ────────────────────────────────────────────────────────
# The root Emscripten Godot configuration applies -pthread to compilation and
# links because the Web side module uses shared memory. Avoid CMake's generic
# Threads probe here; it is not reliable with Emscripten's pthread runtime.
if(NOT EMSCRIPTEN)
    find_package(Threads REQUIRED)
    target_link_libraries(wraithguard_godot PRIVATE Threads::Threads)
endif()

if(TARGET ${KAGRENAC_GODOT_CPP_TARGET})
    target_link_libraries(wraithguard_godot PUBLIC ${KAGRENAC_GODOT_CPP_TARGET})
elseif(TARGET godot::cpp)
    target_link_libraries(wraithguard_godot PUBLIC godot::cpp)
else()
    message(FATAL_ERROR "Wraithguard requires the godot-cpp target")
endif()

if(NOT MSVC)
    target_compile_options(wraithguard_godot PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(KAGRENAC_INSTALL_LIBRARIES)
    install(TARGETS wraithguard_godot
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    )

    install(DIRECTORY include/wraithguard
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
        FILES_MATCHING
            PATTERN "*.hpp"
            PATTERN "*.bak" EXCLUDE
    )
endif()
