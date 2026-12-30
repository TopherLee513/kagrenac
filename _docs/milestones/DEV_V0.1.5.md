# `dev-v0.1.5` reconstruction and Godot boundary

**Refactor status: in progress.** `dev-v0.1.5` is based on the tested beta9
line. The physical source moves described under [v0.1.5 source layout](#v015-source-layout)
are complete and verified on desktop and Android. Focused library boundaries,
portable reconstruction contracts, and the responsibility move remain
underway. No architecture checkbox below is complete until its implementation
and verification exist.

See the [closeout audit and documentation inventory](../audits/V015_CLOSEOUT.md) for the dev-v0.1.6-alpha checkout.

## Goal

Make Wraithguard the authoritative reconstruction layer between parsed game
data/assets and target engines. Keening supplies plugin records and their game
semantics; Sunder supplies archive access, decoded assets, and provenance.
Wraithguard resolves and reconstructs the world as reusable portable content.
The Wraithguard-Godot adapter realizes that content as Godot resources/scenes
and bridges adapter results to Kagrenac-GX. Kagrenac-GX performs only
the Godot-facing work needed to expose, marshal, invoke, load, and return those
results. Godowind owns the Godot project experience and requests/presents
content rather than independently rebuilding it.

Wraithguard is **Godot-aware but not Godot-reliant**. Optional Godot-facing
capabilities are allowed, but Wraithguard core must build and perform
reconstruction without Godot headers, libraries, `godot-cpp`, or an initialized
engine. The same prepared content should be consumable by Workshop and future
Godot-compatible targets such as Proteus.

## Target flow and responsibility split

```text
Keening records ─┐
                 ├─> Wraithguard core ─> Wraithguard-Godot adapter
Sunder assets ───┘     reconstructs       realizes Godot resources/scenes
                       portable content                 │
                                                       ▼
                                      Kagrenac-GX: thin Godot API/load bridge
                                                       │
                                                       ▼
                                      Godowind: UI, input, orchestration,
                                      presentation, and gameplay interaction
```

| Component | `dev-v0.1.5` responsibility |
|---|---|
| Keening | Parse and serialize game/plugin/save data; expose typed records, load-order state, and diagnostics. Do not add asset decoding or engine types. |
| Sunder | Resolve/read game assets and decode supported file formats into portable data; preserve source provenance. Do not interpret CELL/gameplay meaning or create engine objects. |
| Wraithguard core | Resolve effective records to assets; assemble cells, references, terrain, actors, inventory/equipment descriptions, marker/audio intent, dependencies, and diagnostics; prepare shared stream/bake content. Keep typed and usable without Godot. |
| Wraithguard-Godot adapter | Convert prepared data into Godot resources/nodes/scenes, apply Godot coordinate/resource policies, serialize Godot output, and provide explicit adapter calls/results suitable for the extension. Keep it optional. |
| Kagrenac-GX (GDExtension) | Expose stable Godot classes/methods, validate and marshal arguments, invoke Wraithguard/adapter APIs, load/return Godot resources, manage Godot object lifetimes, and surface structured errors/signals. Keep substantive reconstruction out. |
| Godowind | Own Godot scenes, menus, editor workflow, input, presentation, high-level gameplay orchestration, and UI state. Request shared prepared content through the adapter/extension. |
| Workshop CLI/TUI (currently shipped as the `vivec` compatibility executable) and other consumers | Orchestrate shared Wraithguard operations for CLI/TUI/batch or other frontends without recreating the interpretation pipeline. |

### v0.1.5 source layout

The directory reorganization is on `dev-v0.1.5`, based on the pushed beta9
line. It is organizational: presets, installed library names, and exported
binary/addon identities stay compatible.

Keening, Sunder, Wraithguard, Workshop, Kagrenac-GX, and Godowind source now
live under `kagrenac/`:

The source move builds as the `Workshop` CLI and the complete `Kagrenac-GX` /
Godowind desktop extension. The Android arm64 extension also builds with the
NDK selected by `ANDROID_NDK_ROOT` (NDK r30 in the verified build). All 36
desktop Godot-preset CTest cases pass. Existing binary, addon, and library
names remain compatible. This proves source relocation and build wiring only;
it does not complete the remaining component/API boundaries or runtime parity
milestones.

```text
kagrenac/
  keening/
    core/                 container, load order, shared record IO
    tes3/                 Morrowind records and MWScript
    tes4/                 Oblivion, Fallout 3, and New Vegas records
  sunder/
    sunder-archive/       .bsa archives and loose Data Files
    sunder-mesh/          NIF/KF; RapidXML and nif.xml
    sunder-image/         stb-backed image decode and conversion
    sunder-video/         FFmpeg-backed video conversion
    sunder-audio/         planned; likely shares the FFmpeg backend
  wraithguard/
    core/
    adapters/godot/
  kagrenac-gx/            Godot GDExtension source (binary keeps godowind name)
  godowind/               Godot add-on and export-shell source
  workshop/               CLI/TUI source (binaries keep vivec names)
```

Godowind stays the Godot project. Workshop is the successor name for Vivec's
CLI/TUI and future authoring workflow; the current executable and library names
remain compatible while the migration proceeds. `third_party/`,
`_docs/`, `tests/`, and `cmake/` stay at the repository root unless a subproject
needs a private fixture.

Sunder subprojects are CMake object libraries (or equivalent) that archive into
the existing `sunder` target. The link product remains `libsunder.a`. Keening
subprojects archive into the existing `keening` target and `libkeening.a`.
Consumers keep today's link lines. A subproject may compile on its own for
focused tests, but that does not publish a second stable ABI.

`sunder-archive` owns `.bsa` files and loose Data Files. It indexes and
streams archive entries, finds loose files under a Data Files directory, and
returns bytes plus provenance. It does not decode those bytes into meshes,
images, or audio. `sunder-mesh` owns NIF and KF parsing. It may later split
into TES3 and TES4-family mesh code. The TES4-family half covers Oblivion,
Fallout 3, and New Vegas. `sunder-image` owns the stb image path.
`sunder-video` owns the FFmpeg video path. `sunder-audio` is the open
question: archive and loose-file reads already return audio bytes, and a
decoder module should share FFmpeg with video only if that is the real backend.

Each handler still detects format and version from signatures and headers.
Keening does not pre-identify the file format. Game-specific record meaning
stays in Keening. Choosing which asset to load stays in Wraithguard.

Fallout 3 and New Vegas share the Keening `tes4` parser and the Sunder
TES4-family asset path. Their milestone checklists stay separate so New Vegas
differences remain visible, but the code pipeline is one TES4-family pipeline.
Wraithguard asks for Oblivion, Fallout 3, or New Vegas, and the shared parser
applies that game's field differences. Do not fork a second Fallout library
unless a format really diverges.

The current namespace tree is recorded in
[`NAMESPACE_MAP.md`](../NAMESPACE_MAP.md). The directory move keeps those
namespace names. `keening/core` headers already live in namespace `keening`,
not `keening::core`.

“Feature complete” stays per format and version, with fixtures, malformed-input
coverage, deterministic output checks, and recorded platform evidence. Moving
a file into `kagrenac/` does not complete a handler.

## Planned work

### Load-time and cell-streaming optimization

Correctness gates still come first: cold-cache loads, plugin switches, cell
transitions, collision, and resource lifetime must remain reliable. Once those
paths have phase timing, use the following measured optimization work during
v0.1.5 rather than guessing from total load time:

- [ ] Measure cold and warm startup and one interior/exterior cell on desktop
  and Android. Separate archive indexing/read/decompression, record indexing
  and resolution, NIF/KF parsing, image decode, collision generation, and
  Godot resource/node creation; capture bytes, allocations/resident memory,
  cache hits, and frame stalls where available.
- [x] Build effective TES3 load-order indexes once after applying plugin layers;
  `RecordParser::parse_layer()` supports deferred indexing, and the TES3 parser
  and GX load-order paths build indexes after the final plugin. Async load
  results carry an index-ready flag so main-thread finish does not repeat the
  worker's full-world pass; index construction is shown as its own loading
  phase. TES3 dialogue fallback responses are also grouped by topic in one
  INFO pass. On the local Morrowind install, the dialogue catalog then built
  in 0.34 seconds; the full three-plugin load order completed in 125.6 seconds
  and the tested interior cell in 162.5 seconds in this local `-O0` build.
  This is a single headless retail-data run, not the full cold/warm desktop and
  Android profiling requested below. The complete `godot-desktop` target graph
  built successfully on 2026-12-30.
- [ ] Parse each unique NIF once into Sunder's portable scene result, then reuse
  that result for visible mesh generation, collision, and later actor/resource
  work. Key cache entries by game, normalized asset path, source provenance or
  content identity, and decoder/schema version.
- [ ] Keep the BSA directory index cached, add safe seek/range-based entry
  reads where the archive API permits, and avoid rescanning/reopening/re-copying
  whole archive contents for each requested asset.
- [ ] Use bounded, byte-accounted LRU caches for portable decoded geometry,
  images, and resolved asset lookups. Define invalidation on load-order,
  archive, loose-file, schema, and converter changes; avoid retaining unlimited
  compressed and decoded copies at once.
- [ ] Coalesce duplicate asset requests and use cancellable worker jobs for
  source reads, decompression, and CPU-only decoding. Tag jobs with cell/load
  generation identities and discard stale results after cell or plugin
  changes; never use Godot APIs from those workers.
- [ ] Realize prepared resources on the Godot thread in bounded work slices.
  Prioritize terrain, visible/collidable nearby statics, and transition
  destinations; defer distant textures, clutter, audio, and actors without
  making walking wait on a worker join.
- [x] Schedule TES4-family exterior terrain tiles center-first across frames,
  retaining the shared 1/2/4 distance-LOD tiers. Retail headless region smokes
  built 9/9 candidate tiles for Oblivion, Fallout 3, and New Vegas. Region
  reference preparation and each tile's own realization are still synchronous;
  this does not complete the broader bounded-resource-work item above.
- [ ] Reuse immutable mesh/material/texture resources across references; use
  instancing or MultiMesh for repeated noninteractive cover/clutter where it
  preserves culling and material behavior. Keep interactive references
  individually addressable.
- [ ] Profile terrain and object LOD/culling against cell seams and collision;
  defer off-screen/high-distance work only when visible/collision parity gates
  still pass.
- [ ] Set platform-specific memory and frame-time budgets from real desktop and
  Android measurements. Do not infer console budgets from desktop results.
- [ ] Measure Keening CMake unity batch sizes against cold-build and
  single-parser-edit rebuild time before changing the current batch size.
- [ ] Add repeatable cold/warm load benchmarks and regression gates after the
  relevant APIs expose stable phase metrics.

These items extend the existing [architecture audit's cell-streaming plan](../ARCHITECTURE_AUDIT.md#cell-streaming-and-cache-plan).
The sequence and evidence must be refined against the actual TES3/TES4 runtime
paths; existing caches or worker reads do not count as completion by themselves.

### 1. Baseline and ownership map

- [x] Record the current CMake target graph and which builds require Godot in
  [`audits/BETA_REFACTOR_UI_AUDIT.md`](../audits/BETA_REFACTOR_UI_AUDIT.md).
- [x] Trace `GodowindRuntime` calls from plugin load through asset resolution,
  cell/terrain reconstruction, resource creation, cache management, and errors
  in [`audits/V015_CLOSEOUT.md`](../audits/V015_CLOSEOUT.md#runtime-ownership-trace).
- [ ] Identify duplicated asset precedence, record-to-model mapping, terrain
  construction, marker policy, audio selection, and stream/bake behavior.
- [x] Record current public API ownership, lifetimes, thread assumptions, output
  formats, and build/test status before moving code in the closeout audit.
- [ ] Separate reusable content rules from Godot object realization and
  Godowind-specific runtime presentation. Do not move code based on file size
  alone.

### 2. Define portable reconstruction contracts

- [ ] Define Wraithguard inputs for game identity, ordered plugin snapshot,
  source/asset providers, and target-neutral options.
- [ ] Define owning or lifetime-safe outputs for world/cell content, placement,
  terrain, actor composition, references/markers, audio intent, dependencies,
  provenance, unsupported data, and diagnostics.
- [ ] Specify stable identities and cache keys using game, load order/content
  identity, source assets, coordinate/scale policy, and converter version.
- [ ] Specify cancellation, determinism, error reporting, and worker-thread
  rules for portable reads/resolution/decode. Keep Godot object creation on the
  Godot side and obey engine thread requirements.
- [ ] Keep Sunder's decoded scene representation authoritative for decoded NIF
  geometry; Wraithguard should compose it, not introduce a parallel mesh graph.
- [ ] Keep game-family-specific semantics typed. Add common fields only where
  verified meanings align.

### 3. Move reconstruction incrementally into Wraithguard core

Prioritize visible game-world slices in this order: Morrowind and Oblivion
terrain (including texture layers and collision), static meshes and their
materials/collision, world environment, and simple door interactions. Then
advance Morrowind character meshes/skeletons/animations, character profiles,
dialogue, AI packages, and MWScript attachments/execution. Keep script
interpretation authoritative at runtime; make GDScript baking an optional,
verified-subset output. Books, basic inventory, and then more complex combat,
magic, VFX/SFX, and quest progression follow. This is delivery order, not a
reduction in the requirement to keep parsing work complete and auditable.

- [x] Consolidate effective-record and record-to-asset resolution used by
  streaming and baking. The live TES3 runtime and the bake scene builder both
  use `ModelIndex` and `resolve_cell_content` in Wraithguard core.
- [x] Prepare portable interior/exterior CELL content with stable references,
  transforms, source plugin identity, and missing/deleted-reference handling.
  `resolve_cell_content` now returns an owning snapshot; a regression mutates
  the source world and confirms references and linked sound data remain valid.
- [ ] Prepare terrain and neighboring-cell relationships from Keening data;
  keep vertex/resource construction policy target-specific where needed.
- [ ] Resolve editor markers separately from rendered models and describe their
  purpose, debug/editor visibility, destination, and associated sound intent.
  Marker purpose and built-in fallback model selection now come from Wraithguard
  for both streaming and baking; runtime debug visibility and Godot realization
  remain to move behind the adapter.
- [ ] Resolve sound records and assets into portable source/provenance/trigger
  descriptions. Leave playback, attenuation, and spatial audio nodes to the
  target integration. TES3 CELL content now carries the selected sound ID,
  asset path, trigger source, distance limits, and volume. Shared asset
  provider resolution and source provenance remain open.
- [ ] Build portable actor, body-part, equipment, inventory/container, spell,
  dialogue/quest, and script attachments as their Keening/Sunder inputs become
  reliable. Do not claim a subsystem complete merely because its data model
  exists.
- [ ] Prepare game-specific main-menu content descriptions, resolving each
  game's menu textures, sounds, effects, and video assets through Keening and
  Sunder. Keep the descriptions portable; Godot and future console adapters
  own scene/node realization and input behavior.
- [ ] Expose shared deterministic operations for streamed, baked, and hybrid
  modes; do not let Godowind and Vivec implement separate policy.
- [ ] Add focused portable regression coverage and Godot-free downstream
  consumer checks for each moved operation.

### 4. Establish the Wraithguard-Godot adapter handoff

- [ ] Define adapter entry points that accept portable Wraithguard content and
  return Godot resources or structured failures without reinterpreting plugin
  records.
- [ ] Own Godot coordinate conversion, resource/node construction, materials,
  collision resources, audio-player realization, packed scene generation, and
  Godot serialization in the adapter.
- [ ] Keep adapter availability optional for core/CLI builds; make any operation
  that requires an initialized Godot host explicit in its API and docs.
- [ ] Make adapter output suitable for both editor/runtime use and resource
  baking; document Godot version and resource compatibility.
- [ ] Test a portable Wraithguard result through adapter conversion and load it
  in a minimal Godot project.

### 5. Reduce the GDExtension to a bridge

- [ ] Inventory existing script-facing classes and methods; define compatibility
  expectations before changing signatures.
- [ ] Keep parsing/session setup only where needed to bind providers and invoke
  portable services; move record interpretation and reconstruction into
  Wraithguard as APIs become available.
- [ ] Retain argument validation, Godot `Variant` conversion, resource loading,
  signal/error delivery, Godot object lifetime, and minimal performance-critical
  transfer code.
- [ ] Remove duplicate archive resolvers, model mapping, marker guessing,
  reconstruction policy, and caches only after shared replacements and parity
  coverage exist.
- [ ] Avoid a single oversized `runtime.cpp`; split bridge/session/resource
  loading code by independently owned API responsibilities where useful.
- [ ] Document calls with thread, ownership, failure, and returned-resource
  lifetime behavior.

### 6. Keep Godowind a consumer of shared services

- [ ] Keep launcher/editor/game menus, input routing, HUD, camera, presentation,
  and scene-tree orchestration in Godot-owned code.
- [ ] Make world and cell scheduling request portable/prepared content through
  the adapter/extension; keep only Godowind-specific prioritization and
  lifecycle policy in the Godot runtime.
- [ ] Keep UI and input out of Wraithguard core. Do not move code into C++ just
  to reduce GDScript line count.
- [ ] Preserve current supported world loading, terrain, collision, audio,
  marker/debug, controller/touch, and save behavior during each migration.
- [ ] Show structured Wraithguard/Sunder diagnostics in Godowind without
  converting them into a second interpretation path.

### 7. Build, verify, and document the boundary

- [ ] Build Keening, Sunder, and Wraithguard core without Godot or `godot-cpp`.
- [ ] Build the optional adapter and GDExtension with the configured Godot ABI.
- [ ] Run portable tests for moved behavior, adapter conversion checks, Godot
  project import/startup, and the existing Godowind runtime smoke paths.
- [ ] Compare before/after streamed and baked outputs for the same load order;
  investigate differences instead of accepting visual similarity alone.
- [ ] Verify Android and desktop separately. Console compatibility remains a
  future claim requiring target SDK, linking, package, and hardware evidence.
- [ ] Update architecture, GDExtension API, streaming, asset pipeline, component
  audits, and capability matrix to reflect implementation and actual evidence.

## v0.1.5 project refactor

These v0.1.5 goals remain in scope. The Godowind module split
below proceeds throughout the repository reorganization, one ownership seam at
a time; it does not wait for every source directory to move.

### Repository and CMake structure

- [ ] Map source ownership and CMake target dependencies before moving files;
  keep migration aliases for existing consumers.
- [x] Keep portable modules under `kagrenac/` and move the GDExtension sources
  into `kagrenac/kagrenac-gx/`, Godot addon/export-shell sources into
  `kagrenac/godowind/`, and Vivec's CMake/source ownership into
  `kagrenac/workshop/`. Preserve the exported extension/addon identity and
  existing `vivec` command outputs during migration.
- [x] Keep Godot staging disposable at `_godot/` by default and allow
  `KAGRENAC_GODOT_PROJECT_DIR` to select another project folder.
- [ ] Organize Wraithguard physically into `core/`, `tes3/`, `tes4/`, and
  `adapters/godot/` source/header ownership. Its current targets already split
  shared, TES3, TES4, and Godot adapter code; this item covers the remaining
  source layout and public include migration.
- [ ] Split Kagrenac-GX implementation into bridge, gameworld-management, and
  gameplay-runtime ownership while retaining its existing ABI. Keep editor-only
  dock tooling outside exported gameplay libraries.
- [ ] Verify moved-source builds keep `libsunder.a`, `libkeening.a` and its
  family archives, Wraithguard archives, and current Godot outputs under
  `_build/<platform>/`.
- [ ] Keep configure/build trees under `_build/<platform>/<preset>`, platform
  dependency builds isolated by ABI, shared dependency source checkouts cached
  once, installs under `_build/<platform>`, and Godot exports under
  `_app/godot-<platform>`.
- [ ] Make CMake presets/targets the complete build interface; retain
  `build*.sh` only as thin fast-execution/CI wrappers.
- [ ] Keep desktop, Android, Web, and portable/console library dependencies
  target-scoped. A portable core build must not configure Godot or optional GUI
  libraries.
- [ ] Preserve existing targets, commands, descriptors, script-facing names,
  and settings keys through compatibility aliases while consumers migrate.
- [x] Add `Kagrenac-GX`, `Workshop`, `kagrenac-gx-linux`,
  `kagrenac-gx-android`, and `workshop-cli` CMake entry points while retaining
  `godowind`/`vivec` build products. The Linux and CLI targets passed before
  the source moves.
- [ ] Rebuild the moved-source Linux and Android targets and confirm final link
  outputs, with Android using only `ANDROID_NDK_ROOT`'s NDK r30 toolchain and
  matching dependency cache.

### Shared applications and Godowind organization

- [ ] Consolidate CLI/TUI/GUI orchestration over shared library operations;
  preserve Vivec commands and target aliases during any Kagrenac naming change.
- [ ] Keep `kagrenac_main.gd` a composition root. Extract launcher/load order,
  save browser, title/video, options, pause/debug, HUD, and loading UI into
  focused Godot-owned scenes/controllers where state boundaries are clear.
- [ ] Keep player input and visual presentation in Godowind; use adapter and
  extension services for prepared game content. Preserve keyboard, controller,
  touch, accessibility, and saved-settings behavior during extraction.
- [ ] Add GUI frameworks only to an optional Workshop target after a dependency
  feasibility check; do not add them to portable core targets.

### Godowind module split during repository reorganization

Split the current GDExtension and EditorPlugin responsibilities into these
three Godot-facing modules while source directories and CMake targets are being
reorganized. The split is by responsibility first; use separate libraries or
plugin packages where the current build/ABI graph supports them. A stable
facade may preserve existing script-facing calls during migration.

The same three groupings are the Kagrenac-GX split. Keep one GDExtension
binary. Game generation is the editor dock plus explicit bake and export
calls. World generation and management is Gameworld Management. Gameplay is
the Gameplay Runtime. The alpha audit and the pipeline decisions for that
split are in the roadmap's [Beta refactor notes](ROADMAP.md#beta-refactor-notes).

- [ ] **Gameplay Runtime:** own live player/gameplay behavior and Godot-side
  presentation for gameplay systems. Use Wraithguard portable rules and
  prepared content; keep format parsing, asset decode, and shared world
  reconstruction out of this module.
- [ ] **Gameworld Management:** own Godot-side game session and world lifecycle
  orchestration, including load requests, cell/terrain scheduling, transitions,
  and handoff of prepared content to runtime realization. Delegate record/asset
  interpretation to Wraithguard and Godot resource construction to its adapter.
- [ ] **Godowind Editor Dock:** isolate editor-only tools for workspace/data
  selection, inspection, load-order workflows, export/bake actions, and cache
  management. Invoke shared Keening/Sunder/Wraithguard/adapter operations; do
  not package editor-only dock code into exported gameplay builds.
- [ ] Keep the GDExtension API surface thin across these modules: stable
  Godot-facing calls, input/output marshalling, adapter invocation, Godot
  resource loading/lifetimes, and structured diagnostics.
- [ ] Map current classes/scripts/signals and their consumers before moving
  each responsibility. Keep one authoritative owner for world scheduling,
  gameplay state, editor bake policy, and resource creation.
- [ ] Move code and CMake/plugin ownership incrementally alongside repository
  relocation. Avoid a big-bang rewrite; preserve behavior with focused Godot
  smoke checks at every extracted boundary.
- [ ] Verify desktop runtime, Android runtime, editor dock workflows, and
  exported-game contents separately. Confirm editor-only tools are absent from
  runtime exports and that runtime modules do not require the EditorPlugin.

### Kagrenac Workshop foundation

- [ ] Add an optional desktop Workshop vertical slice using shared Keening,
  Sunder, Wraithguard, and application-workflow APIs.
- [ ] Select a game and inspect plugin/load order from the same header and
  dependency data used by other consumers.
- [ ] Browse BSA entries through Sunder and preview at least one supported NIF
  via its portable decoded scene representation.
- [ ] Display source provenance, unsupported blocks, and missing-data
  diagnostics. Do not introduce private ESM/ESP, BSA, NIF, or DDS parsers.
- [ ] Keep plugin editing, merge/split, Construction Set workflows, and
  platform-specific Workshop ports as later independently gated features.

The full authoring-product scope is recorded in
[`CONSTRUCTION_SET.md`](CONSTRUCTION_SET.md). The v0.1.5 deliverable here is a
shared-library-backed inspector/provenance/preview slice, not the completed
editor.

### Documentation and API reference

- [ ] Keep `_docs/README.md` as the single navigation index and each requirement
  in one canonical milestone/audit. Redirect or remove duplicate checklists.
- [ ] Keep architecture, build, export, capability, and component documentation
  aligned with implemented behavior and evidence; distinguish planned,
  implemented, and verified states.
- [ ] Add Doxygen documentation for public APIs as components and adapters
  stabilize, covering ownership/lifetime, threading, errors, coordinates/units,
  and examples. Make undocumented declarations visible for review.
- [ ] Make Doxygen generation reproducible and validate documentation links and
  assets in CI. Publish a generated API site only through the approved release
  workflow after its URL and output are verified.

## Explicitly outside this milestone unless separately accepted

- Building a complete Construction Set, complete TES3 gameplay, or complete
  TES4/Fallout runtimes.
- Implementing Proteus itself or claiming console support. The boundary should
  permit future reuse; target-specific work needs its own milestone.
- Replacing Godot's scene/runtime model or introducing a second portable scene
  graph alongside Sunder's decoded scene and Wraithguard's content values.

## Completion gates

- Core Wraithguard builds without Godot and provides tested reconstruction
  results to at least one non-Godot consumer path.
- The Godot adapter converts the same portable results used by the Godowind
  runtime and bake path.
- The GDExtension is a narrow bridge, with substantial world reconstruction
  policy removed from `kagrenac/kagrenac-gx/src/runtime.cpp` where a portable service owns
  it.
- Godowind remains responsible for Godot UI/input/presentation and works with
  the moved content path on desktop; Android verification is recorded
  independently.
- Streamed, baked, and hybrid behavior remains coherent for tested content,
  with provenance and unsupported cases visible.
- Public APIs document ownership, lifetimes, threading, coordinates/units, and
  errors. Documentation separates planned work from completed evidence.
