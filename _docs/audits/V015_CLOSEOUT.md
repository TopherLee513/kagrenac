# v0.1.5 closeout audit

Reviewed on dev-v0.1.6-alpha at 744811d, with local changes, against the [canonical milestone](../milestones/DEV_V0.1.5.md). The source relocation is present. The reconstruction milestone remains open.

| Area | Evidence in this checkout | Remaining gate |
|---|---|---|
| Keening and Sunder | Family-specific Keening libraries and focused Sunder object targets feed the existing archives. | Exercise installed packages with an independent consumer for each target ABI. |
| Wraithguard | Portable TES3 and TES4 APIs live under `include/wraithguard/core`. The Godot adapter has its own source tree. Family implementation files still share `src/`. | Organize private sources by family and compare stream and bake results from the same load order. |
| Kagrenac-GX | `src/runtime/` splits cell, world, terrain, load, dialogue and video. `runtime_load.cpp` still parses plugins and remaps LAND textures. | Move that game interpretation behind portable APIs before marking the bridge complete. |
| Godowind | Launcher, title, options, pause, map and HUD have dedicated scripts. The main controller still owns gameplay and reconstruction orchestration. The editor plugin builds three docks. | Verify editor exclusions in each export and runtime behavior on desktop and device. |
| Workshop | `src/gui.cpp` dispatches shared command handlers. CLI, TUI and optional GUI exist. | Demonstrate the milestone inspector flow from load order through BSA entry, portable NIF preview and provenance. |
| Build and SDK | The platform prefix contains installed products. Android keeps NDK-specific build inputs. The Web zlib port must be included in the exported CMake target set. | Verify independent consumer configuration and linking, then runtime on each supported platform. |
| Performance and documentation | The milestone lists separate cold/warm timings, memory, threading, and public API contracts. | Source relocation and package output alone cannot establish measurements, device parity or API coverage. |

## Documentation references

This inventory includes historical release notes, architecture references and future plans. Line numbers locate mentions at the audited revision. The canonical milestone owns completion decisions.

- [AGENTS.md](../../AGENTS.md) — 7
- [CHANGELOG.md](../../CHANGELOG.md) — 139, 173, 255, 300, 454
- [README.md](../../README.md) — 21, 24, 25
- [_docs/ARCHITECTURE.md](../../_docs/ARCHITECTURE.md) — 4, 67, 90
- [_docs/ARCHITECTURE_AUDIT.md](../../_docs/ARCHITECTURE_AUDIT.md) — 7, 9, 69, 117, 121
- [_docs/ASSET_PIPELINE.md](../../_docs/ASSET_PIPELINE.md) — 5, 10, 56
- [_docs/CAPABILITY_MATRIX.md](../../_docs/CAPABILITY_MATRIX.md) — 7, 8, 62
- [_docs/CODEX_FULL_PIPELINE_AUDIT_PROMPT.md](../../_docs/CODEX_FULL_PIPELINE_AUDIT_PROMPT.md) — 7
- [_docs/GDEXTENSION_API.md](../../_docs/GDEXTENSION_API.md) — 4, 8, 99
- [_docs/GODOWIND_STREAMING.md](../../_docs/GODOWIND_STREAMING.md) — 3, 9
- [_docs/GOTY_BUILD_PIPELINE.md](../../_docs/GOTY_BUILD_PIPELINE.md) — 5
- [_docs/LOADER_REVIEW.md](../../_docs/LOADER_REVIEW.md) — 25
- [_docs/NAMESPACE_MAP.md](../../_docs/NAMESPACE_MAP.md) — 4, 68
- [_docs/README.md](../../_docs/README.md) — 18, 67
- [_docs/RELEASING.md](../../_docs/RELEASING.md) — 34, 40
- [_docs/WORLD_GENERATION_AND_MODULAR_BUILDS.md](../../_docs/WORLD_GENERATION_AND_MODULAR_BUILDS.md) — 4, 6
- [_docs/audits/BETA_REFACTOR_UI_AUDIT.md](../../_docs/audits/BETA_REFACTOR_UI_AUDIT.md) — 4, 9
- [_docs/audits/WRAITHGUARD.md](../../_docs/audits/WRAITHGUARD.md) — 11
- [_docs/milestones/CONSTRUCTION_SET.md](../../_docs/milestones/CONSTRUCTION_SET.md) — 8, 20
- [_docs/milestones/DEV_V0.1.5.md](../../_docs/milestones/DEV_V0.1.5.md) — 1, 3, 4, 43, 53, 55, 139, 317, 319, 429
- [_docs/milestones/DEV_V0.2.md](../../_docs/milestones/DEV_V0.2.md) — 4, 105
- [_docs/milestones/FALLOUT3.md](../../_docs/milestones/FALLOUT3.md) — 16, 148, 153, 157, 163, 164, 165, 166, 167, 168, 169, 170, 171, 172, 173, 174, 175, 176, 177, 178, 179, 180, 181, 182, 185, 186
- [_docs/milestones/FALLOUTNV.md](../../_docs/milestones/FALLOUTNV.md) — 8, 100, 101, 102, 103, 104, 105, 106, 107, 108
- [_docs/milestones/GODOWIND_EDITOR.md](../../_docs/milestones/GODOWIND_EDITOR.md) — 7, 14
- [_docs/milestones/KEENING.md](../../_docs/milestones/KEENING.md) — 5, 136, 137, 138, 139, 140, 141, 142, 143, 144, 145, 146, 147, 148, 149
- [_docs/milestones/MORROWIND.md](../../_docs/milestones/MORROWIND.md) — 6, 12
- [_docs/milestones/OBLIVION.md](../../_docs/milestones/OBLIVION.md) — 10, 130, 131, 137, 138, 139, 140, 141, 142, 143, 144, 145, 146, 147, 148, 149, 150, 155, 160, 162, 163, 164, 165, 166, 167, 168
- [_docs/milestones/PLATFORM_SUPPORT.md](../../_docs/milestones/PLATFORM_SUPPORT.md) — 40
- [_docs/milestones/ROADMAP.md](../../_docs/milestones/ROADMAP.md) — 8, 10, 12, 39, 105, 124, 134, 167, 311
- [_docs/milestones/SETTINGS_INIT.md](../../_docs/milestones/SETTINGS_INIT.md) — 11
- [_docs/milestones/SUNDER.md](../../_docs/milestones/SUNDER.md) — 5, 10, 24, 92, 133, 135, 136, 137, 138, 139, 140, 141, 142, 144
- [_docs/milestones/TES3_NPC_RENDERING_ANIMATION.md](../../_docs/milestones/TES3_NPC_RENDERING_ANIMATION.md) — 4, 6
- [_docs/milestones/WRAITHGUARD.md](../../_docs/milestones/WRAITHGUARD.md) — 6, 7, 110
- [_docs/milestones/WRAITHGUARD_ENGINE_NEUTRAL.md](../../_docs/milestones/WRAITHGUARD_ENGINE_NEUTRAL.md) — 6, 7
- [_docs/milestones/WRAITHGUARD_TYPES.md](../../_docs/milestones/WRAITHGUARD_TYPES.md) — 60
- [kagrenac/wraithguard/README.md](../../kagrenac/wraithguard/README.md) — 4, 58

## Godot load audit

The configured Godot 4.3 binary loads every direct preload of the main controller independently. A bounded direct script check stalled with the original controller. Function-body isolation narrowed this to `_tes4_color`; replacing its Color8 expression with normalized Color channels allowed the complete controller to pass direct analysis. That source change is applied.

A temporary diagnostic copy subsequently loaded the controller, TES4 world session, MWScript runtime, weather effects and the world scene successfully in sequence. Normal launcher startup still exceeded its timeout. The remaining startup failure is unresolved. Changes to launcher dependency loading were diagnostic only and were not applied to source.

The project and export configuration paths match their staged equivalents. The launcher splash resource carried a stale UID and fell back to its text path. Editor-only resource exclusions were added to export presets but package-content validation remains pending. Full export success and desktop/device runtime behavior are unverified.

## Runtime ownership trace

This source trace was recorded on `dev-v0.1.6-alpha` after the fixes above.
It is an ownership baseline; it does not establish a replacement portable
implementation or streamed/baked parity.

| Step | Current owner and path | Boundary finding |
|---|---|---|
| Runtime creation and user flow | `kagrenac_main.gd` creates `GodowindRuntime`, connects load progress, builds player/UI, and coordinates new game, door transitions, and streamed terrain. `tes4/world_session.gd` handles TES4-family exploration starts and frame-yielding terrain scheduling. | Godowind owns presentation and high-level flow, while its main controller still coordinates data loads and world reconstruction. |
| Plugin setup | Script passes selected plugin names to `load_game` or the TES4 `load_game_for_cell` path. `runtime_load.cpp` and related `GodowindRuntime` methods read and parse plugin records into Keening world data, apply the selected order, build runtime indexes, and report failures/progress. | Parsing and selected-load-order state are behind a Godot-facing GDExtension API, rather than an explicit portable Wraithguard input snapshot. |
| Asset resolution and decoding | `GodowindRuntime` mounts Sunder archives, resolves loose/archive assets, and uses Sunder NIF/image/audio decoders. `wraithguard::prepare_model` also resolves and decodes a model through `sunder::AssetResolver`, preserving source provenance. | There are portable and live paths, but the current runtime still owns asset preparation and cache coordination. Resolver lifetime is synchronous in `prepare_model`; returned scene/provenance is owning. |
| TES3 cell reconstruction | Runtime code and the bake scene builder use Wraithguard `tes3::ModelIndex` and `resolve_cell_content`; runtime still creates Godot mesh, collision, light, sound, marker, and door nodes in the GDExtension. | `CellContent` owns copied cell identity, references, and linked light/sound records, so a resolved result survives source-world mutation. Marker purpose and built-in fallback model selection are shared for live and baked consumers. Debug visibility and Godot realization remain runtime policy. |
| Terrain and TES4-family reconstruction | Wraithguard core has portable TES3/TES4 terrain data builders. `GodowindRuntime` still creates live Godot meshes/collision; `tes4/world_session.gd` chooses center-first tiles and distance LOD. The baked `wraithguard::Pipeline` has its own ordered conversion stages. | Portable terrain descriptions exist, but live and bake orchestration/realization are separate paths and have no recorded output comparison. |
| Cache and worker behavior | `runtime_cache.hpp/.cpp` stores live runtime assets. TES3 plugin parsing and cell asset prefetch expose start/status/finish APIs; workers read/decode portable data while Godot node/resource creation occurs on the main thread. | Prefetch completion is joined by the caller before cell loading. Existing work is not yet a general cancellable, generation-tagged prepared-content API; no bounded realization budget is exposed. |
| TES3 sound intent | `resolve_cell_content` now selects the sound from the placed reference, attached light, or activator and returns its ID, asset path, trigger, distance limits, and volume. Runtime playback consumes this portable intent. | Asset bytes still resolve through the runtime's Sunder integration; portable source/archive provenance and a shared asset-provider input are not yet part of the intent. |
| Failures and script API | `GodowindRuntime` exposes `get_last_error`, load status dictionaries, and progress signals. Godowind presents errors in launcher/loading flow or warnings. Existing registered methods are compatibility-sensitive script-facing APIs. | Errors are mainly strings/dictionaries at this boundary; structured portable content diagnostics exist in Wraithguard model preparation but are not consistently surfaced through the runtime. |

The first migration seam is now an owning TES3 cell-content result. Remaining
work on that seam is to provide an explicit immutable world/load-order snapshot
and asset provider to Wraithguard, attach complete missing-asset diagnostics,
and move Godot resource realization behind the adapter. Keep transition
scheduling, player state, HUD, and input in Godowind. Preserve current runtime
method names until an adapter-backed replacement has parity evidence.

The owning snapshot change was built as part of the complete desktop
`godot-desktop` tree. All 39 registered CTest cases passed, including
`wraithguard_content` and the Wraithguard pipeline smoke test.

## Follow-up audit — 2026-12-30

- The Godowind beta launcher is a separate `export_shell` scene and remains
  outside the default main-scene selection. Its standalone headless launch
  initialized the extension successfully.
- TES3 Keening and GX load-order paths now defer effective index construction
  until all selected layers have been applied. The complete desktop target
  graph built successfully; `keening_tes3_load_order` passed.
- A user visual run found NPC body meshes piled at ground level with a few
  floating parts. Better Bodies' NIFs have many per-shape skin instances; the
  adapter's old single-skin restriction made that path fall back to static
  geometry. The adapter now merges compatible shape skins, remaps vertex bone
  indices, and builds inverse binds in baked model-root space. A synthetic
  Godot 4.3 adapter smoke passed, as did `wraithguard_actor`. Real vanilla
  Morrowind and optional Better Bodies visual checks remain open.
- Retail-data profiling exposed a quadratic TES3 dialogue fallback: each DIAL
  without linked INFO indices scanned the full 29,811-record INFO list. The
  fallback now uses a source-order topic index. In a headless Morrowind,
  Tribunal, and Bloodmoon run, catalog creation took 0.34 seconds, total plugin
  load order 125.6 seconds, and the Census Office cell 162.5 seconds in the
  local `-O0` build. This single run is not the required cold/warm desktop and
  Android profile.
- TES4 plugin/header/archive preparation is asynchronous and mounted BSA count
  dropped from 17 to 4 in the installed Oblivion smoke. The user-observed
  synchronous cell realization path still needs a measured retail run before
  its frame-stall cost is considered resolved.

The optimization checklist in [`DEV_V0.1.5.md`](../milestones/DEV_V0.1.5.md#load-time-and-cell-streaming-optimization)
remains the authoritative backlog for measured cache, I/O, realization, and
platform work. This follow-up does not close v0.1.5 or the broader NPC gate.
