# Workshop CLI/TUI compatibility build outputs: vivec, vivec-gui.
# Keening + Sunder are required. Wraithguard (Godot export) is optional.
project(Workshop VERSION 0.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)

set(VIVEC_CORE_SOURCES
    src/command_args.cpp
    src/command_loader.cpp
    src/commands_asset.cpp
    src/asset_indexer.cpp
    src/commands_plugin.cpp
    src/commands_pipeline.cpp
    src/commands_workspace.cpp
    src/workspace.cpp
    src/utils.cpp
    src/tui.cpp
)

add_library(vivec_core STATIC ${VIVEC_CORE_SOURCES})

add_executable(vivec src/main.cpp)
target_link_libraries(vivec PRIVATE vivec_core)
# Workshop is the new CMake-facing name. Keep the `vivec` executable and
# `vivec_core` library available as compatibility outputs for existing scripts.
add_custom_target(Workshop DEPENDS vivec)

target_include_directories(vivec_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${CMAKE_SOURCE_DIR}/kagrenac/keening/include
        ${CMAKE_SOURCE_DIR}/kagrenac/sunder/include
)
target_compile_definitions(vivec_core PRIVATE KAGRENAC_SOURCE_ROOT="${CMAKE_SOURCE_DIR}")

# Required
target_link_libraries(vivec_core PUBLIC wraithguard_core)

# ─── Thread Safety ────────────────────────────────────────────────────────
find_package(Threads REQUIRED)
target_link_libraries(vivec_core PUBLIC Threads::Threads)

# Optional Godot export path
if(TARGET wraithguard_godot)
    target_link_libraries(vivec_core PRIVATE wraithguard_godot)
    target_compile_definitions(vivec_core PRIVATE VIVEC_HAS_WRAITHGUARD=1)
    if(TARGET godowind)
        target_compile_definitions(vivec_core PRIVATE
            KAGRENAC_GODOWIND_LIBRARY_PATH="$<TARGET_FILE:godowind>")
        # Ensure godowind builds before vivec so the staged .so exists for tests.
        add_dependencies(vivec_core godowind)
    endif()
    message(STATUS "Vivec: Wraithguard enabled (Godot export commands active)")
else()
    target_compile_definitions(vivec_core PRIVATE VIVEC_HAS_WRAITHGUARD=0)
    message(STATUS "Vivec: Godot adapter disabled — build-all/export-tres/export-cells unavailable")
endif()

if(TARGET nlohmann_json)
    target_link_libraries(vivec_core PUBLIC nlohmann_json)
elseif(TARGET nlohmann_json::nlohmann_json)
    target_link_libraries(vivec_core PUBLIC nlohmann_json::nlohmann_json)
endif()

if(NOT MSVC)
    target_compile_options(vivec_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(ENABLE_RAYLIB_GUI)
    if(CMAKE_CROSSCOMPILING OR ANDROID OR EMSCRIPTEN OR NXDK OR
       CMAKE_SYSTEM_NAME MATCHES "[Ww]ii[Uu]|[Pp][Ss]3")
        message(FATAL_ERROR
            "vivec-gui is a native desktop target and cannot use host Raylib dependencies "
            "for ${KAGRENAC_TARGET_PLATFORM}. Configure with -DENABLE_RAYLIB_GUI=OFF.")
    endif()

    find_package(raylib QUIET)
    if(TARGET raylib)
        set(_KAGRENAC_RAYLIB_TARGET raylib)
    elseif(TARGET raylib::raylib)
        set(_KAGRENAC_RAYLIB_TARGET raylib::raylib)
    else()
        find_package(PkgConfig QUIET)
        if(PkgConfig_FOUND)
            pkg_check_modules(RAYLIB QUIET IMPORTED_TARGET raylib)
        endif()
        if(TARGET PkgConfig::RAYLIB)
            set(_KAGRENAC_RAYLIB_TARGET PkgConfig::RAYLIB)
        endif()
    endif()

    if(_KAGRENAC_RAYLIB_TARGET)
        add_executable(vivec-gui src/gui.cpp)
        add_dependencies(Workshop vivec-gui)
        target_link_libraries(vivec-gui PRIVATE vivec_core ${_KAGRENAC_RAYLIB_TARGET})
        target_compile_features(vivec-gui PRIVATE cxx_std_20)
        if(NOT MSVC)
            target_compile_options(vivec-gui PRIVATE -Wall -Wextra -Wpedantic)
        endif()
        if(KAGRENAC_INSTALL_LIBRARIES)
            install(TARGETS vivec-gui RUNTIME DESTINATION bin)
        endif()
    else()
        message(WARNING "ENABLE_RAYLIB_GUI=ON but Raylib was not found; vivec-gui will not be built")
    endif()
endif()

if(KAGRENAC_INSTALL_LIBRARIES AND SUNDER_EMBED_FFMPEG AND _KAGRENAC_ANDROID AND KAGRENAC_FFMPEG_RUNTIME_LIBRARY)
    set_property(TARGET vivec APPEND PROPERTY INSTALL_RPATH "$ORIGIN/../lib")
    install(FILES "${KAGRENAC_FFMPEG_RUNTIME_LIBRARY}" DESTINATION lib)
endif()

if(KAGRENAC_INSTALL_LIBRARIES)
    install(TARGETS vivec RUNTIME DESTINATION bin)
endif()
# vivec headers are not a public installed SDK
