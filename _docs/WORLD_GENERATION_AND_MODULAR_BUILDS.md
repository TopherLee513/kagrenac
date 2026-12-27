# World generation and future modular builds

This page records current world-generation behavior and possible build
modularity work. The `dev-v0.1.5` target boundary is canonical in
[`ARCHITECTURE.md`](ARCHITECTURE.md) and
[`milestones/DEV_V0.1.5.md`](milestones/DEV_V0.1.5.md): Wraithguard core owns
portable reconstruction, its Godot adapter owns Godot realization, the
GDExtension is a thin bridge, and Godowind consumes/presents the result. The
runtime observations below are not evidence that this refactor is complete.

## Application and content flow

```mermaid
flowchart LR
    Game[Game installation: plugins, archives, loose files]
    Keening[Keening: records, load order, overrides]
    Sunder[Sunder: archives, meshes, textures, audio]
    Core[Wraithguard Core: resolved engine-neutral content]
    Vivec[Vivec: CLI / TUI conversion and baking orchestration]
    GodotAdapter[Wraithguard-Godot adapter: Godot realization and resources]
    GDExtension[Minimal GDExtension bridge: marshal, invoke, and load]
    Godowind[Godowind: project, UI, input, and runtime presentation]
    Unity[Future Unity adapter]
    Unreal[Future Unreal adapter]
    Native[Future native / console / WebAssembly adapters]

    Game --> Keening
    Game --> Sunder
    Keening --> Core
    Sunder --> Core
    Core --> Vivec
    Core --> GodotAdapter
    GodotAdapter --> GDExtension
    GDExtension --> Godowind
    Core -. future adapter .-> Unity
    Core -. future adapter .-> Unreal
    Core -. future adapter .-> Native
    Vivec -->|shared portable interpretation| Core
    Godowind -->|request/consume| GDExtension
```

Vivec and Godowind are clients of the shared content pipeline. Keening owns
plugin semantics, Sunder owns asset decoding, Wraithguard owns portable resolved
content, and target adapters own engine resource creation. Streaming and baking
should call the same interpretation path; only realization and serialization
vary by target.

## TES3 world generation status

The Godowind runtime now uses Keening's full layered TES3 interpretation in
both game and terrain loading. Plugin layers retain load order and record
overrides; LTEX records are normalized by their TES3 texture index before LAND
sampling. Runtime CELL nodes expose their record fields and resolved placements
as a `TES3CellData` Resource at `addons/godowind/tes3/cell_data.gd`.

CELL metadata feeds ambient/sunlight/fog settings, exterior water planes,
region weather probabilities, and region sound identifiers. The attached
`TES3CellData` snapshot retains CELL flags, grid, water, ambient, fog, map,
reference-count, and REGN climate/weather fields alongside placed references.
LAND and LTEX build
the textured terrain and collision. STAT, DOOR, LIGH, and other model-bearing
references resolve through the shared model index and Sunder BSA/loose-file
streams. DOOR references retain transition metadata. LIGH placements create
Godot point lights. Missing assets are listed on the CELL node as
`kagrenac_missing_assets`.

F3 toggles the Debug HUD, authored markers, door and sound-emitter markers,
and missing-mesh indicators. Door and sound-emitter markers use their own
models when available and distinct fallback shapes when those models are
missing. Tools can call `GodowindRuntime.set_debug_mode(bool)` directly. The first-person controls use
the TES3 GMST run, sneak, and jump multipliers when present, with defaults for
movement speed and gravity (the player stat-driven movement formula is not yet
implemented). E (and legacy F) uses
doors, Shift runs, Ctrl toggles sneak, Space jumps, and captured mouse movement
looks around. ESC releases the pointer; a mouse click captures it again.

CELL-attached SNAM references resolve through SOUN and play as positional
Godot audio when Sunder can read the source and Godot supports WAV, OGG, or MP3.
The runtime exposes `play_background_music(path)` and starts the verified TES3
exploration track when entering the prison ship. Audio playback remains a
Godot runtime responsibility.

TES3 does not define the TES4-style WEAT record. Its regional weather input is
REGN's weather chance table, which is retained in `TES3CellData` as groundwork;
weather simulation and sky transitions are not yet complete. The current
day/night cycle is a lightweight adjustable sun/ambient cycle (`fTimeScale` is
honored if a plugin defines it; base TES3 does not store the active game clock
in its plugin records). It does not yet
restore a saved in-game date/time or reproduce TES3 weather blending, animated
weather, region-specific sky effects, or the full Morrowind water shader.

Sunder currently decodes only the NIF features supported by its parser and the
Godot adapter. A reference whose model format or NIF feature is unsupported is
reported rather than silently substituted. “All statics” therefore means all
placed references are traversed and resolved; complete visual fidelity still
depends on expanding decoder coverage and is not claimed by this milestone.

The Seyda Neen exterior smoke check against the local Morrowind installation
confirmed that the chargen prison boat, its plank model, and the common/Nord
house models decode and instantiate. Exterior collision now includes placed
environment definitions from STAT, CONT, DOOR, ACTI, and LIGH records, so
buildings, rocks, trees, and the ship use the decoded mesh collision where
available. Markers remain excluded. The checked cell produced 286 environment
collision bodies, including the chargen boat and a Nord house. This is a
single-install smoke check, not a guarantee that every game asset decodes.

Remaining gaps observed in that same cell: the Silt Strider NIF is available
but Sunder rejects its `NiKeyframeData` rotation keys; the mushroom reference
has no resolved MODL in the loaded Keening data; and placed NPC meshes are not
rendered by the current runtime. These are separate parser, record-data, and
actor-rendering issues. Lighting, weather simulation, and water improvements
remain the next environment milestone.

Exterior streaming follows the player across TES3 grid boundaries. It keeps a
one-cell radius around the active grid (up to a 3×3 active region) and retains
the overlapping terrain/CELL roots while adding newly entered rows and
unloading distant roots. OpenMW documents an active exterior load distance of
one as its default and separates background preloading from rendering; the same
split is the recommended next optimization here. Godowind currently loads
synchronously and does not yet implement prediction, background preload, or
terrain LOD. The Options render-distance value controls camera visibility only
until those systems exist. See [OpenMW cell settings](https://openmw.readthedocs.io/en/openmw-0.46.0/reference/modding/settings/cells.html).

The New Game spawn now uses the conventional TES3 Census Office position in
`Imperial Prison Ship` (61, -135, 24 game units; 340° yaw), transformed through
the Wraithguard Godot adapter's TES3 scale and axis mapping instead of averaging placed
object positions. Teleport doors now transition directly without rotating the
door mesh or collision body. Placed LIGH definitions with fire/flicker flags
expose effect metadata, receive a lightweight flicker, and resolve their own
SNAM sound when no placed-reference SNAM overrides it. This is audio/light
groundwork; animated flame geometry and richer sound playback remain future
work. Water planes are omitted for terrain cells whose decoded height samples
are all at or above the CELL water height.

## Game and platform modularization: recommended order

## Godowind-GX runtime component split

Godowind's gameplay/runtime facade remains a large orchestration translation
unit and needs further extraction. Runtime components now live under
`kagrenac/kagrenac-gx/src/runtime/`: TES4-family CELL realization, exterior LAND streaming,
and BIK conversion are separate position-independent static component
libraries (`godowind_runtime_world`, `godowind_runtime_terrain`, and
`godowind_runtime_video`). Godowind-GX still ships as one shared extension;
these are internal compile and ownership boundaries, not extra runtime
binaries. The methods remain members of `GodowindRuntime` so they can use its
game state, asset resolver, caches, and Godot adapter without duplicate APIs.

The component archives link in the configured order with the runtime video
archive before terrain and CELL realization, followed by the adapter, core, and
Godot libraries. Each component archive is scanned once; the adapter is not
privately linked into the components. The previous alpha smoke checks were:
Morrowind loaded 2,538 CELLs/1,390 LANDs and built terrain grid `23_7`; Oblivion
loaded 35,494 CELLs and built `ImperialDungeon01` (434 references, 371 visuals,
305 collision bodies, and a start marker). Fallout 3 loaded 42,410 CELLs/40,256
LANDs/51 LTEXs and built `Vault101Demo` (539 references, 367 visuals, 47
colliders, no start marker). These checks do not complete either TES4 game's
world generation milestone.

The TES4 LAND index/API includes the owning WRLD FormID. Oblivion's basename-only
LTEX paths now resolve under `textures/landscape/`; a headless run against the
installed `Oblivion.esm` and mounted archives resolved all four base quadrant
textures on grid `(-10,-1)` in worldspace 60 and created its CELL water plane.
The same grid was streamed as a 5×5 region: 25 tiles loaded (9 at step 1 and
16 at step 2). Fallout 3 uses LTEX `TNAM` links to `TXST`; Keening now retains
that link and the runtime resolves the first TX00 path. Synthetic assertions
pass, and installed `Fallout3.esm` produced four textured surfaces and water on
its checked worldspace-60 grid `(-10,-1)`. The derived terrain tessellation
keeps full-resolution edge bands. These are focused smoke checks, not full
visual terrain sign-off: alpha VTXT blending, edge/seam inspection, LOD step-4
verification, and cell-transition streaming remain open. See the [xEdit FO3
LTEX schema](https://tes5edit.github.io/fopdoc/Fallout3/Records/LTEX.html) and
[LAND layer schema](https://tes5edit.github.io/fopdoc/Fallout3/Records/LAND.html).

Extract future libraries around cohesive responsibilities and clear dependency
direction: asset/archive/media access, TES3 world/terrain realization, gameplay
systems and save state, then editor-facing services. Keep thin orchestration and
GDExtension registration in the GX target. Before each extraction, trace shared
helpers and state ownership; avoid cyclic static-library links and avoid empty
per-game targets. A component is complete only after the configured Godot target
links and a smoke check exercises its real runtime path.

Do not begin with a target per game/platform combination. Keep content semantics
and platform capabilities as separate build axes:

1. Inventory game-specific code and assumptions in Keening, Sunder, Wraithguard,
   and Godowind. Keep the verified TES3 path as the baseline and record each
   parser/decoder's real game coverage.
2. Establish `keening_core`, `sunder_core`, and `wraithguard_core` boundaries
   around shared format and engine-neutral interfaces. Extract game semantics
   only when they have a real implementation; do not create empty game targets.
3. Move TES3-specific record interpretation and world semantics behind selectable
   TES3 modules. Then add TES4, FO3, and FNV modules based on their existing
   verified parsers, with shared ESM/BSA/NIF logic remaining reusable.
4. Add build options for enabled games and target adapters. A TES3-only build
   must not link TES4/Fallout record implementations. A Godot build adds only
   `wraithguard_godot` and Godowind; a portable Vivec build does not acquire
   godot-cpp.
5. Audit platform-sensitive APIs (filesystem, threading, memory mapping,
   exceptions, RTTI, alignment, endianness, dynamic linking, graphics/audio)
   before adding platform profiles. Keep platform selection independent from
   game selection so combinations such as TES3+Android or TES3+Wii U do not need
   their own content-library rewrites.
6. Add cross-game and cross-platform CI configurations as toolchains become
   available. Report console builds only after actual devkitPPC/GX, GX2,
   PSL1GHT, or nxdk builds.

Longer term, Keening's lossless record model and edit/serialize path can support
plugin conversion, while Sunder can grow full BSA create/extract/convert
workflows. Rebuilding content between games requires explicit record and asset
semantic mappings and verification; it is not a consequence of shared parsers
alone. Switching games inside Godowind likewise requires reloading the selected
game modules, load order, archives, and runtime state; it is not currently a
verified seamless feature.
