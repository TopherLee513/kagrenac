# Keening feature-complete checklist

Keening owns engine-neutral plugin/save containers, TES record decoding, load-order application, validation, and plugin serialization. A checked item means that the implementation and named synthetic tests exist; real-world coverage is a separate gate. Keening never reads BSA archives or emits Godot objects.

## Current verified baseline

- [x] Read TES3 plugin headers, records, subrecords, and preserve raw record data for round-trip writing.
- [x] Parse the currently implemented TES3 record set into typed records and `WorldData`.
- [x] Apply ordered TES3 plugin layers and rebuild latest-wins lookup indexes.
- [x] Export semantic JSON for the record families with explicit serializers and read/write helpers.
- [x] Serialize the typed TES3 world and selected world sections to Kagrenac binary cache files.
- [x] Read plugin header/master metadata and inspect selected save metadata without treating saves as plugins.
- [x] Parse TES4 container/GRUP structures and the currently implemented typed record subset.
- [x] Build and test the Keening core independently of Godot.

Evidence: `keening_plugin_binary`, `keening_world_serializer`, `keening_tes3_roundtrip`, `keening_tes3_semantic_coverage`, `keening_tes4_oblivion_parser`, and `wraithguard_save_support` CTest targets where enabled. These synthetic tests do not establish full game compatibility.

## TES3 completion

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

- [ ] Complete TES4 record/subrecord semantics, FormID remapping, compressed records, group hierarchy, and override behavior.
- [ ] Add explicit TES4 plugin writer and JSON/binary interchange with round-trip guarantees.
- [ ] Implement FO3 records and FormID/master behavior in its own game context.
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
