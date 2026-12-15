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

if(EXPORT_PRESET STREQUAL "Android")
    set(_gdextension_file "${PROJECT_DIR}/addons/godowind/godowind.gdextension")
    if(NOT EXISTS "${_gdextension_file}")
        message(FATAL_ERROR "Android export is missing the staged Godowind GDExtension descriptor")
    endif()
    file(READ "${_gdextension_file}" _gdextension_text)
    foreach(_descriptor_entry IN ITEMS
            "android.debug.arm64"
            "android.release.arm64"
            "res://addons/godowind/bin/libgodowind.android.arm64.so"
            "res://addons/godowind/bin/libffmpeg.so")
        string(FIND "${_gdextension_text}" "${_descriptor_entry}" _descriptor_index)
        if(_descriptor_index EQUAL -1)
            message(FATAL_ERROR
                "Android GDExtension descriptor does not reference required entry '${_descriptor_entry}'")
        endif()
    endforeach()

    execute_process(
        COMMAND "${CMAKE_COMMAND}" -E tar tf "${OUTPUT_FILE}"
        RESULT_VARIABLE _apk_list_result
        OUTPUT_VARIABLE _apk_contents
        ERROR_VARIABLE _apk_list_error)
    if(NOT _apk_list_result EQUAL 0)
        message(FATAL_ERROR "Could not inspect Android APK '${OUTPUT_FILE}': ${_apk_list_error}")
    endif()
    foreach(_apk_entry IN ITEMS
            "assets/addons/godowind/godowind.gdextension"
            "lib/arm64-v8a/libgodowind.android.arm64.so"
            "lib/arm64-v8a/libffmpeg.so")
        string(FIND "${_apk_contents}" "${_apk_entry}" _apk_entry_index)
        if(_apk_entry_index EQUAL -1)
            message(FATAL_ERROR
                "Android APK is missing '${_apk_entry}'; the GDExtension cannot load")
        endif()
    endforeach()
    message(STATUS "Verified Android APK contains the GDExtension descriptor, arm64 library, and FFmpeg dependency")
endif()
