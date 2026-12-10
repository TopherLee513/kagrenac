# `dev-v0.1.5` project modularization and Workshop foundation

## Goal

Refactor the whole project around clear component, adapter, application, UI,
and Godot export-shell boundaries. Reduce duplicated work and unnecessary
build dependencies in Keening, Sunder, Wraithguard, the Godot integration,
Godowind, and Vivec. Move build trees and dependencies under the selected
platform build directory, split Godowind's oversized script responsibilities,
and begin Kagrenac Workshop with a usable Game / Plugin Order window and
asset-inspection path backed by the existing libraries.

![Planned v0.1.5 architecture, Workshop integration, and platform build layout](../architecture/kagrenac-pipeline-v0.1.5.svg)

## Planned work

1. **Map the current project before changing boundaries.** Record the actual
   target graph, source ownership, public APIs, platform dependencies, and
   existing duplicate or overlapping implementations. Capture baseline build
   and test results per configured preset. Use the inventory to choose what
   should be moved, merged, renamed, or retained; avoid changes made only to
   match a diagram or naming scheme.
2. **Move C++ sources into stable component roots.** Use
   `kagrenac/keening`, `kagrenac/sunder`, `kagrenac/wraithguard/core`,
   `kagrenac/wraithguard/godot`, `kagrenac/kagrenac-gd`, and separate
   `kagrenac/kagrenac-cli`, `kagrenac/kagrenac-tui`, and `kagrenac/kagrenac-gui`
   frontends. Keep public headers, implementation files,
   tests, and per-component CMake files together without creating duplicate
   parsers or converters.
3. **Reshape CMake and platform outputs.** Keep source paths rooted at
   `${CMAKE_SOURCE_DIR}/kagrenac/<component>` and configure each target platform
   into `${CMAKE_SOURCE_DIR}/_build/<platform>`. CMake's `${CMAKE_BINARY_DIR}`
   is that selected platform build tree; put component build products under
   `${CMAKE_BINARY_DIR}/kagrenac/<component>` and dependency downloads/builds
   under `${CMAKE_BINARY_DIR}/_deps` (with platform-specific binary directories
   where ABIs differ). Install libraries to
   `${CMAKE_SOURCE_DIR}/_prefix/<platform>` and put Godot exports under
   `${CMAKE_SOURCE_DIR}/_app/<platform>`. Update CI, shell scripts, presets,
   install rules, and export targets consistently. Keep platform-specific
   dependencies out of unrelated targets and preserve portable library-only
   configurations.
4. **Separate the Godot integration.** Move the GDExtension implementation
   from `godowind/` to `kagrenac/kagrenac-gd`. Keep `wraithguard-godot` as the
   reusable Godot conversion/baking adapter; let `kagrenac-gd` expose it to
   Godot. Refactor `godowind/` into the Godot project/export shell: scenes,
   scripts, project settings, assets, add-ons, and export configuration. Keep
   Wraithguard core free of Godot headers and SDK dependencies. Preserve useful
   target, library, and script-name compatibility during the move.
5. **Rename and consolidate application frontends.** Build the existing CLI,
   TUI, and optional GUI as
   `kagrenac-cli`, `kagrenac-tui`, and `kagrenac-gui`, backed by the same
   Keening, Sunder, Wraithguard, and adapter APIs. Retain `vivec` command and
   target aliases for a migration period; do not fork conversion behavior.
6. **Split Godowind UI and orchestration duties.** Keep `kagrenac_main.gd` as
   the scene composition root and move cohesive responsibilities into focused
   controllers and scenes. First map existing state and signals; then extract
   the launcher/game selection and load-order flow, save browser, title/video
   flow, options/settings, pause/debug menus, HUD, and loading-progress UI into
   independently testable units. Move world/cell streaming, player control,
   weather/time, and visual-effects coordination behind dedicated world-side
   handlers where the current ownership overlaps. Prefer reusable `.tscn` and
   `.tres` resources for stable UI trees; keep scripts for state transitions
   and behavior. Preserve script-facing names, keyboard/controller behavior,
   saved settings, accessibility, and runtime flow. Do this incrementally with
   smoke coverage at each extraction; do not replace the working runtime with a
   new UI framework or move portable content interpretation into GDScript.
   Give touch controls a shared behavior/layout layer with per-game visual
   themes: establish Morrowind's ash-wood, muted brass, and parchment palette
   first, then add distinct Oblivion and Fallout themes alongside those games'
   interfaces. Keep touch targets, safe-area placement, contrast, and input
   semantics consistent across skins.
7. **Audit each component for duplication and cost.** For Keening, consolidate
   common record/container mechanics while keeping game-specific semantics
   isolated. For Sunder, identify duplicate archive lookup, asset resolution,
   format detection, and conversion paths and retain one authoritative
   implementation per operation. For Wraithguard, keep shared interpretation
   and streaming/baking preparation in the core and Godot resource creation in
   its adapter. For `kagrenac-gd`, keep only the Godot-facing bridge and native
   runtime integration. For Godowind, remove script/native overlap only where
   the shared library already owns that behavior. For Vivec and Workshop, share
   orchestration and inspection APIs rather than implementing parallel
   parsers. Review target granularity, include fan-out, compile-time game
   selection, unnecessary dependencies, repeated scans/conversions, and caches;
   optimize measured or clearly repeated work without speculative abstractions.
   Keep stable compatibility targets, aliases, script classes, and settings
   keys during transitions.
8. **Start Kagrenac Workshop.** Add an optional `kagrenac-workshop` desktop
   application using Raylib, SDL2, and ImGui. Its first window should select a
   game and show plugin/load order using the same header and dependency data as
   Godowind. Add an archive browser that opens BSA files through Sunder and a
   3D model viewer that displays Sunder-decoded NIF content through Wraithguard's
   portable scene data. Keep this GUI optional so the core libraries and
   headless builds do not acquire GUI dependencies.
9. **Complete the documentation and Doxygen pass.** Audit all of `_docs/` for
   stale claims, duplicated guidance, broken links, and conflicting ownership;
   consolidate it into a concise index with clear component, build, workflow,
   platform, migration, and milestone guides. Document verified behavior
   separately from planned or untested support. Add Doxygen-compatible API
   documentation for public headers across Keening, Sunder, Wraithguard core
   and Godot adapter, Kagrenac-GD, Godowind native APIs, Vivec core/frontends,
   and Workshop as those targets are introduced. Cover ownership and lifetime,
   errors, threading, units and coordinate conversion, and practical examples.
   Align the Doxygen input and exclusions with the new source tree; make
   undocumented public interfaces and missing parameter descriptions visible
   in a reviewed warning log instead of silently suppressing them. Keep the
   CMake `docs` target reproducible and add CI generation/validation. Provide a
   navigable API-and-guides landing page and a GitHub Pages workflow that builds
   and deploys the generated site from `main`; pull requests validate the site
   without publishing it. Verify links, assets, API indexes, and the deployed
   Pages URL before considering documentation complete.
10. **Gate the migration.** Update architecture/build docs, target dependency
    diagrams, changelog, and contributor commands. Verify clean portable and
    Godot builds, per-platform dependency isolation, existing library/front-end
    tests, Godot project staging/export, extracted Godowind UI flows and runtime
    smoke checks, and the Workshop's startup, load-order, BSA, and model-viewer
    paths before promoting the branch.

## Proposed source and binary layout

```text
kagrenac/
  keening/  sunder/  wraithguard/core/  wraithguard/godot/
  kagrenac-gd/  kagrenac-cli/  kagrenac-tui/  kagrenac-gui/  workshop/
godowind/                         # Godot export shell/project
tests/                            # portable and platform-scoped tests
_build/<platform>/                  # CMAKE_BINARY_DIR for that platform
  kagrenac/<component>/           # component build trees and outputs
  _deps/                          # fetched dependencies for this platform build
_prefix/<platform>/                 # installed libraries and binaries
_app/<platform>/                    # Godot exports
```

`${CMAKE_SOURCE_DIR}` is the checkout root containing the top-level
`CMakeLists.txt`; `${CMAKE_BINARY_DIR}` is the out-of-source build directory
selected by the preset. For example, configuring with
`cmake -S . -B _build/linux-x86_64` makes the source modules live under
`kagrenac/` and generated component builds live under
`_build/linux-x86_64/kagrenac/`. Do not place source files under
`${CMAKE_BINARY_DIR}` or redefine CMake's built-in directory variables.
The top-level project pairs each source and binary directory explicitly, for
example:

```cmake
add_subdirectory(
    "${CMAKE_SOURCE_DIR}/kagrenac/keening"
    "${CMAKE_BINARY_DIR}/kagrenac/keening")
```

Use the same pattern for Sunder, Wraithguard, the Godot adapter, the extension,
and each application target.

## Dependency direction

```text
Keening + Sunder -> Wraithguard core -> Wraithguard Godot adapter
                                     -> Kagrenac-GD -> Godot
                                     -> Kagrenac CLI / TUI / GUI
                                     -> Kagrenac Workshop
Godowind export shell ------------------------------> Godot + Kagrenac-GD
```

The Workshop should use Sunder's BSA/NIF APIs and Wraithguard's portable scene
representation. Raylib, SDL2, and ImGui belong only to the optional Workshop
target. The Godot adapter may require an initialized Godot host for some bake
operations; keep those execution requirements explicit for CLI use.

## Completion gates

- All source pipelines build from the new `kagrenac/<component>` locations; no
  generated output or fetched dependency is written into source directories.
- A portable build does not configure or link Godot, Raylib, SDL2, or ImGui.
- The Godot extension is built from `kagrenac/kagrenac-gd`, and Godowind opens and
  stages/exports through its project shell.
- Existing Vivec workflows remain available through the renamed frontends and
  compatibility aliases.
- `kagrenac_main.gd` is reduced to composition and cross-system coordination;
  launcher, save/load selection, title/video, options, pause/debug, HUD, and
  loading UI have clear owners and retain their tested behavior.
- Keening, Sunder, Wraithguard, Godot integration, Godowind, and Vivec have
  documented ownership and dependency boundaries; verified duplicate paths are
  consolidated without removing distinct supported behavior.
- Component and target renames have a migration map, and compatibility aliases
  remain for documented legacy commands, targets, GDScript classes, and settings.
- `_docs/` has one coherent, current navigation structure; component/build
  documentation distinguishes verified behavior from planned and untested
  work, and cross-links resolve.
- Doxygen documents the public C++ APIs for enabled components, generates from
  the reorganized source tree, and reports undocumented declarations and
  parameter gaps for review. CI validates generation and the GitHub Pages site.
- A GitHub Pages workflow deploys the generated API reference and guides from
  `main`; pull requests build and validate the same site without deploying it.
- Claimed optimizations have a measured baseline or a concrete reduction in
  duplicate parsing, scanning, conversion, compilation, or linked dependencies.
- Workshop can choose a game, inspect plugin headers/load order, browse a BSA,
  and show at least one supported NIF-derived portable scene in its viewer.
- No TES4/Fallout runtime or console compatibility is claimed without actual
  implementation and toolchain verification.

## Deferred

Full record editing, complete BSA creation/conversion, full NIF feature parity,
construction-set workflows, game modularization beyond current supported
presets, and unverified console builds remain separate milestones.
