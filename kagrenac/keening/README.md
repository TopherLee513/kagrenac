# Keening

Keening owns plugin/save containers, TES record parsing, load order, and record semantics. It stays engine-neutral and does not read BSA internals or create Godot resources. See the [pipeline architecture audit](../_docs/ARCHITECTURE_AUDIT.md) for the full cross-library contract. The beta layout moves this tree to `kagrenac/keening/{core,tes3,tes4}` and still links `libkeening.a`. Oblivion, Fallout 3, and New Vegas stay in `tes4`. Namespaces are in the [namespace map](../_docs/NAMESPACE_MAP.md).

Keening is Kagrenac's plugin-data library. It reads ESM/ESP containers, parses
game records into typed C++ data, applies plugin layers, and supports native
plugin/world serialization. It has no Godot, renderer, BSA, NIF, or media
decoding dependency.

## Responsibility boundary

| Keening owns | Keening does not own |
|---|---|
| ESM/ESP container and record/subrecord reading | BSA archive reading or loose asset lookup |
| TES3 and TES4 record parsing and typed `WorldData` | NIF/KF/image/audio/video decoding |
| Record registries, layered overrides, and plugin headers/masters | Godot resources, scene trees, runtime input, or presentation |
| TES3 serialization, JSON/world cache helpers, validation and editing primitives | Asset-to-record resolution or runtime cell construction |

Consumers should pass the parsed world and load-order information to
Wraithguard. Sunder is not called by Keening: the caller coordinates both
libraries and keeps their inputs/load order aligned.

Keening can also export readable BOOK and SCPT payloads with
`TextExporter::export_books_and_scripts()`. It writes one UTF-8 `.txt` file per
record under `BOOK/` and `SCPT/`, preserving book text and script source when
the plugin contains those fields. `vivec plugin-text [plugin] [--out DIR]`
exposes the same exporter in the CLI; its default destination is the plugin's
`text/` export folder. Compiled-only scripts receive a text stub that says
source text is absent rather than dumping binary bytecode.

## Data flow

```text
ESM/ESP bytes
    -> Keening core reader and record views
    -> TES3/TES4 parser and typed WorldData
    -> Wraithguard joins records to Sunder assets
    -> Godot adapter, Vivec tools, or another portable consumer
```

`PluginDocument` and `ESMReader` handle container-level structures. A
game-specific `RecordParser` and registry interpret those structures. For
Morrowind, `parse_all()` reads the seed plugin and `parse_layer()` applies later
plugins to the existing world. The caller determines the requested load order
and master availability; missing dependencies should be reported by the
application rather than silently fabricated by the parser.

## Modules

- `keening/core/`: shared format IDs, raw records, streams, plugin documents,
  GRUP traversal, generic registries, and plugin header/master inspection.
- `keening/tes3/`: Morrowind records and `WorldData`, CELL/LAND and object
  semantics, TES3 parser/registry, world serializer/cache, validation, and
  `Morrowind.ini` support.
- `keening/tes4/`: Oblivion records and `WorldData`, GRUP/parent context,
  parser/registry, and zlib-backed TES4 container handling.
- `SaveGameReader`: separate, read-only metadata inspection for TES3-family
  saves. OpenMW headers expose character/class/level, cell, in-game date,
  playtime, health, dependencies and JPEG thumbnail bytes. Vanilla `.ess`
  inspection currently extracts only the known character and cell fields plus
  header dependencies; its save format is only partly documented.
- `keening/fo3/` and `keening/fnv/`: reserved game-specific areas; they do not
  imply Fallout 3 or New Vegas support today.

Compatibility headers preserve older include paths. Public types stay
engine-neutral and do not import Sunder or Godot types.

## Example

```cpp
#include <keening/keening.hpp>

keening::ESMReader reader;
if (!reader.load("Morrowind.esm")) {
    // Report reader.last_error().
}

keening::tes3::WorldData world;
keening::tes3::RecordParser parser;
if (!parser.parse_all(reader, world)) {
    // Report parse diagnostics.
}
```

For a layered world, read masters first, then call `parse_layer()` in the
consumer's chosen order. Keening preserves plugin data; Wraithguard performs
record-to-model and record-to-cell associations.

## Current support

| Game | Container and parser status | Verification limits |
|---|---|---|
| TES3 / Morrowind | Raw ESM/ESP record and subrecord preservation, byte-preserving TES3 writer, typed handlers for all record types encountered in the official masters, layered records and world helpers | Morrowind.esm, Tribunal.esm, and Bloodmoon.esm were parsed, semantically dispatched, and byte-round-tripped locally. This does not cover every third-party plugin, malformed input, or every typed-field interpretation. |
| TES4 / Oblivion | TES4 header preservation, zlib record decoding, `XXXX` extended subrecords, GRUP ancestry and typed-label parent context; partial typed record semantics | Synthetic fixtures cover extended payloads, group context, and the current semantic subset. A full Oblivion.esm in-memory semantic pass exceeded this environment's practical memory/time budget; filtered real-install verification remains in progress. No TES4 plugin writer exists. |
| Fallout 3 / New Vegas | Shared TES4-family container foundations; callers can set explicit FO3/FNV identity for `TES4` files | Game-specific record semantics, FormID/master remapping, and writers are not implemented. TES4 magic alone cannot distinguish these games. |

Check `tests/` and `_docs/milestones/{MORROWIND,OBLIVION,FALLOUT3,FALLOUTNV}.md`
for the current evidence. A checked parser item does not imply full game
compatibility.

See the [Keening feature-complete checklist](../_docs/milestones/KEENING.md)
for supported output formats, export limits, dependency requirements, and the
release gate. Current TES3 writers include lossless raw ESM writing, selected
semantic JSON serializers, and an internal world-cache format; this does not
yet mean that every edited typed record can be emitted as a valid plugin.

The MWScript source parser currently supports structural blocks and basic
diagnostics: it groups `begin`/`end`, `if`/`elseif`/`else`/
`endif`, and `while`/`endwhile` blocks, recognizes declarations and `set`
statements, and reports structural errors while retaining command text. It
does not yet parse expression grammar, validate command signatures, emit
compiled SCPT bytecode, or execute scripts.

## Build and test

Build through the root CMake presets so shared zlib, threads, and platform
options are configured consistently:

```sh
cmake --preset cli-desktop
cmake --build --preset cli-desktop --parallel 2
ctest --preset cli-desktop
```

`library-desktop` and `library-wasm` build portable static libraries. The Wasm
library target is not yet a browser plugin: virtual filesystem access,
asynchronous browser file providers, and viewer integration remain consumer
work. Godot builds link Keening through the Godowind/Wraithguard targets but
do not add engine types here.

Requires C++20 and zlib. Link `nlohmann_json` only for JSON helpers. See
[`_docs/BUILD.md`](../_docs/BUILD.md) for platform configuration and
[`_docs/PROVENANCE.md`](../_docs/PROVENANCE.md) for third-party licensing
status. OpenMW, NifSkope, and NifTools are format references only; do not copy
their implementation code.
