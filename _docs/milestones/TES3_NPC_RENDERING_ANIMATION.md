# TES3 NPC Rendering and Animation

**Status:** In progress
**Active branch:** `dev-v0.1.6-alpha`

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
- Placed TES3 NPCs prefer resolved race/gender BODY assets over generic NPC MODL placeholders; BODY records use latest-wins selection per part category, so the vanilla body is the baseline and later plugin overrides are applied by load order. Unmarked NPC inventory is no longer treated as equipped clothing/armor. The optional Better Bodies.esp has 192 BODY overrides: each race/gender full-skin NIF is referenced from multiple categories. Its `bb_skinm_br.nif` has 38 skin instances in Sunder's portable scene. The Godot adapter merges skin influences, and the current correction preserves per-shape inverse binds. User screenshots now confirm that the prior node-count and bounds checks did not catch the visible placement failure.
- Static vanilla BODY geometry is baked into model-root coordinates by the asset builder. Godowind now applies the inverse rest transform of its target `xbase_anim.nif` bone to the attached mesh, keeping it in actor model space at rest while allowing the attachment to follow later bone animation. This transform correction still needs a native build and retail visual verification.
- Sunder's portable scene now retains TES3 skin transforms, skeleton/bone links, bind transforms, and per-vertex influences, verified by a synthetic Morrowind NIF fixture and JSON round-trip. This work was committed as `ac6b458`.
- Wraithguard can decode KF clips through the mounted asset resolver and match animation channels to NIF nodes case-insensitively, reporting missing targets. The Godot adapter builds Skeleton3D/Skin nodes and attaches KF clips. The latest user screenshots show vanilla pieces piled around the ground and a few floating, while Better Bodies' full body appears above the head. Correctly locating vanilla pieces on the TES3 attachment skeleton and aligning Better Bodies' per-shape bind spaces are still being implemented and need a visual rerun.
- `CharacterCatalog` resolves NPC definitions, race/gender body-part choices, and player chargen profiles from parsed records. End-to-end actor composition and runtime presentation remain open.
- Wraithguard's portable actor definition now preserves NPC inventory, spells, script/death-item links, disposition, gold, AI services and thresholds, and parsed AI package values instead of dropping those record fields. Runtime behavior remains open.
- Player equipment validation and overlapping armor/clothing body-slot resolution now live in Wraithguard's portable TES3 `Equipment` state. `plan_npc_loadout` deterministically ranks carried weapons and wearable gear using actor skills, class major/minor skills, race skill bonuses, condition, damage/protection, ammunition quantity, and known enchantment charge. It returns affordable spell IDs and diagnostics; selected armor/clothing now feeds NPC body composition. Actual weapon attachment and spell casting remain runtime work.
- NPC gameplay spawning and skeletal animation are not verified as a complete runtime path.

### Latest visual regression

On 2026-12-30 the user reported that most NPC meshes were piled on the ground
and a couple of parts floated, then supplied screenshots confirming the same
problem and showing Better Bodies' full body over the head. Earlier headless
checks counted nodes and bounds but did not validate where the rendered body
parts landed. Retail `xbase_anim.nif` provides named attachment bones. The
current implementation adds bilateral vanilla attachment selection, preserves
skin-space binds for each shape, and supplies initially selected armor/clothing
to body composition. Placement and appearance are not visually verified yet.
Failed skin builds still report a missing-asset
diagnostic instead of drawing misplaced static geometry.
Unmarked inventory items are not drawn as worn gear. Earlier headless runtime
checks against the local retail install streamed the Census and Excise Office
with vanilla plugins (3 actors, 6 skinned meshes, 33 static head/hair/part
meshes, no missing meshes) and with Better Bodies enabled (3 actors, 6 skinned meshes,
6 remaining static head/hair meshes, no missing meshes). This confirms both
load-order variants reach the runtime renderer, but bounds/count inspection
does not replace visual inspection or animation playback verification.

### Synthetic adapter verification

`export_shell/tests/rigged_skin_bind_smoke.gd` constructs two skinned shapes
with separate source skin instances and one shared bone. It verifies that the
adapter merges them to one Godot bind, remaps both shapes' vertex indices, and
that the model-root bind pose remains identity. It also verifies that an
unskinned fixture is explicitly identified as static. It passed on Godot 4.3
headless after the adapter rebuild. The `wraithguard_actor` and
`keening_tes3_load_order` CTest cases passed. This synthetic check does not
replace visual inspection of vanilla Morrowind or Better Bodies actors.

### Retail-data runtime verification

On 2026-12-30, a headless Godowind 4.3 run loaded Morrowind.esm, Tribunal.esm,
and Bloodmoon.esm from the local install, then streamed the Census and Excise
Office. The effective load order completed in 125.617 seconds and the cell in
162.492 seconds in the local `-O0` build. The three NPCs produced six skinned
mesh nodes and 33 static body-part nodes, with no missing meshes. A separate
run with Better Bodies.esp appended to the selected load order produced three
actors, six skinned mesh nodes, six static head/hair nodes, and no missing
meshes. These are headless scene-tree and bounds checks; the stall-prone local
build configuration and lack of visual inspection limit what they prove.
The latest repeat with Better Bodies completed load-order construction in
284.7 seconds but hit its 360-second cap during cell streaming, so it did not
produce a second NPC count; the earlier completed run remains the BB evidence.

## Implementation gates

### 1. Resolve placed NPC content portably

- [ ] Resolve effective NPC references from the selected plugin/load order and loaded CELL, honoring overrides, deletions, enable state, transforms, and stable reference identity.
- [x] Inspect the local Better Bodies.esp BODY override scheme and collapse repeated references to its shared full-skin NIF to one actor instance. Vanilla race/gender body parts remain the baseline; optional plugin overrides apply by load order.
- [x] Attach vanilla BODY pieces to the correct `xbase_anim.nif` bones, including both left/right instances for paired body categories; keep repeated full-body mod NIFs as one rigged actor mesh. The attached meshes are now transformed into bone rest-local space; native build and retail visual verification remain open.
- [ ] Resolve `NPC_`, `RACE`, body-part, head, hair, and relevant inventory/equipment records through Keening and Wraithguard without re-parsing plugin bytes in Godowind; verify the full body/equipment appearance against representative local NPCs.
- [x] Plan deterministic NPC initial equipment from actor preferences and owned resources: rank weapons and wearable gear using skills/class/race, require suitable ammunition for ranged weapons, account for available spells/magicka and item condition/charges, and return selected item IDs plus reasons/diagnostics. Selected wearable IDs feed the precomputed NPC body-part composition. Weapon presentation and spell use remain open.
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
