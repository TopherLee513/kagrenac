project(sunder-mesh LANGUAGES CXX)

set(SUNDER_MESH_GROUPS
    mesh
    tes3_mesh
    tes4plus_mesh
)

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

set(_sunder_mesh_private_includes
    "${CMAKE_CURRENT_SOURCE_DIR}/../include"
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${CMAKE_SOURCE_DIR}/common"
)
foreach(_group IN LISTS SUNDER_MESH_GROUPS)
    string(TOUPPER "${_group}" _group_upper)
    add_library(sunder_${_group}_obj OBJECT ${SUNDER_${_group_upper}_SOURCES})
    add_library(sunder_${_group}_lib STATIC $<TARGET_OBJECTS:sunder_${_group}_obj>)
    add_library(Kagrenac::sunder_${_group} ALIAS sunder_${_group}_lib)
    string(REPLACE "_" "-" _output_group "${_group}")
    set_target_properties(sunder_${_group}_obj sunder_${_group}_lib PROPERTIES
        POSITION_INDEPENDENT_CODE ON
    )
    set_target_properties(sunder_${_group}_lib PROPERTIES
        OUTPUT_NAME "sunder-${_output_group}"
    )
    target_include_directories(sunder_${_group}_obj PRIVATE ${_sunder_mesh_private_includes})
    target_include_directories(sunder_${_group}_lib PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/../include>
        $<INSTALL_INTERFACE:include>
    )
    target_link_libraries(sunder_${_group}_obj PRIVATE ZLIB::ZLIB)
    target_link_libraries(sunder_${_group}_lib PUBLIC ZLIB::ZLIB)
    foreach(_dependency IN ITEMS nlohmann_json tinygltf stb rapidxml)
        if(TARGET ${_dependency})
            target_link_libraries(sunder_${_group}_obj PRIVATE ${_dependency})
            target_link_libraries(sunder_${_group}_lib PUBLIC ${_dependency})
        elseif(TARGET ${_dependency}::${_dependency})
            target_link_libraries(sunder_${_group}_obj PRIVATE ${_dependency}::${_dependency})
            target_link_libraries(sunder_${_group}_lib PUBLIC ${_dependency}::${_dependency})
        endif()
    endforeach()
    if(NOT MSVC)
        target_compile_options(sunder_${_group}_obj PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endforeach()

target_link_libraries(sunder_tes3_mesh_lib PUBLIC sunder_mesh_lib sunder_core_lib)
target_link_libraries(sunder_tes4plus_mesh_lib PUBLIC sunder_mesh_lib sunder_core_lib)
target_link_libraries(sunder_mesh_lib PUBLIC sunder_core_lib)

# Current schema reader still consumes the tracked XML declarations. Keep the
# path and license review local to the mesh module until compiled profiles
# replace that dependency.
set(KAGRENAC_NIF_XML_PATH "${CMAKE_SOURCE_DIR}/third_party/nif.xml")
if(EXISTS "${KAGRENAC_NIF_XML_PATH}")
    target_compile_definitions(sunder_mesh_obj PRIVATE
        "KAGRENAC_NIF_XML=\"${KAGRENAC_NIF_XML_PATH}\"")
    message(STATUS "Sunder mesh: nif.xml schema at ${KAGRENAC_NIF_XML_PATH}")
else()
    message(WARNING "Sunder mesh: third_party/nif.xml missing — unknown NIF blocks cannot be schema-skipped")
endif()

if(NOT NXDK AND NOT EMSCRIPTEN)
    find_package(Threads REQUIRED)
    foreach(_group IN LISTS SUNDER_MESH_GROUPS)
        target_link_libraries(sunder_${_group}_lib PUBLIC Threads::Threads)
    endforeach()
endif()
