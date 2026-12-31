# Kagrenac architecture

Kagrenac separates game-data interpretation from engine realization. The
`dev-v0.1.5` plan formalizes this boundary and moves reusable reconstruction
work out of Godowind's runtime implementation.

## Data-to-engine path

```mermaid
flowchart LR
  Files[Game files] --> K[Keening: plugin records and game semantics]
  Files --> S[Sunder: archives and decoded assets]
  K --> W[Wraithguard core: portable reconstructed content]
  S --> W
  W --> A[Wraithguard-Godot adapter: Godot representation and resource output]
  A --> GDE[Kagrenac-GX: minimal native Godot bridge and loading]
  GDE --> GW[Godowind project]
  GW --> GR[Gameplay Runtime: player and live game systems]
  GW --> WM[Gameworld Management: session, cells, streaming]
  GW -. editor only .-> ED[Godowind Editor Dock: inspect and bake]
  W --> V[Workshop CLI/TUI and other portable consumers]
  W -. future adapters .-> P[Proteus and other Godot-compatible targets]
```

The intended direction is `Keening + Sunder → Wraithguard core →
Wraithguard-Godot adapter → Kagrenac-GX → Godowind`. Godowind remains the
Godot-facing game and editor experience. A future Proteus target may reuse
Wraithguard's prepared content and Godot-compatible adapter methods without
requiring Kagrenac's reconstruction policy to live in Godot runtime code.

## Ownership

| Layer | Owns | Must not own |
|---|---|---|
| Keening | ESM/ESP containers, record decoding, game-specific record meaning, load order, overrides, serialization | Asset decoding, engine objects, rendering policy |
| Sunder | BSA and loose-file access, asset provenance, bounded NIF/KF/image/audio/video decoding and portable conversion. The beta layout splits this into `sunder-archive` (`.bsa` and loose Data Files), `sunder-mesh`, `sunder-image`, `sunder-video`, and `sunder-audio`. They still produce `libsunder.a`. Handlers autodetect format and version from headers. Fallout 3 and New Vegas share the TES4-family path | Plugin semantics, world/gameplay interpretation, Godot nodes |
| Wraithguard core | Reconstructing effective game content from Keening and Sunder; cells, references, actors, dependencies, transforms, diagnostics, and stream/bake plans | Godot headers, `godot-cpp`, scene-tree lifecycle, platform UI |
| Wraithguard-Godot adapter | Godot-aware realization of Wraithguard output: Godot resources/scenes, coordinate conversion, Godot serialization, and adapter-facing load requests | Duplicating game interpretation, plugin parsing, or Sunder decoders |
| Kagrenac-GX (GDExtension) | Thin ABI bridge: expose stable calls/types, validate and marshal inputs, invoke the adapter, return resources/results/errors, manage Godot object lifetime | Reconstructing cells/worlds, choosing game semantics, scanning plugins or archives, duplicating caches/resolvers |
| Godowind Gameplay Runtime | Player/gameplay behavior and live Godot gameplay presentation, using portable Wraithguard rules/content where available | Plugin parsing, asset decoding, or shared world reconstruction |
| Godowind Gameworld Management | Godot-side game session and world lifecycle orchestration: load requests, cell/terrain scheduling, transitions, and prepared-content handoff | Reimplementing Keening/Sunder/Wraithguard interpretation or the Godot adapter's resource realization |
| Godowind Editor Dock | Editor-only workspace, inspection, bake/export, and runtime-bake management UI using shared library/adapter APIs | Exported-game gameplay code, private parsers, or duplicate conversion/reconstruction |
| Godowind project | Scenes, assets, input/UI composition and packaging for the above modules | Binary parsing, archive/NIF decoding, or substantial reusable world reconstruction |
| Workshop CLI/TUI (currently shipped as `vivec`) and portable applications | CLI/TUI/GUI workflow, progress, cancellation, output selection, and invocation of shared services | Parallel parser, resolver, or reconstruction implementations |

Wraithguard is **Godot-aware but not Godot-reliant**: it may expose an optional
Godot adapter and describe target capabilities, but its core builds and runs
without Godot headers, libraries, or an initialized engine. Portable
reconstruction results must remain consumable by a non-Godot application.

## Runtime and bake behavior

Streamed, baked, and hybrid paths must share Wraithguard's interpretation of
the selected load order. Wraithguard resolves records and asset dependencies
and prepares deterministic portable content. The adapter realizes that content
as Godot objects or serialized resources. Kagrenac-GX provides the narrow
Godot call boundary and loads or returns those results. Godowind requests work
and presents it; it should not rebuild the interpretation independently.

Godot object creation and scene-tree mutation remain on the Godot side of the
adapter/extension boundary and obey Godot thread rules. File access, record
resolution, asset decode, dependency tracking, cache identity, and world
reconstruction should be reusable portable operations wherever their inputs
and outputs permit it. Engine-specific rendering, physics, audio playback, UI,
and input remain target behavior.

Quest progress follows the same separation: the Godowind `KagrenacQuestStateStore`
holds game-neutral stage, journal-entry, objective, variable, and status data.
Game-specific TES3 MWScript or TES4-family quest adapters interpret plugin
conditions and commands, then update that store. TES3 currently uses the store
for journal stages and entries; TES4/FO3/FNV integration and gameplay Save/Load
remain open. Its state snapshot is versioned independently from each game's
plugin and script formats.

During the v0.1.5 repository reorganization, decompose the current extension
and EditorPlugin responsibilities into three independently owned Godowind
areas: **Gameplay Runtime**, **Gameworld Management**, and the editor-only
**Godowind Editor Dock**. Keep portable game rules and reconstruction in
Wraithguard; these Godowind areas own Godot-facing behavior and orchestration.
Their code/build separation can be implemented alongside source relocation,
with exported-game builds excluding editor-only dock code. Preserve existing
Godot class names and entry points through compatibility facades while the
modules move.

## Build and support claims

Keening, Sunder, and Wraithguard core remain independently buildable. Building
the Wraithguard-Godot adapter or Kagrenac-GX is optional. The libraries now
live under `kagrenac/` without changing the linked artifacts. Current C++
namespaces are listed in
the [namespace map](NAMESPACE_MAP.md).

Game-family and platform support are separate axes. Fallout 3 and New Vegas
share Keening's TES4 parser and Sunder's TES4-family assets; Wraithguard
selects the game. A shared container or successful target definition is not
proof of whole-game or console support. See the
[capability matrix](CAPABILITY_MATRIX.md), [roadmap](milestones/ROADMAP.md),
and [`dev-v0.1.5` plan](milestones/DEV_V0.1.5.md).
