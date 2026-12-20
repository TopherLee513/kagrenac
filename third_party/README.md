# Third-party dependencies

This directory contains source headers and format data used by the portable libraries. Keep upstream license and attribution files with each dependency; do not treat vendored code as Kagrenac-authored.

| Path | Purpose |
|---|---|
| `nlohmann/` | JSON support |
| `rapidxml/` | Header-only XML parser used by schema loading |
| `stb/` | Image decode/write helpers |
| `tinygltf/` | glTF output |
| `nif.xml` | NifTools schema data used by Sunder |

`nif.xml` is format/schema data, not an MIT-licensed Kagrenac implementation.
The provenance review identifies the matching upstream nifxml repository as
GPL-3.0 and has not established a schema exception. `kagrenac/sunder/include/sunder/nif_structs.hpp`
identifies itself as generated from a NifTools schema. Review their license
compatibility before redistributing the bundled schema or generated header.

Build-time dependencies such as `godot-cpp` and Android FFmpeg are fetched or supplied under `_deps/`, not vendored in this directory. The portable Wasm preset omits Godot and video. The separate Godot Wasm preset builds a threaded extension. See the [provenance review](../_docs/PROVENANCE.md).
