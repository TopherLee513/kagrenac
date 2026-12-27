# Documentation index

This index identifies the maintained source of truth for project direction,
architecture, component status, workflows, and evidence. Keep each requirement
in one canonical planning document; link to it from related guides instead of
maintaining duplicate checklists. Mark work complete only with implementation
and verification evidence.

## Project overview and direction

- [Root README](../README.md) — short project and build overview.
- [Architecture](ARCHITECTURE.md) — component responsibilities and intended
  Keening/Sunder → Wraithguard → Godot handoff.
- [Refactor audit](audits/BETA_REFACTOR_UI_AUDIT.md) — current target graph,
  compatibility names, refactor order, and verification evidence.
- [Roadmap](milestones/ROADMAP.md) — milestone order and project acceptance
  criteria.
- [`dev-v0.1.5` plan](milestones/DEV_V0.1.5.md) — moves component sources
  under `kagrenac/`, keeps library and export names compatible, and splits
  Keening/Sunder builds. It also covers Wraithguard reconstruction, the
  Wraithguard-Godot adapter, Kagrenac-GX, Workshop, and the three-part Godowind
  split.
- [`dev-v0.2` world-generation plan](milestones/DEV_V0.2.md) — full
  streamable world-generation scope for Morrowind through New Vegas.
- [Namespace map](NAMESPACE_MAP.md) — current `keening`, `sunder`, and
  `wraithguard` namespaces.
- [Capability matrix](CAPABILITY_MATRIX.md) — implemented behavior, evidence,
  and limits.
- [Changelog](../CHANGELOG.md) — user-visible changes by release state.

## Build and release

- [Build guide](BUILD.md) — presets, dependencies, installs, exports, and
  platform-specific setup.
- [Release process](RELEASING.md) — candidate, Debug, and Release artifacts.
- [Candidate promotion gate](milestones/FEATURE_BRANCH_GATE.md) — required
  verification before branch promotion.
- [Platform support](milestones/PLATFORM_SUPPORT.md) — toolchain, package, and
  hardware evidence by target.
- [Dependency inventory](DEPENDENCIES.md) and
  [provenance/licensing](PROVENANCE.md).

## Data and runtime pipeline

- [Asset pipeline](ASSET_PIPELINE.md) — streaming, baking, hybrid, resolver,
  and output behavior.
- [NIF collision and schema plan](NIF_COLLISION_AND_SCHEMA_PLAN.md) — retain
  collision semantics across export targets and replace the XML-driven NIF
  reader with independently implemented, versioned decoders.
- [Companion Mode plan](COMPANION_MODE.md) — read-only broadcast and second
  screen design for Godowind devices.
- [Godowind streaming](GODOWIND_STREAMING.md) — current streamed project flow.
- [World generation and modular builds](WORLD_GENERATION_AND_MODULAR_BUILDS.md)
  — world-data path and build modularity.
- [GDExtension API](GDEXTENSION_API.md) — current script-facing native bridge
  and planned minimal boundary.
- [Export layout](EXPORT_LAYOUT.md), [save formats](SAVE_FORMATS.md), and
  [format naming](FORMAT_NAMING.md).
- [Architecture audit](ARCHITECTURE_AUDIT.md) — observed source ownership,
  overlap, and migration findings; the target design remains in
  [Architecture](ARCHITECTURE.md).

## Component plans and audits

Canonical component status lives in the component milestone below. Root audits
provide the deeper open-item inventory; keep their architectural direction in
sync with the `dev-v0.1.5` plan.

| Component | Milestone | Detailed audit |
|---|---|---|
| Keening | [Keening milestone](milestones/KEENING.md) | [Keening audit](audits/KEENING.md) |
| Sunder | [Sunder milestone](milestones/SUNDER.md) | [Sunder audit](audits/SUNDER.md) |
| Wraithguard core and Godot adapter | [Wraithguard milestone](milestones/WRAITHGUARD.md) | [Wraithguard audit](audits/WRAITHGUARD.md) |
| Godowind/Morrowind | [Morrowind runtime](milestones/MORROWIND.md), [EditorPlugin](milestones/GODOWIND_EDITOR.md), [NPC rendering](milestones/TES3_NPC_RENDERING_ANIMATION.md) | [Architecture audit](ARCHITECTURE_AUDIT.md) |

## Game and product plans

- [Oblivion](milestones/OBLIVION.md), [Fallout 3](milestones/FALLOUT3.md),
  and [Fallout: New Vegas](milestones/FALLOUTNV.md) — shared TES4-family
  parsing. Fallout 3 and New Vegas use one pipeline; New Vegas lists only its
  differences. Each game still has its own support gate.
- [Kagrenac's Workshop](milestones/CONSTRUCTION_SET.md) — Vivec successor and
  cross-game authoring/conversion tool goals.
- [Settings initialization](milestones/SETTINGS_INIT.md) — installation data,
  game defaults/state, and user settings.
- [TES3 field semantics](milestones/TES3_FIELD_SEMANTICS.md) and
  [Wraithguard portable types](milestones/WRAITHGUARD_TYPES.md) — technical
  references, not additional project roadmaps.
- [Object-loading regression audit](milestones/OBJECT_LOADING_REGRESSION_AUDIT.md)
  and [historical v0.1.4 follow-up](audits/HISTORICAL_V0.1.4.md) — point-in-time investigations,
  not current checklists.

## Maintainer references

- [Keening reader/writer](KEENING_READER_WRITER.md)
- [NIF/KF pipeline](NIF_PIPELINE.md)
- [Vivec plugin commands](PLUGIN_COMMANDS.md) and [TUI](TUI.md)
- [Doxygen](DOXYGEN.md)
- [Reusable pipeline audit prompt](CODEX_FULL_PIPELINE_AUDIT_PROMPT.md)

`kagrenac/workshop/PROJECT_GOALS.md` redirects to the roadmap. The duplicate root
`PROJECT_GOALS.md` was removed; the root `README.md` links directly to this
index. `WRAITHGUARD_ENGINE_NEUTRAL.md` redirects to the canonical Wraithguard
milestone to preserve existing links. Third-party package documentation stays
with the vendored package under `third_party/`.
