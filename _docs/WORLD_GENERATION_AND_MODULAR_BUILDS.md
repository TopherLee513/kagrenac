# World generation and future modular builds

## Application and content flow

```mermaid
flowchart LR
    Game[Game installation: plugins, archives, loose files]
    Keening[Keening: records, load order, overrides]
    Sunder[Sunder: archives, meshes, textures, audio]
    Core[Wraithguard Core: resolved engine-neutral content]
    Vivec[Vivec: CLI / TUI conversion and baking orchestration]
    GodotAdapter[Wraithguard Godot adapter: Godot resources and scenes]
    Godowind[Godowind: Godot Editor tools and game runtime]
    Unity[Future Unity adapter]
    Unreal[Future Unreal adapter]
    Native[Future native / console / WebAssembly adapters]

    Game --> Keening
    Game --> Sunder
    Keening --> Core
    Sunder --> Core
    Core --> Vivec
    Core --> GodotAdapter
    GodotAdapter --> Godowind
    Core -. future adapter .-> Unity
    Core -. future adapter .-> Unreal
    Core -. future adapter .-> Native
    Vivec -->|stream or bake| GodotAdapter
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
Godot point lights. Missing or unsupported models are hidden instead of being
represented by misleading cubes, and their identifiers are listed on the CELL
node as `kagrenac_missing_assets`.

Marker references retain their decoded marker mesh but are hidden by default.
They are visible while a Godot Editor tool is inspecting a scene. F3 toggles
marker visibility in Godowind game runs; tools can call
`GodowindRuntime.set_debug_mode(bool)` directly. The first-person controls use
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
the shared TES3-to-Godot scale and axis mapping instead of averaging placed
object positions. Teleport doors now transition directly without rotating the
door mesh or collision body. Placed LIGH definitions with fire/flicker flags
expose effect metadata, receive a lightweight flicker, and resolve their own
SNAM sound when no placed-reference SNAM overrides it. This is audio/light
groundwork; animated flame geometry and richer sound playback remain future
work. Water planes are omitted for terrain cells whose decoded height samples
are all at or above the CELL water height.

## Game and platform modularization: recommended order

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
