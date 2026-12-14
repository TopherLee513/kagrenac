# CONSTRUCTION SET

All items are initially unchecked. Mark complete only with implementation and verification evidence.

This is a future authoring application, separate from the runtime/adapter
refactor in `dev-v0.1.5`. It should consume Keening, Sunder, and Wraithguard
APIs for data, asset, and reconstruction work rather than adding private format
readers. Godot output is optional through the Wraithguard-Godot adapter.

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

## Native assets

- [ ] BSA browse and extract
- [ ] BSA creation and entry replacement/removal
- [ ] Archive validation
- [ ] NIF deconstruction
- [ ] Node, transform and material editing
- [ ] Texture references
- [ ] Version-specific native NIF writing
- [ ] Animation inspection and supported writing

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
- [ ] Validate in Morrowind.exe and OpenMW

## Verification log

| Commit | Build/test evidence | Status or blocker |
|---|---|---|
| | | |
