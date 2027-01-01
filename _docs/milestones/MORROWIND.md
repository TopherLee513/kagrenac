# MORROWIND

Unchecked items remain incomplete. Checked items have implementation evidence; limits and required real-install checks are stated inline or in the verification log.

When this Morrowind work needs shared world/data reconstruction, follow the
planned `dev-v0.1.5` ownership: Keening parses records, Sunder resolves and
decodes assets, Wraithguard core reconstructs portable content, the
Wraithguard-Godot adapter realizes Godot resources, and the GDExtension bridges
those results to Godowind. Godowind retains UI, input, and presentation. This
boundary is planned; current runtime responsibilities are being audited for
migration. See [architecture](../ARCHITECTURE.md) and
[`DEV_V0.1.5.md`](DEV_V0.1.5.md).

## Data and assets

- [x] Read TES3 ESM containers and parse the implemented record set into typed data; synthetic fixtures cover core records and layered CELL/reference overrides
- [ ] Complete TES3 record coverage and validate against the base game and representative mods
- [x] Apply selected plugin/master order in runtime and Wraithguard; later plugin layers override earlier data
- [x] Discover missing assets and report missing-model/conversion failures with explicit fallback behavior
- [ ] Add complete missing/duplicate-master and conflicting plugin/asset precedence diagnostics
- [x] Resolve loose Data Files assets and mounted BSA entries through Sunder; retain source path/archive provenance in the portable resolver
- [x] Index, stream, extract, and resolve the supported TES3 BSA format; editor media copy preserves relative paths and scopes expanded entries by archive name
- [ ] Audit unusual BSA variants, mixed-case and loose-vs-archive precedence, and large real-game archives
- [x] Decode supported Morrowind NIF scene data and export supported meshes to glTF
- [x] Parse supported KF animation data and provide conversion/export paths
- [ ] Complete NIF/KF block, animation, skinning, and real-install coverage
- [x] Decode DDS textures for supported runtime terrain/material paths and provide DDS-to-PNG conversion; copy icon, splash, and book-art paths
- [ ] Cover all game texture formats/material cases and validate Godot import and visual results
- [x] Resolve loose/BSA music and sound; provide runtime audio-node playback paths and BIK-to-OGV conversion when FFmpeg is available
- [x] Play TES3 sound records through a decoded-stream cache; alternate the explicit `FootBareLeft` / `FootBareRight` records for player footsteps; route animated door open/close sounds (live audible output remains to verify; equipment/material-specific footstep selection is not implemented)
- [ ] Verify audible playback and real-install BIK conversion on Android; a local Linux conversion of `mw_logo.bik` now succeeds, and interactive menu/intro playback still needs runtime verification

## World

- [x] Stream TES3 exterior LAND grids, build terrain meshes with collision, and assemble placed cell references
- [x] Parse selected TES3 plugin load orders on a native worker while Godot yields frames; apply parsed Keening data, initialize runtime indexes, and mount BSAs on the main thread. Installed GOTY smoke loaded three plugins (2,887 cells, 3,660 statics, three BSAs) over 1,178 Godot frames. Per-tile scene realization remains synchronous and can still stall for seconds.
- [x] Classify TES3 editor markers by purpose and keep marker visuals in Debug View; use `marker_arrow.nif` for placed door markers, synthesize a small sound marker dot, and resolve linked sound records to Godot audio nodes (real-install visual/audio verification remains open)
- [x] Resolve the new-game start dynamically from the loaded `CharGen` `PositionCell`; the installed Morrowind runtime smoke resolves `Imperial Prison Ship` at `(61, -135, 24)` with heading `340°`, then constructs that cell from retail assets with 262 references, 258 model-bearing references, and zero missing assets. Startup preserves the authored transform without a broad ground snap.
- [ ] Confirm the player visibly appears in the room in front of Jiub on desktop and Android. Audit every marker NIF/reference and debug transform against vanilla plugins and representative mods. Keep PrisonMarker for jail placement; resolve Divine/Almsivi Intervention destinations from their actual spell/script and world data rather than assuming they share it.
- [ ] Validate NIF collision-node conversion against grass, clutter, doors, collision markers, and actor bodies; ensure ordinary visual geometry never becomes collision implicitly
- [x] Decode TES3 PGRP integer game-space positions, per-point connection counts/flags, and PGRC indices; Wraithguard resolves them to a portable indexed graph and excludes deleted-coordinate sentinels from navigation edges (Morrowind.esm audit: 1,194 grids, 41,745 points, 109,873 resolved edges, one sentinel point, zero malformed grids)
- [ ] Convert portable TES3 path grids into Godot navigation data when NPC movement is implemented; preserve grid connectivity and avoid generating runtime navigation before actor AI is ready
- [x] Render an interior overhead minimap and orient it from the cell NorthMarker (Godot gameplay verification remains open)
- [x] Load interior cells and create supported static references through Godowind's runtime loader
- [ ] Verify baked/streamed terrain texture, material, collision parity, and adjacent seams on a real install
- [ ] Complete animated references, KF playback, and full NIF controller behavior
- [x] Parse and retain CELL water flags/heights for runtime and baked cell data
- [ ] Render water and verify placement/materials against Morrowind
- [ ] Add low-cost water material/shader with configurable quality and verify transparency, reflections, and mobile cost
- [ ] Cull water planes whose surface lies below the lowest terrain vertex for the corresponding terrain cell; validate shoreline and underwater edge cases
- [ ] Add distant terrain LOD meshes with density selected by distance and consistent height/texture seams
- [x] Parse region weather tables and expose them in cell snapshots and baked metadata
- [x] Decode each TES3 REGN `SNAM` sound identifier and chance byte, carry them through runtime and baked CELL metadata, and schedule selected regional ambience around the active player using resolved SOUN records. Godot 4.3 script/resource checks pass; actual sound audibility and Android/PC device playback remain unverified.
- [x] Select outdoor weather from TES3 REGN weather chances; provide basic fog, sunlight, rain, ash/blight, and snow effects (weather transitions, weather audio, and full visual parity remain open)
- [ ] Sky, moons and stars (partial: Morrowind.ini weather colors/timings, cloud texture/speed/coverage, and moon settings now feed the Godot sky controller; exact moon motion, stars, remaining INI controls, and in-game visual parity remain open)
- [x] Preserve CELL ambient, sun, and fog values; runtime clock drives a basic outdoor day/night cycle
- [x] Display in-game time, day, month, year, and current weather in the HUD; advance time while exploring on foot
- [ ] Verify complete directional lighting, time-of-day color, and sky parity
- [x] Place supported point lights with source range/color data
- [ ] Implement light flicker and VFX lighting behaviors
- [x] Apply current CELL fog metadata in runtime interior mood setup
- [ ] Verify fog density/color across interiors, exteriors, and weather
- [x] Generate collision for terrain and supported static scene geometry
- [x] Give rendered NPC and creature references basic interaction collision; Talk/Inspect currently emits an actor interaction signal
- [ ] Verify collision behavior for all NIF shapes, animated objects, and gameplay actors
- [x] Basic interior door activation, open/close animation, debug unlock, and destination-cell transitions
- [x] Interior DOOR activation opens/closes the placed door mesh and collision consistently (Godot 4.3 headless smoke check)
- [x] Door open/closed state and debug unlock survive a cell unload/reload (Godot 4.3 headless smoke check; runtime state is keyed by stable door lock/reference identity)
- [x] Destination doors transition immediately without local open/close animation or cached state; non-transitioning door activators animate and retain state across cell reloads (Godot smoke check)
- [x] Generate streamed, baked, and hybrid project modes; the CTest mode fixture checks their output layout
- [ ] Verify streamed/baked/hybrid resource and behavior parity with a real installation
- [x] Cache decoded NIF meshes and LAND textures; prefetch only uncached exterior NIF/body-part and LAND texture bytes on a worker before walking-region construction
- [ ] Construct/attach exterior scenes in bounded main-thread batches so walking does not hitch at cell boundaries; measure warm/cold frame times and memory before choosing the neighborhood cache size
- [ ] Move expensive scene decoding/realization into bounded asynchronous steps and measure frame-time/memory; Godot object creation currently stays on the main thread

## Characters

- [x] Portable NPC actor definitions and independent mutable runtime state in Wraithguard
- [x] Eight TES3 attributes represented by typed Wraithguard indices
- [x] All 27 TES3 skills represented by typed Wraithguard indices
- [x] Health, Magicka and Fatigue base/current values in portable actor state
- [x] Compute portable Morrowind encumbrance from item weights, Strength × 5 base capacity, and explicit Burden/Feather magnitudes; synthetic tests cover exact-capacity and overburden boundaries. Runtime actor-stat/effect wiring, movement blocking, and HUD display remain open.
- [x] Wraithguard resolves RACE, CLAS, BSGN, FACT and SKIL records for character consumers; player birthsign selection and gender remain open
- [x] Keening parses NPC_ and CREA record data; Wraithguard maps NPC records to portable actor definitions
- [x] Parse NPC_ `RNAM` race plus NPC-specific `BNAM` head and `KNAM` hair BODY links; compose race/gender skin with those head/hair overrides and armor/clothing slot meshes. Wraithguard accepts an explicit equipped-item list; when none is available, NPC inventory armor/clothing is only an ordered appearance heuristic because vanilla NPC_ inventory has no equipped bit. Installed Better Bodies.esp was inspected: 192 BODY overrides reuse race/gender NIFs across slots, so Wraithguard emits a shared model path once instead of stacking identical full-body instances. Runtime builds skinned BODY meshes and attaches supported KF clips; installed-game appearance, per-slot armor coverage, and animation checks remain open.
- [x] Keening parses TES3 AIDT combat/social values and AI_W/AI_T/AI_F/AI_E/AI_A package payloads for NPC_ and CREA records
- [x] Render placed creature MODL meshes and NPC race/gender BODY part assemblies when source assets resolve; ground-snap placed actors to upward-facing collision while excluding actor colliders and underside/ceiling hits (real-install Android/desktop visual check remains open)
- [ ] Complete NPC_/CREA gameplay spawning, AI, and runtime stats from race/class/game rules
- [ ] Complete NPC head/hair composition, skeletal rigs, and supported idle/locomotion playback; runtime skeleton/skin construction and text-keyed `xbase_anim.kf` clip attachment are implemented, while installed-game validation and locomotion selection remain open. Track in [TES3 NPC Rendering and Animation](TES3_NPC_RENDERING_ANIMATION.md)
- [ ] Verify NPC appearances and equipment presentation against a real install; player first-/third-person models and character creation remain separate work
- [ ] First-person player model
- [ ] Third-person player model
- [ ] Player skeleton, skinning, and equipment animation
- [x] Track player equipped weapons, armor, and clothing in session state; expose Equip/Unequip in the Inventory screen, reject non-equipment items and unowned IDs, and replace conflicting armor/clothing body slots. Rendering this state on the player model and save persistence remain open.
- [ ] Character creation
- [x] Character creation catalog/profile foundation: select playable race, class, birthsign, and gender state from parsed records and apply the profile to the player (interactive selection UI, class/birthsign rules, and derived stats remain open)

## Dialogue and quests

- [x] Expose TES3 QUST definitions through Wraithguard's portable quest view,
  keeping journal INFO IDs, authored stages, and TES3 family identity. Shared
  progress state is separate; live objective presentation and Save/Load
  integration remain open.
- [x] Show authored TES3 journal text in the order Journal commands were
  recorded, restoring that order with the quest-state snapshot and rebuilding
  it for older snapshots. The Journal opens from `J` or the touch HUD; retail
  quest UI verification remains open. Version-2 `.kwsave` carries the quest
  state snapshot; a Godot 4.3 GDExtension smoke test confirms its native
  read/write round trip, while loading a save through the in-game UI remains
  unverified.

### Manual quest trace: Seyda Neen opening quests

- **Fargoth's Ring:** `Fargoth` Greeting INFO starts `MS_FargothRing` at stage 10 and presents two `Choice` branches. The yes branch is eligible only when the player has `ring_keley`; its INFO result advances the journal to 100, gives the ring to the dialogue speaker, removes it from the player, and changes Fargoth/Arrille disposition. The traced data confirms that dialogue result commands need speaker identity, now passed into MWScript dispatch. MWScript now returns choice labels/values and re-evaluates INFO using the selected Choice value; the retail branch still needs in-game verification.
- **Fargoth's Hiding Place:** Hrisskar's `MS_Lookout` offer sets stage 10 and presents accept/decline choices; decline sets stage 30 and acceptance sets stage 20. The accepted flow depends on Fargoth's night route and a lighthouse lookout trigger before the player can follow his path to the hollow treestump. The return dialogue checks quest stage and the 300-gold stash; its success removes the 300, gives Hrisskar 100, journals stage 100, adds the remaining 200 to the player, clears Fargoth's forced sneak, and resumes his wander package. The data trace surfaced missing `Choice`, lighthouse trigger, and sequential AI route behavior. This quest is not playable end to end yet.
- **Tax Collector (`MV_DeadTaxman`):** the body carries the Seyda Neen tax record and 200 gold. Socucius first gates the report on the evidence record, then asks whether the player found, spent, or never found the taxes. Choice values 1/2/3 select the matching INFO; branch scripts move journal stages through 20, 30/40/45, 46, and 48, with gold routed between the player and Socucius. Town dialogue reveals the Foryn/Thavere leads at stages 50/60. Foryn's stage-70 confession has choice values 5/6: spare him and receive Processus' ring at stage 80, or set Foryn hostile at stage 85. Returning the ring to Thavere removes it from the player, gives it to her, grants two Restore Health potions, and journals stage 90; Socucius then closes at stage 100 and pays the 500-gold reward. This trace exercises quest stage gates, evidence and money item counts, ordered Choice conditions, actor-targeted inventory commands, faction/reputation dialogue, `SetFight`, `Goodbye`, and journal-linked branches. `Goodbye` closes the conversation, `ModDisposition` updates the speaker and response filtering, and `SetFight` retains the actor's fight value. Combat behavior, full faction/reputation handling, and end-to-end quest validation remain open.
- **Fighters Guild (`FG_RatHunt`):** Eydis assigns stage 10; Drarayne's stage-50 dialogue returns her key after removing it from her inventory and adding it to the player's. The completion INFO requires stage 30 and three dead `rat_cave_fgrh` creatures, pays 100 gold, adds five Fighters Guild reputation, and raises Drarayne's disposition by 20. Reporting back advances the branch through 105/110. This quest couples cell object state, creature counts, key ownership, NPC-to-player transfers, faction reputation, and journal stage sequencing.
- **Mages Guild (`MG_Potion`):** Edwinna's request is an item handoff with Choice branches; the later stage-100 result removes the Detect Creatures potion from the player and gives it to the speaker, then grants a Chameleon item, five Mages Guild reputation, and ten disposition. Skink's stage-50 result returns the potion to the player and applies a disposition change. The traced path exposes item ownership direction and reputation updates as essential state, not presentation-only effects.
- **Thieves Guild (`TG_CookbookAlchemy`):** Big Helende's stage-10 offer marks Wolverine Hall and runs `crate_01_anis seloth->AddItem` to place the recipe in Anis's crate. Tusamircil's stage-30 dialogue asks for the book through Choice; the stage-50 result removes it from the player and gives it to the NPC. Returning to Big Helende advances to 100 and awards 500 gold, five Thieves Guild reputation, and ten disposition. If Tusamircil is dead, a separate stage-110 branch removes five reputation and ten disposition. This path depends on addressed-reference inventory mutation, item gating, NPC life state, and faction penalties/rewards.
- **Fighters Guild (`FG_SilenceTaxGirl`):** Lorbumol's stage-10 contract pays 500 septims for killing Adraria Vandacia in the Seyda Neen Census and Excise building. If she is killed, Lorbumol's eligible completion INFO advances to stage 100, adds ten Fighters Guild reputation, raises his disposition by 20, and gives the player 500 septims. Persius Mercius's alternate report records stage 50 and warns that sparing her likely ends Lorbumol's future orders. A separate INFO gated on Adraria's dead state says she committed no crime and applies a -10 disposition change. This quest depends on NPC death state, the journal-index condition, faction reputation, actor disposition, and reward inventory effects; Godowind combat and the subsequent in-game validation remain open.
- **Mages Guild (`MG_WiseWoman`):** Skink begins at stage 10 by asking the player to find an Ashlander Wise Woman willing to meet. The Urshilaku and Zainab refusals record stages 25 and 26; the Ahemmusa route goes through Sonummu (stage 27), Kaushad (28), then Sinnammu's stage-30 decision to send Minabibi to Favel Tomb. Minabibi's stage-40 task is to put Kanit Ashurnisammis's spirit to rest; the dead-ancestor branch reaches stage 70 and returns the player to Sinnammu. Her Choice asks who pacified the spirit; either answer advances to 80 and moves Minabibi to Wolverine Hall, while the player receives +20 disposition for doing the task or Minabibi receives the -10 adjustment when credited. Minabibi later gives the Ancestor's Ring at stage 110. Reporting back to Skink completes at stage 100 with +5 Mages Guild reputation, +10 disposition, and +2 player reputation. This trace exposes missing spirit combat/death-state handling and `PositionCell`; MWScript now supports the separate `ModReputation` player action used by the final INFO result, but the NPC relocation and full quest remain unvalidated in-game.
- **Runtime architecture:** MWScript journal stages and entries use the game-neutral `KagrenacQuestStateStore`, which also models objectives, quest variables, and lifecycle status for future TES4-family adapters. The TES3 runtime exports snapshot version 3 and can restore prior version 1/2 shapes; `.kwsave` carries that TES3 snapshot and basic player state, with native read/write and portable quest-state smoke checks passing. Loading through gameplay UI remains to verify. TES4-family quest execution is not wired to this store yet. `ModReputation` and `SetReputation` update the shared player reputation field; `ModPCFacRep` and `GetPCFacRep` MWScript actions use the separate TES3 faction reputation state. Membership, rank, and expulsion persist in faction state; player rank filters can address multiple factions and the six faction commands produce MWScript actions. The loaded FACT catalog bounds membership and rank changes and validates restored ranks. Promotion eligibility checks the next rank's two favored attributes, faction-skill thresholds, and faction reputation; INFO SCVR function `02` returns the vanilla Rank Requirement result (0–3) from those checks. Dialogue context now supplies player reputation, level, health/magicka/fatigue, attributes, skills, gender, speaker level/reputation/gender, faction membership/expulsion/rank difference, same-gender/race checks, and Choice. Explicit MWScript rank commands remain available to quest scripts. Other exact function mappings, command edge semantics, UI integration, and retail quest validation remain open. The raw Morrowind INFO export contains 620 distinct journal IDs, including 33 `MG_`, 32 `FG_`, and 30 `TG_`; these are coverage indexes, not completion claims.
- **Trace status:** representative record-level traces exercise shared quest, dialogue, item, journal, and script behavior; exhaustive quest-by-quest documentation is not a goal. Continue using representative quests to validate the universal runtime and add TES3-specific semantics where needed; DLC and plugin-specific quests remain separate coverage.

- [x] Keening parses TES3 DIAL/INFO and journal/quest records, resolves INFO ordering under DIAL topics, retains embedded result-script text, and decodes INFO `SCVR` conditions with paired `INTV`/`FLTV` values while preserving raw descriptors through JSON
- [x] Preserve unmodeled QUST/SCPT subrecords, analyze MWScript quest references (`Journal`, `SetJournalIndex`, and `GetJournalIndex`), resolve scripts that address each QUST, retain runtime journal indices, and support basic `GetJournalIndex` comparisons. Synthetic resolver/interpreter coverage passes; full condition evaluation and ESS journal restoration remain open.
- [x] Execute MWScript `while` blocks, precedence-aware arithmetic in `Set` expressions and comparisons (parentheses, unary signs, multiply/divide, add/subtract), and `Mod`/`Inc`/`Dec` local commands. Conditions can use supported `GetItemCount`, `Player->GetItemCount`, and `GetJournalIndex` values. A 1,024-iteration ceiling prevents runaway loops. Focused synthetic tests pass; engine-function evaluation and broad command/opcode semantics remain incomplete.
- [x] Resolve scripts for placed TES3 references by preferring reference-level `SCRI`, then falling back to the base object record `SCRI` across statics, containers, doors, activators, lights, items, NPCs, creatures, and spells. Report whether the referenced `SCPT` record exists. Synthetic precedence, case-insensitive lookup, missing-link, and unscripted-object coverage passes; runtime event dispatch is still separate.
- [x] Evaluate free and `Player->GetItemCount` MWScript conditions against the live player inventory so item-gated branches can run; a per-execution inventory view also observes earlier player AddItem/RemoveItem commands in the same script. Focused synthetic coverage passes. Other engine query functions and event sequencing remain open.
- [x] Validate the installed `Morrowind.esm` ring-gated CharGen MWScript through Keening and Wraithguard: the filtered parser found 632 SCPT records (620 source scripts parse), and the ring script emits no actions without its item, then emits its two supported actions with the item and `OnPCAdd` event supplied. No game script source was copied into the repository.
- [x] Preserve script-local variables separately from mutable game globals: `set` updates declared SCPT locals or the matching GMST/global value, and the Godot runtime returns global changes for later event dispatch. Focused tests cover repeated execution and persisted global values; numeric typing/coercion and the complete MWScript variable model remain open.
- [x] Expose NPC dialogue response candidates filtered by parsed actor, race, class, faction, cell, player-faction, speaker/player rank, speaker gender, minimum disposition, and supported INFO `SCVR` conditions when Wraithguard receives the required live state. SCVR supports global, speaker-local, function-result, journal, item-count, dead-count and negative identity/local conditions with all six comparison operators. Missing required values or unknown types fail closed; Godowind supplies Rank Requirement (`02`), speaker reputation/level (`03`/`58`), player reputation/level/resources/attributes/skills/gender, faction expulsion/membership/rank difference, same-gender/race, and Choice (`47`) values from current runtime state. Synthetic coverage passes; other function mappings, INFO result-script execution, and live conversation UI remain open. Condition type behavior cross-check: [TES3CS dialogue-variable docs](https://tes3cs.pages.dev/actors/dialogue/dialogue-variables).
- [x] Decode TES3 INFO speaker and player filters from ONAM/RNAM/CNAM/FNAM/ANAM/DNAM, keep INFO record flags distinct from DATA, and decode the full 12-byte DATA payload; preserve the typed fields in Keening JSON
- [x] Wraithguard exposes a portable TES3 dialogue catalog for topic lookup and ordered response access
- [x] Wraithguard exposes a first-eligible-INFO lookup that uses the DIAL response order; synthetic tests cover multiple matches and no-match results. Retail topic parity and runtime conversation behavior remain open.
- [x] Preserve the TES3 distinction between INFO `INAM` (unique response ID) and its parent Journal/Dialogue `DIAL.NAME` topic; build ordered topic-to-INFO references and keep journal INFO IDs separate from their parent journal topic. Synthetic ESM coverage verifies both paths, QUST journal linking and JSON ID round-tripping. Installed `Morrowind.esm` resolves 28 INFOs under `Greeting 0`; the Godot adapter returned the expected filtered response when given its speaker ID.
- [x] Audit parsed INFO `SCVR` conditions in installed Morrowind.esm, Tribunal.esm, and Bloodmoon.esm: 36,656 conditions decode with correct four-byte `INTV`/`FLTV` pairing, and all 29,811 INFO records round-trip through Keening JSON without malformed values; the Keening target compiles
- [x] Audit decoded INFO filter fields and typed DATA round-trips across installed Morrowind.esm (21,204 INFO), Tribunal.esm (4,500), and Bloodmoon.esm (4,107); no malformed records or condition descriptors
- [ ] Verify dialogue condition selection against representative in-game topics and mod plugins
- [ ] Supply live actor/player/global/quest values to dialogue selection and verify first-match response ordering against retail topics and mod plugins
- [ ] Execute INFO result scripts and connect dialogue to the MWScript runtime; NPC activation dispatches the selected Greeting INFO result script, and the signal-driven dialogue controller dispatches selected topic INFO results with dialogue speaker identity. `AddTopic` state feeds eligible learned topics, and `Choice` buttons feed their selected values back into INFO `SCVR` selection. Complete first-match dialogue behavior and retail quest validation remain open.
- [ ] Build the full runtime conversation, persuasion, journal, and quest UI/behavior. Current in-progress slice: NPC activation searches Greeting 0–9 in order for the first filtered text/voice and dispatches that response's supported result script, while AIDT Hello range (scaled by `iGreetDistanceMultiplier`) can trigger authored local voice. Godot startup and changed-script parse checks pass; retail voice-path and quest-result execution remain unverified. Topic menus, persuasion, and complete live filter context remain open.

## Cell area triggers

- [ ] Identify the TES3 representation used by placed invisible trigger volumes (including the Seyda Neen lighthouse ring trigger) from local CELL/ACTI/STAT references and scripts; preserve trigger identity, bounds, attached script, plugin provenance, and activation semantics. Local Morrowind.esm inspection confirmed `CharGenCollision - extra` is an ACTI using `EditorMarker_box_01.NIF` with `CharGenDisable`, and that these references appear in Seyda Neen. `lookoutScript` separately polls journal/time/distance to move Fargoth and handles the ring transfer at `MS_FargothRing == 100`; `treestumpScript` advances `MS_Lookout` on activation. The lighthouse-specific reference/script is still being identified.
- [ ] Build enter/exit events from authored trigger bounds, filter player entry, and prevent repeated firing while the player remains inside. Prototype enter dispatch now covers script-bearing collision-marker and trigger-named references; exact retail bounds, idempotence, and attached MWScript timing still need verification.
- [ ] Dispatch the supported MWScript event at the correct entry/exit timing and verify the Fargoth ring path from barrel item OnPCAdd through lighthouse trigger and door script.
- [x] Trace the opening ring barrel against installed Morrowind.esm: placed `chargen barrel fatigue` is a CONT with `ring_keley` and two `random_pos` items, and its `CharGenFatigueBarrel` script is a proximity tick (outside menu mode, once `GetDistance Player < 400`) that enables map/jump/fighting/magic and shows a message. `CharGen_ring_keley` separately handles the ring's `OnPCAdd` tutorial; `CharGenDoorEnterCaptain` gates the captain door on the player's ring count. TES3 uses 69.99 units per meter, so the barrel's 400-unit radius is about 5.72 m. Godowind now ticks loaded script-bearing references at 4 Hz, supplies `GetDistance Player` in TES3 units and `GetSecondsPassed`, preserves locals per placed reference, and emits the barrel's four capability-enable actions. Runtime capability policy and the full Fargoth AI route remain open.
- [x] Trace the installed Fargoth quest scripts: `lookoutScript` waits for `MS_Lookout` 20, nighttime (22:00–04:00), and a 512-unit player range, then moves Fargoth through tree, wall, shore, stump, pond, and town waypoints. At the stump it adds 300 gold and a journeyman pick, sets `fargothwalk` to 2, and transfers `ring_keley` from Fargoth into `flora_treestump_unique` only when `MS_FargothRing` is 100. `treestumpScript` advances `MS_Lookout` to 40 when activated after that route. This route is traced against installed Morrowind.esm; full quest behavior is still open.
- [ ] Execute Fargoth route AI and inventory commands: Wraithguard recognizes `AiTravel`, `AiWander`, `ForceSneak`, `ClearForceSneak`, and receiver-aware `GetAiPackageDone`; Godowind dispatches started scripts, moves actor roots between TES3 waypoints, and applies `AddItem`/`RemoveItem`/`GetItemCount` to existing per-reference inventory state. The route is not yet started through the implemented dialogue flow, and travel currently has no pathfinding or animation-driven locomotion. Runtime behavior remains to be checked in-game.
- [x] Keep the HUD interaction ray independent from NIF physical collision for solid scripted scenery and containers. Use a render-bounds interaction Area3D while preserving the original movement collider, so offset NIF collision meshes cannot shift activation prompts; retail treestump aiming verification remains pending.
- [ ] Audit new-game and intro script timing so each CharGen screen appears at its authored story event; current coordinator starts after the intro video but still runs the full sequence together.

## Inventory

- [x] Keening parses CONT definitions and NPC/CREA inventory fields
- [x] Preserve negative TES3 CONT `NPCO` counts as a positive stack count plus a `restocking` semantic flag, including in Keening JSON exports; a synthetic TES3 parser test covers the signed count. Runtime restocking remains open.
- [x] Spawn/query placed TES3 container references as mutable per-reference runtime inventories seeded from the resolved reference/base inventory; runtime smoke is still needed against retail containers
- [ ] NPC and creature inventory screens and actor-specific transfer rules
- [x] Wraithguard item-definition catalog and mutable inventory stack model; Godowind runtime exposes player inventory and item metadata
- [x] Wraithguard stack splitting and merging; Godowind can take a full selected container stack into the player inventory
- [x] Atomic, capacity-checked Wraithguard transfer; Godowind provides runtime container-to-player transfer (no save persistence yet)
- [ ] Equipment slots
- [ ] Ownership and crime behavior; ownership metadata drives red labels and blocks transfers from owned containers/stacks until theft rules are implemented
- [ ] Condition and charges
- [ ] Pickup and dropping
- [ ] Capacity and encumbrance
- [ ] Leveled inventories
- [ ] Merchant trading
- [ ] Persistent containers

## Saves

- [x] Keening identifies `.ess`, `.omwsave`, and `.kwsave` containers without treating them as plugins
- [x] Wraithguard defines a save overlay and stable append of missing save-required plugins after the selected plugin order
- [x] Define versioned Godowind `.kwsave` JSON for clock/date/weather, player transform/cell, plugin requirements, and door states; version 2 adds interior/grid location and portable quest/script plus basic player state, and the reader retains version-1 compatibility
- [x] Read OpenMW save header metadata: player/class/level, cell, in-game date, playtime, current/maximum health, dependencies, description, and JPEG thumbnail bytes (synthetic format fixture; real-save validation remains open)
- [x] Best-effort vanilla `.ess` metadata extraction for character name, current cell, and header dependencies (synthetic format fixture; real-save validation remains open)
- [x] Parse vanilla `.ess` player `NPC_`/`REFR`/`ACDT` state and launch into the saved cell/grid and transform. Outdoor save restoration now uses the same center-first, per-frame terrain loading path as exterior transitions; inventory restore, save writing, and end-to-end real-save validation remain open.
- [x] Show save metadata in the launcher through the shared Save Info panel, with an OpenMW thumbnail preview
- [ ] Verify supported fields and thumbnail decoding against real `.ess` and `.omwsave` files; extend vanilla `.ess` stats where the format permits reliable decoding
- [ ] Apply ESS/OMW save deltas over Keening plugin data and test against real saves
- [ ] Verify Godowind save selection, runtime restore, and save writing end to end; extend overlay for actor/reference deltas, inventories, equipment, and other modified world state

## Player and UI

- [x] First-person keyboard movement, sprint/sneak/jump, mouse look, and interaction input
- [ ] Rebindable input actions, configurable deadzones, and robust focus/modal handling
- [x] Gamepad movement/look, button actions, and fixed radial deadzone handling (configurable deadzones and hardware verification remain open)
- [x] Android touch input groundwork: virtual move stick, drag-look, Jump, Use, and Pause controls (host smoke and Android APK export verified; touch ergonomics/device rendering remain unverified)
- [ ] First/third-person camera
- [x] HUD and interaction prompts for current target types; touch/desktop sneak toggle and state badge added. Hidden/seen awareness still needs NPC perception and line-of-sight logic.
- [x] Pause menu with Escape/controller Start, Resume, New Game, Save, Load, Main Menu, Launcher, Options, Debug, and Quit actions; Save/Load writing and restoration remain unimplemented
- [x] Debug panel exposes runtime status and latest error; F3 marker toggle and debug `U` unlock remain available
- [x] PlayerScreen displays available attribute and skill dictionaries plus known character name/race/class/birthsign fields (calculated game-rule values remain open)
- [x] TES3 item records expose inventory ITEX icons and world MODL separately. Armor/clothing preserve gendered BNAM/CNAM equipment body-part meshes; the Inventory UI loads each item's icon through loose/BSA asset lookup. Wraithguard inventory supports stacks, weight, atomic transfers, and capacity checks; Godowind exposes in-memory player and per-reference container inventories, UI take-stack action, and basic AddItem/RemoveItem script actions. Picking up a placed item removes its world node and records the reference as removed for the loaded session. Dropping inventory items back into the world, persistence across save/load, and reliable respawn after cell unload remain open. Ownership transfers are blocked pending crime rules; ESS inventory restoration, persistent saves, NPC/creature inventory UI, and actual equipment selection/rendering remain open.
- [x] Resolve NPC and player base body-part records by effective race, gender, and part slot; assembled BODY records take precedence over the NPC's generic MODL, latest BODY records override earlier records by slot, and repeated model paths are instantiated once for full-body replacers. Fallback actor capsule sizing now uses decoded body-part mesh bounds; skinning, equipment-driven submesh swaps, and retail collision/animation validation remain open
- [ ] Diseases, buffs and debuffs
- [ ] Two-inventory transfer screen
- [ ] Ten-slot Quick-Select menu for inventory items and spells, opened only after the inventory/equipment workflow is stable; support ready-to-equip and ready-to-consume assignment/actions.
- [x] TES3 exterior and interior minimaps render the loaded game world through a top-down camera and show player heading; exterior view is now zoomed to 180 m and interior to 16 m. Visual verification on the user's install remains open.
- [ ] Local map
- [x] TES3 exterior world map as an independent screen, populated from parsed CELL map colors/grid and door destinations; includes touch minimap access, Close control, explored-cell fog, and an optional paper-map scan with zoom, pan, and a cell grid. Godowind downloads the 300 dpi scan into `user://data_files/tes3/Morrowind-300.jpg` when that file is missing. Android device verification and real-install map coverage remain pending.
- [ ] Journal and dialogue UI

## Gameplay

- [ ] Melee and ranged combat
- [ ] Hit chance, damage and armor rules
- [ ] Blocking and fatigue
- [ ] Magic and effects
- [ ] Detect-item effects (Find Key, Find Enchantment) and minimap reveal markers
- [ ] Resolve Divine and Almsivi Intervention destinations and their correct marker/world data
- [ ] Enchanting
- [ ] Alchemy
- [ ] Diseases and cures
- [ ] Leveling and skill progression
- [ ] Stealth and crime
- [ ] NPC AI and pathgrids
- [ ] Dialogue and persuasion
- [ ] Factions and reputation (reputation actions, saved player membership/rank/expulsion, loaded FACT rank caps, attribute/skill/reputation promotion eligibility, and SCVR Rank Requirement (`02`) evaluation exist. Promotion checks are not yet connected to a promotion UI; faction services, complete faction-aware Save/Load, other dialogue function mappings, and in-game validation remain open)
- [ ] Merchant and travel services
- [ ] TES3 scripts and opcode coverage beyond the documented basic command/condition subset; only supported commands execute, and general object event dispatch remains pending
- [ ] Quests and journal
- [x] Show lock levels for locked doors and containers in interaction UI (`cell_manager.gd` supplies `lock_level`; `inspection_hud.gd` displays it for locked targets)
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
| Working tree | Godowind C++ target and staging completed; Godot 4.3 `--check-only` for `kagrenac_main.gd` passed; headless launcher started with `Godowind: Initialized`; `git diff --check` passed. | Selected Greeting INFO records now pass their result script into the MWScript bridge. Topic selection, `Choice`/`AddTopic`, and a live NPC response with an actual result script were not exercised. |
| Working tree | Godowind C++ target and `godowind_project` staging completed; Godot 4.3 `--check-only` passed for `mwscript_runtime.gd`, `actor_ai_runtime.gd`, and `kagrenac_main.gd`; headless launcher started with `Godowind: Initialized`; `git diff --check` passed. | Script item commands now address loaded actor/reference inventories and update loot-target metadata. No live retail quest execution or loot interaction was run; dialogue start wiring, NPC pathfinding/animation, and save persistence remain unverified. |
| Working tree | `cmake --build _build/linux-x86_64/godot-desktop --target godowind -j1` succeeded; Godot 4.3 `--check-only` passed for `mwscript_runtime.gd`, `actor_ai_runtime.gd`, and `kagrenac_main.gd`; headless launcher scene started with `Godowind: Initialized`; `git diff --check` passed. | Interpreter and Godowind actor-AI command plumbing compile and parse. Quest start from dialogue, stump/Fargoth inventory targets, pathfinding, actor animations, and in-game Fargoth route verification remain open. The editor import path crashed after Godot debugger socket errors; headless launcher and per-script checks passed. |
| `dev-v0.1.6-alpha` retail-data audit | Filtered installed `Morrowind.esm` scan decoded 632 SCPT records; 620 source scripts parsed. The ring-gated CharGen script emitted zero actions without the item and two supported actions with item state and `OnPCAdd` supplied. | Confirms this one vanilla item-gated branch in Wraithguard; exact world event dispatch, player UI actions, other scripts, and full interpreter coverage remain open. Script text and game data were not added to Git. |
| `303e22e` | Desktop Godowind and TES3 Wraithguard targets built; CTest 37/37; headless Godot 4.3 runtime loaded installed `Morrowind.esm`; Keening audit resolved 28 `Greeting 0` responses with unique INFO IDs and parent topic IDs; adapter smoke returned 1 response for matching `agronian guy` context. | Confirms record association and one real topic/filter path. Live speaker/player/global state wiring, first-match parity in an interactive conversation, result-script dispatch, Android and mod-plugin behavior remain open. |
| `dev-v0.1.6-alpha` working tree | Desktop Godowind target built; CTest 37/37; Godot 4.3 `--check-only` passed; installed GOTY async load smoke advanced 1,178 frames and loaded 2,887 cells, 3,660 statics, and three BSAs. | Plugin parsing no longer monopolizes the Godot main thread. Cache lookup, archive mounting, index/catalog installation, and per-tile scene construction remain on the main thread; exterior tiles can still stall during mesh and node creation. Android and on-device gameplay were not tested. |
| `dev-v0.1.6-alpha` working tree | Godot 4.3 with the installed GOTY load order built exterior LAND grid `0_-9`: 13 terrain texture layers resolved with no missing texture assets; the tile/cell tree contained 203 mesh instances and 127 collision shapes. The attached CELL had 174 references, 168 with model paths, and 194 BSA asset hits. | One exterior tile only; three leveled-list references (`ex_ascadianisles_lev+0`, `ex_bittercoast_lev+2`, `ex_shore_cliffracer_lev+2`) have unresolved meshes. Adjacent-grid seams, full-grid streaming, and interactive Android validation remain open. |
| `dev-v0.1.6-alpha` working tree | Godot 4.3 headless with the installed `Morrowind.esm`, `Tribunal.esm`, and `Bloodmoon.esm`: Keening loaded 2,887 CELLs and 3,660 statics, mounted three BSAs, resolved `CharGen` to `Imperial Prison Ship` at `(61, -135, 24, 340°)`, and constructed 262 references (258 with model paths) with zero missing assets. | Confirms the script-derived start and native CELL realization against retail data. A headless node tree cannot prove that the player visually appears in front of Jiub or that the spawn feels correct; desktop/Android visual checks remain open. |
| Working tree | Synthetic fixtures verify signed integer PGRP coordinates, point flags/count bytes, PGRC adjacency, malformed indices, short streams, and deleted-coordinate sentinels. Installed `Morrowind.esm`: 1,194 grids, 41,745 points, 109,873 resolved edges, one deleted-coordinate sentinel, and zero malformed graphs. | Portable graph reconstruction is verified for the base master; Godot NavigationServer integration, traversal behavior, and representative mod overrides remain open. |
| `5190c9f` | Godot 4.3 headless `addons/godowind/tests/door_activator_smoke.gd`; `cmake --build --preset godot-desktop --parallel 2`; `ctest --preset godot-desktop` (12/12) | Door state is restored when the same cell is loaded again. This is in-memory runtime persistence only; save/load serialization and visual verification against a real Morrowind install remain open. |
| `122db57`, `188ac24` | `cmake --build --preset godot-desktop --parallel 2`; `ctest --preset godot-desktop` (13/13); `cmake --build --preset cli-desktop --parallel 2`; `ctest --preset cli-desktop` (11/11) | Added Wraithguard NPC record conversion, independent instance state, and latest-wins RACE/CLAS/FACT/BSGN/SKIL lookup. Godowind NPC spawning, player birthsign/gender, calculated stats, encumbrance, and models remain open. |
| `ui/optimization-pass` (`37c45be`) | Godot headless UI smoke checks covered the separate map screen, ESM-backed map data/door POIs, close action, touch minimap access, and mutually exclusive Inventory/Player screens; `git diff --check` passed. | UI reads TES3 plugin data through Godowind's native query and uses Godot/Sunder-backed resources already available to the runtime. Real-game map coverage, paper-map asset supply, and Android device usability remain to verify; Inventory and Player pages are UI scaffolding pending their data systems. |
| `286ea44` (`dev`) | `cmake --build --preset godot-desktop --parallel 2`; `ctest --preset godot-desktop` (13/13); `git diff --check` | Output layout and pipeline assertions pass. Godot CLI was unavailable for this checkpoint, so editor/door smoke checks were not rerun; Godot resource import and real-game parity remain open. |
| `6fca08a`, `6695006` | `cmake --build --preset godot-desktop --target godowind --parallel 4`; `ctest --preset godot-desktop` (14/14); Godot 4.3 script checks and two-frame headless project startup | Added cached sound-record playback, footsteps, local animated-door sounds, pause/menu controls and safe quit. Headless checks do not establish audible output, controller hardware behavior, or save/load support. |
| `feature/tes3-world-streaming` | `cmake --build --preset godot-desktop --parallel 2`; `ctest --preset godot-desktop` (14/14); Godot 4.3 headless editor dock/media smoke; `git diff --check` | Exterior prefetch now avoids already decoded NIF meshes/LAND textures and supplies uncached terrain texture bytes to the loader. Full asynchronous scene construction, boundary scheduling, memory profiling and Android device performance remain open. |
| `feature/runtime-user-data-bakes` (`ca8de84`) | Implemented vanilla ESS player state/location parsing and launcher load-at-location, a data-backed character profile foundation, purpose-classified editor marker assets, interior NorthMarker minimap orientation, gamepad input, and Player screen stat rendering. `git diff --check` passed; no Godot runtime or real-save test was run for this checkpoint. | Character creation is a foundation, not a finished selection flow; ESS inventory restore/save writing, actual equipment state, interior map gameplay validation, controller hardware, and calculated character rules remain open. |
| Working tree | Three installed vanilla Morrowind saves were read through Keening; name, current CELL, transforms, and ordered master lists (3, 4, and 20 plugins) were returned. Synthetic coverage includes TES3 MAST extraction, Wraithguard inventory transfers, and player body-part resolution. The full CLI build and 34/34 CTests pass. The Linux Godowind native target links successfully; Godot 4.3 smoke tests pass for TES4 startup, actor grounding, weather INI, UI, and world environment. `git diff --check` passes. | ESS remains a partial reader: saved inventory/reference deltas are not restored. Vanilla intro uses the `CharGen` script's `PositionCell`; the installed script specifies `61,-135,24,340` in `Imperial Prison Ship`. Startup now preserves that authored position instead of applying a short raycast that could select a stair/floor collider. Verify actual placement in the room in front of Jiub on desktop and Android. Divine/Almsivi Intervention destination resolution and physical Android layout/spawn still need device/game verification. Godot editor import could not complete in this headless environment: Godot 4.3 failed when the sandbox denied user settings/log writes and socket binding. |
