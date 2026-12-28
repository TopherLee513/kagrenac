# TES3 NPC Rendering and Animation

**Status:** In progress
**Active branch:** `dev-v0.1.5-beta`

This milestone follows the planned `dev-v0.1.5` boundary: actor composition
and asset dependencies belong in portable Wraithguard core, rig/animation
decoding in Sunder, Godot skeleton/skin/animation resources in the
Wraithguard-Godot adapter, and actor node lifecycle/presentation in Godowind.
The GDExtension only bridges the prepared content. See
[architecture](../ARCHITECTURE.md); this is a target responsibility split, not
a claim that all layers are implemented.

## Goal

Load Morrowind NPC references from streamed cells as recognizable, correctly placed actors and animate their supported body rigs in Godowind. Keening and Sunder provide source-game interpretation and asset decoding; Wraithguard owns portable actor composition; the Godot adapter realizes it; Godowind owns scene-tree spawning and runtime animation playback.

This milestone covers NPC presentation and basic locomotion animation. It does not claim NPC AI, schedules, dialogue, combat, complete equipment behavior, or support for other games.

## Current baseline

- Keening parses TES3 `NPC_` and `CREA` records and CELL object references.
- Wraithguard has portable actor definitions/state and resolves race, class, birthsign, faction, and skill data.
- Godowind can render supported placed creature models and assemble some NPC race/gender BODY parts when assets resolve.
- Placed TES3 NPCs now prefer resolved race/gender BODY assets over generic NPC MODL placeholders; BODY records use latest-wins selection per part slot so a later plugin can override vanilla meshes. The fallback capsule follows the assembled mesh bounds when those bounds are sane. The local Better Bodies.esp has 192 BODY overrides: each race/gender full-skin NIF is referenced from many part slots. Wraithguard now collapses identical paths to one instance. The sample `bb_skinm_br.nif` contains Bip01 and 38 skin-instance entries in Sunder's sidecar, but its glTF output is flattened to one node with no glTF skins; Godot binding, armor slot masking, and animation remain unimplemented.
- Sunder's portable scene now retains TES3 skin transforms, skeleton/bone links, bind transforms, and per-vertex influences, verified by a synthetic Morrowind NIF fixture and JSON round-trip. This work was committed as `ac6b458`.
- Wraithguard can decode KF clips through the mounted asset resolver and match animation channels to NIF nodes case-insensitively, reporting missing targets. The adapter does not yet realize rigged meshes or play those clips.
- `CharacterCatalog` resolves NPC definitions, race/gender body-part choices, and player chargen profiles from parsed records. End-to-end actor composition and runtime presentation remain open.
- Wraithguard's portable actor definition now preserves NPC inventory, spells, script/death-item links, disposition, gold, AI services and thresholds, and parsed AI package values instead of dropping those record fields. Runtime behavior remains open.
- NPC gameplay spawning and skeletal animation are not verified as a complete runtime path.

## Implementation gates

### 1. Resolve placed NPC content portably

- [ ] Resolve effective NPC references from the selected plugin/load order and loaded CELL, honoring overrides, deletions, enable state, transforms, and stable reference identity.
- [x] Inspect the local Better Bodies.esp BODY override scheme and correct the shared-full-skin duplicate instancing. The remaining gate is to implement and verify slot-aware mesh visibility/equipment composition against the sidecar's rig data.
- [ ] Resolve `NPC_`, `RACE`, body-part, head, hair, and relevant inventory/equipment records through Keening and Wraithguard without re-parsing plugin bytes in Godowind; verify the full body/equipment appearance against representative local NPCs.
- [ ] Build a Wraithguard actor composition containing source record identity, transform, body-part asset dependencies, skeleton/skin references, material/texture dependencies, and diagnostics.
- [ ] Preserve plugin/record/asset provenance and report missing or unsupported body parts rather than silently dropping the actor.
- [ ] Keep engine-neutral actor composition and queries independent of Godot types.

### 2. Decode rigs and animation assets in Sunder

- [x] Preserve TES3 skin instance links, skeleton root, bone nodes, overall/bone bind transforms, and per-vertex weights through the engine-neutral scene API and JSON v2; synthetic end-to-end fixture passes.
- [ ] Extend supported NIF parsing for the TES3 assets needed to identify node hierarchy, bones, skin instances, weights, bind transforms, and animation controllers.
- [ ] Parse supported KF sequences into portable clips with target bones, key times, translations, rotations, scales, and text keys where present.
- [ ] Resolve animation assets and dependencies through Sunder’s asset resolver, retaining source archive/path provenance.
- [ ] Add small redistributable synthetic NIF/KF fixtures for rig hierarchy, weights, transforms, and animation tracks.
- [ ] Return explicit diagnostics for unsupported blocks, unresolved bone targets, missing KF files, and invalid skin weights.

### 3. Realize animated actors in the Godot adapter

- [ ] Convert Wraithguard rig/skin/clip descriptions to Godot skeleton, skin, mesh, and animation resources only in `wraithguard_godot`.
- [ ] Apply coordinate, bind-pose, bone-index, and animation-time conversions at the adapter boundary and document the conventions.
- [ ] Preserve material alpha and texture assignments for NPC body parts.
- [ ] Add a headless Godot adapter smoke test that instantiates a rig and plays a synthetic clip without requiring game assets.

### 4. Spawn and animate NPCs in Godowind

- [ ] Spawn NPC actors from loaded CELL references using the portable Wraithguard composition and Godot adapter.
- [ ] Keep spawned actors keyed by stable game reference identity so cell unload/reload does not duplicate them or lose runtime presentation state.
- [ ] Play supported idle animation on spawn and select idle/walk/run clips from actor movement state; do not add AI or autonomous movement in this milestone.
- [ ] Keep presentation collision consistent with the actor transform and avoid collision from debug/fallback markers.
- [ ] Emit actionable Godot diagnostics that retain Wraithguard/Sunder source provenance when an actor or animation cannot be realized.

### 5. Verify and document

- [ ] Add portable tests for stable actor identity, CELL transform application, body-part dependency resolution, provenance, and missing-asset diagnostics.
- [ ] Run core/TES3/Wraithguard tests and Godot adapter/Godowind smoke tests for enabled configurations.
- [ ] With a local Morrowind installation, inspect representative humanoid NPCs with different races, genders, heads, hair, equipment, and animation sets; do not add proprietary assets to the repository.
- [ ] Verify cell transitions and streaming do not duplicate NPC nodes or leave orphaned animation/collision resources.
- [ ] Record exact tested actors/assets, supported animation coverage, unsupported NIF/KF blocks, and frame-time/memory observations.

## Acceptance criteria

- A placed TES3 NPC in a loaded CELL resolves through Keening and Wraithguard and appears at the record’s transform in Godowind.
- A supported race/gender/body/head/hair combination produces a rigged actor with correct source textures and alpha.
- At least idle and locomotion clips play on supported rigs; missing or unsupported animation data is reported with source record and asset details.
- Unloading and reloading the CELL does not duplicate actors or lose stable reference association.
- Portable interpretation remains in Wraithguard/Sunder; Godot resources and scene-tree lifecycle remain outside Wraithguard core.
- Tests distinguish synthetic fixture coverage from real-install visual verification.

## Deferred follow-up

- NPC AI, navigation/pathgrids, schedules, dialogue, quests, combat, and autonomous behavior.
- Complete inventory, equipment-slot, armor-swapping, and weapon animation behavior.
- Player first-person/third-person presentation and character creation.
- Complete NIF/KF coverage for every Morrowind asset and every modded rig.
- Oblivion/Fallout NPC semantics or animation compatibility.
