# Project Goals

## Dual-path assets

1. **Always (Sunder + Keening):** stream or extract → **standard** files (`.gltf`, `.png`, `.ogv`, structured data).
2. **Optional (Wraithguard):** same streams/files → **Godot** resources (`.tres`, CELL scenes, `MeshInstance3D`, `Texture2D` paths).

See `ASSET_PIPELINE.md`.

## Dual runtime (target architecture)

Two ways to run content — both are intentional; neither replaces the other:

| Mode | Behavior |
|------|----------|
| **Install-native** | Point at `Morrowind/Data Files` (BSA + loose files + plugins). Stream/decode BIK, NIF, DDS, ESM at runtime (custom loaders / Sunder+Keening APIs). Closest to a `Morrowind.exe` replacement without a full import bake. |
| **Native Godot project** | Offline convert with Vivec → standard media + optional `.tres`/scenes. Ship a normal Godot project/export. |

- **Copy as-is:** `.mp3`, `.wav` (and similar already-playable audio).
- **Convert:** `.bik` → `.ogv`/`.mp4`, `.dds`/`.tga` → `.png`, `.nif` → `.gltf`, plugins → structured data / optional Godot resources.
- **Inventory:** Vivec should eventually track every path under Data Files and report convert / copy / unsupported.

Godot `ResourceLoader` / `ResourceFormatLoader` for raw `.bik` and `.nif` belongs in **Godowind** (after Keening+Sunder+Vivec are solid).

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
- Longer term: optional loaders that stream original Data Files assets (BIK/NIF/BSA) without a full bake
- Exported games: prefer pre-converted media; embed libav only when on-device BIK convert is required (Android)
