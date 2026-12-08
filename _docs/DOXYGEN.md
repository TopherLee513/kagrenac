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

## TES3 world scale

`sunder::tes3_to_godot` is the shared conversion factor, currently `1 / 69.99`
Godot units per Morrowind unit. Terrain dimensions and heights, NIF geometry,
reference placement, collision, and camera defaults must use this same factor.
An exterior cell is 8192 TES3 units wide, or about 117 Godot units after
conversion. Do not scale vertical terrain while leaving horizontal placement
at raw game-unit dimensions.
