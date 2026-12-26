include_guard(GLOBAL)

function(kagrenac_select_godot_cpp source_dir build_dir)
    # Source is always `_deps/godot-cpp-src`. Compiled bindings live in
    # `_build/<platform>/godot-cpp` next to Keening, Sunder, and FFmpeg.
    # Do not copy archives into hashed `_deps/<platform>/godot-cpp/` trees.
    unset(source_dir)
    unset(build_dir)
endfunction()
