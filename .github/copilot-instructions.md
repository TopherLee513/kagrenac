# Copilot instructions for Kagrenac

Kagrenac is a C++20 TES data and asset toolchain with Godot as one client. Prioritize Morrowind/TES3. Do not turn this project into a Skyrim exporter or claim later game formats are supported before their parsers are implemented.

## Module boundaries

- Keening reads plugin records and world data. Keep it independent of rendering engines. Fallout 3 and New Vegas share the TES4 parser; do not add a separate Fallout library unless a format diverges.
- Sunder reads archives and media and converts meshes, images, terrain, and audio/video. Keep it independent of Godot and Keening semantics. The planned beta split still links one `libsunder.a`.
- Wraithguard builds converted data and Godot project resources. Godot-specific builders belong at the adapter boundary.
- Godowind is the Godot GDExtension and runtime. Its stream path reads the user's game installation; do not bake or extract assets in stream mode.
- Vivec is the CLI/TUI and optional Raylib GUI over the same libraries and commands.

## Build and dependency rules

- Use CMake presets from `CMakePresets.json`; keep each preset's output in its own `build/<preset>/` directory.
- Godot defaults to `godot-cpp` `godot-4.3-stable`. Keep the API version, compatibility minimum, and binding source aligned.
- `godot-cpp` source is `_deps/godot-cpp-src`. Compiled bindings live under `_build/<platform>/godot-cpp/`. Do not clone another tree or use hashed `_deps/<platform>/godot-cpp/` caches.
- Build only the affected target when possible, for example `cmake --build _build/godot-desktop --target godowind --parallel 2`.
- Do not add Bethesda game data, local settings, generated Godot projects, binaries, build trees, or dependency caches to commits.

Keep public API limitations explicit. Do not report placeholder implementations or registered stub commands as working features.
