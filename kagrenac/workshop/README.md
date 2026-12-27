# Kagrenac Workshop

Workshop is the successor name for the CLI/TUI and future modding application.
Its source and CMake project live here. The planned cross-game GUI is tracked
in the [roadmap](../../_docs/milestones/ROADMAP.md) and
[construction-set checklist](../../_docs/milestones/CONSTRUCTION_SET.md). It
will build on Wraithguard to browse and preview archived assets, extract and
convert assets while preserving paths, and inspect/edit plugins. TES3, TES4,
Fallout 3, and New Vegas support, optional Godot baking, desktop console-debug
front ends, and Android support each need separate implementation and
verification. This GUI is not implemented by the current Raylib target.

For compatibility, the current CLI/TUI executable, library, C++ namespace, and
command examples retain the `vivec` name. The optional `vivec-gui` executable
is a Raylib desktop GUI that calls the same command functions; it is not an
Android GUI. Build the renamed CMake target with `cmake --build --preset
workshop-cli`.

## Workspace and default plugin

```sh
vivec use "/path/to/Morrowind/Data Files"
vivec status
vivec use Morrowind.esm
vivec set-data-files-output ./data_files
```

`Morrowind.esm` becomes the working plugin by default. Settings are stored in `vivec_settings.json` in the current working directory. `set-data-files-output` selects the output `data_files` folder. Exports are written under `<output>/<game_id>/`, then grouped by plugin, BSA archive, or loose Data Files-relative paths. `set-export` remains an alias. The active plugin determines the default BSA for commands that accept an archive; the plugin's masters and matching loose files are resolved by the asset commands.

## Asset commands

```sh
vivec convert-nif-batch           # working plugin BSA plus loose-file fallback
vivec convert-nif-batch --bsa "Fallout - Meshes.bsa" --game fo3 --output /tmp/fo3-meshes
vivec convert-textures
vivec convert-videos
vivec asset-manifest              # reference-driven asset index
vivec extract-meshes --convert
vivec list-bsa
```

Use `--input <directory>` when intentionally converting a raw mesh directory. `--bsa <archive> --game tes4|fo3|fnv` converts an explicit archive without TES3 plugin-to-BSA assumptions; `--data-files <path>` adds loose mesh fallback and `--no-recursive` limits conversion to archive-root mesh entries. See `vivec --help` for options and `keening/` / `sunder/` documentation for library APIs.

## Godot builds (Wraithguard enabled)

```sh
vivec build-all --stream             # small launcher; no asset bake
vivec build-all --godot              # baked project, Morrowind default
vivec build-all --godot --goty       # Morrowind + Tribunal + Bloodmoon
vivec build-all --hybrid
```

Projects default to `./_godot`. Stream mode selects the install directory and plugins in the Godowind menu. `--goty` is an explicit baked-load-order option. These commands require a CMake build with `ENABLE_GODOT=ON` and `godot-cpp` matching the extension API.

## Build targets

```sh
./scripts/build.sh --preset cli-desktop
./scripts/build.sh --preset godot-desktop
cmake --build --preset cli-desktop --target vivec-gui
```

The Raylib GUI is desktop-only. Termux, Android NDK, and experimental Emscripten configurations are documented in [`_docs/BUILD.md`](../_docs/BUILD.md). No Android GUI or browser viewer target exists yet.
