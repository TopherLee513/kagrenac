# Build configurations

Kagrenac uses CMake 3.22+, C++20, and Ninja (Make also works). Keep build trees separate by compiler, target OS, architecture, and Godot API version; do not reuse a native build directory for an Android or Emscripten toolchain.

## Dependencies

- Desktop: C++20 compiler, CMake, Ninja, zlib, and `ffmpeg` if video conversion is needed. Raylib is optional and only used by the desktop `vivec-gui` target.
- Godot: Godot 4.3 and the matching `godot-cpp` `godot-4.3-stable` source. A 4.3-built extension can target later Godot 4.x minor releases; the reverse is not compatible with the 4.3 editor. Build the bindings, Wraithguard, and Godowind against the same API.
- Termux: `pkg install cmake clang ninja zlib`. `cli-termux` does not require Godot or Raylib. For a Godowind extension, use the Android NDK preset instead of treating a Termux host build as an NDK cross-build.
- Android NDK: set `ANDROID_NDK_ROOT` to an installed NDK. The `godot-android` preset targets arm64-v8a and disables video conversion and Raylib.
- Emscripten: install and activate the Emscripten SDK so `emcmake` is available. CMake uses the Emscripten zlib port for compressed record support. The current target builds the TES3 Keening, Sunder, and Wraithguard core libraries; it does not produce a browser application, Godot Web extension, or Vivec executable.

Fetched dependency sources are stored under `_deps/`; `godot-cpp-<tag>` sources and `godot-cpp-build-<tag>-<system>-<processor>` outputs keep API/platform builds separate. FetchContent state and normal build outputs live under `build/<preset>/`. Do not place game assets in either tree or commit them.

## Build matrix

| Configure/build preset | Use |
|---|---|
| `cli-desktop` | Desktop Vivec CLI and `vivec-gui` when Raylib is installed; Godot export commands are disabled. |
| `godot-desktop` | Full native pipeline and Godowind extension, built against Godot 4.3 API. |
| `cli-termux` | Native Termux CLI; no GUI, Godot bindings, or NDK cross-compilation. |
| `godot-android` | Android NDK arm64-v8a extension. Requires `ANDROID_NDK_ROOT`; this does not package a Godot APK. |
| `morroweb` | Experimental static engine-neutral libraries via Emscripten. No browser shell or interactive world loader is implemented. |
| `cli-debug` | Desktop CLI debug build. |

## Common commands

```sh
./build.sh --preset cli-desktop
./build.sh --preset godot-desktop
./build.sh --preset cli-termux
ANDROID_NDK_ROOT=/path/to/ndk JOBS=2 ./build.sh --preset godot-android
cmake --build --preset cli-desktop --parallel 2
ctest --preset cli-desktop
```

`build.sh` builds and installs to `_app/` (Android installs under `_app/android-arm64/`). Use `JOBS=2` on older machines. For a smaller configure, set `-DENABLE_RAYLIB_GUI=OFF`, `-DENABLE_GODOT=OFF`, or `-DSUNDER_BUILD_VIDEO=OFF` as needed.

## Godot 4.3 extension

The desktop preset uses the default `GODOT_CPP_TAG=godot-4.3-stable` and compiles generated wrappers at `-O1` to reduce build time on modest machines. Set `GODOT_CPP_OPTIMIZATION_LEVEL=3` for maximum wrapper optimization. To choose a different Godot minor, use a fresh build directory and set the tag, API version, and descriptor minimum together:

```sh
cmake -S . -B build/godot-44 -DENABLE_GODOT=ON \
  -DGODOT_CPP_TAG=godot-4.4-stable \
  -DGODOTCPP_API_VERSION=4.4 \
  -DKAGRENAC_GODOT_COMPATIBILITY_MINIMUM=4.4
cmake --build build/godot-44 --target godowind -j2
```

Do not lower only `compatibility_minimum`: it does not change the GDExtension interface used by the binary. Use a fresh build directory when changing API versions. For an offline build, set `-DGODOT_CPP_PATH=/path/to/matching/godot-cpp -DGODOT_CPP_FETCH=OFF`.

A desktop `godowind` build also copies the editor shell and `libgodowind.so` into `./_godot`. Open that folder in Godot 4.3+, or copy `addons/godowind`, `scenes/`, and `scripts/` into another Godowind project. The main scene streams Morrowind LAND and LTEX; Oblivion only stores its install path so far.

The Android preset installs the extension, `libffmpeg.so`, and the descriptor. Copy `libgodowind.android.arm64.so` and `libffmpeg.so` into `addons/godowind/bin/` before opening the project in the Android Godot editor. The editor cannot see Termux libraries, so `.bik` conversion uses that bundled FFmpeg. A Termux CLI build does not bundle it: `pkg install ffmpeg` and `./build.sh --preset cli-termux`.

## Emscripten core build

```sh
./embuild.sh
```

This invokes `emcmake` and installs static libraries under `_wasm/`. It is an experimental portability check for the format libraries, not a playable browser build. See the [Wraithguard guide](../wraithguard/README.md) for the portable content API and remaining browser work.

## API documentation

With Doxygen installed, run `cmake --build build --target docs`; HTML is written to `build/docs/html/`.
