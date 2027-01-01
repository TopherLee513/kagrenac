# Changelog

This changelog records user-facing changes and completed project milestones. Earlier
history is reconstructed from the repository's Git history and milestone checklists;
it is grouped by project milestone rather than by invented release numbers. Detailed
completion criteria and outstanding work remain in [`_docs/milestones/ROADMAP.md`](_docs/milestones/ROADMAP.md)
and the linked game and library checklists.

## Unreleased

- Add the first TES3 Journal screen, backed by portable quest definitions and
  saved journal-entry order, with keyboard and touch-HUD access. Save migration
  preserves legacy quest snapshots; in-game retail quest verification remains
  open.
- Add a Wraithguard portable quest-definition view with TES3 journal-stage and
  TES4 stage/objective adapters, retaining source family and authored flags.
  Runtime progress persistence and TES4 quest execution remain open.
- Extend versioned Godowind `.kwsave` files with clock, interior/grid location,
  and portable quest/script plus basic player state; retain version-1 reading.
  In-game save/restore, inventory/equipment, actor/reference deltas, and real
  save validation remain open.
- Extend the TES3 script-state smoke check across the shared quest store's
  lifecycle status, objective, and quest-variable values. Reject malformed
  quest snapshots without replacing the current state, and ignore invalid
  lifecycle updates and empty quest IDs. TES4-family runtime integration
  remains open.

- Add a signal-driven TES3 conversation window and a separate dialogue controller for greeting and topic responses. `AddTopic` state now feeds the topic list; the Fargoth `Choice` flow and retail quest validation remain open.
- Preserve dialogue-speaker context in TES3 INFO result scripts so unqualified `AddItem`/`RemoveItem` actions affect the NPC speaker while explicit `Player->` commands affect player inventory; this enables the Ring of Healing handoff path.
- Zoom the exterior minimap to a 180 m world render and the interior map to 16 m for a more useful top-down view.
- Parse MWScript `Choice` labels and values into dialogue actions, show them in the topic UI, and rerun INFO selection with the selected Choice function value so quest result branches can continue.
- Manually trace the `MV_DeadTaxman` INFO chains from evidence discovery through Foryn's confession, Thavere's ring return, and the reward. The trace records remaining `SetFight`, `Goodbye`, faction/reputation, inventory, and save-state dependencies.
- Trace starter Fighters, Mages, and Thieves Guild quest branches from their INFO conditions, journal changes, choices, item transfers, and faction rewards; mark their remaining runtime dependencies in the Morrowind milestone list.
- Trace the Fighters Guild `FG_SilenceTaxGirl` kill-bounty and nonlethal report paths from Morrowind INFO records, including the 500-gold reward, faction/disposition changes, and the later-orders consequence.
- Trace the Mages Guild `MG_WiseWoman` Ashlander meeting chain, including the Kanit Ashurnisammis spirit task, Choice-based credit, Minabibi's relocation, and the final reputation rewards. Add `ModReputation` to MWScript's supported player actions so the quest's general reputation reward can execute.
- Execute MWScript `Goodbye` from dialogue results to close the conversation UI.
- Route MWScript `ModDisposition` and `SetFight` to the separate actor AI runtime. Disposition changes now feed back into INFO filtering; fight values are retained on the actor while combat behavior remains open.
- Store MWScript `ModPCFacRep` changes in a separate TES3 faction runtime, with a reset boundary for starting a new world. Faction ranks, save persistence, and rank-gated dialogue remain open.
- Add a versioned TES3 script-state snapshot API covering object locals, globals, journal entries/stages, active scripts, learned topics, gameplay capabilities, and faction reputation. This is a round-trip-ready state boundary; the gameplay Save/Load flow is not yet connected to it.
- Correct the TES3 dialogue function mapping: SCVR code `18` is PC Spear and does not represent faction reputation. Supply Rank Requirement (`02`) from the faction runtime and Choice (`47`) from dialogue selection instead.
- Supply common TES3 dialogue functions from current player state, including reputation, level, health/magicka/fatigue, attributes, skills, gender, same-race/gender, faction membership/expulsion, and rank difference; test the numeric SCVR function values in Godowind's dialogue smoke fixture.
- Preserve NPC level, reputation, and gender through the Godowind actor inspection context so INFO functions `03`, `41`, and `58` can evaluate against the speaker's parsed record.
- Convert vanilla NPC body-part geometry from actor model space into the target bone's rest-local space before attaching it, preventing the bone rest offset from being applied twice. Native build and retail visual verification are pending.
- Add TES3 player faction membership, rank, and expulsion state to the faction runtime and versioned MWScript snapshot. `PCJoinFaction`, `PCLeaveFaction`, `PCExpell`, `PCClearExpelled`, `PCRaiseRank`, and `PCLowerRank` now produce runtime actions; dialogue can filter against membership in multiple factions and the player's rank in each. Attribute/skill/reputation promotion eligibility and SCVR Rank Requirement (`02`) evaluation are now implemented; other exact function mappings, complete command semantics, and retail quest validation remain open.
- Decode TES3 `FACT` FADT favored attributes, all ten rank attribute/skill/reputation requirement tuples, faction skill slots, hidden flag, and ANAM/INTV reactions; include the typed fields in semantic JSON round trips. Legacy JSON using the old `reaction` rank key remains readable. Godowind now checks promotion eligibility against the loaded FACT definition and player stats.
- Feed the loaded TES3 faction catalog into the Godowind faction runtime. Membership creation, rank changes, and save restoration reject ranks beyond that faction's parsed rank count; promotion eligibility uses parsed FACT requirements and supplies dialogue SCVR function `02`.
- Add a game-neutral quest-state store for stages, journal entries, objectives, variables, and status. TES3 MWScript now uses it, with version 2 snapshots and compatibility restore for version 1 state; TES4/FO3/FNV adapters are not wired to it yet.
- Support TES3 `SetReputation` alongside `ModReputation`, routing both through the shared player reputation state and snapshot boundary.
- Add a separate beta launcher scene based on the supplied Godowind design. It uses signals for game, path, plugin, and launch events and calls Godowind GX to scan plugin headers and asynchronously load selected plugin data. The existing launcher remains active.
- Build TES3 load-order indexes once after all plugin layers have been parsed, avoiding repeated full-world index passes for each selected plugin.
- Assemble vanilla NPC body parts first, leave carried-but-unmarked gear unequipped, and support optional multi-skin NIFs such as Better Bodies by merging per-shape binds into one Godot rig. Failed skinned rigs now report diagnostics instead of falling back to misplaced static geometry. Synthetic checks and headless vanilla/Better Bodies retail-data checks pass; visual inspection remains pending.
- Avoid rebuilding effective TES3 indexes a second time after asynchronous load workers finish; the loading phase now reports its final index pass explicitly.
- Allow intro videos to be skipped by touch press, mouse click, Enter, Escape, or controller Start; route these inputs through the same video-queue advance path.
- Index TES3 dialogue INFO records by topic once before constructing the dialogue catalog, removing the per-topic full INFO scan when parsed DIAL records have no linked INFO list.
- Move player equip validation and body-slot conflict resolution into portable Wraithguard TES3 equipment state; NPC automatic loadout selection remains a separate open task.
- Add deterministic Wraithguard NPC loadout planning from class/race skill preferences, item condition, weapon damage, matching ammunition quantity, enchantment charge, and affordable spells. Feed selected armor/clothing into NPC body composition. Build and focused test verification are pending.
- Preserve per-shape TES3 skin bind offsets and add the vanilla NPC skeleton attachment path for bilateral body parts; retail visual verification is still pending.
- Run TES4-family starting-cell plugin parsing and archive indexing on a worker
  so the loading screen continues to update after skipping the intro. Limit
  starting-cell archive mounts to the base game and selected plugin archives,
  omit voice archives until gameplay needs them, read plugin dependency headers
  without parsing entire masters first, and load Oblivion's loading illustrations
  directly from its texture BSA. Prefetch the requested cell's mesh bytes while
  the loading screen reports progress. Verification is in progress.

- Start the staged Morrowind CharGen flow, search Greeting 0–9 in order for NPC activation text and voice, and use NPC AI Hello distances for proximity voice lines. Add desktop/touch sneak controls and a state badge; NPC hidden/seen perception remains unsupported.
- Add enter-volume dispatch for script-bearing TES3 collision markers and trigger-named references. Retail lighthouse bounds, event timing, and the complete ring quest chain still need local-game verification.
- Separate prompt targeting from NIF physical collision for solid scripted scenery and containers. Keep the authored movement collider while aiming the HUD interaction ray at render-mesh bounds; the hollow treestump needs an in-game aiming check.
- Expand the TES3 MWScript runtime with persistent `StartScript`/`StopScript`, `AiTravel`, `AiWander`, `ForceSneak`, `ClearForceSneak`, and `GetAiPackageDone` support. Add a separate actor AI component for waypoint travel and sneak state; navmesh avoidance, animation-driven movement, quest start wiring, and runtime capability policy remain open.
- Route TES3 script `AddItem`, `RemoveItem`, and receiver-specific `GetItemCount` through the existing per-reference inventory state, and refresh the loot target when a script populates a previously empty reference. Dialogue-driven quest startup, script event timing, navmesh avoidance, and animation-driven movement remain open.
- Dispatch the selected TES3 Greeting INFO result script through MWScript, so supported quest and inventory actions in the response run on activation. Topic menus, Choice/AddTopic behavior, complete INFO script coverage, and live quest verification remain open.
- Set the Godot boot splash to fill the display, and expand the export-shell beta launcher with separate setup, plugin-info, save-browser/save-info, and debug-tools components wired through signals to Kagrenac-GX. The beta scene starts headless; interactive Android layout and save loading still need device/game verification.

- Build rigged TES3 NPC body-part meshes with Godot Skeleton3D/Skin data, attach
  matching text-keyed KF clips from `meshes/xbase_anim.kf`, and open resolved
  actor inventory through the shared inventory screen. Add player Equip/Unequip
  state for weapons, armor, and clothing, with armor/clothing slot conflicts
  resolved, equipped gear protected from inventory transfers, and a Player
  screen equipment summary. The Godowind runtime and `vivec` targets compiled
  and linked, and the staged project started under headless Godot 4.3 with the
  extension initialized. Live install appearance/playback and equipped player
  body rendering checks remain outstanding.

- Add Keening BOOK/SCPT text export as one UTF-8 `.txt` file per record, with
  Morrowind `TEXT`/`SCTX` and TES4-family `DESC`/`SCTX` payloads, stable record
  filenames, and `vivec plugin-text` output.

- Make resolved TES3 CELL content own its identity, references, and linked light/sound records so live and baked consumers can safely retain portable results. The full desktop build completed and all 39 registered CTest cases passed.

- Route live TES3 streaming and baked scene generation through the same Wraithguard effective-record and model-resolution path.

- Centralize TES3 editor-marker fallback model selection in Wraithguard so streaming and baking share the same paths. The complete desktop build succeeded and all 39 CTest cases passed.

- Add portable TES3 sound intents for reference, light, and activator triggers; keep Godot audio playback in the runtime. The full desktop build and all 39 CTest cases pass.

- Mark Morrowind lock-level inspection complete; the cell manager provides lock metadata and the interaction HUD displays it for locked targets.

- Record the `GodowindRuntime` load-to-resource ownership trace and identify the first portable TES3 cell-content migration seam for v0.1.5.

- Avoid a Godot 4.3 script-analysis hang in TES4 color conversion by constructing normalized Color channels directly.

- Install cached Godot C++ bindings and their generated headers into the Linux and Android SDK prefixes. Include the TES3 world map API in Wraithguard SDK installs.

- Keep TES4 terrain texture-array indices stable across every vertex in a quadrant. The shader passes layer IDs as flat varyings, so weight-sorted per-vertex IDs could pair a triangle's interpolated weights with a different vertex's texture IDs. Wraithguard now uses a deterministic per-quadrant texture order and retains per-vertex weights; adjacent-vertex regression coverage and all 39 CTest cases pass.
- Preserve up to nine overlapping TES4 LAND texture contributors per vertex through Wraithguard, Godot mesh custom channels/UV2, and the terrain shader. Audits across every installed Oblivion and Fallout 3 master/DLC plugin cover 31,927 and 47,519 LAND records respectively, with no truncation at nine. Synthetic 8/9/10-layer checks, a focused extension build, and Godot 4.3 shader loading pass; higher mixes still produce a truncation diagnostic, and retail visual validation remains open.
- Audit installed Oblivion and Fallout 3 LAND ownership and indexing: every one of 31,823 and 40,256 LAND records respectively resolves to a CELL and nonzero WRLD, with a unique indexed world/grid key. Rendering, seams, collision, and streamed traversal remain separate validation gates.
- Select Oblivion's placed `CGPlayerStartMarker` ahead of scene-script `XMarkerHeading` references when building `ImperialDungeon01`. A Godot 4.3 retail smoke built the cell and verified the returned marker transform; live player placement and clean headless shutdown remain unverified.
- Feed resolved TES4 CELL climate and WTHR palette data through the Wraithguard
  Godot adapter and GX into Godowind's sky, fog, ambient, and sunlight colors.
  Interpolate the four shared TES4/FO3 bands using CLMT sunrise/sunset timing;
  New Vegas's extra bands still use fixed clock selections. Precipitation,
  weather sounds/cloud layers, and TES4 water rendering remain unimplemented.
- Keep `godowind_project` staging independent of the optional Workshop CLI/TUI
  executables, so rebuilding the Godot app does not compile unrelated command
  line targets.
- Reduce TES4 CELL-scoped loading to one full GRUP walk. Parse shared records
  and CELL metadata together, then directly reread only selected placed
  references that appeared before their CELL definition. The synthetic
  out-of-order group regression passes; the 78.4-second retail cell smoke predates
  this change and needs a fresh timing run.
- Decode TES4+ constant/step interpolation keys, export them as glTF `STEP`, and retain multi-sequence KFs as separate glTF animations. Retail audits parse all 11,043 KF files across installed Oblivion, Fallout 3, and New Vegas base/DLC BSAs; sampled playback realization for the 257,559 channel entries, skeleton binding, and runtime playback remain incomplete.
- Categorize unsupported TES4+ KF channels by interpolator/data block and preserve those counts in glTF scene/animation extras, including files whose unsupported tracks produce no glTF channels.
- Decode TES4+ `NiBSplineTransformInterpolator` and `NiBSplineCompTransformInterpolator` bindings, base transforms, handles, and available float/dequantized control points. Preserve them and missing basis-link state in glTF scene extras. The 11,043-file audit records 241,564 spline tracks, 3,065 with missing basis references; New Vegas retail `2hrunequip.kf` verifies 51 spline tracks and the exported extras. Curves are not sampled into playback keys yet.
- Decode `NiBSplineCompFloatInterpolator` base values, quantization parameters, offsets, references, and available compact scalar control points; preserve them in glTF scene extras and Wraithguard's owned `KFInfo`. The 11,043-file audit retains 868 tracks; 239 lack basis links, one channel contains invalid non-finite values, and curve evaluation/property binding remain open.
- Decode `NiBSplineCompPoint3Interpolator` base vectors, quantization parameters, offsets, references, and available compact point control points; preserve them in glTF scene extras and Wraithguard's owned `KFInfo`. The 11,043-file audit retains all 525 tracks; 138 lack basis links and curve evaluation/property binding remain open.
- Preserve `BSRotAccumTransfInterpolator` as a distinct source type while decoding its inherited transform keys into the standard channel model. The 76 retail channels remain flagged for Bethesda-specific accumulated-rotation sampling, which is not implemented.
- Bind portable TES4+ KF spline tracks to matching NIF scene nodes in Wraithguard, preserving clip/track/node identity and reporting missing targets. Godot runtime playback still needs spline evaluation.
- Keep Sunder's typed spline, scalar, boolean, and point-vector KF tracks available in Wraithguard's engine-neutral `PreparedAnimation`; property-specific bindings and runtime playback are still open.
- Parse TES4+ `NiFloatInterpolator`/`NiFloatData` key groups and retain their base values, interpolation metadata, and keys in glTF scene extras; they are not yet applied to material or node properties.
- Parse TES4+ boolean visibility and point-vector interpolators, retaining typed keys in glTF scene extras. The full 11,043-file retail audit parses 100% of files and retains 257,472 channels in typed spline/scalar/bool/point3 families, plus 76 accumulated-rotation transform tracks with source type preserved. Ten valid tread-transform channels remain undecoded, one channel has invalid numeric data, and runtime playback is open.
- Bind each Wraithguard KF clip independently to NIF scene nodes and include the clip index in portable binding results, preventing later Oblivion/Fallout sequences from being dropped by the legacy single-clip view.
- Correct TES3 dialogue association: preserve INFO `INAM` as its unique response ID and attach the INFO to the preceding DIAL topic. Journal INFO IDs and parent journal topics are distinct too; Keening now builds the expected ordered topic and QUST journal indexes.
- Calculate portable TES3 inventory encumbrance from stack weights, Strength × 5 base capacity, and explicit Burden/Feather magnitudes; runtime player-state/effect hookup remains pending.
- Preserve negative TES3 container `NPCO` counts as positive item quantities with a typed restocking flag, and retain the flag in semantic JSON output; runtime restocking behavior remains open.
- Materialize TES3 NPC/creature and container `NPCO` templates into Wraithguard inventory stacks. Preserve container/per-entry organic and restocking flags and report missing item definitions or invalid counts. Godowind exposes those flags and adds an atomic Take All interaction for non-owned organic containers; timed restocking and `.ess` persistence remain open.
- Allow pickup of resolved TES3 world inventory items into the player inventory, remove the placed mesh/target for the current session, keep its plugin/reference/cell identity suppressed if the cell is rebuilt, and dispatch the item's supported `OnPCAdd` script. Save persistence and equipment behavior remain open.
- Annotate analyzed MWScript commands with whether the current basic executor implements them; unknown commands stay visible to callers instead of being mistaken for executed behavior.
- Build portable TES4 LAND geometry from 33×33 VHGT samples and grid coordinates, with validated upward-wound topology for adapters; Godot terrain realization and texture binding remain open.
- Resolve TES4 CELL-to-LAND terrain with FormID/index fallback, four quadrant texture blends, and ownership mismatch diagnostics in a portable cell result.
- Resolve TES4 terrain texture references through Oblivion LTEX direct paths and Fallout LTEX/TXST links, retaining all available texture-set paths for adapter material construction.
- Keep TES4 LAND coordinates in source Z-up space and wind triangle topology upward for that convention; coordinate conversion remains an adapter responsibility.
- Route TES4 runtime terrain texture blends and LTEX/TXST path resolution through Wraithguard's portable CELL terrain result, retaining the legacy resolution path when the owning CELL is unavailable.
- Use Wraithguard's validated portable TES4 LAND vertex grid for Godot terrain placement when available, retaining the previous local grid generation when CELL/LAND links are missing or invalid.
- Execute the supported basic MWScript subset in TES3 dialogue INFO result-script fragments, returning journal, inventory, and message actions for the game-side caller.
- Add a Wraithguard TES3 dialogue helper that returns the first eligible INFO in retained DIAL order; synthetic multiple-match and no-match cases pass. Retail dialogue parity and conversation UI remain open.
- Evaluate MWScript arithmetic with standard precedence, unary signs, and parentheses in assignments and conditions; supported `GetItemCount`, `Player->GetItemCount`, and `GetJournalIndex` values can participate in comparisons. Quest-script regressions cover grouped arithmetic and live inventory conditions. Other MWScript engine functions and command semantics remain incomplete.
- Resolve TES4-family CELL climate/water with WRLD fallbacks into portable Wraithguard data for Oblivion, Fallout 3, and New Vegas, retaining CELL lighting/fog, weather palettes, clouds, sounds, climate chances, water properties, and timing for future runtime environment control.
- Decode Fallout: New Vegas's six-band WTHR NAM0 palettes and high-noon/midnight image-space links while preserving the four-band TES4/FO3 format; tests cover 160-byte and 240-byte payloads.
- Verify the vanilla Morrowind ring-gated CharGen script against installed `Morrowind.esm` through Keening and Wraithguard; item state plus `OnPCAdd` selects its supported actions, with no proprietary script text committed.
- Resolve placed TES3 object scripts from reference `SCRI` first and base-record `SCRI` second, and report missing `SCPT` links. Coverage includes common world objects, inventory items, NPCs, creatures, and spells; actual event dispatch remains pending.
- Evaluate TES3 INFO response SCVR conditions in Wraithguard when the caller
  supplies the relevant global, speaker-local, function, journal, inventory,
  and death-count context. Numeric comparisons support all six operators;
  missing required condition state fails closed. Runtime dialogue context,
  exact function mappings, INFO result execution, and conversation UI remain
  pending.
- Parse selected Morrowind plugin load orders on a native worker while Godot
  continues processing frames, then install the Keening world and mount BSAs
  on the main thread. The launcher now uses this path for New Game and save
  loading. Godot 4.3 against the installed GOTY plugins advanced 1,178 frames
  during parsing and loaded 2,887 cells, 3,660 statics, and three BSAs; all 37
  CTests and the launcher script check pass. Per-tile scene assembly can still
  take seconds and needs incremental object construction.
- Add in-memory per-reference TES3 container inventories to Godowind. The Inventory
  screen can take a selected stack into the player's runtime inventory; stack
  transfer uses Wraithguard's capacity-checked operation. Owned containers or
  stacks show red labels and block taking until theft rules exist. Inventory
  mutation is not yet written to `.ess`/`.kwsave`, and NPC/creature inventory
  screens remain pending. Desktop build, 37 CTest tests, and Godot script checks
  pass.
- Execute basic MWScript `while` blocks and arithmetic assignments, with `Mod`,
  `Inc`, and `Dec` local-variable commands. Loops are capped at 1,024 iterations
  so bad script state cannot hang the runtime. Focused parser/interpreter tests
  pass; engine functions, complete opcode coverage, and retail quest execution
  remain open.
- Evaluate MWScript `GetItemCount` conditions against the live Morrowind player
  inventory for both free-function and `Player->GetItemCount` forms. Focused
  interpreter tests, the Godowind extension build, all 37 CTests, and Godot 4.3
  headless script/startup checks pass. Other engine query functions and full
  event semantics remain unimplemented.
- Keep a per-execution inventory view while interpreting MWScript, so later
  `GetItemCount` conditions see earlier successful `Player->AddItem` and
  `Player->RemoveItem` commands in the same source script. Sequential action
  ordering is covered by the TES3 quest interpreter test.
- Keep MWScript local assignments distinct from mutable game globals. `set`
  updates a declared SCPT local or an existing global, and the Godot script
  runtime carries changed globals into later event dispatches. Synthetic
  interpreter coverage and the desktop Godowind build pass; game-specific
  numeric coercion and the full global-variable model remain open.
- Filter TES3 INFO response candidates by speaker rank, speaker gender, player
  rank, and minimum disposition when those values are supplied, alongside the
  existing identity/cell filters. Synthetic candidate tests pass; runtime
  character-state plumbing and full dialogue condition execution remain open.
- Build TES4-family exterior regions through the Godot session one tile per
  frame, nearest first, using a single worldspace and the existing 1/2/4 terrain
  LOD tiers. The final region pass reconciles/culls already-built tiles. Retail
  Godot 4.3 smokes built 9/9 tiles for Oblivion (`60`, `0_0`), Fallout 3 (`60`,
  `-10_-1`), and New Vegas (`894758`, `0_0`); CTest and Godot session tests pass.
  Region reference preparation and each tile's own mesh/reference realization
  remain synchronous; visual quality, collision review, traversal, and device
  frame-time checks remain open.
- Route outdoor Morrowind save restoration through the existing center-first
  per-frame terrain loader instead of building the whole save radius in one
  native call. Save overlay and inventory restoration remain partial.
- Replace the launcher's install browser with one editable master-plugin path. Applying a Morrowind, Oblivion, Fallout 3, or New Vegas `.esm` checks its TES3/TES4 header, selects the matching game, derives the Data Files directory, and scans sibling plugins. Morrowind exterior tiles now build nearest-first across frames instead of constructing the full configured window in one main-thread call.
- Move Sunder mesh/NIF/KF, image/DDS/TGA, and BIK decode/conversion sources into
  physical handler subprojects while retaining `libsunder.a` for existing
  consumers. Linux focused Sunder tests pass after the moves, including the
  Oblivion NIF regression and streamed BIK frame/audio/seek coverage.
- Keep world collision on the physical ray layer and place only explicit HUD
  targets on the inspection layer, so scenery and hidden collision helpers do
  not cover small items or doors. Treat scripted `Sound_*` ACTI placeholders as
  debug-only emitters, not activators. Reduce enhanced-water opacity, foam, and
  wave intensity while restoring scene lighting response.
- Read each selected game's default INI beside its Data Files on launcher startup. TES4 title startup uses its configured intro sequence, menu logo/loop, and title track; Fallout 3 uses its configured intro, title track, and tries the `Loading.sMainMenuBackground` asset from base BSAs. Oblivion's title actions now flow horizontally along the bottom, and New Game plays `OblivionIntro.bik` before requesting the Imperial Prison exploration cell. Cell-load failures are surfaced on the title screen; retail/device New Game remains unverified.
- Bundle open-font candidates for separate TES4 and Fallout UI themes: Cinzel Decorative and IM Fell English for Oblivion, Share Tech Mono and Oxanium for Fallout 3/New Vegas, and IBM Plex Sans with Oxanium for Fallout 4/76. Each font's SIL OFL text is bundled; per-game themes have not yet been applied. See [`_docs/GAME_UI_FONTS.md`](_docs/GAME_UI_FONTS.md).
- Move Sunder video into its own `sunder-video` CMake subproject and build-tree archive; decode timestamped BIK RGBA frames, float PCM audio, and seek positions through FFmpeg. The installed Morrowind logo sample passes the Linux frame/audio/seek/conversion test; other BIK variants and Android/console devices remain unverified.
- Play BIK frames/audio directly in Godowind's logo, menu, intro, and credits paths through bounded worker queues. Keep asynchronous OGV conversion as a fallback and the Android Video Tools export path under `user://<game_id>/data_files/video/`. Godot 4.3 script parsing passes; GX compilation and in-engine playback remain unverified.
- Keep Morrowind plugin parsing out of the Start Game/title-menu path. New Game loads the chosen plugins before character setup and intro playback. Godot 4.3 GDScript check and staged-project startup were exercised; retail-data New Game and device video playback remain to be tested.
- Use each game's world cell dimensions for exterior streaming and map coordinates: Morrowind uses 8192 game units, while Oblivion, Fallout 3, and New Vegas use 4096. Godot 4.3 headless project startup and script/resource loading pass; player-driven transitions across game-cell boundaries still need an installed-data/device smoke test.
- Make TES4-family asset prefetch use a Godot-free filesystem/Sunder worker resolver, bounded reads, and per-asset failure handling; skip worker NIF dependency parsing for TES4-family data. Resolve the default terrain worldspace from available LAND at the requested grid instead of always taking the first WRLD. Godot 4.3 installed-data prefetch queued 69 Oblivion, 227 Fallout 3, and 128 New Vegas assets; each built a 9/9 region (New Vegas main worldspace 894758 centered at `0_0`). This verifies region prefetch/build, not interactive traversal or visual parity. A 256 MiB BSA entry/output guard rejects unreasonable sizes before allocation; larger archive entries are unsupported by this path.
- Batch-load placed TES4-family references once for an exterior terrain region and realize them with its LAND tiles. Installed Godot 4.3 radius-1 probes built 9/9 candidate tiles around Oblivion worldspace 60 grid `0_0` (1,670 references, 1,146 rendered, 1,039 placed-reference colliders), 9/9 for Fallout 3 (877/807/71), and 7/9 for New Vegas worldspace 880700 (142/128/2; two candidate grids have no LAND). This proves multi-tile region construction against retail data, not continuous player traversal; headless rendering/material warnings, collision quality, unloading under movement, and full-world coverage remain open.
- Decode TES4-family door `XTEL` destinations into a door-reference FormID and transform; index reference-parent CELL IDs directly from lightweight record headers, so scoped loads can resolve the target cell without retaining every placed-reference body.
- Retail Godot 4.3 starting-cell smoke resolves XTEL destination metadata on 4/11 Imperial Dungeon, 3/9 Vault 101, and 1/2 Doc Mitchell's House doors. This verifies destination metadata only; actual traversal and exterior streaming remain open.
- Verify an installed Morrowind exterior tile at grid `0_-9`: 13 terrain texture layers resolve with no missing texture assets, and the assembled root contains 203 mesh instances and 127 collision shapes. Three attached leveled-list references still lack a resolved mesh.
- Correct New Vegas's exploration start to the installed `GSDocMitchellHouse` CELL ID; the retail headless smoke now builds that cell and finds its `XMarkerHeading`.
- Split Kagrenac-GX CELL realization, terrain streaming, worldspace resolution, and video/archive conversion into focused static components while keeping the exported `godowind` extension binary and GDScript API unchanged.
- Parse installed Fallout 3 CELL/LAND and New Vegas CELL/LAND records with the TES4-family path; tolerate the verified single New Vegas LAND Adler-32 trailer defect only when a complete raw DEFLATE stream produces the declared size.
- Pin the Android package workflow to NDK r30 LTS (`30.0.16248370`) so the Godot extension and FFmpeg bundle use the selected toolchain; local CMake continues to resolve `ANDROID_NDK_ROOT`.
- Begin the v0.1.5 naming migration with CMake entry points for Kagrenac-GX and Workshop while preserving current Godowind/Vivec binary names for compatibility.
- Separate Android NDK r30 CMake build trees from stale r25b caches and reject Android configurations whose cached compiler does not live under `ANDROID_NDK_ROOT`.
- Build Android godot-cpp from the shared 4.3 source checkout into an NDK-specific cache; batch generated wrappers to reduce clean-build translation-unit count while keeping hand-written files separate.
- Move the native extension into `kagrenac/kagrenac-gx/`, the Godot addon/export shell into `kagrenac/godowind/`, and Vivec's CLI/TUI source into `kagrenac/workshop/`; preserve existing extension/addon and executable output names during migration. `KAGRENAC_GODOT_PROJECT_DIR` can stage the project into a selected Godot folder.
- Allow TES4+ NIF boundary recovery when only one trailing block remains; the installed Oblivion trap mesh now parses past its `NiPSysPositionModifier` boundary.
- Extend generic 10.0.1.0 NIF boundary recovery for an 18-byte string/count prefix found in an installed Oblivion mesh; the deterministic 300-file retail sample now converts 300/300 to glTF.
- Decode Fallout 3 `20.2.0.7` `BSGeometryDataFlags` UV presence from bit 0; the office rubble mesh now converts and a 1,000-file FO3 sample passes 1,000/1,000. TES4 un-sized NIF recovery validates up to three following block schemas when available, with fewer checks near the stream end; the Oblivion 1,000-file sample passes 997/1,000 on this checkout.
- Re-verified the Oblivion retail NIF regressions against the current desktop build: `restoration.nif` and `obminetrap01.nif` both parse; `creatures/endgame/battle.nif` remains a known unsized-stream failure after animation blocks.

- Preserve TES4+ KF float/vector key tangents and TBC parameters, export supported quadratic translation/scale curves as glTF cubic splines, and cover the path with a synthetic Oblivion KF regression. Rotation spline conversion and actual skeleton-bound playback remain open.
- Add Morrowind regional ambience using parsed REGN sound IDs/chances and resolved SOUN assets; keep positioned SoundMarker visualization debug-only. Godot 4.3 script/resource loading passes headless checks; in-world audibility and device playback remain unverified.
- Make terrain ground-cover fade camera-relative so terrain far from world origin does not lose its grass/flower pattern; extend terrain lookup for TES4 `Landscape` nodes. Add depth-intersection shoreline tint and foam to the optional enhanced water shader. Godot headless resource/script loading passes; visual tuning and Android GPU behavior need an on-device check.
- Add a typed TES3 `Morrowind.ini` weather view and preserve its supported values in versioned JSON when runtime or editor baking is requested. Feed weather palette/timing, cloud texture and controls, and approximate Masser/Secunda settings into the sky controller. A Godot 4.3 synthetic parse/round-trip smoke test and script parse checks pass; exact moon motion and full in-game sky/weather parity remain open.
- Use `android-armv8` as the only Kagrenac Android 64-bit platform id (`_build/android-armv8/`). NDK ABI remains `arm64-v8a`; Godot still names the extension `libgodowind.android.arm64.so`. Android dependency build artifacts are isolated under `_build/android-armv8/ndk-r30/`; source remains shared in `_deps/godot-cpp-src` and `_deps/ffmpeg-src`.
- Treat `_build/<platform>/` as the install prefix (`lib/`, `include/`, `bin/`, plus dependency outputs). `_deps/` is third-party source only. Clang installs under `_build/linux-x86_64-clang/`; Android installs under `_build/android-armv8/` while its NDK-specific generated dependencies are cached separately. Godot 4.3 bindings compile from `_deps/godot-cpp-src` and cache by selected target/toolchain. TES3/TES4-only library presets do not install into the shared prefix.
- Install `libkeening.a` as core only, with `libkeening_tes3.a` and `libkeening_tes4.a` as separate archives (same split for Wraithguard). Linking `keening` or `wraithguard_core` still pulls both enabled families.
- Move the canonical Godot export project sources to `kagrenac/godowind/export_shell/`; `_godot/` remains disposable CMake staging output rebuilt from that shell and `kagrenac/godowind/addons/godowind/`.
- Preserve all raw TES4-family QUST and SCPT subrecords alongside decoded quest stages, script FormID links, source, bytecode, locals, and references. Wraithguard now resolves quest SCRI links to loaded scripts and exposes the start-enabled flag; synthetic resolver coverage passes. Startup quest identities and runtime quest execution still need retail-data validation.
- Route Oblivion exploration to the real Imperial Prison cell (`ImperialDungeon01`); its prior `ImperialSewer` target is a dummy cell with no placed references. Fallout 3 continues to start in `Vault101a`; both use placed cell markers rather than fixed coordinates. Confirm both spawn positions visually in-game before marking complete.
- Extend TES3 quest/script handling: retain raw QUST/SCPT fields, resolve MWScript Journal/SetJournalIndex references back to quest records, preserve current journal indices at runtime, and evaluate basic GetJournalIndex comparisons. Filter NPC dialogue candidates by parsed actor/race/class/faction/cell fields. Full condition evaluation, ESS journal restoration, and in-game conversation remain open.
- Prefer resolved race/gender BODY meshes over a generic TES3 NPC MODL when constructing placed NPCs, derive fallback actor capsule dimensions from decoded BODY mesh bounds, and preserve later BODY slot overrides for Better Bodies-style plugins. Mesh attachment, collision dimensions, skinning, and animation still need retail validation.
- Correct TES3 NPC race lookup to `RNAM`, resolve NPC-specific `BNAM` head and `KNAM` hair BODY records, and overlay gender-specific armor/clothing body meshes. Wraithguard accepts an explicit equipped-item list; placed NPCs fall back to an ordered inventory candidate heuristic because vanilla NPC_ inventory has no equipped flag.
- Read `[PreLoad] Cell N` entries from Morrowind.ini and prefetch all configured startup-cell assets together with the vanilla CharGen `PositionCell` cell. Ground-snap NPCs/creatures using upward-facing world collision, skipping actor colliders and downward-facing ceiling hits; Godot headless checks and retail-device positioning remain to verify.
- Run title/logo, intro, credits, and menu BIK conversions through Sunder's worker-thread API so the Godot main thread stays responsive; enable the same conversion path on Android instead of skipping videos. A Linux `mw_logo.bik` conversion produced a valid Ogg/Theora file; Android device playback and native FFmpeg stability still need verification.
- Load TES3 ESS-required plugins in the save's recorded MAST order, select the matching installed plugins in the launcher, and apply the ESS overlay only after Keening loads that plugin world. Spawn at the saved transform without ground snapping; new-game intro spawn follows the vanilla CharGen PositionCell from Morrowind.esm because PrisonMarker is for jail placement. Save inventory restoration and device-level spawn verification remain open.
- Replace the Android launcher's cramped nested tab strips with a dedicated large 2×2 launcher navigation and matching Tools navigation; desktop retains its existing tabs.
- Resolve player body-part models from the effective TES3 race and gender using the same part-slot logic as NPCs. Player-screen identity now shows character name, race, class and birthsign when available; skeletal skinning and equipment-driven model swaps remain open.
- Add a Wraithguard TES3 item catalog and mutable inventory stacks with icon/model metadata, ownership/condition-aware stack merging, splitting, weight totals, and capacity-checked atomic transfer operations. The runtime exposes its in-memory player inventory and the Inventory screen resolves each item's ITEX icon; this is not yet ESS-restored or persistent. Armor/clothing entries preserve their ground MODL separately from gender-specific BNAM/CNAM equipment body-part meshes; actual equipment rendering remains open.
- Correct TES4 Oblivion PGRD decoding: read the DATA point count, packed 16-byte PGRP points, signed per-point PGRR links, and PGRI inter-cell positions; retain PGAG/PGRL and unclaimed connection bytes. Synthetic fixture covers valid and truncated connection payloads. Retail path-grid validation and runtime navigation remain open.
- Carry TES4 PGRD parent CELL identity through Keening and expose validated per-CELL path graphs through engine-neutral Wraithguard data. Report count/index/link mismatches and missing or incorrectly associated grids; synthetic Wraithguard regression passes. Retail navigation and NPC/runtime use remain open.
- Resolve FO3/FNV NAVM vertices, triangle flags, boundary/local/external edges, door triangles, and cross-NAVM external links in Wraithguard. Synthetic valid and malformed topology fixtures pass; retail FO3/FNV navmesh audits and runtime navigation remain open.
- Audit installed Fallout3.esm through the Wraithguard NAVM graph resolver: 7,198 meshes, 1,466,771 vertices, 1,804,673 triangles, 5,414,019 edges, and 1,113 door links resolve with zero graph or cross-link issues. Retail game data remains outside the repository.
- Split Wraithguard compilation into core, TES3, and TES4 object targets while keeping `libwraithguard_core.a` as the downstream library. TES4 linked with both navigation tests and the FO3 retail audit; the isolated TES3 object target also compiles.
- Decode TES3 PGRP integer game coordinates, point connection counts/flags, and PGRC links correctly; resolve the data to an engine-neutral Wraithguard graph, validate malformed links, and keep deleted-coordinate sentinels out of navigation edges. Synthetic coverage and an installed Morrowind.esm audit verify this path.
- Enable Debug GitHub Actions build and package artifacts on `dev-v0.1.5-beta`; publish hyphenated version tags as GitHub prereleases after the workflow's existing `dev` ancestry check.
- Resolve FO3/FNV NPC inventory armor into engine-neutral appearance candidates through ARMO `BIPL` lists, ordered FLST entries, and gender-specific ARMA meshes. Preserve the source armor FormID and biped slot mask; NPC records do not identify the currently equipped subset, so final outfit selection and rendering remain open. Wraithguard actor regression passes.
- Add an optional retail Fallout 3 actor audit to `wraithguard_tes4_actor_test`: it verifies selected NPC/RACE/ARMO/FLST/ARMA semantic counts, then resolves actual NPC armor links. The installed `Fallout3.esm` produced 1,208 model-bearing armor candidates across 608 NPCs, with three unresolved appearance links; no proprietary data is stored in the repository.
- Add `vivec audit <plugin> --type <TYPE>` to load and semantically audit one TES4 record family without constructing every typed record in the plugin. The installed Fallout 3 master audit typed all 22 RACE records (528 model slots, 484 non-empty paths), 92 ARMA, 8 EYES, 67 HAIR, and 61 HDPT records. Full-plugin audit remains slow.
- Report raw-versus-typed counts in `vivec audit` for selected TES4 world, environment, object, item, and actor record families, and fail the audit when those counts differ. Filtered audits of installed `Oblivion.esm` typed all 84 WRLD, 35,494 CELL, 31,823 LAND, 6,014 STAT, and 2,482 NPC_ records.
- Extend the installed Oblivion semantic count audit: all 37 WTHR, 19 CLMT, 23 WATR, 108 GRAS, 142 TREE, 211 REGN, 229 LTEX, 186 FURN, 873 CONT, 501 DOOR, 1,252 ACTI, and 1,625 LIGH records matched their raw counts. Oblivion.esm contains no SCOL or MSTT records.
- Report parsed model-path coverage for selected TES4 mesh-bearing records. Retail Oblivion audits found paths on all 501 DOOR and 996 ARMO records, plus 6,012/6,014 STAT records; the two meshless STAT FormIDs are 0x8060C (unnamed) and 0x2E8F8 (`ARVinehangUbig`) and remain under investigation. NPC appearance is resolved from race, head-part, and armor-addon data, so direct NPC_ model paths are not reported as actor mesh coverage.
- Move TES4-family exploration-cell loading into a dedicated Godot `TES4WorldSession` node with cell-loaded and load-failed signals. Fallout 3 selects `Vault101a` and prefers a named Vault Exit marker or COC marker over XMarkerHeading; Oblivion retains `ImperialDungeon01`. New Vegas now selects the installed master's actual `GSDocMitchellHouse` CELL EditorID. Installed runtime verification is recorded in the New Vegas milestone.
- Resolve Morrowind's new-game cell and transform from Keening's parsed `CharGen` source via an engine-neutral Wraithguard startup resolver. The checked-in Morrowind.esm source identifies `Player->PositionCell 61,-135,24,340,"Imperial Prison Ship"`; the launcher no longer embeds these coordinates. Add focused tests for valid and malformed startup commands. Retail parser execution and Godot integration still need a native build check.
- Preserve the TES3 `CharGen` PositionCell transform at startup instead of snapping across a 2 m vertical range, which can select an unrelated stair or floor collider. Godot 4.3 script parsing passes in the generated project; confirm the Jiub room spawn and ground clearance in a live desktop and Android run.
- Add `--game tes3|tes4|fo3|fnv` to `vivec audit`, so ambiguous TES4-family plugins can be audited with their correct game-specific record layouts.
- Split NIF scene-to-portable/legacy conversion out of `nif_scene.cpp` into `nif_scene_convert.cpp`, define the missing unsized Oblivion stream flag so `nif_scene.cpp` compiles, honor nif.xml `onlyT`/`excludeT` when schema-skipping (NiPSysData no longer reads `Num Vertices` twice), and semantically consume TES4 `NiPSysData` particle arrays. Morrowind 4.0.0.2 furniture/weapon/building/creature NIFs parse. Focused Oblivion particle files `restoration.nif` and `obminetrap01.nif` still fail after the first `NiPSysData` chain; FO3/NV sized-block meshes were not re-audited here.
- Parse TES4-family `SCOL` static collection parts and transforms, preserve model metadata and unknown subrecords, and realize resolved STAT parts as transformed Godowind child meshes with available collision. Fall back to the combined SCOL NIF when parts or assets are missing. Synthetic Oblivion/FO3/FNV dispatch tests and the runtime-world library build pass; retail validation remains open.
- Decode TES4-family `KEYM` records into typed key items and resolve their placed NIFs in the Godowind cell builder. Synthetic Oblivion/FO3/FNV dispatch tests pass; retail record counts remain unaudited.
- Decode TES4-family `FLST` records into typed ordered FormID lists, preserving null entries and indexing lists by FormID. The synthetic Oblivion/FO3/FNV dispatch regression passes; retail plugin counts are not yet re-audited.
- Decode Fallout 3/New Vegas `MSTT` movable statics in Keening, preserve their model and destruction subrecords, and resolve their placed mesh references in the Godowind TES4 cell builder. Synthetic FO3/FNV coverage passes; a scan of the installed Fallout 3 master parsed all 238 records, each with a model path.
- Include TES4-family `SCOL`, `MSTT`, `KEYM`, and `FLST` records in Godowind's runtime parse filter so their typed data reaches the cell resolver. Include static collection records in reported static totals. The Godowind extension links successfully after compiling `runtime.cpp` with reduced optimization to fit available memory; retail cell loading remains unverified.
- Resolve TES4-family creature base records to their NIF models when constructing cells, place them at parsed `ACRE` reference transforms, and combine base creature scale with reference scale. The runtime-world library and Godowind extension build, and Godot headless startup loads the extension; retail creature visuals, animation, collision behavior, and AI remain unverified.
- Give TES4-family creature references a bounds-derived capsule when the NIF has no decoded collision geometry. Parsed collision faces and Havok-linked bounds take precedence; the fallback is for basic blocking and is not exact Havok collision.
- Add Wraithguard's engine-neutral TES4 actor definitions for NPC and creature records, retaining the complete decoded Keening record while exposing common identity, model, scale, inventory, spell, faction, appearance, script, and AI fields. Godowind now gets creature model/scale data through this resolver; the synthetic actor transfer test passes.
- Decode FO3/FNV RACE skill bonuses, male/female height and weight, flags, voice/hair/eye references, and grouped head/body model collections with their model metadata. Resolve NPC race parts, head-part extra links, default or selected hair, and eye texture paths in Wraithguard; Godowind loads those records, places resolved NPC part meshes, and derives a basic collision capsule from their combined bounds. The full CTest suite passes (26/26), and Godot headless startup loads the extension; retail appearance, materials, equipped armor, and skinning remain unverified.
- Accept Bethesda 20.0 NIF's `0xffffffff` absent-string sentinel in Sunder's semantic string reader, while preserving normal length-prefixed strings. The focused `sunder_nif_schema_test` passes synthetic sentinel and ordinary-string cases; remaining retail Oblivion particle/NIF failures are still open.
- Correct TES3 dialogue INFO subrecord mapping: decode actor/race/class/cell/faction/player-faction filters and all DATA bytes, and preserve them through JSON serialization. The Keening target builds; direct audits of installed Morrowind, Tribunal, and Bloodmoon parse 29,811 INFO records and round-trip all of them without malformed conditions.
- Parse TES3 dialogue INFO `SCVR` condition descriptors and associate their `INTV`/`FLTV` comparison values. Preserve raw descriptor bytes plus decoded index, type, function, comparison, identifier, and typed value through Keening JSON serialization. The Keening target compiles; direct parser and JSON round-trip audits of installed Morrowind, Tribunal, and Bloodmoon processed all 36,656 conditions with no malformed values (`INTV` 36,616, `FLTV` 40) and round-tripped all 29,811 INFO records. Runtime evaluation remains open.
- Add Wraithguard's engine-neutral TES3 `DialogueCatalog` to expose parsed DIAL topics and linked INFO responses in original order, with case-insensitive topic lookup and a fallback for selectively parsed INFO data. Dialogue condition evaluation, MWScript result execution, and UI remain unimplemented.
- Route Morrowind Editor CELL scene references through Wraithguard's portable `resolve_cell_content` view. Baked scenes now omit deleted references like the live runtime and use the portable model-path result; full baked/live world parity remains open.
- Preserve parsed TES3 NPC inventory, spells, script and death-item links, disposition, gold, AI service flags, thresholds, and AI packages in Wraithguard's portable actor definition. This closes a data-loss gap between Keening records and actor-facing systems; runtime inventory, script execution, and AI behavior are still unimplemented.
- Preserve Morrowind NIF skin transforms, skeleton-root and bone-node references, bind transforms, and lossless per-vertex weights in Sunder's portable scene and JSON v2 output. Synthetic TES3 skin fixture and scene JSON round-trip pass; full Linux Godot desktop build, all 24 CTest cases, and a Godot headless runtime startup pass. Godot rig realization and retail-asset validation remain open.
- Resolve Oblivion/TES4 LAND BTXT base layers and ATXT/VTXT per-vertex overlays in portable Wraithguard terrain data, then apply normalized texture weights through the Godot terrain texture-array material while retaining terrain collision. Full Godowind extension link and all 24 CTest cases pass; in-game visual/seam validation remains open.
- Separate TES3 KF parsing from the initial version-driven TES4+ Gamebryo sequence reader. Oblivion 20.0.0.4 and Fallout 3 20.2.0.7 installed samples parse into standard transform tracks and text keys; unsupported controller channels are reported. Full spline, skeleton, and playback support remains open.
- Fix legacy NetImmerse boolean widths, validate short generic 10.0.1.0 block prefixes against semantic scene data, and gate `NiTriShapeData.Has Triangles` by version; the installed Oblivion root-marker NIF sample now converts 27/27 assets.
- Treat Bethesda 20.0 NIF's `0xffffffff` absent-string sentinel as an empty string in schema skips, with synthetic coverage for particle GrowFade and Position modifier layouts. The stratified 300-mesh Oblivion sample remains 294/300; its six remaining failures are logged in the Oblivion milestone and are not counted as resolved.
- Keep TES4 skin and legacy blend-interpolator blocks aligned by NIF version, including the 10.1.0.106 manager byte and 10.1.0.108 single-interpolator field boundary; the retail Oblivion stratified NIF sample now converts 297/300. Synthetic tests also cover the 10.0.1.2 skin boundary and Gamebryo 10.2 `TexDesc` PS2 L/K fields with following-block alignment. Three sample failures remain documented in the Oblivion milestone.
- Keep Launcher Tools BIK conversion progress and video playback active while the game is paused; show the preview inside the Video tab so playback does not cover its controls. Keep conversion on a persistent worker thread and make status polling non-blocking. Convert previews at 480×270 and 10 FPS with a versioned cache filename. Do not silently start Oblivion at cell origin when its XMarkerHeading reference is missing.
- Preserve `.esm`, `.esp`, and `.esl` extensions when normalizing TES4 plugin identity, so same-stem plugins retain distinct MAST slots; resolver, Oblivion parser, and Fallout 3 dispatch tests pass.
- Recover complete Fallout 3 BSA DEFLATE streams that omit only the Adler-32 trailer, while rejecting corrupt checksums and malformed/truncated DEFLATE bodies; all 127 entries in the installed `Fallout - Misc.bsa` now extract successfully.
- Decode Fallout 3 WTHR cloud textures/speeds/colors, time-of-day colors, fog, image-space links, weather parameters, lightning color, and sound types; decode CLMT weather chances, globals, sun textures, and timing. Synthetic assertions and the installed Fallout3.esm audit pass for all 27 WTHR and 18 CLMT records.
- Decode Fallout 3 WATR noise/material/audio/effect links, opacity, flags, damage, related water types, and the 196-byte visual payload for fog, colors, rain/displacement, and surface parameters. Synthetic offset assertions and the installed Fallout3.esm audit pass for all 53 records.
- Resolve TES4-family CELL water FormIDs through an engine-neutral Wraithguard surface description; apply available water color, opacity, and shininess-derived roughness in Godowind's TES4 terrain adapter.
- Decode Fallout 3 GRAS placement constraints and TREE model, SpeedTree, leaf-motion, and billboard fields. Include TREE NIF paths in runtime FormID resolution so placed Fallout trees can use the existing asset builder.
- Decode Fallout 3 REGN polygon areas and nested data entries, including grass lists, object placement settings, weather chances/globals, sounds, and music links.
- Decode Fallout 3 FURN model, display name, script link, and marker flags; map furniture FormIDs to model paths during runtime cell construction.
- Decode Fallout 3 ARMA body-addon flags and gendered biped/world model paths, plus EYES and HAIR textures/models and availability flags. Index appearance records by FormID; synthetic FO3/FNV fixtures and the installed Fallout3.esm audit pass for all 92 ARMA, 8 EYES, and 67 HAIR records.
- Decode Fallout 3/FNV HDPT head-part mesh paths, availability flags, extra-part FormIDs, and raw model metadata; synthetic family fixtures and a focused Fallout3.esm audit pass for all 61 head-part records.
- Decode FO3/FNV BPTD named and unnamed body-part damage definitions, BPND hit/dismemberment fields, ragdoll links, and opaque model/hash metadata; parse/index IPDS material tables and IPCT decal, texture, and sound data. Synthetic family fixtures and a focused Fallout3.esm audit pass for all 32 BPTD, 41 IPDS, and 102 IPCT records.
- Apply TES4-family placed-reference overrides by FormID, including cell relocation and deletion records, instead of retaining duplicate or deleted `REFR`/`ACHR`/`ACRE` placements.
- Merge TES4-family CELL overrides by FormID, retaining omitted cell settings and prior placed references; deleted CELL records are removed from the effective world.
- Limit system and embedded FFmpeg video codec workers to one per conversion while BIK runs off the UI thread, leaving CPU capacity for Godot rendering and audio.
- Correct legacy NetImmerse NIF geometry parsing so normals, bounds, and vertex colors are consumed before UV flags, and read the standalone `Has UV` field only for version 4.0.0.2 and earlier. Synthetic regression fixtures for 3.3.0.13, 4.0.0.2, and 4.2.1.0 pass in the full 23-test suite.
- Use the TES4 `XMarkerHeading` transform directly for the Oblivion test-cell spawn; the player controller's own capsule offset handles ground clearance. Run Tools-tab BIK-to-OGV conversion on a worker thread and report completion or encoder errors without blocking Godot's UI.
- Match the TES4 player start marker by its base record editor ID and NIF path as well as its display name. Limit external FFmpeg video conversion to one codec thread and one filter thread; expose conversion progress in the Tools tab when embedded FFmpeg reports it, with an indeterminate state for the system FFmpeg process.
- Skip initially disabled TES4 references before building cell nodes or choosing an XMarkerHeading player start, so disabled objects cannot render, collide, or select the spawn point.
- Make the launcher path field apply on Enter or an explicit button, put Browse below it, enlarge Android tabs and touch targets, request Android runtime storage permissions, provide an app-settings route for the all-files special grant, start filesystem browsing at removable storage, and resolve Android shared-storage document URIs to paths.
- Split TES4-family CELL realization and exterior LAND streaming into position-independent `godowind_runtime_world` and `godowind_runtime_terrain` archives while preserving the single Godowind-GX extension binary and ordered static-link topology.
- Extract BIK conversion into `godowind_runtime_video` under `kagrenac/kagrenac-gx/src/runtime/` as the first beta runtime component refactor; this new component has not yet been build-verified.
- Move Keening, Sunder, Wraithguard, and Vivec source trees under `kagrenac/` without changing target names, public namespaces, or library artifacts. Godot desktop target and registered test suite pass after the move.
- Split Keening's shared, TES3, and TES4 compilation into independent object targets that still produce `libkeening.a`; the full Godot desktop build and all 23 registered tests pass.
- Split Sunder's core, archive, mesh/terrain, image, and video compilation into internal object targets folded into `libsunder.a`; the full Godot desktop build and all 23 registered tests pass.
- Report game-family-specific CELL/LAND/LTEX counts in Godowind-GX status and count APIs; TES4-family runs no longer report zero LAND data through TES3-only fields.
- Qualify TES4-family terrain grids by worldspace; resolve Oblivion LTEX basenames through `textures/landscape/`, Fallout LTEX `TNAM` links through TXST diffuse paths, and render base textures with CELL water planes and distance-based terrain tessellation. Alpha VTXT layer blending and visual seam validation remain open.
- Preserve NIF `collision_object` links in Sunder's portable scene and Godot adapter. TES4 runtime creates bounded AABB collision proxies where attached Havok shapes are not decoded yet; exact physics parsing remains open. Add plans for an independently implemented NIF parser and read-only Companion Mode.
- Add experimental TES4-family exterior streaming: build 33×33 LAND height meshes with parsed normals/colors and static trimesh collision, plus placed references from each LAND's owning exterior CELL. Initial installed-game verification is recorded in the TES4 milestone files; full terrain rendering and transition validation remain open.
- Generate terrain normals from TES4 height gradients when the LAND record has no VNML array.
- Filter TES4-family runtime reads to world, placement, and referenced object/actor records for initial cell construction; broader dialogue, script, and gameplay data remains available through Keening.
- Fix Godot 4.3 GDScript startup parsing by using constant array literals for game IDs; align TouchHUD script references with the unique button names in its scene and cover those bindings in the UI smoke test. Skip nonexistent install-path candidates during launcher scanning so a fresh launch does not log directory-open errors.
- Add scene-authored Oblivion and Fallout 3 launcher choices and persist/validate separate install paths. An experimental TES4 runtime path can load the installed Oblivion Imperial Prison and Fallout 3 Vault 101 demo CELLs, build placed meshes/collision, and seed the existing player controller; the combined gameplay/doors milestone remains open pending interactive validation.
- Guard Morrowind-only test executables when configuring a TES4-only build; the independent TES4 build now compiles and its 11 CTest cases pass.
- Fix Player screen profile bindings and align the UI smoke test with the current screen navigation model.
- Decode Fallout 3 ANIO animated-object records and their IDLE links; the installed retail `Fallout3.esm` audit dispatches all 101 records.
- Decode Fallout 3 VTYP voice definitions and flags in Keening; the installed retail `Fallout3.esm` audit dispatches all 75 records.
- Decode Fallout 3 AVIF actor-value metadata in Keening, including names, descriptions, and UI icons; the installed retail `Fallout3.esm` audit dispatches all 60 records.
- Decode Fallout 3 IDLM idle markers in Keening, including timer, flags, and referenced IDLE forms; all 122 retail records dispatch in the full Fallout3.esm audit.
- Decode Fallout 3 TERM settings and ordered menu data in Keening, preserving per-entry conditions and embedded script fields; all 378 retail terminal records dispatch in the full Fallout3.esm audit.
- Decode Fallout 3 NOTE identity, quest and asset links, preserving the ambiguous TNAM payload; the installed retail `Fallout3.esm` audit dispatches all 840 NOTE records.
- Decode Fallout 3 IDLE records in Keening, including animation group/timing fields and related-idle links; the installed retail `Fallout3.esm` audit dispatches all 1,247 records. KF playback remains open.
- Decode Fallout 3 navigation mesh records in Keening, including packed geometry and door/external links; the installed retail `Fallout3.esm` audit dispatches all 7,198 NAVM records. Runtime navigation remains open.
- Keep Sunder's terrain and NIF geometry in engine-neutral source units, with explicit unit-scale options for glTF output. Move TES3-to-meter/Godot scaling into the Wraithguard Godot adapter so Godowind consumes adapter-owned transforms.
- Add a direct Vivec BSA-to-glTF batch path for TES4-family archives. Sunder now reads modern NIF string-table references, 32-bit Bethesda scene flags, and FO3 material layouts; 15 selected retail Fallout 3 marker meshes convert successfully.
- Add zoom, pan, and a cell grid to the Vvardenfell paper map. Godowind downloads the square-pixel 300 dpi scan and installs it as `user://data_files/tes3/Morrowind-300.jpg`. Choosing a Morrowind Data Files folder plays the title music and shows menu or splash art in the launcher.
- Read TES4 numeric subrecord fields without `std::bit_cast`. Android NDK r25 provides `<bit>` but does not declare `std::bit_cast`, so those reads now copy the assembled little-endian bits.
- Improve TES4 NIF block alignment for Oblivion and Fallout 3, including skin partitions, Bethesda texture descriptors, and FO3 animation-controller fields. Synthetic alignment tests pass; stratified retail mesh samples convert 294/300 Oblivion and 300/300 Fallout 3 files, with remaining Oblivion gaps recorded in the milestone checklists.
- Record the beta refactor audit: one Sunder archive index, one NIF scene product, one Wraithguard preparation path for bake and streaming, and a Kagrenac-GX split into game generation, world management, and gameplay.
- Record the `dev-v0.1.5` alpha/beta split. Alpha keeps the current source tree. Beta will move the C++ modules under `kagrenac/` and split Keening and Sunder into subprojects that still produce `libkeening.a` and `libsunder.a`. `sunder-archive` owns `.bsa` files and loose Data Files. Fallout 3 and New Vegas stay on one TES4-family pipeline.
- Extend the synthetic TES4-family v104 BSA fixture to cover embedded-name prefixes for compressed, uncompressed, and empty payloads; reject mismatched embedded paths. Retail BSA compatibility and other flags remain unverified.
- Correct TES4-family QUST parsing: decode game-specific DATA, store signed stage and objective indexes, associate QSDT/CNAM journal entries with stages, retain objective labels/targets, and read SCRI/ICON; synthetic TES4/FO3/FNV fixtures pass. The installed Oblivion.esm structural scan typed 390 QUST records. Quest execution and embedded result scripts remain open.
- Correct TES4-family SCPT parsing: read SCHR counts/type from their defined offsets, retain the raw header and SLSD local metadata, load bytecode from SCDA, collect each SCVR once, and read SCRO FormID references. Synthetic TES4/FO3/FNV fixtures pass; script VM execution remains open.
- Correct TES4 dialogue decoding: Oblivion DIAL uses its one-byte DATA type, INFO uses the three-byte type/speaker/flags header and QSTI/TPIC links; Fallout DIAL flags and PNAM priority stay game-specific. Synthetic Oblivion dialogue fixture added; dialogue evaluation remains open.
- Decode FO3/FNV INFO's 16-bit flags separately from Oblivion's one-byte flag field; add synthetic Fallout DIAL flags/priority and INFO linkage/response checks. TRDT response metadata and dialogue execution remain open.
- Correct TES4 INGR to read weight from DATA and value/flags from ENIT; keep EFID FormIDs, raw EFIT bytes, and associated CTDA conditions instead of interpreting effect data as a numeric pair.
- Preserve Fallout creature sound groups from repeated CSDT/CSDI/CSDC blocks, including per-sound chance values.
- Decode TES4-family SPEL `SPIT` and ENCH `ENIT` headers and associate each EFIT payload and CTDA condition with its preceding EFID FormID; effect bytes remain raw until game-specific semantic fields are implemented. Synthetic parser fixtures cover all three family dispatch configurations.
- Parse TES4 ALCH `DATA` weight and `ENIT` value/flags correctly, retain Fallout addiction/consume references and raw paired EFID/EFIT payloads, and preserve icons and pickup/drop sound references. Synthetic Oblivion/FO3/FNV fixtures verify the distinct ENIT layouts; effect field interpretation and retail scans remain open.
- Fix TES4-family MISC parsing to decode the 8-byte value/weight payload instead of requiring a Morrowind-style 12-byte layout.

- Correct TES4-family BOOK parsing to decode the 10-byte flags/signed-skill/value/weight DATA and retain text, icons, script/enchantment, charge, and pickup/drop sound links. Oblivion/FO3/FNV synthetic fixtures pass; retail validation and book presentation remain open.
- Correct Oblivion CLOT parsing to read its 8-byte value/weight DATA and retain BMDT slots, gender-specific models/icons, enchantment charge, and script/enchantment links. The parser fixture verifies the payload boundary; retail validation and equipped clothing remain open.
- Decode selected Oblivion and Fallout ARMO fields with game-specific DATA layouts, Fallout DNAM armor rating/threshold, BMDT slot flags, gender-specific model/icon paths, and common repair/equipment/sound/script/enchantment links. Oblivion/FO3/FNV synthetic fixtures pass; retail validation and equipped actor rendering remain open.
- Decode selected Oblivion and Fallout WEAP fields using game-specific DATA layouts, Fallout DNAM/CRDT values, and FNV repeated WMI1 links. Synthetic Oblivion/FO3/FNV parser fixtures pass; retail validation and runtime weapon behavior remain open.
- Decode placed TES4 references' ownership (XOWN/XRNK), lock/key data (XLOC), enable parents (XESP), counts (XCNT), linked references (XLKR), targets (XTRG), emittance (XEMI), and record flags. Oblivion/FO3/FNV synthetic fixtures pass; retail FO3 records remain unaudited.
- Decode Fallout 3 ammunition identity, model/icon paths, speed, flags, value, clip rounds, and pickup/drop sounds; also decode FNV DAT2 projectile/weight/consumed-ammo fields and its script/effect links. Synthetic FO3/FNV fixtures pass; retail archives/plugins remain unaudited.
- Decode selected FO3/FNV CREA configuration, combat stats, SPECIAL values, faction memberships, inventory counts, spells, and creature-specific template/combat/body/sound links. Synthetic family fixtures pass; retail creature data and runtime actor behavior remain open.
- Decode game-specific Oblivion and Fallout 3 NPC_ records: Oblivion ACBS/DATA/AIDT and faction fields, plus FO3/FNV SPECIAL/DNAM skills, AI data, factions, and template/appearance links. Synthetic family fixtures pass; a filtered installed Oblivion.esm scan typed 2,482 NPC records. Actor construction, FaceGen, AI execution, and retail FO3 validation remain open.
- Decode TES4-family leveled-list entries for Oblivion and Fallout 3: support Oblivion's legacy 8-byte LVLO rows (implicit count and LVLD high-bit flag) plus FO3's explicit LVLF/LVLG and 12-byte LVLO fields. Synthetic parser coverage passes. A filtered scan of installed Oblivion.esm decoded 2,386 lists and 21,705 entries; nested list resolution, runtime selection, and retail FO3 verification remain open.
- Correct TES4 LAND field parsing: 33×33 signed VHGT gradients, 33×33 normals and colors, LTEX FormID texture tables, and BTXT/ATXT/VTXT layers. Preserve CELL/WRLD group ownership, inherit exterior coordinates, and index terrain by record, cell, and grid. Synthetic coverage passes for TES4/FO3/FNV; all 31,823 LAND records in the installed Oblivion master linked to their CELL coordinates/worldspaces.
- Decode TES4 WRLD fields from their real subrecords: parent/climate/water links, DATA flags, NAM0/NAM9 bounds, MNAM map coverage, ICON, SNAM music, and raw OFST. Extend FO3/FNV worldspace data with encounter zones, parent flags, LOD water, DNAM defaults, map offsets/icons, image space, ZNAM music, and water/canopy paths. Synthetic fixtures and an installed Oblivion worldspace scan verify the mappings.
- Extend TES4-family CELL semantics for FO3/FNV: distinguish DATA no-LOD-water from Oblivion force-hide-land, decode XCLC hide-land quad flags, the XCLL fog-power extension, multiple XCLR regions, water-noise textures, image spaces, encounter zones, climate, acoustic space, music, and ownership. Synthetic dispatch fixtures verify the shared FO3/FNV fields.
- Add game-specific TES4-family record headers: Oblivion keeps its 20-byte records and 20-byte GRUPs, while Fallout 3/New Vegas decode 24-byte records plus form-version fields and preserve the 24-byte GRUP stamp/tail. FO3/FNV synthetic dispatch fixtures now use the actual extended layout.
- Decode Oblivion CELL data from the documented TES4 subrecords: byte-sized DATA flags, signed 32-bit XCLC coordinates, 36-byte XCLL lighting, float XCLW water height, XCWT water type, XCLR region, and WRLD group ancestry. A synthetic parser fixture and a filtered installed Oblivion.esm scan verify the fields.
- Add a TES4-family load-order FormID resolver that validates MAST ordering and maps plugin-local master slots to canonical plugin/object identities. Synthetic and ESMReader integration tests pass; an installed Oblivion scan resolved 1,047,466 placement base references but found ten record IDs with undeclared slots in Oblivion.esm, so full master resolution remains open.
- Parse Bethesda NIF geometry fields in schema order, select schema alternatives using file/user/BS stream versions, and keep block offsets consistent between file and payload readers. A retail Oblivion `Oblivion - Meshes.bsa` sample now converts 178 of 200 selected NIF scenes; synthetic tests cover triangle strips, TES4 texturing fields, and Oblivion/FO3 Havok material conditions. Remaining retail failures keep broad TES4 NIF support open.
- Keep unsized Oblivion NIF blocks aligned: schema-skip controller bodies that are not NiKeyframeController or NiTransformController, read NiStencilProperty without the pre-10.0.1.2 flag word and with Draw Mode, honor NiBlendInterpolator manager-controlled conditions, prefer a leading zero dword on 10.0.1.2 blocks when the shifted parse succeeds, and read 10.0.1.2 HavokMaterial as a single uint. The same 200-mesh sample now parses 200 of 200; glTF export of those scenes is still unverified.
- Validate the TES4 record/GRUP walk against an installed Oblivion.esm and 10 official DLC ESPs using filtered record-body parsing; report selected records and cell-reference coverage while leaving full TES4 semantics and FormID/master resolution open.
- Parse TES4 BSA folder-name/file-record blocks and adjusted folder offsets in their archive order, then read the shared filename table. Real Oblivion scanning now indexes all 17 installed base/DLC archives (147,629 entries); five sampled NIFs extracted successfully. FO3 remains synthetic-fixture verified.
- Handle generic Gamebryo 10.0.1.0 un-sized NiNode blocks with leading dword alignment and omit the Bethesda-only node-effects field when the file has no BS stream header. Synthetic parsing verifies the recovered payload offset and root name; the current 200-mesh Oblivion sample remains 178 parsed, so broader legacy NIF alignment/layout support is still open.
- Decode TES4 BSA v103/v104 header fields, folder/file table integers, and hashes explicitly as little-endian values; TES4-format detection uses the same decoding.
- Parse Bethesda BSStreamHeader metadata and conditional export strings in modern NIF headers; expose the secondary stream version and verify synthetic Oblivion `20.0.0.5` and FO3 `20.2.0.7` headers. This validates header/block-table positioning only, not full scene decoding.
- Extend `nif.xml` block skipping to evaluate arithmetic/bitwise array lengths and aggregate integral arrays used as widths. A synthetic generic 10.0.1.0 NiTriStripsData fixture verifies UV-flag selection, zero-length strip tables, and exact block consumption; retail Oblivion coverage remains 178/200 in the current sample.
- Read TES4 plugin, record, and GRUP header integers explicitly as little-endian values, including FormIDs, flags, sizes, and labels; probe and filtered-load header sizes use the same decoding. Add parser assertions for TES4 header size, compressed flags, and FormID.
- Accept TES4 BSA entries with zero payload bytes at the archive end while continuing to reject nonempty out-of-bounds or overlapping payloads.
- Decode typed TES4 integer and float fields as explicit little-endian values, independent of host byte order.
- Validate the declared uncompressed size of zlib-compressed TES4 plugin records and decode that size as little-endian; add valid and malformed compressed-record fixtures.
- Correct Fallout 3's TES4-family game context to expect BSA v104, and add a synthetic FO3 v104 extraction fixture covering zlib-by-default data plus a per-file compression override.
- Keep assert-based test setup and checks active in Release builds, align the Wraithguard smoke test with the documented export layout, and fix Godot script typing and EditorPlugin unique-name references exposed by Android export validation.
- Improve TES4 BSA extraction for Oblivion and Fallout 3 archives: honor the per-file compression toggle, strip the compressed-size prefix before zlib decoding, and safely skip verified embedded path prefixes in v104 archives. Real-install and fixture verification remain outstanding.
- Parse TES3 NPC and creature AIDT combat/social values and AI_W, AI_T, AI_F, AI_E, and AI_A packages using their binary layouts, including idle chances, repeat flags, target IDs, and destination cells; serialize the new NPC fields for portable JSON round trips.
- Separate touch-only Pause and gameplay-screen buttons into their own editable `TouchHUD` scene; keep the shared HUD's minimap available as a map shortcut and leave desktop/controller access in the main HUD/menu/input paths.
- Allow touch joystick movement and action buttons to receive independent simultaneous touches; add Attack/Cast touch controls and a future equipment-icon update hook. Move Debug clear of the location notice, size location cards for wrapped text, and add a timed notification stack with quest/health notification entry points.
- Plan the v0.1.5 Sunder split into focused mesh, image, archive, and video libraries with header/version autodetection, per-module completion evidence, and no Keening game-ID dependency. Add candidate/release gates for Morrowind installation streaming and excluding proprietary game data/assets from artifacts.
- Add optional sun shafts (god rays) to the enhanced sky, with a separate saved setting and a low-bandwidth sky-shader implementation.
- Add a Load Game entry to the title menu that opens the existing save browser.
- Add an in-game book reader with scrolling text and a close button, using parsed TES3 BOOK text.
- Add a Debug View weather cycle for testing each TES3 weather type.
- Add an in-game Wait panel with adjustable hours and direct waits to night/morning; elapsed time updates the world clock, weather-day roll, and day/night lighting.
- Add an explicit debug weather selector for all ten TES3 weather presets.
- Replace the broken screen adjustment shader with a color-preserving toon pass using lifted shadow bands, subtle outlines, and a low-cost four-sample edge pass. Underwater camera tint and a below-surface water color treatment are included; visual tuning still needs a device screenshot.
- Drive sun elevation from game time and sunrise/sunset values, read Morrowind's active WeatherINI color profile where available, and vary seasonal azimuth and weather-dependent intensity/color. TES4-family sunrise/sunset falls back to game GMST values when present.
- Inspect the installed Better Bodies.esp (192 BODY overrides): its race/gender body records point many body slots at one shared skinned NIF, unlike vanilla's distinct part NIFs. Wraithguard now emits duplicate model paths once per actor so these complete-body replacements are not stacked repeatedly. The Godot NIF path still needs skin binding and per-slot visibility for correct animation and armor coverage.
- Render exterior and interior minimaps from the live 3D world, cull actors and small pickup items from the map camera, and overlay destination door markers in both modes.
- Resolve TES3 light marker NIF placements to Godot point lights; identify `EditorMarker.NIF` as the model referenced by vanilla `Sound_*` activators, use a small generated red Debug View dot instead of assuming `sound_dummy00.nif` is the marker, and avoid playing one-shot sounds on cell load.
- Restrict world collision to NIF collision geometry, doors/transitions, actors, and explicit collision-marker records; remove the extra synthesized door arrow so placed DoorMarker references control their own position and orientation. Snap player placement to nearby ground after the physics world updates.
- Show lock level in the crosshair details for locked doors and containers; track Find Key and Find Enchantment minimap reveals as planned spell effects.
- Append parsed TES3 ESS records after the selected plugin layers, auto-select referenced plugins that are present, and report missing save dependencies while continuing without them.
- Move the book reader layout into an editable `.tscn` scene.
- Catalog TES3 marker NIFs from installed Morrowind BSA files and verify their use against vanilla ESM records. Keep PGRD/PathPoint-to-navigation-mesh generation planned for the NPC navigation milestone.

- Fix `.km` sidecar path construction and move TES3 world-cache discovery and serialization from `runtime.cpp` into `runtime_cache.cpp`.
- Split the Godowind EditorPlugin into prebuilt Game/Data and Scene Builder docks; CELL records can be baked as project `.tscn` scenes, and the full Morrowind load-order rebuild writes `data_files/<game_id>/Kagrenac.km` plus CELL scenes.
- Prefer readable project `res://data_files/<game_id>/*.km` and runtime `user://data_files/<game_id>/*.km` world files and baked loose assets, with source ESM/BSA data as fallback.
- Request native platform file dialogs for game, save, debug, terrain, and map file selection; defer Android storage guidance until game data is scanned or loaded instead of requesting runtime permissions at launcher startup. Godot 4.3's Android picker fallback remains until the engine/API is upgraded to 4.4+.
- Add an independent optional terrain ground-coverage shader test with procedural grass tufts and sparse dandelion blooms; keep material-tinted dust controlled separately.
- Fix Godot 4.3 GDScript type inference in the interior NorthMarker direction and weather-sky texture lookup.
- Version the next Android debug APK from Godowind app version `0.3.1` (`Godowind-0.3.1.apk`, Android version code 2) instead of Kagrenac-GX's library version, and retain validation that the APK contains its GDExtension descriptor, arm64 library, and FFmpeg dependency.

- Parse vanilla TES3 ESS player level, class, live attributes, cell/grid, and
  saved transform; add a launcher Load Selected Save action that loads the
  selected plugin world and places the player at that saved location. Begin a
  reusable TES3 character creation profile/catalog framework.
- Use a generated Debug View dot for sound markers rather than assuming the
  female-body-path `sound_dummy00.nif` is a sound marker; avoid duplicate door
  arrows and derive interior minimap north from the cell's NorthMarker.
- Rework the enhanced sky with correctly oriented equirectangular cloud mapping,
  layered weather clouds, thunderstorm flashes, and Morrowind nebula textures
  loaded from the selected Data Files/BSA. Add separate cloud and terrain
  detail options; reduce and raise the candle flame billboards.
- Route crosshair targeting through explicit interactable collision layers so
  furniture collision does not hide selectable misc items. Expose placed
  container/activator inventory records in the Inventory screen, add Use/Jump touch
  icons, and refresh the bronze-and-parchment touch control styling.
- Increment the Godowind Android package output to `Godowind-0.1.1.apk`.
- Restrict crosshair information to inspectable items, containers, actors,
  creatures, doors, and activators; make the popup responsive to viewport size
  and content height. Tune cel shading toward saturated color bands, lifted
  blue-violet shadows, and softer navy outlines.
- Classify TES3 editor-marker references by purpose, supply known Construction Set marker model fallbacks, and keep their visuals in Debug View. Resolve item ITEX icons through loose files and mounted BSAs for the crosshair popup.
- Link DIAL topics to their INFO records and QUST records to journal entries; parse `NNAM` links and expose MWScript parsing for standalone scripts and INFO result fragments.
- Add touch HUD icons and a bottom-center Inventory/Player/Spells navigation row, a top-left pause icon, gamepad stick and action support, and clearer crosshair item details with debug-only metadata and stolen-item coloring.
- Replace the placeholder gameplay pages with a columned inventory view and live player-stat lists. Inventory contents, equipped models, and spell collections still need runtime support before those lists and 3D previews can show game data.
- Add a launcher Build tab to export the selected TES3 load order to a merged
  `Kagrenac.km`, bake CELL and terrain scenes into runtime data, and clear the
  `user://data_files` cache with confirmation.
- Show an interior top-down minimap, keep touch HUD cards compact, hide the HUD
  when returning to the launcher, and filter Morrowind NIF editor markers.
- Keep runtime-only Godot bakes in per-game `user://data_files`, while EditorPlugin
  media, terrain, and Keening load-order bakes go into `res://data_files/<game_id>`. Add a CLI/TUI
  setting and desktop GUI folder picker for the output `data_files` root, with
  command-line exports separated beneath that root by game id.
- Request Android shared-storage permissions before showing the launcher, explain
  the All files access setting when required, and use filesystem access for every
  game, archive, paper-map, and terrain folder picker.
- Place time and weather at the HUD's top-left and the minimap at its top-right;
  show the current cell and region briefly after a location transition.
- Encode Kagrenac world containers with fixed little-endian numeric fields for
  stable cross-target baking, and include the Godowind component version in
  generated Android APK filenames.
- Load HUD icons from the imported atlas, map TES3 day phases to their proper
  icons, and keep the clock and weather cards legible on touch layouts.
- Move the world map into its own full-screen layer, source cell colors and
  door destinations from parsed ESM data, reveal visited cells with local fog
  state, and let the minimap open the map on touch devices.
- Add an optional paper-map scan viewer that accepts a local image, enlarge
  Android file-picker controls, keep launcher tabs inside the safe viewport,
  and hide the Fullscreen setting on Android.
- Add mutually exclusive Inventory and Player screens to the pause and touch
  interfaces, and correct responsive loading-screen orientation handling.
- Add a Godot UI smoke test for touch layout, map data and closing controls,
  gameplay-screen tabs, and minimap activation.

- Add `godowind-export-linux`, `godowind-export-android`, and
  `godowind-export-web` configure/build presets for complete package exports;
  each reuses its platform extension build directory.
- Replace the launcher’s game-folder picker with direct `Morrowind.esm` or
  `Oblivion.esm` selection, validate TES3/TES4 headers, and derive the Data Files
  path from the verified master. Apply the same validation during startup discovery.
- Tokenize MWScript statements with source columns and report malformed
  assignments, empty elseif conditions, and mismatched script names.
- Preserve TES3 actor script attachments and expose effective object scripts
  and their source in the Godowind inspection panel.
- Decode Oblivion SCRI attachments on more typed object and actor records.
- Resolve Oblivion placed references after indexing their parent cells, even
  when a child group precedes its CELL record.
- Extend the optional environment shaders with animated fire, water ripples,
  terrain grass detail, and tapered rain streaks.

- Preserve TES3 LAND height trailer bytes in typed JSON round-trips.
- Validate BSA signatures and versions before reporting supported formats.
- Resolve TES3 cell content against the requested world when it is passed an
  index built for another world.

- Cache Linux and Android FFmpeg and compatible Godot C++ archives by target
  platform, and install linkable products into the corresponding app prefix.

- Configure, build, and reuse desktop and Android FFmpeg bundles from CMake.
  The shell entry points are optional shortcuts.

- Stage Godowind packages directly from the current build and reuse completed
  FFmpeg bundles and compatible desktop compiler outputs in CI.

- Share FFmpeg bundles across compatible desktop and Android presets, share
  Godot binding sources, and document dependency sources and licenses.

- Populate the game selector during launcher startup, restore or discover local
  Data Files paths, and refresh Android storage access when returning from Settings.

- Make `scenes/launcher.tscn` the app entry point, move the 3D runtime into
  `scenes/tes3_world.tscn`, and remove the in-app terrain-preview action.
- Adapt the launcher to compact viewports, showing plugin details as a
  full-screen panel instead of squeezing the desktop two-column layout.
- Move the existing location, world-status, and debug HUD into a reusable
  scene with a dedicated widget layer for future HUD components.
- Add an outdoor minimap that shows loaded TES3 exterior cells and the player's
  position and heading.
- Add a pausing TES3 world-map overlay showing exterior cell coverage, with
  keyboard and touch controls.
- Add a prominent **Return to Game** map control and remove overlapping touch
  controls while the world map is open.

- Add a `godot-termux` preset that builds the Android arm64 Godowind extension
  with the Android NDK, keeps Godot 4.3 `godot-cpp`, and stages the editor
  project under `_godot` for use with the Android Godot Editor.

- Fix the native `cli-termux` preset to override Termux's Android cross-target
  compiler environment. Termux CLI builds now configure as Linux host builds;
  the `godot-android` preset remains the explicit Android NDK build.
  Fix a filesystem path iteration loop for Termux's libc++ implementation.

- Add separate Clang desktop CLI and Godot presets. The Android NDK preset
  already uses its target Clang toolchain.

- Improve Android movement controls with a floating virtual stick anchored at
  the bottom-left when idle, analog speed response, a dead zone, FreeCam
  movement and vertical controls, and a touch button to exit FreeCam. Add a
  Morrowind ash-wood, brass, and parchment visual theme as the first step toward
  game-specific touch-control skins. Add buffered jumps so a jump pressed while
  running survives a physics-frame boundary, and reduce FreeCam movement speed.
  Keyboard movement remains compatible.

- Add a cross-platform launcher Debug Menu for plugin-header, BSA, DDS, and
  video testing. Scan installed BIK files, convert them through the runtime,
  and play/stop OGV output behind the launcher UI. Add an explicit path-apply
  action and clearer Android all-files access guidance for the filesystem picker.

- Add the `v0.1.5` modularization and Workshop milestone plan, plus focused
  Keening, Sunder, and Wraithguard audit checklists. Record the remaining TES3
  terrain and character verification work separately from completed CI tests.
  Include a repository-wide `_docs` and Doxygen pass with validated GitHub Pages
  publication in the milestone gates.

- Refresh the Keening verification log to remove stale working-tree labels and
  record the passing beta CI evidence for the TES4 parser regression.

- Sign local Android debug exports with a reusable ignored keystore, and run
  beta branch CI as Debug with tests enabled. Fix workflow build paths to match
  platform-scoped CMake presets and verify APK signature, alignment, package ID,
  and bundled arm64 libraries before publishing artifacts.

- Bootstrap pinned FFmpeg/Theora bundles for Godot Desktop and Android presets.
  Link desktop static libraries and stage Android `libffmpeg.so` for BIK
  conversion. The desktop CLI can still select the system `ffmpeg` executable.

- Android startup now downloads the pinned Sunder `nif.xml` schema to `user://nif.xml`, verifies its SHA-256 before installation, reuses a verified cache offline, and blocks mesh-loading entry points until a first download succeeds. Sunder exposes a portable runtime schema-path override for embedders.

- Keep the TES3 base plugins in the required `Morrowind.esm`, `Tribunal.esm`,
  `Bloodmoon.esm` order in runtime load orders and include all installed base
  plugins in the default Morrowind selection.

- Add optional Godot shader groundwork for water, terrain blending and ground
  cover, sky and weather effects, screen adjustments, and cel shading. Expose
  shader previews and enhanced-environment controls in Options. Shader coverage
  and visual/device behavior remain to be verified in the Editor and on target
  hardware.

- Keep the launcher game selector and filesystem folder pickers available when
  the optional GDExtension is unavailable. Make install-path entry and save
  folder selection persist and rescan consistently.

- Remove renderer backend controls that cannot take effect in an exported app;
  simplify and scroll the options UI, compact the pause menu, and preview shader
  changes immediately. Move screen color/cel adjustments to a canvas overlay and
  make the enhanced water and sky toggle restore default materials when disabled.

- Remove manual cell-coordinate controls from gameplay options, make exterior
  load radius apply to streamed and door-transition cells, and add pause-menu
  Debug Options for markers, FreeCam, HUD visibility, and runtime diagnostics.

- Put CMake compile trees under `_build/<platform>/<preset>`, install platform
  libraries and binaries under `_prefix/<platform>`, move build scripts under
  `scripts/`, and keep Godot exports under `_app/godot-<platform>`.
- Remove the Android FFmpeg prebuilt download from CMake. Android now requires
  Kagrenac's locally built FFmpeg library; native desktop uses system `ffmpeg`.

- Fix TES3 LAND height decoding by reading the 65x65 signed VHGT deltas directly
  after the 4-byte height offset, restoring terrain heightmaps.

- Resolve a player profile from the effective race, class, and birthsign, using
  the race's male or female attributes, height, weight, and skill bonuses.
  Birthsign ability effects and derived health, magicka, and fatigue remain open.

- Reuse parsed BSA directories for later asset reads, and index TES3 cells,
  lights, sounds, creatures, and activators so cell loads do not scan the full
  plugin for every reference. Record-type queries also use one index instead of
  scanning every stored record.

- Remove obsolete host-side console integration references and keep console SDK
  claims scoped to verified platform builds.

- Separate build dependency resolution and artifacts by target platform, prevent
  host FFmpeg/Raylib from leaking into cross-build links, and add tagged Web
  package builds alongside Linux and Android. Version-tag releases are gated on
  the commit being present in `dev`, keeping release promotion off `main`.

- Avoid the Android start-game crash at BIK preparation by skipping native BIK
  conversion in the Android start/title flow and continuing without cinematic
  playback. Add a Wraithguard KF preparation and NIF-node binding interface,
  preserve KF asset provenance, and export referenced `.kf` files as glTF during
  Godot baking. Android FFmpeg repair, full NIF/KF controller coverage, direct
  skeleton animation baking, and runtime playback remain open.

- Audit Keening against the installed Morrowind, Tribunal, and Bloodmoon masters:
  all 79,069 records dispatched through TES3 semantic handlers, and all three files
  round-tripped byte-for-byte. Add TES4 `XXXX` handling, retain TES4 header and GRUP
  ancestry, interpret GRUP labels by group type, and accept explicit Oblivion/FO3/FNV
  identity hints. Update the internal KPLG container to version 2 to retain group
  context. Synthetic TES4 and filtered Oblivion.esm/Knights.esp/DLCFrostcrag.esp
  checks pass, and the full desktop CTest suite passes 15/15. A full in-memory
  Oblivion.esm load exceeded this environment's practical resource budget; broad
  TES4 semantics and all TES4 writing remain open.

- Improve New Game startup by prefetching only the prison ship cell while the intro
  plays and deferring exterior terrain work until the player reaches an exterior.
  Cell transitions and exterior streaming now report asset-prefetch progress on the
  loading overlay.
- Fix the pause menu's debug clock access so the menu opens reliably, and resolve
  Morrowind sound effects through Wraithguard's case-insensitive record lookup. Set
  spatial audio positions after adding players to the scene tree, and report missing
  or unreadable sound assets with actionable diagnostics.
- Desktop build, 15 CTest cases, pause-menu smoke check, and a vanilla BSA sound
  resolution smoke check passed. Android APK export and signature verification
  passed; on-device behavior still needs user testing.
- Replace the plain HUD labels with framed location and world-status cards, including
  a custom weather icon atlas, day/dawn/dusk/night indicators, and Morrowind date/time.
  Add snow and blizzard to weather selection so their existing runtime effects and
  new HUD icons can be reached. Godot scene and HUD icon smoke checks passed; visual
  testing in the Editor remains pending.

- Continue the TES3 world-generation milestone. See
  [`WORLD_GENERATION_AND_MODULAR_BUILDS.md`](_docs/WORLD_GENERATION_AND_MODULAR_BUILDS.md)
  for its current scope and status.
- Consolidate project documentation around `_docs/milestones/ROADMAP.md`,
  correct build-directory guidance, and record component-specific next gates.

## v0.1.1 — 2026-12-06

At the time of tagging, `v0.1.1` captured the `dev` state after the v0.1.0
development milestone and included the following updates:

- Set Godot's Android renderer override to Compatibility (OpenGL) as a test for the
  gray-only rendering reported on a Samsung A17 5G. The APK builds; device verification
  is still needed.
- Document that Godowind loads MP3 and supported PCM WAV audio directly from loose
  files and BSA streams. Audio baking copies the original files without conversion.
- Document the Android BIK limitation: the embedded FFmpeg fallback emits MP4, while
  this Godot 4.3 project uses `VideoStreamTheora` for OGV playback.
- Add CI packaging for Linux and Android. The `dev` debug package workflow and the
  repository build workflow passed for this commit; the Android debug APK is available
  from the [GitHub Actions run](https://github.com/TopherLee513/kagrenac/actions/runs/47675134240).

**Release status:** the tag is pushed, but GitHub did not publish a v0.1.1 Release.
The tagged package workflow needs the repository secrets `ANDROID_RELEASE_KEYSTORE_B64`,
`ANDROID_RELEASE_KEY_ALIAS`, and `ANDROID_RELEASE_KEY_PASSWORD` to sign its release APK.

## v0.1.0 development milestone — 2026-12-05

This was assembled on `dev-v0.1.0` and later promoted into `dev`; no `v0.1.0` tag
was created. It established the first versioned development baseline across the
libraries and the Godot runtime.

- Keening gained the initial structural MWScript parser and expanded TES3 plugin,
  load-order, and save-metadata foundations.
- Sunder and Wraithguard gained clearer format, asset-resolution, provenance, and
  portable-content ownership boundaries. The optional Godot adapter stages resources
  and scenes for Godowind.
- Godowind added Morrowind world streaming, player/world exploration foundations,
  exterior day/night and weather groundwork, animated interior door activators,
  sound emitters and footsteps, and pause/debug UI.
- The editor gained terrain baking and media copy/conversion workflows. CMake gained
  Godot desktop, Android, and Web export targets; Linux and Android debug packages
  were exercised, while Web and device checks remained open.
- Android renderer options and touch controls were added. Their on-device graphics
  and input behavior remained an explicit verification item.
- Console and portable library presets were documented and exercised where local
  SDK/toolchain support allowed. Wii U libraries and a downstream link were verified;
  console hardware execution and several target toolchains remained open.

See the [roadmap](_docs/milestones/ROADMAP.md), [Morrowind checklist](_docs/milestones/MORROWIND.md),
and [platform checklist](_docs/milestones/PLATFORM_SUPPORT.md) for evidence and remaining
gates. This development milestone did not complete feature support for Morrowind,
Oblivion, Fallout 3, or Fallout: New Vegas.

## Earlier project milestones

These pre-release entries capture the major stages before versioned development
milestones. They are summaries, not claims of complete format or game support.

### 2026-12-04 — Portable and platform build groundwork

- Split portable libraries from Godot-specific builds and added game-specific TES3
  and TES4 presets.
- Verified portable builds and a Wii U library/downstream consumer link; documented
  PS3, nxdk, and other console SDK limitations.
- Recorded dependency provenance and the remaining NifTools schema licensing review.

### 2026-12-03 — First Morrowind exploration loop

- Streamed exterior cells and terrain around the player, resolved world references,
  and added collision, lights, and sound emitters.
- Added early player control, actor state, plugin-header display, title-video flow,
  persistent display/audio settings, and animated interior doors.
- Continued the world-generator prototype with additional meshes and lights.

### 2026-12-02 — Runtime and library separation

- Separated Wraithguard's portable content model from its Godot adapter and connected
  Keening plugin data and Sunder asset access to the Godot runtime.
- Added the first TES3 world-streaming path and console compilation groundwork.

### 2026-11-30 — Godot world prototype

- Loaded the Imperial Prison Ship, added cell transitions, and rendered textured
  terrain with collision. Added licensed font assets with their license files.

### 2026-11-28 — Format and asset tooling baseline

- Established working Morrowind ESM/ESP and BSA paths, archive extraction, DDS/TGA
  to PNG conversion, BIK to OGV conversion, and initial NIF/KF to glTF conversion.
- Recorded that the repository needed architectural cleanup and broader validation.

### 2026-11-25 — Repository initialized

- Created the initial Kagrenac repository and toolchain structure.
