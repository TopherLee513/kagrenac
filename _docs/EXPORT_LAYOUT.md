# Kagrenac export layout (frozen contract)

Version: **0.2.2** — mesh bake stable; cell scenes are a vertical slice.

## Tree

```text
<selected_data_files_output>/
  tes3/                              # game_id
    Morrowind.esm/                   # plugin-derived data and scenes
      scenes/ ...
      terrain/ ...
      resources/ ...
    Morrowind.bsa/                   # per-BSA converted assets
      textures/ meshes/ video/ ...
    archives/
      Morrowind.bsa                  # optional copy of original archive
    music/ sound/ video/ ...         # loose Data Files assets, relative to Data Files
  tes4/                              # other games have independent roots
    ...
```

## Rules

1. CLI/TUI `set-data-files-output` or the Vivec GUI output-folder picker selects
   the folder above. `--export` can override it for one command. Engine-neutral
   and command-line exports are placed under `<selected_output>/<game_id>/`.
2. Godot project/editor bakes stay in the project at `res://data_files/<game_id>/`.
   Runtime-only Godot bakes use app-private `user://data_files/<game_id>/`.
3. Plugin-derived output is grouped by plugin name; BSA-derived output by archive
   filename; loose assets retain their relative Data Files paths.
4. **`raw/` is disposable.** After a successful convert batch:
   ```bash
   vivec clean-raw --all
   ```
5. **Sidecar JSON** next to meshes: `*.effects.json` schema id `kagrenac.nif_sidecar.v1`
   (lights, cameras, non-mesh FX). Do not rename without bumping the schema id.
6. **Collision:** optional sibling `*_col.gltf` when separate collision export is on.
7. **`.kf` files are not meshes.** Skipped by `convert-meshes`; future `convert-kf`.
8. **Sunder never requires Godot.** Wraithguard is optional (`ENABLE_GODOT`).

## Commands (happy path)

```bash
# 1) Workspace
vivec workspace-init
vivec set-data-files "/path/to/Morrowind/Data Files"
vivec set-data-files-output ./data_files

# 2) Assets (Sunder via Vivec)
vivec get-textures
vivec get-meshes          # or convert-meshes
vivec convert-videos      # optional
vivec clean-raw --all

# 3) Godot slice (ENABLE_GODOT build)
vivec export-scene        # or export-cells
# → <data_files-output>/tes3/Morrowind.esm/scenes/<Cell>/cell.tscn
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
