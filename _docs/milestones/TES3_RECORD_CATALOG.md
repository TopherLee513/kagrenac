# TES3 Record and Subrecord Support Catalog

Status: audited against the Keening source in this checkout, the installed
Morrowind/Tribunal/Bloodmoon masters, and three local vanilla `.ess` saves on
2026-12-26. This is a support inventory, not a compatibility claim. Keening
does **not** yet fully interpret every TES3 field or save-game state.

## How to read this catalog

- **Typed** means Keening has a TES3 record handler and maps at least some
  fields into a domain structure. It does not mean every field is understood.
- **Raw retained** means the generic reader keeps the record/subrecord bytes.
  `RecordParser::parse_layer` also retains source records for round-trip and
  later dispatch. Raw retention is not semantic understanding.
- Subrecord lists below are the signatures actually observed in the installed
  three GOTY masters (ESM) or the three inspected saves (ESS). Mod plugins may
  add further combinations. The meaning column describes their format role;
  some packed payloads still need field-level validation.
- ESM and ESP use the same TES3 record vocabulary. Their header/master flags
  and load-order position differ; Keening's ordered layer path is responsible
  for applying overrides. The `TES3` header is metadata, not a world object.

The installed master scan found 42 record signatures including `TES3`; all 41
non-header signatures are registered for typed dispatch in
`kagrenac/keening/src/tes3/record_registry.cpp`. `KEY` and `KEY_` are additional
Keening compatibility aliases for the key-item parser, but do not occur in
these three masters. `QUST` is also registered as an extension, but is not a
vanilla Morrowind/Tribunal/Bloodmoon record; vanilla journal entries are `INFO`
records beneath a `DIAL` whose type is Journal (`4`).

## Plugin records

| Record | Purpose and connections | Subrecords observed in the GOTY masters | Keening status |
| --- | --- | --- | --- |
| `TES3` | Plugin header: format/version, author/description, record count, and ordered master dependencies. | `HEDR`, `MAST`, `DATA` | Header and master metadata are parsed by the generic reader. Header is not in the TES3 semantic registry. Master ordering/override application exists; complete malformed-header and unusual-plugin validation still needs fixtures. |
| `ACTI` | Activator base object; model/script and optional display label. Placed through `CELL` references. | `NAME`, `MODL`, `FNAM`, `SCRI` | Typed identity, model, name, script; placement/script execution are separate runtime work. |
| `ALCH` | Consumable potion; item data, effects and optional model/icon/script. | `NAME`, `FNAM`, `MODL`, `ITEX`, `SCRI`, `ALDT`, repeated `ENAM`, `TEXT` | Typed core stats and effect identifiers/partial magnitudes. `TEXT`/book-like content and full effect semantics need review. |
| `APPA` | Alchemy apparatus. | `NAME`, `FNAM`, `MODL`, `ITEX`, `AADT` | Typed base fields and apparatus data. |
| `ARMO` | Armor item and gender/body-part world/equipped meshes. | `NAME`, `FNAM`, `MODL`, `ITEX`, `SCRI`, `ENAM`, `AODT`, repeated `INDX` + `BNAM`/`CNAM` | Typed stats and gendered body-part model tuples; icon assignment currently follows `ITEX` and should be validated against assets. |
| `BODY` | Race/gender/body-part mesh mapping used to assemble NPC bodies. | `NAME`, `FNAM`, `MODL`, `BYDT` | Typed mapping. Runtime body selection and animation remain incomplete. |
| `BOOK` | Readable/book item, skill gain or enchantment, inventory and world model. | `NAME`, `FNAM`, `MODL`, `ITEX`, `SCRI`, `ENAM`, `BKDT`, `TEXT` | Typed metadata and text. Rich formatting, skill behavior, and all text encoding cases are not established. |
| `BSGN` | Birthsign definition, description and granted powers. | `NAME`, `FNAM`, `DESC`, repeated `NPCS`, `TNAM` | Typed identity/description/power references; startup character-generation behavior is not fully implemented. |
| `CELL` | Interior/exterior cell metadata and a sequence of placed object references. References connect by object `NAME` to base records; `FRMR` identifies the placed instance and `MVRF`/`CNDT` encode moved references. | Cell header: `NAME`, `DATA`, `RGNN`, `NAM5`, `NAM9`, `WHGT`/`INTV`, `AMBI`, `NAM0`; reference stream: `FRMR`, `NAME`, `DELE`, `DATA`, `XSCL`, `FLAG`, ownership/script/sound/inventory/teleport/lock/trap/enchantment fields including `ANAM`, `BNAM`, `CNAM`, `DNAM`, `DODT`, `FLTV`, `INDX`, `INTV`, `KNAM`, `MVRF`, `NAM0`, `NAM9`, `RGNN`, `SCRI`, `SNAM`, `TNAM`, `UNAM`, `XCHG`, `XSOL` | Typed cell flags/grid, region, map color, water/fog/ambient values and many reference fields. Raw reference fields survive, but the parser has no exhaustive per-base-type reference schema; several observed fields remain opaque or context-dependent. Check `CELL` reference splitting and override/deletion handling before claiming complete placement semantics. |
| `CLAS` | Class definition and skill/attribute specialization. Referenced by NPC `CLAS`. | `NAME`, `FNAM`, `DESC`, `CLDT` | Typed class layout. |
| `CLOT` | Clothing item plus body-part mesh tuples. | `NAME`, `FNAM`, `MODL`, `ITEX`, `SCRI`, `ENAM`, `CTDT`, repeated `INDX` + `BNAM`/`CNAM` | Typed stats and gendered meshes. |
| `CONT` | Container base object, capacity/flags and initial inventory (`NPCO`); a negative NPCO count marks an entry for restocking. | `NAME`, `FNAM`, `MODL`, `SCRI`, `CNDT`, `FLAG`, `DATA`, repeated `NPCO` | Typed capacity/flags/items/count/restocking flag; runtime restock behavior, persistence, ownership and container-specific behavior need more coverage. |
| `CREA` | Creature base definition: model, attributes, AI, spells and inventory. Placed through `CELL`. | `NAME`, `FNAM`, `MODL`, `SCRI`, `CLAS`, `RACE`, `FLAG`, `SOUL`, `XSCL`, `NPDT`, `AIDT`, `AI_W`, `AI_T`, `AI_F`, `AI_E`, `AI_A`, `CNDT`, repeated `NPCO`, `NPCS` | Typed subset including AI package payloads, inventory and spells. Creature schema/flags, attack data, animation, package semantics and variant fields are not complete. `RACE` here is not the NPC `RNAM` field. |
| `DIAL` | Dialogue topic/type and parent ordering; subsequent `INFO` records carry responses/conditions. Type determines topic, greeting, persuasion or journal handling. | `NAME`, `DATA` | Typed topic/type and priority. Full topic ordering/condition execution depends on INFO resolution/runtime and is partial. |
| `DOOR` | Door base object; script and sound. Teleport destination, key, trap and lock are commonly on the placed `CELL` reference. | `NAME`, `FNAM`, `MODL`, `SCRI`, `SNAM`, `ANAM` | Typed identity/model/script; sound field interpretation needs validation. Do not treat base DOOR fields as a complete teleport record. |
| `ENCH` | Enchantment definition and repeated effect entries; referenced by item `ENAM`. | `NAME`, `ENDT`, repeated `ENAM` | Typed header and effect tuple decoder; effect flags/area/range edge cases need fixtures. |
| `FACT` | Faction ranks, requirements and reactions; NPCs reference by `FACT`. | `NAME`, `FNAM`, repeated `RNAM`, `FADT`, repeated `ANAM`/`INTV` | Typed favored attributes, all ten rank attribute/skill/faction-reputation requirement tuples, seven faction-skill slots, hidden flag and faction-reaction map, with semantic JSON round trip. Godowind evaluates promotion eligibility against the loaded definition and player attributes, skills, and faction reputation; scripted rank commands remain explicit. |
| `GLOB` | Named mutable game variable, used by scripts and dialogue conditions. | `NAME`, `FNAM`, `FLTV` | Typed name/type/value with numeric interpretation. |
| `GMST` | Game setting key/value, used by engine systems and scripts. | `NAME`, one of `STRV`, `INTV`, `FLTV` | Typed string/short/long/float value. Type and width validation is covered for core cases; engine behavior for the full setting catalog is outside parser decoding. |
| `INFO` | Dialogue response or journal entry under the preceding `DIAL`; includes filters, condition stream, response, result script and voice. `INAM` is the INFO's unique ID; its topic/quest grouping is the parent `DIAL.NAME`. | `INAM`, `PNAM`, `NNAM`, `ONAM`, `RNAM`, `CNAM`, `FNAM`, `ANAM`, `DNAM`, `NAME`, `BNAM`, `SNAM`, `DATA`, repeated `SCVR` + `INTV`/`FLTV`; journal variants also `QSTN`, `QSTF`, `QSTR` | Typed dialogue/journal routing, distinct unique INFO ID and parent topic ID, ordered topic references, speaker/player rank, gender, disposition and SCVR variable-condition evaluation. Wraithguard can test global, local, function-result, journal, item-count, dead-count, and negative identity/local conditions from caller-supplied context, requiring values for positive conditions and failing closed when unavailable. Godowind supplies Rank Requirement `02`, speaker reputation/level `03`/`58`, player reputation/level/resources/attributes/skills/gender, faction expulsion/membership/rank difference, same-gender/race, and Choice `47` from current runtime state. Wraithguard can run the supported basic MWScript subset from INFO `BNAM` fragments and return actions; live conversation dispatch and unsupported commands remain incomplete. Other engine function mappings, dialogue ordering, and runtime presentation remain incomplete. `DATA` layouts differ by record context. Condition-type reference: [TES3CS dialogue-variable docs](https://tes3cs.pages.dev/actors/dialogue/dialogue-variables). |
| `INGR` | Ingredient item and alchemy effects. | `NAME`, `FNAM`, `MODL`, `ITEX`, `SCRI`, `IRDT`, repeated `ENAM` | Typed identity/stats/effect identifiers and partial effect values. |
| `LAND` | Exterior terrain height, normals, vertex colors, texture indices and world-map data. Grid position connects to exterior `CELL`. | `INTV`, `DATA`, `VHGT`, `VNML`, `VCLR`, `VTEX`, `WNAM` | Typed terrain arrays including 65×65 height deltas and layer texture indices. Rendering, texture-index edge cases, and fidelity against the game renderer remain separate validation. |
| `LEVC` | Leveled creature list; entries refer to `CREA`/other leveled lists. | `NAME`, `DATA`, `NNAM`, repeated `CNAM` + `INTV`, observed `INDX` | Typed entries and some list flags. Selection rules, chance-none, calculate-all-levels and nested resolution require full behavior tests. |
| `LEVI` | Leveled item list; entries refer to item/leveled records. | `NAME`, `DATA`, `NNAM`, repeated `INAM` + `INTV`, observed `INDX` | Typed entries and some list flags. Selection rules and nesting are partial. |
| `LIGH` | Light item: world mesh, icon, color/radius/duration/flags and optional sound/script. | `NAME`, `FNAM`, `MODL`, `ITEX`, `SCRI`, `SNAM`, `LHDT` | Typed light data. Runtime translation to a Godot light plus optional mesh/effect/audio is a Wraithguard/Godowind concern. |
| `LOCK` | Lockpick inventory item. | `NAME`, `FNAM`, `MODL`, `ITEX`, `LKDT` | Typed item stats. |
| `LTEX` | Terrain texture table entry. `LAND/VTEX` indices resolve through its index to texture path. | `NAME`, `INTV`, `DATA` | Typed ID/index/path. Texture normalization and missing-reference reporting are downstream. |
| `MGEF` | Magic-effect definition: icon, particle texture, visuals and sound IDs. Referenced by spell/enchantment effect tuples. | `INDX`, `MEDT`, `ITEX`, `PTEX`, `CSND`, `BSND`, `HSND`, `ASND`, `CVFX`, `BVFX`, `HVFX`, `AVFX`, `DESC` | Typed effect metadata and asset references; complete MEDT bit meanings and runtime effect behavior are not covered. |
| `MISC` | Miscellaneous inventory item. | `NAME`, `FNAM`, `MODL`, `ITEX`, `SCRI`, `MCDT` | Typed identity/stats; item classification and asset resolution are separate. |
| `NPC_` | NPC base definition: race/class/faction, attributes, skills, inventory, spells and AI. Placed in `CELL`; race meshes resolve through `BODY`; `BNAM` and `KNAM` link NPC-specific head/hair BODY records. | `NAME`, `FNAM`, `MODL`, `SCRI`, `ANAM`, `CLAS`, `RNAM`, `FLAG`, `FACT`, `NPDT`, `AIDT`, `AI_W`, `AI_T`, `AI_F`, `AI_E`, `AI_A`, `CNDT`, repeated `NPCO`, repeated `NPCS`; observed in expansions: `BNAM`, `KNAM`, `DODT`, `DNAM` | Typed subset. Keening reads `RNAM`, `BNAM`, and `KNAM`; Wraithguard resolves race/gender skin, specific head/hair and armor/clothing body-slot candidates from inventory. NPC inventory does not declare equipped state, so outfit candidate ordering is a heuristic. Full faction ranks, AI semantics, animation and save-state remain incomplete. |
| `PGRD` | Cell pathgrid nodes and connectivity for navigation/AI. | `NAME`, `DATA`, `PGRP`, `PGRC` | Typed point/connection arrays. Navigation mesh conversion and edge validation remain downstream. |
| `PROB` | Probe inventory item. | `NAME`, `FNAM`, `MODL`, `ITEX`, `PBDT` | Typed item stats. |
| `RACE` | Race attributes, skill bonuses, heights/weights and powers; NPC `RNAM` refers here. | `NAME`, `FNAM`, `DESC`, `RADT`, repeated `NPCS` | Typed primary data. Racial powers and all creation/gameplay effects are not fully resolved. |
| `REGN` | Region names, weather chance weights, ambient sound names, map display name and climate/color. Cells reference a region. | `NAME`, `FNAM`, `BNAM`, `CNAM`, `WEAT`, repeated `SNAM`; `WNAM` appears in ESS | Typed weather weights/sounds and basic labels. `CNAM` climate/color is observed but not currently decoded; `WNAM` save-region state is raw only. |
| `REPA` | Repair item. | `NAME`, `FNAM`, `MODL`, `ITEX`, `RIDT` | Typed item stats. |
| `SCPT` | Compiled MWScript, local variable declarations and source text. `SCRI` references attach scripts to base/placed objects. | `SCHD`, `SCVR`, `SCDT`, `SCTX` | Typed header, locals, bytecode and source retention. Source parsing retains nested block structure; Wraithguard executes a limited subset including conditionals, bounded `while`, local arithmetic, mutable game-global assignment across dispatches, journal state, `GetItemCount` (including same-script player AddItem/RemoveItem ordering), message boxes, magic-menu toggles, and player inventory actions. Analysis marks commands the basic executor handles so callers can inspect unsupported operations. Other engine functions, complete opcode coverage, live INFO result dispatch, and retail quest execution remain incomplete. |
| `SKIL` | Skill metadata and governing attribute/use values. Referenced by class, race and book data. | `INDX`, `SKDT`, `DESC` | Typed skill fields. Use progression formulas and all semantics need validation. |
| `SNDG` | Sound generator type used by placed-object/event sound behavior. | `NAME`, `DATA`, `SNAM`, `CNAM` | Typed type/flags and sound ID subset. Trigger/actor/event mapping is partial. |
| `SOUN` | Named sound asset with volume/range. Other records reference its ID. | `NAME`, `FNAM`, `DATA` | Typed filename and byte parameters. Audio import/streaming is downstream. |
| `SPEL` | Spell definition and repeated magic-effect entries. NPCs can reference spells with `NPCS`. | `NAME`, `FNAM`, `SPDT`, repeated `ENAM` | Typed header/effects. Casting, cost, target and effect execution are gameplay work. |
| `SSCR` | Start-script name/reference list used by startup flow. | `NAME`, `DATA` | Typed simple entry. Startup ordering/execution is not a complete engine implementation. |
| `STAT` | Static mesh base object; placed via CELL references. | `NAME`, `MODL` | Typed identity/model only. Mesh parsing/material/collision correctness is handled by Sunder/Wraithguard and is not implied by this record handler. |
| `WEAP` | Weapon inventory item and world/equipped model plus combat stats. | `NAME`, `FNAM`, `MODL`, `ITEX`, `SCRI`, `ENAM`, `WPDT` | Typed stats and links. Attack/equipment behavior and asset compatibility need runtime coverage. |

### Signatures in the three inspected vanilla saves

The local `.ess` scan found these top-level records and nested signatures.
The save reader currently does **not** decode the complete set: its vanilla
metadata path asks `ESMReader` only for `SAVE`, `GMDT`, `NPC_`, `NPCC`, `REFR`,
`CELL`, and `PCDT`, then extracts a limited set of player fields.

| ESS record | Nested subrecords observed | Current use/meaning and support |
| --- | --- | --- |
| `TES3` | `HEDR`, `MAST`, `DATA`, `GMDT`, `SCRD`, `SCRS` | Save/plugin header and save-specific data. Master names are read; full save header/state semantics are not modeled. |
| `GAME` | `GMDT` | Global save metadata; character/cell strings are partially read from the known fixed layout. |
| `CELL` | `NAME`, `DATA`, `FRMR`, `MVRF`, `CNDT`, `DELE`, `XSCL`, `NAM9`, `WHGT`, `INTV`, `FLTV`, `DODT`, `DNAM`, `ANAM`, `CHRD`, `CRED`, `ACDT`, `ACSC`, `ACSL`, `ACTN`, `FGTN`, `LSTN`, `LVCR`, `MNAM`, `NAM8`, `ND3D`, `SCRI`, `SLCS`, `SLFD`, `SLSD`, `STPR`, `ZNAM`, `XCHG`, `XSOL` | Saved cell and changed references/actors. The base CELL parser handles only a subset. Most save-only change records are not applied. |
| `REFR` | `NAME`, `FRMR`, `DATA`, `ACDT`, `ACSC`, `ACSL`, `CHRD`, `FGTN`, `ND3D`, `STPR` | Saved player reference/state. `playersavegame` transform and a subset of `ACDT` health/fatigue/magicka/attributes are extracted. |
| `NPC_` | `NAME`, `FNAM`, `CLAS`, `RNAM`, `FLAG`, `FACT`, `NPDT`, `AIDT`, `AI_W`, `ANAM`, `BNAM`, `KNAM`, `SCRI`, `NPCO`, `NPCS` | Player/base actor fields; only a subset is used for metadata and spawning. |
| `NPCC` | `NAME`, `NPDT`, `NPCO`, `SCRI`, `AI_T`, `AI_E`, `SLCS`, `SLSD`, `WIDX`, `XCHG`, `XHLT`, `XIDX` | Changed NPC state. Not semantically applied as a full save delta. |
| `PCDT` | `PNAM`, `DNAM`, `ENAM`, `KNAM`, `BNAM`, `SNAM`, `NAM9` | Player character data (including categories of player state); currently raw/uninterpreted by vanilla metadata reader. |
| `CREC` | `NAME`, `INDX`, `NPCO` | Creature change/inventory state; not applied. |
| `GLOB` | `NAME`, `FNAM`, `FLTV` | Saved global variable values; not applied by the current vanilla save loader. |
| `DIAL` | `NAME`, `XIDX` | Saved dialogue state/index data; not restored. |
| `INFO` | `INAM`, `ACDT` | Saved dialogue/journal state; not restored. |
| `JOUR` | `NAME` | Journal state; not restored. |
| `QUES` | `NAME`, `DATA` | Quest state; not restored. |
| `SCPT` | `SCHD`, `RNAM`, `SLCS`, `SLFD`, `SLSD` | Script runtime state; not restored. |
| `SPLM` | `NAME`, `NAM0`, `NPDT`, `SPDT`, `XNAM` | Saved player spell/effect state; not restored. |
| `FMAP` | `MAPH`, `MAPD` | Map/fog state; not restored. |
| `STLN` | `NAME`, `ONAM` | Saved topic/journal-like state; not restored. |
| `KLST` | `CNAM`, `KNAM`, `INTV` | Kill-list/statistics state; not restored. |
| `CLAS` | `NAME`, `FNAM`, `DESC`, `CLDT` | Embedded class definition in inspected saves; only partial metadata use. |
| `REGN` | `NAME`, `FNAM`, `BNAM`, `WEAT`, `WNAM` | Region and current weather save state; not restored by the save reader. |

The save signature inventory is empirical for the three files named in the
local machine's `Morrowind/Saves` directory, not a normative complete ESS
specification. Save revisions, expansions and mods may add signatures.

## Cross-record relationships Keening can express today

- `TES3.MAST` gives plugin dependencies; load-order layers supply override
  precedence. Editor IDs are used for most TES3 links.
- `CELL` references identify base objects by `NAME`; a `FRMR` is an instance
  identity. `LAND` uses the exterior cell grid. `LTEX` indices resolve
  `LAND.VTEX`; `REGN` is named by cell region; `PGRD` is named for a cell.
- `NPC_.RNAM` → `RACE.NAME`; `NPC_.CLAS` → `CLAS.NAME`; `NPC_.FACT` →
  `FACT.NAME`; inventory `NPCO` → item IDs; `NPCS` → `SPEL.NAME`; `BODY`
  records plus race/gender/body-slot selection resolve character meshes.
- Item `ENAM` → `ENCH.NAME`; spell/enchantment effect IDs → `MGEF.INDX`;
  `MGEF` asset IDs point to Sunder-resolved textures, sounds and visual assets.
- `CELL`/base `SCRI` → `SCPT.NAME`; dialogue INFO conditions/scripts may refer
  to `GMST`, `GLOB`, actor and quest IDs. Script syntax parsing does not yet
  cover all runtime commands/conditions.
- `CELL` reference teleport/lock/trap/enchantment fields connect doors and
  containers to destination cells, keys, traps and item/enchantment records;
  several observed payloads remain only partially typed.

## Morrowind.ini environment and CharGen inputs

Keening's INI reader preserves sections and key/value strings. The typed
`MorrowindIni`/`TES3WeatherINI` adapter currently gives Godowind typed weather
profiles and moon values; it does not yet make every setting a normalized
engine-neutral object. The installed INI contains:

| Section | Installed keys / intent | Current integration |
| --- | --- | --- |
| `[PreLoad]` | `Cell 0=Imperial Prison Ship`, `Cell 1=Seyda Neen`. These are startup cell warm-up entries, not a player-start transform. | Godowind reads numbered entries in order and batches their referenced assets for background prefetch; it also adds the parsed CharGen destination if absent. A missing cell in the selected load order is reported in prefetch status. Actual new-game spawn comes from the script; save loading uses the saved CELL/reference transform. |
| `[Blood]` | `Model 0..2` (`BloodSplat*.nif`), `Texture 0..2` (`Tx_Blood*.tga`), and display names for default/skeleton/metal-impact splats. | Generic preservation only. No typed blood-effect resource/runtime selection yet. |
| `[Water]` | Legacy surface/ripple textures and frame counts, ripple lifetime/scale/speed/alpha, reflection controls, near-water behavior, underwater fog/color. | Generic preservation only. Existing optional Godot water shader is not yet driven by the complete vanilla section. |
| `[PixelWater]` | Pixel-water frame rate/tile count/resolution. | Generic preservation only. |
| `[Weather: Clear]`, `[Weather: Cloudy]`, etc. | Original weather colors, fog, cloud texture/speed/coverage, wind, snow and ambient-loop settings. | Typed weather adapter exists for selected values; audit the remaining profile keys and verify their use. |
| `[Moons]` | Masser/Secunda sizes, phases, speeds and shadow/fade parameters. | Selected typed values are exposed; full phase/shadow behavior is not validated. |
| `[Game Files]` | Ordered `GameFileN` plugin entries. | Read/preserved as INI data; launcher/load-order selection should continue to use the explicit plugin order and warn about missing files. |

Recommended environment architecture: retain original INI values as immutable
source configuration, normalize them in engine-neutral Wraithguard data, and
let Godowind expose independent options for vanilla-matching versus enhanced
water, weather, lighting, sky, groundcover, fake normal maps and material
effects. Improvements should be opt-in and must not overwrite source settings.
Blood splats should resolve the configured NIF/texture references through
Sunder. `[PreLoad]` should inform startup cell warm-up, while new-game start
selection remains a separate gameplay policy.

## Work still required before calling TES3 complete

1. Add a generated corpus report/fixture that counts every record and
   subrecord signature in Morrowind.esm, Tribunal.esm, Bloodmoon.esm and
   representative ESPs; fail tests if a registered typed parser silently drops
   observed data.
2. Define per-record schema tables with payload size, endian, signedness,
   repeatability, context and link target; verify all currently opaque fields
   against primary format references and actual plugins.
3. Add typed coverage or explicit opaque-field declarations for all CELL
   reference fields, REGN climate/color, full faction/leveled-list and magic
   effect fields, actor appearance/equipment, and all record serializers.
4. Establish semantic round-trip equality for every typed record while
   preserving unknown subrecords and exact order; current raw retention alone
   does not prove typed JSON/TRES/KM or rewritten plugins are lossless.
5. Expand vanilla `.ess` parsing to preserve and apply plugin dependencies,
   CELL deltas, player stats/skills, inventory/equipment, spells, globals,
   journal/quest, scripts, map/fog and region/weather state. The current loader
   only extracts basic identity/position/attribute metadata.
6. Test load order, deleted/moved references, duplicate IDs, malformed lengths,
   expansion records and modded ESPs against fixtures. Record parser success
   and resolved game behavior as separate milestones.

## Implementation pointers

- Registry and dispatch: `kagrenac/keening/src/tes3/record_registry.cpp`
- Typed record models: `kagrenac/keening/include/keening/tes3/records.hpp`
- World and CELL/LAND/PGRD: `kagrenac/keening/src/tes3/parse_world.cpp`
- Actors and AI: `kagrenac/keening/src/tes3/parse_actors.cpp`
- Items: `kagrenac/keening/src/tes3/parse_items.cpp`
- Dialogue/journal/quests: `kagrenac/keening/src/tes3/parse_dialogue.cpp`
- Settings/spells/effects: `kagrenac/keening/src/tes3/parse_data.cpp`
- Scripts and audio: `kagrenac/keening/src/tes3/parse_scripts.cpp`
- Vanilla/OpenMW save metadata: `kagrenac/keening/src/core/save_game.cpp`
- Existing field-layout audit: [`TES3_FIELD_SEMANTICS.md`](TES3_FIELD_SEMANTICS.md)
- Existing format overview: [`KEENING_READER_WRITER.md`](../KEENING_READER_WRITER.md)

## References

- Dave Humphrey, *Morrowind ESM File Format* (reverse-engineered format notes,
  2003): <https://gist.github.com/timurgen/c9ed3f8aff29ae01cd5ab10e413f64f8>.
  Treat this as a secondary format reference and corroborate uncertain fields
  against fixtures; it is not Bethesda's official schema.
- Installed local GOTY data and saves were scanned in place and are not
  included in this repository. No proprietary game data is copied into this
  document.
