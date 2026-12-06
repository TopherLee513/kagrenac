# Kagrenac roadmap

Use accepted predecessor branches; never directly push to main. When the user has authorized hands-off sequential work, report each completed branch and continue to the next isolated child after its gate. ReXGlue is host-side recompilation, not a native Xbox 360 toolchain.

## Branch and version policy

- Child feature branches start from the latest accepted milestone branch, not a stale `dev` tip. Merge only after the required build and tests pass; finish and push each predecessor before starting potentially conflicting work.
- Merge a completed milestone to `dev` as requested. `dev` uses patch releases (`0.0.1`, `0.0.2`, …); record the tag and verification evidence in the milestone log.
- `main` is reserved for major feature milestones (`0.1.0`, `0.2.0`, …). Do not merge any branch into `main` unless the user explicitly changes that instruction.
- The user authorized the current branch switches, commits, pushes, and milestone merges in this project conversation. Do not ask for the same permission again for those operations.

## `v0.1.0` candidate

- [x] Create `dev-v0.1.0` from the latest `dev` tip (`358b2c5`).
- [x] Merge `milestone/gameplay-runtime-tes3`, which already contains the architecture audit, Godot export targets, interaction/debug fixes, audio, pause menu, and streaming optimization.
- [x] Merge `feature/android-rendering-touch` after host-side Godot smoke checks and CTest passed; Android on-device lighting and touch validation remain a release gate.
- [x] Push the candidate branch for review/build testing.
- [x] Candidate desktop Godot build/staging and test gate: Godot 4.3 project staged; mobile-controls, editor-dock, door-activator, and headless startup checks passed; CTest 15/15 passed, including the MWScript parser.
- [ ] Run the complete clean-build/platform matrix (Android APK/device, Linux package, Emscripten/Web, and available console SDKs); record actual results below.
- [ ] Resolve documented licensing/provenance blockers and confirm package obligations before tagging a public release.
- [ ] Promote to `dev` only after the candidate stability review. Create `v0.1.0` and merge to `main` only as the explicit release step. No merge to `dev` or `main` has occurred.
- [x] Start `feature/mwscript-parser` from the accepted candidate after the capability docs landed; first structural parser stage has a focused CTest. Keening owns source parsing/editing and TES3 record writing; Wraithguard owns portable execution semantics; Godowind is a host adapter. Compilation, execution, and translation remain later validated phases.

## Library capability checklists

- [Keening](KEENING.md): plugin/save parsing, load-order semantics, editing/writing, JSON/binary interchange, and MWScript syntax.
- [Sunder](SUNDER.md): archive and loose-file access, asset decode/conversion, provenance, and dependencies.
- [Wraithguard](WRAITHGUARD.md): portable content joining, Godot resource/scene baking, and runtime/cache contracts.

These evidence-based checklists distinguish tested support from goals; release completeness is not inferred from a file extension or successful compile alone.

### `dev-v0.1.0` verification log

| Candidate commit | Build/test evidence | Gate still open |
|---|---|---|
| `44af550` | `godot-desktop` target `godowind_project` staged `_godot`; Godot 4.3 smoke scripts `mobile_controls_smoke.gd`, `editor_dock_smoke.gd`, and `door_activator_smoke.gd` passed; headless project startup passed; `ctest --preset godot-desktop` 15/15 passed | Android device graphics/touch/audio/storage; candidate APK rebuild/install; clean Linux export; Emscripten/Web; console SDKs; NifTools provenance and FFmpeg redistribution review |

## Branch sequence

- [x] `feature/wraithguard-engine-neutral` (PR #1, merged in `c1e4ab5`)
- [x] `fix/platform-builds` (desktop and Godot desktop suites pass; Wii U archives and downstream link pass; hardware and Xbox/PS3 toolchain limitations remain documented)
- [x] `feature/platform-and-game-modularization` (TES3-only and TES4-only library presets; 8/8 and 7/7 tests pass)
- [x] `feature/platform-xbox360-rexglue` (SDK feasibility reviewed; no native Xbox 360 toolchain claimed)
- [x] `feature/editor-dock-expansion` (scrollable Game & Load Order tab; headless Godot dock smoke check and 12/12 CTest pass)
- [x] `feature/editor-terrain-baking` (Terrain tab, region preview and compressed per-grid ArrayMesh bake; smoke check and 12/12 CTest pass; real-game visual parity remains open)
- [x] `feature/runtime-audio` (cached TES3 sound-record playback, footstep hook and local animated-door sounds; desktop target, 14/14 CTest and Godot parse checks pass; audible output remains to verify)
- [x] `feature/pause-menu` (Escape/controller Start, pause/debug UI, options return path and safe quit; 14/14 CTest and headless Godot startup pass; Save/Load are explicit placeholders)
- [x] `feature/architecture-audit-docs` (end-to-end responsibilities, cache plan, platform/export gaps, flow image, Codex implementation prompt, and updated library/runtime READMEs)
- [x] `feature/godot-export-targets` (Linux package and signed Android debug APK verified, including both Android native libraries; Web package target defined but still awaits Emscripten validation)
- [x] `feature/tes3-world-streaming` (worker skips already-decoded meshes and prefetches uncached LAND texture bytes; main-thread scene construction and hitch measurements remain open)
- [x] `feature/android-rendering-touch` (Mobile Android renderer default, interior light floor, renderer preference UI, virtual stick/look/jump/use/pause controls; Android APK and host smoke tests pass, device visual/input validation pending)
- [x] `feature/mwscript-parser` initial stage (Keening structural parser for TES3 script/control blocks and basic diagnostics; focused CTest passes; compilation/interpreter remain open)
- [x] `feature/editor-media-pipeline` (loose/BSA media copy plus Sunder-backed DDS-to-PNG and BIK-to-OGV options; real-video verification, provenance, and Godot import validation remain open)
- [x] `feature/tes3-world-completion` (interior door state persists across cell unload/reload in runtime memory; durable save/load remains open)
- [x] `feature/tes3-door-activators` (debug `U` unlock, interior open/close animation, destination transition ordering, and runtime state persistence across cell reloads; durable save writing remains open)
- [ ] `feature/tes3-character-system` (in progress: Wraithguard actor definition/state and effective RACE/CLAS/BSGN/FACT/SKIL lookup; player birthsign/gender, gameplay calculations, and Godowind spawning remain)
- [ ] `feature/tes3-character-rendering`
- [ ] `feature/tes3-inventory-system`
- [ ] `feature/player-controller`
- [ ] `feature/player-interface`
- [ ] `feature/navigation-maps`
- [ ] `feature/tes3-combat-magic`
- [ ] `feature/tes3-ai-dialogue`
- [ ] `feature/tes3-scripting-quests`
- [ ] `feature/tes3-save-system`
- [ ] `feature/tes3-completion`
- [ ] `feature/editor-record-editing`
- [ ] `feature/editor-asset-editing`
- [ ] `feature/editor-plugin-tools`
- [ ] `feature/editor-construction-set`
- [ ] `feature/tes4-foundation`
- [ ] `feature/tes4-gameplay`
- [ ] `feature/tes4-completion`
- [ ] `feature/fo3-foundation`
- [ ] `feature/fo3-gameplay`
- [ ] `feature/fo3-completion`
- [ ] `feature/fnv-foundation`
- [ ] `feature/fnv-gameplay`
- [ ] `feature/fnv-completion`

## Future independent branch

- [ ] `feature/platform-xbox360-native`

## Checklists

- [WRAITHGUARD_ENGINE_NEUTRAL](WRAITHGUARD_ENGINE_NEUTRAL.md)
- [PLATFORM_SUPPORT](PLATFORM_SUPPORT.md)
- [XBOX360_REXGLUE](XBOX360_REXGLUE.md)
- [GODOWIND_EDITOR](GODOWIND_EDITOR.md)
- [MORROWIND](MORROWIND.md)
- [CONSTRUCTION_SET](CONSTRUCTION_SET.md)
- [OBLIVION](OBLIVION.md)
- [FALLOUT3](FALLOUT3.md)
- [FALLOUTNV](FALLOUTNV.md)
- [FEATURE_BRANCH_GATE](FEATURE_BRANCH_GATE.md)

## Prompt for resuming development

> Read AGENTS.md, this roadmap, the checklist for the next feature, and FEATURE_BRANCH_GATE.md. Inspect the working tree, local and remote branches, and merge history. An unchecked item may already have shipped. Identify the latest accepted base and record its commit. Preserve unrelated local edits.
>
> Resume the first unfinished branch in the sequence above. Reproduce the current behavior through its normal entry point, implement one feature, and verify it against the matching checklist. For a platform branch, use the target SDK and distinguish configuring, compiling, linking a consumer, and running on hardware. Record the first failing command and diagnostic for any stage you cannot verify.
>
> Keep plugin parsing and native writing in Keening, archive and asset conversion in Sunder, and portable gameplay data in Wraithguard. Reuse that work in Vivec and the Godot adapter. For editor baking, exercise the dock with loose files and archive inputs. For gameplay changes, verify the data model before connecting the controller or player interface. Use redistributable fixtures for automated tests.
>
> Update the relevant checklist with commands, results, and remaining work. Review the diff, commit the scoped changes, push the feature branch, and stop for review before advancing to its successor.

> Do not merge any feature into `main`. Keep the accepted development base and feature branches available for review and for building from Termux. Before running Git commands that change branches, create commits, push, or merge, request the user's permission. Never push or merge without that approval.

## Work from the current development session

- [x] Complete `fix/platform-builds`: document compiler, SDK, C++20, exception, zlib, and host-runtime blockers. Wii U libraries and a downstream PowerPC ELF link have been verified; hardware execution remains open.
- [x] `feature/tes3-door-activators`: debug-mode `U` unlocks the looked-at lock; local door activators animate and retain state across cell reloads; destination doors transition immediately without animation/state. Updated Godot smoke coverage is present; runtime verification is pending.
- [ ] Full loader review from Keening/Sunder through Wraithguard/Godowind, covering responsibility ownership, duplicate work, asset precedence, formats, diagnostics, performance measurements, and stream/bake parity. Follow [_docs/LOADER_REVIEW.md](../LOADER_REVIEW.md).
- [x] Ensure `godot-desktop` and `godot-android` stage all required companion libraries and dependencies into the repository's `_godot` GDExtension project, including FFmpeg where supported. Linux package and Android debug APK export passed, and the APK contains both native libraries. Validate Godot Editor support on Android on-device.
- [ ] Validate the Emscripten library and Godot Web build presets, their exact export requirements, threading, memory, and browser file access.
- [ ] Plan and verify console dependency ports per SDK. Compare SDL2 and raylib feasibility on PC first, then Wii, Wii U, PS3, original Xbox, and Xbox 360. Keep console libraries installed under `_app/<preset>`.
- [ ] Evaluate Sunder schema provenance and replace or obtain compatible rights for the NifTools schema and generated declarations before redistributing them. Preserve the rule that OpenMW, NifSkope, and NifTools projects may be consulted as references only. Do not copy their implementation code.
- [ ] Implement and test Godowind editor dock, terrain baking, and media-copy/convert workflows using the editor checklist.
- [ ] Continue Morrowind character data, NPC and player rendering, inventories, controller input, HUD, player screen, and local/world maps in the branch order above.
- [ ] Develop the planned cross-game asset/plugin GUI after its standalone Wraithguard-backed viewer/export pipeline and game-specific TES3/TES4/FO3/FNV milestones are defined.
