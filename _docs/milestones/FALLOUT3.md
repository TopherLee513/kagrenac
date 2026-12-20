# FALLOUT3

- [x] Decode TES4-family MISC `DATA` value/weight fields from the 8-byte payload; synthetic parser assertion passes.
- [x] Decode Fallout ALCH weight and ENIT value/flags, withdrawal effect, addiction chance, and consume sound; retain paired effect IDs and raw EFIT bytes. Synthetic FO3/FNV layout assertions pass. Schema references: [FO3 ALCH](https://tes5edit.github.io/fopdoc/Fallout3/Records/ALCH.html), [effect subrecords](https://tes5edit.github.io/fopdoc/Fallout3/Records/Subrecords/Effect.html).
- [x] Decode TES4-family SPEL `SPIT` and ENCH `ENIT` headers; retain EFID FormIDs, raw EFIT fields, and associated CTDA bytes. Synthetic family-dispatch fixtures pass. Schema references: [FO3 SPEL](https://tes5edit.github.io/fopdoc/Fallout3/Records/SPEL.html), [FO3 ENCH](https://tes5edit.github.io/fopdoc/Fallout3/Records/ENCH.html), [effect collection](https://tes5edit.github.io/fopdoc/Fallout3/Records/Subrecords/Effect.html).
- [x] Parse FO3/FNV CREA sound-event groups and per-sound chance values from CSDT/CSDI/CSDC blocks. Synthetic FO3/FNV fixtures pass. Schema reference: [FO3 CREA](https://tes5edit.github.io/fopdoc/Fallout3/Records/CREA.html).
- [x] Decode Fallout DIAL type/flags and float PNAM priority plus INFO type/next-speaker/16-bit flags, QSTI/TPIC links, and response text in a synthetic family fixture. Response collections/TRDT, embedded scripts, ordered links, and retail plugin verification remain open. Schema references: [FO3 DIAL](https://tes5edit.github.io/fopdoc/Fallout3/Records/DIAL.html) and [FO3 INFO](https://tes5edit.github.io/fopdoc/Fallout3/Records/INFO.html).
- [x] Decode TES4-family SCPT SCHR reference/compiled/local counts and script type, preserve its raw header and SLSD local metadata, read SCDA bytecode and SCRO FormIDs, and retain each SCVR name once. Synthetic Oblivion/FO3/FNV fixtures pass; script bytecode interpretation/execution and retail validation remain open. Schema reference: [FO3 script collection](https://tes5edit.github.io/fopdoc/Fallout3/Records/Subrecords/Script.html).
- [x] Decode FO3/FNV QUST flags, priority, delay, signed stage indexes, stage log flags/text, objective indexes/descriptions/targets, and SCRI/ICON links with a synthetic family fixture. Quest-state behavior, embedded result scripts, and retail plugin validation remain open. Schema reference: [FO3 QUST](https://tes5edit.github.io/fopdoc/Fallout3/Records/QUST.html).

Mark items complete only with implementation and verification evidence; keep runtime completion separate from record-decoding coverage.

Keep FO3 record meaning in Keening, asset decoding in Sunder, portable world
reconstruction in Wraithguard, and target realization in adapters. Godowind's
GDExtension should not become a Fallout-specific reconstruction layer. Follow
the planned [`dev-v0.1.5` boundary](DEV_V0.1.5.md) while verifying FO3
independently from Oblivion and FNV.

Fallout 3 and New Vegas share Keening's `tes4` parser and Sunder's TES4-family
asset path. This checklist is the shared Fallout support milestone. New Vegas
differences stay in [FALLOUTNV.md](FALLOUTNV.md). Wraithguard selects Fallout 3
or New Vegas when it requests records and assets; that selection applies field
differences inside the shared pipeline instead of building a second library.

## Foundation

- [x] Expose Fallout 3 in the Godowind game selector, store its install path separately, validate `Fallout3.esm` as TES4, and default the scanned load order to that master.
- [x] Build `Vault101Demo` from the installed Fallout3.esm in the Godot runtime smoke test: 539 placed references, 367 decoded visuals, and 47 collision bodies. Three locked doors were discovered, and the shared debug-unlock helper clears their locked state. The cell has no `XMarkerHeading`; current test spawning falls back to the cell origin and needs in-game validation.
- [ ] Load Fallout3.esm into a playable Vault 101 start cell with collision, a player controller, and working door locks/transitions.

### Shared asset/container preflight (verified; not full game support)

- [x] Identify the TES4-family BSA header and Fallout 3 v104 archive; verify default zlib compression and a per-file uncompressed override with a synthetic archive (`sunder_bsa_audio`). This does not establish compatibility with retail archives or all v104 flags.
- [x] Detect BIKf/BIKb/BIKi and NetImmerse NIF signatures for asset routing (`sunder_format_detection`).
- [x] Decode FO3 modern NIF string-table references, 32-bit AV flags, and conditional NiMaterialProperty fields. Synthetic fixtures pass; a retail marker audit converted 15/15 selected NIFs from `Fallout - Meshes.bsa` to glTF. This is a small marker subset, not broad NIF coverage.
- [x] Decode FO3 LVLC/LVLI/LVLN list metadata and 12-byte LVLO level/reference/count entries (`keening_fo3_dispatch`, synthetic fixture).
- [x] Decode selected FO3 NPC_ ACBS/DATA/DNAM/AIDT fields, SNAM factions, and race/class/template links (`keening_fo3_dispatch`, synthetic fixture); runtime actor construction remains open.
- [x] Decode selected FO3 placed-reference XOWN/XRNK, XLOC, XESP, XCNT, XLKR, XTRG, and XEMI fields plus record flags (shared TES4 parser fixture); retail FO3 validation remains open.
- [x] Decode selected FO3 AMMO identity, model/icon paths, DATA speed/flags/value/clip rounds, and YNAM/ZNAM pickup/drop sounds (`keening_fo3_dispatch`, synthetic fixture).
- [x] Decode selected FO3 CREA ACBS/DATA fields, creature-specific template/combat/body links, repeated factions, inventory counts, spells, and sound inheritance (`keening_fo3_dispatch`, synthetic fixture).
- [x] Decode selected FO3 WEAP DATA, DNAM, and CRDT fields with game-specific layouts (`keening_fo3_dispatch`, synthetic fixture); retail validation and weapon behavior remain open.
- [x] Decode selected FO3 ARMO DATA, DNAM armor rating/threshold, BMDT flags, model/icon variants, and linked records (`keening_fo3_dispatch`, synthetic fixture); actor wear/rendering remains open.
- [x] Decode FO3 BOOK 10-byte DATA (flags, signed skill, value, weight), text, icons, script, and pickup/drop sounds in `keening_fo3_dispatch`; retail validation remains open.
- [x] Decode FO3 NAVM DATA counts, vertices, packed triangles, cover data, door references, external connections, and opaque grid payloads. Synthetic NAVM payload and FO3 dispatch fixtures pass; a full audit typed all 7,198 NAVM records in the installed Fallout3.esm. Link resolution and navgraph/pathfinding behavior remain open. Schema: [FO3 NAVM](https://tes5edit.github.io/fopdoc/Fallout3/Records/NAVM.html).
- [x] Decode FO3 IDLE editor/model path, animation-group and loop timing fields, flags, parent/sibling links, and preserve CTDA/model metadata bytes. Synthetic packed-field and registry-dispatch fixtures pass; a full audit typed all 1,247 IDLE records in the installed Fallout3.esm. KF interpretation and animation playback remain open. Schema: [FO3 IDLE](https://tes5edit.github.io/fopdoc/Fallout3/Records/IDLE.html), [model collection](https://tes5edit.github.io/fopdoc/Fallout3/Records/Subrecords/Model.html).
- [x] Decode FO3 NOTE identity, display/model/icon paths, note type, quest and sound links, texture path, and preserve TNAM bytes because the schema allows either text or a DIAL FormID. Synthetic payload/dispatch tests pass; the installed Fallout3.esm audit typed all 840 NOTE records. Resolving TNAM topic links and presenting note content remain open. Schema: [FO3 NOTE](https://tes5edit.github.io/fopdoc/Fallout3/Records/NOTE.html).
- [x] Decode FO3 TERM identity/description/model, hacking difficulty/flags/server type, loop sound/password note/script links, and ordered menu items with conditions and raw embedded-script subrecords. Synthetic multi-item grouping/dispatch tests pass; the installed Fallout3.esm audit typed all 378 TERM records. Terminal UI, hacking gameplay, and script execution remain open. Schema: [FO3 TERM](https://tes5edit.github.io/fopdoc/Fallout3/Records/TERM.html).
- [x] Decode FO3 IDLM flags, declared animation count, timer, IDLE FormID array, and retain the bounds/count/animation payloads. Synthetic payload and registry-dispatch tests pass; the installed Fallout3.esm audit typed all 122 IDLM records. Marker placement and animation playback remain open. Schema: [FO3 IDLM](https://tes5edit.github.io/fopdoc/Fallout3/Records/IDLM.html), [IDLA array](https://tes5edit.github.io/fopdoc/Fallout3/Records/Subrecords/IDLA.html).
- [x] Decode FO3 AVIF editor/display names, description, large/small icon paths, and short name. Synthetic payload and registry-dispatch tests pass; the installed Fallout3.esm audit typed all 60 AVIF records. Mapping these definitions to runtime actor values and gameplay remains open. Schema: [FO3 AVIF](https://tes5edit.github.io/fopdoc/Fallout3/Records/AVIF.html).
- [x] Decode FO3 VTYP editor IDs and DNAM voice flags. Synthetic payload and registry-dispatch tests pass; the installed Fallout3.esm audit typed all 75 VTYP records. Resolving voice assets and applying dialogue voice behavior remain open. Schema: [FO3 VTYP](https://tes5edit.github.io/fopdoc/Fallout3/Records/VTYP.html).
- [x] Decode FO3 ANIO editor ID, model path/metadata, and IDLE animation FormID. Synthetic payload and registry-dispatch tests pass; the installed Fallout3.esm audit typed all 101 ANIO records. Asset assembly and animation playback remain open. Schema: [FO3 ANIO](https://tes5edit.github.io/fopdoc/Fallout3/Records/ANIO.html).
- [x] Decode FO3 WTHR cloud layers, time-of-day colors, fog, weather parameters, lightning color, image-space links, and sound types; decode CLMT weather/chance/global rows, sun textures, and timing. Synthetic payload assertions pass, and an installed Fallout3.esm audit typed all 27 WTHR and 18 CLMT records (17 climates contain weather rows). Runtime sky, transitions, precipitation, and sound playback remain open. Schemas: [FO3 WTHR](https://tes5edit.github.io/fopdoc/Fallout3/Records/WTHR.html), [FO3 CLMT](https://tes5edit.github.io/fopdoc/Fallout3/Records/CLMT.html).
- [x] Decode FO3 WATR identity, noise map, opacity/flags/material, sound and actor-effect links, damage, day/night/underwater related-water links, and the 196-byte visual block (fog, colors, rain/displacement, noise, and surface values). Synthetic field-offset assertions pass, and an installed Fallout3.esm audit typed all 53 WATR records. Wraithguard resolves CELL water links into a portable surface description, and Godowind applies the shallow color, opacity, and shininess-derived roughness; the portable resolver test and Godot extension build pass. Animated shader behavior, fog-volume rendering, and damage application remain open. Schema: [FO3 WATR](https://tes5edit.github.io/fopdoc/Fallout3/Records/WATR.html).
- [x] Decode FO3 GRAS density/slope/water constraints, placement variation, wave period and flags, plus TREE NIF/icon/SpeedTree seed, leaf motion and billboard fields. Synthetic field assertions pass; the installed master audit verifies all 9 GRAS and 9 TREE records. Runtime maps TREE base FormIDs to their NIF paths; terrain-driven grass scattering and SpeedTree animation remain open. Schemas: [FO3 GRAS](https://tes5edit.github.io/fopdoc/Fallout3/Records/GRAS.html), [FO3 TREE](https://tes5edit.github.io/fopdoc/Fallout3/Records/TREE.html).
- [x] Decode FO3 REGN worldspace/map metadata, polygon areas, typed RDAT entries, TREE/STAT/LTEX object placement rows, GRAS lists, weather chances/globals, sounds, and music links. Synthetic nested-entry assertions and installed Fallout3.esm record-count checks pass. Applying region rules to terrain scatter and runtime weather selection remains open. Schema: [FO3 REGN](https://tes5edit.github.io/fopdoc/Fallout3/Records/REGN.html).
- [x] Decode FO3 FURN model/display/script links and retain furniture marker flags. Synthetic payload assertions pass; the installed master audit checks all 183 FURN records. Runtime routes FURN base FormIDs through the existing NIF scene builder; in-game sit/animation behavior remains open. Schema: [FO3 FURN](https://tes5edit.github.io/fopdoc/Fallout3/Records/FURN.html).

- [ ] Record groups and FormIDs
- [ ] Master dependencies and overrides
- [ ] BSA and NIF variants
- [ ] Textures and materials
- [ ] Weapon geometry
- [ ] Skeletons and animations
- [ ] Worldspaces and terrain
- [ ] Interiors
- [x] FO3 NAVM record decoding (see scoped coverage and remaining navgraph work above).
- [ ] NPCs and creatures
- [x] FO3 terminal record decoding and selected DIAL/INFO fields (terminal interactions and full dialogue behavior remain open).
- [ ] Audio, radio and lip data

## Gameplay

- [ ] SPECIAL
- [ ] Skills and perks
- [ ] Character creation and progression
- [ ] Health, AP and radiation
- [ ] Firearms and ammunition
- [ ] Reloading and condition
- [ ] Repair
- [ ] Body-part damage
- [ ] Armor and damage resistance
- [ ] Melee and explosives
- [ ] VATS
- [ ] Inventory and equipment
- [ ] Consumables and effects
- [ ] Pip-Boy
- [ ] Lockpicking and hacking
- [ ] Dialogue and karma
- [ ] Factions and companions
- [ ] AI and navigation
- [ ] Scripts and quests
- [ ] Save/load

## Release

- [ ] Base campaign
- [ ] Operation Anchorage
- [ ] The Pitt
- [ ] Broken Steel
- [ ] Point Lookout
- [ ] Mothership Zeta
- [ ] Independent FO3 build
- [ ] Representative mods
- [ ] Streaming, baking and hybrid verification
- [ ] Performance and regression tests

## Verification log

| Working tree | Godot headless runtime smoke test loaded the installed `Fallout3.esm`, built `Vault101Demo` (539 references, 367 visuals, 22 colliders), and passed the shared debug-unlock helper on three locked doors. | Scene construction and lock-state helper are verified. There was no `XMarkerHeading`, so spawn uses the cell-origin fallback; player targeting/movement, actual door opening and transitions, visual inspection, sound, and gameplay start sequence remain unverified. |
| Commit | Build/test evidence | Status or blocker |
|---|---|---|
| Working tree | All 16 installed Fallout 3 GOTY v104 BSAs index successfully; 20-entry compressed/uncompressed samples extracted 320/321 files. | `Fallout - Misc.bsa` entry `menus/s.txt` declares four output bytes but its stored zlib stream is incomplete; remaining archive contents and all v104 flags are not exhaustively validated. |
| Working tree | Sunder converts 300/300 NIFs from a stratified sample of the installed `Fallout - Meshes.bsa` to glTF. A synthetic 20.2.0.7 fixture verifies the FO3 `NiTexturingProperty` layout ends after its fixed texture/decal slots; `NiControllerSequence` and `NiFloatExtraDataController` alignment fixtures also pass. | Sample only; other stream versions, KF coverage, and the rest of the archive remain open. |
| Working tree | Keening's full audit of the installed Fallout 3 GOTY `Fallout3.esm` (718,951 records) dispatches all 7,198 NAVM records to typed `NavmeshRecord` values. The semantic audit reports `navmeshes=7198`; synthetic FO3 packed-field and registry-dispatch tests pass. | Retail record dispatch/count verified; NAVM link semantics and runtime navigation/pathfinding are not implemented. No proprietary game data was added to the repository. |
| Working tree | Keening's full audit of the installed Fallout 3 GOTY `Fallout3.esm` also dispatches all 1,247 IDLE records to typed animation records. The semantic audit reports `idle_animations=1247`; synthetic DATA/ANAM, raw condition/model metadata, and FO3 registry-dispatch tests pass. | KF data parsing, animation skeleton reconstruction, and playback remain open. No proprietary game data was added to the repository. |
| Working tree | Keening's full audit of the installed Fallout 3 GOTY `Fallout3.esm` also dispatches all 840 NOTE records to typed note records. The semantic audit reports `notes=840`; synthetic fixtures verify NOTE links/assets and preserve TNAM both for raw FormID bytes and terminated text. | The schema permits TNAM to be a cstring or DIAL FormID; without a proven discriminator, raw bytes are retained and topic resolution remains open. No proprietary game data was added to the repository. |
| Working tree | Keening's full audit of the installed Fallout 3 GOTY `Fallout3.esm` dispatches all 378 TERM records to typed terminals. The semantic audit reports `terminals=378`; synthetic tests cover multi-item grouping, conditions, menu note/submenu links, and raw embedded-script fields. Schema: [FO3 TERM](https://tes5edit.github.io/fopdoc/Fallout3/Records/TERM.html). | Runtime terminal UI, hacking checks, and scripts remain open. No proprietary game data was added to the repository. |
| Working tree | Keening's full audit of the installed Fallout 3 GOTY `Fallout3.esm` dispatches all 122 IDLM records to typed idle markers. The semantic audit reports `idle_markers=122`; synthetic tests verify IDLF/IDLC/IDLT/IDLA and preserve raw IDLA data. Schema: [FO3 IDLM](https://tes5edit.github.io/fopdoc/Fallout3/Records/IDLM.html) and [IDLA](https://tes5edit.github.io/fopdoc/Fallout3/Records/Subrecords/IDLA.html). | Marker placement, animation selection, and playback remain open. No proprietary game data was added to the repository. |
| Working tree | Keening's full audit of installed Fallout 3 GOTY `Fallout3.esm` dispatches all 60 AVIF records; the semantic audit reports `actor_value_info=60`. Synthetic assertions verify names, descriptions, icon paths, and short name. Schema: [FO3 AVIF](https://tes5edit.github.io/fopdoc/Fallout3/Records/AVIF.html). | Runtime actor-value mapping, SPECIAL/skill behavior, and presentation remain open. No proprietary game data was added to the repository. |
| Working tree | Keening's full audit of installed Fallout 3 GOTY `Fallout3.esm` dispatches all 75 VTYP records; the semantic audit reports `voice_types=75`. Synthetic tests verify EDID and DNAM flags. Schema: [FO3 VTYP](https://tes5edit.github.io/fopdoc/Fallout3/Records/VTYP.html). | Voice asset resolution and dialogue playback remain open. No proprietary game data was added to the repository. |
| Working tree | Keening's full audit of installed Fallout 3 GOTY `Fallout3.esm` dispatches all 101 ANIO records; the semantic audit reports `animated_objects=101`. Synthetic tests verify model path/metadata and linked IDLE FormID. Schema: [FO3 ANIO](https://tes5edit.github.io/fopdoc/Fallout3/Records/ANIO.html). | Model realization and animation playback remain open. No proprietary game data was added to the repository. |
| `dev-v0.1.5-alpha2` working tree | `sunder_nif_schema` fixture verifies FO3 `20.2.0.7` stream version 34 and its filepath export-string field before the block table. | Synthetic header only; FO3 NIF block semantics and retail asset conversion remain open. |
| `dev-v0.1.5-alpha2` working tree | Shared TES4 parser fixture checks little-endian stream header decoding for FormID, compressed flag, and plugin header size; this code is shared by FO3. | Synthetic parser coverage only; FO3-specific record semantics and retail plugin verification remain open. |
| `dev-v0.1.5-alpha2` working tree | `sunder_bsa_audio` passed with a synthetic v104 archive containing default-compressed and per-file-uncompressed assets; `keening_fo3_dispatch` confirms FO3 selects BSA v104. | Synthetic-only archive layout and payload verification; retail Fallout 3 BSA inspection and full flag coverage remain open. |
| `dev-v0.1.5-alpha2` working tree | NIF schema tests select FO3 `20.2.0.7` BS stream version 34 and its Havok material alternative; shared schema traversal now evaluates file/user/stream version expressions. | Synthetic layout verification only. No retail FO3 NIF/BSA corpus has been audited or converted. |
| `dev-v0.1.5-alpha2` working tree | Shared TES4 MAST-slot FormID resolver is covered by synthetic ordering/slot cases and an ESMReader integration fixture. | Resolver behavior against retail Fallout 3 load orders and FO3-specific FormID/override rules remains unverified. |
| `dev-v0.1.5-beta` working tree | Shared TES4-family CELL override handling now preserves omitted settings and earlier placed references, and removes deleted CELL records; synthetic layer tests pass for TES4, FO3, and FNV dispatch. | Retail FO3 override behavior and general FormID remapping remain unverified. |
| `dev-v0.1.5-alpha2` working tree | ESMReader now decodes the FO3 24-byte main-record header (including revision, form version, and unknown field) and 24-byte GRUP header (16-bit stamp plus preserved six-byte tail). FO3/FNV CTest fixtures exercise nested groups and record payloads with these widths. Schema references: [xEdit FO3 record format](https://tes5edit.github.io/fopdoc/Fallout3/Records.html) and [group format](https://tes5edit.github.io/fopdoc/Fallout3/Groups.html). | Synthetic format verification only; no retail Fallout 3 ESM/ESP scan yet. |
| `dev-v0.1.5-alpha2` working tree | FO3 CELL fixture now verifies 12-byte XCLC (including hide-land quad flags), 40-byte XCLL (including fog power), DATA no-LOD-water semantics, multiple regions, water-noise texture, image-space/climate/encounter-zone/acoustic-space/music FormIDs, and owner/rank fields. | Synthetic record fixture only; retail Fallout 3 CELL records and remaining FO3 semantics are still unaudited. |
| `dev-v0.1.5-alpha2` working tree | FO3 WRLD fixture verifies WNAM/PNAM, XEZN, CNAM, NAM2/NAM3/NAM4, DNAM, MNAM/ONAM, ICON/MICO, DATA, NAM0/NAM9, INAM/ZNAM, and canopy/water paths. Schema references: [xEdit FO3 WRLD definition](https://tes5edit.github.io/fopdoc/Fallout3/Records/WRLD.html). | Synthetic only; retail Fallout 3 worldspace records remain unaudited. |
| `dev-v0.1.5-alpha2` working tree | Shared TES4 LAND decoder now has synthetic coverage for signed 33×33 VHGT deltas, VNML/VCLR arrays, VTEX FormIDs, and BTXT/ATXT/VTXT layers. Schema reference: [xEdit FO3 LAND definition](https://tes5edit.github.io/fopdoc/Fallout3/Records/LAND.html). | Synthetic only; retail Fallout 3 terrain and coordinate association remain unaudited. |
| `dev-v0.1.5-alpha3` working tree | Shared list decoder covers Fallout 3 LVLC/LVLI/LVLN kinds, LVLD chance-none, LVLF flags, LVLG global, and 12-byte LVLO count/reference fields. `keening_fo3_dispatch` passes the family-specific fixture. Schema references: [xEdit FO3 LVLC](https://tes5edit.github.io/fopdoc/Fallout3/Records/LVLC.html) and [LVLI](https://tes5edit.github.io/fopdoc/Fallout3/Records/LVLI.html). | Synthetic coverage only; FO3 retail plugins, nested-list resolution, and runtime list evaluation remain open. |
| `dev-v0.1.5-alpha3` working tree | FO3/FNV NPC_ fixture verifies the distinct 24-byte ACBS, 12-byte DATA SPECIAL/health block, 28-byte DNAM values/offsets, 20-byte AIDT, and repeated faction/template/appearance references. Schema cross-check: [xEdit FO3 NPC_](https://tes5edit.github.io/fopdoc/Fallout3/Records/NPC_.html), [ACBS](https://tes5edit.github.io/fopdoc/Fallout3/Records/Subrecords/ACBS.html), and [AIDT](https://tes5edit.github.io/fopdoc/Fallout3/Records/Subrecords/AIDT.html). | Synthetic-only FO3/FNV records; retail FO3 data and runtime actor assembly remain open. |
| `dev-v0.1.5-alpha3` working tree | Shared TES4 reference decoding now retains selected ownership, lock/key, enable-parent, count, linked-reference, target, and emittance fields. The FO3-family schema lists these REFR subrecords: [xEdit FO3 REFR](https://tes5edit.github.io/fopdoc/Fallout3/Records/REFR.html). | Synthetic FO3/FNV fixtures only; no retail FO3 records or full REFR schema coverage. |
| `dev-v0.1.5-alpha3` working tree | `AMMO` now decodes selected identity, asset, DATA, and pickup/drop sound fields. Synthetic FO3 fixture passes and confirms this record type is kept untyped under the Oblivion game context. Schema: [xEdit FO3 AMMO](https://tes5edit.github.io/fopdoc/Fallout3/Records/AMMO.html). | Synthetic fixture only; no retail FO3 plugin/archive audit, ammo runtime behavior, or full model/destruction collection semantics. |
| `dev-v0.1.5-alpha3` working tree | FO3 `CREA` now uses its own 24-byte ACBS and 17-byte DATA layouts, retains creature combat stats and selected links, repeated factions, counted inventory entries, and spells. The family fixture verifies these fields. Schema references: [xEdit FO3 CREA](https://tes5edit.github.io/fopdoc/Fallout3/Records/CREA.html) and [ACBS](https://tes5edit.github.io/fopdoc/Fallout3/Records/Subrecords/ACBS.html). | Synthetic-only semantic coverage; retail FO3 verification, repeated sound groups, full creature model/animation collections, and runtime construction remain open. |
| `dev-v0.1.5-alpha3` working tree | Shared WEAP parser decodes selected FO3 DATA base damage/clip fields, DNAM weapon parameters, and CRDT critical data; `keening_fo3_dispatch` passes. Schema: [xEdit FO3 WEAP](https://tes5edit.github.io/fopdoc/Fallout3/Records/WEAP.html). | Synthetic fixture only; retail Fallout 3 validation, linked model/animation behavior, and weapon runtime remain open. |
| `dev-v0.1.5-alpha3` working tree | FO3 ARMO parsing verifies 12-byte DATA value/health/weight, DNAM rating/flags/threshold, BMDT biped/general flags, model/icon variants, and selected repair, biped-list, sound, script, and enchantment links. Schema: [xEdit FO3 ARMO](https://tes5edit.github.io/fopdoc/Fallout3/Records/ARMO.html) and [BMDT](https://tes5edit.github.io/fopdoc/Fallout3/Records/Subrecords/BMDT.html). | Synthetic fixture only; no retail FO3 validation or equipment/body reconstruction. |
| `dev-v0.1.5-alpha3` working tree | Shared BOOK parser verifies FO3's 10-byte DATA (`flags`, signed skill, int32 value, float weight), text, large/small icons, script and pickup/drop sound links. Schema: [xEdit FO3 BOOK](https://tes5edit.github.io/fopdoc/Fallout3/Records/BOOK.html). | Synthetic-only coverage; no retail plugin audit, actual book asset sampling, or Pip-Boy presentation. |
| Working tree | Keening now recognizes FO3 `NAVM` records and decodes declared counts, vertices, packed triangle vertex/edge/flag fields, cover data, door references, external connections, and opaque grid bytes. A synthetic fixture verifies the field decoding; installed `Fallout3.esm` contains 7,198 NAVM records, which the full-plugin audit dispatches into typed records. Schema: [xEdit FO3 NAVM](https://tes5edit.github.io/fopdoc/Fallout3/Records/NAVM.html). | Parser retains the fields without resolving links or constructing navigation graphs. Full NAVM semantic validation and NPC/creature pathfinding remain open. |
| Working tree | Keening retains Fallout LTEX `TNAM` as a TXST FormID, and the runtime resolves its first TX00 diffuse path. Synthetic LTEX/TXST assertions pass. Installed `Fallout3.esm` smoke loaded 42,410 CELLs, 40,256 LANDs, and 51 LTEXs; worldspace 60 grid `-10_-1` built four textured surfaces and a CELL water plane. | Focused single-tile verification only; VTXT blending, LOD regions/seams, cell transitions, and playable Fallout world generation remain open. Schema references: [xEdit FO3 LTEX](https://tes5edit.github.io/fopdoc/Fallout3/Records/LTEX.html) and [LAND](https://tes5edit.github.io/fopdoc/Fallout3/Records/LAND.html). |
| `dev-v0.1.5-alpha4` working tree | Sunder retains the Bethesda NIF string table, resolves string references, reads stream-version 34 AV flags as 32-bit, and decodes FO3's conditional NiMaterialProperty layout. Synthetic `sunder_nif_schema` passes; 15/15 root marker meshes in the installed `Fallout - Meshes.bsa` convert to glTF with the direct `--bsa --game fo3` Vivec path. | Selected marker NIFs only; the rest of the retail FO3 mesh archive, KF animation, materials/textures, and runtime integration remain unaudited. No proprietary assets were copied into the repo. |
| | | |
