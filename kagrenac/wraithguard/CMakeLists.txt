project(wraithguard VERSION 0.1.0 LANGUAGES CXX)

set(WRAITHGUARD_CORE_SOURCES src/model_assets.cpp)
set(WRAITHGUARD_TES3_SOURCES)
set(WRAITHGUARD_TES4_SOURCES)
if(KEENING_ENABLE_TES3)
    list(APPEND WRAITHGUARD_TES3_SOURCES
        src/tes3_content.cpp
        src/tes3_actor.cpp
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
    )
endif()

# Compile shared and game-family resolvers independently, then fold their
# object files into the stable public archive for downstream consumers.
set(WRAITHGUARD_COMPONENT_TARGETS)
set(WRAITHGUARD_COMPONENT_OBJECTS)
foreach(_component IN ITEMS core tes3 tes4)
    string(TOUPPER "${_component}" _component_upper)
    if(_component STREQUAL "core" OR WRAITHGUARD_${_component_upper}_SOURCES)
        add_library(wraithguard_${_component}_obj OBJECT
            ${WRAITHGUARD_${_component_upper}_SOURCES})
        list(APPEND WRAITHGUARD_COMPONENT_TARGETS wraithguard_${_component}_obj)
        list(APPEND WRAITHGUARD_COMPONENT_OBJECTS
            $<TARGET_OBJECTS:wraithguard_${_component}_obj>)
    endif()
endforeach()

foreach(_component IN LISTS WRAITHGUARD_COMPONENT_TARGETS)
    set_target_properties(${_component} PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_compile_features(${_component} PRIVATE cxx_std_20)
    target_include_directories(${_component} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_link_libraries(${_component} PRIVATE keening sunder)
    if(NOT MSVC)
        target_compile_options(${_component} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endforeach()

add_library(wraithguard_core STATIC ${WRAITHGUARD_COMPONENT_OBJECTS})
add_library(Kagrenac::wraithguard_core ALIAS wraithguard_core)

target_compile_features(wraithguard_core PUBLIC cxx_std_20)
target_include_directories(wraithguard_core PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)
target_link_libraries(wraithguard_core PUBLIC keening sunder)

install(TARGETS wraithguard_core
    EXPORT KagrenacTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
install(FILES include/wraithguard/core/model_assets.hpp
              include/wraithguard/core/types.hpp
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/wraithguard/core
)
if(KEENING_ENABLE_TES3)
    install(FILES include/wraithguard/core/tes3_content.hpp
                  include/wraithguard/core/tes3_actor.hpp
                  include/wraithguard/core/tes3_dialogue.hpp
                  include/wraithguard/core/tes3_save.hpp
                  include/wraithguard/core/tes3_navigation.hpp
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/wraithguard/core
    )
endif()
if(KEENING_ENABLE_TES4)
    install(FILES include/wraithguard/core/tes4_actor.hpp
                  include/wraithguard/core/tes4_environment.hpp
                  include/wraithguard/core/tes4_terrain.hpp
                  include/wraithguard/core/tes4_navigation.hpp
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/wraithguard/core
    )
endif()

if(ENABLE_GODOT)
    add_subdirectory(adapters/godot)
endif()
