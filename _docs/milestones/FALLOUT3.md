# FALLOUT3

All items are initially unchecked. Mark complete only with implementation and verification evidence.

## Foundation

### Shared asset/container preflight (verified; not full game support)

- [x] Identify TES4 BSA headers and version 103 in a synthetic Fallout 3-compatible archive (`sunder_bsa_audio`).
- [x] Detect BIKf/BIKb/BIKi and NetImmerse NIF signatures for asset routing (`sunder_format_detection`).

- [x] Read shared TES4 record groups and preserve raw FormIDs/GRUP ancestry (`keening_tes4_oblivion_parser`; no FO3-specific FormID resolution or semantic coverage)
- [ ] Master dependencies and overrides
- [ ] BSA and NIF variants
- [ ] Textures and materials
- [ ] Weapon geometry
- [ ] Skeletons and animations
- [ ] Worldspaces and terrain
- [ ] Interiors
- [ ] NAVM
- [ ] NPCs and creatures
- [ ] Terminals and dialogue
- [ ] Audio, radio and lip data

## Gameplay

- [ ] SPECIAL
- [ ] Skills and perks
- [ ] Character creation and progression
- [ ] Health, AP and radiation
- [ ] Firearms and ammunition
- [ ] Reloading and condition
- [ ] Repair
- [ ] Body-part damage
- [ ] Armor and damage resistance
- [ ] Melee and explosives
- [ ] VATS
- [ ] Inventory and equipment
- [ ] Consumables and effects
- [ ] Pip-Boy
- [ ] Lockpicking and hacking
- [ ] Dialogue and karma
- [ ] Factions and companions
- [ ] AI and navigation
- [ ] Scripts and quests
- [ ] Save/load

## Release

- [ ] Base campaign
- [ ] Operation Anchorage
- [ ] The Pitt
- [ ] Broken Steel
- [ ] Point Lookout
- [ ] Mothership Zeta
- [ ] Independent FO3 build
- [ ] Representative mods
- [ ] Streaming, baking and hybrid verification
- [ ] Performance and regression tests

## Verification log

| Commit | Build/test evidence | Status or blocker |
|---|---|---|
| `dev-v0.1.4-beta3` shared TES4 structural baseline | `tests/tes4_oblivion_parser_test.cpp` covers raw FormID and GRUP ancestry and explicit FO3 game context; registered as `keening_fo3_dispatch`. | The test was not rerun for this checklist update. FO3-specific FormID/master resolution, records, assets, and runtime remain unimplemented. |
| | | |
