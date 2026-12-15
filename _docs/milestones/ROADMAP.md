# Kagrenac roadmap

This page is the project-level source for milestone order and acceptance
principles. Component checklists hold detailed work; audits record findings;
the capability matrix records what is implemented and verified. A checkbox is
complete only when its evidence is recorded.

## Planned milestone: `dev-v0.1.5`

`dev-v0.1.5` has two gates. **Alpha** is the current source tree: parser and
archive work already on this line, plus these docs. Build and test that tree
before opening the beta branch. **Beta** (`dev-v0.1.5-beta`) is the source
reorganization. It moves the C++ modules under a `kagrenac/` directory and
splits Keening and Sunder into CMake subprojects. Installed libraries, preset
names, and command behavior stay the same. The Wraithguard reconstruction
boundary below is still planned work; the beta move does not implement it.

The architecture milestone makes Wraithguard the reusable reconstruction
layer and keeps Godowind's GDExtension as a minimal Godot bridge. The
Wraithguard-Godot adapter realizes prepared content as Godot resources and
passes results across the extension boundary. The core remains buildable and
usable without Godot.

The target content path is:

```text
Keening + Sunder
        ↓
Wraithguard core: interpret, resolve, reconstruct, and prepare
        ↓
Wraithguard-Godot adapter: realize or serialize Godot-compatible output
        ↓
GDExtension: minimal API bridge, marshal, load, and return results
        ↓
Godowind: user interface, input, orchestration, and presentation
```

This is planned work; it does not describe a completed refactor. Details and
sequencing are in [`DEV_V0.1.5.md`](DEV_V0.1.5.md).

## Work order

1. **Record the baseline.** Map CMake targets, public APIs, runtime call paths,
   duplicated resolution/reconstruction, and current verification by preset.
2. **Define the handoff contract.** Specify portable Wraithguard inputs and
   outputs, dependency/provenance diagnostics, stable identities, ownership,
   threading, and failure behavior. Preserve Keening and Sunder as data-format
   authorities.
3. **Move reusable reconstruction into Wraithguard.** Incrementally migrate
   record-to-asset association, cell/reference/terrain descriptions, actor and
   world assembly, dependency resolution, and stream/bake preparation. Keep
   results useful to CLI and future non-Godot consumers.
4. **Complete the Wraithguard-Godot adapter boundary.** Convert prepared
   portable content to Godot resources/scenes, apply target coordinate and
   resource policies, and provide explicit calls/results for the extension.
5. **Thin the GDExtension.** Keep stable Godot-facing classes and methods, input
   validation, marshalling, Godot object lifetime, adapter invocation, resource
   loading, and diagnostics. Move reusable interpretation, reconstruction, and
   cache policy out of `godowind/src/runtime.cpp` as each operation gains a
   portable owner and regression coverage.
6. **Split Godowind responsibilities.** Separate Gameplay Runtime, Gameworld
   Management, and the editor-only Godowind Editor Dock. These extractions
   proceed incrementally throughout the repository reorganization; keep
   portable reconstruction in Wraithguard and Godot resource realization in
   its adapter.
7. **Reconcile builds and documentation.** Keep core builds Godot-free, make
   the adapter and extension optional, document target dependency direction,
   and update install/export workflows only after the API boundary is stable.
8. **Verify parity and consumers.** Compare existing Godowind behavior before
   and after each move. Exercise portable Wraithguard APIs without Godot, then
   adapter/GDExtension/Godowind paths. Record real-install and device evidence
   separately from synthetic tests.
9. **Reorganize sources on `dev-v0.1.5-beta`.** After this alpha is built and
   tested, move the C++ modules under `kagrenac/` and split Sunder and Keening
   into subproject folders and CMake object libraries. The linked results stay
   `libsunder.a` and `libkeening.a`. Sunder's planned subprojects are
   `sunder-archive` (`.bsa` and loose Data Files), `sunder-mesh` (RapidXML
   and `nif.xml`, with a possible TES3 / TES4-family split), `sunder-image`
   (stb), `sunder-video` (FFmpeg), and `sunder-audio` (likely the same FFmpeg
   backend, once that boundary is real). Keening's planned folders are core, TES3,
   and TES4. Fallout 3 and New Vegas stay on the TES4-family parser; Wraithguard
   applies the game difference when it is asked for one of those games.
   Handlers still detect format and version from file headers. See the
   [namespace map](../NAMESPACE_MAP.md) and the
   [beta layout](DEV_V0.1.5.md#beta-source-layout).
10. **Consolidate consumers and begin Workshop.** Share CLI/TUI/GUI workflows,
    preserve Vivec compatibility, continue the Godowind module split, and build
    the optional desktop Workshop vertical slice over shared libraries.
11. **Finish documentation/API reference organization.** Keep one index and
    canonical milestone per concern, document public contracts, and validate
    generated API output before publishing it.

12. **Promote the beta through explicit release gates.** First verify full
   Morrowind world exploration streamed from a user-selected installation;
   verify Debug artifacts after candidate acceptance on `dev`; then build and
   verify Release artifacts from `main`. Release binaries must not contain
   proprietary Bethesda game data/assets. Keep user-supplied game files outside
   source, build, test, and package outputs, and use synthetic or independently
   licensed fixtures for CI.

The boundary migration comes first so subsequent repository moves, application
consolidation, and Workshop work preserve the reusable pipeline instead of
moving duplicated behavior into new directories.

## Component milestones

- [Keening](KEENING.md) and [audit](../audits/KEENING.md): plugin containers,
  record semantics, load order, serialization, saves, and MWScript.
- [Sunder](SUNDER.md) and [audit](../audits/SUNDER.md): asset/archive access,
  decoding, provenance, and portable conversion.
- [Wraithguard](WRAITHGUARD.md) and [audit](../audits/WRAITHGUARD.md):
  portable reconstruction and the optional Godot adapter. The
  [portable value types](WRAITHGUARD_TYPES.md) document is reference material.
- [Morrowind](MORROWIND.md), [NPC rendering](TES3_NPC_RENDERING_ANIMATION.md),
  and [Godowind Editor](GODOWIND_EDITOR.md): user-visible game behavior and
  adapter/runtime integration.
- [Oblivion](OBLIVION.md), [Fallout 3](FALLOUT3.md), and
  [Fallout: New Vegas](FALLOUTNV.md): TES4-family parsing is shared. Fallout 3
  and New Vegas keep one pipeline; New Vegas records only the differences.
  Wraithguard selects the game when it asks Keening and Sunder for content.
  Each game still has its own support gate.
- [Namespace map](../NAMESPACE_MAP.md): current `keening`, `sunder`, and
  `wraithguard` namespaces. Directories and namespaces do not match one-to-one.
- [Platform support](PLATFORM_SUPPORT.md): build and hardware evidence by
  platform; portable APIs do not imply console support.
- [Construction Set](CONSTRUCTION_SET.md): separate future product scope.
- [Candidate promotion gate](FEATURE_BRANCH_GATE.md): verification and release
  promotion; it does not make the current candidate accepted automatically.

## Architectural acceptance criteria

- Wraithguard core reconstructs useful content from Keening and Sunder without
  Godot headers, `godot-cpp`, or an engine runtime.
- Equivalent stream and bake operations use the same Wraithguard interpretation
  and asset-resolution policy.
- Wraithguard-Godot owns target resource conversion and Godot serialization.
- GDExtension APIs are narrow, documented, and primarily marshal requests,
  invoke adapter services, load/return Godot values, and report errors.
- `godowind/src/runtime.cpp` no longer owns substantial portable world or game
  reconstruction where Wraithguard can express and test it.
- Godowind UI/input/presentation remain Godot-native and consume shared
  services rather than duplicating format or reconstruction logic.
- Each moved operation has regression evidence and preserves the current
  supported Morrowind path; unsupported cases remain explicit.
- No new TES4/Fallout, Web, or console compatibility claim is made without
  game-specific and platform-specific verification.

## Later product ideas

These came from the retired `future-ideas.txt` notes. They are not part of
`dev-v0.1.5` alpha or beta.

- LAN and online multiplayer: synchronize player positions, show character
  names, and synchronize the client's plugin load list to the host.
- Companion mode: Godowind discovers other players on the local network, a
  client joins that session, and an Android client shows the minimap and
  player status.
