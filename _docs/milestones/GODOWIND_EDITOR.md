# GODOWIND EDITOR

All items are initially unchecked. Mark complete only with implementation and verification evidence.

## Dock

- [x] Resizable scrollable tabbed dock (Godot's dock sizing plus a scrollable Game & Load Order tab)
- [ ] Game installation and workspace settings
- [x] Game/Load Order tab or separate tabs
- [ ] Master dependency validation
- [ ] Enable, disable and reorder plugins
- [ ] Persistent settings
- [ ] Progress, cancellation and diagnostics
- [ ] Review `kagrenac_main.gd` responsibilities and split loading, workspace, and background tasks into focused scripts where ownership is clear
- [ ] Keep orchestration in the main scene script and verify startup, cancellation, and error reporting after the split
- [ ] Loading-screen layout for wide displays with splash art beside a contextual hints/details panel

## Terrain

- [x] Morrowind exterior grid center and radius selection
- [x] Save streamed LAND meshes as compressed Godot ArrayMesh resources and a reusable region scene
- [ ] Vertices, normals, UVs, indices and tangents
- [ ] LAND textures and materials
- [ ] Collision
- [ ] Optional water and LOD
- [ ] Optional cell PackedScenes
- [ ] Missing VHGT fallback
- [ ] Adjacent cell seams
- [x] Refuse to overwrite an existing mesh or region scene; incremental update/replace remains planned
- [ ] Verify streamed and baked terrain

## Media

- [ ] BSA and loose Data Files discovery
- [ ] Per-category skip/copy/extract/convert/bake
- [ ] Copy Music
- [ ] Copy Sound
- [ ] Extract archive audio
- [ ] Convert supported videos
- [ ] Convert textures
- [ ] Icons, Splash and BookArt
- [ ] Convert NIF meshes
- [ ] Resolve mesh textures and materials
- [ ] Collision extraction
- [ ] KF animations
- [ ] Relative paths and provenance
- [ ] Cross-archive deduplication
- [ ] Skip unchanged assets
- [ ] Shared Vivec pipeline
- [ ] Verify Godot output

## Verification log

| Commit | Build/test evidence | Status or blocker |
|---|---|---|
| `feature/editor-dock-expansion` | `cmake --build --preset godot-desktop --parallel 2`; `ctest --preset godot-desktop` (12/12); Godot 4.3 headless `addons/godowind/tests/editor_dock_smoke.gd` | Scrollable Game & Load Order tab, with the status panel kept visible. Terrain controls remain in this tab pending the terrain feature. |
| `feature/editor-terrain-baking` | `cmake --build --preset godot-desktop --parallel 2`; `ctest --preset godot-desktop` (12/12); Godot 4.3 headless dock/bake smoke check | Added Terrain tab and compressed per-grid ArrayMesh resources plus `terrain_region.tscn`. Synthetic mesh save/reload, outside-project path rejection, and overwrite refusal pass. Real Morrowind streamed-versus-baked visual/material/collision parity remains unverified. |
| `feature/editor-media-pipeline` (in progress) | Desktop build; Godot 4.3 headless dock/media-copy smoke check; 12/12 CTest | Initial loose-file slice copies selected Data Files categories with original bytes and relative paths, skips existing files, and restricts output to `res://`. BSA access, conversions, provenance, and full category workflow are still pending. |
| | | |
