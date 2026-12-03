# Godowind

Godowind is the Godot 4 GDExtension and runtime. It loads selected plugins and their masters, mounts matching BSAs, resolves loose files, and streams cells and terrain into Godot nodes. Stream mode keeps converted game assets out of the project; baked and hybrid project generation is owned by Vivec/Wraithguard.

The canonical installable Godot addon is
[`addons/godowind/`](addons/godowind/). CMake configures its
`godowind.gdextension.in` descriptor and stages the addon for Vivec/Wraithguard
project installation. Native libraries are installed in the addon `bin/`
directory by the build or project-deployment step.

The desktop build also installs a runnable editor project at `./_godot`
from [`editor_shell/`](editor_shell/). Open it in Godot 4.3+ and press F5.
Show terrain reads LAND and LTEX from the selected Morrowind plugins
(Morrowind.esm and Bloodmoon.esm by default) and leaves the menu up.
Copy `addons/godowind` plus `scenes/` and `scripts/` into another project
when `_godot` is only a staging folder. Oblivion can be selected and its
path is saved; TES4 terrain streaming is not implemented yet.

## Godot API compatibility

The default binding is `godot-cpp` `godot-4.3-stable`, with extension minimum 4.3. Build the C++ extension, Wraithguard, and godot-cpp against the same API. Changing only `compatibility_minimum` does not change a compiled binary's interface. A 4.3-built extension can be used with later Godot 4.x minor versions; an extension built against a newer API cannot be loaded by Godot 4.3.

```sh
cmake -S . -B build/godot43 -DENABLE_GODOT=ON \
  -DGODOT_CPP_TAG=godot-4.3-stable \
  -DGODOTCPP_API_VERSION=4.3 \
  -DKAGRENAC_GODOT_COMPATIBILITY_MINIMUM=4.3
cmake --build build/godot43 --target godowind -j2
```

Use a separate build tree for each engine API and platform. For offline builds, point `GODOT_CPP_PATH` to the matching source checkout and disable fetching. Android NDK builds use `cmake --preset godot-android`; they do not build the Raylib GUI or package an APK. See [`_docs/BUILD.md`](../_docs/BUILD.md).

## Runtime boundaries

`GodowindRuntime` is the Godot-facing facade over Keening and Sunder. It defaults to `Morrowind.esm`; selected plugins pull in their masters. Keep Godot node creation and resource ownership here or in Wraithguard. Keening and Sunder remain independent of Godot so future browser, Unity, and Unreal adapters can reuse them.

The TES3 addon keeps `TES3CellData` as the Godot Resource snapshot for CELL and placed-reference metadata. `TES3CellManager.attach_cell_data()` maps metadata emitted by the C++ runtime into that Resource after a cell is loaded; it does not own scene nodes or source records. This keeps snapshot construction and the Resource schema independent of the main menu and player controller.

The current Emscripten preset is an experimental core-library build, not a Godowind Web export. No Android Vivec GUI or browser world viewer is implemented yet.
