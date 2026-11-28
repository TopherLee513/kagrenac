# Kagrenac

Kagrenac is a C++20 toolchain for Bethesda plugin and asset data, with a Godot runtime. Keening reads ESM/ESP records, Sunder handles BSA and media assets, Vivec provides CLI/TUI plus an optional Raylib desktop GUI, Wraithguard creates Godot resources, and Godowind streams data at runtime.

## Morrowind workflow

`Morrowind.esm` is the default working plugin. Select Tribunal and Bloodmoon explicitly for GOTY builds (`vivec build-all --godot --goty`). Godot projects default to `./_godot`.

- **Stream** (`vivec build-all --stream`): generates a small launcher shell. Select the install folder and plugins in Godowind; it reads ESM/ESP, BSA, and loose assets at runtime.
- **Baked** (`vivec build-all --godot`): converts the selected load order and requested assets into the project.
- **Hybrid** (`vivec build-all --hybrid`): uses baked resources first and streams missing resources from the game install.

Stream mode is the recommended path on low-memory PCs. Terrain, references, and NIF transforms share the TES3-to-Godot scale. The Godowind extension is built against the Godot 4.3 API by default; that binary can target later Godot 4.x minors, while a newer API build cannot be used by a 4.3 editor.

## Build configurations

| Preset / script | Builds | Status |
|---|---|---|
| `cli-desktop` | Vivec CLI and optional Raylib GUI on Linux/macOS | Configures here; target build depends on Raylib |
| `godot-desktop` | Full native stack, Godot 4.3 API | Fetches or reuses the pinned `godot-cpp` 4.3 source and build cache |
| `cli-termux` | Native Termux CLI, no GUI or Godot | Preset; not built here |
| `godot-android` | Android NDK arm64 Godowind extension | Preset; needs NDK and matching godot-cpp, not built here |
| `morroweb` / `./embuild.sh` | Experimental engine-neutral libraries | Not built here; not a browser viewer yet |

```sh
./build.sh --preset cli-desktop
./build.sh --preset godot-desktop
./build.sh --preset cli-termux
ANDROID_NDK_ROOT=/path/to/ndk JOBS=2 ./build.sh --preset godot-android
```

Raylib is desktop-only in this tree. The Android GUI and browser world viewer are future targets; neither is produced by the current presets. See [_docs/BUILD.md](_docs/BUILD.md) for dependencies and build outputs.

## GitHub builds

GitHub Actions builds the Linux x86_64 CLI and Godowind extension on pushes, pull requests, and `v*` tags. The workflow caches the Godot 4.3 bindings and uploads a downloadable tarball artifact for 30 days. A tag build does not publish a GitHub Release automatically.

## Engine-neutral direction

Keening and Sunder are the reusable format/asset libraries. Godot-specific code belongs in Wraithguard and Godowind. A portable world-runtime API and thin Godot, WebAssembly, Unity, or Unreal adapters are future work; do not add engine headers to Keening or Sunder. No Bethesda game assets are included.

See [_docs/README.md](_docs/README.md) for architecture, build notes, and format documentation.
