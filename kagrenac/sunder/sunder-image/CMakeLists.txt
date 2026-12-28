project(sunder-image LANGUAGES CXX)

add_library(sunder_image_obj OBJECT
    src/dds_decoder.cpp
    src/image_converter.cpp
    src/stb_impl.cpp
    src/tga_decoder.cpp
)
add_library(sunder_image_lib STATIC $<TARGET_OBJECTS:sunder_image_obj>)
add_library(Kagrenac::sunder_image ALIAS sunder_image_lib)

set_target_properties(sunder_image_obj sunder_image_lib PROPERTIES
    POSITION_INDEPENDENT_CODE ON
)
set_target_properties(sunder_image_lib PROPERTIES OUTPUT_NAME "sunder-image")

target_include_directories(sunder_image_obj PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/../include"
    "${CMAKE_SOURCE_DIR}/common"
)
target_include_directories(sunder_image_lib PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/../include>
    $<INSTALL_INTERFACE:include>
)
target_link_libraries(sunder_image_obj PRIVATE ZLIB::ZLIB)
target_link_libraries(sunder_image_lib PUBLIC ZLIB::ZLIB)
if(TARGET stb)
    target_link_libraries(sunder_image_obj PRIVATE stb)
    target_link_libraries(sunder_image_lib PUBLIC stb)
endif()
if(NOT MSVC)
    target_compile_options(sunder_image_obj PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(NOT NXDK AND NOT EMSCRIPTEN)
    find_package(Threads REQUIRED)
    target_link_libraries(sunder_image_lib PUBLIC Threads::Threads)
endif()
