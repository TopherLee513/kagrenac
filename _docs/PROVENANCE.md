# Dependency provenance review

The repository root carries Kagrenac’s MIT license. That license does not automatically cover vendored format data, generated declarations, fonts, or bundled libraries. This review covered available tracked paths, attribution comments, addition history, font notices, and CMake dependency declarations. It cannot establish independent authorship of every historical line or certify that no historical source was copied.

| Evidence | Finding |
|---|---|
| `third_party/nif.xml` | The checked copy is 565,041 bytes with SHA-256 `d6b76a83ea5fbadd21da5f06348b236a1c43da6bb76d108a2e8b749c22618dd6`. Android retrieves the same pinned repository snapshot from `TopherLee513/kagrenac` commit `832fe861b2e949bbe6b96e4a0ae19ba53b93f80b`; the upstream `niftools/nifxml` repository identifies GPL-3.0. No schema-specific exception is present in this checkout. Treat use and distribution as a license-compatibility issue requiring resolution. |
| `kagrenac/sunder/include/sunder/nif_structs.hpp` | Its header identifies it as generated from NifTools schema version 0.10.0.0. It and the XML appear in history at `832fe86`. Generated declarations may carry provenance from the input schema. Review its status together with the schema before redistribution. |
| `kagrenac/sunder/src/nif_scene.cpp`, Keening parser comments | Comments cite OpenMW for field order, version gates and data types. Those citations show reference use. The reviewed tracked paths and notices did not identify OpenMW or NifSkope engine source files, but this is not proof that no code was copied historically. A line-by-line provenance audit is outstanding. |
| `kagrenac/godowind/export_shell/fonts/` | Commit `556b3ad` records importing the fonts from OpenMW. MysticCards and DemonicLetters have OpenMW attribution and SIL OFL 1.1 notices. DejaVu carries separate Bitstream/Arev terms. Font notices are included with the shell. |
| `third_party/nlohmann`, `rapidxml`, `stb`, `tinygltf` | Vendored third-party implementations. See individual headers and notices. TinyGLTF also carries notices for incorporated routines. RapidXML lists Boost/MIT alternatives. |
| Android FFmpeg | `scripts/build_android_ffmpeg.sh` builds the LGPL arm64 library from pinned FFmpeg/Xiph source archives; CMake accepts that local build and packages its shared library. Record build flags, source versions, notices, and redistribution obligations for releases. |
| Other build dependencies | godot-cpp is MIT. zlib, including Emscripten’s port, has its own license. SDKs and Godot export templates have independent provenance. |

For future parser work, use external projects for reference checks, describe byte layouts in project-owned specifications, and implement behavior against independently created fixtures. Record upstream URL, revision, license, and modifications for any third-party dependency.

The requested project rule is that OpenMW, NifSkope, and NifTools implementations are reference material only. Do not copy their implementation code into Kagrenac. Resolve the current NifTools schema and generated-header licensing before distributing builds that include them. This document reports available evidence and does not provide a legal conclusion.

[Upstream nifxml license](https://github.com/niftools/nifxml/blob/develop/LICENSE) · [Repository dependency inventory](../third_party/README.md) · [Godowind font notices](../kagrenac/godowind/export_shell/fonts/)
