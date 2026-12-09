foreach(_required GODOT_EXECUTABLE PROJECT_DIR EXPORT_PRESET OUTPUT_FILE)
    if(NOT DEFINED ${_required} OR "${${_required}}" STREQUAL "")
        message(FATAL_ERROR
            "Godot export requires ${_required}. Configure with -DKAGRENAC_GODOT_EXECUTABLE=/path/to/Godot.")
    endif()
endforeach()
if(NOT DEFINED EXPORT_MODE OR NOT EXPORT_MODE MATCHES "^(debug|release)$")
    message(FATAL_ERROR "Godot export requires EXPORT_MODE=debug or release")
endif()

if(NOT EXISTS "${GODOT_EXECUTABLE}")
    message(FATAL_ERROR "Godot executable does not exist: ${GODOT_EXECUTABLE}")
endif()
if(NOT EXISTS "${PROJECT_DIR}/project.godot")
    message(FATAL_ERROR "Godot project was not staged: ${PROJECT_DIR}")
endif()
if(NOT DEFINED GODOT_USER_DIR OR "${GODOT_USER_DIR}" STREQUAL "")
    set(GODOT_USER_DIR "${PROJECT_DIR}/.godot-user")
endif()
file(MAKE_DIRECTORY "${GODOT_USER_DIR}/cache")

set(_godot_export_env "XDG_CACHE_HOME=${GODOT_USER_DIR}/cache")
if(EXPORT_PRESET STREQUAL "Android" AND EXPORT_MODE STREQUAL "debug")
    set(_debug_keystore_path "$ENV{GODOT_ANDROID_KEYSTORE_DEBUG_PATH}")
    set(_debug_keystore_user "$ENV{GODOT_ANDROID_KEYSTORE_DEBUG_USER}")
    set(_debug_keystore_password "$ENV{GODOT_ANDROID_KEYSTORE_DEBUG_PASSWORD}")

    if(_debug_keystore_path STREQUAL "" AND
       _debug_keystore_user STREQUAL "" AND
       _debug_keystore_password STREQUAL "")
        find_program(_keytool NAMES keytool)
        if(NOT _keytool)
            message(FATAL_ERROR
                "Android debug export requires keytool or GODOT_ANDROID_KEYSTORE_DEBUG_* settings")
        endif()
        set(_debug_keystore_path "${GODOT_USER_DIR}/debug.keystore")
        set(_debug_keystore_user "androiddebugkey")
        set(_debug_keystore_password "android")
        if(NOT EXISTS "${_debug_keystore_path}")
            execute_process(
                COMMAND "${_keytool}" -genkeypair -noprompt
                    -keystore "${_debug_keystore_path}"
                    -storepass "${_debug_keystore_password}"
                    -keypass "${_debug_keystore_password}"
                    -alias "${_debug_keystore_user}"
                    -keyalg RSA -keysize 2048 -validity 10000
                    -dname "CN=Godowind Debug,O=Kagrenac,C=US"
                RESULT_VARIABLE _keytool_result
                COMMAND_ECHO STDOUT
            )
            if(NOT _keytool_result EQUAL 0 OR NOT EXISTS "${_debug_keystore_path}")
                message(FATAL_ERROR "Failed to create local Android debug keystore")
            endif()
        endif()
    elseif(_debug_keystore_path STREQUAL "" OR
           _debug_keystore_user STREQUAL "" OR
           _debug_keystore_password STREQUAL "")
        message(FATAL_ERROR
            "Set all three GODOT_ANDROID_KEYSTORE_DEBUG_PATH, _USER, and _PASSWORD variables")
    endif()

    list(APPEND _godot_export_env
        "GODOT_ANDROID_KEYSTORE_DEBUG_PATH=${_debug_keystore_path}"
        "GODOT_ANDROID_KEYSTORE_DEBUG_USER=${_debug_keystore_user}"
        "GODOT_ANDROID_KEYSTORE_DEBUG_PASSWORD=${_debug_keystore_password}")
endif()

if(DEFINED REQUIRED_LIBRARY_COUNT AND REQUIRED_LIBRARY_COUNT GREATER 0)
    foreach(_index RANGE 1 ${REQUIRED_LIBRARY_COUNT})
        set(_library "${REQUIRED_LIBRARY_${_index}}")
        if(NOT EXISTS "${_library}")
            message(FATAL_ERROR
                "Required GDExtension library is missing: ${_library}. Build its matching CMake preset first.")
        endif()
    endforeach()
endif()

get_filename_component(_output_directory "${OUTPUT_FILE}" DIRECTORY)
file(MAKE_DIRECTORY "${_output_directory}")
message(STATUS "Godot export: ${EXPORT_PRESET} -> ${OUTPUT_FILE}")
execute_process(
    COMMAND "${CMAKE_COMMAND}" -E env
        ${_godot_export_env}
        "${GODOT_EXECUTABLE}" --headless --path "${PROJECT_DIR}"
        "--export-${EXPORT_MODE}" "${EXPORT_PRESET}" "${OUTPUT_FILE}"
    WORKING_DIRECTORY "${PROJECT_DIR}"
    RESULT_VARIABLE _export_result
    COMMAND_ECHO STDOUT
)
if(NOT _export_result EQUAL 0)
    message(FATAL_ERROR "Godot export '${EXPORT_PRESET}' failed with exit code ${_export_result}")
endif()
if(NOT EXISTS "${OUTPUT_FILE}")
    message(FATAL_ERROR "Godot reported success but did not create ${OUTPUT_FILE}")
endif()
