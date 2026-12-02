# Wraithguard

Wraithguard prepares game content for adapters. Keening reads plugins and preserves their existing binary and JSON workflows. Sunder resolves and decodes archives, loose files, and media. The Wraithguard core associates records with assets and exposes source-space placement and decoded scenes. The Godot adapter builds Godot meshes and writes resources, scenes, and projects. Godowind owns GDExtension registration, scene-tree integration, player behavior, and playback. Vivec provides CLI, TUI, and optional Raylib workflows.

```text
wraithguard_core  -> keening + sunder
wraithguard_godot -> wraithguard_core + godot-cpp
godowind         -> wraithguard_godot + godot-cpp
vivec            -> wraithguard_core [+ wraithguard_godot]
```

## Build and migration

```sh
cmake --preset cli-desktop
cmake --build --preset cli-desktop
ctest --test-dir build/cli-desktop --output-on-failure

cmake --preset godot-desktop
cmake --build --preset godot-desktop
ctest --test-dir build/godot-desktop --output-on-failure
```

For direct configuration, use `-DENABLE_GODOT=OFF` for the core and portable Vivec. `ENABLE_TESTS` and `BUILD_TESTING` both default to on. Source-tree consumers can link `Kagrenac::wraithguard_core`. `cmake --install <build> --prefix <prefix>` installs the core archive and headers. Installed static-library consumers currently supply Keening, Sunder, and their dependencies explicitly. NIF decoding still uses Sunder’s configured `nif.xml` lookup, which the install smoke test exercised with the checkout present.

Godot builds default to the 4.3 API. For another API, align `GODOT_CPP_TAG`, `GODOTCPP_API_VERSION`, and `KAGRENAC_GODOT_COMPATIBILITY_MINIMUM` in a separate build directory. The SDK cache and FetchContent settings are unchanged. Use `wraithguard_godot` as the explicit build target. The `wraithguard` CMake link alias, legacy archive basename, include spellings, C++ namespaces, and GDScript bindings are retained.

## Content interfaces

- `wraithguard/core/tes3_content.hpp` works with Keening's TES3 `WorldData` and record types. `ModelIndex` owns its lookup strings and should be rebuilt after world changes. Model lookup preserves streaming's record-class order, prefers exact spelling within that class, and falls back case-insensitively. Later model-bearing definitions win within each spelling. Cell, light, and sound queries borrow records, so their results expire when the corresponding vectors are invalidated.
- `wraithguard/core/model_assets.hpp` prepares a NIF from a mounted Sunder resolver and returns the existing Sunder scene, model and texture provenance, and structured diagnostics. Resolution retains selected and alternate asset sources. A decode can succeed with missing texture dependencies. The caller owns resolver mounting and synchronization. Sunder exposes archive mount errors even when other sources remain available. The core runs content preparation synchronously.
- Keening records carry source CELL coordinates, water and ambient/fog metadata, lights, sound references, land data, and door destinations. Sunder's scene carries node hierarchy, geometry, materials, and collision tags. KF, richer NIF metadata, and audio bytes remain available through Sunder's dedicated interfaces. The core uses those mesh and texture representations directly. Editor IDs and exterior grid keys are lookup identities. Cross-game stable IDs and per-record source-plugin histories are future work.

Placement stays right-handed and Z-up in original TES3 units. Rotation stores source Euler angles in radians. The Godot adapter applies negated Z, Y, and X rotations in that order and maps axes to `(x, z, -y)` using Sunder's shared scale. It serializes Godot basis columns and translation. Sunder scene quaternions use XYZW order and local node transforms. Colors retain source values and conventions, including Keening's packed CELL colors and normalized RGB on TES3 lights. Adapters own color-space and lighting-unit conversions.

New C++ APIs use lowercase namespaces, PascalCase types and enum values, snake_case functions and members, and the `m_` prefix for private state. Existing Godot callback and script spellings remain compatible.

## Streaming, baking, and hybrid

- **Stream** generates the Godot shell. Godowind mounts the original Morrowind installation and loads cells, terrain, and NIFs on demand. Building the shell performs no plugin parse or asset conversion.
- **Baked** uses Vivec's existing build-all/export commands and the adapter's public `Pipeline` for resource and scene generation. Plugin grouping, aggregate resources, manifests, and export deduplication stay in that pipeline. An EditorPlugin can reuse this entry point.
- **Hybrid** retains the existing Godot project mode for baked output with external data. Runtime fallback and precedence across every asset type still need end-to-end verification.

Baking and streaming share model associations, placement, and source path normalization. Baking keeps the existing export and grouping logic. Streaming keeps its persistent Sunder BSA streams and loose fallback. The standalone preparation API uses Sunder's indexed resolver. Its archive and loose fallback precedence can differ from runtime mounting for unrelated archives or alternate texture names.

## Runtime and next milestone

World, cell, terrain, door transitions, point lights, and interior collision retain their existing implementation paths. Runtime NIF failures keep a placeholder and record the failing mesh on the node. The terrain-first loader only parses selected object categories, and additional geometry can still fail at archive lookup, Sunder decode, or Godot realization. CELL ambient, sunlight, and fog are parsed but lack general runtime environment application. Point lights retain range, color, flags, and timing; VFX and animated flicker require runtime behavior. Sound records and emitter IDs are available, while world sound playback and music selection remain incomplete.

For `feature/platform-and-game-modularization`:

1. Separate shared plugin and archive readers from TES3 semantics. Keep `tes3_content.cpp` game-specific and measure dependency removal in single-game builds.
2. Define effective record and reference identities with source-plugin provenance and deletions. Unify mounted asset precedence across portable preparation, streaming and baking using fixtures for layered BSAs and loose files.
3. Audit shared file I/O and decode paths before introducing platform interfaces. The core uses standard strings, containers, filesystem-backed Sunder APIs, and floating-point math. Keening and Sunder currently require CMake Threads; Keening links the platform dynamic-loader library and both use zlib. Audit asset bytes for host-endian reads, alignment, width, and memory pressure. Validate exceptions, RTTI, library availability, filesystem behavior, and optional worker support per toolchain. The core has no explicit SIMD, graphics, or audio API.
4. Verify Emscripten file access and memory budgets, Wii/Wii U devkitPPC and GX/GX2 integration, PS3 PSL1GHT big-endian I/O, and original Xbox nxdk's compiler and standard-library subset. Android, Windows and macOS need their own build and install checks. Compatibility requires builds with each target toolchain.
5. Keep scripting, AI, dialogue, navigation, and simulation in optional runtime layers consuming resolved content. Any OpenMW-derived component needs its own licensing review and replaceable boundary.

## Milestone verification

The baseline was `d967aaf3f5c041e67f51b657711c52450c678a9d`. Both baseline configurations generated with GCC 11.4 and Ninja. The existing portable Release tree passed eight registered tests. The existing Godot tree had eight missing test executables. A fresh Godot source build was started and interrupted while rebuilding SDK wrappers. Final Godot verification uses the cached 4.3 SDK with the existing `GODOT_CPP_PREBUILT` and `GODOT_CPP_PREBUILT_ROOT` options.

The portable Release build passed nine registered tests with Godot disabled. The Godot 4.3 Release build passed eleven registered tests after a serial retry and linked both the adapter and Godowind. A downstream consumer compiled and linked against a custom-prefix install, then ran the content fixture. Clang 14 passed a syntax check with the local GCC 11 standard-library headers. The new content fixture covers case-insensitive record lookup, load-order overrides, negative cell coordinates, object scale, missing records and assets, invalid archives and NIFs, and decoded texture references with loose-file provenance. Playable runtime testing with a Godot executable and a Morrowind installation remains unverified. The platform and game extraction work is deferred to the next branch.

Enabling the Godot fixture assertions in Release exposed an existing automatic load-order error. Keening's display name omits the extension, so the adapter now carries the original filename into the inferred load order. The mode fixture exercises stream shell generation, baked and hybrid project generation, and a typed aggregate resource from a synthetic TES3 record.
