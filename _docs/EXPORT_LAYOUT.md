# Kagrenac export layout (frozen contract)

Version: **0.2.2** — mesh bake stable; cell scenes are a vertical slice.

## Tree

```text
<export_root>/
  tes3/                              # game_id
    data_files/
      Morrowind.bsa/                 # per-BSA folder (archive file name)
        textures/                    # converted PNG (lowercase names)
        meshes/                      # converted glTF (+ optional *_col.gltf)
        video/                       # converted OGV (singular "video")
        icons/ bookart/              # converted images when using get-images
        raw/                         # optional extracts — delete after convert
          meshes/ textures/ ...
      Morrowind.json                 # optional plugin JSON (Keening)
    scenes/                          # Wraithguard CELL output
      <CellEditorId>/
        cell.tscn                    # Godot 4 text scene (hierarchy + mesh hints)
```

## Rules

1. **Converted outputs are canonical** for Godot projects (`textures/`, `meshes/`, `video/`).
2. **`raw/` is disposable.** After a successful convert batch:
   ```bash
   vivec clean-raw --all
   ```
3. **Sidecar JSON** next to meshes: `*.effects.json` schema id `kagrenac.nif_sidecar.v1`
   (lights, cameras, non-mesh FX). Do not rename without bumping the schema id.
4. **Collision:** optional sibling `*_col.gltf` when separate collision export is on.
5. **`.kf` files are not meshes.** Skipped by `convert-meshes`; future `convert-kf`.
6. **Sunder never requires Godot.** Wraithguard is optional (`ENABLE_GODOT`).

## Commands (happy path)

```bash
# 1) Workspace
vivec workspace-init
vivec set-data-files "/path/to/Morrowind/Data Files"
vivec set-export ./export

# 2) Assets (Sunder via Vivec)
vivec get-textures
vivec get-meshes          # or convert-meshes
vivec convert-videos      # optional
vivec clean-raw --all

# 3) Godot slice (ENABLE_GODOT build)
vivec export-scene        # or export-cells
# → <export>/tes3/scenes/<Cell>/cell.tscn
```

Open `cell.tscn` in Godot 4. Nodes are placed; assign/import glTF using
`editor_description` paths under your project’s copy of `meshes/`.

## Sidecar (summary)

| Field group | Purpose |
|-------------|---------|
| `nodes` | Hierarchy / names |
| `lights` | → OmniLight3D / DirectionalLight3D |
| `cameras` | → Camera3D |
| controllers / particles | Partial — richer data later |
| `mesh` | Relative glTF reference when present |
