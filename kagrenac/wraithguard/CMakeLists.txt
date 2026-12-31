project(wraithguard VERSION 0.1.0 LANGUAGES CXX)

set(WRAITHGUARD_CORE_SOURCES src/model_assets.cpp src/quest.cpp)
set(WRAITHGUARD_TES3_SOURCES)
set(WRAITHGUARD_TES4_SOURCES)
if(KEENING_ENABLE_TES3)
    list(APPEND WRAITHGUARD_TES3_SOURCES
        src/tes3_content.cpp
        src/tes3_actor.cpp
        src/tes3_startup.cpp
        src/tes3_script.cpp
        src/tes3_quest.cpp
        src/tes3_inventory.cpp
        src/tes3_dialogue.cpp
        src/tes3_save.cpp
        src/tes3_navigation.cpp
    )
endif()
if(KEENING_ENABLE_TES4)
    list(APPEND WRAITHGUARD_TES4_SOURCES
        src/tes4_actor.cpp
        src/tes4_environment.cpp
        src/tes4_terrain.cpp
        src/tes4_navigation.cpp
        src/tes4_quest.cpp
    )
endif()

function(kagrenac_wraithguard_configure_objects target)
    set_target_properties(${target} PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_compile_features(${target} PRIVATE cxx_std_20)
    target_include_directories(${target} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_link_libraries(${target} PRIVATE keening sunder)
    if(NOT MSVC)
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()

function(kagrenac_wraithguard_configure_archive target)
    target_compile_features(${target} PUBLIC cxx_std_20)
    target_include_directories(${target} PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    )
    target_link_libraries(${target} PUBLIC keening sunder)
    if(NOT MSVC)
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()

add_library(wraithguard_core_obj OBJECT ${WRAITHGUARD_CORE_SOURCES})
kagrenac_wraithguard_configure_objects(wraithguard_core_obj)

add_library(wraithguard_core_lib STATIC $<TARGET_OBJECTS:wraithguard_core_obj>)
set_target_properties(wraithguard_core_lib PROPERTIES OUTPUT_NAME wraithguard_core)
kagrenac_wraithguard_configure_archive(wraithguard_core_lib)

set(WRAITHGUARD_INSTALL_TARGETS wraithguard_core_lib)
add_library(wraithguard_core INTERFACE)
add_library(Kagrenac::wraithguard_core ALIAS wraithguard_core)
target_include_directories(wraithguard_core INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

if(KEENING_ENABLE_TES3)
    add_library(wraithguard_tes3_obj OBJECT ${WRAITHGUARD_TES3_SOURCES})
    kagrenac_wraithguard_configure_objects(wraithguard_tes3_obj)
    add_library(wraithguard_tes3 STATIC $<TARGET_OBJECTS:wraithguard_tes3_obj>)
    kagrenac_wraithguard_configure_archive(wraithguard_tes3)
    target_link_libraries(wraithguard_tes3 PUBLIC wraithguard_core_lib)
    target_link_libraries(wraithguard_core INTERFACE wraithguard_tes3)
    list(APPEND WRAITHGUARD_INSTALL_TARGETS wraithguard_tes3)
endif()

if(KEENING_ENABLE_TES4)
    add_library(wraithguard_tes4_obj OBJECT ${WRAITHGUARD_TES4_SOURCES})
    kagrenac_wraithguard_configure_objects(wraithguard_tes4_obj)
    add_library(wraithguard_tes4 STATIC $<TARGET_OBJECTS:wraithguard_tes4_obj>)
    kagrenac_wraithguard_configure_archive(wraithguard_tes4)
    target_link_libraries(wraithguard_tes4 PUBLIC wraithguard_core_lib)
    target_link_libraries(wraithguard_core INTERFACE wraithguard_tes4)
    list(APPEND WRAITHGUARD_INSTALL_TARGETS wraithguard_tes4)
endif()

if(NOT KEENING_ENABLE_TES3 AND NOT KEENING_ENABLE_TES4)
    target_link_libraries(wraithguard_core INTERFACE wraithguard_core_lib)
endif()

if(KAGRENAC_INSTALL_LIBRARIES)
    install(TARGETS ${WRAITHGUARD_INSTALL_TARGETS} wraithguard_core
        EXPORT KagrenacTargets
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
        INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
    )
    install(FILES include/wraithguard/core/model_assets.hpp
                  include/wraithguard/core/types.hpp
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/wraithguard/core
    )
    if(KEENING_ENABLE_TES3)
        install(FILES include/wraithguard/core/tes3_content.hpp
                      include/wraithguard/core/tes3_actor.hpp
                      include/wraithguard/core/tes3_startup.hpp
                      include/wraithguard/core/tes3_script.hpp
                      include/wraithguard/core/tes3_quest.hpp
                      include/wraithguard/core/tes3_inventory.hpp
                      include/wraithguard/core/tes3_dialogue.hpp
                      include/wraithguard/core/tes3_save.hpp
                      include/wraithguard/core/tes3_navigation.hpp
                      include/wraithguard/core/tes3_world_map.hpp
            DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/wraithguard/core
        )
    endif()
    if(KEENING_ENABLE_TES4)
        install(FILES include/wraithguard/core/tes4_actor.hpp
                      include/wraithguard/core/tes4_environment.hpp
                      include/wraithguard/core/tes4_terrain.hpp
                      include/wraithguard/core/tes4_navigation.hpp
                      include/wraithguard/core/tes4_quest.hpp
            DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/wraithguard/core
        )
    endif()
endif()

if(ENABLE_GODOT)
    add_subdirectory(adapters/godot)
endif()
