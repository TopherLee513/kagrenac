# GOTY build pipeline

Load-order merging remains Keening/Wraithguard data work; Godot resource and
scene output belongs to the Wraithguard-Godot adapter. The planned
[`dev-v0.1.5` boundary](milestones/DEV_V0.1.5.md) keeps that preparation shared
with Godowind streaming and leaves the GDExtension as a minimal loader/bridge.

## Goal

Keep the default Morrowind build small and predictable, while allowing an explicit
GOTY build that includes Tribunal and Bloodmoon without flattening source provenance.

`Morrowind.esm` is the default working plugin. A normal build resolves that
plugin and its masters. Use `vivec build-all --godot --goty` for the three-plugin
GOTY core; enabled ESPs may be included through the selected load order.

The authoritative order is:

1. Morrowind.esm
2. Tribunal.esm
3. Bloodmoon.esm
4. enabled ESPs in load order
5. loose Data Files assets last

## Record merge

Keening should merge records by game-specific identity, with later records replacing earlier definitions. TES3 identities are primarily `TYPE + NAME`; world records such as CELL/LAND require game-aware identity handling. Unknown records must remain lossless and be retained in the merged binary even when no semantic Godot adapter exists.

The merged document should retain a manifest containing source plugin, record identity, and winning source. This makes overrides auditable and prevents silently losing data.

## Asset merge

Assets are resolved by normalized Data Files-relative path. Source archives remain separate in the export tree. Resolution order is dependency/load order, with loose files taking precedence last.

Converted output therefore looks like:

```
tes3/data_files/
  music/
  sound/
  textures/                 # loose converted textures; final override
  Morrowind.bsa/
    meshes/
    textures/
  Tribunal.bsa/
    meshes/
    textures/
  Bloodmoon.bsa/
    meshes/
    textures/
```

An identical converted asset from two BSAs is not duplicated merely because both archives contain it. The resolver records provenance and the winning source; consumers may materialize only the selected version.

## Godot build

The full build should be deterministic and staged:

1. Parse the selected plugin set (Morrowind by default, or the explicit GOTY
   core) and resolve the dependency graph.
2. Build the merged TES3 record view.
3. Resolve asset references against all participating BSAs and loose files.
4. Convert textures before meshes so NIF material references have stable Godot targets.
5. Convert NIF/KF assets and emit Godot-friendly sidecar scenes/resources.
6. Build terrain resources and terrain scenes.
7. Emit per-record-type `.tres` indexes and world resources.
8. Build CELL/interior/exterior scenes with real PackedScene/glTF references and transforms.
9. Copy/convert loose assets last so they override BSA versions.
10. Verify every generated resource reference and report missing assets.

Stream mode does not perform these conversion stages: it creates a lightweight
Godot shell and lets Godowind load the selected plugins and assets at runtime.
The current `build-all` command establishes the baked stage order, but the
complete GOTY merge and fully-instantiated Godot scene graph are intentionally
separate implementation work. They should not be simulated by simply running
three independent conversions.
