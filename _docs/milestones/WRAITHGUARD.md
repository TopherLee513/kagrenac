# Wraithguard core and Godot adapter milestone

Wraithguard is Kagrenac's shared reconstruction layer. It consumes typed,
effective data from Keening and decoded/provenanced assets from Sunder, then
prepares portable game content for Godowind, Vivec, and future consumers.
This checklist is aligned with the planned `dev-v0.1.5` architecture in
[`DEV_V0.1.5.md`](DEV_V0.1.5.md).

Wraithguard core is **Godot-aware but not Godot-reliant**: core APIs may be
designed to support a Godot target, but core must not include or link Godot and
must remain useful without an engine process. `wraithguard_godot` is optional
and owns Godot resource realization. The GDExtension is a separate thin bridge;
Godowind owns its Godot project and UI/runtime presentation.

## Current verified baseline

- [x] Link Keening and Sunder in `wraithguard_core` and expose reusable TES3
  content operations.
- [x] Resolve supported TES3 CELL references to object/NPC/creature records and
  asset paths.
- [x] Preserve selected asset choices, provenance, and structured model
  resolution diagnostics.
- [x] Define portable NPC actor attributes, skills, class/race/birthsign/faction
  definitions, and mutable actor state.
- [x] Build a character catalog over effective Keening records.
- [x] Provide save overlay primitives for plugin requirements and runtime
  deltas.
- [x] Materialize parsed TES3 NPC/creature and container `NPCO` templates into
  validated inventory stacks. Container results retain the container-level
  organic flag plus per-entry restocking/organic flags; unknown items and
  invalid counts are returned as diagnostics (`wraithguard_tes3_inventory`).
- [x] Godowind's TES3 runtime uses Wraithguard's validated template builders
  for placed base containers, NPCs, and creatures, and exposes stack flags in
  its inspection/inventory dictionaries. Non-owned organic containers use an
  atomic Take All transfer through Wraithguard's inventory API; timed
  restock/reset behavior is not implemented yet.
- [x] Godowind can pick up resolved TES3 inventory objects into player
  inventory. It removes their rendered/collision targets and keeps stable
  plugin/reference/cell identities suppressed across cell rebuilds for the
  current session, then dispatches the item's supported `OnPCAdd` script;
  `.ess` persistence and equipment state remain open.
- [x] Mark analyzed MWScript commands according to the current basic executor
  subset so callers can distinguish implemented commands from commands that
  are only retained for analysis (`wraithguard_tes3_object_script`). This is a
  capability marker, not an implementation of the unsupported command.
- [x] Build a source-coordinate 33x33 TES4 LAND mesh with validated VHGT
  samples and upward-wound triangle indices; missing, malformed, and
  non-finite height data return explicit status (`wraithguard_tes4_environment`).
  Texture weight resolution remains a separate operation; the Godot adapter
  does not yet realize this mesh into a streamed/baked terrain scene.
- [x] Resolve a TES4 exterior CELL to its LAND by explicit FormID, then the
  Keening CELL association, and return geometry, four quadrant texture blends,
  coordinates, and mismatch diagnostics as one portable cell-terrain value.
- [x] Resolve LAND texture IDs through direct Oblivion LTEX paths or Fallout
  LTEX-to-TXST paths and return the referenced texture set with the cell
  terrain; missing links are diagnosed rather than silently replaced.
- [x] Use Wraithguard's CELL terrain blend and LTEX/TXST resolution in the
  TES4 runtime terrain loader, with the prior lookup kept as fallback if the
  owning CELL is unavailable.
- [x] Feed Wraithguard's validated TES4 LAND vertices into the Godot terrain
  mesh builder when available; preserve runtime fallback for missing or invalid
  CELL/LAND associations.
- [x] Run the existing bounded MWScript executor against TES3 dialogue INFO
  `BNAM` result-script fragments, including journal, item, and message actions;
  unsupported command behavior remains explicitly limited to the basic subset
  (`wraithguard_tes3_dialogue`).
- [x] Provide an optional Godot adapter and pipeline to write Godot resources
  and per-cell scenes.
- [x] Provide pipeline/build-mode smoke coverage and core content/actor/save
  tests.
- [x] Bind TES4+ KF B-spline transform tracks to case-insensitive NIF scene
  node names and return clip/track/node indices to portable consumers. Missing
  targets produce diagnostics. Sunder retains the basis handles and control
  points; basis evaluation, Godot playback, and actor validation remain open.
- [x] Keep parsed TES4+ scalar, boolean, and point-vector animation data in the
  engine-neutral `PreparedAnimation` through its owned `sunder::KFInfo`. These
  tracks are available to consumers but do not yet have property-specific
  bindings or runtime playback behavior.
- [x] Convert resolved TES4-family CELL environment and WTHR palette
  descriptions into Godot-owned dictionaries in the optional adapter; the GX
  exposes CELL climate/water selectors and WTHR values without moving record
  interpretation into the extension. Godowind applies selected palette colors
  to sky, fog, ambient light, and sunlight, interpolating the four shared
  TES4/FO3 palette bands against CLMT sunrise/sunset timing. FNV's extra
  high-noon/midnight bands still use fixed clock selection. Global-gated
  choices, precipitation, weather sounds/cloud layers, and WATR rendering are
  not integrated yet.
- [x] Keep TES4+ compressed B-spline scalar tracks, their decoded control points,
  offsets, quantization values, and missing-reference state in
  `PreparedAnimation` through the owned `sunder::KFInfo`; Sunder's retail audit
  confirms the data is present in glTF extras. Curve evaluation and property
  binding remain open.
- [x] Keep TES4+ compressed B-spline point-vector tracks, their base values,
  control points, offsets, quantization values, and missing-reference state in
  `PreparedAnimation` through the owned `sunder::KFInfo`. Sunder parses all 525
  retail tracks; curve evaluation and property binding remain open.
- [x] Preserve `BSRotAccumTransfInterpolator` source identity and inherited
  transform keys through `PreparedAnimation`; 76 retail channels are retained,
  but Bethesda accumulated-rotation playback is not implemented.
- [x] Keep Wraithguard core, TES3, and TES4-family sources in separate CMake
  object/archive targets and keep the Godot adapter as an optional subproject.
  Portable family builds therefore avoid compiling Godot adapter code; a
  change within one family source only recompiles its owning translation unit.

These foundations do not establish full TES3 reconstruction, all asset
dependencies, a complete runtime, or parity between streaming and baking.
Template materialization does not implement container reset timers or actor
inventory persistence in `.ess` saves.

## Planned core work — `dev-v0.1.5`

- [ ] Define owning snapshots or stable IDs/resolvers so prepared content does
  not silently outlive borrowed Keening records.
- [ ] Define the portable request/result contract: game/load-order identity,
  source providers, typed reconstructed content, dependencies, provenance,
  diagnostics, cancellation, and error behavior.
- [ ] Centralize effective record, asset/model path, and override resolution
  used by runtime, bake, and CLI consumers.
- [ ] Complete portable CELL and exterior/interior snapshots, placements,
  terrain inputs, actor spawn/composition inputs, containers/inventory,
  doors/markers, lights, sound intent, and source provenance incrementally.
- [ ] Distinguish rendered references from editor/debug markers in portable
  content. Describe marker purpose and visibility; let the Godot adapter choose
  Godot marker nodes/resources and let Godowind control debug presentation.
- [ ] Resolve audio record/asset relationships and trigger intent portably;
  playback nodes, attenuation, and device output remain target behavior.
- [ ] Add stable content/cache identities covering game, selected plugin order,
  asset source identity, coordinate/scale policy, and converter revision.
- [ ] Report missing records/assets, unsupported data, conversion fallback,
  deleted/conflicting references, and lossy transforms consistently.
- [ ] Define coordinate and unit conventions per supported game before any
  normalization. Preserve source-space values and provenance.
- [ ] Keep cross-game abstractions only where verified semantics align; isolate
  TES3/TES4/FO3/FNV-specific interpretation.

## Planned Wraithguard-Godot adapter work

- [ ] Accept prepared Wraithguard values and create Godot resources/scenes
  without re-reading or reinterpreting ESM/ESP record meaning.
- [ ] Own Godot coordinate conversion, meshes/materials/textures, collision,
  lights/audio nodes, supported actor resources, scene construction, and Godot
  resource serialization.
- [ ] Make adapter availability optional for portable builds and explicitly
  identify operations that require an initialized Godot host.
- [ ] Support streamed/runtime realization and deterministic bake output from
  the same portable interpretation.
- [ ] Select packed/binary output only with a documented Godot version
  compatibility rule.
- [ ] Add adapter smoke coverage that instantiates resources from synthetic
  portable content and loads baked output in the target Godot version.

## GDExtension and Godowind handoff

- [ ] Keep the GDExtension API narrow: validate/marshal requests, invoke core or
  adapter services, return/load Godot values, manage object lifetimes, and
  surface structured diagnostics.
- [ ] Move substantive record-to-world reconstruction and portable cache policy
  out of `kagrenac/kagrenac-gx/src/runtime.cpp` as equivalent Wraithguard APIs and parity
  coverage are introduced.
- [ ] Keep Godot object construction and scene-tree mutation on the Godot side
  and honor its thread rules.
- [ ] Keep Godowind UI, input, scheduling/presentation choices, and gameplay
  interaction in Godot-owned code; request shared prepared content instead of
  maintaining a second model/terrain/marker resolver.
- [ ] Preserve existing script-facing methods and supported gameplay while
  migrating, or provide a documented compatibility layer.

## Runtime, streaming, and bake contract

- [ ] Keep stream, bake, and hybrid modes on the same Wraithguard interpretation
  and documented asset precedence.
- [ ] Add bounded, cancellable and coalesced content requests; prioritize the
  current cell and likely travel direction without blocking the render thread.
- [ ] Move thread-safe reads/portable decode to workers only where API lifetime
  and concurrency guarantees are explicit; create Godot objects on the correct
  thread.
- [ ] Add read/decode/realize timing, bytes, cache hit/miss, and resident-memory
  observations before selecting platform budgets.
- [ ] Batch resource/node realization within a frame budget and preserve
  collision handoff during cell transitions.
- [ ] Persist prepared data only under versioned content identity and verify
  invalidation on plugin/load-order/source changes.
- [ ] Verify desktop and Android budgets independently; console targets require
  actual SDK and device evidence.

## Acceptance gates

- [ ] Keening, Sunder, and Wraithguard core build and run without Godot headers,
  `godot-cpp`, or a Godot process.
- [ ] A portable consumer can request and consume reconstructed content.
- [ ] The Godot adapter realizes the same portable content used by the stream
  and bake paths.
- [ ] GDExtension documentation states ABI, ownership, threading, errors, and
  Godot resource lifetime; implementation contains no avoidable reconstruction
  policy.
- [ ] Godowind's current supported world path passes desktop smoke/runtime
  checks after each migration; Android device results are recorded separately.
- [ ] Representative real Morrowind data verifies cell, actor, asset, marker,
  terrain, and sound resolution with unsupported cases recorded.
- [ ] Streamed/baked/hybrid outputs are compared for tested content and
  differences are understood.
- [ ] Public adapter outputs and third-party dependencies/licenses are
  documented.

## Verification record

| Candidate / commit | Evidence | Remaining limits |
|---|---|---|
| `dev-v0.1.0` baseline | Desktop CTest suite: 14/14 passed before candidate-specific parser work | Baked/streamed parity, bounded async realization, lifetime-safe catalogs, and Android device checks remain open |
| `dev-v0.1.6-alpha` (`dd1d9c7`–`682184c`) | `cmake --build --preset godot-desktop --target godowind --parallel 2` and `--target godowind_project --parallel 2` succeeded; Godot 4.3 `--check-only` passed for `scripts/kagrenac_main.gd`; `ctest --test-dir _build/linux-x86_64/godot-desktop --output-on-failure` passed 39/39. Coverage includes TES3 inventory template materialization, runtime restocking/organic metadata, atomic Take All for non-owned organic containers, pickup of resolved placed inventory items with same-session cell-rebuild suppression and supported `OnPCAdd` dispatch, explicit MWScript basic-executor support flags, INFO result-script action generation, TES4 LAND mesh generation in source Z-up coordinates, CELL-to-LAND terrain resolution, LTEX/TXST texture-link resolution, and runtime consumption of Wraithguard's portable TES4 geometry/blend data. | Timed container restocking, `.ess` inventory/world-item persistence, and equipment state remain open. Godot terrain scene/material/collision realization and in-game visual validation remain open; returned dialogue actions still need live conversation dispatch; real-device/gameplay validation remains open. The sandbox prevented a full Godot startup smoke by denying user-config and local debug-socket writes. |

Later verification belongs in this table only with exact commands, result, and
remaining limits. The versioned plan is not evidence of implementation.
