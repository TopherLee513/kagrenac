# Kagrenac-GX is the GDExtension component. Keep the existing `godowind`
# binary/addon identity during the refactor so already-exported projects keep
# loading while its responsibilities move into focused libraries.
project(Kagrenac-GX VERSION 0.1.3 LANGUAGES CXX)

if(NOT ENABLE_GODOT)
    message(FATAL_ERROR "Godowind requires ENABLE_GODOT=ON")
endif()

set(GODOWIND_SOURCES
    src/register_types.cpp
    src/runtime.cpp
    src/runtime_cache.cpp
    src/runtime/runtime_load.cpp
    src/runtime/runtime_dialogue.cpp
    src/runtime/runtime_save.cpp
    src/kagrenac_bridge.cpp
    src/esm_plugin_resource.cpp
    src/esm_record_list_resource.cpp
    src/export_layout.cpp
)

if(EMSCRIPTEN)
    # Emscripten's CMake toolchain downgrades SHARED libraries to archives.
    add_executable(godowind ${GODOWIND_SOURCES})
    set_target_properties(godowind PROPERTIES OUTPUT_NAME libgodowind SUFFIX ".so")
else()
    add_library(godowind SHARED ${GODOWIND_SOURCES})
endif()

# Stable build entry point for the renamed GDExtension component. The actual
# binary target remains `godowind` until the Godot addon ABI/file migration is
# handled as a separately verified change.
add_custom_target(Kagrenac-GX DEPENDS godowind)

set(_godowind_staged_name "$<TARGET_FILE_NAME:godowind>")
if(EMSCRIPTEN)
    set(_godowind_staged_name "libgodowind.web.threads.wasm")
    target_compile_options(godowind PRIVATE -fPIC)
    target_link_options(godowind PRIVATE
        -sSIDE_MODULE=2
        -sWASM_BIGINT=1
        -sSUPPORT_LONGJMP=wasm
        "-sEXPORTED_FUNCTIONS=['_godowind_init']"
    )
endif()

set(_GODOWIND_ANDROID FALSE)
if(ANDROID OR CMAKE_SYSTEM_NAME STREQUAL "Android" OR DEFINED ENV{TERMUX_VERSION})
    set(_GODOWIND_ANDROID TRUE)
endif()

# Desktop and Web descriptors also describe the standard Android export.
if(NOT _GODOWIND_ANDROID OR (SUNDER_EMBED_FFMPEG AND KAGRENAC_FFMPEG_RUNTIME_LIBRARY))
    set(GODOWIND_ANDROID_DEPENDENCIES
        "android.arm64 = {\"res://addons/godowind/bin/libffmpeg.so\": \"\"}")
endif()

configure_file(
    "${CMAKE_SOURCE_DIR}/kagrenac/godowind/addons/godowind/godowind.gdextension.in"
    "${CMAKE_CURRENT_BINARY_DIR}/godowind.gdextension"
    @ONLY
)

set_property(TARGET godowind APPEND PROPERTY LINK_DEPENDS
    "${CMAKE_CURRENT_BINARY_DIR}/godowind.gdextension")

target_include_directories(godowind
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${CMAKE_SOURCE_DIR}/kagrenac/keening/include
        ${CMAKE_SOURCE_DIR}/kagrenac/sunder/include
)

# Link the Wraithguard reconstruction layer; lower-level deps stay private so
# Godot only loads libgodowind.*.so (no separate libkeening/libsunder).
set(_GODOWIND_CORE_LIBS wraithguard_godot)

# Keep TES4-family CELL realization and exterior LAND streaming in separate
# component archives. This reduces rebuild scope as world generation grows
# while preserving one Godot-facing GDExtension binary. Import Godot's compile
# interface without making either component rescan static adapter archives.
add_library(godowind_runtime_world STATIC src/runtime/runtime_world.cpp)
add_library(godowind_runtime_terrain STATIC src/runtime/runtime_terrain.cpp)
add_library(godowind_runtime_video STATIC src/runtime/runtime_video.cpp)
add_library(godowind_runtime_cell STATIC src/runtime/runtime_cell.cpp)
if(TARGET ${KAGRENAC_GODOT_CPP_TARGET})
    get_target_property(_GODOWIND_GODOT_CPP_INCLUDES
        ${KAGRENAC_GODOT_CPP_TARGET} INTERFACE_INCLUDE_DIRECTORIES)
    get_target_property(_GODOWIND_GODOT_CPP_DEFINITIONS
        ${KAGRENAC_GODOT_CPP_TARGET} INTERFACE_COMPILE_DEFINITIONS)
elseif(TARGET godot::cpp)
    get_target_property(_GODOWIND_GODOT_CPP_INCLUDES
        godot::cpp INTERFACE_INCLUDE_DIRECTORIES)
    get_target_property(_GODOWIND_GODOT_CPP_DEFINITIONS
        godot::cpp INTERFACE_COMPILE_DEFINITIONS)
else()
    message(FATAL_ERROR "Godowind requires the godot-cpp target")
endif()
foreach(_component godowind_runtime_world godowind_runtime_terrain godowind_runtime_video godowind_runtime_cell)
    set_target_properties(${_component} PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_include_directories(${_component} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_SOURCE_DIR}/kagrenac/keening/include
        ${CMAKE_SOURCE_DIR}/kagrenac/sunder/include
        ${CMAKE_SOURCE_DIR}/kagrenac/wraithguard/include
        ${CMAKE_SOURCE_DIR}/kagrenac/wraithguard/adapters/godot/include
    )
    target_include_directories(${_component} SYSTEM PRIVATE
        ${_GODOWIND_GODOT_CPP_INCLUDES})
    if(_GODOWIND_GODOT_CPP_DEFINITIONS)
        target_compile_definitions(${_component} PRIVATE
            ${_GODOWIND_GODOT_CPP_DEFINITIONS})
    endif()
endforeach()

# Static archive order is deliberate: Godowind objects, video, terrain,
# CELL realization, world resolution, adapter/core, then
# godot-cpp and lower-level data libraries. Each archive is scanned once.
target_link_libraries(godowind PRIVATE
    godowind_runtime_video godowind_runtime_terrain godowind_runtime_cell godowind_runtime_world)
if(_GODOWIND_ANDROID)
    # Force inclusion of adapter archive members GDScript may call later.
    target_link_libraries(godowind PRIVATE
        -Wl,--whole-archive ${_GODOWIND_CORE_LIBS} -Wl,--no-whole-archive)
else()
    target_link_libraries(godowind PUBLIC ${_GODOWIND_CORE_LIBS})
endif()
if(TARGET ${KAGRENAC_GODOT_CPP_TARGET})
    target_link_libraries(godowind PUBLIC ${KAGRENAC_GODOT_CPP_TARGET})
elseif(TARGET godot::cpp)
    target_link_libraries(godowind PUBLIC godot::cpp)
endif()

if(TARGET nlohmann_json)
    target_link_libraries(godowind PRIVATE nlohmann_json)
elseif(TARGET nlohmann_json::nlohmann_json)
    target_link_libraries(godowind PRIVATE nlohmann_json::nlohmann_json)
endif()

# The threaded Web preset adds -pthread globally in the root configuration.
# Do not run CMake's generic Threads probe for Emscripten; it cannot reliably
# detect the platform's pthread flags and does not need a separate library.
if(NOT EMSCRIPTEN)
    find_package(Threads REQUIRED)
    target_link_libraries(godowind PRIVATE Threads::Threads)
endif()

# ---------------------------------------------------------------------------
# zlib
#
# Godot's Android editor loads GDExtensions in a restricted linker namespace
# that does NOT provide libz.so.1. If libgodowind is linked against the shared
# Termux/host zlib, dlopen fails with:
#   library "libz.so.1" not found
#
# On Android / Termux, prefer a static libz.a so zlib is folded into the .so
# and no DT_NEEDED entry for libz.so.1 remains.
# FFmpeg is bundled beside this extension as libffmpeg.so for .bik conversion.
# Do not depend on Termux's libav*. The Termux CLI uses the ffmpeg package
# and does not ship that library.
# ---------------------------------------------------------------------------
if(_GODOWIND_ANDROID)
    set(_saved_suffixes "${CMAKE_FIND_LIBRARY_SUFFIXES}")
    set(CMAKE_FIND_LIBRARY_SUFFIXES ".a")
    find_library(GODOWIND_ZLIB_STATIC NAMES z zlib libz)
    set(CMAKE_FIND_LIBRARY_SUFFIXES "${_saved_suffixes}")
    # Termux / NDK common locations when find_library misses.
    if(NOT GODOWIND_ZLIB_STATIC)
        foreach(_zcand
            "$ENV{PREFIX}/lib/libz.a"
            "$ENV{HOME}/../usr/lib/libz.a"
            "/data/data/com.termux/files/usr/lib/libz.a"
            "${CMAKE_SYSROOT}/usr/lib/libz.a"
            "${CMAKE_SYSROOT}/usr/lib/aarch64-linux-android/libz.a")
            if(EXISTS "${_zcand}")
                set(GODOWIND_ZLIB_STATIC "${_zcand}")
                break()
            endif()
        endforeach()
    endif()

    if(GODOWIND_ZLIB_STATIC)
        message(STATUS "Godowind: static zlib for Android GDExtension: ${GODOWIND_ZLIB_STATIC}")
        target_link_libraries(godowind PRIVATE "${GODOWIND_ZLIB_STATIC}")
        # Hide zlib symbols so we don't clash with any process-local z.
        if(NOT MSVC AND NOT APPLE)
            target_link_options(godowind PRIVATE "LINKER:--exclude-libs,libz.a")
        endif()
    else()
        message(WARNING
            "Godowind: libz.a not found — Android GDExtension may fail to load "
            "(libz.so.1 not found). Install zlib static package, e.g. "
            "Termux: pkg install zlib-static  or build with NDK sysroot libz.a")
        if(TARGET ZLIB::ZLIB)
            target_link_libraries(godowind PRIVATE ZLIB::ZLIB)
        endif()
    endif()
else()
    if(TARGET ZLIB::ZLIB)
        target_link_libraries(godowind PRIVATE ZLIB::ZLIB)
    endif()
endif()

if(NOT MSVC)
    target_compile_options(godowind PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(_GODOWIND_ANDROID)
    set_target_properties(godowind PROPERTIES
        OUTPUT_NAME "godowind.android.arm64"
        BUILD_RPATH "\$ORIGIN"
        INSTALL_RPATH "\$ORIGIN"
    )
    if(SUNDER_EMBED_FFMPEG AND KAGRENAC_FFMPEG_RUNTIME_LIBRARY
            AND EXISTS "${KAGRENAC_FFMPEG_RUNTIME_LIBRARY}")
        add_custom_command(TARGET godowind POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${KAGRENAC_FFMPEG_RUNTIME_LIBRARY}"
                "$<TARGET_FILE_DIR:godowind>/libffmpeg.so"
            COMMENT "Bundling libffmpeg.so next to the Android GDExtension"
        )
        install(FILES "${KAGRENAC_FFMPEG_RUNTIME_LIBRARY}"
            DESTINATION lib
            RENAME libffmpeg.so)
        install(FILES "${KAGRENAC_FFMPEG_RUNTIME_LIBRARY}"
            DESTINATION share/godowind/addons/godowind/bin
            RENAME libffmpeg.so)
    endif()
endif()

install(TARGETS godowind
    LIBRARY DESTINATION lib
    ARCHIVE DESTINATION lib
    RUNTIME DESTINATION bin
)
install(FILES "$<TARGET_FILE:godowind>"
    DESTINATION share/godowind/addons/godowind/bin
    RENAME "${_godowind_staged_name}"
)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/godowind.gdextension" DESTINATION lib)
install(DIRECTORY "${CMAKE_SOURCE_DIR}/kagrenac/godowind/addons/godowind"
    DESTINATION share/godowind/addons
    FILES_MATCHING
        PATTERN "*.gd"
        PATTERN "*.cfg"
)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/godowind.gdextension"
    DESTINATION share/godowind/addons/godowind)


# Stage a fixed-name copy for Wraithguard pipeline deploy (avoids a CMake
# dependency cycle between Wraithguard and Kagrenac-GX).
if(NOT KAGRENAC_GODOWIND_STAGED)
    set(KAGRENAC_GODOWIND_STAGED "${CMAKE_BINARY_DIR}/godowind/libgodowind_deploy.so")
endif()
add_custom_command(TARGET godowind POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/godowind"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${KAGRENAC_GODOWIND_ADDON_STAGED}"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
    "${CMAKE_SOURCE_DIR}/kagrenac/godowind/addons/godowind"
        "${KAGRENAC_GODOWIND_ADDON_STAGED}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_BINARY_DIR}/godowind.gdextension"
        "${KAGRENAC_GODOWIND_ADDON_STAGED}/godowind.gdextension"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "$<TARGET_FILE:godowind>"
        "${KAGRENAC_GODOWIND_STAGED}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "$<TARGET_FILE:godowind>"
        "${CMAKE_BINARY_DIR}/$<TARGET_FILE_NAME:godowind>"
    COMMENT "Staging Godowind GDExtension for Vivec project install"
)

set(_stage_project_args
    "-DDEST=${KAGRENAC_GODOT_PROJECT_DIR}"
    "-DSHELL=${CMAKE_SOURCE_DIR}/kagrenac/godowind/export_shell"
    "-DADDON=${CMAKE_SOURCE_DIR}/kagrenac/godowind/addons/godowind"
    "-DGDEXTENSION=${CMAKE_CURRENT_BINARY_DIR}/godowind.gdextension"
    "-DLIBRARY=$<TARGET_FILE:godowind>"
    "-DPREFIX_ROOT=${CMAKE_SOURCE_DIR}/_prefix"
    "-DAPP_ROOT=${CMAKE_SOURCE_DIR}/_app"
    "-DFFMPEG=${KAGRENAC_FFMPEG_RUNTIME_LIBRARY}"
    "-DWEB=${EMSCRIPTEN}"
    -P "${CMAKE_SOURCE_DIR}/cmake/stage_godot_project.cmake")
add_custom_target(godowind_project ALL
    COMMAND "${CMAKE_COMMAND}" ${_stage_project_args}
    DEPENDS godowind
    COMMENT "Staging the Godowind editor project"
    VERBATIM)
install(CODE "execute_process(COMMAND \"${CMAKE_COMMAND}\" \"$<JOIN:${_stage_project_args},\" \">\" COMMAND_ERROR_IS_FATAL ANY)")

# Exporting packages is a host-side operation, separate from compiling a
# native, Android, or Web GDExtension. The build presets invoke these targets
# after staging the project and matching platform library.
if(NOT KAGRENAC_GODOT_EXECUTABLE)
    find_program(_KAGRENAC_GODOT_EXECUTABLE
        NAMES godot godot4 Godot Godot_v4.3-stable_linux.x86_64
        HINTS "$ENV{HOME}/bin")
    if(_KAGRENAC_GODOT_EXECUTABLE)
        set(KAGRENAC_GODOT_EXECUTABLE "${_KAGRENAC_GODOT_EXECUTABLE}" CACHE FILEPATH
            "Godot editor executable used by godot-export-* build targets" FORCE)
    endif()
endif()

set(KAGRENAC_GODOT_EXPORT_DIR "${CMAKE_SOURCE_DIR}/_app" CACHE PATH
    "Output directory for Godot desktop, Android, and Web packages")
file(STRINGS "${CMAKE_SOURCE_DIR}/kagrenac/godowind/export_shell/project.godot"
    _godowind_version_line REGEX "^config/version=")
string(REGEX REPLACE "^config/version=\"([^\"]+)\"$" "\\1"
    GODOWIND_APP_VERSION "${_godowind_version_line}")
if(NOT GODOWIND_APP_VERSION MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+")
    message(FATAL_ERROR "Godowind project.godot must define config/version as a semantic version")
endif()
set(_godot_export_script "${CMAKE_SOURCE_DIR}/cmake/run_godot_export.cmake")
set(_godot_project_dir "${KAGRENAC_GODOT_PROJECT_DIR}")

function(kagrenac_add_godot_export target preset relative_output export_mode)
    set(_required_libraries ${ARGN})
    list(LENGTH _required_libraries _required_count)
    set(_required_args "-DREQUIRED_LIBRARY_COUNT=${_required_count}")
    set(_required_index 0)
    foreach(_library IN LISTS _required_libraries)
        math(EXPR _required_index "${_required_index} + 1")
        list(APPEND _required_args "-DREQUIRED_LIBRARY_${_required_index}=${_library}")
    endforeach()
    add_custom_target(${target}
        COMMAND "${CMAKE_COMMAND}"
            "-DGODOT_EXECUTABLE=${KAGRENAC_GODOT_EXECUTABLE}"
            "-DPROJECT_DIR=${_godot_project_dir}"
            "-DEXPORT_PRESET=${preset}"
            "-DEXPORT_MODE=${export_mode}"
            "-DOUTPUT_FILE=${KAGRENAC_GODOT_EXPORT_DIR}/${relative_output}"
            "-DGODOT_USER_DIR=${CMAKE_BINARY_DIR}/godot-user"
            ${_required_args}
            -P "${_godot_export_script}"
        DEPENDS godowind_project
        COMMENT "Exporting Godowind with Godot preset '${preset}'"
        USES_TERMINAL
        VERBATIM)
endfunction()

set(_godot_config_export_mode "$<IF:$<CONFIG:Debug>,debug,release>")
kagrenac_add_godot_export(godot_export_linux Linux godot-desktop/Godowind.x86_64 "${_godot_config_export_mode}"
    "${_godot_project_dir}/addons/godowind/bin/libgodowind.so")
kagrenac_add_godot_export(godot_export_android Android godot-android/Godowind-${GODOWIND_APP_VERSION}.apk debug
    "${_godot_project_dir}/addons/godowind/bin/libgodowind.android.arm64.so"
    "${_godot_project_dir}/addons/godowind/bin/libffmpeg.so")
kagrenac_add_godot_export(godot_export_web "Godowind Web" godot-web/index.html "${_godot_config_export_mode}"
    "${_godot_project_dir}/addons/godowind/bin/libgodowind.web.threads.wasm")

message(STATUS "Godowind: Godot-facing game/editor layer over Wraithguard")
