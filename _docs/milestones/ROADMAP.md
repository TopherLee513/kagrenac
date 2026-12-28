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

## Game implementation priority

Build game presentation in vertical slices, with complete parsing and
portable resolution as the data foundation for each slice:

1. Keening and Sunder parse source records/assets with verified game and
   format identity; Wraithguard resolves them into engine-neutral descriptions
   with source provenance and explicit unsupported-data diagnostics.
2. Generate exterior terrain with its texture layers and collision, then
   render static meshes with materials, transforms, and collision. Prioritize
   Morrowind and Oblivion together, with the current implementation effort
   weighted toward Oblivion terrain and scene assembly.
3. Add the world environment: water, lighting, sky/weather, ambient sound and
   location audio. Then make simple world interactions reliable, starting
   with doors and cell transitions.
4. Add Morrowind actor foundations: meshes, skeletons, and animations, followed
   by character creation/profile data (name, race, class, attributes, skills,
   and derived stats).
5. Add dialogue, then AI packages and navigation needed to make NPCs behave.
6. Attach and execute MWScript for objects, actors, dialogue, and quests.
   Preserve a runtime-compatible interpreter as the behavioral reference;
   allow baked GDScript generation for a tested subset with explicit reports
   for commands that need runtime support.
7. Add readable books and basic inventory/container interactions, then expand
   into more complex combat, magic, VFX/SFX, and quest progression.

Keep each game’s menus and presentation theme data-driven. Wraithguard should
prepare a game-specific main-menu description and resolve its textures, sounds,
effects, and video assets; the target adapter realizes that description for
Godot or another engine. Keening and Sunder may use game-specific parsers, but
the Wraithguard handoff must retain game identity and avoid requiring Godot.

## Refactor work order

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
   cache policy out of `kagrenac/kagrenac-gx/src/runtime.cpp` as each operation gains a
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
   `libsunder.a` and `libkeening.a`. Keening's planned format modules are core,
   TES3, TES4, and TES5; its public parser dispatch must be based on plugin
   format/version, not product identity or install-path guesses. Sunder's
   planned modules are `sunder-archive` (`.bsa` and loose files),
   `sunder-mesh-core`, `sunder-mesh-tes3`, `sunder-mesh-tes4plus`,
   `sunder-image`, `sunder-video`, and `sunder-audio`. Mesh and archive readers
   inspect each file's header/version; no game ID is required for parsing.
   Complete TES3 support first, then Oblivion's TES4 baseline, append Fallout 3
   version/record deltas, then New Vegas deltas. After the TES4 family, add a
   Skyrim/TES5 baseline and append Fallout 4 and Fallout 76 differences.
   Wraithguard owns product profiles and selects the appropriate format-family
   behavior; Keening and Sunder own format/version parsing. Current core
   `GameId` usage in Keening remains migration debt. The KF reader has a TES3
   path and an initial TES4+ path, but broad TES4-family coverage is not
   complete. See the
   [namespace map](../NAMESPACE_MAP.md) and the
   [v0.1.5 layout](DEV_V0.1.5.md#v015-source-layout).
10. **Consolidate consumers and begin Workshop.** Share CLI/TUI/GUI workflows,
    preserve Vivec compatibility, continue the Godowind module split, and build
    the optional desktop Workshop vertical slice over shared libraries.
11. **Finish documentation/API reference organization.** Keep one index and
    canonical milestone per concern, document public contracts, and validate
    generated API output before publishing it.

## Planned milestone: `dev-v0.2`

After v0.1.5 has been built and tested, v0.2 targets full **streamable world
generation** for Morrowind, Oblivion, Fallout 3, and Fallout: New Vegas. It
includes all supported interior/exterior CELL data, terrain and LOD, static
meshes/materials/collision, skies/weather/time, water, lights, ambient audio,
and reliable cell transitions. Worlds must stream and unload safely; “full
world” does not mean loading every cell into memory at once. Parser completeness,
portable Wraithguard resolution, and Godot realization each require their own
evidence. See [`DEV_V0.2.md`](DEV_V0.2.md) for acceptance gates.

The v0.2 plan also opens the design work for **Kagrenac's Workshop**, the
future authoring and conversion successor to Vivec. Keep Vivec automation
working while building shared UI/workflow services. The full Workshop scope,
including safe ESM/ESP/ESS editing, conflict/merge/clean tooling, CELL editing,
BSA packing, NIF/glTF conversion, and video conversion, is in
[`CONSTRUCTION_SET.md`](CONSTRUCTION_SET.md). It targets TES3/TES4-family
games first, then Skyrim, Fallout 4/76, and Starfield. GUI coverage and
conversion claims must remain bounded by each format/version's round-trip and
loss-report evidence.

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

## Beta refactor notes

Read-only pass over the alpha tree, for the `dev-v0.1.5-beta` source move.
These are ownership decisions for that merge. They do not change the alpha
build.

### Keening, Sunder, and Wraithguard

- Keening's root headers (`keening/plugin.hpp` and its neighbors) only
  forward to `keening/core/`. Keep those include paths through the move.
  Core types stay in namespace `keening`.
- TES3 and TES4 each assemble little-endian subrecord fields in their own
  `read_value`. Put one field reader in Keening core during the split. Leave
  record meaning in `tes3` and `tes4`. The TES4 FormID resolver already lives
  in core; TES3 identity stays editor-id based.
- Keening's TES4 parser target already shares sources across Oblivion, Fallout
  3, and New Vegas, but `GameId` still enters Keening core and path heuristics
  guess the TES4 product. During refactoring, replace product dispatch with
  TES4 file-version/record-layout selection and report raw format facts to the
  caller. Do not add `keening::fo3` or `keening::fnv` product modules.
- Wraithguard owns a `GameProfile` that maps product identity to supported
  plugin/archive/asset format versions, record differences, coordinate rules,
  and feature policy. Keening and Sunder parse by those file facts; Wraithguard
  is the only component that decides whether assembled data represents
  Morrowind, Oblivion, Fallout 3, New Vegas, Skyrim, Fallout 4, or Fallout 76.
- Sunder has two archive entry points. `AssetResolver` indexes through
  `BSAParser`, while `GodowindRuntime` mounts `BsaArchive` from `stream.hpp`.
  `sunder-archive` keeps one index for `.bsa` files and loose Data Files, and
  both the stream facade and the resolver read that index.
- Sunder has three mesh products: `sunder::nif::Scene` (the retail parser),
  `NIFConverter` plus `sunder::scene::Scene`, and the typed tree in
  `nif_structs.hpp`. The target architecture is `sunder-mesh-core`,
  `sunder-mesh-tes3`, and `sunder-mesh-tes4plus`, with all decoders dispatching
  from the NIF/KF header and version and producing one portable scene contract.
  TES3 NIF/KF parsing stays independent; the version-driven TES4-plus path
  begins with Oblivion and grows through verified FO3/FNV deltas. TES5 Skyrim
  becomes the next baseline, followed by FO4/FO76 deltas. The first incremental
  CMake split extracts TES3 and TES4-plus decoders into separate object targets.
  Build-tree static archives now expose core, archive, shared mesh, TES3 mesh,
  TES4-plus mesh, image, and video components from those same object targets;
  `libsunder.a` remains the compatibility aggregate until consumer/API and ABI
  migration is complete.
  TES4+ KF sequences now use a separate reader from the TES3 layout. The shared
  NIF document, schema, Scene contract, and glTF writer remain in mesh-core;
  decoder behavior is selected from file version/header facts. The target
  boundary exists, while broad TES4-plus semantics and retail coverage remain
  open.
- `sunder::terrain`, `sunder::tes3` land tiles, and `GLTFExporter` all turn
  LAND into meshes in source units. The generic exporter accepts an explicit
  unit scale. Wraithguard's Godot adapter chooses meters and applies its own
  game-to-engine transforms. Which LAND belongs to which cell stays in
  Wraithguard; Godot terrain resources stay in the adapter.
- `sunder-image` is the stb/DDS/TGA path. `sunder-video` is the FFmpeg path.
  `sunder-audio` shares that FFmpeg backend when a decoder is real. Choosing
  a sound record, volume, and world position stays in Wraithguard and the
  gameplay façade. Archive reads already return the bytes.
- Bake and live play still do not share a complete prepared-world path.
  `Pipeline` / `SceneBuilder` bake `.tscn` files from `WorldData`; Morrowind
  CELL references now pass through Wraithguard's portable resolved-cell view,
  so deleted references are omitted consistently with live loading. The
  broader scene/resource construction paths remain separate. `GodowindRuntime`
  keeps its own `WorldData` and archive mounts. Live TES3 terrain is still built
  in `runtime.cpp`; TES4 CELL and terrain realization
  has been split into `godowind_runtime_world` and
  `godowind_runtime_terrain`, but those components still construct Godot nodes
  from Keening records directly. Wraithguard has an engine-neutral TES4 LAND
  texture-weight resolver; moving shared prepared-world descriptions across
  both bake and live paths remains open.
- Two export trees exist: `wraithguard::ExportLayout` and the Godot
  `godowind::ExportLayout` resource. The Godot resource projects the portable
  paths.

### Kagrenac-GX

The GDExtension registered today is one library: `EsmPluginResource`,
`EsmRecordListResource`, `godowind::ExportLayout`, `GodowindRuntime`, and
`wraithguard::AssetBuilder`. `GodowindRuntime` currently owns session setup,
archive mounts, terrain meshes, cell nodes, audio playback, save overlay, and
the character catalog.

Split that extension internally the same way the Godowind modules are already
named. One binary, three groupings, matching the Sunder object-library idea:

| Grouping | Owns | Calls |
|---|---|---|
| Game generation | Bake and export: plugin selection, `Pipeline` stages, export paths, media copy, image/video conversion requests, `AssetBuilder` | Wraithguard preparation, then the Godot adapter |
| World generation and management | Live session: one load order, one archive mount, cell and terrain load/unload, prefetch | The same preparation API the baker uses; the adapter only when a node or resource is realized |
| Gameplay | GMST lookups, sound and music requests, save overlay, character catalog, player-facing queries | Prepared content. Scripts keep input, HUD, and menus |

Game generation is the editor dock plus the explicit bake calls. World
generation and management is Gameworld Management. Gameplay is the Gameplay
Runtime. Godowind scripts stay the presentation: `TES3CellManager` reads
metadata the runtime already stamped, and `TES3MorrowindIni` stores Keening's
ini snapshot. They do not grow a second parser.

Load a plugin once per load order. `load_game` and `load_terrain_data` each
replace `WorldData` today; the world module keeps one world. Prefetch archive
bytes in `sunder-archive`. Decode a NIF only after Wraithguard has chosen the
path, and decode it once into `nif::Scene`.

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
- `kagrenac/kagrenac-gx/src/runtime.cpp` no longer owns substantial portable world or game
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
