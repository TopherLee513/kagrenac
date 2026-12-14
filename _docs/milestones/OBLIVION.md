# OBLIVION

All items are initially unchecked. Mark complete only with implementation and verification evidence.

Keening's shared TES4 container groundwork currently preserves the TES4 header,
decodes `XXXX` extended subrecords, retains record GRUP ancestry, and can use an
explicit Oblivion game hint. This is not complete Oblivion plugin compatibility:
FormID remapping, full record semantics, lossless TES4 writing, and a successful
full-install audit remain open. Focused scans passed for Oblivion.esm (9,245
selected records), Knights.esp (69), and DLCFrostcrag.esp (45); only selected
record bodies were parsed, so this does not establish broad compatibility.

## Formats

### Shared asset/container preflight (verified; not full game support)

- [x] Identify TES4 BSA headers and version 103 in a synthetic Oblivion-style archive (`sunder_bsa_audio`).
- [x] Detect BIKf/BIKb/BIKi and NetImmerse NIF signatures for asset routing (`sunder_format_detection`).

- [x] TES4 header/GRUP structural parsing, extended `XXXX` subrecords, and raw FormID/GRUP ancestry retention (`keening_tes4_oblivion_parser`; full record semantics and FormID resolution remain open)
- [ ] FormID and master resolution
- [ ] Compressed records
- [ ] Overrides
- [ ] Oblivion BSA and NIF variants
- [ ] DDS and normal maps
- [ ] Skeletons and animations
- [ ] FaceGen
- [ ] Dialogue audio and lip data
- [ ] WRLD, CELL and LAND

## World and actors

- [ ] Exterior worldspaces
- [ ] Interiors
- [ ] Terrain and distant LOD
- [ ] Weather and lighting
- [ ] Water and shaders
- [ ] Havok collision
- [ ] NPC and creature assembly
- [ ] Character appearance
- [ ] Equipment and animations
- [ ] Oblivion gates and alternate worldspaces

## Gameplay

- [ ] Eight attributes and 21 skills
- [ ] Classes, races and birthsigns
- [ ] Character creation
- [ ] Level progression and leveled lists
- [ ] Combat and blocking
- [ ] Magic
- [ ] Alchemy and enchanting
- [ ] Inventory and equipment
- [ ] Radiant AI and schedules
- [ ] Navigation
- [ ] Dialogue and persuasion
- [ ] Crime and factions
- [ ] TES4 scripts
- [ ] Quests and journal
- [ ] Save/load
- [ ] Game-specific UI and controls
- [ ] Maps

## Release

- [ ] Base campaign
- [ ] Knights of the Nine
- [ ] Shivering Isles
- [ ] Other official DLC
- [ ] Representative mods
- [ ] Independent TES4 build
- [ ] Streaming, baking and hybrid verification
- [ ] Performance and regression tests
- [ ] Document differences

## Verification log

| Commit | Build/test evidence | Status or blocker |
|---|---|---|
| `dev-v0.1.4-beta3` structural parser baseline | `tests/tes4_oblivion_parser_test.cpp` covers TES4 header masters, nested WRLD/CELL groups, `XXXX` payloads, raw base/reference FormIDs, and explicit TES4 game hints. The test target is registered as `keening_tes4_oblivion`. | The test was not rerun for this checklist update. This does not provide FormID/master resolution, override application, full Oblivion record semantics, or a full-install audit. |
| | | |
