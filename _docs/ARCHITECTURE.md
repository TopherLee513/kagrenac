# Architecture

Kagrenac separates plugin interpretation, asset decoding, portable game content,
and target-engine realization.

```mermaid
flowchart LR
  Game[Game install] --> K[Keening: plugins and records]
  Game --> S[Sunder: archives and assets]
  K --> W[Wraithguard core: resolved portable content]
  S --> W
  W --> A[Wraithguard adapters]
  A --> GD[Godot resources and baking]
  GD --> GW[Godowind: editor shell and runtime]
  W --> V[Vivec: CLI and TUI orchestration]
  V --> A
  W -. future .-> U[Unity / Unreal / native adapters]
```

## Component contracts

- **Keening** parses and serializes ESM/ESP and save metadata. It owns plugin
  headers, records, references, load order, overrides, and game semantics.
- **Sunder** reads BSA and loose assets, preserves provenance, parses supported
  NIF/KF/image/video formats, and converts portable asset data.
- **Wraithguard core** joins effective Keening records to Sunder assets and
  exposes engine-neutral world, scene, dependency, diagnostic, and runtime
  content values. Shared math/value types are in `wraithguard/core`.
- **Wraithguard Godot adapter** owns Godot-specific resource conversion and
  baking. It depends on core and `godot-cpp`; core has neither dependency.
- **Godowind** is the Godot GDExtension, editor project, and runtime shell. It
  schedules runtime behavior and creates Godot nodes through the adapter.
- **Vivec** orchestrates shared inspection, resolution, conversion, and baking
  operations through CLI/TUI and the optional desktop GUI.

```text
Keening ─┐
         ├─> Wraithguard core ──> Wraithguard Godot adapter ──> Godowind
Sunder ──┘             │
                        ├──> Vivec
                        └──> future engine/platform adapters

Keening -/-> Sunder, Wraithguard, or Godot
Sunder  -/-> Keening, Wraithguard, or Godot
Wraithguard core -/-> godot-cpp or engine SDKs
```

## Content modes

- **Streaming:** resolve original installation records and assets at runtime.
- **Baking:** prepare content through Wraithguard and serialize it with a target
  adapter.
- **Hybrid:** use baked content first and resolve eligible missing content from
  the source installation.

Shared interpretation belongs in Wraithguard. Asset decoding belongs in Sunder;
plugin semantics belong in Keening; engine objects and resource serialization
belong in adapters. Supported coverage and verification evidence are summarized
in the [capability matrix](CAPABILITY_MATRIX.md).

## Portability and extension points

Wraithguard values use standard C++ data and Sunder's existing portable scene
representation. They document game-space units and coordinate conversion at
the target boundary. File access should remain abstractable through stream or
provider interfaces; platform-specific threading, filesystem behavior, graphics,
and audio belong behind optional adapters only when supported use cases require
that boundary.

Keep game and platform selection as separate build axes. First isolate real
TES3/TES4-family semantics behind selectable targets, then validate platform
profiles with their own toolchains. Do not create empty game modules or claim
console/browser compatibility from target definitions alone. The ordered work
and acceptance gates are in the [roadmap](milestones/ROADMAP.md) and
[platform checklist](milestones/PLATFORM_SUPPORT.md).

For current CELL, terrain, and runtime status, see
[world generation](WORLD_GENERATION_AND_MODULAR_BUILDS.md). Detailed overlaps,
risks, and refactor tasks are in the [architecture audit](ARCHITECTURE_AUDIT.md).
