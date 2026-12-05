# Keening

Keening owns plugin containers, typed record data, load-order semantics, and
native plugin serialization. It does not open BSA archives or create engine
resources. Sunder owns archive and media decoding. Wraithguard joins plugin
records with resolved assets for portable consumers. See the [loader review
plan](../_docs/LOADER_REVIEW.md), [platform milestones](../_docs/milestones/PLATFORM_SUPPORT.md),
and [provenance review](../_docs/PROVENANCE.md).

Wraithguard consumes Keening’s typed CELL, LAND, LTEX and base records. Keep display-name and reference semantics here or in the portable content queries. Verify the parser without Godot using the desktop CLI tests.

Engine-neutral plugin/data layer for Bethesda Gamebryo / Creation Engine ESM/ESP files. Keening parses plugin containers and records without depending on Godot or Sunder.

**Version:** 0.2.0

## Responsibilities

- **Core** (`keening/core/`) — format-agnostic container reading, streams, raw records, record registry
- **TES3** — full Morrowind semantic layer → `keening::tes3::WorldData` (single-pass registry)
- **TES4** — Oblivion semantic layer → `keening::tes4::WorldData` (registry + GRUP/parent context, zlib)
- Optional JSON serialization, disk cache, validation

Does **not** own BSA, NIF, or Godot generation (those are Sunder / other layers).

## Layout

```text
keening/
  include/keening/
    core/                   # format-agnostic foundation
      format.hpp            # EsmFormat, GameId
      types.hpp             # SubRecord, ESMRecord, HEDRData, EsmProbeInfo
      stream.hpp            # EsmStream, PluginStreamSet
      esm_reader.hpp        # ESMReader (raw records; TES3 + TES4 GRUP walk)
      plugin.hpp            # PluginDocument, RecordView
      game_context.hpp      # abstract GameContext
      record_registry.hpp   # generic fourCC → handler table
      core.hpp              # core umbrella
    tes3/                   # Morrowind
      types.hpp, records.hpp, world_data.hpp
      record_parser.hpp, record_registry.hpp, world_serializer.hpp
    tes4/                   # Oblivion
      types.hpp, records.hpp
      record_parser.hpp, record_registry.hpp, world_serializer.hpp
    keening.hpp             # public umbrella
    …                       # shims + higher helpers (validator, cache, manipulator)
  src/
    core/                   # format-agnostic implementation
      esm_reader.cpp, game_context.cpp, game_reader.cpp, plugin.cpp, …
    tes3/                   # Morrowind implementation
      record_parser.cpp, record_registry.cpp, esm_writer.cpp,
      record_serializer.cpp, world_cache.cpp, world_serializer.cpp,
      validator.cpp, domain parsers, morrowind_ini.cpp
    tes4/                   # Oblivion implementation
      record_parser.cpp, record_registry.cpp, parse_extended.cpp
    fo3/                    # reserved for Fallout 3-specific semantics
    fnv/                    # reserved for New Vegas-specific semantics
  CMakeLists.txt
```

Compatibility shims keep older includes (`keening/esm_reader.hpp`, etc.) working via redirects into `core/`.

## Namespaces

```cpp
namespace keening;           // core + shared helpers
namespace keening::tes3;     // Morrowind WorldData / RecordParser
namespace keening::tes4;     // Oblivion WorldData / RecordParser
```

## Status

| Game | Container I/O | Registry | Semantic WorldData |
|------|---------------|----------|--------------------|
| **TES3 (Morrowind)** | Complete container path | 46 handlers | Near-complete semantic layer; regression suite in place |
| **TES4 (Oblivion)** | GRUP + uint16 subrecords + zlib | 41 handlers + explicit unhandled-type coverage | Active development; real Oblivion install regression pass is next |
| FO3 / FNV / TES5 | Detection stubs | — | Not implemented |

Validation fixtures currently include Morrowind/TES3 coverage plus synthetic TES4/Oblivion-format regression data. A real local Oblivion install is the next validation target for TES4 semantic coverage.

## Quick use

```cpp
#include "keening/keening.hpp"

// TES3
keening::ESMReader reader;
reader.load("Morrowind.esm");
keening::tes3::WorldData world;
keening::tes3::RecordParser{}.parse_all(reader, world);

// TES4
reader.load("Oblivion.esm");
keening::tes4::WorldData oworld;
keening::tes4::RecordParser{}.parse_all(reader, oworld);
```

## Platform boundaries

The `library-desktop` and `library-wasm` presets build Keening as a static library. The browser-facing API, asynchronous file
provider, and world-viewer integration are not implemented yet. Do not add
Godot, Unity, Unreal, or rendering-library types to public headers.

TES3 is the active runtime target. TES4 parsing is under development; Fallout
3/New Vegas and later Creation Engine semantics are reserved, not supported.

## Build

Requires C++20 and zlib. Prefer being added via the parent Kagrenac `CMakeLists.txt`:

```cmake
add_subdirectory(keening)
target_link_libraries(your_target PRIVATE keening)
```

The component CMake file expects dependency targets configured by the root
project; build it through the Kagrenac presets rather than configuring this
subdirectory by itself.

For the full configuration matrix, including Godot 4.3 and Android NDK builds,
see [`_docs/BUILD.md`](../_docs/BUILD.md).

Link the `nlohmann_json` target when JSON serializers are used.
