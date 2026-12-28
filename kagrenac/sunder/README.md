# Sunder

Sunder owns BSA/loose-file streams, asset provenance, and asset parsing/conversion. It does not interpret plugin record semantics or create Godot nodes/resources. See the [pipeline architecture audit](../_docs/ARCHITECTURE_AUDIT.md) for the full cross-library contract. Mesh, image, and video sources now live in dedicated CMake subprojects; core and archive sources remain in this directory. Component archives are build-tree targets, not a stable installed ABI. `libsunder.a` remains the compatibility aggregate. Namespaces are in the [namespace map](../_docs/NAMESPACE_MAP.md).

Sunder is Kagrenac's archive and asset library. It reads BSA files and loose
assets, resolves asset sources, decodes supported Gamebryo data, and converts
media into portable outputs. Its public APIs do not create Godot objects or
interpret ESM/ESP gameplay records.

## Responsibility boundary

| Sunder owns | Sunder does not own |
|---|---|
| BSA indexing, streaming, entry extraction, and archive diagnostics | ESM/ESP plugin parsing, masters, or record overrides |
| Loose-file and archive asset lookup with source provenance | Choosing a game's plugin load order or resolving CELL references |
| NIF document/scene decoding, KF conversion, and glTF writing | Godot `Resource`, `Node`, physics, player, or editor behavior |
| DDS/TGA/image decode and BIK-to-OGV conversion where supported | Game-specific scene policy or UI |
| Terrain mesh export from supplied LAND/LTEX-derived input | Owning LAND/CELL records (those are Keening's data) |

Wraithguard asks Sunder for bytes, decoded model data, media conversion, and
source information. Wraithguard decides which assets a parsed record uses. The
Godot adapter turns portable results into project resources, while Godowind
handles runtime integration. Vivec uses the same Sunder interfaces for batch
inspection and conversion.

## Source and build modules

| Module | Source location | Current role |
|---|---|---|
| Core and archive | `src/` | Asset lookup, byte streams, provenance, BSA indexing and extraction |
| Mesh | `sunder-mesh/` | NIF document/scene parsing, shared glTF output, TES3 and TES4+ scene handling, KF, terrain and sky conversion |
| Image | `sunder-image/` | DDS/TGA decode and image conversion |
| Video | `sunder-video/` | BIK frame/audio decode, seeking, and conversion through the optional FFmpeg backend |

The root Sunder build aggregates these object targets into `libsunder.a` so
existing CLI, Godot, and test link lines keep working. Direct component targets
are available for focused builds. Core/archive have not yet been moved into
their own physical source directories, and component libraries are not
installed as independent public packages.

## Data flow

```text
Data Files / BSA archives
    -> Sunder BsaArchive / AssetResolver
    -> bytes + source archive/file provenance
    -> Sunder NIF/image/audio/video decoder or converter
    -> Wraithguard content preparation
    -> Godot adapter, Vivec, or another consumer
```

Use `BsaArchive`/`ByteStream` when the caller needs bounded streaming or
random entry reads. Use `BSAScanner` for batch indexing and extraction. Use
`AssetResolver` when a consumer needs loose-file/archive precedence and to
know which archive supplied an asset. Runtime archive mounting and the
standalone resolver should be kept behaviorally aligned with tests.

## APIs and pipeline

```cpp
auto archive = sunder::stream_bsa("/games/Morrowind/Data Files/Morrowind.bsa");
if (archive && archive->is_open()) {
    auto stream = archive->open_entry("meshes\\x\\building.nif");
    if (stream && stream->good()) {
        const std::vector<std::uint8_t> bytes = stream->read_all();
    }
}
```

The NIF path is intentionally split into bounded binary reading, document and
block indexing, version-aware scene decoding, and export/conversion APIs:

```text
NIF bytes -> NifReader -> NifDocument -> NifScene -> NIFConverter / GltfWriter
```

Supported code paths include TES3 `4.0.0.2` and selected Gamebryo 10.x/20.x
layouts. Geometry, nodes, transforms, materials, texture links, skin
data, controllers, and common animation blocks have varying coverage. A
format version in the supported range is not a claim that every block or
animation is implemented. Unsupported blocks must remain bounded so later
blocks are not desynchronized.

The document header reader also decodes the Bethesda stream-version field and
conditional export strings for synthetic Oblivion `20.0.0.5` and FO3/FNV
`20.2.0.7` headers. This keeps the block table aligned and exposes the stream
version; it does not establish full scene or asset compatibility for either
game.

Other focused interfaces include DDS/image conversion, KF conversion,
`sunder::tes3::GLTFExporter` for supplied terrain data, and `BikConverter` for
BIK-to-OGV when FFmpeg is available. Browser/Wasm builds disable video
conversion. Console availability depends on the target toolchain and external
dependencies; do not infer console support from desktop builds.

`sunder-video` is a separate CMake subproject and build target. With `SUNDER_EMBED_FFMPEG=ON`,
`stream_bik()` opens BIK from a loose file or any `ByteStream` (including a BSA
entry), decodes timestamped RGBA frames and interleaved float PCM, and supports
seeking. `next_frame_rgba()` is a compatibility wrapper over the decoded frame
API. `BikConverter` uses the same FFmpeg dependency for OGV/MP4 conversion.
Godowind's launcher consumes bounded frame/audio queues on a worker thread and
uploads frames to Godot; its Tools export still produces a cached OGV for
Godot's `VideoStreamTheora` path. Builds without embedded FFmpeg report an
unavailable decoder, and the caller can use cached/exported OGV instead.

Native desktop CLI/Vivec, Godot, and library-desktop configurations build
Kagrenac's pinned static FFmpeg/Theora bundle under `_build/linux-x86_64/ffmpeg`
during CMake configuration when `SUNDER_EMBED_FFMPEG=ON`. Android has a
separate arm64 FFmpeg bundle and enables the same Bink demux/decode path when
that preset is configured with the embedded libraries. Desktop BIK frame/audio
decode and conversion are exercised with an installed Morrowind logo sample;
Android device playback, other BIK revisions, and console SDK builds still
need verification. Wii U and PS3 support is not implied by the portable API or
desktop FFmpeg tests. Cross-target library presets do not link host FFmpeg. See the
[build guide](../_docs/BUILD.md) for configuration examples.

See the [Sunder feature-complete checklist](../_docs/milestones/SUNDER.md)
for format-by-format output coverage, dependencies, licensing gates, and the
release criteria. Current conversion claims are limited to implemented reader
and converter paths; an available output extension does not imply complete
decoding of every source file variant.

## Asset layout and ownership

Sunder resolves and decodes assets but does not choose their Godot project
destination. The Godowind editor copy workflow and Wraithguard baked pipeline
write game-scoped outputs:

```text
res://data_files/tes3/
├── archives/Morrowind.bsa       # original archive bytes
├── Morrowind.bsa/               # selected/extracted archive entries
├── Morrowind.esm/               # plugin-derived resources and cell scenes
├── music/                       # loose Data Files media
└── splash/
```

Archive contents retain their internal path below the archive-named folder.
Loose content retains its Data Files-relative path. The standalone pipeline
copies original BSA files separately under `archives/` because a regular file
and an expanded directory cannot share the same filesystem path.

## Build and test

```sh
cmake --preset library-desktop
cmake --build --preset library-desktop --parallel 2
ctest --test-dir _build/linux-x86_64/library-desktop --output-on-failure
```

The root project also defines `cli-desktop`, `godot-desktop`, and Emscripten
library presets. Build via the root project to share zlib, threads, and
optional FFmpeg setup. See [`_docs/BUILD.md`](../_docs/BUILD.md).

The repository includes the NifTools schema and generated declarations; their
provenance/licensing review is tracked separately in
[`_docs/PROVENANCE.md`](../_docs/PROVENANCE.md). OpenMW, NifSkope, and
NifTools may be consulted to check format behavior only; their implementation
code must not be copied.
