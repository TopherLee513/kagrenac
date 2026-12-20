# Namespace map

Current C++ namespaces in Keening, Sunder, and Wraithguard. This is the tree
on `dev-v0.1.5-beta` after the initial source move. The new layout keeps these
names. A directory is not a namespace: Keening's `core/` headers live in
`keening`, and the Godot adapter lives in `wraithguard`.

`common/` uses `kagrenac` for shared console and inflate helpers. Vivec uses
`vivec`. Godowind uses `godowind`. Those are outside the three libraries below.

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

There is no `wraithguard::tes4` yet. When Fallout 3 or New Vegas reconstruction
starts, Wraithguard selects the game and calls the shared `keening::tes4` and
Sunder TES4-family paths. New Vegas differences are applied at that request.
They do not require a second Keening or Sunder library.

## Beta layout status

| Module | Current directory | Namespace stays |
|---|---|---|
| `keening` | `kagrenac/keening/` | `keening`, `keening::tes3`, `keening::tes4` |
| `sunder` | `kagrenac/sunder/` | `sunder`, `sunder::nif`, `sunder::scene`, `sunder::terrain`, `sunder::tes3` |
| `wraithguard` | `kagrenac/wraithguard/` | `wraithguard`, `wraithguard::types`, `wraithguard::tes3`, `wraithguard::godot_types` |

Keening and Sunder now compile through internal component object targets,
folded into the existing `keening` and `sunder` CMake targets. Their archive
filenames and namespaces are unchanged; source-family subdirectories remain a
future organization step.

Linked artifacts stay `libkeening.a` and `libsunder.a`.
