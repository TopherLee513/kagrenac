# keening/CMakeLists.txt
project(keening VERSION 0.3.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# ─── Sources ──────────────────────────────────────────────────────────────

set(KEENING_CORE_SOURCES
    src/core/esm_reader.cpp
    src/core/game_context.cpp
    src/core/game_reader.cpp
    src/core/manipulator.cpp
    src/core/plugin.cpp
    src/core/plugin_binary.cpp
    src/core/save_game.cpp
    src/core/record_api.cpp
    src/core/stream.cpp
    src/core/text_exporter.cpp
    src/core/tes4_form_id_resolver.cpp
)

if(KEENING_ENABLE_TES3)
    set(KEENING_TES3_SOURCES
        src/tes3/record_registry.cpp
        src/tes3/record_parser.cpp
        src/tes3/esm_writer.cpp
        src/tes3/record_serializer.cpp
        src/tes3/world_cache.cpp
        src/tes3/world_serializer.cpp
        src/tes3/validator.cpp
        src/tes3/parse_world.cpp
        src/tes3/parse_objects.cpp
        src/tes3/parse_items.cpp
        src/tes3/parse_actors.cpp
        src/tes3/parse_data.cpp
        src/tes3/parse_dialogue.cpp
        src/tes3/parse_scripts.cpp
        src/tes3/mwscript_parser.cpp
        src/tes3/morrowind_ini.cpp
    )
endif()

if(KEENING_ENABLE_TES4)
    set(KEENING_TES4_SOURCES
        src/tes4/record_parser.cpp
        src/tes4/record_registry.cpp
        src/tes4/parse_extended.cpp
    )
endif()

function(kagrenac_keening_configure_objects target)
    set_target_properties(${target} PROPERTIES
        POSITION_INDEPENDENT_CODE ON
        UNITY_BUILD ON
        UNITY_BUILD_BATCH_SIZE 8
    )
    target_include_directories(${target} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${CMAKE_SOURCE_DIR}/common
    )
    target_link_libraries(${target} PRIVATE ZLIB::ZLIB ${CMAKE_DL_LIBS})
    if(TARGET nlohmann_json)
        target_link_libraries(${target} PRIVATE nlohmann_json)
    elseif(TARGET nlohmann_json::nlohmann_json)
        target_link_libraries(${target} PRIVATE nlohmann_json::nlohmann_json)
    endif()
    if(TARGET rapidxml)
        target_link_libraries(${target} PRIVATE rapidxml)
    endif()
    if(NOT MSVC)
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()

function(kagrenac_keening_configure_archive target)
    target_include_directories(${target}
        PUBLIC
            $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
            $<INSTALL_INTERFACE:include>
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/src
            ${CMAKE_SOURCE_DIR}/common
    )
    if(TARGET nlohmann_json)
        target_link_libraries(${target} PUBLIC nlohmann_json)
    elseif(TARGET nlohmann_json::nlohmann_json)
        target_link_libraries(${target} PUBLIC nlohmann_json::nlohmann_json)
    endif()
    target_link_libraries(${target} PRIVATE ${CMAKE_DL_LIBS} ZLIB::ZLIB)
    if(TARGET rapidxml)
        target_link_libraries(${target} PUBLIC rapidxml)
    endif()
    if(NOT MSVC)
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()

# libkeening.a is core only. Game families are libkeening_tes3.a / libkeening_tes4.a.
# The INTERFACE target `keening` default-links enabled families so existing
# `target_link_libraries(... keening)` still pulls TES3 and TES4.
add_library(keening_core_obj OBJECT ${KEENING_CORE_SOURCES})
kagrenac_keening_configure_objects(keening_core_obj)

add_library(keening_core STATIC $<TARGET_OBJECTS:keening_core_obj>)
set_target_properties(keening_core PROPERTIES OUTPUT_NAME keening)
kagrenac_keening_configure_archive(keening_core)

set(KEENING_INSTALL_TARGETS keening_core)
add_library(keening INTERFACE)
add_library(Kagrenac::keening ALIAS keening)
target_include_directories(keening INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)

if(KEENING_ENABLE_TES3)
    add_library(keening_tes3_obj OBJECT ${KEENING_TES3_SOURCES})
    kagrenac_keening_configure_objects(keening_tes3_obj)
    add_library(keening_tes3 STATIC $<TARGET_OBJECTS:keening_tes3_obj>)
    kagrenac_keening_configure_archive(keening_tes3)
    target_compile_definitions(keening_tes3 PUBLIC KEENING_ENABLE_TES3=1)
    target_link_libraries(keening_tes3 PUBLIC keening_core)
    list(APPEND KEENING_INSTALL_TARGETS keening_tes3)
endif()

if(KEENING_ENABLE_TES4)
    add_library(keening_tes4_obj OBJECT ${KEENING_TES4_SOURCES})
    kagrenac_keening_configure_objects(keening_tes4_obj)
    add_library(keening_tes4 STATIC $<TARGET_OBJECTS:keening_tes4_obj>)
    kagrenac_keening_configure_archive(keening_tes4)
    target_compile_definitions(keening_tes4 PUBLIC KEENING_ENABLE_TES4=1)
    target_link_libraries(keening_tes4 PUBLIC keening_core)
    list(APPEND KEENING_INSTALL_TARGETS keening_tes4)
endif()

# Keep the archive order explicit for consumers of the compatibility target.
# The core API still dispatches into family parsers, so a static linker needs
# the family archives both before and after core. This avoids platform-specific
# linker groups while keeping direct family targets independently linkable.
if(KEENING_ENABLE_TES3 AND KEENING_ENABLE_TES4)
    target_link_libraries(keening INTERFACE
        keening_tes3 keening_tes4 keening_core
        "$<TARGET_LINKER_FILE:keening_tes3>"
        "$<TARGET_LINKER_FILE:keening_tes4>")
elseif(KEENING_ENABLE_TES3)
    target_link_libraries(keening INTERFACE
        keening_tes3 keening_core "$<TARGET_LINKER_FILE:keening_tes3>")
elseif(KEENING_ENABLE_TES4)
    target_link_libraries(keening INTERFACE
        keening_tes4 keening_core "$<TARGET_LINKER_FILE:keening_tes4>")
else()
    target_link_libraries(keening INTERFACE keening_core)
endif()

if(KAGRENAC_INSTALL_LIBRARIES)
    install(TARGETS ${KEENING_INSTALL_TARGETS} keening
        EXPORT KagrenacTargets
        LIBRARY DESTINATION lib
        ARCHIVE DESTINATION lib
        INCLUDES DESTINATION include
    )

    install(DIRECTORY include/keening/core DESTINATION include/keening)
    install(FILES
        include/keening/esm_reader.hpp
        include/keening/format.hpp
        include/keening/game_context.hpp
        include/keening/game_reader.hpp
        include/keening/keening.hpp
        include/keening/manipulator.hpp
        include/keening/plugin.hpp
        include/keening/plugin_binary.hpp
        include/keening/record_api.hpp
        include/keening/records_api.hpp
        include/keening/stream.hpp
        DESTINATION include/keening
    )
    if(KEENING_ENABLE_TES3)
        install(DIRECTORY include/keening/tes3 DESTINATION include/keening)
    endif()
    if(KEENING_ENABLE_TES4)
        install(DIRECTORY include/keening/tes4 DESTINATION include/keening)
    endif()
endif()
