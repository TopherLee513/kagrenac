# Kagrenac-GX

Kagrenac-GX is the native Godot GDExtension bridge. It is built from this
directory and links the Wraithguard Godot adapter. The current library filename,
extension entry points, and addon path remain `godowind` for compatibility with
existing projects; the CMake-facing component and build target are
`Kagrenac-GX`.

The Godot-side project sources are maintained separately in
[`kagrenac/godowind/`](../godowind/). CMake stages the export shell and addon
into `_godot/` by default, or into `KAGRENAC_GODOT_PROJECT_DIR` when a different
project directory is selected.

```sh
cmake --preset kagrenac-gx-linux
cmake --build --preset kagrenac-gx-linux --parallel 2

ANDROID_NDK_ROOT=/path/to/ndk-r30 cmake --preset kagrenac-gx-android
cmake --build --preset kagrenac-gx-android --parallel 2
```

The GDExtension should remain a thin Godot boundary: validate and marshal
arguments, invoke Wraithguard and its adapter, create or return Godot resources,
manage Godot object lifetimes, and surface structured errors. Record parsing,
asset decoding, and portable world reconstruction belong in Keening, Sunder,
and Wraithguard. Runtime ownership is being split into Gameplay Runtime and
Gameworld Management components; editor-only tooling belongs to the separate
Godowind Editor Dock suite.
