# GODOWIND EDITOR

The EditorPlugin is a Godot-facing consumer. Plugin/asset interpretation and
portable bake preparation should be shared through Keening, Sunder, and
Wraithguard; Godot resource creation and project serialization belong to the
Wraithguard-Godot adapter. Keep editor controls and Godowind UI here. See the
planned [`dev-v0.1.5` boundary](DEV_V0.1.5.md).

During the repository reorganization, keep this Editor Dock an editor-only
module, separate from Gameplay Runtime and Gameworld Management. It should
request shared bake/export operations and present progress/results; it should
not own a second world builder or become a runtime dependency. Track the
three-way Godowind split in the
[`dev-v0.1.5` milestone](DEV_V0.1.5.md#godowind-module-split-during-repository-reorganization).

All items are initially unchecked. Mark complete only with implementation and verification evidence.

## Beta launcher prototype

`kagrenac/godowind/export_shell/scenes/launcher_beta.tscn` is an isolated
prototype based on the supplied Godowind launcher design. It remains separate
from the default `launcher.tscn` until UI and real-install gameplay checks pass.
Its root emits game, master-path, plugin-scan, selection, launch-request, and
completion signals. It can receive the game's runtime with `set_runtime()` or
create a local `GodowindRuntime` for standalone preview. Plugin discovery and
header inspection use GX, and selected plugins load through the TES3 or
TES4-family asynchronous GX APIs where available. The button currently verifies
plugin loading; scene and gameplay handoff remain the main controller's job.

## Dock

- [x] Resizable scrollable tabbed dock (Godot's dock sizing plus a scrollable Game & Load Order tab)
- [x] Runtime launcher restores or discovers the Data Files path at startup
- [ ] Complete dock workspace settings
- [x] Game/Load Order tab or separate tabs
- [ ] Master dependency validation
- [ ] Enable, disable and reorder plugins
- [x] Persist launcher game and install path in the user configuration
- [ ] Complete persistent dock workspace settings
- [ ] Progress, cancellation and diagnostics
- [ ] Review `kagrenac_main.gd` responsibilities and split loading, workspace, and background tasks into focused scripts where ownership is clear
- [ ] Keep orchestration in the main scene script and verify startup, cancellation, and error reporting after the split
- [ ] Loading-screen layout for wide displays with splash art beside a contextual hints/details panel

## Runtime build tools

- [x] Launcher Build tab exports the selected load order to `Kagrenac.km`.
- [x] Bake interior and exterior CELL scenes beneath runtime `user://data_files`.
- [x] Bake exterior LAND scenes to a separate runtime terrain output.
- [x] Clear runtime bake data only after an explicit confirmation.
- [x] Disable competing build actions while the selected load order is read and restore controls on handled failure/completion.
- [ ] Verify export, CELL/terrain output loading, and cache clearing in a Godot runtime with real game data.

## Terrain

- [x] Morrowind exterior grid center and radius selection
- [x] Save streamed LAND meshes as compressed Godot ArrayMesh resources and a reusable region scene
- [ ] Vertices, normals, UVs, indices and tangents
- [ ] LAND textures and materials
- [ ] Collision
- [ ] Optional water and LOD
- [ ] Optional cell PackedScenes
- [ ] Missing VHGT fallback
- [ ] Adjacent cell seams
- [x] Refuse to overwrite an existing mesh or region scene; incremental update/replace remains planned
- [ ] Verify streamed and baked terrain

## Media

- [x] Discover loose Data Files folders and `.bsa` archives
- [x] Per-category loose-file copy and selected-BSA entry copy
- [x] Copy Music
- [x] Copy Sound
- [x] Copy audio files directly from BSA entries through Sunder's archive stream
- [x] Convert selected BIK videos to OGV through Sunder when its FFmpeg backend is available (real-install playback remains unverified)
- [x] Convert DDS textures to PNG through Sunder; other image formats remain planned
- [x] Copy Icons, Splash and BookArt folders (conversion remains open)
- [ ] Convert NIF meshes
- [ ] Resolve mesh textures and materials
- [ ] Collision extraction
- [ ] KF animations
- [x] Preserve relative paths for loose and archived files
- [x] Route Godowind media output to `res://data_files/<game-id>/`; expanded archive entries go under the archive filename and original BSA files under `archives/`
- [ ] Record source archive/file provenance
- [ ] Cross-archive deduplication
- [ ] Skip unchanged assets
- [ ] Shared Vivec pipeline
- [ ] Verify Godot output

## Environment effects

- [x] Provide an optional enhanced environment setting for fire, water,
  grass detail, rain, and sky shaders.
- [ ] Verify visuals and performance on desktop and Android renderers.

## Android runtime

- [x] Default Android to the Compatibility renderer in the project configuration
- [ ] Verify device renderer options and document restart or re-export requirements
- [x] Add a small Android interior ambient and directional light floor for cells that render nearly black
- [x] Add virtual movement stick, drag-to-look, Jump, Use, and Pause controls on touch devices
- [ ] Verify interior lighting, controller input, and touch hit areas on the target Android device

## Verification log

| Commit | Build/test evidence | Status or blocker |
|---|---|---|
| `feature/editor-dock-expansion` | `cmake --build --preset godot-desktop --parallel 2`; `ctest --preset godot-desktop` (12/12); Godot 4.3 headless `addons/godowind/tests/editor_dock_smoke.gd` | Scrollable Game & Load Order tab, with the status panel kept visible. Terrain controls remain in this tab pending the terrain feature. |
| `feature/editor-terrain-baking` | `cmake --build --preset godot-desktop --parallel 2`; `ctest --preset godot-desktop` (12/12); Godot 4.3 headless dock/bake smoke check | Added Terrain tab and compressed per-grid ArrayMesh resources plus `terrain_region.tscn`. Synthetic mesh save/reload, outside-project path rejection, and overwrite refusal pass. Real Morrowind streamed-versus-baked visual/material/collision parity remains unverified. |
| `dev` integration | `cmake --build --preset godot-desktop --parallel 2`; `ctest --preset godot-desktop` (13/13); `git diff --check` | Canonical `data_files/<game-id>` routing, source BSA copies, plugin-scoped baked CELL scenes, and asset-byte prefetch are integrated. Godot CLI is unavailable here, so editor smoke checks were not rerun after these changes. Full Godot import validation, source provenance manifests, cross-archive deduplication, real BIK playback, and non-DDS image conversion remain open. |
| `feature/android-rendering-touch` | Android debug APK signed/verified and contains arm64 Godowind plus FFmpeg; `ctest --preset godot-desktop` (14/14); Godot 4.3 `mobile_controls_smoke.gd`, `editor_dock_smoke.gd`, and headless startup pass | Added Android Mobile renderer default, Android interior fill lighting, renderer preference controls, and virtual touch movement/look/jump/use/pause. Android hardware visuals, Vulkan support, and touch interaction still need device verification. |
| `feature/runtime-user-data-bakes` (`ca8de84`) | Source review confirms Build tab export, CELL/terrain scene baking, confirmation-protected cache clearing, and progress display; operations now disable the other build buttons during load and bake. `git diff --check` passed; no Godot runtime test was run for this checkpoint. | File output, reloading baked scenes, and cache deletion still need an in-game-data runtime check. Cancellation is not implemented. |
