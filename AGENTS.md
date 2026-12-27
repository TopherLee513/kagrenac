# Repository Guidelines

## Project Structure & Module Organization

Kagrenac is a C++20 toolchain organized into focused modules. `kagrenac/keening/` handles plugin parsing and world data; `kagrenac/sunder/` handles archives and asset conversion; `kagrenac/workshop/` provides the CLI/TUI (legacy executable identity: `vivec`); `kagrenac/wraithguard/` bridges data to Godot resources; `kagrenac/kagrenac-gx/` contains the optional GDExtension; and `kagrenac/godowind/` contains the Godot addon and export shell. Public headers live in each module's `include/`, with implementations in `src/`. Tests are in `tests/`; shared CMake dependency setup is in `cmake/`; project documentation is in `_docs/`. `_godot/` is disposable staging output generated from `kagrenac/godowind/`.

`dev-v0.1.5` moves implementation under `kagrenac/` while preserving final libraries and exported package names. Keep new source there. The linked libraries stay `libkeening.a` (core), `libkeening_tes3.a`, `libkeening_tes4.a`, `libsunder.a`, `libwraithguard_core.a`, `libwraithguard_tes3.a`, and `libwraithguard_tes4.a`. Linking `keening` or `wraithguard_core` pulls the enabled family archives by default. The current namespace tree is `_docs/NAMESPACE_MAP.md`.

## Build, Test, and Development Commands

- `./scripts/build.sh` configures and builds the default desktop setup.
- `cmake -S . -B _build -G Ninja` configures directly; add `-DENABLE_GODOT=OFF` for a CLI/library-only build.
- `cmake --build _build -j` compiles configured targets.
- `ctest --test-dir _build --output-on-failure` runs registered tests. Configure with `-DENABLE_TESTS=ON` (the default).
- `cmake --build _build --target docs` generates API documentation when Doxygen is available.

See `_docs/BUILD.md` for platform-specific setup, especially Termux/Android FFmpeg options.

## Coding Style & Naming Conventions

Use the existing CMake style and C++20 conventions. Indent CMake with four spaces, as in the root `CMakeLists.txt`; follow neighboring C++ files for formatting. Use `PascalCase` for types, `snake_case` for functions and local variables, and `m_snake_case` for class state. Keep PIMPL pointers named `m_impl`. Godot bindings retain their script-facing names, and Godot-required `_bind_methods` keeps its leading underscore. Use module-matched namespaces and include paths (for example, `keening/...` and `sunder/...`). Keep engine-specific code in Wraithguard/Godowind; Keening and Sunder should remain engine-neutral. No repository-wide formatter or linter configuration was found, so avoid unrelated formatting changes.

## Testing Guidelines

Tests are standalone C++ executables registered through `tests/CMakeLists.txt` and run with CTest. Name test sources descriptively with a `_test.cpp` suffix and register them with a concise snake_case CTest name. Add coverage near the affected module and ensure conditional features are guarded consistently with their CMake options. There is no stated coverage threshold.

## Commit & Pull Request Guidelines

Git history is unavailable in this checkout, so no established commit-message pattern could be confirmed. Use a short imperative summary, optionally scoped by module (for example, `sunder: handle empty BSA entries`). Pull requests should explain the user-visible or architectural change, list build/test commands and results, link relevant issues, and include screenshots or sample output when changing Godot UI or exported assets.

Update `CHANGELOG.md` under `Unreleased` as user-facing features and fixes are
implemented. Record verification status accurately; move entries into a dated
milestone or release section only when that milestone or release is established.

## Configuration & Generated Files

`_deps/` holds third-party **source** only (`godot-cpp-src`, `ffmpeg-src`). Preset CMake/Ninja trees live in `_build/<platform>/<preset>/`. `cmake --install` writes `lib/`, `include/`, `bin/`, `godot-cpp/`, and `ffmpeg/` into `_build/<platform>/`. Place a prebuilt Godot 4.3 archive at `_build/<platform>/lib/libgodot-cpp.a` with headers in `_build/<platform>/godot-cpp/gen/include` to skip compiling bindings. Source rebuilds still use `_deps/godot-cpp-src`; do not clone another tree. Do not commit generated binaries or local game data. Do not link Android FFmpeg libraries into desktop builds. `_app/godot-*` is for runnable Godot exports only; do not install libraries into `_app/` or `_prefix/`.
