# FALLOUTNV

All items are initially unchecked. Mark complete only with implementation and verification evidence.

## Foundation

### Shared asset/container preflight (verified; not full game support)

- [x] Recognize TES4 BSA header version 104 and reject unsupported version 105 (`sunder_format_detection`); this is header detection, not full archive compatibility.
- [x] Detect BIKf/BIKb/BIKi and NetImmerse NIF signatures for asset routing (`sunder_format_detection`).

- [x] Share the TES4 structural reader for record groups and raw FormIDs (`keening_tes4_oblivion_parser`); FO3-specific and New Vegas-specific semantics remain separate, unimplemented work
- [ ] New Vegas record and flag differences
- [ ] Asset format differences
- [ ] Weapon and ammunition records
- [ ] NPC and companion records
- [ ] Dialogue, script and quest differences
- [ ] Factions, perks, challenges and recipes

## Gameplay

- [ ] New Vegas SPECIAL and skills
- [ ] Perks
- [ ] Damage threshold
- [ ] Weapon modifications
- [ ] Ammunition variants
- [ ] Faction reputation
- [ ] Disguises
- [ ] Hardcore mode
- [ ] Hunger, thirst and sleep
- [ ] Survival and crafting
- [ ] Companion commands
- [ ] Challenges
- [ ] Dialogue conditions
- [ ] Quest branching and endings
- [ ] New Vegas scripting extensions
- [ ] Save/load

## Release

- [ ] Base campaign and major faction paths
- [ ] Dead Money
- [ ] Honest Hearts
- [ ] Old World Blues
- [ ] Lonesome Road
- [ ] Gun Runners Arsenal
- [ ] Couriers Stash
- [ ] Independent FNV build
- [ ] Representative mods
- [ ] Streaming, baking and hybrid verification
- [ ] Performance and regression tests

## Verification log

| Commit | Build/test evidence | Status or blocker |
|---|---|---|
| `dev-v0.1.4-beta3` shared TES4 structural baseline | `tests/tes4_oblivion_parser_test.cpp` covers raw FormID and GRUP ancestry plus explicit FNV game context; registered as `keening_fnv_dispatch`. | The test was not rerun for this checklist update. FNV-specific record/flag differences, master resolution, and runtime remain unimplemented. |
| | | |
