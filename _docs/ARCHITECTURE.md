# Kagrenac architecture

Kagrenac separates Bethesda file formats from engine APIs. The current CMake graph is:

```text
ESM/ESP ──> Keening ──────────────┐
                                  ├──> Godowind / Wraithguard ──> Godot
BSA/NIF/images ──> Sunder ────────┘
                    │
                    └──> glTF / engine-neutral asset outputs
```

## Current components

- **Keening** owns plugin/save containers, TES3 and developing TES4 record/world data, load order and record semantics. It preserves raw bytes for data it does not understand. It has no renderer or Godot dependency.
- **Sunder** owns BSA/loose-file streams, asset provenance, and supported NIF/KF/image/audio/video parsing and conversion. It does not own plugin semantics and has no Godot dependency.
- **Wraithguard core** joins Keening's effective records to Sunder's assets as portable cell, actor, model and asset data. It is engine-neutral and links Keening and Sunder only.
- **Wraithguard Godot adapter** converts portable results to Godot resources, scenes, and baked project output. It uses godot-cpp but is separate from the core.
- **Godowind** is the Godot GDExtension/runtime facade. It loads selected plugin masters, streams assets and creates live Godot nodes; GDScript coordinates menus, input and high-level gameplay.
- **Vivec** orchestrates those libraries through the CLI/TUI and optional desktop Raylib GUI.

Godowind and Wraithguard use the same configured Godot API. The default is Godot 4.3; build both and godot-cpp against that API if the project must open in Godot 4.3. `compatibility_minimum` describes a binary's compatibility; it cannot downgrade the binary.

## Engine-neutral target architecture

The project does not yet have a complete engine-neutral world runtime. Add it between Keening/Sunder and engine adapters before promising browser, Unity, or Unreal support:

```text
Keening + Sunder
       │
       v
Portable GameData / AssetSource / WorldQuery API   (planned)
       ├── Godot adapter: Wraithguard + Godowind
       ├── Browser adapter: Emscripten + JavaScript/WebGL
       ├── Unity adapter: C ABI + C# wrapper
       └── Unreal adapter: C ABI or narrow C++ module
```

The portable API should return engine-free values: plugin/load-order metadata, cell records, references, scaled transforms, terrain height/color layers, and decoded mesh/material buffers. File access should go through a stream/provider interface so native files, browser-selected files, and browser storage can share resolution rules. Rendering, resource lifetime, input, and gameplay stay in adapters.

Keep the current `tes3_to_godot` scale at the Godot boundary. The portable world API should expose TES3 units or one documented canonical unit and provide one conversion function per adapter; never bake Godot nodes or types into Keening/Sunder headers.

Wraithguard's common scalar, vector, transform, color, bounds, and deterministic
collection values live in `<wraithguard/core/types.hpp>`. They contain no engine
headers or target ABI. Sunder's existing `sunder::scene::Scene` remains the
shared mesh/scene representation; adapters convert portable values into Godot,
Unity, Unreal, or another target's native resources.

## Web and other engines

`library-wasm` builds the TES3 Keening, Sunder and Wraithguard core archives. `godot-web` adds the Godot adapter and a threaded WebAssembly side module. Reading an external game install in a browser requires making the files available in its virtual filesystem.

Use a small stable C ABI for JS/Unity/Unreal if compiler/runtime boundaries require it. Keep STL types, exceptions, and ownership rules behind opaque handles and explicit buffer lifetimes. Engine-specific adapters can translate those buffers to Godot `ArrayMesh`, WebGL, Unity meshes, or Unreal assets. Do not build separate ESM/BSA parsers for each engine.

## TES3 scripts and prior art

[`tes4skyrim`](https://github.com/bryantmh/tes4skyrim) is a large conversion application, not a drop-in portable library. Its README describes a Morrowind conversion path that vendors an OpenMW dialogue/MWScript runtime in a separate module. The repository's own tools are described as MIT, but that OpenMW portion is GPL-3.0. It is useful for format/semantic research; adopting or linking its interpreter requires a deliberate license and distribution review. Its OBScript-to-Papyrus conversion work is not a Morrowind runtime implementation.

For a portable TES3 script system, first decide whether Kagrenac needs to inspect/parse scripts, translate them, or execute them. Parsing `SCPT` records is much smaller than an interpreter compatible with Morrowind's commands, globals, timing, references, and event semantics. Prefer a documented parser and an independently testable interpreter API; evaluate OpenMW as a separate optional module if its license and dependency footprint fit.

## Build dependency rules

```text
Vivec ──> Keening + Sunder (+ Wraithguard when enabled)
Godowind GDExtension ──> Wraithguard Godot adapter ──> Wraithguard core ──> Keening + Sunder
Wraithguard Godot adapter ──> godot-cpp
Keening -/-> Sunder, Godot, or renderer APIs
Sunder  -/-> Keening, Godot, or renderer APIs
```

For TES3, `RecordParser::parse_load_order` consumes an ordered plugin path list.
`WorldData::plugin_layers` records each source header and its range in the
single lossless raw-record stream; `save_load_order` exports the original
plugins separately, including unsupported record and subrecord payloads. The
semantic `WorldData` view remains the resolved runtime input. TES4-family
worldspace/cell/terrain interpretation and scene preparation remain future
Keening/Wraithguard work and are not implied by the shared raw container reader.

See [`BUILD.md`](BUILD.md) for the native, Termux, Android NDK, and experimental Emscripten configurations.

See [`ARCHITECTURE_AUDIT.md`](ARCHITECTURE_AUDIT.md) for the detailed current pipeline, responsibilities, gaps, cache strategy, and feature order. A reusable Codex prompt is in [`CODEX_FULL_PIPELINE_AUDIT_PROMPT.md`](CODEX_FULL_PIPELINE_AUDIT_PROMPT.md).
## World generation and next modularization boundaries

See [World generation and future modular builds](WORLD_GENERATION_AND_MODULAR_BUILDS.md)
for the current Godowind record-to-scene flow, the Wraithguard adapter diagram,
TES3 runtime limitations, and the recommended game/platform modularization order.
