# Wraithguard feature-complete checklist

Wraithguard connects engine-neutral plugin data from Keening to asset streams and decoded values from Sunder. Core owns portable content views, record-to-asset association, gameplay-facing definitions, and export policy. The Godot adapter owns conversion into Godot resources/scenes. Godowind owns live game/runtime behavior.

## Current verified baseline

- [x] Link Keening and Sunder in `wraithguard_core` and expose reusable TES3 content operations.
- [x] Resolve TES3 CELL references to supported object/NPC/creature records and their asset paths.
- [x] Preserve asset choices, provenance, and structured model-resolution diagnostics.
- [x] Define portable NPC actor attributes, skills, class/race/birthsign/faction definitions, and mutable actor state.
- [x] Build a character catalog over effective Keening records.
- [x] Provide save overlay primitives for plugin requirements and runtime deltas.
- [x] Provide optional Godot adapter and pipeline to write Godot resources and per-cell scenes.
- [x] Provide pipeline/build-mode smoke coverage and core content/actor/save tests.

Evidence: `wraithguard_content`, `wraithguard_actor`, `wraithguard_save_support`, `wraithguard_pipeline_cli_smoke`, and `godot_build_modes` in the desktop CTest suite. Real-game parity and full asset support are separate gates.

## Core portable content

- [x] Document record-pointer borrowing and index invalidation: content views/indexes borrow from `WorldData`, remain valid until vector mutation, and require an index rebuild after mutation (owning snapshots remain planned).
- [ ] Centralize asset/model path normalization and effective record precedence; remove duplicate resolution policy from runtime and bake clients.
- [ ] Complete portable CELL/exterior/interior snapshots, actor spawn inputs, inventory/container contents, doors, lights, sounds, weather, and reference provenance.
- [ ] Add stable content identities and versioned cache keys covering game, plugin order, asset source, scale, and converter revision.
- [ ] Define diagnostics for missing records/assets, unsupported data, conversion fallback, and deleted/conflicting references.
- [ ] Add cross-game interfaces only where TES3/TES4/FO3/FNV semantics genuinely align; keep game-specific data typed and isolated.

## Godot adapter and exports

- [ ] Convert supported meshes/textures/materials, animation, collision, actors, and world data into `.tscn`/`.scn`, `.tres`/`.res`, and Godot mesh/material resources.
- [ ] Make packed/binary resource output selectable and verify version compatibility with the target Godot release.
- [ ] Emit self-contained per-cell scenes whose resources and CELL metadata can reconstruct the scene without reparsing unrelated plugin state.
- [ ] Verify baked, streamed, and hybrid outputs for semantic and visual parity; record when source files remain runtime requirements.
- [ ] Add incremental deterministic baking and cache invalidation by source hash, plugin order, and converter version.
- [x] Keep project staging/export and GDExtension ABI concerns in build/deployment targets rather than core scene policy.

## Runtime and cache contract

- [ ] Keep Godot object creation on the main thread; move only thread-safe file IO and portable decode work to workers.
- [ ] Add bounded, cancellable, coalesced cell requests; prioritize current cell and next travel direction.
- [ ] Add cold/warm IO, decode, realization, memory, and cache-hit telemetry.
- [ ] Batch cell resource/node realization within a frame budget and hand off collision without duplicate or missing geometry.
- [ ] Persist/cache scenes only under versioned content identity and validate save/load invalidation.
- [ ] Exercise Android and desktop budgets before selecting neighborhood radius; console budgets require separate hardware evidence.

## Runtime architecture and ownership decisions

- [ ] Keep `kagrenac_main.gd` a composition root; place player input in player controller, world state/scheduling in a world service, clock/weather in owned systems, and each menu/panel in scene/script pairs.
- [ ] Move portable state/rules to Wraithguard core only when they are engine-independent. Keep GDScript input/UI/presentation out of native C++.
- [ ] Split Godowind native runtime into session/load-order, asset resolver bridge, cell realization, terrain, audio, and diagnostics services behind a stable facade.
- [ ] Avoid a second BSA resolver, NIF decoder, plugin parser, or model-record association implementation.
- [ ] Retain `Godowind` as the existing game runtime/product name during compatibility; introduce `Kagrenac-GD` as an umbrella/build target only after deciding ABI, addon path, GDExtension class, and migration aliases. Do not perform a path-only rename that breaks projects or descriptors.

## Release gate

- [ ] Core and adapter APIs have explicit ownership, thread, lifetime, and error contracts.
- [ ] Desktop CTest plus Godot smoke tests pass from a clean checkout.
- [ ] Real Morrowind data verifies actor/cell/resource output and a representative set of mods.
- [ ] Baked, streamed, and hybrid outputs match for tested content.
- [ ] Android export and on-device graphics/input checks pass; unsupported renderer/format fallbacks are clear.
- [ ] All public adapter output formats and their dependencies are documented.

## Verification log

| Candidate / commit | Evidence | Remaining limits |
|---|---|---|
| `dev-v0.1.0` baseline | Desktop CTest suite: 14/14 passed before candidate-specific parser work | Full baked/streamed parity, bounded asynchronous realization, lifetime-safe catalogs, and Android visual/device checks remain open |
| `dev-v0.1.4-beta3` (`3926a5e`) | `CellReferenceContent`, `CellContent`, and `ModelIndex` public comments now state which records are borrowed and when indexes become invalid; `ModelIndex::rebuild` records the indexed world and consumers reject a mismatched world. | This is an explicit borrowing contract, not ownership: callers must still rebuild after mutating indexed vectors. |
