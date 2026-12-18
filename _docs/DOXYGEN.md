# Kagrenac API Reference

Build the public API documentation with:

```sh
cmake -S . -B _build -DKAGRENAC_BUILD_DOCS=ON
cmake --build _build --target docs
```

When Doxygen is installed, HTML is written to `_build/docs/html/index.html`.
Public headers are read from Keening, Sunder, Wraithguard, Godowind, and Vivec.

## Build modes and stages

`wraithguard::BuildMode` describes the output contract. `GodotStream` writes a
runtime shell and permits only scene generation and verification; it does not
parse plugins or convert assets at build time. `GodotProject` bakes plugin data
and assets into a Godot project. `GodotHybrid` combines baked overrides with
runtime lookup. `ExportTree` and `EngineData` produce non-Godot output.

The normal baked stage graph is Parse → JSON/data → archive extraction and
asset conversion → Terrain → Tres → Scenes → Verify. The stream graph is
Scenes → Verify. `wraithguard::Pipeline::run(Stage)` rejects conversion stages
in stream mode so callers cannot accidentally bake during shell generation.

## Asset lookup

`sunder::AssetResolver` preserves the resolved source for each normalized asset
path. It checks mounted BSA archives according to plugin load order, then loose
files under Data Files, and retains discovered-archive fallback behavior for
compatibility. The source and ordering are part of the resolution result so
baked export and Godowind streaming can use the same policy.

## TES3 source units

Sunder terrain and NIF parsing preserve source-space coordinates. `GLTFExportOptions::unit_scale`
lets the caller select an output-unit conversion; its engine-neutral default is
1.0. Wraithguard's Godot adapter applies the TES3-to-meter scale to exported
terrain and meshes, and converts plugin positions at the engine boundary.
