# Sunder

Sunder owns BSA access, loose-file and asset resolution, and engine-neutral
media decoding/conversion. It does not own ESM/ESP record interpretation or
Godot resource creation. Wraithguard consumes its resolved asset results.
The bundled NifTools schema and generated NIF declarations have a separate
provenance and licensing review. See the [loader review plan](../_docs/LOADER_REVIEW.md)
and [third-party provenance inventory](../_docs/PROVENANCE.md).

Wraithguard uses the asset resolver for loose files and archive entries. Render visibility and collision geometry are distinct outputs. Preserve collision geometry when suppressing debug meshes. The NIF reader currently depends on the repository schema. See the [provenance review](../_docs/PROVENANCE.md).

Engine-neutral archive and asset-conversion layer. Sunder handles assets, not
ESM record semantics or engine-specific scene objects.

## Responsibilities

- BSA open / list / **stream entry bytes** (`BsaArchive`, `ByteStream`)
- Loose-file load under Data Files
- NIF → glTF (TES3 `4.0.0.2` focus), DDS/TGA → PNG, BIK → OGV
- Engine-neutral terrain asset helpers consuming `sunder::tes3::LandTile`

## Namespaces

```cpp
namespace sunder;
namespace sunder::tes3;  // TES3-specific asset behaviour
```

## Streaming API

```cpp
auto bsa = sunder::stream_bsa("/path/Morrowind.bsa");
bsa->open("/path/Morrowind.bsa");
auto stream = bsa->open_entry("meshes\\x\\building.nif");
std::vector<uint8_t> bytes = stream->read_all();
```

One-shot:

```cpp
auto stream = sunder::stream_bsa_entry(bsa_path, "meshes\\x\\building.nif");
```

Also: `BSAScanner::scan` / `extract` / `list_files` for batch tools.

## NIF → glTF

The NIF pipeline is split into four layers:

```text
NIF bytes
  ↓
nif_reader.hpp/cpp       bounded, endian-aware binary reader
  ↓
nif_document.hpp/cpp     header, block table, block indices/sizes
  ↓
nif_scene.hpp/cpp        version-aware scene/block decoding
  ↓
nif_converter.hpp/cpp   legacy API compatibility + glTF export
```

Supported targets are intentionally version-aware:

- **Morrowind / TES3:** NetImmerse `4.0.0.2`
- **Oblivion-era Gamebryo:** `20.0.x` / `20.2.x` layouts used by the Bethesda pipeline
- Common scene data: nodes, transforms, triangle/strip geometry, materials, texture properties, source textures, skin data/instances/partitions, controllers and common animation-data blocks.
- Bethesda block-size tables are honored when present, so an unimplemented block can be preserved without corrupting the following block.
- TES3's older inline block-type format is parsed with version-correct field widths; no newer Gamebryo bool/flag layout is applied to TES3 data.
- References are retained as original NIF block indices rather than compact vector indices.

The public `NIFConverter` API remains compatible with existing Sunder/Vivec callers.

```cpp
sunder::NIFConverter conv;
sunder::NIFInfo info;
if (!conv.parse("mesh.nif", info)) {
    std::cerr << conv.last_error() << "\n";
}
conv.to_gltf(info, "mesh.gltf");
```

### NIF source layout

```text
sunder/
├── include/sunder/
│   ├── nif_converter.hpp
│   ├── nif_format.hpp
│   ├── nif_reader.hpp
│   ├── nif_document.hpp
│   ├── nif_scene.hpp
│   └── nif_structs.hpp
│
└── src/
    ├── nif_reader.cpp
    ├── nif_document.cpp
    ├── nif_scene.cpp
    └── nif_converter.cpp
```

`nif_structs.hpp` remains the shared generated/format-structure header; parsing logic belongs in the four implementation layers above rather than in the generated structures.

## Portability

The `library-wasm` preset builds Sunder with Emscripten and disables video conversion. Browser consumers must supply game files in the virtual filesystem. Engine adapters should consume Sunder's
decoded scene/terrain data and byte streams through a stable engine-neutral API.

## Design rule

LAND/CELL/LTEX database records belong to Keening. Wraithguard maps Keening LAND data into `sunder::tes3::LandTile` when it needs terrain asset conversion.

## Terrain (LAND → glTF)

`sunder::tes3::GLTFExporter`:

- `export_land` — one 65×65 heightfield tile
- `export_lands` — all LAND records → `<out_dir>/<x>_<y>.gltf`
- `export_combined` — single glTF with one primitive per tile (world-space)

Uses `GltfWriter` + heightmap (or VHGT delta fallback). Normals from VNML when present.
Wraithguard `Stage::Terrain` writes to `data_files/<Plugin>/terrain/land/`.

## Shaders (.pso / .vso)

Copied as opaque binaries if present. **No** automatic conversion to GLSL or Godot `gdshader`.
