# Documentation index

Use this page to find the current source of truth. The root README is the short
project overview; this index points to the maintained guides, audits, and
milestone evidence. Keep current requirements in the roadmap and component
checklists; record user-facing changes in the changelog.

## Start here

- [Architecture](ARCHITECTURE.md) — component ownership and dependency direction.
- [Milestone roadmap](milestones/ROADMAP.md) — next concrete work and sequencing.
- [v0.1.5 refactor plan](milestones/DEV_V0.1.5.md) — project modularization,
  UI extraction, Workshop, and build layout.
- [Build guide](BUILD.md) — presets, dependencies, install paths, exports, and
  platform verification.
- [Debug and Release plan](RELEASING.md) — candidate testing, branch promotion,
  package artifacts, and current automation boundaries.
- [Capability matrix](CAPABILITY_MATRIX.md) — implemented behavior and limits.
- [Changelog](../CHANGELOG.md) — accepted milestones and unreleased changes.

## Data pipeline

- [Architecture audit](ARCHITECTURE_AUDIT.md) — current code path, overlaps, and
  technical risks.
- [Asset pipeline](ASSET_PIPELINE.md) — stream, bake, and hybrid contracts.
- [Export layout](EXPORT_LAYOUT.md) — generated project files and ownership.
- [Provenance](PROVENANCE.md) — dependency origins and unresolved distribution
  questions.
- [Format naming](FORMAT_NAMING.md) — Kagrenac-specific file extensions.
- [Save formats](SAVE_FORMATS.md) — save inspection and future state layering.

## Component status and audits

The root `*_AUDIT.md` files hold detailed open checklists. The milestone files
record narrower acceptance gates and evidence. Keep their claims synchronized;
do not mark a capability complete from code presence alone.

- [Keening audit](../KEENING_AUDIT.md)
- [Sunder audit](../SUNDER_AUDIT.md)
- [Wraithguard audit](../WRAITHGUARD_AUDIT.md)
- [Historical v0.1.4 follow-up](../URGENT.md)

- [Keening](milestones/KEENING.md) — plugin parsing, semantics, serialization,
  saves, and MWScript.
- [Sunder](milestones/SUNDER.md) — archives, asset decoding, conversion, and
  provenance.
- [Wraithguard](milestones/WRAITHGUARD.md) — portable content, dependencies,
  caches, and Godot adapter.
- [Wraithguard types](milestones/WRAITHGUARD_TYPES.md) — engine-neutral value
  types and conversion boundaries.
- [Morrowind runtime](milestones/MORROWIND.md) — world, actors, UI, saves, and
  gameplay milestones.
- [TES3 NPCs](milestones/TES3_NPC_RENDERING_ANIMATION.md) — NPC mesh, rig, and
  animation acceptance path.
- [Godowind EditorPlugin](milestones/GODOWIND_EDITOR.md) — dock, terrain bake,
  and media workflows.
- [Settings initialization](milestones/SETTINGS_INIT.md) — read-only INI data
  and user settings.
- [Workshop](milestones/CONSTRUCTION_SET.md) — future Construction Set-style
  editor.
- [Oblivion](milestones/OBLIVION.md), [Fallout 3](milestones/FALLOUT3.md), and
  [Fallout: New Vegas](milestones/FALLOUTNV.md) — game-specific gates.
- [Platform support](milestones/PLATFORM_SUPPORT.md) — desktop, mobile, Web, and
  console toolchain evidence.
- [Feature branch gate](milestones/FEATURE_BRANCH_GATE.md) — verification before
  merge.

## Implementation references

- [GDExtension API](GDEXTENSION_API.md)
- [Godowind streaming](GODOWIND_STREAMING.md)
- [Vivec plugin commands](PLUGIN_COMMANDS.md)
- [Vivec TUI](TUI.md)
- [Keening reader/writer](KEENING_READER_WRITER.md)
- [NIF/KF pipeline](NIF_PIPELINE.md)
- [Doxygen](DOXYGEN.md)

`PROJECT_GOALS.md` and `vivec/PROJECT_GOALS.md` redirect to the canonical
roadmap. [`URGENT.md`](../URGENT.md) is a historical v0.1.4 follow-up, not the
current gate. The reusable audit prompt is a maintenance aid, not a status
document. Third-party vendored documentation remains with its upstream package
under `third_party/`.
