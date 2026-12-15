# OBLIVION

All items are initially unchecked. Mark complete only with implementation and verification evidence.

Future Oblivion support must follow the same ownership rule as Morrowind:
Keening owns TES4 record semantics, Sunder owns asset decoding, Wraithguard
reconstructs portable world content, and target adapters realize it. Godot and
GDExtension details are covered by the planned
[`dev-v0.1.5` architecture](DEV_V0.1.5.md); this game checklist remains an
independent compatibility gate.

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

- [ ] TES4 headers and GRUP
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
| `dev-v0.1.5-alpha2` working tree | Retail Oblivion Data directory: all 17 base-game/official-DLC BSAs indexed (147,629 entries); five sample NIFs extracted from `Oblivion - Meshes.bsa`. | This does not validate every entry or convert its NIFs; loose textures, plugin semantics, and gameplay remain open. |
| `dev-v0.1.5-alpha2` working tree | `sunder_nif_schema` fixture verifies parsing Oblivion `20.0.0.5` Bethesda stream version 11 and the conditional export-string layout. | Synthetic header only; no retail mesh or scene conversion coverage is established. |
| `dev-v0.1.5-alpha2` working tree | `keening_tes4_oblivion_parser` synthetic fixture verifies explicit little-endian TES4 record FormID and compression flag, plus the plugin header size returned by `probe_esm`. | Parser foundation only; no host big-endian run or retail plugin corpus verification. |
| | | |
