# OBLIVION

Checklist items are completion gates, not a count of work done. Keep partial
support in the verification summary below until it meets the listed gate.

Future Oblivion support must follow the same ownership rule as Morrowind:
Keening owns TES4 record semantics, Sunder owns asset decoding, Wraithguard
reconstructs portable world content, and target adapters realize it. Godot and
GDExtension details are covered by the planned
[`dev-v0.1.5` architecture](DEV_V0.1.5.md); this game checklist remains an
independent compatibility gate.

Current verified slice: the launcher can select Oblivion, load the installed
master, construct `ImperialDungeon01` with its `XMarkerHeading`, and build a
sampled 5×5 exterior terrain region. Retail audits cover more than one million
selected records and all 17 installed v103 BSAs. A deterministic stratified
sample of 1,000 retail NIFs converts 998; two particle/fire-related files
remain failing. Five KF files were parsed. These checks establish
useful data and world-generation coverage, not full plugin/asset compatibility
or an interactive playable game. Global FormID remapping, complete record
semantics, NIF failures, animations, and in-game validation remain open.

## Formats

### Shared asset/container preflight (verified; not full game support)

- [x] Identify TES4 BSA headers and version 103 in a synthetic Oblivion-style archive (`sunder_bsa_audio`).
- [x] Detect BIKf/BIKb/BIKi and NetImmerse NIF signatures for asset routing (`sunder_format_detection`).
- [x] Accept Bethesda 20.0 NIF's `0xffffffff` absent-string sentinel in semantic reads; synthetic coverage also checks ordinary strings and the focused Sunder NIF schema test passes. This does not resolve the retail particle-block failures listed below.

- [x] Traverse TES4 record headers and nested GRUPs while retaining parent-cell context; validate on the installed Oblivion master and filtered official DLC plugin scans. Unsupported record semantics remain open.
- [ ] Full FormID/master/override resolution (MAST-slot lookup and placed-reference/CELL override slices exist; full global remapping remains open)
- [x] Decode bounded zlib-compressed TES4 records and reject mismatched declared sizes (`keening_tes4_oblivion_parser` synthetic fixtures).
- [ ] Overrides
- [ ] Full Oblivion BSA/NIF compatibility (all 17 retail BSAs index; representative extraction passes; the latest deterministic 1,000-file NIF sample converts 998/1,000, with two failures listed in the verification log)
- [ ] DDS and normal maps
- [ ] Skeletons and animations
- [ ] FaceGen
- [ ] Dialogue audio and lip data
- [x] Decode selected WRLD, CELL and LAND fields (terrain assembly and complete game semantics remain open)
- [x] Recheck the installed master LAND family: 31,823/31,823 raw records type successfully in a focused Keening audit. This confirms parser/count coverage, not full texture-layer correctness or rendered terrain parity.
- [x] Decode TES4 PGRD DATA point counts, packed PGRP positions/connection counts, PGRR point links, and PGRI inter-cell positions; preserve PGAG/PGRL payloads and unclaimed PGRR bytes. Synthetic regression covers packed arrays and truncated connection data. Retail path-grid audit and runtime navigation remain open. Schema cross-check: [xEdit TES4 record definitions](https://github.com/TheNamesDJL/skyrimconversion/blob/master/docs/reference/tes4_record_definitions.md).
- [x] Carry TES4 PGRD parent CELL IDs into Wraithguard and resolve per-CELL path-grid links to engine-neutral graphs. Validate declared point/link counts, point indices, inter-cell endpoints, missing PGRDs, and mismatched containing CELLs. `wraithguard_tes4_navigation` passes synthetic valid/invalid graph fixtures; retail graph audit and Godowind/NPC navigation use remain open.
- [x] Decode TES4 LVLC/LVLI/LVSP list metadata and entries, including legacy 8-byte LVLO rows and the Oblivion LVLD high-bit flag (synthetic fixture; list evaluation and retail-wide verification remain open)
- [x] Decode selected Oblivion NPC_ ACBS, DATA, AIDT, faction, race/class, inventory, spell, and appearance fields; verify 2,482 typed NPC records from the installed master using filtered body parsing (actor assembly and AI execution remain open)
- [x] Decode selected REFR placement metadata: ownership/rank, lock/key, enable-parent, count, linked reference, target, emittance, and main record flags (synthetic fixture; full FormID resolution remains open)
- [x] Decode selected Oblivion WEAP DATA fields (type, speed, reach, flags, value, health, weight, damage) and ANAM/ENAM links in a synthetic fixture; weapon behavior and retail validation remain open.
- [x] Decode selected Oblivion ARMO strength/value/health/weight, BMDT slot flags, model variants, and enchantment link in a synthetic fixture; worn-armor assembly remains open.
- [x] Decode selected Oblivion CLOT value/weight, BMDT slot flags, gender-specific models/icons, and enchantment/script links; fixture also guards the 8-byte DATA boundary.
- [x] Decode selected Oblivion BOOK flags, signed skill, value/weight, text, icons, and script/enchantment/charge/sound links in the synthetic TES4-family fixture.
- [x] Decode Oblivion DIAL's one-byte DATA type and INFO's type/next-speaker/flags bytes, quest/topic/previous links, response text, and source script in a synthetic fixture. Dialogue condition evaluation and response-order reconstruction remain open. Schema cross-check: [xEdit TES4 definitions](https://raw.githubusercontent.com/TES5Edit/xedit-backup/master/wbDefinitionsTES4.pas).
- [x] Decode TES4-family SCPT SCHR reference/compiled/local counts and script type, preserve its raw header and SLSD local metadata, read SCDA bytecode and SCRO FormIDs, and retain each SCVR name once. Synthetic Oblivion/FO3/FNV fixtures pass; interpreting bytecode and executing scripts remain open. Schema cross-check: [xEdit TES4 definitions](https://raw.githubusercontent.com/TES5Edit/xedit-backup/master/wbDefinitionsTES4.pas).
- [x] Decode Oblivion QUST's two-byte flags/priority DATA, indexed stages, QSDT/CNAM journal entries, objective indexes/labels/targets, and SCRI/ICON links in the shared synthetic fixture. Quest execution and embedded result scripts remain open. Schema cross-check: [xEdit TES4 definitions](https://raw.githubusercontent.com/TES5Edit/xedit-backup/master/wbDefinitionsTES4.pas).
- [x] Retain unknown QUST and SCPT subrecords and resolve each loaded QUST.SCRI FormID to its SCPT record in engine-neutral Wraithguard data. Synthetic linked/missing-script cases pass; identifying the retail startup quest and executing its behavior remain open.

## World and actors

- [x] Expose Oblivion in the Godowind game selector, save its install path, validate `Oblivion.esm`, and default the plugin list to the base master.
- [ ] Load the Imperial Prison cell as the generic exploration start and spawn from its placed `XMarkerHeading`. The retail master confirms `ImperialSewer` is a dummy cell with no placed references; `ImperialDungeon01` contains the playable prison scene and `CGPlayerStartMarker`. Godot 4.3 built the retail cell (428 active placed nodes, 379 rendered objects, 307 colliders) and reported `start_marker=true`; confirm the player's position visually in-game before marking complete.
- [ ] Load the Imperial Prison starting cell with collision, a player controller, and working door locks/transitions. `ImperialDungeon01` construction, start-marker handoff, and the debug-unlock helper are smoke-tested; interactive movement and transitions are not.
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

| Working tree | Godot headless runtime smoke test loaded the installed `Oblivion.esm`, built `ImperialDungeon01` (434 references, 371 visuals, 305 colliders), found its `XMarkerHeading` spawn marker, and passed the debug-unlock helper on nine locked doors. The launcher reads the marker position and heading, starts the player there, and runs a physics ray to settle the capsule on the floor. | Scene construction, spawn-transform handoff, and lock-state helper are verified; interactive player movement, actual door opening and transitions, music, collision quality, visual inspection, and performance remain open. |
| Commit | Build/test evidence | Status or blocker |
|---|---|---|
| `dev-v0.1.6-alpha` working tree | Focused `Oblivion.esm` LAND audit reports 31,823 raw/typed records. | Parser count parity only; material paths, rendered grid coverage, seams, and interactive exterior streaming are not established by this audit. |
| `dev-v0.1.5-beta` working tree | `vivec audit <Oblivion.esm> --type TYPE` reports raw/typed semantic counts and fails on mismatch. Installed retail counts match for WRLD 84, CELL 35,494, LAND 31,823, STAT 6,014, NPC_ 2,482, WTHR 37, CLMT 19, WATR 23, GRAS 108, TREE 142, REGN 211, LTEX 229, FURN 186, CONT 873, DOOR 501, ACTI 1,252, and LIGH 1,625. | Focused family counts verify dispatch volume, not field-by-field correctness or full world reconstruction. The master has no SCOL or MSTT records. |
| `dev-v0.1.5-beta` working tree | Filtered asset-path audit found model paths on 6,012/6,014 STAT, 501/501 DOOR, and 996/996 ARMO records. | STAT `0x8060C` has no EDID or MODL; `0x2E8F8` (`ARVinehangUbig`) has EDID but no MODL. These meshless records need classification before treating model-path coverage as complete. NPC appearance is composed through race, head-part, and armor-addon records, so a direct NPC_ MODL count is not a meaningful actor mesh coverage measure. |
| Working tree | `keening_tes4_form_id_resolver` passes with `Example.esm` and `Example.esp` sharing one basename; case-folded full filenames resolve their own local MAST slots. The same resolver is used by Oblivion, Fallout 3, and New Vegas parsing. | This fixes plugin-name identity collisions only. It does not complete global FormID remapping, override inheritance/deletion, or load-order merging. |
| Working tree | All 17 installed Oblivion v103 BSAs index successfully; representative compressed/uncompressed extraction samples pass 444/444. The audit includes the formerly rejected `Oblivion - Voices2.bsa`, where zero-length records share offsets with payload entries. | Representative samples only; remaining archive flags, all-entry extraction, and full-format support remain open. |
| Working tree (2026-12-26) | The installed-retail regression `sunder_oblivion_nif_retail_test` converts `restoration.nif` and `obminetrap01.nif` from `Oblivion - Meshes.bsa`. The trap mesh exposed a recovery gate that required three trailing blocks although boundary validation only needs the next one; correcting the gate lets the parser recover the nearby valid `NiPSysPositionModifier` boundary. The master references `creatures/endgame/battle.nif` from the `EndgameBattle` activator placed in the Temple of the One cell, so that mesh is used by an endgame scene. | `battle.nif` still fails at a `NiNode` after Havok collision blocks, with an invalid string length. Two of three targeted assets now convert; this is narrow retail evidence, not broad Oblivion NIF compatibility. |
| Working tree | Added deterministic stratified archive sampling to `sunder_oblivion_nif_retail_test`. A 300/300 sample from the 8,032 NIF entries in the installed `Oblivion - Meshes.bsa` now converts to glTF. The formerly failing `meshes/creatures/minotaur/hornleftd.nif` is a generic 10.0.1.0 stream whose geometry payload starts 18 bytes after the initial candidate; semantic validation now searches through that prefix. A synthetic regression covers the 18-byte candidate shift. | This sample improves broad evidence but does not prove full archive compatibility. `battle.nif` remains a separate unsized-block failure after Havok data; textures, collision fidelity, KF coverage, and visual/gameplay integration remain open. |
| Current working tree (2026-12-27) | A deterministic stratified 1,000-file sample from the installed `Oblivion - Meshes.bsa` converts 998/1,000 to glTF. `oblivionwargateani02.nif` now converts after boundary recovery was tightened. The remaining failures are `firearcanemedium01.nif` (particle/collision block alignment; root footer mismatch) and `firetorchlarge.nif` (particle-to-texture-property alignment). | This sample is partial archive evidence only. `battle.nif` remains a separate failure after Havok data; exact collision, particle systems, KF playback, textures, and visual/runtime integration remain open. Proprietary NIFs and generated glTF stayed outside the repository. |
| `dev-v0.1.5-beta` working tree | Sunder's new TES4+ KF path parses five samples from the installed `Oblivion - Meshes.bsa`, all version 20.0.0.4. Each produces 67–76 standard transform tracks and four or five text keys; eight additional channels per file are explicitly unsupported. The synthetic sequence/palette/transform/text-key fixture passes. | The archive has 1,843 KF entries, but only five were sampled. Unsupported controller/interpolation variants, skeleton binding, playback, and archive-wide decode remain open. Proprietary assets were not copied into the repository. |
| `dev-v0.1.5-alpha2` working tree | Filtered semantic parse of installed `Oblivion.esm` plus 10 official DLC ESPs completed; the master scan parsed 1,105,842 selected records, attached over one million selected references across 35,494 cells, and retained unhandled types in the coverage report. | Filtered record bodies only; no FormID/master resolution or complete record semantics. `DLCShiveringIsles.esp` is a valid header-only 85-byte plugin in this install. |
| `dev-v0.1.5-alpha2` working tree | Retail Oblivion Data directory: all 17 base-game/official-DLC BSAs indexed (147,629 entries); five sample NIFs extracted from `Oblivion - Meshes.bsa`. | This does not validate every entry or convert its NIFs; loose textures, plugin semantics, and gameplay remain open. |
| `dev-v0.1.5-alpha2` working tree | `sunder_nif_schema` fixture verifies parsing Oblivion `20.0.0.5` Bethesda stream version 11 and the conditional export-string layout. | Synthetic header only; no retail mesh or scene conversion coverage is established. |
| `dev-v0.1.5-alpha2` working tree | Corrected Bethesda block offset handling, parsed TES4 geometry in schema field order, and made schema alternatives depend on file/user/BS stream versions. Synthetic tests cover triangle strips, Oblivion texturing, and Oblivion/FO3 Havok material layouts. The retail `Oblivion - Meshes.bsa` audit converted 178 of 200 selected NIF scenes (89%). | Historical alpha2 conversion count. The alpha4 row replaces the parse count. |
| `dev-v0.1.5-alpha4` working tree | Unsized 20.0.0.4, 10.2.0.0, and 10.0.1.2 blocks in the 200-mesh retail sample now parse 200/200. The 10.0.1.2 files are the Kvatch entrance and hallway meshes. `sunder_nif_schema` covers the stencil, blend, padded node, and Havok-material cases used to get there. | Scene parse, not glTF export. Sampling one archive is not broad NIF/KF coverage. |
| `dev-v0.1.5-alpha2` working tree | `keening_tes4_oblivion_parser` synthetic fixture verifies explicit little-endian TES4 record FormID and compression flag, plus the plugin header size returned by `probe_esm`. | Parser foundation only; no host big-endian run or retail plugin corpus verification. |
| `dev-v0.1.5-alpha2` working tree | Added a TES4 MAST-slot resolver with load-order validation, raw FormID preservation, canonical owner/object IDs, and source-plugin encoding; synthetic slot/ordering cases and an ESMReader integration fixture pass. An installed Oblivion plus ten official DLC scan resolved 1,047,466 of 1,047,466 inspected non-null REFR/ACHR/ACRE `NAME` base references. | The same scan found 10 REFR record FormIDs in Oblivion.esm using slot `01` although its header declares no masters. Their meaning is not established; full FormID semantics, overrides, and the unexplained IDs remain open. |
| `dev-v0.1.5-beta` working tree | TES4-family placed-reference ingestion now replaces an earlier `REFR`/`ACHR`/`ACRE` with the same FormID, removes its prior cell attachment when the override moves cells, and drops references marked deleted (record flag `0x20`). Synthetic regression coverage verifies replacement, relocation, and deletion. | The focused regression is synthetic. Full load-order override behavior across every record type, retail edge cases, and the 10 Oblivion.esm slot-`01` IDs remain open. |
| `dev-v0.1.5-beta` working tree | TES4-family CELL layers now merge partial overrides by FormID, retain omitted CELL fields and prior placed references, and remove deleted CELL records (flag `0x20`). The TES4/FO3/FNV synthetic dispatch tests verify settings preservation and deletion. | Retail CELL override behavior and general FormID remapping remain open; the 10 Oblivion.esm slot-`01` IDs still need explanation. |
| `dev-v0.1.5-alpha2` working tree | Corrected Oblivion CELL decoding to use DATA flags, signed 32-bit XCLC grid coordinates, all fields in the 36-byte XCLL lighting block, float XCLW water height, XCWT water type, XCLR region, and the parent WRLD group. Synthetic assertions cover each field; the installed Oblivion.esm scan decoded 35,494 CELL records, including 33,512 nonzero exterior grids, 1,770 lighting blocks, and 751 water heights. Schema cross-check: [xEdit CELL reference](https://tes5edit.github.io/fopdoc/TES4/Records/CELL.html). | Filtered CELL scan only; other TES4 record schemas and full world reconstruction remain open. |
| `dev-v0.1.5-alpha2` working tree | Corrected WRLD parsing to read its actual subrecords. Synthetic fixture covers parent/climate/water IDs, flags, bounds, map data, icon, music, and OFST. Installed Oblivion.esm scan decoded 84 worldspaces; all 84 had bounds, seven had map data, and 54 had water types. Tamriel parsed with bounds `(-262144,-282624)..(286720,245760)` and map icon `Menus\Map\world\Cyrodiil_Resized.dds`. Schema cross-check: [TES4 xEdit WRLD definition](https://raw.githubusercontent.com/TES5Edit/xedit-backup/master/wbDefinitionsTES4.pas). | Selected worldspace fields only; landscape/cell assembly, OFST interpretation, overrides, and other record semantics remain open. |
| `dev-v0.1.5-alpha2` working tree | Corrected LAND decoding to TES4's 33×33 signed-delta VHGT format, byte-array VNML/VCLR, VTEX LTEX FormIDs, and BTXT/ATXT/VTXT layers. Retained CELL/WRLD group ownership and linked LAND coordinates through owning CELL XCLC. Synthetic fixtures verify fields and indexes; installed Oblivion.esm verified all 31,823/31,823 LAND records attach to a CELL with matching grid and worldspace during a 1,105,842-record semantic scan. Schema cross-check: [xEdit TES4 LAND definition](https://raw.githubusercontent.com/TES5Edit/xedit-backup/master/wbDefinitionsTES4.pas). | Terrain mesh reconstruction and visual validation remain open. |
| `dev-v0.1.5-alpha3` working tree | Added LVLC/LVLI/LVSP structural decoding, LVLO level/reference/count fields, default count 1 for Oblivion's 8-byte rows, and normalization of the legacy LVLD high bit into the all-levels flag. Synthetic `keening_tes4_oblivion_parser` passes. A filtered scan of installed Oblivion.esm parsed 2,386 leveled lists (682 LVLC, 1,398 LVLI, 306 LVSP) with 21,705 entries. Schema references: [xEdit TES4 definitions](https://raw.githubusercontent.com/TES5Edit/xedit-backup/master/wbDefinitionsTES4.pas) and [UESP Construction Set leveled lists](https://cs.uesp.net/wiki/Category:Leveled_Lists). | Selected list records only; nested FormID resolution, gameplay evaluation, and LVSP behavior remain open. The retail scan did not validate every record body in the plugin. |
| Working tree | Corrected shared TES4-family MISC DATA decoding to read the 8-byte value/weight pair. Synthetic assertion verifies both fields. Oblivion's item schemas use the shared value/weight record element. | Synthetic only; no retail MISC corpus scan. |
| Working tree | Corrected ALCH weight and ENIT value/flags parsing, retained effect IDs with uninterpreted EFIT bytes, and preserved icon plus pickup/drop references. Synthetic Oblivion/FO3/FNV fixtures verify their distinct ENIT lengths. Schema reference: [Wrye Bash Oblivion records](https://github.com/wrye-bash/wrye-bash/blob/dev/Mopy/bash/game/oblivion/records.py). | Synthetic only; effect semantics and retail alchemy corpus validation remain open. |
| Working tree | Expanded the filtered installed `Oblivion.esm` audit to ALCH/INGR/MISC/WEAP/ARMO/CLOT/BOOK and required typed counts to match parsed counts. It parsed 253/173/407/1,319/996/604/887 records respectively; overall selected-record scan covered 1,115,349 records and the existing LAND/CELL/NPC checks passed. | Retail counts and dispatch verified; this does not cross-check every decoded field against xEdit or verify DLC/mod variants. |
| Working tree | Split TES4-family CELL realization and exterior LAND streaming into PIC `godowind_runtime_world` and `godowind_runtime_terrain` libraries. Linux Release GDExtension linked with terrain before CELL realization; the adapter archive appears once. Headless Godot loaded installed `Oblivion.esm` (35,494 CELLs), built `ImperialDungeon01` (428 active references, 379 visuals, 307 colliders, start marker found), then built a 25-tile worldspace-60 terrain region. | Interior/cell construction and focused exterior terrain smoke verified. VTXT overlays, step-4 LOD, visual seams, and gameplay transitions remain open. |
| `dev-v0.1.5-beta` working tree | Hardened Oblivion start-marker matching to prefer the placed base record's editor ID and NIF path, preserving the marker's transformed position and heading when display names differ. Fresh Linux Release Godowind build and headless Godot extension initialization pass. | Interactive player placement in the installed Imperial Dungeon remains to be confirmed. |
| Working tree | Corrected SPEL `SPIT` and ENCH `ENIT` header decoding; effects now bind separate EFID FormIDs to raw EFIT and CTDA payloads. Synthetic family fixtures pass. | Effect payloads are preserved, not yet interpreted as gameplay effects; retail and mod-specific field validation remain open. |
| Working tree | Corrected Oblivion INGR to use its 4-byte DATA weight, 8-byte ENIT value/flags, and paired EFID/EFIT effects with associated CTDA conditions. Synthetic family fixtures pass; installed-master INGR typed count remains 173. Schema reference: [xEdit TES4 definitions](https://raw.githubusercontent.com/TES5Edit/xedit-backup/master/wbDefinitionsTES4.pas). | Synthetic field layout and retail record count verified; effect semantics, Fallout INGR extension semantics, and field-by-field retail validation remain open. |
| Working tree | Corrected TES4-family QUST stage/objective decoding and SCPT header, bytecode, locals, and reference fields. The expanded selected-record scan of installed Oblivion.esm typed 3,817 DIAL, 19,278 INFO, 390 QUST, and 2,393 SCPT records within 1,144,820 selected records; prior CELL/LAND/reference checks still passed (31,823/31,823 LAND linked). | Structural parse and typed counts only; quest response/script behavior and field-by-field validation across all records remain open. |
| Working tree | Filtered installed `Oblivion.esm` audit now covers 1,118,942 selected records. Typed counts: ALCH/INGR/MISC/WEAP/ARMO/CLOT/BOOK/SPEL/ENCH/CREA = 253/173/407/1,319/996/604/887/1,137/1,542/914; all selected records reached their typed parsers. Existing CELL/LAND/NPC assertions also passed. | Confirms record dispatch/counts against retail data, not every decoded field value; DLC/mod semantics, creature sound semantics, and effect interpretation remain open. |
| `dev-v0.1.5-alpha3` working tree | TES4 NPC_ parsing now reads ACBS level/fatigue/magicka/gold fields, the 33-byte DATA skill/health/attribute layout, AIDT services/training fields, repeated SNAM faction membership, and race/class/script/inventory/spell links. The filtered installed-master scan typed 2,482 NPC_ records and confirmed selected record counts match. Schema cross-check: [xEdit TES4 NPC_ definition](https://raw.githubusercontent.com/TES5Edit/xedit-backup/master/wbDefinitionsTES4.pas). | Filtered records only; complete appearance/FaceGen, actor construction, AI package behavior, and full-install body validation remain open. |
| Working tree | Oblivion exterior LAND realization resolves quadrant BTXT base textures and ATXT/VTXT overlays into normalized per-vertex weights in Wraithguard, then supplies texture-array layers to Godowind while retaining terrain mesh collision. Synthetic overlay ordering, alpha composition, quadrant indexing, and invalid VTXT index tests pass; full Godowind extension link and all 24 CTest cases pass. | Runtime visual confirmation against a retail Oblivion tile, terrain texture path correctness, seams/edges, step-4 coverage, and gameplay transitions remain open. Schema reference: [xEdit FO3 LAND format](https://tes5edit.github.io/fopdoc/Fallout3/Records/LAND.html), shared format cross-check only. |
| `dev-v0.1.5-alpha3` working tree | REFR records now retain record flags plus selected XOWN/XRNK, XLOC lock level/key/flags, XESP enable-parent, XCNT, XLKR, XTRG, and XEMI fields. Oblivion fixture assertions pass; both desktop build/test presets pass. | Synthetic selected-field coverage only; no retail-wide REFR body audit, complete field coverage, or runtime use of ownership/locks/links. |
| `dev-v0.1.5-alpha3` working tree | WEAP dispatch passes an explicit game identity; the synthetic Oblivion fixture verifies its 30-byte DATA layout and ANAM/ENAM fields, while FO3/FNV fixtures verify selected DATA, DNAM, CRDT, and FNV WMI1 fields. | Synthetic selected-field coverage only; no retail FO3/FNV validation, full WEAP coverage, or weapon runtime behavior. |
| `dev-v0.1.5-alpha3` working tree | ARMO parsing now reads Oblivion's 14-byte DATA (`strength`, `value`, `health`, `weight`) and BMDT flags separately; fixture also covers the enchantment link. Schema cross-check: [Wrye Bash Oblivion ARMO definition](https://github.com/wrye-bash/wrye-bash/blob/dev/Mopy/bash/game/oblivion/records.py). | Synthetic selected-field coverage; retail plugin audit, armor formulas, and actor wear/rendering remain open. |
| `dev-v0.1.5-alpha3` working tree | CLOT parsing now reads the Oblivion 8-byte value/weight DATA and its BMDT slots, ANAM charge, enchantment/script links, and gender-specific model/icon paths; the synthetic fixture checks these fields. Schema cross-check: [Wrye Bash Oblivion CLOT definition](https://github.com/wrye-bash/wrye-bash/blob/dev/Mopy/bash/game/oblivion/records.py). | Synthetic fields only; retail audit and actor clothing assembly remain open. |
| `dev-v0.1.5-alpha3` working tree | BOOK parsing now bounds-checks and decodes its 10-byte DATA, including signed skill IDs; TES4 fixture verifies text and selected icon/script/enchantment/charge/sound links. | Synthetic selected-field coverage; retail plugin verification and in-engine book presentation remain open. |
| `dev-v0.1.5-beta` working tree | Corrected pre-4.1 versus 4.1+ NetImmerse boolean widths in legacy scene, geometry, and texturing fields; added bounded generic 10.0.1.0 prefix recovery that rejects binary object names and invalid block references; and gated `NiTriShapeData.Has Triangles` at version 10.1.0.0. Synthetic regressions pass. The installed Oblivion root-marker NIF sample converts 27/27 assets to glTF, including `targetsafezone.nif`, whose block sequence now reaches `NiTriShapeData`. | Selected root-level assets only. This does not establish broad Oblivion NIF/KF coverage, collision reconstruction, texture/material fidelity, or conversion of the full mesh archive. |
| `dev-v0.1.5-beta` working tree | The Tools Video tab starts BIK conversion on a worker and polls progress without pausing UI processing. The preview transcode is now capped at 480×270, 10 FPS and uses a versioned cache filename. A manual conversion of installed `Oblivion iv logo.bik` produced a valid OGV, then Godot 4.3 headless decoded it and exposed a 480×272 video texture after three seconds. External and embedded FFmpeg codec pools are limited to one codec worker. | Desktop conversion runs around 0.6× clip speed on this two-core host. This checks playback decode but not interactive Tools-tab responsiveness or Android embedded conversion; lower output size/rate is a CPU-load mitigation. |
| Current working tree | Split `Scene::to_legacy_info` and `Scene::to_scene` into `nif_scene_convert.cpp`, reducing the parser translation unit while preserving its public API. The installed Oblivion retail NIF audit now passes `restoration.nif` and `obminetrap01.nif`; `battle.nif` remains open at an invalid `NiNode` boundary after Havok collision blocks. | This is a code-organization improvement and a three-file audit, not broad NIF compatibility. Collision fidelity, full archive conversion, and the remaining `battle.nif` boundary failure remain open. |
| | | |
