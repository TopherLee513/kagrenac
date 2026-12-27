# Namespace map

Current C++ namespaces in Keening, Sunder, Wraithguard, Kagrenac-GX, and
Workshop on `dev-v0.1.5`. A directory is not a namespace: Keening's `core/`
headers live in `keening`, and the Godot adapter lives in `wraithguard`.

`common/` uses `kagrenac` for shared console and inflate helpers. Workshop
source currently preserves the `vivec` namespace and executable for source/API
compatibility. Kagrenac-GX uses `godowind` for its existing GDExtension ABI.
Godowind GDScript is not part of the C++ namespace tree.

## Keening

```text
keening                          plugin container, load order, FormID, saves
  tes3                           Morrowind records, world data, validation
    mwscript                     Morrowind script parser
  tes4                           Oblivion, Fallout 3, and New Vegas records
```

There is no `keening::fo3` or `keening::fnv`. Fallout 3 and New Vegas are
`keening::tes4` with a game context. Wraithguard asks for the game; the
shared parser applies that game's field differences.

Core types such as `FormID`, the ESM reader, and the load-order resolver are
`keening`, even though the headers are under `kagrenac/keening/include/keening/core/`.

## Sunder

```text
sunder                           archives, asset resolution, image, video, glTF
  nif                            NIF document, reader, scene, and nif.xml schema
  scene                          portable decoded scene and scene JSON
  terrain                        terrain mesh export from supplied height data
  tes3                           TES3 BSA helpers, sky, and TES3 glTF export
```

Image, video, DDS, TGA, BIK, and the asset resolver are `sunder`, not child
namespaces. The beta directories `sunder-archive`, `sunder-image`,
`sunder-video`, and `sunder-audio` are CMake object libraries. They still
archive into `libsunder.a` and should not rename these namespaces just to
match the folder. `sunder-archive` owns `.bsa` reads and loose Data Files
lookup. It returns bytes and provenance. The other subprojects decode those
bytes.

`sunder::nif` is the mesh parser. RapidXML and `nif.xml` belong with it. A
later TES3 versus TES4-family split can be a directory split inside mesh.
Oblivion, Fallout 3, and New Vegas stay on the TES4-family side of that split.

## Wraithguard

```text
wraithguard                      model lookup and the Godot adapter
  types                          portable math, colors, bounds, collections
  tes3                           TES3 content, actors, and saves
  godot_types                    Godot conversion boundary; not for core builds
```

Adapter sources under `kagrenac/wraithguard/adapters/godot/` are namespace
`wraithguard`, except `wraithguard::godot_types`. Core code must not include
that header.

Wraithguard now has `wraithguard::tes4` APIs for actors, quests, environment,
navigation, and terrain. Fallout 3 and New Vegas use those TES4-family
interfaces with game context; the record and asset libraries do not need
duplicated game-specific namespaces.

## v0.1.5 layout status

| Module | Current directory | Namespace stays |
|---|---|---|
| `keening` | `kagrenac/keening/` | `keening`, `keening::tes3`, `keening::tes4` |
| `sunder` | `kagrenac/sunder/` | `sunder`, `sunder::nif`, `sunder::scene`, `sunder::terrain`, `sunder::tes3` |
| `wraithguard` | `kagrenac/wraithguard/` | `wraithguard`, `wraithguard::types`, `wraithguard::tes3`, `wraithguard::godot_types` |
| Kagrenac-GX | `kagrenac/kagrenac-gx/` | `godowind` (GDExtension ABI compatibility) |
| Godowind project | `kagrenac/godowind/` | GDScript-facing class names and addon identifiers stay `godowind` |
| Workshop | `kagrenac/workshop/` | `vivec` compatibility namespace and command outputs |

Kagrenac-GX now keeps the Godot runtime facade in `src/runtime.cpp` and
separates CELL realization, terrain streaming, worldspace resolution, and
video/archive conversion into `src/runtime/runtime_cell.cpp`,
`runtime_terrain.cpp`, `runtime_world.cpp`, and `runtime_video.cpp`. These are
internal static components, not new exported extension binaries.

Keening and Sunder compile through internal component object targets. Sunder
still folds those objects into `libsunder.a`. Keening installs `libkeening.a`
(core) plus `libkeening_tes3.a` and `libkeening_tes4.a`; the INTERFACE target
`keening` default-links the enabled families. Namespaces are unchanged.
