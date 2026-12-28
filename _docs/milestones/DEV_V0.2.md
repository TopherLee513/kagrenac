# `dev-v0.2` — Morrowind through New Vegas world generation

**Status: planned.** This is the next world-generation milestone after the
v0.1.5 beta has been built and tested. It does not claim current full-game
compatibility. The individual game checklists remain the detailed parser and
verification source for Morrowind, Oblivion, Fallout 3, and Fallout: New Vegas.

## Goal

Generate an explorable, game-faithful world from each supported installation
without shipping proprietary game data in Kagrenac builds. The supported scope
is Morrowind, Oblivion, Fallout 3, and Fallout: New Vegas. Parse and resolve the
complete relevant plugin/load-order data, then stream the world so that every
CELL, exterior terrain tile, and referenced world resource can be loaded as
needed. “Full world” does not mean keeping every cell resident at once.

Keening owns format-level plugin and save parsing. Sunder owns loose-file and
archive access plus format-driven asset parsing/conversion. Wraithguard owns
engine-neutral record-to-asset resolution and world reconstruction. The
Godot adapter and Godowind realize, stream, and present that prepared content.
Godot must not become a requirement for the portable parse/resolve/bake path.

## Acceptance gates

### 1. Record and asset coverage

- [ ] Audit all record types and subrecords in each installed base master and
  selected official DLC. Report typed, raw-preserved, malformed, and unknown
  data separately; record counts alone do not prove semantics.
- [ ] Resolve load order, masters, overrides, deletions, and global FormIDs for
  TES3 and each TES4-family game. Verify conflicts with representative DLC and
  plugin stacks.
- [ ] Resolve all supported record-to-asset links through ordered BSAs and
  loose files, preserving provenance and missing-resource diagnostics.
- [ ] Validate every supported archive version against retail archives and
  representative mods. Exercise compressed, uncompressed, zero-length,
  malformed, and unusual-entry cases.
- [ ] Expand NIF/KF, image/texture, audio, and video coverage from stratified
  retail and mod samples. Keep unsupported structures explicit and never
  silently turn a partial decode into a completed compatibility claim.

### 2. Streamable CELL and worldspace construction

- [ ] Build interiors with static geometry, transforms, materials, collision,
  doors, lights, marker policy, water, and ambient sound intent.
- [ ] Build exterior CELL placement and landscape from CELL/LAND and the
  appropriate game-family records. Preserve texture layers, vertex color and
  normals, water height, and collision where supplied.
- [ ] Stream neighboring cells and worldspaces with stable identity, safe
  unload/reload, cancellation, and no stale references after transitions.
- [ ] Build relevant distant terrain/LOD and test seams, height continuity,
  texture transitions, water boundaries, and collision at cell edges.
- [ ] Cover Oblivion worldspaces and gates, Fallout 3 worldspaces and vaults,
  and New Vegas worldspaces and DLC/interior transitions with explicit game
  fixtures and install-based evidence.
- [ ] Make navigation/pathgrid data available to engine-neutral consumers;
  validate links and destinations before any game-specific pathfinding policy.

### 3. Environment and presentation

- [ ] Apply each game's time/calendar, weather regions/chances, lighting,
  fog, sky, sun/moons/stars, and water settings from parsed installation and
  plugin data where those sources define them.
- [ ] Keep optional enhanced sky/clouds, god rays, water, terrain detail,
  ground cover, and weather effects independent from baseline game appearance.
- [ ] Make water respond visually to shoreline intersections and nearby
  opaque geometry using verified depth/material inputs; keep physical water
  interaction a separate feature with a defined collision model.
- [ ] Load spatial ambient emitters, region/cell ambience, music, and triggered
  sound effects with correct path resolution, distance/attenuation, loop,
  trigger, and interior/exterior rules. Track missing and unsupported audio.
- [ ] Verify baseline rendering and enhanced effects separately on desktop
  and Android hardware. Report renderer-specific compromises.

### 4. Actors and interactive world

- [ ] Reconstruct Morrowind NPC/creature bodies from body-part, race, clothing,
  armor, and Better Bodies overrides; add skeleton binding and KF animation
  playback with explicit unsupported-track reporting.
- [ ] Parse and assemble Oblivion, Fallout 3, and New Vegas NPC/creature
  appearance from their own race/head/armor-add-on records and assets.
- [ ] Place and ground actors with verified collision; load idle/animation
  markers and connect animation sets.
- [ ] Make player start selection data-driven per game, preferring parsed save
  location when loading a save and game start records/configuration otherwise.
- [ ] Add reliable door activation, locks, cell transitions, containers,
  inventory, books, and environment interaction before deeper gameplay systems.

### 5. Portable bake and runtime parity

- [ ] Produce engine-neutral binary snapshots for large record families and
  deterministic smaller-record resources without requiring JSON for large
  CELL/LAND lists.
- [ ] Support streamed, baked, and hybrid paths from the same Wraithguard
  interpretation and asset identity policy.
- [ ] Compare the same load order in streaming and baked scenes for record
  identities, transforms, meshes, textures, materials, collision, water,
  environment, audio intent, and diagnostics.
- [ ] Keep all runtime/editor caches and parsed game data outside Git. Runtime
  cache outputs use `user://data_files`; editor bakes use project resources;
  CLI exports use an explicit output directory.

### 6. Performance and platform gates

- [ ] Complete the [v0.1.5 load-time optimization plan](DEV_V0.1.5.md#load-time-and-cell-streaming-optimization)
  with cold/warm phase measurements, bounded caches, staged streaming, and
  desktop/Android memory budgets.
- [ ] Build and run focused tests for library-only, Godot desktop, and Android
  export configurations. Verify Android permissions, storage access, memory
  behavior, audio decoding, and sustained cell transitions on a device.
- [ ] Treat console builds as separate SDK/toolchain verification, not as a
  claim inherited from desktop or Android success.
- [ ] Keep proprietary Bethesda data/assets out of packages and repository
  history; test against user-provided/local installations.

## Definition of done

Every game gate has retail-install evidence and synthetic malformed-input
coverage. The player can traverse the supported worldspaces with correct
terrain, visible references, collision, environment, water, doors, and ambient
audio while cells stream and unload. Morrowind, Oblivion, Fallout 3, and New
Vegas each have independent regression evidence. Remaining unsupported records
or assets are reported with an explicit, reviewed list; no blanket “100%” claim
is made from sampled conversion rates.

## Verification log

| Commit/branch | Build/runtime evidence | Remaining gaps |
|---|---|---|
| `a17dc53` on `dev-v0.1.6-alpha` | Desktop CMake build and CTest pass (36/36); Godot 4.3 installed-data smoke built a 3×3 terrain region around grid `0_0` for Oblivion and FO3 (9 tiles each) and 7 available tiles for New Vegas. CELL references, rendered objects, and available placed-reference colliders were counted per region in the game checklists. Android `godowind` shared-library target linked with NDK r30. | One region per game is not full-world traversal. Player-driven streaming/unload cycles, missing/unsupported terrain materials, visual review, and the sparse New Vegas placed-object collision result remain open. |
| `dev-v0.1.6-alpha` working tree | Full Linux desktop build and CTest pass (36/36). Godot 4.3 installed-data prefetch resolved 69 Oblivion, 227 Fallout 3, and 128 New Vegas assets; all three built 9/9 region tiles. New Vegas default grid selection now picks worldspace 894758 based on LAND coverage at `0_0`. TES4 BSA extraction rejects out-of-archive ranges and entries/decompressed output above 256 MiB before large allocation. | Headless regional build/prefetch evidence only; full-world traversal, visuals/materials, real-device memory behavior, and acceptance tests remain open. The current BSA extraction API still uses whole-entry buffers, so entries above 256 MiB are not supported. |
| `dev-v0.1.6-alpha` working tree | Godot 4.3 `tes4_world_session_smoke.gd` passes. Its fake runtime verifies the configured Oblivion, Fallout 3, and New Vegas starting-cell selection, marker transform forwarding, center-first incremental terrain requests, and distance-based LOD selection. | Synthetic session behavior only; it does not verify plugin start-marker parsing, retail CELL/LAND data, terrain visuals/collision, or player-driven traversal. |
| Planned | | |
