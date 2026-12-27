cmake_minimum_required(VERSION 3.22)

project(Kagrenac VERSION 0.2.1 LANGUAGES CXX)

# Android compiler and sysroot selections are cached by CMake at first
# configure. Refuse a mixed tree when the user changes ANDROID_NDK_ROOT; the
# Android presets use an NDK-r30-specific binary directory to avoid reusing
# an r25b compiler cache under an r30 preset.
if(ANDROID OR CMAKE_SYSTEM_NAME STREQUAL "Android")
    if(NOT DEFINED ENV{ANDROID_NDK_ROOT} OR "$ENV{ANDROID_NDK_ROOT}" STREQUAL "")
        message(FATAL_ERROR "Android builds require ANDROID_NDK_ROOT")
    endif()
    file(REAL_PATH "$ENV{ANDROID_NDK_ROOT}" _KAGRENAC_SELECTED_NDK)
    file(REAL_PATH "${CMAKE_CXX_COMPILER}" _KAGRENAC_CACHED_ANDROID_COMPILER)
    string(FIND "${_KAGRENAC_CACHED_ANDROID_COMPILER}" "${_KAGRENAC_SELECTED_NDK}/" _KAGRENAC_NDK_COMPILER_PREFIX)
    if(NOT _KAGRENAC_NDK_COMPILER_PREFIX EQUAL 0)
        message(FATAL_ERROR
            "Android CMake cache uses compiler '${_KAGRENAC_CACHED_ANDROID_COMPILER}', "
            "but ANDROID_NDK_ROOT selects '${_KAGRENAC_SELECTED_NDK}'. Configure a fresh build tree; "
            "CMake cannot safely replace a cached NDK compiler in place.")
    endif()
    file(STRINGS "${_KAGRENAC_SELECTED_NDK}/source.properties" _KAGRENAC_NDK_REVISION
        REGEX "^Pkg.Revision =")
    if(NOT _KAGRENAC_NDK_REVISION MATCHES "= *30\\.")
        message(FATAL_ERROR
            "This Android build is pinned to NDK r30 (30.0.16248370); selected '${_KAGRENAC_NDK_REVISION}' "
            "from '${_KAGRENAC_SELECTED_NDK}'.")
    endif()
endif()

# Install prefix is `_build/<platform>/`, set in KagrenacDependencies.cmake once
# KAGRENAC_TARGET_PLATFORM is known. Presets inherit that layout so Keening,
# Sunder, Wraithguard, godot-cpp, and FFmpeg share one platform tree.

set(CMAKE_CXX_STANDARD 20 CACHE STRING "C++ standard")
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

include(GNUInstallDirs)
include(CTest)

option(ENABLE_CLI "Build Workshop CLI/TUI (Vivec compatibility executable)" ON)
option(ENABLE_GODOT "Build the Wraithguard Godot adapter and Kagrenac-GX extension" ON)
option(ENABLE_TESTS "Build tests" ON)
if(ANDROID OR CMAKE_SYSTEM_NAME STREQUAL "Android" OR DEFINED ENV{TERMUX_VERSION})
    set(_KAGRENAC_RAYLIB_GUI_DEFAULT OFF)
else()
    set(_KAGRENAC_RAYLIB_GUI_DEFAULT ON)
endif()
option(ENABLE_RAYLIB_GUI "Build the optional Raylib desktop GUI" ${_KAGRENAC_RAYLIB_GUI_DEFAULT})
option(KAGRENAC_USE_VENDORED "Use bundled third-party headers" ON)
option(SUNDER_BUILD_VIDEO "Build video conversion support" ON)
option(SUNDER_EMBED_FFMPEG "Link Kagrenac's locally built FFmpeg libraries" OFF)
option(SUNDER_USE_SYSTEM_FFMPEG "Use system ffmpeg executable" ON)
option(GODOT_CPP_FETCH "Unused; godot-cpp always comes from _deps/godot-cpp-src" OFF)
option(KEENING_ENABLE_TES3 "Build The Elder Scrolls III / Morrowind support" ON)
option(KEENING_ENABLE_TES4 "Build The Elder Scrolls IV / Oblivion support" ON)
option(KAGRENAC_INSTALL_LIBRARIES
    "Install Keening/Sunder/Wraithguard into the platform prefix (off for TES3/TES4-only scratch presets)"
    ON)

set(KAGRENAC_DEPS_DIR "${CMAKE_SOURCE_DIR}/_deps" CACHE PATH "Persistent dependency source/archive directory")
set(FETCHCONTENT_BASE_DIR "${CMAKE_BINARY_DIR}/_fetchcontent" CACHE PATH "FetchContent state for this build tree")
set(GODOT_CPP_TAG "godot-4.3-stable" CACHE STRING "godot-cpp Git tag/branch")
set(GODOT_CPP_PATH "${CMAKE_SOURCE_DIR}/_deps/godot-cpp-src" CACHE PATH
    "Shared Godot 4.3 godot-cpp source checkout")
set(GODOTCPP_API_VERSION "" CACHE STRING "Godot API version used by godot-cpp")
if(NOT GODOTCPP_API_VERSION)
    string(REGEX MATCH "[0-9]+\\.[0-9]+" _godot_api_from_tag "${GODOT_CPP_TAG}")
    if(NOT _godot_api_from_tag)
        set(_godot_api_from_tag "4.3")
    endif()
    set(GODOTCPP_API_VERSION "${_godot_api_from_tag}" CACHE STRING
        "Godot API version used by godot-cpp" FORCE)
endif()
set(KAGRENAC_GODOT_COMPATIBILITY_MINIMUM "${GODOTCPP_API_VERSION}" CACHE STRING
    "Minimum Godot minor version accepted by the built GDExtension")
set(KAGRENAC_GODOT_EXECUTABLE "" CACHE FILEPATH
    "Godot editor executable used by godot-export-* build targets")
set(GODOT_CPP_PREBUILT "" CACHE FILEPATH "Optional prebuilt godot-cpp static library for verification/builds")
set(GODOT_CPP_PREBUILT_ROOT "" CACHE PATH "Root of a prebuilt godot-cpp build containing gen/include")
set(SILENCE_GODOT_CPP_WARNINGS ON CACHE BOOL "Suppress warnings from godot-cpp only")
set(GODOT_CPP_OPTIMIZATION_LEVEL "1" CACHE STRING
    "Optimization level for generated godot-cpp wrappers in optimized configurations (0-3)")
if(NOT GODOT_CPP_OPTIMIZATION_LEVEL MATCHES "^[0-3]$")
    message(FATAL_ERROR "GODOT_CPP_OPTIMIZATION_LEVEL must be one of 0, 1, 2, or 3")
endif()

if(EMSCRIPTEN AND ENABLE_GODOT)
    # Compile every archive linked into the Web side module for shared memory.
    add_compile_options(-pthread)
    add_link_options(-pthread)
endif()

include("${CMAKE_SOURCE_DIR}/cmake/KagrenacDependencies.cmake")

# ---------------------------------------------------------------------------
# Project libraries
# ---------------------------------------------------------------------------
add_subdirectory(kagrenac/keening)
add_subdirectory(kagrenac/sunder)
add_subdirectory(kagrenac/wraithguard)

if(ENABLE_GODOT)
    # Keep the native extension and the Godot project sources separate. The
    # staged project defaults to _godot but can target any Godot project path.
    set(KAGRENAC_GX_SOURCE_DIR "${CMAKE_SOURCE_DIR}/kagrenac/kagrenac-gx")
    set(KAGRENAC_GODOWIND_SOURCE_DIR "${CMAKE_SOURCE_DIR}/kagrenac/godowind")
    set(KAGRENAC_GODOT_PROJECT_DIR "${CMAKE_SOURCE_DIR}/_godot" CACHE PATH
        "Godot project directory to receive staged Godowind sources and extension")
    set(KAGRENAC_GODOWIND_STAGED "${CMAKE_BINARY_DIR}/godowind/libgodowind_deploy.so"
        CACHE FILEPATH "Staged Godowind GDExtension for the Godot project")
    if(NOT DEFINED KAGRENAC_GODOWIND_ADDON_SOURCE OR
       KAGRENAC_GODOWIND_ADDON_SOURCE STREQUAL "${CMAKE_SOURCE_DIR}/godowind/addons/godowind")
        set(KAGRENAC_GODOWIND_ADDON_SOURCE "${KAGRENAC_GODOWIND_SOURCE_DIR}/addons/godowind"
            CACHE PATH "Canonical Godowind Godot addon source directory" FORCE)
    endif()
    set(KAGRENAC_GODOWIND_ADDON_STAGED "${CMAKE_BINARY_DIR}/godowind/addons/godowind"
        CACHE PATH "Staged Godowind Godot addon directory")
    add_subdirectory("${KAGRENAC_GX_SOURCE_DIR}" kagrenac-gx)
    if(TARGET kagrenac_cache_godot_cpp AND TARGET godowind)
        add_dependencies(godowind kagrenac_cache_godot_cpp)
    endif()
    target_compile_definitions(wraithguard_godot PRIVATE
        KAGRENAC_GODOWIND_LIBRARY_PATH="${KAGRENAC_GODOWIND_STAGED}"
        KAGRENAC_GODOWIND_ADDON_SOURCE="${KAGRENAC_GODOWIND_ADDON_SOURCE}"
        KAGRENAC_GODOWIND_ADDON_STAGED="${KAGRENAC_GODOWIND_ADDON_STAGED}"
        KAGRENAC_GODOWIND_EXPORT_SHELL="${KAGRENAC_GODOWIND_SOURCE_DIR}/export_shell"
        KAGRENAC_GODOT_COMPATIBILITY_MINIMUM="${KAGRENAC_GODOT_COMPATIBILITY_MINIMUM}")
endif()

if(ENABLE_CLI)
    add_subdirectory(kagrenac/workshop)
endif()

# Godot packaging installs every target into the selected platform prefix.
# Make sure the optional Workshop executables exist before the install script runs.
if(ENABLE_GODOT AND TARGET godowind_project)
    foreach(_install_target IN ITEMS vivec vivec-gui)
        if(TARGET ${_install_target})
            add_dependencies(godowind_project ${_install_target})
        endif()
    endforeach()
endif()

if(ENABLE_TESTS AND BUILD_TESTING)
    if(EXISTS "${CMAKE_SOURCE_DIR}/tests/CMakeLists.txt")
        add_subdirectory(tests)
    endif()
endif()

# ---------------------------------------------------------------------------
# Install
# ---------------------------------------------------------------------------
if(KAGRENAC_INSTALL_LIBRARIES)
    # Exported header-only dependency targets refer to this install tree.
    install(DIRECTORY third_party/nlohmann/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/nlohmann
        FILES_MATCHING PATTERN "*.hpp" PATTERN "*.h")
    install(DIRECTORY third_party/rapidxml/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
        FILES_MATCHING PATTERN "*.hpp" PATTERN "*.h")
    install(DIRECTORY third_party/tinygltf/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
        FILES_MATCHING PATTERN "*.hpp" PATTERN "*.h")
    install(DIRECTORY third_party/stb/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
        FILES_MATCHING PATTERN "*.hpp" PATTERN "*.h")
    install(DIRECTORY kagrenac/keening/include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
    install(DIRECTORY kagrenac/sunder/include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
    if(ENABLE_GODOT)
        install(DIRECTORY kagrenac/kagrenac-gx/include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
    endif()
    include(CMakePackageConfigHelpers)
    configure_package_config_file(
        "${CMAKE_SOURCE_DIR}/cmake/KagrenacConfig.cmake.in"
        "${CMAKE_BINARY_DIR}/KagrenacConfig.cmake"
        INSTALL_DESTINATION lib/cmake/Kagrenac)
    write_basic_package_version_file(
        "${CMAKE_BINARY_DIR}/KagrenacConfigVersion.cmake"
        VERSION "${PROJECT_VERSION}"
        COMPATIBILITY SameMajorVersion)
    install(EXPORT KagrenacTargets
        FILE KagrenacTargets.cmake
        NAMESPACE Kagrenac::
        DESTINATION lib/cmake/Kagrenac)
    install(FILES
        "${CMAKE_BINARY_DIR}/KagrenacConfig.cmake"
        "${CMAKE_BINARY_DIR}/KagrenacConfigVersion.cmake"
        DESTINATION lib/cmake/Kagrenac)
endif()

# ---------------------------------------------------------------------------
# Documentation (Doxygen)
# ---------------------------------------------------------------------------
option(KAGRENAC_BUILD_DOCS "Configure a Doxygen documentation target (docs)" ON)

if(KAGRENAC_BUILD_DOCS)
    find_package(Doxygen QUIET)
    if(DOXYGEN_FOUND)
        set(DOXYGEN_PROJECT_NAME "Kagrenac")
        set(DOXYGEN_PROJECT_VERSION "${PROJECT_VERSION}")
        set(DOXYGEN_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/docs")
        set(DOXYGEN_OUTPUT_LANGUAGE "English")
        set(DOXYGEN_INPUT
            "${CMAKE_SOURCE_DIR}/kagrenac/keening/include \
             ${CMAKE_SOURCE_DIR}/kagrenac/sunder/include \
             ${CMAKE_SOURCE_DIR}/kagrenac/wraithguard/include \
             ${CMAKE_SOURCE_DIR}/kagrenac/wraithguard/adapters/godot/include \
             ${CMAKE_SOURCE_DIR}/kagrenac/kagrenac-gx/include \
             ${CMAKE_SOURCE_DIR}/kagrenac/workshop/include \
             ${CMAKE_SOURCE_DIR}/_docs")
        set(DOXYGEN_RECURSIVE YES)
        set(DOXYGEN_EXTRACT_ALL YES)
        set(DOXYGEN_WARN_IF_UNDOCUMENTED NO)
        set(DOXYGEN_WARN_NO_PARAMDOC NO)
        set(DOXYGEN_WARN_LOGFILE "${CMAKE_BINARY_DIR}/docs/doxygen-warnings.log")
        set(DOXYGEN_STRIP_FROM_PATH "${CMAKE_SOURCE_DIR}")
        set(DOXYGEN_GENERATE_HTML YES)
        set(DOXYGEN_HTML_OUTPUT html)
        set(DOXYGEN_GENERATE_XML YES)
        set(DOXYGEN_XML_OUTPUT xml)
        set(DOXYGEN_GENERATE_LATEX NO)
        set(DOXYGEN_QUIET YES)

        file(WRITE "${CMAKE_BINARY_DIR}/Doxyfile"
            "PROJECT_NAME = \"${DOXYGEN_PROJECT_NAME}\"\n"
            "PROJECT_NUMBER = \"${DOXYGEN_PROJECT_VERSION}\"\n"
            "PROJECT_BRIEF = \"TES3+ asset pipeline: Keening, Sunder, Wraithguard, Godowind, Vivec\"\n"
            "OUTPUT_DIRECTORY = \"${DOXYGEN_OUTPUT_DIRECTORY}\"\n"
            "OUTPUT_LANGUAGE = ${DOXYGEN_OUTPUT_LANGUAGE}\n"
            "INPUT = ${DOXYGEN_INPUT}\n"
            "RECURSIVE = ${DOXYGEN_RECURSIVE}\n"
            "FILE_PATTERNS = *.hpp *.h *.cpp *.md\n"
            "EXCLUDE_PATTERNS = */third_party/* */_deps/* */_build/* */.git/*\n"
            "EXTRACT_ALL = ${DOXYGEN_EXTRACT_ALL}\n"
            "EXTRACT_PRIVATE = NO\n"
            "EXTRACT_STATIC = YES\n"
            "WARN_IF_UNDOCUMENTED = ${DOXYGEN_WARN_IF_UNDOCUMENTED}\n"
            "WARN_NO_PARAMDOC = ${DOXYGEN_WARN_NO_PARAMDOC}\n"
            "WARN_LOGFILE = \"${DOXYGEN_WARN_LOGFILE}\"\n"
            "STRIP_FROM_PATH = \"${DOXYGEN_STRIP_FROM_PATH}\"\n"
            "GENERATE_HTML = ${DOXYGEN_GENERATE_HTML}\n"
            "HTML_OUTPUT = ${DOXYGEN_HTML_OUTPUT}\n"
            "GENERATE_XML = ${DOXYGEN_GENERATE_XML}\n"
            "XML_OUTPUT = ${DOXYGEN_XML_OUTPUT}\n"
            "GENERATE_LATEX = ${DOXYGEN_GENERATE_LATEX}\n"
            "QUIET = ${DOXYGEN_QUIET}\n"
            "JAVADOC_AUTOBRIEF = YES\n"
            "SORT_MEMBER_DOCS = YES\n"
            "SOURCE_BROWSER = YES\n"
            "INLINE_SOURCES = NO\n"
            "CALL_GRAPH = NO\n"
            "CALLER_GRAPH = NO\n"
            "HAVE_DOT = NO\n"
            "SEARCHENGINE = YES\n"
            "GENERATE_TREEVIEW = YES\n"
            "DISABLE_INDEX = NO\n"
            "GENERATE_TESTLIST = NO\n"
            "GENERATE_BUGLIST = YES\n"
            "GENERATE_DEPRECATEDLIST = YES\n"
            "MARKDOWN_SUPPORT = YES\n")

        add_custom_target(docs
            COMMAND ${DOXYGEN_EXECUTABLE} "${CMAKE_BINARY_DIR}/Doxyfile"
            WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
            COMMENT "Generating API documentation with Doxygen"
            VERBATIM)

        message(STATUS "Doxygen found: 'docs' target available (cmake --build . --target docs)")
    else()
        message(STATUS "KAGRENAC_BUILD_DOCS=ON but Doxygen was not found; 'docs' target skipped")
        add_custom_target(docs
            COMMAND ${CMAKE_COMMAND} -E echo "Doxygen not installed; cannot generate docs"
            VERBATIM)
    endif()
endif()
