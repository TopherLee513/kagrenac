# keening/CMakeLists.txt
project(keening VERSION 0.3.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# ─── Sources ──────────────────────────────────────────────────────────────

set(KEENING_SOURCES
    src/core/esm_reader.cpp
    src/core/game_context.cpp
    src/core/game_reader.cpp
    src/core/manipulator.cpp
    src/core/plugin.cpp
    src/core/plugin_binary.cpp
    src/core/save_game.cpp
    src/core/record_api.cpp
    src/core/stream.cpp
    src/core/tes4_form_id_resolver.cpp
)

if(KEENING_ENABLE_TES3)
    list(APPEND KEENING_SOURCES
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
    list(APPEND KEENING_SOURCES
        src/tes4/record_parser.cpp
        src/tes4/record_registry.cpp
        src/tes4/parse_extended.cpp
    )
endif()


# ─── Library ──────────────────────────────────────────────────────────────
add_library(keening ${KEENING_SOURCES})

target_include_directories(keening
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

if(KEENING_ENABLE_TES3)
    target_compile_definitions(keening PUBLIC KEENING_ENABLE_TES3=1)
else()
    target_compile_definitions(keening PUBLIC KEENING_ENABLE_TES3=0)
endif()
if(KEENING_ENABLE_TES4)
    target_compile_definitions(keening PUBLIC KEENING_ENABLE_TES4=1)
else()
    target_compile_definitions(keening PUBLIC KEENING_ENABLE_TES4=0)
endif()

# Prefer the root-created INTERFACE target name "nlohmann_json"
if(TARGET nlohmann_json)
    target_link_libraries(keening PUBLIC nlohmann_json)
elseif(TARGET nlohmann_json::nlohmann_json)
    target_link_libraries(keening PUBLIC nlohmann_json::nlohmann_json)
endif()

target_link_libraries(keening
    PRIVATE
        ${CMAKE_DL_LIBS}
)
# ESMReader contains the shared TES4 compressed-record decoder even when the
# TES4 semantic module is disabled, so zlib remains a small platform dependency.
target_include_directories(keening PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../common")
target_link_libraries(keening PRIVATE ZLIB::ZLIB)
if(TARGET rapidxml)
    target_link_libraries(keening PUBLIC rapidxml)
endif()

if(NOT MSVC)
    target_compile_options(keening PRIVATE -Wall -Wextra -Wpedantic)
endif()

install(TARGETS keening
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
