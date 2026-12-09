# Kagrenac roadmap

This is the project-level sequencing document. Component scope and acceptance
checklists live in the linked component milestones; this file records order,
dependencies, and the next concrete gates. A capability is complete only when
its implementation and named verification evidence are recorded.

## Current state

- Current integration line: `dev-v0.1.4-beta`; do not merge development work to
  `main`. Feature work stays on temporary branches until its build and tests pass.
- `dev` is the debug integration branch. `main` is reserved for reviewed release
  candidates. A version tag and release package require an accepted release commit.
- The source modules remain at the repository root. Platform-first build trees
  are being established under `_build/<platform>/<preset>`; installs use
  `_prefix/<platform>` and Godot packages use `_app/<export-platform>`.
- Morrowind/TES3 is the only game runtime with meaningful current coverage.
  TES4-family parsing groundwork is not a claim of complete Oblivion, FO3, or FNV
  support.

## Next concrete steps

1. **Build and export gate** — complete Linux, Android arm64, and Emscripten
   configure/build/install paths; run desktop CTest; export the Godot project
   with matching platform libraries. Record actual commands, failures, and
   artifact locations in [`BUILD.md`](../BUILD.md). Do not label a platform
   verified when only its libraries or its export target built.
2. **Debug/Release separation** — add separate build and install configurations
   per platform. Debug builds compile tests; Release builds omit test targets.
   Ensure each Godot export stages only the matching GDExtension and dependency
   libraries. Verify no Debug-to-Release fallback.
3. **Repository organization** — move C++ subprojects under `kagrenac/`, keep
   Godowind as the Godot project/export shell, isolate `kagrenac-gd`, and keep
   Wraithguard's Godot adapter separate. Move outputs only to `_build`,
   `_prefix`, and `_app`; keep fetched/build dependencies in each build tree.
4. **Portable data path** — complete typed TES3 semantics and load-order
   resolution in Keening, asset/source resolution in Sunder, and record-to-asset
   interpretation in Wraithguard core before adding runtime-only fixes.
5. **Godowind validation** — use the shared Wraithguard path for streamed and
   baked cell content; verify static/NPC placement, collision, markers, light,
   audio, cell transitions, and Android behavior against an installed game.
6. **Vivec consolidation** — make CLI and TUI operations call the shared
   Keening/Sunder/Wraithguard conversion pipeline. Preserve supported portable
   commands when Godot is disabled; add adapters only for enabled targets.

## Target repository layout for v0.1.5

This is the planned source tree after repository organization. It is not the
current tree: source modules still live at the repository root.

```text
<repo-root>/                         # top-level CMakeLists.txt / CMAKE_SOURCE_DIR
├── CMakeLists.txt
├── kagrenac/
│   ├── keening/                     # parser, record models, serializer, tests
│   ├── sunder/                      # archives, asset formats, converters, tests
│   ├── wraithguard/
│   │   ├── core/                    # engine-neutral content
│   │   └── adapters/godot/          # Godot resources and bake output
│   ├── kagrenac-gd/                 # Godot-cpp GDExtension boundary
│   ├── godowind/                    # Godot export shell, scripts, scenes, addons
│   ├── apps/{core,cli,tui,gui}/      # shared app services and user interfaces
│   └── workshop/                    # added when the first real app target exists
├── cmake/                           # shared dependency, target and platform logic
├── scripts/                         # build, stage, verify and export entry points
├── tests/                            # cross-component fixtures and integration
├── _docs/
├── _deps/                            # persistent dependency source/download cache
├── _build/<platform>/<config>/       # each configured tree; FetchContent in _deps/
├── _prefix/<platform>/<config>/      # installed target libraries and binaries
└── _app/<godot-export-platform>/<config>/ # exported Godot packages
```

The root CMake project will add sources from `${CMAKE_SOURCE_DIR}/kagrenac/...`.
For each configure, `CMAKE_BINARY_DIR` is its `_build/<platform>/<config>`
directory. Build-generated dependency state belongs under that tree; downloaded
dependency sources may use the repository `_deps` cache. Install prefixes and
export directories must be explicit and target-scoped.

## Debug and Release contract

- Configure Debug and Release in separate trees/prefixes for every target
  platform. Multi-config generators must pass the selected configuration to
  build, install, and package steps.
- Compile tests only in Debug. Release configuration must omit test targets.
- A Godot Debug export must load only Debug GDExtension/native libraries; a
  Release export must load only Release libraries. Export mode does not select
  the C++ library configuration by itself.
- Verify the staged descriptor and actual loaded file for Linux, Android, and
  Web. Never fall back across configurations when an artifact is missing.

## Component milestones

### Keening — plugin and save data

Detailed checklist: [`KEENING.md`](KEENING.md).

1. **TES3 completeness:** inventory every record/subrecord; preserve unknown
   bytes; finish field semantics, validation, and deterministic load-order
   overrides. Add small independent fixtures for malformed and boundary cases.
2. **Round-trip editing:** complete semantic JSON schemas and versioned binary
   interchange, then create/update/delete records, references, flags, and
   masters while preserving IDs and reporting lossy operations.
3. **Save and script data:** finish bounded `.ess`/`.omwsave` inspection and
   MWScript grammar/source editing. Keep script execution outside Keening.
4. **TES4 family:** after the TES3 regression gate, complete Oblivion container,
   FormID/master mapping, group, record, and writer semantics; then implement
   FO3 and FNV differences behind separate game contexts.

**Gate:** TES3 base masters and representative plugins pass parser, serializer,
load-order, malformed-input, and real-install checks; public headers remain
engine-neutral.

### Sunder — archive and asset data

Detailed checklist: [`SUNDER.md`](SUNDER.md).

1. **Archive resolver:** define precedence for archives and loose files; verify
   BSA versions, path normalization, duplicates, corruption bounds, extraction
   safety, provenance, and concurrent stream lifetime.
2. **Morrowind asset coverage:** expand NIF/KF scene, material, texture, skin,
   controller, collision, and animation support using independent fixtures;
   retain actionable unsupported-block diagnostics.
3. **Media outputs:** verify DDS/TGA/other used image variants and BIK-to-OGV
   output, including Android's actual encoder and playback path. Keep MP4
   optional and record codec/license requirements.
4. **TES4-family assets:** measure real Oblivion, FO3, and FNV BSA/NIF variants
   before sharing or adding game-specific decoders.

**Gate:** deterministic conversion fixtures, real archive smoke checks, and
source provenance survive every output; Keening and Godot remain optional.

### Wraithguard core — portable content

Detailed checklist: [`WRAITHGUARD.md`](WRAITHGUARD.md); value types:
[`WRAITHGUARD_TYPES.md`](WRAITHGUARD_TYPES.md).

1. **Stable portable values:** finish common vectors, transforms, bounds,
   identifiers, diagnostics, provenance, and explicit coordinate/unit rules.
2. **TES3 interpretation:** resolve ordered Keening records to Sunder assets;
   expose cells, references, transforms, terrain, collision, lighting, audio,
   animation/effects metadata, dependencies, and missing-content diagnostics.
3. **Shared consumption:** expose the same deterministic interpretation to
   streaming, baking, Vivec, and future adapters. Keep cache keys tied to game,
   ordered plugins, source assets, and decoder version.
4. **Game adapters:** add TES4-family interpretation only as Keening and Sunder
   provide verified inputs; do not place game-specific fields in common types.

**Gate:** portable tests prove identity, transforms, overrides, provenance,
dependency resolution, diagnostics, determinism, and Godot-free public headers.

### Wraithguard Godot adapter

1. Keep all `godot-cpp` types and Godot resource creation in the adapter.
2. Translate portable meshes, materials, textures, terrain, lights, collision,
   audio references, animation, and scenes to Godot resources.
3. Share bake preparation with Vivec and the EditorPlugin; keep serializers and
   Godot-specific coordinate conversions here.
4. Verify streamed and baked output use the same portable interpretation and
   retain manifests, provenance, and deduplication.

**Gate:** desktop, Android, and Web adapter builds consume the same core API;
Godot exports contain the matching adapter/extension library.

### Godowind / `kagrenac-gd` — Godot runtime

Detailed runtime checklist: [`MORROWIND.md`](MORROWIND.md); EditorPlugin:
[`GODOWIND_EDITOR.md`](GODOWIND_EDITOR.md); NPC work:
[`TES3_NPC_RENDERING_ANIMATION.md`](TES3_NPC_RENDERING_ANIMATION.md).

1. **World stability:** verify CELL references and static meshes, prison ship,
   collision visibility/debug toggles, terrain/water bounds, and cell-radius
   streaming on a real Morrowind install.
2. **Environment:** complete TES3 REGN weather selection, lighting/fog/day-night
   transitions, sky, water, sound emitters, and missing asset diagnostics.
3. **Actors:** integrate the Wraithguard player profile for gender-specific
   race values and birthsign selection; then finish attribute/skill calculations,
   NPC/body-part rig assembly, equipment, animation, and cell lifecycle.
4. **Loading/performance:** move bounded I/O and decode off the frame-critical
   path, show cancellable progress, cache portable data with invalidation, and
   measure cold/warm loads and memory before widening prefetch.
5. **UI organization:** retain the main scene as composition root; split launcher,
   world/cell, player, HUD, loading, pause, and options ownership into focused
   scenes/scripts without changing script-facing API names.
6. **Save/runtime behavior:** implement save/load only after stable actor,
   inventory, cell, and settings state contracts exist.

**Gate:** Godot editor import and export are error-free; desktop and Android
runtime checks verify world loading, input, audio, and frame-safe transitions.

### Vivec — CLI, TUI, and GUI orchestration

Detailed current commands: [`vivec/README.md`](../../vivec/README.md); future
editor: [`CONSTRUCTION_SET.md`](CONSTRUCTION_SET.md).

1. Stabilize workspace, load-order, plugin inspection, asset index, and
   conversion commands with explicit diagnostics and machine-readable results.
2. Have CLI, TUI, and desktop GUI call one shared application/pipeline layer;
   do not duplicate parsers, resolver precedence, or bake policy.
3. Preserve portable Keening/Sunder features when Godot is disabled. Load
   Wraithguard and its target adapter only for the requested operation.
4. Add progress, cancellation, resumable asset jobs, and output manifests.
5. Version/rename the CLI and GUI surfaces to Kagrenac only with compatibility
   entry points for existing scripts.

**Gate:** portable CLI tests, TUI command parity, and target-specific bake smoke
tests all exercise the same operation layer.

### Kagrenac Workshop — Construction Set successor

Detailed scope: [`CONSTRUCTION_SET.md`](CONSTRUCTION_SET.md).

1. Prototype a desktop shell with Game/Plugin Order, plugin header/details, and
   BSA browser using Raylib/SDL2 and ImGui only after dependency feasibility is
   confirmed.
2. Add Sunder-backed asset preview for one supported static NIF and show source
   archive/provenance.
3. Add Keening record inspection and lossless edit/export for verified TES3
   record families.
4. Reuse the Wraithguard bake pipeline for preview and project output.

**Gate:** the first vertical slice opens a real load order, selects a BSA entry,
previews a supported model, and reports unsupported data without duplicating
Keening/Sunder code.

### Build and platform modularization

Detailed platform checklist: [`PLATFORM_SUPPORT.md`](PLATFORM_SUPPORT.md).

1. Complete Debug/Release isolation and platform-scoped dependency/install
   layouts before moving source directories.
2. Make game selection an independent build axis. TES3-only builds must omit
   TES4/FO3/FNV implementations; share low-level formats only where measured.
3. Verify Linux, Android, and Web configurations with their own toolchains.
4. Attempt Wii U, PS3, and original Xbox only with working SDK toolchains; record
   compile, link, install, and hardware results separately.
5. Keep console support notes in platform documentation, not as product claims
   in general READMEs. Never claim hardware compatibility from a cross-compile.

**Gate:** clean checkout configure/build/install/export and a downstream consumer
work for each claimed platform/configuration pair.

## Game support sequence

1. **TES3 / Morrowind:** complete the shared parser, asset, world, actor, and
   runtime gates above. Preserve the current vertical slice while broadening
   verified coverage.
2. **TES4 / Oblivion:** complete parser/writer and BSA/NIF coverage, then add
   Keening and Wraithguard worldspace/CELL/LAND interpretation, then a separate
   Godot game module.
3. **Fallout 3:** establish its own FormID/master semantics and asset variants;
   reuse only verified shared TES4-family formats.
4. **Fallout: New Vegas:** implement its overrides/record differences and
   validate its archives and NIFs separately.
5. **Cross-game conversion:** only after source/target schemas and semantic
   mappings exist. Shared containers alone do not make ESM conversion safe.

## Deferred systems

- **Multiplayer:** first define a supported co-op scope, authority model, and
  synchronization model after actor, cell, and save contracts stabilize. Keep
  transport optional and outside Wraithguard content types.
- **Scripting runtime:** Keening owns parse/edit/serialize; portable execution
  semantics belong behind an optional Wraithguard runtime interface; Godowind
  hosts the Godot integration. Do not import OpenMW wholesale.
- **Full plugin editor/BSA creator:** build after the Workshop vertical slice and
  lossless TES3 writer gates; do not advertise cross-game conversion before
  semantic mappings are tested.

## Detailed checklists

- [Keening](KEENING.md)
- [Sunder](SUNDER.md)
- [Wraithguard core and adapter](WRAITHGUARD.md)
- [Wraithguard portable types](WRAITHGUARD_TYPES.md)
- [Morrowind runtime](MORROWIND.md)
- [Godowind EditorPlugin](GODOWIND_EDITOR.md)
- [NPC rendering and animation](TES3_NPC_RENDERING_ANIMATION.md)
- [Morrowind settings initialization](SETTINGS_INIT.md)
- [Vivec/Kagrenac Workshop](CONSTRUCTION_SET.md)
- [Platform support](PLATFORM_SUPPORT.md)
- [Oblivion](OBLIVION.md), [Fallout 3](FALLOUT3.md), and [Fallout: New Vegas](FALLOUTNV.md)
- [Feature branch verification gate](FEATURE_BRANCH_GATE.md)

Historical tags, branch summaries, and release notes belong in
[`CHANGELOG.md`](../../CHANGELOG.md). Do not copy old branch checklists or
verification logs into this active roadmap.
