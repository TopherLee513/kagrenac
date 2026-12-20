# Godowind runtime streaming

This describes the current stream behavior. The planned `dev-v0.1.5` path
moves reusable record/asset/world reconstruction from `GodowindRuntime` into
Wraithguard core, Godot object/resource realization into the Wraithguard-Godot
adapter, and leaves the GDExtension as the narrow bridge. Godowind continues
to own UI, input, presentation, and high-level runtime scheduling. See
[architecture](ARCHITECTURE.md) and
[`DEV_V0.1.5.md`](milestones/DEV_V0.1.5.md).

Godowind **stream mode is not an export/conversion mode**. A generated streamed
Godot project contains only the application shell:

- `project.godot`
- `scenes/main.tscn` + `scripts/kagrenac_main.gd`
- `addons/godowind/` (GDExtension descriptor + native library)

At runtime the menu accepts either the Morrowind install directory or its
`Data Files` directory. `Morrowind.esm` is selected by default; Tribunal,
Bloodmoon, and add-on plugins are optional selections. Keening adds selected
plugins' masters automatically, and Sunder mounts only the BSAs in that selected
load order. Loose files are checked after archives.

When a CELL is requested, referenced NIF bytes are read directly from a loose
file or BSA entry and decoded in-memory. No NIF, texture, audio, terrain, or
collision file is written as part of the streamed *build* path.

## CLI

```bash
vivec use "/path/to/Morrowind/Data Files"
vivec use Morrowind.esm
vivec build-all --stream
# or: vivec build-all --stream --godot-project ./my_stream_project
```

`--stream` defaults the Godot project root to `./_godot` when unset (never into
`kagrenac/vivec/`, component source dirs, or the repo root).
It does **not** parse ESM files or convert assets at build time.

The runtime menu persists the install path and plugin selection in Godot's
`user://godowind.cfg`. Its current game selector supports Morrowind; Oblivion is
reserved for a later TES4 runtime.

## Baked mode (for comparison)

```bash
vivec build-all --godot
# Builds Morrowind.esm by default.
vivec build-all --godot --goty
# Includes Morrowind.esm, Tribunal.esm, and Bloodmoon.esm in master order.
```

## Intended runtime flow

```text
Data Files
  -> load order / overrides
  -> Keening records (layered WorldData)
  -> Sunder asset streams
  -> Wraithguard in-memory builders
  -> Godot runtime nodes/resources
```

Baked and hybrid modes remain responsible for materializing reusable project
assets. Streaming is for testing and ultimately for running the original
installed data directly, much like the original game's data-driven runtime.
