include_guard(GLOBAL)

function(kagrenac_select_godot_cpp source_dir build_dir)
    # Custom and multi-config builds keep their normal CMake targets.
    if(NOT KAGRENAC_CACHE_GODOT_CPP OR EMSCRIPTEN OR CMAKE_CONFIGURATION_TYPES OR
       NOT CMAKE_BUILD_TYPE OR GODOT_CUSTOM_API_FILE OR
       NOT GODOT_GDEXTENSION_DIR STREQUAL "gdextension" OR
       NOT KAGRENAC_TARGET_PLATFORM MATCHES "^(linux-x86_64|android-armv8)$" OR
       NOT EXISTS "${source_dir}/.git")
        return()
    endif()

    find_package(Git QUIET)
    if(NOT Git_FOUND)
        return()
    endif()
    execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${source_dir}" status --porcelain --untracked-files=normal
        OUTPUT_VARIABLE dirty RESULT_VARIABLE status OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(NOT status EQUAL 0 OR dirty)
        return()
    endif()
    execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${source_dir}" rev-parse HEAD
        OUTPUT_VARIABLE revision OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)

    set(identity "${revision}")
    foreach(file "${CMAKE_CXX_COMPILER}" "${CMAKE_TOOLCHAIN_FILE}"
            "${CMAKE_ANDROID_NDK}/source.properties" "${CMAKE_CURRENT_FUNCTION_LIST_FILE}")
        if(NOT file STREQUAL "" AND EXISTS "${file}" AND NOT IS_DIRECTORY "${file}")
            file(SHA256 "${file}" hash)
            string(APPEND identity "|file=${hash}")
        endif()
    endforeach()
    string(TOUPPER "${CMAKE_BUILD_TYPE}" config)
    foreach(variable CMAKE_BUILD_TYPE CMAKE_CXX_COMPILER CMAKE_CXX_COMPILER_ID CMAKE_CXX_COMPILER_VERSION
            CMAKE_CXX_COMPILER_TARGET CMAKE_CXX_STANDARD CMAKE_CXX_EXTENSIONS CMAKE_CXX_FLAGS CMAKE_CXX_FLAGS_${config}
            CMAKE_SYSROOT CMAKE_SYSTEM_VERSION CMAKE_SYSTEM_PROCESSOR CMAKE_OSX_ARCHITECTURES
            ANDROID_ABI ANDROID_PLATFORM ANDROID_STL CMAKE_ANDROID_NDK CMAKE_ANDROID_ARCH_ABI
            CMAKE_ANDROID_STL_TYPE CMAKE_INTERPROCEDURAL_OPTIMIZATION CMAKE_INTERPROCEDURAL_OPTIMIZATION_${config}
            CMAKE_UNITY_BUILD CMAKE_UNITY_BUILD_BATCH_SIZE
            BITS FLOAT_PRECISION GODOT_GDEXTENSION_DIR GENERATE_TEMPLATE_GET_NODE GODOT_DISABLE_EXCEPTIONS
            GODOT_ENABLE_HOT_RELOAD GODOT_CPP_OPTIMIZATION_LEVEL)
        string(APPEND identity "|${variable}=${${variable}}")
    endforeach()
    foreach(property COMPILE_FLAGS COMPILE_OPTIONS COMPILE_DEFINITIONS INTERFACE_COMPILE_DEFINITIONS)
        get_target_property(value godot-cpp "${property}")
        string(APPEND identity "|${property}=${value}")
    endforeach()
    string(SHA256 key "${identity}")
    set(cache_dir "${KAGRENAC_PLATFORM_DEPS_DIR}/godot-cpp/${CMAKE_BUILD_TYPE}-${key}")

    if(EXISTS "${cache_dir}/libgodot-cpp.a" AND EXISTS "${cache_dir}/gen/include/godot_cpp/classes/node.hpp")
        add_library(kagrenac_godot_cpp_cached STATIC IMPORTED GLOBAL)
        get_target_property(includes godot-cpp INTERFACE_INCLUDE_DIRECTORIES)
        string(REPLACE "${build_dir}/gen/include" "${cache_dir}/gen/include" includes "${includes}")
        get_target_property(definitions godot-cpp INTERFACE_COMPILE_DEFINITIONS)
        set_target_properties(kagrenac_godot_cpp_cached PROPERTIES
            IMPORTED_LOCATION "${cache_dir}/libgodot-cpp.a"
            INTERFACE_INCLUDE_DIRECTORIES "${includes}"
            INTERFACE_COMPILE_DEFINITIONS "${definitions}")
        set(KAGRENAC_GODOT_CPP_TARGET kagrenac_godot_cpp_cached PARENT_SCOPE)
        message(STATUS "Godot-cpp: reusing compiled archive from ${cache_dir}")
    else()
        add_custom_target(kagrenac_cache_godot_cpp
            COMMAND "${CMAKE_COMMAND}" "-DCACHE_DIR=${cache_dir}"
                "-DARCHIVE=$<TARGET_FILE:godot-cpp>" "-DGENERATED_DIR=${build_dir}/gen"
                -P "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/publish_godot_cpp.cmake"
            DEPENDS godot-cpp
            VERBATIM)
        message(STATUS "Godot-cpp: will cache compiled archive in ${cache_dir}")
    endif()
endfunction()
