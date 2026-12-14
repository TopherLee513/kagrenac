# Wraithguard audit and TODO

Wraithguard is planned as Kagrenac's shared world/game-content reconstruction
layer. Keening owns ESM/ESP parsing and game-record semantics; Sunder owns
asset/archive access and decoding; Wraithguard combines them into portable,
provenanced content for runtime, bake, and non-Godot consumers. Wraithguard is
Godot-aware but not Godot-reliant: its core has no Godot headers, libraries, or
engine-process requirement. The optional Wraithguard-Godot adapter owns Godot
resource/scene realization. The GDExtension is planned as a minimal bridge and
loader; Godowind owns UI, input, and Godot runtime presentation. See the
[`dev-v0.1.5` plan](../milestones/DEV_V0.1.5.md) and
[architecture](../ARCHITECTURE.md). This audit tracks incomplete work; the
target responsibilities are not all implemented yet.

## Current baseline

- [x] `wraithguard_core` consumes Keening and Sunder without Godot headers.
- [x] Portable math, transforms, model assets, actor data, TES3 cell-content
  resolution, save metadata, and selected conversion preparation APIs exist.
- [x] TES3 `ModelIndex` and `CharacterCatalog` provide indexed lookups over
  Keening `WorldData`; prepared NIF/KF content reuses Sunder scene structures.
- [x] `wraithguard_godot` owns Godot scene/resource conversion and bake pipeline
  entry points. Godowind owns runtime scene-tree behavior.
- [x] Content preparation has structured missing/unsupported/decode diagnostics
  and asset source provenance in selected paths.

The current core is still centered on TES3-specific APIs. It is not yet a
complete generic gateway for all ESM/ESP games, all Sunder formats, or all
consumer applications.

## Priority 0 — Define the gateway contract

- [ ] Define a small engine-neutral content API around game identity, plugin
  load order, effective record queries, asset requests, prepared scene/world
  data, dependencies, provenance, and diagnostics.
- [ ] Keep TES3, TES4/Oblivion, FO3, and FNV interpretation in game-specific
  Wraithguard modules behind shared interfaces. Do not infer semantics from
  shared fourCC record names or `TES4` file magic.
- [ ] Make Wraithguard the shared record-to-asset association and
  reconstruction/preparation path. Godowind, the Godot adapter, Vivec, and any
  future Workshop must call it rather than implementing competing resolution
  or world-building policy.
- [x] Document the borrowed TES3 cell-view lifetime and prevent lookups from
  returning records borrowed from another world when given a foreign index.
  See `wraithguard_content`.
- [ ] Add snapshot or stable-ID options for consumers that retain content
  across reloads.
- [ ] Define resolver lifetime and thread-safety. `PreparedModel` currently
  documents that resolver state must remain mounted while preparation runs;
  decide whether future async requests need owned handles or cancellation-safe
  request objects.
- [ ] Keep Keening and Sunder public APIs engine-neutral. The core may depend on
  both libraries; neither library may depend back on Wraithguard.

## Priority 0 — Shared effective data and asset resolution

- [ ] Introduce an explicit effective-plugin/load-order view that retains source
  plugin, master chain, override winner, deleted state, raw record identity,
  and diagnostics for unresolved references.
- [ ] Resolve identifiers without erasing raw TES3 reference indices or TES4
  FormIDs. Provide game-aware identities that remain stable through load-order
  changes and serialization.
- [ ] Consolidate model, texture, audio, animation, collision, and video
  dependency discovery into reusable content-preparation steps.
- [ ] Request asset bytes/decoded structures through Sunder interfaces while
  preserving selected and alternate sources, archive paths, loose paths,
  plugin/master association, and decode diagnostics.
- [ ] Make missing-record and missing-asset behavior explicit. Preserve fallback
  content as a diagnostic-bearing result rather than reporting it as successful
  resolution.
- [ ] Specify deterministic precedence for load-order overrides and Sunder
  archive/loose-file sources. Test identical results for identical inputs.
- [ ] Add a reusable dependency graph for cells/scenes and baking so deduplication
  and incremental rebuild do not require a second Keening/Sunder scan.

## Priority 1 — TES3 world and actor completeness

- [ ] Complete portable TES3 World/CELL/LAND/LTEX/GMST/STAT/DOOR/LIGH/REGN/
  WEAT and related metadata interpretation, preserving source record IDs.
- [ ] Define engine-neutral terrain, water, sky, ambient/sun/fog, light, collision,
  sound-emitter, music, and weather descriptions. Keep Godot units/shaders in the
  adapter.
- [ ] Verify exterior/interior cell queries, references, door transitions,
  persistent references, terrain grids, and neighboring-cell continuity using
  Keening parsed load orders.
- [ ] Complete player profile rules and label current gender-specific race stats
  and birthsign IDs accurately. Class effects, birthsign ability resolution,
  and derived health/magicka/fatigue are not yet implemented by the new profile.
- [ ] Add NPC/creature portable spawn descriptions that preserve equipment,
  body-part slot, race/gender, animation, and asset provenance without creating
  Godot nodes.
- [ ] Prepare audio/VFX descriptions and dependencies; playback, particle nodes,
  and gameplay scheduling remain adapter/runtime behavior.
- [ ] Keep streaming, baking, and hybrid paths on the same portable preparation
  logic. Add parity tests for data, asset selection, and diagnostics.

## Priority 1 — TES4/FO3/FNV and future-game growth

- [ ] Add independently selectable Wraithguard TES4, FO3, and FNV interpretation
  modules only after Keening exposes stable game-specific effective records.
- [ ] Start Oblivion with worldspace/cell/LAND/texture-set/reference resolution;
  do not claim complete Oblivion world generation until the whole path is tested.
- [ ] Build FO3 and FNV content preparation from their own record semantics and
  FormID/master resolution. Reuse common TES4-family facilities only where
  fixtures prove identical behavior.
- [ ] Keep the common runtime query interfaces free of concrete game record
  structs. Add a new game module without adding its types to common APIs.
- [ ] Add small synthetic per-game fixtures for record-to-asset mapping,
  overrides, unresolved references, provenance, and deterministic output.

## Priority 1 — Consumers and shared conversion workflows

- [ ] Route the Godot adapter and Godowind through the Wraithguard core contract.
  The adapter should realize resources; the GDExtension should bridge and load
  them; Godowind should manage Godot presentation/lifecycle, not interpret
  plugin records, resolve assets, or duplicate portable reconstruction.
- [ ] Route Vivec CLI/TUI workflows through shared Wraithguard preparation and
  exporter interfaces where the requested operation needs joined game content.
  Keening-only inspection and Sunder-only conversion should remain independently
  usable.
- [ ] Define target exporter interfaces for Godot, glTF/portable outputs, and
  future Unity/Unreal/native targets without importing their SDK types into core.
- [ ] Make streaming, baking, and hybrid modes use the same record/asset
  interpretation and differ only in source policy and target output.
- [ ] Expose reusable bake entry points to the Godot EditorPlugin and Vivec;
  maintain one Godot baking implementation in the adapter.
- [ ] Establish Kagrenac's Workshop as a Wraithguard-backed authoring consumer:
  inspect/edit Keening records, preview Sunder assets, show provenance and
  diagnostics, and export through shared serializers/adapters. Keep UI and
  database persistence outside Wraithguard core.
- [ ] If SQL storage is added, make it an optional Wraithguard I/O backend on
  supported platforms. Keep it behind stable content-store APIs; it must not
  own parsing or change load-order/override semantics.

## Priority 2 — Runtime, performance, and portability

- [ ] Measure cell lookup, asset resolution, decode, and realization separately.
  Add metrics before introducing complex caches or asynchronous APIs.
- [ ] Use bounded, cancellable content requests and frame-budgeted realization;
  keep Godot resource/node construction on Godot-approved threads.
- [ ] Define cache keys from game, plugin/load-order state, asset source/version,
  and conversion settings. Invalidate safely when inputs change.
- [ ] Ensure diagnostics and provenance survive caches, bakes, and exported
  manifests.
- [ ] Keep core free of Godot, rendering, audio, filesystem assumptions where
  practical, and desktop-only threading APIs without a demonstrated need.
- [ ] Provide a stable C ABI only where Unity/Unreal/browser/toolchain boundaries
  need it. Keep STL ownership and exceptions behind explicit opaque handles.
- [ ] Verify platform support separately for desktop, Android, WebAssembly, and
  any console toolchain; do not claim target support from portable source alone.

## Verification gates

- [ ] Compile a portable consumer using Wraithguard public headers with Godot
  disabled and no Godot include path.
- [ ] Test Keening-to-Wraithguard-to-Sunder resolution with deterministic
  synthetic records/assets, including missing and overridden dependencies.
- [ ] Test portable output independently from Godot adapter output.
- [ ] Verify Godot adapter and Godowind integration only in Godot-enabled builds;
  report headless smoke tests separately from visual/runtime tests.
- [ ] Compare streaming, baked, and hybrid manifests for source selection,
  provenance, dependency completeness, and diagnostics.
- [ ] Add a downstream Vivec and future Workshop API smoke test without linking
  Godot into Wraithguard core.
