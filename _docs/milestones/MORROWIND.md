# MORROWIND

Unchecked items remain incomplete. Checked items have implementation evidence; limits and required real-install checks are stated inline or in the verification log.

## Data and assets

- [x] TES3 ESM container reading, typed record parsing, and layered CELL/reference override behavior are covered by synthetic regression tests
- [ ] Complete TES3 record coverage and base-game/mod validation
- [x] Runtime and Wraithguard build the selected plugin/master order and apply later plugin layers
- [ ] Full missing-master, duplicate-master, and conflicting asset precedence diagnostics
- [x] Stream/resolve selected BSA and loose assets through Sunder; preserve source archive/file information in the portable resolver
- [ ] Full BSA variant, mixed-case, loose-vs-archive precedence, and large-archive install audit
- [x] Sunder NIF decoding and glTF conversion paths plus KF conversion tests are present
- [ ] Complete NIF/KF block, animation, skin, and game-install coverage
- [x] Runtime LAND textures, menu/splash image paths, and DDS-to-PNG conversion paths exist
- [ ] Complete texture format, material, icon, splash, and import validation
- [x] Loose/BSA music and sound paths, BIK-to-OGV conversion, and runtime audio/video plumbing are present
- [ ] Verify audible playback and real-install BIK conversion on desktop and Android
- [x] Missing-model and conversion diagnostics are preserved with an explicit fallback path

## World

- [x] Stream TES3 exterior LAND grids and assemble cell references; terrain meshes include collision
- [ ] Verify baked terrain texture/material/collision parity and adjacent seams on a real install
- [x] Load interior cells and place static references through Godowind's runtime loader
- [ ] Complete animated references, KF playback, and full NIF controller behavior
- [x] Parse and retain CELL water flags/heights
- [ ] Render water and verify placement/materials against Morrowind
- [x] Parse region weather tables and expose them in cell snapshots/baked metadata
- [ ] Implement weather selection, transitions, precipitation, and weather-driven audio
- [ ] Sky, sun, moons and stars
- [x] Preserve CELL ambient/sun/fog values; runtime day/night and interior environment have initial behavior
- [ ] Verify complete directional lighting, time-of-day color, and sky parity
- [x] Place point lights with source range/color data
- [ ] Implement light flicker and VFX lighting behaviors
- [x] Apply current CELL fog metadata in runtime interior mood setup
- [ ] Verify fog density/color across interiors, exteriors, and weather
- [x] Generate collision for terrain and supported static scene geometry
- [ ] Verify collision behavior for all NIF shapes, animated objects, and gameplay actors
- [ ] Doors and transitions
- [x] Interior DOOR activation opens/closes the placed door mesh and collision consistently (Godot 4.3 headless smoke check)
- [x] Door open/closed state and debug unlock survive a cell unload/reload (Godot 4.3 headless smoke check; runtime state is keyed by stable door lock/reference identity)
- [x] Destination doors preserve cell transitions, with door animation/state exercised separately (opens before transition; already-open doors transition immediately)
- [x] Generate streamed, baked, and hybrid project modes; the CTest mode fixture checks their output layout
- [ ] Verify streamed/baked/hybrid resource and behavior parity with a real installation
- [x] Cache decoded NIF meshes and LAND textures; prefetch exterior cell asset bytes on a worker before walking-region construction
- [ ] Move expensive scene decoding/realization into bounded asynchronous steps and measure frame-time/memory; Godot object creation currently stays on the main thread

## Characters

- [x] Portable NPC actor definitions and independent mutable runtime state in Wraithguard
- [x] Eight TES3 attributes represented by typed Wraithguard indices
- [x] All 27 TES3 skills represented by typed Wraithguard indices
- [x] Health, Magicka and Fatigue base/current values in portable actor state
- [ ] Encumbrance calculations and inventory weight integration
- [x] Wraithguard resolves RACE, CLAS, BSGN, FACT and SKIL records for character consumers; player birthsign selection and gender remain open
- [x] Keening parses NPC_ and CREA record data; Wraithguard maps NPC records to portable actor definitions
- [ ] Spawn NPC_/CREA instances and calculate runtime stats from race/class/game rules
- [ ] BODY assembly, head and hair
- [ ] First-person player model
- [ ] Third-person player model
- [ ] Skeletons and skinning
- [ ] Equipment models and animations
- [ ] Character creation

## Inventory

- [x] Keening parses CONT definitions and NPC/CREA inventory fields
- [ ] Spawn/query CONT records as mutable runtime container instances
- [ ] NPC and creature inventories
- [ ] Item definitions and instances
- [ ] Stack splitting and merging
- [ ] Atomic transfers
- [ ] Equipment slots
- [ ] Ownership
- [ ] Condition and charges
- [ ] Pickup and dropping
- [ ] Capacity and encumbrance
- [ ] Leveled inventories
- [ ] Merchant trading
- [ ] Persistent containers

## Player and UI

- [x] First-person keyboard movement, sprint/sneak/jump, mouse look, and interaction input
- [ ] Rebindable input actions, configurable deadzones, and robust focus/modal handling
- [ ] Gamepad and deadzones
- [ ] Touch input groundwork
- [ ] First/third-person camera
- [ ] HUD and interaction prompts
- [ ] Pause menu
- [ ] PlayerScreen attributes and skills
- [ ] Inventory and equipment
- [ ] Diseases, buffs and debuffs
- [ ] Two-inventory transfer screen
- [ ] Minimap
- [ ] Local map
- [ ] World map
- [ ] Journal and dialogue UI

## Gameplay

- [ ] Melee and ranged combat
- [ ] Hit chance, damage and armor rules
- [ ] Blocking and fatigue
- [ ] Magic and effects
- [ ] Enchanting
- [ ] Alchemy
- [ ] Diseases and cures
- [ ] Leveling and skill progression
- [ ] Stealth and crime
- [ ] NPC AI and pathgrids
- [ ] Dialogue and persuasion
- [ ] Factions and reputation
- [ ] Merchant and travel services
- [ ] TES3 scripts and opcode coverage
- [ ] Quests and journal
- [ ] Resting and waiting
- [ ] Save/load and persistent world state

## Release

- [ ] Base campaign verified
- [ ] Tribunal verified
- [ ] Bloodmoon verified
- [ ] Representative mods
- [ ] Long-duration testing
- [ ] Save/load regression
- [ ] Streaming/baking parity
- [ ] Performance and memory optimization
- [ ] Desktop and Android verification
- [ ] Document differences from Morrowind.exe and OpenMW

## Verification log

| Commit | Build/test evidence | Status or blocker |
|---|---|---|
| `5190c9f` | Godot 4.3 headless `editor_shell/tests/door_activator_smoke.gd`; `cmake --build --preset godot-desktop --parallel 2`; `ctest --preset godot-desktop` (12/12) | Door state is restored when the same cell is loaded again. This is in-memory runtime persistence only; save/load serialization and visual verification against a real Morrowind install remain open. |
| `122db57`, `188ac24` | `cmake --build --preset godot-desktop --parallel 2`; `ctest --preset godot-desktop` (13/13); `cmake --build --preset cli-desktop --parallel 2`; `ctest --test-dir build/cli-desktop --output-on-failure` (11/11) | Added Wraithguard NPC record conversion, independent instance state, and latest-wins RACE/CLAS/FACT/BSGN/SKIL lookup. Godowind NPC spawning, player birthsign/gender, calculated stats, encumbrance, and models remain open. |
| `dev` integration | `cmake --build --preset godot-desktop --parallel 2`; `ctest --preset godot-desktop` (13/13); `git diff --check` | Updated output-layout and pipeline assertions pass. Godot CLI is not installed in this environment, so editor dock and door smoke checks were not rerun for this revision; Godot resource import and real-game parity remain open. |
