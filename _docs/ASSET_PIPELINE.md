# Asset pipeline contract

Keening owns plugin records; Sunder owns game asset formats; Wraithguard/Godowind adapt those results to Godot. CLI conversion and Godot project generation are optional consumers of the same engine-neutral parsing libraries.

## Modes

| Mode | Build time | Runtime |
|---|---|---|
| Stream (`--stream`) | Writes the Godot shell and extension; does not parse plugins or convert assets. | Godowind reads selected plugins, masters, BSAs, loose files, cells, and terrain from the install. |
| Baked (`--godot`) | Parses the selected load order, refreshes asset references, and writes converted project data. Morrowind is the default; `--goty` adds Tribunal/Bloodmoon. | Loads the generated Godot resources. |
| Hybrid (`--hybrid`) | Bakes requested data. | Uses baked resources first and the runtime resolver for missing content. |

## Resolution and outputs

Normalize asset paths to Data Files-relative case-insensitive lookup keys. Resolve BSAs in plugin/load order, then use a matching loose file. The working plugin's BSA is selected by default for single-archive Vivec commands. Keep provenance so an asset can be traced to a BSA or a loose file.

`sunder::AssetResolver` checks loose Data Files first, then declared masters,
the active plugin's archive, and unrelated discovered archives as a
compatibility fallback. Vivec and Wraithguard use the returned provenance
without extracting an archive for metadata-only resolution.

For plugin-focused asset work, Keening identifies path-bearing references and
Sunder performs only the requested scan or conversion:

```text
vivec scan-assets
vivec get-plugin-assets
```

Scans inspect loose files and BSA directory tables without extracting entries.
Plugin asset indexing resolves referenced meshes, textures, sounds, and related
objects against Data Files and preserves the selected source and all candidates.
Loose files take precedence over archive entries; archives retain their archive
namespace in converted output.

Common engine-neutral outputs include PNG, glTF, and audio/video copies when the optional converter is available. Godot-only outputs include resources, scenes, and runtime nodes. Do not make the shared parser libraries depend on Godot resource classes.

```text
Data Files / plugins
    ├── Keening: records, load order, CELL/LAND data
    └── Sunder: BSA entries, NIF/KF, textures, audio/video, terrain buffers
             ├── Vivec: optional command-line conversion/export
             ├── Wraithguard: optional baked Godot resources/scenes
             └── Godowind: live streamed Godot nodes
```

For slow PCs, keep Stream mode small and load only selected plugin masters, their BSAs, and requested cells/tiles. Cache indexes outside the Godot project; decode referenced assets on demand. A browser viewer should use the same portable interfaces with chunked file reads rather than pre-converting an entire install.

## Current limitations

The Emscripten preset is an experimental build of core libraries, not a browser runtime. A cross-engine `WorldQuery`/`AssetSource` API is still needed before web, Unity, or Unreal adapters can reuse the data path. See [`ARCHITECTURE.md`](ARCHITECTURE.md).
