# Generate ./_godot as disposable staging output from the canonical
# godowind/export_shell and godowind/addons/godowind sources. Never read
# application source files from DEST; deleting DEST and rerunning this stage
# must recreate the editor project and its addon payload.
if(NOT DEFINED DEST OR NOT DEFINED SHELL OR NOT DEFINED ADDON OR NOT DEFINED LIBRARY)
    message(FATAL_ERROR "stage_godot_project requires DEST, SHELL, ADDON, and LIBRARY")
endif()

file(MAKE_DIRECTORY "${DEST}/addons/godowind/bin")
file(COPY "${SHELL}/project.godot" DESTINATION "${DEST}")
file(COPY "${SHELL}/scenes" DESTINATION "${DEST}")
file(COPY "${SHELL}/themes" DESTINATION "${DEST}")
file(COPY "${SHELL}/fonts" DESTINATION "${DEST}")
if(EXISTS "${SHELL}/icons")
    file(COPY "${SHELL}/icons" DESTINATION "${DEST}")
endif()
file(COPY "${SHELL}/scripts" DESTINATION "${DEST}")
if(EXISTS "${SHELL}/shaders")
    file(COPY "${SHELL}/shaders" DESTINATION "${DEST}")
endif()
foreach(_brand icon.png splash.png)
    if(EXISTS "${SHELL}/${_brand}")
        file(COPY_FILE "${SHELL}/${_brand}" "${DEST}/${_brand}")
    endif()
endforeach()
if(EXISTS "${SHELL}/README.md")
    file(COPY "${SHELL}/README.md" DESTINATION "${DEST}")
endif()

file(GLOB_RECURSE _addon_files LIST_DIRECTORIES false "${ADDON}/*")
foreach(_src IN LISTS _addon_files)
    if(_src MATCHES "\\.in$")
        continue()
    endif()
    file(RELATIVE_PATH _rel "${ADDON}" "${_src}")
    get_filename_component(_dir "${DEST}/addons/godowind/${_rel}" DIRECTORY)
    file(MAKE_DIRECTORY "${_dir}")
    file(COPY_FILE "${_src}" "${DEST}/addons/godowind/${_rel}" ONLY_IF_DIFFERENT)
endforeach()

if(DEFINED GDEXTENSION AND EXISTS "${GDEXTENSION}")
    file(COPY_FILE "${GDEXTENSION}" "${DEST}/addons/godowind/godowind.gdextension" ONLY_IF_DIFFERENT)
endif()

if(NOT EXISTS "${DEST}/export_presets.cfg")
    file(COPY_FILE "${SHELL}/export_presets.cfg" "${DEST}/export_presets.cfg")
endif()

# Restore installed companion builds into a fresh editor project.
foreach(_companion IN ITEMS
        linux-x86_64/share/godowind/addons/godowind/bin/libgodowind.so
        linux-x86_64/share/godowind/addons/godowind/bin/libgodowind.dylib
        linux-x86_64/share/godowind/addons/godowind/bin/godowind.dll
        android-armv8/share/godowind/addons/godowind/bin/libgodowind.android.arm64.so
        android-armv8/share/godowind/addons/godowind/bin/libffmpeg.so
        wasm/share/godowind/addons/godowind/bin/libgodowind.web.threads.wasm)
    foreach(root IN ITEMS "${APP_ROOT}" "${PREFIX_ROOT}")
        if(root AND EXISTS "${root}/${_companion}")
            get_filename_component(_name "${_companion}" NAME)
            if(NOT EXISTS "${DEST}/addons/godowind/bin/${_name}")
                file(COPY_FILE "${root}/${_companion}" "${DEST}/addons/godowind/bin/${_name}")
            endif()
        endif()
    endforeach()
endforeach()

get_filename_component(_libname "${LIBRARY}" NAME)
if(WEB)
    file(COPY_FILE "${LIBRARY}" "${DEST}/addons/godowind/bin/libgodowind.web.threads.wasm" ONLY_IF_DIFFERENT)
elseif(_libname MATCHES "android")
    file(COPY_FILE "${LIBRARY}" "${DEST}/addons/godowind/bin/libgodowind.android.arm64.so" ONLY_IF_DIFFERENT)
    if(FFMPEG AND EXISTS "${FFMPEG}")
        file(COPY_FILE "${FFMPEG}" "${DEST}/addons/godowind/bin/libffmpeg.so" ONLY_IF_DIFFERENT)
    endif()
elseif(_libname MATCHES "\\.dll$")
    file(COPY_FILE "${LIBRARY}" "${DEST}/addons/godowind/bin/godowind.dll" ONLY_IF_DIFFERENT)
elseif(_libname MATCHES "\\.dylib$")
    file(COPY_FILE "${LIBRARY}" "${DEST}/addons/godowind/bin/libgodowind.dylib" ONLY_IF_DIFFERENT)
else()
    file(COPY_FILE "${LIBRARY}" "${DEST}/addons/godowind/bin/libgodowind.so" ONLY_IF_DIFFERENT)
endif()

message(STATUS "Staged Godowind editor project at ${DEST}")
