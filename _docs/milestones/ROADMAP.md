# Kagrenac roadmap

Use accepted predecessor branches; never directly push to main. Stop for review after each branch. ReXGlue is host-side recompilation, not a native Xbox 360 toolchain.

## Branch sequence

- [x] `feature/wraithguard-engine-neutral` (PR #1, merged in `c1e4ab5`)
- [x] `fix/platform-builds` (desktop and Godot desktop suites pass; Wii U archives and downstream link pass; hardware and Xbox/PS3 toolchain limitations remain documented)
- [x] `feature/platform-and-game-modularization` (TES3-only and TES4-only library presets; 8/8 and 7/7 tests pass)
- [x] `feature/platform-xbox360-rexglue` (SDK feasibility reviewed; no native Xbox 360 toolchain claimed)
- [x] `feature/editor-dock-expansion` (scrollable Game & Load Order tab; headless Godot dock smoke check and 12/12 CTest pass)
- [x] `feature/editor-terrain-baking` (Terrain tab, region preview and compressed per-grid ArrayMesh bake; smoke check and 12/12 CTest pass; real-game visual parity remains open)
- [ ] `feature/editor-media-pipeline` (in progress: loose/BSA copy plus Sunder-backed DDS-to-PNG and BIK-to-OGV options; real-video verification, provenance, and import validation remain)
- [ ] `feature/tes3-world-completion` (in progress: persist door open/closed state across cell unload/reload; save/load and broad world checklist remain)
- [x] `feature/tes3-door-activators` (debug `U` unlock, interior open/close animation, destination transition ordering; Godot smoke check and 12/12 CTest pass; runtime cell-reload persistence is being completed in `feature/tes3-world-completion`)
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
- [x] `feature/tes3-door-activators`: debug-mode `U` unlocks the looked-at lock, interior DOOR references open/close with collision-aligned state, and destination doors animate before transitioning. Godot headless smoke check passes; Godot desktop CTest passes 12/12. Persistence across streaming and visual verification remain open.
- [ ] Full loader review from Keening/Sunder through Wraithguard/Godowind, covering responsibility ownership, duplicate work, asset precedence, formats, diagnostics, performance measurements, and stream/bake parity. Follow [_docs/LOADER_REVIEW.md](../LOADER_REVIEW.md).
- [ ] Ensure `godot-desktop` and `godot-android` stage all required companion libraries and dependencies into the repository's `_godot` GDExtension project, including FFmpeg where supported. Verify the checked-in project opens in the editor and can export desktop and Android packages. Validate Android editor support on-device.
- [ ] Validate the Emscripten library and Godot Web build presets, their exact export requirements, threading, memory, and browser file access.
- [ ] Plan and verify console dependency ports per SDK. Compare SDL2 and raylib feasibility on PC first, then Wii, Wii U, PS3, original Xbox, and Xbox 360. Keep console libraries installed under `_app/<preset>`.
- [ ] Evaluate Sunder schema provenance and replace or obtain compatible rights for the NifTools schema and generated declarations before redistributing them. Preserve the rule that OpenMW, NifSkope, and NifTools projects may be consulted as references only. Do not copy their implementation code.
- [ ] Implement and test Godowind editor dock, terrain baking, and media-copy/convert workflows using the editor checklist.
- [ ] Continue Morrowind character data, NPC and player rendering, inventories, controller input, HUD, player screen, and local/world maps in the branch order above.
- [ ] Develop the planned cross-game asset/plugin GUI after its standalone Wraithguard-backed viewer/export pipeline and game-specific TES3/TES4/FO3/FNV milestones are defined.
