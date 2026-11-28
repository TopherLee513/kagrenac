# Project Goals

## Dual-path assets

1. **Always (Sunder + Keening):** stream or extract → **standard** files (`.gltf`, `.png`, `.ogv`, structured data).
2. **Optional (Wraithguard):** same streams/files → **Godot** resources (`.tres`, CELL scenes, `MeshInstance3D`, `Texture2D` paths).

See `ASSET_PIPELINE.md`.

## Keening — ESM parser
- Parse ALL data from .esm/.esp into structured `WorldData`
- Stream APIs for plugins
- Morrowind (TES3) — primary target (usable)
- Oblivion / FO3 / later — future

## Sunder — asset converter
- BSA stream by entry (bytes without full extract) — done
- Videos (.bik → .ogv) — done (FFmpeg)
- Textures (.dds/.tga → .png) — done
- Models (.nif → .gltf) — **TES3 static meshes improving**; skin/morph/particles WIP
- Schema: `third_party/nif.xml` (niftools); pin develop for future updates
- `.pso`/`.vso` — archive only; no GLSL/gdshader decompile pipeline

## Wraithguard — Godot bridge (optional)
- WorldData → .tres without JSON intermediate
- Stream NIF/texture bytes from BSA via Sunder (or reuse export-tree glTF/PNG)
- Terrain / objects / NPCs placement in CELL scenes
- Never required to use Sunder or Keening alone

## Vivec — CLI
- Requires Keening + Sunder; optional Wraithguard
- Short workspace commands: extract / convert / build partial worlds
- Dash/underscore command names; staged `build-all`

## Godowind — runtime
- Play converted content in Godot Engine
- Materials via gdshader presets from NIF flags (not recovered DX bytecode)
