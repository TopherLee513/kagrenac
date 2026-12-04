# Dependency provenance review

The repository root carries Kagrenac’s MIT license. Third-party files and bundled libraries retain their own terms. This review covered tracked paths, attribution comments, addition history, font notices, and CMake dependency declarations. It cannot establish independent authorship of every historical line.

| Evidence | Finding |
|---|---|
| `third_party/nif.xml` | GitHub returned the identical 565,041-byte blob from niftools/nifxml, SHA `7cba7a53e25033f5a0ca79dda823fcf25b5f654e`. GitHub reports GPL-3.0 for the upstream repository. A schema-specific exception has not been established. |
| `sunder/include/sunder/nif_structs.hpp` | Its header identifies it as generated from NifTools schema version 0.10.0.0. Both it and the XML appear in the history at `832fe86`. Sunder uses them in its NIF path. Its default XML path is compiled from the checkout location. An Android or Web export on another machine cannot resolve that path, so successful packaging alone does not verify NIF loading. |
| `sunder/src/nif_scene.cpp`, Keening parser comments | Comments cite OpenMW for field order, version gates and data types. These attributions establish reference use. A search of tracked names and notices did not identify an imported OpenMW or NifSkope engine source file. Historical copying cannot be ruled out by those checks. |
| `godowind/editor_shell/fonts/` | Commit `556b3ad` records importing the fonts from OpenMW. MysticCards and DemonicLetters have OpenMW attribution and SIL OFL 1.1 notices. DejaVu carries separate Bitstream/Arev terms. Font notices are included with the shell. |
| `third_party/nlohmann`, `rapidxml`, `stb`, `tinygltf` | Vendored third-party implementations. See individual headers and notices. TinyGLTF also carries notices for incorporated routines. RapidXML lists Boost/MIT alternatives. |
| Android FFmpeg | CMake identifies an externally supplied LGPL arm64 prebuilt and packages its shared library. Audit the actual binary’s configure flags, source version, notices and distribution obligations before a public release. |
| Other build dependencies | godot-cpp is MIT. zlib, including Emscripten’s port, has its own license. SDKs and Godot export templates have independent provenance. |

For future parser work, use external projects for reference checks, describe byte layouts in project-owned specifications, and implement behavior against independently created fixtures. Record upstream URL, revision, license, and modifications for any third-party dependency.

[Upstream nifxml license](https://github.com/niftools/nifxml/blob/develop/LICENSE) · [Repository dependency inventory](../third_party/README.md) · [Godowind font notices](../godowind/editor_shell/fonts/)
