# Third-party dependencies

This directory contains source headers and format data used by the portable libraries. Keep upstream license and attribution files with each dependency; do not treat vendored code as Kagrenac-authored.

| Path | Purpose |
|---|---|
| `nlohmann/` | JSON support |
| `rapidxml/` | Header-only XML parser used by schema loading |
| `stb/` | Image decode/write helpers |
| `tinygltf/` | glTF output |
| `nif.xml` | NifTools schema data used by Sunder |

Build-time dependencies such as `godot-cpp` and Android FFmpeg are fetched or supplied under `_deps/`, not vendored in this directory. The portable Wasm preset omits Godot and video. The separate Godot Wasm preset builds a threaded extension. See the [provenance review](../_docs/PROVENANCE.md).
