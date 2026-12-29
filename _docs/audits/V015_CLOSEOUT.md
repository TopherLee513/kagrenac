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
