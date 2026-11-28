# Wraithguard

Wraithguard is Kagrenac's Godot resource and project-generation layer. It consumes Keening record data and Sunder assets to produce Godot resources, scenes, and the lightweight Stream shell used by Godowind.

## Modes

- **Stream:** create only the Godot launcher shell. Godowind reads the selected Morrowind install, plugins, BSAs, and loose assets at runtime.
- **Baked:** convert the chosen load order and requested assets into a Godot project. Morrowind is the default; `--goty` adds Tribunal and Bloodmoon.
- **Hybrid:** prefer baked content and use the runtime resolver for missing content.

The full graph is Keening + Sunder → Wraithguard → Godot resources. For Stream mode, Wraithguard must not parse plugins or convert textures, meshes, video, or terrain during project generation.

## Godot API and build

Wraithguard uses `godot-cpp` and is compiled against the same Godot API as Godowind. The default is Godot 4.3 (`godot-4.3-stable`); use a separate CMake build directory and align `GODOT_CPP_TAG`, `GODOTCPP_API_VERSION`, and `KAGRENAC_GODOT_COMPATIBILITY_MINIMUM` when targeting another minor.

```sh
./build.sh --preset godot-desktop
cmake --build build/godot-desktop --target wraithguard godowind vivec -j2
```

Wraithguard is Godot-specific and is excluded from the current Emscripten core build. Portable record and asset APIs belong in Keening and Sunder; a future engine-neutral world/runtime layer should sit between them and engine adapters.
