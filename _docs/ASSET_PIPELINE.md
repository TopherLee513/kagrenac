# Asset pipeline contract

Keening owns plugin records and game semantics; Sunder owns archive/asset
access, decoding, and provenance; Wraithguard core owns portable reconstruction.
The planned v0.1.5 boundary puts Godot realization and Godot serialization in
the Wraithguard-Godot adapter, with the GDExtension as a minimal bridge and
Godowind as the UI/input/presentation consumer. The current runtime still has
some reconstruction work in `kagrenac/kagrenac-gx/src/runtime.cpp`; see the
[architecture audit](ARCHITECTURE_AUDIT.md) and
[`dev-v0.1.5` plan](milestones/DEV_V0.1.5.md).

## Modes

| Mode | Build time | Runtime |
|---|---|---|
| Stream (`--stream`) | Writes the Godot shell and extension; does not parse plugins or convert assets. | Current runtime queries selected plugins, masters, BSAs, loose files, cells, and terrain; target path will use shared Wraithguard reconstruction and adapter realization. |
| Baked (`--godot`) | Parses the selected load order, prepares content through shared libraries, and writes converted project data. Morrowind is the default; `--goty` adds Tribunal/Bloodmoon. | Loads the generated Godot resources. |
| Hybrid (`--hybrid`) | Prepares and bakes requested data through shared content services. | Uses baked resources first and the runtime adapter path for missing content. |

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
             └── Wraithguard core: portable world/content reconstruction
                    ├── Vivec: optional command-line workflow/export
                    └── Wraithguard-Godot adapter: Godot resources/scenes
                           └── GDExtension bridge → Godowind project/runtime
```

The diagram is the planned shared pipeline. Today, Godowind's runtime still
performs some loading and reconstruction steps directly; the v0.1.5 plan moves
those incrementally with parity verification.

For slow PCs, keep Stream mode small and load only selected plugin masters, their BSAs, and requested cells/tiles. Cache indexes outside the Godot project; decode referenced assets on demand. A browser viewer should use the same portable interfaces with chunked file reads rather than pre-converting an entire install.

## Current limitations

The Emscripten preset is an experimental build of core libraries, not a browser
runtime. Portable reconstruction is intended to serve Godot-compatible targets
such as Proteus through adapters, but each target still needs an explicit
provider/runtime integration and verification. See
[`ARCHITECTURE.md`](ARCHITECTURE.md).
