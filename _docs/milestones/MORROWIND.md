# MORROWIND

All items are initially unchecked. Mark complete only with implementation and verification evidence.

## Data and assets

- [ ] TES3 record coverage
- [ ] Master dependencies
- [ ] Overrides and load order
- [ ] BSA and loose assets
- [ ] NIF and KF
- [ ] Textures, icons and splash
- [ ] Music, sound and video
- [ ] Missing asset diagnostics

## World

- [ ] Exterior terrain
- [ ] Interior cells
- [ ] Static and animated references
- [ ] Water
- [ ] Weather
- [ ] Sky, sun, moons and stars
- [ ] Ambient and directional lighting
- [ ] Point and flickering lights
- [ ] VFX lighting
- [ ] Fog
- [ ] Collision
- [ ] Doors and transitions
- [x] Interior DOOR activation opens/closes the placed door mesh and collision consistently (Godot 4.3 headless smoke check)
- [x] Door open/closed state and debug unlock survive a cell unload/reload (Godot 4.3 headless smoke check; runtime state is keyed by stable door lock/reference identity)
- [x] Destination doors preserve cell transitions, with door animation/state exercised separately (opens before transition; already-open doors transition immediately)
- [ ] Streaming, baked and hybrid modes

## Characters

- [x] Portable NPC actor definitions and independent mutable runtime state in Wraithguard
- [x] Eight TES3 attributes represented by typed Wraithguard indices
- [x] All 27 TES3 skills represented by typed Wraithguard indices
- [x] Health, Magicka and Fatigue base/current values in portable actor state
- [ ] Encumbrance calculations and inventory weight integration
- [x] Wraithguard resolves RACE, CLAS, BSGN, FACT and SKIL records for character consumers; player birthsign selection and gender remain open
- [ ] NPC_ and CREA including auto-calculated stats
- [ ] BODY assembly, head and hair
- [ ] First-person player model
- [ ] Third-person player model
- [ ] Skeletons and skinning
- [ ] Equipment models and animations
- [ ] Character creation

## Inventory

- [ ] CONT records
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

- [ ] Keyboard and mouse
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
| | | |
