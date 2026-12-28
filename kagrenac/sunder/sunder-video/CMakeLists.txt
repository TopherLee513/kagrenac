project(sunder-video LANGUAGES CXX)

add_library(sunder_video_obj OBJECT
    src/bik_converter.cpp
    src/stream_video.cpp
)
add_library(sunder_video_lib STATIC $<TARGET_OBJECTS:sunder_video_obj>)
add_library(Kagrenac::sunder_video ALIAS sunder_video_lib)

set_target_properties(sunder_video_obj sunder_video_lib PROPERTIES
    POSITION_INDEPENDENT_CODE ON
)
set_target_properties(sunder_video_lib PROPERTIES OUTPUT_NAME "sunder-video")

target_include_directories(sunder_video_obj PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/../include"
    "${CMAKE_CURRENT_SOURCE_DIR}/../src"
    "${CMAKE_SOURCE_DIR}/common"
)
target_include_directories(sunder_video_lib PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/../include>
    $<INSTALL_INTERFACE:include>
)
target_link_libraries(sunder_video_lib PUBLIC sunder_core_lib)

if(NOT MSVC)
    target_compile_options(sunder_video_obj PRIVATE -Wall -Wextra -Wpedantic)
endif()
target_link_libraries(sunder_video_obj PRIVATE ZLIB::ZLIB)
target_link_libraries(sunder_video_lib PUBLIC ZLIB::ZLIB)

# FFmpeg is isolated to video. Core and archive consumers do not inherit its
# headers or runtime dependency unless they explicitly link sunder-video (or
# the compatibility aggregate).
if(SUNDER_BUILD_VIDEO)
    set(_SUNDER_VIDEO_HAVE_BACKEND FALSE)
    if(SUNDER_EMBED_FFMPEG AND TARGET ffmpeg_static)
        target_compile_definitions(sunder_video_obj PRIVATE SUNDER_EMBED_FFMPEG=1)
        target_link_libraries(sunder_video_obj PRIVATE ffmpeg_static)
        target_link_libraries(sunder_video_lib PUBLIC ffmpeg_static)
        if(FFMPEG_HAS_THEORA)
            target_compile_definitions(sunder_video_obj PRIVATE FFMPEG_HAS_THEORA=1)
        endif()
        set(_SUNDER_VIDEO_HAVE_BACKEND TRUE)
        message(STATUS "Sunder video: using locally built FFmpeg libraries")
    endif()
    if(SUNDER_USE_SYSTEM_FFMPEG AND KAGRENAC_SYSTEM_FFMPEG_ALLOWED)
        target_compile_definitions(sunder_video_obj PRIVATE SUNDER_USE_FFMPEG_EXECUTABLE=1)
        if(FFMPEG_EXECUTABLE)
            target_compile_definitions(sunder_video_obj PRIVATE
                "FFMPEG_EXECUTABLE=\"${FFMPEG_EXECUTABLE}\"")
            set(_SUNDER_VIDEO_HAVE_BACKEND TRUE)
            message(STATUS "Sunder video: system ffmpeg executable: ${FFMPEG_EXECUTABLE}")
        endif()
    endif()
    if(NOT _SUNDER_VIDEO_HAVE_BACKEND)
        target_compile_definitions(sunder_video_obj PRIVATE SUNDER_NO_VIDEO=1)
        message(WARNING "Sunder video: no FFmpeg backend; BIK decode/convert will fail at runtime")
    endif()
endif()

if(NOT NXDK AND NOT EMSCRIPTEN)
    find_package(Threads REQUIRED)
    target_link_libraries(sunder_video_lib PUBLIC Threads::Threads)
endif()
