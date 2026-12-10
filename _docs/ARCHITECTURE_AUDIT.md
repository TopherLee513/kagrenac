# Pipeline architecture audit and implementation plan

![Kagrenac architecture: data, assets, libraries, engines, and target platforms](architecture/kagrenac-pipeline.svg)

This audit follows the source files from game install and plugin selection through runtime or bake output. It documents current ownership and known overlap, then lays out the order to close gaps without creating a second parser or asset pipeline in each frontend.

For the verified output/dependency matrix and release gates, see
[`CAPABILITY_MATRIX.md`](CAPABILITY_MATRIX.md). Per-library completion checklists
are maintained in `milestones/KEENING.md`, `milestones/SUNDER.md`, and
`milestones/WRAITHGUARD.md`.

## Current end-to-end paths

### Streamed Godowind runtime

1. `godowind/editor_shell/scripts/launcher.gd` and `kagrenac_main.gd` collect game path, game id, selected plugins, and user settings.
2. `GodowindRuntime::load_game()` uses Keening for plugin/master parsing and effective `WorldData`; the loader currently performs some orchestration inside `godowind/src/runtime.cpp`.
3. Godowind mounts selected archives and resolves loose files through Sunder-backed streams. Model and asset associations are prepared through Wraithguard.
4. `wraithguard::tes3::resolve_cell_content()` joins CELL references to typed object data. Godowind creates the Godot nodes, physics, markers, lights, and audio players.
5. GDScript owns high-level interaction, movement, UI, world clock/weather orchestration, and the cell-traversal policy. Native code exposes plugin/world queries, asset reads, decoding and node construction.

### Baked and hybrid projects

Vivec orchestrates the requested operation. Keening parses plugin data; Sunder reads and converts requested assets; Wraithguard core builds portable views and the Godot adapter writes resources, per-cell scenes, and project layout. Godowind's editor dock owns the user-facing project-copy/bake controls. Outputs are game-scoped below `res://data_files/<game-id>/`; loose files preserve Data Files-relative paths, BSA expansion is scoped by archive name, and plugin-derived scenes are scoped by plugin.

The primary risk is two frontends making independent copies of the same policy. Archive scanning/extraction and CLI conversion belong to Sunder/Vivec. Project staging belongs to the Godot adapter/deployment target. The runtime should read assets through one documented resolver policy and should not stage duplicates into a second project tree.

### Source trace for the current Godowind path

| Stage | Current source entry points | Observed responsibility |
|---|---|---|
| Launcher/settings | `godowind/editor_shell/scripts/launcher.gd`; `kagrenac_main.gd::_ready`, `_refresh_plugins`, `_start_game` | Collect install path/load order and call the runtime; avoid adding format parsing here |
| Plugin session | `godowind/src/runtime.cpp::load_game`, `load_plugin`; Keening `Plugin`/TES3 parser APIs | Select masters, parse plugin records, reset runtime-owned caches |
| Runtime asset lookup | `GodowindRuntime::open_asset_stream`, `mount_all_bsas`; `sunder/src/asset_resolver.cpp::build/resolve/read` | Runtime BSA/loose lookup currently coexists with the reusable Sunder resolver; parity is a concrete audit target |
| Portable cell join | `GodowindRuntime::load_cell_into`; `wraithguard::tes3::resolve_cell_content` | Wraithguard associates CELL references, object records, and model paths before native Godot realization |
| Resource realization | `runtime.cpp::load_cell_into`, `load_terrain`; Wraithguard `Pipeline::run` and `SceneBuilder` | Runtime creates Godot meshes, collision, lights and audio; adapter creates baked resources and scenes |
| Exterior prefetch | `GodowindRuntime::start_cell_asset_prefetch`; `kagrenac_main.gd::_stream_exterior_grid`, `_process` | Worker reads NIF bytes; Godot resource/node creation remains on main thread; current scheduling may wait for/serialize work |
| Player/UI | `tes3/player.gd::_physics_process`; `pause_menu.gd`; `kagrenac_main.gd::_input`, `_physics_process`, `_process` | Controller handles movement/footsteps; root coordinates input, cell transitions, pause, weather and time |
| Project staging | `godowind/CMakeLists.txt::godowind_project` and install rules; `_godot/project.godot` | CMake stages a runnable project; Godot's platform export/signing step remains a separate operation |

## Responsibility boundaries

| Layer | Owns | Must not own |
|---|---|---|
| Keening | Plugin/save containers, TES record decoding, typed records, load-order and override semantics | Godot, rendering, archive decompression, asset conversion |
| Sunder | BSA/loose-file streams, asset path/provenance, NIF/KF/image/audio/video parsing and conversion | Plugin record semantics, CELL/reference meaning, Godot scene policy |
| Wraithguard core | Effective game-content views, record-to-asset association, portable actor/cell data, canonical transforms | File-format parsing already owned by Keening/Sunder, editor widgets, Godot node lifecycle |
| Wraithguard Godot adapter | Portable-to-Godot resource/scene conversion, bake serialization and project output layout | Live gameplay, menu orchestration, a parallel asset resolver |
| Godowind GDExtension/runtime | Godot-facing bridge, high-throughput runtime reads/decodes, Godot resource/node realization, native diagnostics | Editor UI layout, input mapping, feature policy that can be expressed portably |
| Godowind GDScript | Launcher/dock/menu, movement/input routing, pause flow, clock/weather orchestration, cell scheduling and presentation | Binary parsing, BSA decompression, NIF byte decoding, duplicate record indexes |
| Vivec | CLI/TUI and batch-job orchestration; optional desktop frontend | Independent copies of parser/converter implementations |
| Planned Kagrenac's Workshop (`Kagrenac-GUI`) | Wraithguard-backed record/asset visualization and inspection; shared workflow services from `vivec-core`; optional Godot adapter for Godot baking/export | Private ESM/ESP parsers, BSA readers, NIF/DDS decoders, or duplicate asset-resolution and conversion policy |

## Findings: gaps and overlap to manage

### Current code concentration

- `godowind/src/runtime.cpp` owns plugin load orchestration, archive mounting, model resolution, decoding, runtime node creation, cache lifecycle, and inspection dictionaries. Its responsibilities are coherent at the Godot boundary but the file is large enough to slow iteration and encourage duplicate helpers. Split by stable responsibilities only after behavior is covered: runtime load-order/session service, cell realization, audio/media playback, terrain realization, and diagnostic/inspection projection. Keep `GodowindRuntime` as the facade.
- `kagrenac_main.gd` coordinates launcher, title flow, videos, options, gameplay, cell streaming, weather and UI. Movement is already in `TES3Player`; loading presentation, inspection HUD, clock rules, weather rules, door transitions, and launcher have separate scripts. Keep it as a thin composition root and extract pause/options flow and world-cell scheduling if those units grow. Do not push UI state into C++ just to reduce line count.
- Runtime and baked paths both resolve model/asset references. Wraithguard should own the portable association and precedence rules; each consumer may adapt returned paths/streams, but should not independently reinterpret record fields.
- Runtime BSA mounting and `sunder::AssetResolver` need shared fixtures for case-insensitive lookup, loose-file precedence, plugin/master BSA order, ambiguity and failure reporting. A single policy document and parity tests should prevent the CLI and runtime from diverging.

### Cell streaming and cache plan

Current code caches decoded NIF meshes and LAND textures and can read unique cell NIF byte streams on a worker. Godot objects are still created on the main thread. That removes some I/O stalls but is not a measured, bounded asynchronous scene pipeline yet.

Implement in this order:

1. **Stable identity and telemetry:** key entries by game id, normalized asset path, active plugin order/content identity, and source version/provenance. Record cold/warm read/decode/realize durations, bytes and cache hits for one interior and adjacent exterior cells.
2. **Bounded source-byte cache:** let workers perform file/BSA reads and decompression only. Give each request a cancellation token and cell generation id; discard stale results after a cell change or plugin switch. Do not share an archive handle concurrently unless its API explicitly supports it.
3. **Portable decode cache:** move expensive CPU-only decoding to Sunder/Wraithguard-owned values where the decoder has no Godot object dependency. Cache decoded geometry/material/image buffers with byte budgets and LRU eviction. Do not keep both unlimited compressed bytes and decoded copies.
4. **Main-thread realization queue:** create Godot resources and nodes on the main thread in time-budgeted batches. Prioritize the player cell, the next likely neighbor in movement direction, then other surrounding cells. Cancellation must not leave partial collision or duplicate nodes.
5. **Cell residency policy:** retain the current cell plus adjacent visible/collision cells; unload distant cells after the replacement is ready. Cache portable/baked scene data on disk only with a versioned key covering plugin load order, asset provenance, game scale, and converter version.
6. **Predictive prefetch:** use current cell, velocity, terrain grid, and transition destinations. Coalesce requests for a cell and prioritize cell transitions. Do not block the render thread to join an in-progress prefetch; expose readiness and let the scheduler defer or use a loading fallback only when necessary.
7. **Memory/performance gates:** benchmark cold and warm runs on desktop and Android, then set platform-specific budgets. Validate seams, collision handoff, doors, weather, and save identity during cell unload/reload. Console budgets must be independently measured.

### Godot packaging and platform limits

The repository has desktop, Android, and experimental Godot Web extension presets and an `_godot` project. A Godot editor project that opens successfully is distinct from an exported package. CMake export targets should invoke the installed matching Godot editor's headless `--export-release` only after the corresponding extension is staged, and should document prerequisites for Android SDK/build-tools/signing and Web export templates. Android and desktop extension builds must coexist in the project's `addons/godowind/bin/` under platform-specific descriptor paths; never overwrite one architecture with another. FFmpeg is optional and must be packaged only where an ABI-compatible redistributable backend is built and configured.

`library-wasm` is an Emscripten library build. It does not establish that a Godot Web GDExtension can be loaded. The `godot-wasm` preset and Godot Web export require an API/ABI-compatible Godot Web build, correct side-module settings, browser filesystem input, and deployment headers for threaded builds. Prove the core library build first, then add browser file access and a minimal Web consumer before advertising a full game export.

Console presets currently target portable libraries. Wii U, PS3, and Xbox-family compilation/linking needs a separately compatible C++ standard library, zlib, exceptions/RTTI policy, and platform asset/audio/window/render adapters. SDL2 may be a candidate where the SDK port supports it; Raylib is also only a candidate until verified on each SDK. Do not add FFmpeg, SDL_image, or SDL_mixer to portable core libraries by default. Implement narrow platform media backends only after a desktop reference frontend proves which formats are required.

## Prioritized implementation plan

1. **Land tested predecessors:** finish and merge `godowind-world-exploration` into `dev`, then build a gameplay milestone from that updated tip. Complete one isolated child branch at a time; merge tested feature children into the milestone, then promote the milestone to `dev` after its full gate. The current milestone now contains runtime interaction, audio hooks, and pause/debug menu work. Follow the [branch and version policy](milestones/ROADMAP.md#branch-and-version-policy); do not merge into `main`.
2. **Stabilize interaction/runtime:** test doors, locked doors, misc inspection, footsteps, door sounds, world time and pause/resume against a real install. Add synthetic tests for sound-record resolution, cache invalidation, and local-vs-transition door behavior. Record audible/visual checks separately from headless checks.
3. **Cell scheduler and cache:** establish telemetry and memory budgets, then implement cancellation/coalescing and portable decode caches. Keep cell scheduling in a dedicated GDScript service and native workers limited to thread-safe file/decode tasks.
4. **Modularize orchestration:** extract a cell streamer, pause/menu controller, and runtime diagnostics view from `kagrenac_main.gd`; split the native runtime behind facade-owned services only where APIs are independently testable.
5. **Godot export pipeline:** finish desktop staging and export first; then Android APK with required SDK/signing inputs; then validate a non-threaded Web package, followed by an explicit threaded build if Godot's export/runtime requires it. Validate the project after clean checkout so generated `.godot` cache is not a hidden dependency.
6. **Complete Morrowind data/runtime:** follow [MORROWIND.md](milestones/MORROWIND.md) from record fidelity and real-install assets through NPC/player/inventory, maps, gameplay, save deltas, and release gates.
7. **Oblivion, then Fallout 3/New Vegas:** follow their separate checklists; prove format-family abstractions with fixtures before sharing record assumptions. Reuse BSA/asset infrastructure only where format behavior matches.
8. **Kagrenac's Workshop (`Kagrenac-GUI`):** build a desktop viewer over Wraithguard's effective plugin and resolved asset content, and reuse `vivec-core` inspection/conversion workflows. Add optional Wraithguard Godot adapter integration for baking and Godot package export. Then add plugin conflict/record-edit operations with preview and round-trip fixtures. Add Android and Oblivion/FO3/FNV only after their UI/platform and game-library gates pass.
9. **Consoles:** only after core APIs and a desktop test frontend are stable, bring up one SDK/platform at a time. Prove compile, link, package, and hardware execution separately; use SDL2/Raylib candidates only after native portlibs are verified.

## Licensing and reference-use audit

The checked provenance inventory identifies no OpenMW or NifSkope engine implementation files among the reviewed tracked paths, but this is not proof of historical line-by-line independent authorship. Existing comments cite OpenMW for format behavior. The tracked NifTools `nif.xml` and generated declarations have GPL-3.0 provenance risk and require resolution before redistribution. The project rule is stricter going forward: OpenMW, NifSkope, and NifTools are reference material only. Do not copy their code, generated declarations, schemas, or implementation fragments into new Kagrenac source. Implement against independently written format notes and original synthetic fixtures; record provenance for every third-party addition. See [PROVENANCE.md](PROVENANCE.md).

## Full-pass Codex prompt

Use the dedicated [pipeline audit prompt](CODEX_FULL_PIPELINE_AUDIT_PROMPT.md) for a file-by-file, test-driven review. It includes the reference-only requirement, library boundaries, runtime and bake paths, cache profiling, platform/export distinction, and evidence format.
