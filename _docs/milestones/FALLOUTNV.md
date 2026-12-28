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
- [x] Parse installed `FalloutNV.esm` CELL and LAND bodies through Keening's TES4-family parser: 30,497/30,497 CELL and 29,363/29,363 LAND records typed successfully. One retail LAND has a valid zlib/DEFLATE stream but an invalid Adler-32 trailer; Keening now retries raw DEFLATE only for FNV and verifies complete input consumption and exact declared output size.
- [x] Audit the installed master world/terrain indexes: 14/14 WRLD and 89/89 LTEX records typed successfully. This checks typed record counts, not terrain-world joins or rendered texture coverage.
- [x] Reuse the shared TES4 CELL environment resolver for New Vegas: CELL climate/water overrides with WRLD defaults, plus portable WTHR/CLMT palette, chance, sound, and timing data. The shared Godowind/GX path applies resolved palette colors to sky, fog, ambient, and sunlight; New Vegas's extra high-noon/midnight bands use fixed clock selections. Shared synthetic tests pass; precipitation, cloud animation, sound playback, retail FNV weather audits, and visual verification remain open.
- [x] Preserve Fallout: New Vegas WTHR's six NAM0 times (Sunrise, Day, Sunset, Night, High Noon, Midnight) and its additional high-noon/midnight image-space links. Synthetic six-time fixtures pass; installed FNV WTHR value auditing and six-band runtime interpolation remain open. Schema: [FNV WTHR](https://tes5edit.github.io/fopdoc/FalloutNV/Records/WTHR.html).

## Foundation

- [x] Add Fallout: New Vegas to the Godowind game selector and route the TES4-family world session to `GSDocMitchellHouse`, the installed master CELL EditorID for Doc Mitchell's house. Fake-runtime session coverage verifies the selected ID; installed scene and marker behavior are tracked below.
- [x] Build the installed `GSDocMitchellHouse` CELL and resolve its `XMarkerHeading` spawn from `FalloutNV.esm`: 423 placed references, 242 rendered objects, and 38 collision bodies in Godot 4.3 headless.
- [ ] Verify collision quality and player movement in the Doc Mitchell house, activate its exit door, and transition into the Goodsprings exterior using retail data.

## World generation

- [x] Schedule shared TES4-family exterior tile realization center-first across frames and preserve 1/2/4 distance LOD. Installed Godot 4.3 smoke built all 9 available tiles for worldspace 894758 around `0_0`; CELL/reference preparation and each tile's own scene build remain synchronous, and collision quality, traversal, and device performance checks remain open.
- [ ] Join the verified CELL/LAND records to worldspace coordinates and build the Goodsprings exterior and alternate worldspaces with terrain textures, water, collision, and transitions. Typed record counts alone do not verify scene output.

### Shared asset/container preflight (verified; not full game support)

- [x] Recognize TES4 BSA header version 104 and reject unsupported version 105 (`sunder_format_detection`); this is header detection, not full archive compatibility.
- [x] Detect BIKf/BIKb/BIKi and NetImmerse NIF signatures for asset routing (`sunder_format_detection`).
- [x] Convert every NIF entry in the installed `Fallout - Meshes.bsa` to glTF (14,881/14,881; zero parser/export failures). This covers the main mesh archive only; DLC archives, Havok collision, KF animation, materials, and in-engine scene output remain open.

- [ ] Reuse compatible FO3 infrastructure
- [ ] New Vegas record and flag differences
- [ ] Asset format differences
- [ ] Weapon and ammunition records
- [x] Decode selected AMMO DATA, DAT2 projectile/consumption fields, YNAM/ZNAM, SCRI, and RCIL links (`keening_fnv_dispatch`, synthetic fixture)
- [x] Decode selected CREA ACBS/DATA, combat links, factions, counted inventory, and spells (`keening_fnv_dispatch`, synthetic fixture)
- [x] Decode selected FNV WEAP DATA/DNAM/CRDT fields and repeated WMI1 modification links (`keening_fnv_dispatch`, synthetic fixture); full modification semantics remain open.
- [x] Decode selected FNV ARMO DATA, DNAM, BMDT, model/icon variants, and selected links (`keening_fnv_dispatch`, synthetic fixture); FNV-specific animation-sound links remain open.
- [x] Decode FNV BOOK DATA, text, icons, script, and pickup/drop sounds using the shared verified 10-byte layout (`keening_fnv_dispatch`, synthetic fixture).
- [x] Audit every installed New Vegas base/update/DLC BSA KF: Sunder parses 5,014/5,014 files and retains 5,059 clips, including 105,460 B-spline, 4,557 scalar, 2,375 boolean, 615 point-vector, 237 compressed B-spline scalar, and 447 compressed B-spline point-vector tracks. Of the transform splines, 2,629 have a missing basis reference recorded as incomplete; compressed spline missing references are tracked separately. Retail constant interpolation keys and multi-clip export are covered; tracks are not sampled into runtime playback, and skeleton binding/playback remain open. The retail `2hrunequip.kf` sample parses 51 compressed transform spline tracks and one scalar interpolator, and verifies both track types survive glTF extras export; curve evaluation and property realization are open. No proprietary animation data is committed.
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
| `dev-v0.1.6-alpha` working tree (2026-12-28) | Retail archive audit: New Vegas base, update, and DLC BSAs contain 5,014 KF files; Sunder parses all and retains 5,059 clips, including 237 compressed B-spline scalar tracks. The `2hrunequip.kf` sample parses 51 compressed transform spline tracks and one scalar track and verifies their glTF extras. | KF tracks are not yet sampled to runtime keys; spline evaluation, property realization, skeleton binding, playback, and in-game animation remain open. |
| `dev-v0.1.6-alpha` working tree | Sunder's retail mesh test converted all 14,881 NIF entries in the installed New Vegas `Fallout - Meshes.bsa` to glTF, with zero failures. | Complete for this archive only; DLC BSA NIF entries, Havok collision shapes, KF playback, material fidelity, and runtime world validation remain open. |
| `dev-v0.1.6-alpha` working tree | Godot 4.3 retail `FalloutNV.esm` used the incremental region path: 9/9 tiles in worldspace 894758 around `0_0`, and final region reconciliation succeeded. | Some sampled exterior cells had zero placed-reference colliders. This is one region only; worldspace coverage, collision quality, visual review, traversal, and frame timing remain open. |
| `dev-v0.1.6-alpha` working tree | TES4 XTEL smoke against installed `FalloutNV.esm` resolved destination metadata for 1 of 2 doors in `GSDocMitchellHouse`; the destination REFR FormID resolved through its parent CELL header to an indexed destination CELL. | Destination parsing/resolution only. Interactive door use, destination loading, and exterior streaming remain unverified. |
| `dev-v0.1.6-alpha` working tree | Godot 4.3's terrain-only path loaded 29,363 LAND records, 12 worldspaces, and 21 installed BSAs; worldspace 880700 grid `0_0` produced terrain mesh/collision nodes. | This terrain-only pass intentionally omits placed CELL references. The headless DummyRenderer reported a mesh error, so visual/material correctness is not verified. Full CELL-scoped placement and neighboring-grid streaming remain open. |
| `dev-v0.1.6-alpha` working tree | Updated Godot 4.3 installed-game terrain smoke builds worldspace 880700 grid `0_0`: 56 placed references, 44 rendered objects, and no placed-reference collision shapes; the tile root has 46 mesh instances and one LAND collision shape. | Confirms scoped CELL reference parsing and object realization for one grid. Optional malformed-record warnings and a headless DummyRenderer mesh-surface error persist. The lack of placed-reference colliders makes New Vegas collision coverage a direct follow-up. Region traversal, visual/material quality, and gameplay remain open. |
| `a17dc53` working tree | Godot 4.3 `load_terrain_region_world(880700, 0, 0, 1)` built 7 available tiles from the 3×3 candidate region: 142 placed references, 128 rendered objects, and 2 placed-reference colliders. Two candidate grids have no LAND. | Multi-tile construction verified for this region. Collider scarcity is unresolved; visual/material parity, collision quality, and player-driven transitions/unloading remain open. |
| `dev-v0.1.6-alpha` working tree | Godot 4.3 with installed New Vegas: `load_game_for_cell(FalloutNV.esm, GSDocMitchellHouse)` loaded 7,026 STATs and 320 DOOR records; `load_cell_into` built 423 references, 242 visuals, 38 colliders, and found `XMarkerHeading` at `(20.72828, 105.1429, -29.20877)`. | Confirms the correct CELL ID, asset resolution, scene construction, and marker discovery. It does not establish player movement/collision quality, door traversal, or Goodsprings exterior streaming. |
| `dev-v0.1.6-alpha` working tree | Focused installed-master audits: `vivec audit FalloutNV.esm --game fnv --type CELL` reports 30,497 raw/typed records; `--type LAND` reports 29,363 raw/typed records. A retail LAND with a bad Adler-32 checksum but complete DEFLATE payload is covered by `keening_fnv_dispatch`'s synthetic regression and now parses in the retail count audit. | CELL/LAND structure and parser recovery verified; field-by-field correctness, worldspace joins, terrain/material output, and interactive New Vegas exploration remain open. |
| `dev-v0.1.6-alpha` working tree | Focused `FalloutNV.esm` audits report 14/14 WRLD and 89/89 LTEX raw/typed records. | No full landscape texture linking, full exterior scene construction, or player exploration verified. |
| `dev-v0.1.6-alpha` working tree | Godot 4.3 installed-data prefetch resolved 128 assets and built 9/9 radius-1 terrain tiles around `0_0`, choosing main worldspace 894758 because it owns the greatest LAND coverage at that coordinate. This fixes the prior first-WRLD assumption, which selected a worldspace without terrain there. | One headless region and its assets only. Worldspace selection in overlapping coordinates, visual/material quality, player traversal/unloading, and collision quality remain open. |
| `dev-v0.1.5-alpha3` working tree | Shared TES4 parser decodes selected FNV AMMO fields, including FNV-only DAT2 projectile count/reference, weight, consumed-ammo reference/percentage, plus script and ammo-effect links. Synthetic FNV dispatch fixture passes. Schema: [xEdit FNV AMMO](https://tes5edit.github.io/fopdoc/FalloutNV/Records/AMMO.html). | Synthetic fixture only; retail FNV validation and complete weapon/ammunition behavior remain open. |
| `dev-v0.1.5-alpha3` working tree | FNV `CREA` uses the FO3-family creature ACBS/DATA layouts and parses selected creature links, factions, counted inventory, and spells. Synthetic family test passes. Schema reference: [xEdit FNV ACBS](https://tes5edit.github.io/fopdoc/FalloutNV/Records/Subrecords/ACBS.html). | Synthetic-only coverage; New Vegas-specific deviations, retail records, creature animation, and runtime actor behavior remain open. |
| `dev-v0.1.5-alpha3` working tree | FNV WEAP synthetic dispatch verifies selected DATA/DNAM/CRDT fields and multiple repeated WMI1 FormIDs. Schema: [xEdit FNV WEAP](https://tes5edit.github.io/fopdoc/FalloutNV/Records/WEAP.html). | Synthetic-only field coverage; retail validation and mod effects/runtime behavior remain open. |
| `dev-v0.1.5-alpha3` working tree | FNV ARMO shares the selected Fallout DATA/DNAM/BMDT field layouts in the synthetic FNV dispatch fixture; model/icon and common record links are retained. Schema: [xEdit FNV ARMO](https://tes5edit.github.io/fopdoc/FalloutNV/Records/ARMO.html). | Synthetic-only coverage; FNV ARMO extensions, retail validation, and equipment/rendering behavior remain open. |
| `dev-v0.1.5-alpha3` working tree | FNV BOOK uses the same xEdit-documented 10-byte DATA layout as FO3 and the synthetic FNV dispatch fixture verifies signed skill, value, weight, text, icons, script, and sounds. Schema: [xEdit FNV BOOK](https://tes5edit.github.io/fopdoc/FalloutNV/Records/BOOK.html). | Synthetic fields only; retail validation, book asset loading, and runtime presentation remain open. |
| `dev-v0.1.5-alpha2` working tree | Shared ESMReader fixture verifies New Vegas 24-byte record headers and group tails, including retained form-version and version-control bytes. | Synthetic layout coverage only; New Vegas retail plugin semantics and load-order behavior remain open. |
| `dev-v0.1.5-alpha2` working tree | Shared TES4 CELL parser has a New Vegas synthetic fixture for XCLC flags, XCLL fog power, region lists, water metadata, image-space/climate/encounter/acoustic/music references, and ownership. | Synthetic shared-layout coverage; New Vegas-specific deviations and retail records remain open. |
| `dev-v0.1.5-alpha2` working tree | Shared WRLD parser has a New Vegas synthetic fixture for parent flags, bounds, map/LOD water, defaults, image space, music, and resource paths. Schema reference: [xEdit FNV WRLD definition](https://tes5edit.github.io/fopdoc/FalloutNV/Records/WRLD.html). | Synthetic shared-layout coverage; New Vegas-specific deviations and retail records remain open. |
| `dev-v0.1.5-alpha2` working tree | Shared TES4 LAND decoder has synthetic coverage for signed 33×33 VHGT deltas, VNML/VCLR arrays, VTEX FormIDs, and BTXT/ATXT/VTXT layers. Schema reference: [xEdit FNV LAND definition](https://tes5edit.github.io/fopdoc/FalloutNV/Records/LAND.html). | Synthetic only; retail New Vegas terrain and coordinate association remain unaudited. |
