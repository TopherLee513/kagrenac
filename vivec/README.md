# Vivec

Vivec is the project CLI/TUI and the front end for Keening, Sunder, and the optional Wraithguard pipeline. The optional `vivec-gui` executable is a Raylib desktop GUI that calls the same command functions; the current CMake target is not an Android GUI.

## Workspace and default plugin

```sh
vivec use "/path/to/Morrowind/Data Files"
vivec status
vivec use Morrowind.esm
vivec set-export ./export
```

`Morrowind.esm` becomes the working plugin by default. Settings are stored in `vivec_settings.json` in the current working directory. The active plugin determines the default BSA for commands that accept an archive; the plugin's masters and matching loose files are resolved by the asset commands.

## Asset commands

```sh
vivec convert-nif-batch           # working plugin BSA plus loose-file fallback
vivec convert-textures
vivec convert-videos
vivec asset-manifest              # reference-driven asset index
vivec extract-meshes --convert
vivec list-bsa
```

Use `--input <directory>` when intentionally converting a raw mesh directory. See `vivec --help` for options and `keening/` / `sunder/` documentation for library APIs.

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
./build.sh --preset cli-desktop
./build.sh --preset godot-desktop
cmake --build build/cli-desktop --target vivec-gui
```

The Raylib GUI is desktop-only. Termux, Android NDK, and experimental Emscripten configurations are documented in [`_docs/BUILD.md`](../_docs/BUILD.md). No Android GUI or browser viewer target exists yet.
