# Sunder NIF Pipeline

The NIF importer is deliberately split into format, binary-reading, document, scene, and export layers.

## Supported formats

- TES3 / Morrowind: NetImmerse 4.0.0.2.
- Oblivion-era Gamebryo 20.x layouts, with version-dependent fields.

## Why this fixes the old parser

The previous implementation mixed block indexing, field decoding, and scene conversion in one sequential parser. A single incorrect field width shifted the cursor and made every subsequent block unreadable.

The new implementation keeps:

1. `Reader` — bounds and primitive decoding.
2. `Document` — header, block types, block indices, optional block sizes.
3. `Scene` — version-specific block decoding and original block-index references.
4. `NIFConverter` — public compatibility API and glTF export.

TES3 4.0.0.2 uses the older inline block-type representation, while later NIF versions use a block-type table. The reader handles both.

## Important field-width rules

TES3 4.0.0.2 uses 32-bit NIF booleans in the legacy structures and 16-bit geometry-data flags. Bethesda/Gamebryo 20.x uses the later 8-bit boolean fields and versioned property/geometry layouts. The importer selects the layout from the file version instead of applying one layout to every NIF.

`NiAlphaProperty` is retained as portable `sunder::scene::Material` metadata. Its blend-enable and alpha-test-enable bits select opaque, blended, or masked alpha; the threshold byte becomes a normalized cutoff. Alpha testing takes precedence when both flags are set, which preserves cutout foliage. Scene JSON writes these optional fields and old JSON defaults to opaque. The Godot adapter maps masked alpha to alpha scissor and blended alpha to standard alpha transparency; the cutoff remains source data until the adapter applies it.

## Build verification

The source tree was configured with:

```text
-DENABLE_GODOT=OFF
-DENABLE_CLI=ON
-DSUNDER_BUILD_VIDEO=OFF
-DKAGRENAC_USE_VENDORED=ON
```

and the complete non-Godot build completed successfully.

A synthetic TES3 4.0.0.2 triangle and synthetic Gamebryo 20.0.0.4 triangle both parsed and exported to glTF successfully.

A 200-mesh retail Oblivion sample, mostly Gamebryo 20.0.0.4 with some 10.2.0.0
and two NetImmerse 10.0.1.2 files, now parses 200/200 through `Document::parse`
and `Scene::parse`. That run did not export glTF. 10.0.1.2 blocks may be
preceded by a zero dword, and Havok material at that version is one uint.
Versions through 20.0.0.4 have no per-block size table, so one bad field length
still desynchronizes later blocks.

## Schema layer

Sunder vendors `third_party/nif.xml` from NifTools as the format schema and uses a small RapidXML-compatible loader (`sunder::nif::Schema`) to expose NIF type definitions, inheritance metadata, and field declarations to native C++ tooling. The schema is deliberately separate from the binary reader: conversion still produces strongly typed Sunder scene data, while schema metadata provides a single maintained description of the serialized format and better diagnostics.

The current TES3 reader remains specialized while the schema layer is introduced incrementally. This is intentional: Morrowind's 4.0.0.2 files contain historical serialization quirks that must be validated against real Bethesda assets before replacing hand-written compatibility logic.

## KF and animation

NIF and KF handling stay engine-independent:

```text
NIF/KF -> NIF document -> Sunder scene/animation -> glTF/GLB
                                         └── optional Wraithguard import
```

The process-wide NIF schema is loaded through `NifSchema::instance()` and
installed as runtime data under `share/kagrenac/nif.xml`. KF inspection uses
the same document model. Full keyframe-track materialization and NIF-plus-KF
animation baking are not complete for every controller and block type.

Embedders can call `sunder::nif::configure_default_nif_xml_path()` before any
NIF/KF parsing to select a runtime-writable schema location. Godowind's Android
startup downloads the pinned schema snapshot into `user://nif.xml`, validates
its SHA-256 and XML shape, then configures Sunder to read that path. A verified
cache is usable offline; first-time startup waits for a successful download
before entering mesh-loading flows. Desktop builds continue to use the installed
schema path. The schema's upstream GPL provenance is still a release licensing
item; fetching it at runtime does not resolve that issue.

Wraithguard's `prepare_model` returns the Sunder-owned portable scene plus
resolved texture provenance and diagnostics. `prepare_animation` does the same
for Morrowind KF clips, and `bind_animation` matches case-insensitive KF channel
names to nodes in that portable scene. The Godot bake pipeline now exports
referenced KF clips as glTF animation files alongside converted meshes. This
does not yet merge channels into a skeleton-bearing glTF, emit Godot
AnimationLibrary resources, or guarantee all controller/interpolation cases;
unmatched bone names are returned as diagnostics for the caller.

Android currently skips BIK conversion in the start/title flow because that
native conversion path is the reported startup crash point. The game continues
without cinematic playback; this guard does not fix Android FFmpeg itself.
