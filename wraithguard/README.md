# Wraithguard

See the [pipeline architecture audit](../_docs/ARCHITECTURE_AUDIT.md) for the end-to-end division of work and the exterior-cell caching plan.

Wraithguard is Kagrenac's portable content layer and optional Godot adapter.
It joins Keening's parsed records to Sunder's asset resolution and decoding,
then exposes reusable content operations to Godowind and Vivec. Its core does
not own plugin parsing, archive implementation, editor UI, or player controls.

Shared math values, transforms, colors, bounds, and deterministic typed
collections are declared in `include/wraithguard/core/types.hpp`. They are
plain C++ values; target adapters perform coordinate, unit, and representation
conversion. Reuse Sunder's `sunder::scene::Scene` for decoded NIF/KF hierarchy
and mesh data rather than maintaining another scene graph. See the
[portable types milestone](../_docs/milestones/WRAITHGUARD_TYPES.md).

The Godot adapter exposes `<wraithguard/godot_types.hpp>` as the conversion
boundary for portable Wraithguard values and Godot built-ins. It converts math
values and bounds while leaving source-game axis and unit conversion in
game-specific adapter functions. This header depends on Godot and must not be
included by `wraithguard_core` consumers.

## Responsibility boundary

| Component | Owns | Calls / provides |
|---|---|---|
| Keening | ESM/ESP containers, masters as plugin metadata, typed game records, layered world data | Wraithguard consumes stable `WorldData` and record references |
| Sunder | BSA and loose-file access, archive provenance, NIF/KF/image/audio/video decoding and conversion | Wraithguard consumes byte streams and decoded portable asset data |
| Wraithguard core | Record-to-asset association, effective lookup, portable actor/cell descriptions, coordinate and export policy | Vivec and the Godot adapter consume its engine-neutral APIs |
| Wraithguard Godot adapter | Convert portable content to Godot resources/scenes and bake project output | Godowind runtime/editor or generated Godot projects |
| Godowind | Runtime scene tree, cell lifecycle, movement, interaction, physics, lighting, menus, editor dock | Uses the adapter and runtime bindings; it does not reparse NIF formats |
| Vivec | CLI/TUI commands, inspection, and batch workflows | Orchestrates the same Keening/Sunder/Wraithguard libraries |

```text
ESM/ESP --Keening--> typed WorldData --Wraithguard core--+
                                                          +--> Vivec
BSA/files --Sunder--> bytes and decoded assets --Wraithguard Godot--> Godot resources
                                                                      |
                                                               Godowind runtime
```

Keep engine-neutral game semantics and actor state in Wraithguard core. Keep
Godot-specific node creation and resource writing in `wraithguard_godot`.
Godowind owns live scene-tree behavior. Keening and Sunder remain independent
libraries and must not acquire Godot includes.

## Core interfaces

- `wraithguard/core/tes3_content.hpp` builds portable CELL views, resolves
  record models/lights/sounds, and tracks door destinations. `ModelIndex`
  owns its lookup strings; results that point into Keening `WorldData` are
  borrowed and expire if those record vectors change.
- `wraithguard/core/tes3_actor.hpp` maps Keening NPC records to
  `ActorDefinition`, provides typed TES3 attribute and skill indices, creates
  independent mutable `ActorState`, and indexes effective NPC/RACE/CLAS/FACT/
  BSGN/SKIL records through `CharacterCatalog`. The catalog borrows records
  from `WorldData`; rebuild it after changing that data. Godowind currently
  renders placed NPC body parts and creature models when their assets resolve.
  Full actor spawning, player gender/birthsign selection, derived gameplay
  formulas, encumbrance, and complete equipment/head/hair model assembly remain
  open work.
- `wraithguard/core/model_assets.hpp` prepares Sunder model results and keeps
  selected/alternate asset provenance and structured diagnostics. It does not
  construct engine objects.
- `wraithguard/adapters/godot/` converts portable content to Godot meshes,
  resources, projects, and scenes. `Pipeline` owns baked output orchestration;
  `SceneBuilder` writes per-cell scene data. It uses Keening records and
  Sunder's decoded asset representations rather than adding another parser.

## Godot output layout

Baked and copied game content is grouped under the Godot project root:

```text
res://data_files/tes3/
├── archives/Morrowind.bsa             # original archive file
├── Morrowind.bsa/                     # extracted/converted archive entries
│   ├── meshes/
│   ├── textures/
│   └── sound/ and other source paths
├── Morrowind.esm/                     # plugin-derived data and scenes
│   ├── resources/
│   ├── scenes/interior/<cell_id>/cell.tscn
│   └── scenes/exterior/<grid_x>_<grid_y>/cell.tscn
├── music/
└── splash/
```

Other games use `tes4`, `fo3`, or `fnv`. Loose files retain their path under
Data Files. Archive entries retain their internal paths beneath their source
archive folder. Original BSA files live in `archives/` to avoid a file/directory
name collision with the expanded archive folder. Project scenes use
`res://` paths relative to the generated project root.

Stream mode generates a runtime shell and reads the user's installed files.
Baked mode parses the selected load order and writes resources/scenes. Hybrid
mode keeps baked plugin output while allowing external base-game data; its
precedence still needs full real-install validation. Per-cell scenes now carry
CELL context and reference metadata, but full self-contained gameplay
reconstruction and streamed/baked parity still need verification.

## Runtime work and limits

Godowind caches NIF meshes and LAND textures. It can prefetch a cell's unique
asset byte streams on a worker thread; Godot mesh/resource/node creation stays
on the main thread. Exterior walking now warms cell asset bytes before
constructing the region and avoids a modal loading splash, but main-thread
realization can still cause a frame hitch. Cancellation/coalescing, background
decode data ownership, and frame-budgeted node attachment remain planned.

Cell scenes and runtime loading share source placement and model association.
Rendered material/collision parity, weather and sky, VFX/flicker, complete
animation, real-install video/audio, and performance across Android remain
unverified. Missing content is reported at source, decode, or realization
boundaries; callers should retain those diagnostics rather than treating a
fallback mesh as a successful asset conversion.

## Build and verify

```sh
cmake --preset cli-desktop
cmake --build --preset cli-desktop --parallel 2
ctest --test-dir _build/cli-desktop --output-on-failure

cmake --preset godot-desktop
cmake --build --preset godot-desktop --parallel 2
ctest --test-dir _build/godot-desktop --output-on-failure
```

Use `-DENABLE_GODOT=OFF` for the portable core and CLI. Source consumers link
`Kagrenac::wraithguard_core`; Godot consumers use `wraithguard_godot` and
`godowind`. Installed static consumers still provide Keening, Sunder, and
their dependencies explicitly. `library-wasm` builds libraries; browser file
providers and complete Godot Web export support require separate validation.
See [`_docs/BUILD.md`](../_docs/BUILD.md) and the
[loader responsibility review](../_docs/LOADER_REVIEW.md).

The [Wraithguard feature-complete checklist](../_docs/milestones/WRAITHGUARD.md)
tracks portable content, Godot scene/resource exports, dependencies, and
evidence. The Godot adapter currently writes supported `.tscn` and `.tres`
forms; binary `.scn`/`.res`, complete resource parity, and self-contained
reconstruction are goals, not blanket current guarantees.

## Third-party references

The NIFTools schema/generated declarations have a separate provenance review.
OpenMW, NifSkope, and NifTools are references for format behavior only. Do not
copy their implementation code. See [`_docs/PROVENANCE.md`](../_docs/PROVENANCE.md).
