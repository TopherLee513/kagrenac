# Keening feature-complete checklist

Keening owns engine-neutral plugin/save containers, TES record decoding, load-order application, validation, and plugin serialization. A checked item means that the implementation and named synthetic tests exist; real-world coverage is a separate gate. Keening never reads BSA archives or emits Godot objects.

For the planned `dev-v0.1.5` handoff, keep Keening authoritative for plugin
record meaning and expose data to Wraithguard without adding asset or engine
dependencies. See [architecture](../ARCHITECTURE.md).

The beta layout moves Keening to `kagrenac/keening/` and groups sources as
`core`, `tes3`, `tes4`, and `tes5`. These are file-format/version modules, not
product modules: TES3 gets its own implementation; Oblivion establishes the
TES4 baseline, with FO3 then FNV differences appended; Skyrim establishes the
TES5 baseline, with FO4 then FO76 differences appended. Keening parses plugin
headers and record versions and reports format facts. Wraithguard owns product
identity and maps it to the relevant format profile. The current core
`GameId`-based contexts and path-based Oblivion/FO3/FNV guessing are transitional
and must be removed from parser dispatch. The linked library remains
`libkeening.a`. Public namespaces stay as they are in the
[namespace map](../NAMESPACE_MAP.md): core types are `keening`, not
`keening::core`.

## Current verified baseline

- [x] Read TES3 plugin headers, records, subrecords, and preserve raw record data for round-trip writing.
- [x] Parse the currently implemented TES3 record set into typed records and `WorldData`.
- [x] Apply ordered TES3 plugin layers and rebuild latest-wins lookup indexes.
- [x] Retain each ordered TES3 plugin's source path, header, and record-range boundary; export the layers back as separate ESM/ESP files.
- [x] Persist retained TES3 layer provenance in the version 3 world-cache container while continuing to read version 2 caches.
- [x] Export semantic JSON for the record families with explicit serializers and read/write helpers.
- [x] Serialize the typed TES3 world and selected world sections to Kagrenac binary cache files.
- [x] Read plugin header/master metadata and inspect selected save metadata without treating saves as plugins.
- [x] Parse TES4 container/GRUP structures and the currently implemented typed record subset.
- [x] Preserve TES4 header subrecords and per-record GRUP ancestry; decode `XXXX` extended-size subrecords and use the GRUP type (not printable-byte heuristics) to interpret parent labels.
- [x] Decompress TES4 compressed records with bounded output and require the decoded byte count to match the declared size; cover valid compressed data and mismatched-size rejection in `keening_tes4_oblivion_parser`.
- [x] Decode typed TES4 subrecord integers and floats explicitly as little-endian values, independent of host byte order; cover unsigned, signed, and IEEE-754 values in `keening_tes4_oblivion_parser`.
- [x] Decode TES4 plugin, record, and GRUP header integers explicitly as little-endian values; cover the probed header size, record FormID, compression flag, and GRUP-derived fields in `keening_tes4_oblivion_parser`.
- [x] Provide a TES4 CELL-scoped read that returns all CELL metadata plus shared records and references for the requested CELL in two file scans; synthetic coverage verifies multiple CELLs remain indexed while non-target references stay filtered.
- [x] Allow explicit TES4-family identity hints for the current Wraithguard integration when the shared `TES4` magic is ambiguous (transitional API; removal is planned below).
- [x] Share the raw 32-bit `keening::FormID` between the format-neutral record container and `keening::tes4::FormID`; typed TES4 cell references retain both placed-reference and base-record IDs unchanged.
- [x] Build and test the Keening core independently of Godot.
- [x] Keep `keening_core`, `keening_tes3`, and `keening_tes4` as separate
  CMake object/archive targets. Unity batch sizing remains a build-time tradeoff
  to measure before changing: smaller batches reduce incremental rebuild scope
  but increase clean-build translation-unit count.

Evidence: `keening_plugin_binary`, `keening_world_serializer`, `keening_tes3_roundtrip`, `keening_tes3_semantic_coverage`, `keening_tes4_oblivion_parser`, and `wraithguard_save_support` CTest targets where enabled. The current load-order API has an additional synthetic two-plugin preservation/export test (`keening_tes3_load_order`). These tests do not establish full game compatibility.

## TES3 completion

- See [TES3 Record and Subrecord Support Catalog](TES3_RECORD_CATALOG.md) for the record/subrecord inventory and the distinction between raw-byte preservation and typed semantics.
- [ ] Audit every TES3 record and subrecord, including unknown-field preservation and malformed/truncated input handling.
- [ ] Complete semantic serializer coverage; every exported record family must round-trip JSON with explicit schema/version behavior.
- [ ] Define a stable, versioned public binary format for plugin/world interchange; distinguish it from the existing internal cache serializer.
- [ ] Add lossless ESM/ESP edit operations for create/update/delete, flags, references, masters, and record ordering.
- [ ] Validate master identity, missing masters, duplicate plugins, conflicting overrides, deleted records, and load-order effects.
- [ ] Preserve byte-level data needed for records that remain uninterpreted; make lossy edits visible.
- [ ] Add fixtures from independently authored format notes and synthetic inputs; never copy OpenMW, NifSkope, or NifTools implementation/schema data.
- [ ] Verify read/write behavior against base Morrowind, Tribunal, Bloodmoon, and representative plugins.
- [ ] Add fuzzing, resource limits, corruption diagnostics, and deterministic parse/serialize regression tests.

## TES4, FO3, and FNV foundations

TES4 FormIDs are retained as raw 32-bit values, and a load-order resolver maps
plugin-local master slots to source plugin/object identities. Remapping IDs for
export and applying override semantics remain future work. TES3 keeps its
distinct FRMR/reference-index representation rather than being forced into
TES4 IDs.

- [ ] Dispatch TES4 parsing from binary header/record versions and layout facts, not product IDs or path/filename heuristics. Keep the shared TES4 parser base and layer verified Oblivion, FO3, then FNV format deltas into it; expose raw format facts for Wraithguard's product profile.
- [ ] Remove game-specific context from Keening's parser policy. Existing game-aware record differences remain useful compatibility evidence, but must be expressed as file-version/record-layout conditions where the files provide them.

- [ ] Complete TES4 record/subrecord semantics, FormID remapping, compressed records, group hierarchy, and override behavior.
- [ ] Add explicit TES4 plugin writer and JSON/binary interchange with round-trip guarantees.
- [ ] Append FO3 record and FormID/master differences to the TES4-family parser based on file layout/version, not a separate product context.
- [x] Decode TES4-family LVLC/LVLI and game-specific LVLN/LVSP list entries, preserving the Oblivion 8-byte LVLO/default-count and LVLD flag encoding alongside FO3's 12-byte rows (`keening_tes4_oblivion_parser`, `keening_fo3_dispatch`).
- [x] Decode game-specific Oblivion and FO3/FNV NPC_ stats, factions, links, and AI subrecords, with synthetic family fixtures and selected retail Oblivion NPC record-count verification.
- [x] Decode selected placed-reference semantics: ownership/rank, lock/key data, enable-parent links, count, linked reference, target, emittance, and record flags (`keening_tes4_oblivion_parser`, synthetic Oblivion/FO3/FNV fixtures).
- [x] Decode selected FO3/FNV AMMO item data; gate FNV DAT2 projectile/consumption plus SCRI/RCIL fields by game context (`keening_fo3_dispatch`, `keening_fnv_dispatch`).
- [x] Decode selected FO3/FNV CREA configuration and gameplay data with game-aware ACBS/DATA layouts, template/combat links, factions, counted inventory, and spells (`keening_fo3_dispatch`, `keening_fnv_dispatch`).
- [x] Decode selected Oblivion and FO3/FNV WEAP fields with explicit game dispatch; cover Oblivion DATA, Fallout DATA/DNAM/CRDT, and repeated FNV WMI1 links in synthetic parser fixtures.
- [x] Decode selected Oblivion and FO3/FNV ARMO fields with explicit DATA layouts, biped slots, armor ratings, and common item/model links in synthetic parser fixtures.
- [x] Decode Oblivion CLOT value/weight, BMDT slots, charge and enchantment/script links, and gender-specific model/icon paths; bound-check its DATA payload in the synthetic TES4 family fixture.
- [x] Decode TES4-family BOOK flags, signed skill ID, value, weight, text, icons, and selected script/enchantment/sound links from bounded game-specific records.
- [ ] Implement FNV-specific records and differences without assuming all FO3 semantics match.
- [ ] Validate each game with its own fixtures, load-order tests, and real-install corpus.

## Save data and script source

- [ ] Expand `.ess` and `.omwsave` decoding only where the format is understood and validated against real saves.
- [ ] Provide safe save-delta application over plugin data with provenance and conflict reporting.
- [ ] Preserve TES3 SCPT source, compiled bytes, and metadata losslessly.
- [x] Start an independently implemented structural MWScript parser: begin/end script blocks, if/elseif/else/endif, while/endwhile, declarations, assignments, source lines, and basic diagnostics (focused CTest passes).
- [ ] Complete MWScript lexical and expression grammar, source spans, typed syntax tree, command/reference syntax, and diagnostics.
- [ ] Validate parser output against independently authored scripts and real plugin SCTX records; unsupported syntax must be explicit.
- [ ] Export edited script source back into valid TES3 SCPT records with compile/round-trip checks.
- [ ] Keep parsing/editing in Keening; place script execution semantics/runtime in Wraithguard core and platform adapters.
- [ ] Consider GDScript translation only after MWScript syntax and command semantics are specified, with unsupported commands reported rather than silently altered.

## TES5, Fallout 4, and Fallout 76 foundations

- [ ] Add a separate version-driven TES5 plugin parser and basic Skyrim ESM/ESP header, record, GRUP, and subrecord support.
- [ ] Append Fallout 4 TES5-family plugin variants to the Skyrim baseline using verified version/header differences; do not add a game-ID parser fork.
- [ ] Append Fallout 76 plugin differences after FO4, with independent fixtures and explicit version gates.
- [ ] Keep product identification and game-specific feature policy in Wraithguard; Keening reports TES5-family format/version metadata.

## Dependencies and output contract

| Capability | Required dependency / owner | Output |
|---|---|---|
| TES3/TES4 binary read/write | C++20, zlib for compressed data | ESM/ESP bytes and raw typed records |
| Semantic JSON | `nlohmann_json` (vendored or system package) | JSON for explicitly supported record types/world data |
| Kagrenac binary world cache | Keening's versioned serializer; no engine dependency | Internal cache/interchange bytes |
| Script syntax | Keening-owned lexer/parser; no external project code | MWScript AST and diagnostics |
| Save metadata | Keening save readers; no Godot dependency | Metadata descriptor and optional thumbnail bytes |

## Release gate

- [ ] All enabled Keening unit, round-trip, malformed-input, and fuzz/regression suites pass in TES3-only, TES4-only, and combined builds.
- [ ] The documented input/output behavior matches public APIs and CLI behavior.
- [ ] No Keening public header depends on Sunder, Wraithguard, Godot, or renderer types.
- [ ] Provenance and licensing review is complete for every shipped schema, generated file, and dependency.
- [ ] Real-install verification covers the supported game versions and limitations are published.

## Verification log

| Candidate / commit | Evidence | Remaining limits |
|---|---|---|
| `dev-v0.1.0` baseline | Desktop CTest suite: 14/14 passed before candidate-specific parser work | TES3 full record fidelity, TES4 completeness, FO3/FNV support, and real-install corpus are open |
| `feature/mwscript-parser` initial stage | `cmake --preset library-desktop -DENABLE_TESTS=ON`; build `keening_mwscript_parser_test`; focused CTest 1/1 | Structural blocks only; no full expression grammar, SCPT writer/compiler, interpreter, or GDScript translation |
| Historical real-install audit (recorded before v0.1.4) | Installed Morrowind.esm, Tribunal.esm, and Bloodmoon.esm: 79,069 total records, semantic dispatch of every encountered record type, and exact byte-for-byte TES3 read/write round trips. Focused scans covered Oblivion.esm (9,245 selected records), Knights.esp (69), and DLCFrostcrag.esp (45). | This does not prove compatibility with every community TES3 plugin. A full 277 MB Oblivion.esm load caused sustained swapping and was stopped; filtered scans parse only selected record bodies. No TES4 writer, complete TES4 semantics, Fallout-specific semantics, or console compatibility is established. |
| TES3 master script attachment check | Matched typed actor script counts against raw SCRI fields in Morrowind (805 NPCs, 74 creatures), Tribunal (108 NPCs, 36 creatures), and Bloodmoon (185 NPCs, 47 creatures). | Verifies actor attachments in the tested masters. Other record fields and script execution remain open. |
| TES3 load-order preservation and cache v3 | `RecordParser::parse_load_order` / `save_load_order` retains per-plugin source headers and raw record ranges; synthetic two-plugin ESM/ESP parse-export-reload and world-cache v2/v3 compatibility coverage were added. | Unknown records/subrecords remain lossless in generic raw C++ structures but do not yet receive typed per-field interpretations. TES4 LAND/CELL/WRLD have Keening parsing groundwork; Wraithguard TES4 world/terrain construction is not implemented. |
| TES3/TES4 parser regressions on `dev-v0.1.4-beta` (`28f9406`) | GitHub Actions Debug build ran CTest **21/21**, including `keening_tes4_oblivion_parser`, which covers extended `XXXX` sizes, TES4 headers/groups, and raw placed/base FormID retention. | The filtered real Oblivion semantic scan was not part of this CI run. Raw FormIDs are not load-order-resolved or remapped. |
| `feature/kagrenac-master-format` (`b9587d3`, pre-portability check) | `sunder_bsa_audio`, `sunder_format_detection`, and `wraithguard_pipeline_cli_smoke` passed locally. Focused TES4/FO3/FNV CTest dispatch runs failed at the shared synthetic NPC/container script-ID expectation (exit 14). | The TES3 `KAGR` export was not yet compiled at this checkpoint. TES4/FO3/FNV semantic parser maturity is not advanced by the failed run; master resolution, overrides, writer, and real corpus remain open. |
| `feature/kagrenac-master-format` (cross-target format follow-up) | TES3-only Keening configure/build completed for `keening_world_serializer_test`; focused CTest passed 1/1, including a fixed-little-endian KAGR header check. | This verifies serialization on the Linux host, not a big-endian/console build or console runtime reader. APK paths now include Godowind component version `0.1.0`; an APK export has not been run. The separate TES4/FO3/FNV semantic test failures above remain unresolved. |
| `dev-v0.1.5-alpha2` working tree | Release `cli-desktop` build and CTest passed 19/19; `godot-desktop` build and CTest passed 21/21 after TES4 little-endian scalar decoding and compressed-record size validation. | Synthetic fixtures only; no big-endian execution, full TES4 semantics, load-order resolution, or retail Oblivion/FO3 corpus was available in this validation. |
| `dev-v0.1.5-alpha2` working tree | Filtered TES4 scan of installed Oblivion.esm and 10 DLC ESPs completed, including 1,105,842 selected master records and 35,494 attached cells. | Filtered record bodies and selected references only; many TES4 semantic record types, master resolution, and overrides remain open. |
| `dev-v0.1.5-alpha2` working tree | CELL semantic decoding now follows TES4 field sizes and signatures for DATA, XCLC, XCLL, XCLW, XCWT, XCLR, and WRLD group ancestry; tests cover every mapped field, and a filtered Oblivion.esm audit decoded 35,494 CELL records. | This verifies CELL fields only. Other TES4 semantic record handlers still need schema-by-schema validation. |
| `dev-v0.1.5-alpha2` working tree | ESMReader now switches TES4-family framing by game: Oblivion 20-byte record/GRUP headers versus FO3/FNV 24-byte headers, with revision/form-version/VCS fields and the FO3 GRUP tail preserved. FO3 and FNV synthetic dispatch tests pass using nested records in the extended layout. | Synthetic FO3/FNV structure only; retail plugin scans, additional generations, and complete TES4 record semantics remain open. |
| `dev-v0.1.5-alpha2` working tree | CELL decoding now receives the game identity and covers FO3/FNV XCLC hide-land bits, XCLL fog power, and CELL metadata references/strings while preserving Oblivion-specific DATA flag meaning; synthetic Oblivion/FO3/FNV fixtures pass. | Schema-verified synthetic coverage only; retail FO3/FNV CELL records and the remaining record families are not verified. |
| `dev-v0.1.5-alpha2` working tree | WRLD semantic decoding now follows TES4 subrecords and FO3/FNV extensions instead of a nonexistent WRLD subrecord payload. Synthetic tests pass; installed Oblivion.esm scan parsed 84 worldspaces and verified Tamriel bounds/map fields. | Selected WRLD fields only; FO3/FNV remain synthetic-only and many record families are incomplete. |
| `dev-v0.1.5-alpha3` working tree | TES4 registry now decodes leveled LVLC/LVLI/LVSP and FO3/FNV LVLN records, indexes them by FormID, and handles 8-byte Oblivion and 12-byte FO3/FNV LVLO rows. It also parses game-specific NPC_ stats, factions, links, and AI data. CLI build + CTest passed 20/20; Godot-enabled build + CTest passed 22/22. Filtered installed Oblivion.esm audit parsed 2,386 lists / 21,705 entries and typed 2,482 NPCs. | Retail evidence is for selected Oblivion record types only; no installed FO3 corpus was available, and list resolution/evaluation, actor assembly/AI behavior, and TES4 writing remain open. |
| `dev-v0.1.5-alpha3` working tree | Placed TES4 references now retain record flags and selected XOWN/XRNK, XLOC, XESP, XCNT, XLKR, XTRG, and XEMI fields. Synthetic fixtures pass for Oblivion, FO3, and FNV dispatch; CLI CTest passed 20/20 and Godot-enabled CTest 22/22. Schema cross-check: [FO3 REFR definition](https://tes5edit.github.io/fopdoc/Fallout3/Records/REFR.html) and [TES4 xEdit definitions](https://raw.githubusercontent.com/TES5Edit/xedit-backup/master/wbDefinitionsTES4.pas). | Selected placement semantics only; no retail FO3 corpus audit, full reference subrecord coverage, or load-order remapping of nested FormIDs yet. |
| `dev-v0.1.5-alpha3` working tree | Keening now stores selected FO3/FNV AMMO records in `WorldData`, indexes them by FormID, includes them in item totals, and decodes FNV DAT2 plus SCRI/RCIL links only for FNV. `keening_fo3_dispatch` and `keening_fnv_dispatch` pass; Oblivion retains the AMMO type as unsupported. Schema references: [FO3 AMMO](https://tes5edit.github.io/fopdoc/Fallout3/Records/AMMO.html) and [FNV AMMO](https://tes5edit.github.io/fopdoc/FalloutNV/Records/AMMO.html). | Selected synthetic semantics only; model/destruction collections, retail FO3/FNV validation, and runtime ammo use remain open. |
| `dev-v0.1.5-alpha3` working tree | FO3/FNV `CREA` parsing now preserves selected ACBS settings, typed DATA combat/stats, faction membership, counted inventory, spell and creature-specific references; Oblivion/TES3-style decoding stays on its separate branch. Oblivion/FO3/FNV parser fixtures pass. Schema: [FO3 CREA](https://tes5edit.github.io/fopdoc/Fallout3/Records/CREA.html). | Selected synthetic fields only; full creature semantics, repeated sound groups, and retail FO3/FNV validation remain open. |
| `dev-v0.1.5-alpha3` working tree | WEAP parsing dispatches by game: Oblivion DATA/ANAM/ENAM and FO3/FNV DATA/DNAM/CRDT are decoded separately; FNV repeated WMI1 links are retained. Oblivion, FO3, and FNV synthetic dispatch tests pass. | Selected synthetic field coverage only; retail FO3/FNV validation, remaining WEAP subrecords, complete mod semantics, and runtime weapon behavior remain open. |
| `dev-v0.1.5-alpha3` working tree | ARMO parsing now dispatches between Oblivion's strength/value/health/weight DATA and Fallout DATA plus DNAM rating/threshold; shared BMDT slots, gender-specific model/icon paths, and selected links are preserved. Synthetic TES4/FO3/FNV fixture passes. | Selected synthetic fields only; no retail Fallout verification, full ARMO/ARMA body-asset relationship, or equipped actor rendering. |
| `dev-v0.1.5-alpha3` working tree | Oblivion CLOT parsing now uses its 8-byte value/weight DATA plus BMDT, model/icon variants, ANAM charge, and script/enchantment links. The TES4-family synthetic parser fixture passes and asserts that the parser accepts this bounded layout. | Oblivion synthetic selected-field coverage only; retail verification and clothing/equipment runtime remain open. |
| `dev-v0.1.5-alpha3` working tree | TES4-family BOOK parsing now reads the 10-byte flags/signed-skill/value/weight DATA instead of an oversized Morrowind-style structure; script, effect, text, icons, charge, and pickup/drop sounds are retained. Oblivion/FO3/FNV synthetic dispatch tests pass. | Synthetic data only; plugin-corpus validation, full book subrecords, asset resolution, and engine UI remain open. |
