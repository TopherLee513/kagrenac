# FALLOUTNV

All items are initially unchecked. Mark complete only with implementation and verification evidence.

Keep FNV record meaning in Keening, asset decoding in Sunder, portable world
reconstruction in Wraithguard, and target realization in adapters. Godowind's
GDExtension should not become an FNV-specific reconstruction layer. Follow the
planned [`dev-v0.1.5` boundary](DEV_V0.1.5.md) while verifying FNV
independently from Oblivion and FO3.

New Vegas does not get its own parser pipeline. It uses the Fallout 3 / TES4
family path in [FALLOUT3.md](FALLOUT3.md) and records only the differences
below. Wraithguard asks for New Vegas when those differences must apply.

- [x] Reuse the shared FO3/FNV Wraithguard NAVM resolver for triangle vertices, edge topology, door links, and external NAVM links. Synthetic shared-layout fixtures pass; New Vegas retail NAVM data has not yet been audited. Schema: [FNV NAVM](https://tes5edit.github.io/fopdoc/FalloutNV/Records/NAVM.html).

## Foundation

- [x] Add Fallout: New Vegas to the Godowind game selector and route the TES4-family world session to `GoodSpringsDocMitchellHouse`. The fake-runtime session smoke test verifies the requested cell ID; the installed New Vegas master has not been checked to confirm that cell and its start marker resolve.
- [ ] Load the Doc Mitchell house or its exit door marker with correct collision and player placement, then verify explorable exterior cell transitions against retail `FalloutNV.esm`.

### Shared asset/container preflight (verified; not full game support)

- [x] Recognize TES4 BSA header version 104 and reject unsupported version 105 (`sunder_format_detection`); this is header detection, not full archive compatibility.
- [x] Detect BIKf/BIKb/BIKi and NetImmerse NIF signatures for asset routing (`sunder_format_detection`).

- [ ] Reuse compatible FO3 infrastructure
- [ ] New Vegas record and flag differences
- [ ] Asset format differences
- [ ] Weapon and ammunition records
- [x] Decode selected AMMO DATA, DAT2 projectile/consumption fields, YNAM/ZNAM, SCRI, and RCIL links (`keening_fnv_dispatch`, synthetic fixture)
- [x] Decode selected CREA ACBS/DATA, combat links, factions, counted inventory, and spells (`keening_fnv_dispatch`, synthetic fixture)
- [x] Decode selected FNV WEAP DATA/DNAM/CRDT fields and repeated WMI1 modification links (`keening_fnv_dispatch`, synthetic fixture); full modification semantics remain open.
- [x] Decode selected FNV ARMO DATA, DNAM, BMDT, model/icon variants, and selected links (`keening_fnv_dispatch`, synthetic fixture); FNV-specific animation-sound links remain open.
- [x] Decode FNV BOOK DATA, text, icons, script, and pickup/drop sounds using the shared verified 10-byte layout (`keening_fnv_dispatch`, synthetic fixture).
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
| `dev-v0.1.5-alpha3` working tree | Shared TES4 parser decodes selected FNV AMMO fields, including FNV-only DAT2 projectile count/reference, weight, consumed-ammo reference/percentage, plus script and ammo-effect links. Synthetic FNV dispatch fixture passes. Schema: [xEdit FNV AMMO](https://tes5edit.github.io/fopdoc/FalloutNV/Records/AMMO.html). | Synthetic fixture only; retail FNV validation and complete weapon/ammunition behavior remain open. |
| `dev-v0.1.5-alpha3` working tree | FNV `CREA` uses the FO3-family creature ACBS/DATA layouts and parses selected creature links, factions, counted inventory, and spells. Synthetic family test passes. Schema reference: [xEdit FNV ACBS](https://tes5edit.github.io/fopdoc/FalloutNV/Records/Subrecords/ACBS.html). | Synthetic-only coverage; New Vegas-specific deviations, retail records, creature animation, and runtime actor behavior remain open. |
| `dev-v0.1.5-alpha3` working tree | FNV WEAP synthetic dispatch verifies selected DATA/DNAM/CRDT fields and multiple repeated WMI1 FormIDs. Schema: [xEdit FNV WEAP](https://tes5edit.github.io/fopdoc/FalloutNV/Records/WEAP.html). | Synthetic-only field coverage; retail validation and mod effects/runtime behavior remain open. |
| `dev-v0.1.5-alpha3` working tree | FNV ARMO shares the selected Fallout DATA/DNAM/BMDT field layouts in the synthetic FNV dispatch fixture; model/icon and common record links are retained. Schema: [xEdit FNV ARMO](https://tes5edit.github.io/fopdoc/FalloutNV/Records/ARMO.html). | Synthetic-only coverage; FNV ARMO extensions, retail validation, and equipment/rendering behavior remain open. |
| `dev-v0.1.5-alpha3` working tree | FNV BOOK uses the same xEdit-documented 10-byte DATA layout as FO3 and the synthetic FNV dispatch fixture verifies signed skill, value, weight, text, icons, script, and sounds. Schema: [xEdit FNV BOOK](https://tes5edit.github.io/fopdoc/FalloutNV/Records/BOOK.html). | Synthetic fields only; retail validation, book asset loading, and runtime presentation remain open. |
| `dev-v0.1.5-alpha2` working tree | Shared ESMReader fixture verifies New Vegas 24-byte record headers and group tails, including retained form-version and version-control bytes. | Synthetic layout coverage only; New Vegas retail plugin semantics and load-order behavior remain open. |
| `dev-v0.1.5-alpha2` working tree | Shared TES4 CELL parser has a New Vegas synthetic fixture for XCLC flags, XCLL fog power, region lists, water metadata, image-space/climate/encounter/acoustic/music references, and ownership. | Synthetic shared-layout coverage; New Vegas-specific deviations and retail records remain open. |
| `dev-v0.1.5-alpha2` working tree | Shared WRLD parser has a New Vegas synthetic fixture for parent flags, bounds, map/LOD water, defaults, image space, music, and resource paths. Schema reference: [xEdit FNV WRLD definition](https://tes5edit.github.io/fopdoc/FalloutNV/Records/WRLD.html). | Synthetic shared-layout coverage; New Vegas-specific deviations and retail records remain open. |
| `dev-v0.1.5-alpha2` working tree | Shared TES4 LAND decoder has synthetic coverage for signed 33×33 VHGT deltas, VNML/VCLR arrays, VTEX FormIDs, and BTXT/ATXT/VTXT layers. Schema reference: [xEdit FNV LAND definition](https://tes5edit.github.io/fopdoc/FalloutNV/Records/LAND.html). | Synthetic only; retail New Vegas terrain and coordinate association remain unaudited. |
