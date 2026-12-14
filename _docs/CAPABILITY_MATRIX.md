# Verified capability and dependency matrix

This matrix summarizes code and recorded verification evidence; it is not a
claim that each path has passed real-install/device checks. “Implemented” means
a code path exists; only named evidence is verified. The ownership table
describes the current implementation where it says current. The target
architecture is planned for `dev-v0.1.5` in
[`milestones/DEV_V0.1.5.md`](milestones/DEV_V0.1.5.md). Keep milestone order
in [`milestones/ROADMAP.md`](milestones/ROADMAP.md).

## Library boundaries

| Component | Owns | Current capability | Explicitly does not own |
|---|---|---|---|
| Keening | Plugin/save container bytes, typed record semantics, load order, validation, editing/serialization | TES3 raw ESM read/write; broad but incomplete TES3 typed records; selected JSON serializers; internal world/cache binary; TES4 container and partial typed parsing; save metadata inspection | BSA/loose asset reads, NIF/image/media decoding, Godot objects, runtime gameplay |
| Sunder | BSA/loose asset bytes and provenance, bounded NIF/KF/image/video parsing/conversion | Supported BSA read/index/extract; asset resolver; TES3 and selected later NIF paths; selected KF; DDS/TGA to PNG; BIK to OGV when FFmpeg is configured; glTF writer and supplied-data terrain export | Plugin record meaning/load order, CELL/object joins, Godot resources, gameplay |
| Wraithguard core | Join parsed records to resolved assets; portable content/actor/save abstractions | TES3 CELL/content and model associations; actor definitions/state/catalog; save overlay primitives | Reparse ESM/BSA/NIF; Godot node lifecycle or editor UI |
| Wraithguard Godot adapter | Portable-to-Godot resources/scenes and bake orchestration | Supported `.tscn` per-cell scenes and `.tres` resources, mesh/texture/project output; pipeline modes | Live player/world scheduling, editor widget behavior, duplicate parsing/resolution |
| Godowind GDExtension (current) | Godot-facing runtime and native API | Plugin/runtime loading, asset access, cell/terrain realization, doors/lights/audio/diagnostics | UI layout/input; several current reconstruction responsibilities are planned to move into Wraithguard and its adapter |
| Godowind GDScript | Launcher, input, menus, world clock/weather orchestration, interaction and presentation | Separate player, pause/options, launcher, clock, weather, loading, inspection, and touch scripts; `kagrenac_main.gd` remains a composition/runtime coordinator | Binary format parsing, BSA decompression, NIF decoding |
| Vivec | CLI/TUI command and batch orchestration | CLI and optional desktop GUI build targets use shared libraries | Independent copies of parser or converter behavior |
| Planned Kagrenac-GUI | Cross-game browse/edit/preview/export workflows | Not implemented as the planned Wraithguard-backed content editor | A second parser, resolver, or asset decoder |

## Current output formats

| Library | Input | Current output | Limits / next gate |
|---|---|---|---|
| Keening | TES3 ESM | Typed TES3 records; lossless raw ESM rewrite; selected semantic JSON; internal binary world cache | Typed JSON is uneven; edited semantic records do not yet universally round-trip to ESM |
| Keening | TES3/OMW save containers | Save metadata descriptors, dependencies, optional thumbnail bytes | Vanilla ESS extraction is best effort; save deltas are not yet applied to the world |
| Keening | TES4 ESP/ESM | GRUP and partial typed records | No feature-complete TES4 writer, FormID editing/remap, or broad record validation |
| Sunder | BSA | Entry streams and extracted original bytes | Format variants and resolver precedence need per-game real archive validation |
| Sunder | NIF | Portable scene/geometry and supported glTF | Block/material/skin/controller/version coverage incomplete; provenance gate on tracked schema/generated declarations |
| Sunder | KF | Supported animation conversion data | Full animation/controller coverage open |
| Sunder | DDS, TGA | PNG for supported input variants | No general claim for every game image encoding; JPEG export is not currently a documented general path |
| Sunder | BIK | OGV through FFmpeg | Optional and platform/backend dependent; MP4 output not established |
| Wraithguard Godot | Keening content + Sunder assets | `.tscn` and `.tres` plus generated asset files in the Godot project tree | Binary `.scn`/`.res`, all resource types, self-contained scene parity and deterministic incremental cache remain open |

## Dependencies and build scope

| Dependency | Used by | Scope and notes |
|---|---|---|
| C++20 toolchain | All native libraries | Platform compiler must support the selected preset and standard library |
| zlib | Keening, Sunder, platform bridge | Compressed plugin records/BSA/NIF paths; Emscripten zlib port for Wasm; SDK-provided/configured version on consoles |
| nlohmann/json | Keening serializers, Sunder scene JSON, selected Godowind APIs | Vendored or system package; third-party license notice applies |
| RapidXML | Existing XML/schema handling | Vendored; build dependency in shared CMake setup |
| TinyGLTF | Sunder glTF writer | Vendored or supplied include; its and incorporated notices apply |
| stb | Sunder image decode | Vendored image routines; notice applies |
| Threads | Sunder and Wraithguard Godot adapter; runtime workers | Platform implementation required where worker code is enabled |
| godot-cpp (Godot 4.3 tag) | Godowind and Wraithguard Godot adapter | Must match target Godot GDExtension API/ABI; not required for portable Keening/Sunder/Wraithguard core |
| FFmpeg | Optional Sunder BIK conversion | Desktop/Termux CLI uses external executable; Android packages configured arm64 shared library; Wasm/console video conversion not established |
| Godot export templates + Android SDK/JDK/signing | Godot package export | Packaging requirement, not a core library dependency; matching SDK tools should be configured |

SDL2, Raylib, SDL_image, SDL_mixer, and ImGui are not current Kagrenac core dependencies. Evaluate them in an independent frontend/platform adapter after proving the target SDK ports.

## Integration risks and refactor order

The planned Godowind decomposition runs alongside the repository reorganization:
Gameplay Runtime owns live gameplay behavior, Gameworld Management owns
Godot-side session/cell lifecycle orchestration, and the Godowind Editor Dock
owns editor-only inspection/bake UI. These are planned modules, not yet a claim
about the current target/source layout; detailed gates are in
[`DEV_V0.1.5.md`](milestones/DEV_V0.1.5.md).

1. **Portable reconstruction:** Wraithguard core should become the sole reusable owner of effective record/asset association, world reconstruction, dependencies, and stream/bake preparation. Preserve Keening and Sunder as the format authorities.
2. **Godot realization:** the optional Wraithguard-Godot adapter should own Godot resources, scenes, coordinates, and Godot serialization. Keep Godot object lifetime/thread constraints explicit.
3. **Minimal bridge:** the GDExtension should validate/marshal calls, invoke Wraithguard/adapter services, load or return Godot values, and report diagnostics. Move current runtime reconstruction only when portable replacements and parity evidence are ready.
4. **Godowind as consumer:** preserve Godowind UI, input, high-level scheduling, and presentation. It should not grow a competing parser, asset resolver, or world reconstruction path.
5. **Shared stream/bake interpretation:** the source policy may differ between streamed and baked operation, but effective game interpretation and dependency resolution must be shared and auditable.
6. **Cache/threading:** establish ownership, stable identity, cancellation, telemetry, and memory bounds before increasing prefetch. Keep portable I/O/decode separate from Godot resource creation.
7. **Other open audits:** game-specific support, rendering gaps, scripting execution policy, and licensing remain tracked in their component/game documents and do not block writing this architecture plan.

## Candidate release gates

- [x] Candidate desktop Godot build/staging, Godot mobile-controls/editor/door smoke checks, project startup, and CTest 15/15 (`44af550`).
- [ ] Android arm64 extension and APK packaging from candidate; install on target Android device to verify interiors, touch controls, audio, storage, and frame behavior.
- [ ] Linux Godot project export; Web target only advertised after Emscripten and Godot Web export succeeds end to end.
- [ ] TES3-only/TES4-only library builds and platform builds that have toolchains available; record unavailable SDKs as unverified.
- [ ] Provenance/redistribution review and clean checkout staging test.
- [ ] No merge/tag promotion until all required gates have evidence and open gaps are accepted.
