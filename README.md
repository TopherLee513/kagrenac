# Kagrenac / Godowind

![Godowind running in the Godot editor](_docs/Screenshot_0.png)

See [CHANGELOG.md](CHANGELOG.md) for versioned changes and the project's earlier
development milestones. The [milestone roadmap](_docs/milestones/ROADMAP.md) tracks
current completion status and verification evidence.

Kagrenac is a C++20 toolchain for Bethesda plugin and asset data, with a Godot runtime. Keening reads ESM/ESP records, Sunder handles BSA and media assets, Vivec provides CLI/TUI plus an optional Raylib desktop GUI, Wraithguard prepares engine-neutral content and has an optional Godot adapter, and Godowind streams data at runtime.

## Morrowind workflow

`Morrowind.esm` is the default working plugin. Select Tribunal and Bloodmoon explicitly for GOTY builds (`vivec build-all --godot --goty`). Godot projects default to `./_godot`.

- **Stream** (`vivec build-all --stream`): generates a small launcher shell. Select the install folder and plugins in Godowind; it reads ESM/ESP, BSA, and loose assets at runtime.
- **Baked** (`vivec build-all --godot`): converts the selected load order and requested assets into the project.
- **Hybrid** (`vivec build-all --hybrid`): uses baked resources first and streams missing resources from the game install.

Stream mode is the recommended path on low-memory PCs. Terrain, references, and NIF transforms share the TES3-to-Godot scale. The Godowind extension is built against the Godot 4.3 API by default; that binary can target later Godot 4.x minors, while a newer API build cannot be used by a 4.3 editor.

![Godowind running in the Godot editor](_docs/Screenshot_1.png)

## Build configurations

| Preset / script | Builds | Status |
|---|---|---|
| `cli-desktop` | Vivec CLI and optional Raylib GUI on Linux/macOS | Configures here; target build depends on Raylib |
| `godot-desktop` | Full native stack, Godot 4.3 API | Fetches or reuses the pinned `godot-cpp` 4.3 source and build cache |
| `cli-termux` | Native Termux CLI, no GUI or Godot | Preset; not built here |
| `godot-android` | Android NDK arm64 Godowind extension | Stages arm64 library and bundled FFmpeg |
| `godot-export-linux`, `godot-export-android`, `godot-export-web` | Godot desktop binary, APK, or Web files | Calls the installed Godot editor after staging the matching extension |
| `library-desktop` | TES3/TES4 Keening, Sunder, and Wraithguard core | Desktop compiler |
| `library-tes3`, `library-tes4` | Game-specific portable libraries and test suites | Desktop compiler |
| `library-wasm` | TES3 Wraithguard core and dependencies | Emscripten |
| `library-wiiu`, `library-ps3`, `library-xbox`, `library-360` | Standalone console libraries | Requires the corresponding target SDK and zlib |
| `godot-wasm` | Threaded WebAssembly GDExtension | Godot Web export with extension and thread support |

The Wii U preset has built and installed Keening, Sunder, and Wraithguard
archives, and a downstream Wraithguard consumer has linked as a PowerPC ELF.
Console hardware execution remains unverified. The PS3 preset currently needs
a C++20 PPU toolchain. The nxdk preset still encounters exception-handling
requirements in Keening and Sunder. See the [platform build results](_docs/milestones/PLATFORM_SUPPORT.md).

Console cross-compilation is kept separate from the portable library and Godot
builds. Console SDK compatibility remains unverified unless listed in the
platform build results.

```sh
./scripts/build.sh --preset cli-desktop
./scripts/build.sh --preset godot-desktop
./scripts/build.sh --preset cli-termux
ANDROID_NDK_ROOT=/path/to/ndk JOBS=2 ./scripts/build.sh --preset godot-android
```

Raylib is desktop-only in this tree. Godowind's CMake export presets package Linux desktop, Android APK, and Web outputs through the installed Godot editor. Linux and debug Android APK exports are verified; Web export still needs validation in an activated emsdk environment. See [_docs/BUILD.md](_docs/BUILD.md) for SDK, template, signing, and hosting requirements.

![Godowind running in the Godot editor](_docs/Screenshot_2.png)

## GitHub builds

Development merges target `dev`, the default branch. Pushes to `dev` run the Linux x86_64 Debug build; pushes to `main` run the Linux x86_64 Release build. Pull requests targeting either branch run Debug builds. Each successful run uploads a versioned-by-commit tarball artifact for 30 days. Release promotion is a separate merge.

The Godowind package workflow exports Linux x86_64, Android arm64 APK, and Web
packages. Development branch builds are downloadable from Actions run artifacts.
Pushing a `v*` tag on a commit already in `dev` creates a GitHub Release with all
three platform packages. Tagged Android release builds require the signing
secrets described in [_docs/BUILD.md](_docs/BUILD.md).

[Loader review prompt and GUI roadmap](_docs/LOADER_REVIEW.md) · [Third-party provenance review](_docs/PROVENANCE.md)

**License note:** Kagrenac's root license is MIT. That does not cover every
bundled dependency or asset. The vendored NifTools schema is identified with
upstream GPL-3.0 provenance, and the Godowind font files retain their own
licenses. The current review found OpenMW format references and attributed
fonts, but did not identify OpenMW or NifSkope engine source files. Historical
line-by-line authorship is not established. See the [dependency provenance
review](_docs/PROVENANCE.md) before redistribution.

## Engine-neutral architecture

Keening and Sunder are reusable format and asset libraries. The Wraithguard core combines their data for portable consumers. The Wraithguard Godot adapter handles Godot resource conversion, and Godowind hosts the runtime. See the [Wraithguard architecture and build guide](wraithguard/README.md). No Bethesda game assets are included.

For the end-to-end ownership audit, cache/streaming design, platform gaps, and prioritized roadmap, see the [pipeline architecture audit](_docs/ARCHITECTURE_AUDIT.md) and its [full-pass Codex prompt](_docs/CODEX_FULL_PIPELINE_AUDIT_PROMPT.md). The architecture diagram is available as [SVG](_docs/architecture/kagrenac-pipeline.svg).

For checked output formats and dependencies, see the [capability matrix](_docs/CAPABILITY_MATRIX.md) and the [Keening](_docs/milestones/KEENING.md), [Sunder](_docs/milestones/SUNDER.md), and [Wraithguard](_docs/milestones/WRAITHGUARD.md) completion checklists. The current development tag is [`v0.1.1`](https://github.com/TopherLee513/kagrenac/tree/v0.1.1) on `dev`. Android Compatibility rendering is a device test candidate; Android BIK playback and release signing remain open. The tag did not publish a GitHub Release because release keystore secrets are not configured. See the [changelog](CHANGELOG.md) and [roadmap](_docs/milestones/ROADMAP.md) for milestone history and status.
