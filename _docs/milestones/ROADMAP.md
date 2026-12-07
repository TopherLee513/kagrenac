# Kagrenac roadmap

Use accepted predecessor branches; never directly push to main. When the user has authorized hands-off sequential work, report each completed branch and continue to the next isolated child after its gate. ReXGlue is host-side recompilation, not a native Xbox 360 toolchain.

## Branch and version policy

- Child feature branches start from the latest accepted milestone branch, not a stale `dev` tip. Merge only after the required build and tests pass; finish and push each predecessor before starting potentially conflicting work.
- Merge a completed milestone to `dev` as requested. `dev` uses patch releases (`0.0.1`, `0.0.2`, …); record the tag and verification evidence in the milestone log.
- `main` is reserved for major feature milestones (`0.1.0`, `0.2.0`, …). Do not merge any branch into `main` unless the user explicitly changes that instruction.
- The user authorized the current branch switches, commits, pushes, and milestone merges in this project conversation. Do not ask for the same permission again for those operations.

## `v0.1.0` development milestone

The `dev-v0.1.0` candidate was assembled and later promoted into `dev` in the
`v0.1.1` cycle. No `v0.1.0` tag or GitHub Release was created. Its completed work is
summarized in [CHANGELOG.md](../../CHANGELOG.md); its remaining feature work is tracked
in the checklists below.

- [x] Create `dev-v0.1.0` from the then-current `dev` tip (`358b2c5`).
- [x] Merge the TES3 runtime milestone, Android renderer/touch work, and initial
  structural MWScript parser.
- [x] Pass the Godot 4.3 host project/staging checks and CTest suite (15/15 at the
  candidate gate).
- [ ] Complete the outstanding clean-build/platform matrix (Android device, Web,
  available console SDKs) and licensing/provenance reviews.
- [x] Promote the accepted candidate into `dev` as a development baseline. This did
  not merge anything into `main`.

## `v0.1.1` development release

- [x] Create and push `dev-v0.1.1` from the latest `dev`, merge the Android renderer
  trial, fast-forward `dev`, and push tag `v0.1.1` (commit `553cd3f`).
- [x] Set the Android renderer override to Compatibility (OpenGL) for the reported
  gray-screen investigation; local Android arm64 extension/APK export succeeded.
- [x] Pass desktop CTest (15/15), Godot 4.3 headless startup, GitHub build workflow,
  and `dev` Linux/Android debug package workflow.
- [ ] Verify rendering and touch input on the Samsung A17 5G; the renderer change is
  a test candidate pending device results.
- [ ] Implement Android BIK playback. Embedded FFmpeg currently produces MP4 while
  Godot 4.3 playback uses `VideoStreamTheora`/OGV.
- [ ] Configure the Android release keystore secrets and rerun the tagged package
  workflow; the tag exists, but GitHub did not publish a Release without signing
  credentials.
- [x] Keep `main` untouched.

The initial MWScript parser stage was included in the v0.1.0 development milestone:
Keening owns source parsing/editing and TES3 record writing; portable execution
semantics belong in Wraithguard, with Godowind as a host adapter. Compilation,
execution, and translation remain future validated phases.

## Library capability checklists

- [Keening](KEENING.md): plugin/save parsing, load-order semantics, editing/writing, JSON/binary interchange, and MWScript syntax.
- [Sunder](SUNDER.md): archive and loose-file access, asset decode/conversion, provenance, and dependencies.
- [Wraithguard](WRAITHGUARD.md): portable content joining, Godot resource/scene baking, and runtime/cache contracts.

These evidence-based checklists distinguish tested support from goals; release completeness is not inferred from a file extension or successful compile alone.

### `dev-v0.1.0` verification log

| Candidate commit | Build/test evidence | Gate still open |
|---|---|---|
| `44af550` | `godot-desktop` target `godowind_project` staged `_godot`; Godot 4.3 smoke scripts `mobile_controls_smoke.gd`, `editor_dock_smoke.gd`, and `door_activator_smoke.gd` passed; headless project startup passed; `ctest --preset godot-desktop` 15/15 passed | Android device graphics/touch/audio/storage; candidate APK rebuild/install; clean Linux export; Emscripten/Web; console SDKs; NifTools provenance and FFmpeg redistribution review |

### `dev-v0.1.1` verification log

| Candidate commit | Build/test evidence | Gate still open |
|---|---|---|
| `553cd3f` | `godot-desktop` rebuilt; CTest 15/15 passed; Godot 4.3 headless project launch had no script parse errors; local Android arm64 extension and debug APK exported with Compatibility renderer; GitHub build and `dev` package workflows passed | Samsung A17 visual/input check; Android BIK playback; tagged Release APK/GitHub Release blocked until Android signing secrets are configured |

## Branch sequence

### Data pipeline priorities

1. **Keening TES3 completeness first:** preserve and round-trip every input
   plugin in load order; finish typed record/subrecord semantics, JSON schemas,
   override validation, and independent real-plugin coverage. Current
   `feature/wraithguard-types` work adds per-plugin raw boundaries and separate
   ESM/ESP export; it does not claim all records have complete semantic models.
2. **Sunder consumption through Wraithguard:** Keening resolves effective
   records and identifiers, Sunder resolves/decodes the referenced assets, and
   Wraithguard owns the joined portable content descriptions and diagnostics.
   Godot and future adapters remain target-specific.
3. **TES4-family world support:** Keening already has a preliminary TES4
   `WRLD`/`CELL`/`LAND` parse path. Extend independently tested worldspace,
   cell, LAND, LTEX/texture-set, reference, and override semantics before
   adding Wraithguard portable terrain/cell assembly and any target scene
   construction. Do not describe this as Oblivion/Fallout runtime support yet.
4. **Independent package versions:** use SemVer metadata per Keening, Sunder,
   Wraithguard core, `wraithguard-gd`, and `kagrenac-gd`; keep Godowind's
   current target, extension symbol, and project paths compatible during the
   naming migration.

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
- [ ] `feature/tes3-character-system` (in progress: Wraithguard actor definition/state and effective RACE/CLAS/BSGN/FACT/SKIL lookup; player birthsign/gender and gameplay calculations remain; CELL NPC scene spawning is tracked by the next milestone)
- [ ] `feature/tes3-npc-rendering-animation` (spawn CELL NPC references through Wraithguard; complete supported NIF rig/KF decoding in Sunder; realize and play idle/locomotion animation through the Godot adapter/Godowind)
- [ ] `feature/tes3-character-rendering` (player first-/third-person presentation and character creation, reusing the NPC rig pipeline)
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
