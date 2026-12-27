# Kagrenac's Workshop — authoring tool plan

All items are initially unchecked. Mark complete only with implementation and verification evidence.

Kagrenac's Workshop is the planned successor to the Vivec CLI/TUI: an
authoring and conversion environment for modders, eventually covering
Morrowind through Starfield. It is separate from the runtime/adapter refactor
in `dev-v0.1.5`; v0.1.5 only targets shared workflow foundations and a desktop
inspector/preview slice. Workshop must consume Keening, Sunder, and Wraithguard
APIs rather than introducing private parsers. Godot output is optional through
the Wraithguard-Godot adapter.

Keep the current Vivec commands and automation stable while the Workshop UI
grows over those same application services. A later rename can add `workshop`
and `kagrenac-workshop` executable aliases, then deprecate `vivec` only after
scripts and build workflows have a migration path.

## Delivery order

- [ ] v0.1.5: shared workflow APIs, record/archive inspector, provenance,
  unsupported-data diagnostics, and one NIF preview.
- [ ] v0.2: authoring architecture, game-specific schema coverage and edit
  transactions for Morrowind through New Vegas; no claim of full editor parity.
- [ ] Later: complete native editing/conversion workflows for TES5, Fallout 4,
  Fallout 76, and Starfield after the TES3/TES4-family baseline is stable.

Each game family needs separate compatibility evidence. Do not let a shared UI
or generic record container imply identical record semantics.

## Native records

- [ ] ESM and ESP creation
- [ ] Record and subrecord editing
- [ ] Master dependencies
- [ ] Reference editing
- [ ] Native serialization
- [ ] Raw inspection
- [ ] Preserve unknown records and subrecords
- [ ] Round-trip tests
- [ ] Active plugin workflow
- [ ] Undo and redo
- [ ] Never overwrite original masters by default
- [ ] Create, duplicate, edit, delete, and inspect records and subrecords with
  a version-aware schema view
- [ ] Show raw bytes beside decoded fields and preserve unknown data through
  round trips
- [ ] Create and edit ESM/ESP files with correct headers, masters, FormIDs,
  group structure, compression, and game-specific serialization
- [ ] Load and inspect ESS saves; preserve unknown save data during supported
  edits
- [ ] Merge plugins with explicit FormID/master remapping, conflict previews,
  dry-run output, and reversible transaction logs
- [ ] Clean plugins through separately reviewed rules with before/after
  reports; never delete records by heuristic without an explicit user action
- [ ] Validate saved output by reopening it and comparing the effective
  records against the edit transaction

## Native assets

- [ ] BSA browse and extract
- [ ] BSA creation and entry replacement/removal
- [ ] Archive validation
- [ ] NIF deconstruction
- [ ] Node, transform and material editing
- [ ] Texture references
- [ ] Version-specific native NIF writing
- [ ] Animation inspection and supported writing
- [ ] Convert supported NIF geometry/material/collision into glTF and Godot
  MeshArray/resources, retaining source provenance and unsupported-block notes
- [ ] Convert glTF back to explicitly supported NIF versions with loss reports;
  never imply round-trip fidelity for data glTF cannot represent
- [ ] Pack and unpack BSA archives with version-aware compression, path/hash
  validation, duplicate detection, and deterministic output
- [ ] Convert BIK/other supported video containers to OGV/MP4 and back only
  where codec/container capabilities and redistribution terms permit
- [ ] Preview and convert image, audio, and video assets without placing
  proprietary game data in project or export packages

## Plugin tools

- [ ] Dependency validation
- [ ] Load order analysis
- [ ] Evaluate LOOT only for supported games
- [ ] TES3-specific sorting and cleaning
- [ ] Conflict and identical-to-master detection
- [ ] Redundant and deleted reference analysis
- [ ] Missing assets
- [ ] Plugin deconstruction, merging and safe splitting
- [ ] Master and reference remapping
- [ ] Dry-run reports
- [ ] Backups and explicit confirmation

## Integrated editor

- [ ] Object and record browser
- [ ] Cell browser and interior/exterior editing
- [ ] Reference placement and transforms
- [ ] Landscape and texture painting
- [ ] Pathgrid editing
- [ ] NPC and creature editors
- [ ] Item and container editors
- [ ] Dialogue and script editors
- [ ] Quest and journal editing
- [ ] Faction, spell and enchantment editors
- [ ] Birthsign, race and class editors
- [ ] Sound editor
- [ ] Archive and plugin managers
- [ ] Conflict inspector
- [ ] Native export separate from Godot baking
- [ ] Validate output in the corresponding Bethesda game when the user has it
  installed; OpenMW may be used as documentation/reference material, not as a
  source-code dependency

## Product and safety requirements

- [ ] Desktop-first GUI, with a CLI/TUI workflow API shared with the existing
  Vivec commands
- [ ] Plugin/load-order view, asset browser, record inspector/editor, CELL
  editor, conversion queue, validation reports, and provenance inspection
- [ ] Non-destructive edits, automatic backups, transactional save, dry run,
  explicit overwrite confirmation, and crash-safe recovery
- [ ] Workspace profiles keep game installation paths and output roots
  separate; never write to an original game installation by default
- [ ] Keep proprietary game assets local; exported projects include only
  generated user data and legally distributable dependencies
- [ ] Keep format and game identities explicit in the UI and operation logs;
  a parser must select format/version from file headers, while game profile
  controls semantic editing rules
- [ ] Document capability per game and operation, including known losses for
  reverse conversion and unsupported records/assets

## Verification log

| Commit/branch | Build/test evidence | Status or blocker |
|---|---|---|
| | | |
