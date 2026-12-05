# Build configurations

Kagrenac uses CMake 3.22+, C++20, and Ninja (Make also works). Keep build trees separate by compiler, target OS, architecture, and Godot API version; do not reuse a native build directory for an Android or Emscripten toolchain.

## Dependencies

- Desktop: C++20 compiler, CMake, Ninja, zlib, and `ffmpeg` if video conversion is needed. Raylib is optional and only used by the desktop `vivec-gui` target.
- Godot: Godot 4.3 and the matching `godot-cpp` `godot-4.3-stable` source. A 4.3-built extension can target later Godot 4.x minor releases; the reverse is not compatible with the 4.3 editor. Build the bindings, Wraithguard, and Godowind against the same API.
- Termux: `pkg install cmake clang ninja zlib`. `cli-termux` does not require Godot or Raylib. For a Godowind extension, use the Android NDK preset instead of treating a Termux host build as an NDK cross-build.
- Android NDK: set `ANDROID_NDK_ROOT` to an installed NDK. The `godot-android` preset builds the arm64-v8a extension with bundled FFmpeg.
- Emscripten: install and activate the Emscripten SDK so `emcmake` is available. CMake uses the Emscripten zlib port for compressed record support.

Fetched dependency sources are stored under `_deps/`; `godot-cpp-<tag>` sources and `build/<preset>/_deps/godot-cpp` outputs keep API/platform builds separate. FetchContent state and normal build outputs live under `build/<preset>/`. Do not place game assets in either tree or commit them.

## Build matrix

| Configure/build preset | Use |
|---|---|
| `cli-desktop` | Desktop Vivec CLI and `vivec-gui` when Raylib is installed; Godot export commands are disabled. |
| `godot-desktop` | Full native pipeline and Godowind extension, built against Godot 4.3 API. |
| `cli-termux` | Native Termux CLI; no GUI, Godot bindings, or NDK cross-compilation. |
| `godot-android` | Android NDK arm64-v8a extension. Requires `ANDROID_NDK_ROOT`; this does not package a Godot APK. |
| `library-desktop` | Standalone TES3 and TES4 Keening plus Sunder and Wraithguard core. |
| `library-tes3`, `library-tes4` | Portable TES3-only or TES4-only libraries with matching test suites. |
| `library-wasm` | Standalone TES3 Wraithguard core and dependencies for Emscripten. |
| `godot-wasm` (also `godot-web`) | Threaded Godot WebAssembly extension. |
| `library-wiiu`, `library-ps3`, `library-xbox` | Experimental portable library builds for devkitPro, PS3DEV and original Xbox nxdk. See the console build notes below. |
| `library-360` | Xbox 360. Set `XBOX360_TOOLCHAIN_FILE` to a C++20 toolchain with target zlib. |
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

## Console library builds

Run the wrapper from the checkout with the matching SDK environment variable set.

| Wrapper | SDK root | Verified build stage |
|---|---|---|
| `./build_wiiu.sh` | `DEVKITPRO` | devkitPPC GCC 16.2 requires host glibc 2.36. With a compatible loader, all three archives built and installed, and a Wraithguard consumer linked as a 32-bit big-endian PowerPC ELF. Hardware execution is pending. |
| `./build_ps3.sh` | `PS3DEV` | The installed PPU compiler requires host glibc 2.38. With a compatible loader, GCC 7.2 still rejects `-std=c++20`. A C++20 PPU toolchain is required. |
| `./build_xbox.sh` | `NXDK` | A fresh configure succeeds with the installed nxdk and Clang 14. This SDK disables C++ exceptions. Keening’s record serializer and Sunder’s NIF schema reader still require exception handling. |

For Wii U and PS3, run the SDK compiler's `--version` on the build host before configuring. A loader error identifying a missing glibc version requires a compatible host environment or a toolchain built for that host. These versions describe the installed compiler binaries.

For the original Xbox, build nxdk's zlib archive under `$NXDK/lib/libzlib.lib`. Kagrenac uses nxdk's `Z_SOLO` interface for compressed plugin records and BSA entries. If a previous configure reported that Clang has no known compile features, select a fresh build tree to repeat compiler detection:

```sh
cmake --preset library-xbox -B build/library-xbox-clean
cmake --build build/library-xbox-clean
```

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

The Android preset stages the arm64 extension, `libffmpeg.so`, and the descriptor in `_godot/addons/godowind/`. Open the staged project in the editor and export with the Android preset. The editor cannot see Termux libraries, so `.bik` conversion uses that bundled FFmpeg. A Termux CLI build does not bundle it: `pkg install ffmpeg` and `./build.sh --preset cli-termux`.

## Signing an Android export

Enable **Package → Signed** in the Android export preset. A debug export uses the preset credentials or the debug keystore under **Editor Settings → Export → Android**. Its alias and password must match the selected keystore. Updates require the same signing key as the installed application. Keep a private backup of the key and its credentials if you intend to install future builds over this one.

Verify the final APK with Android SDK Build Tools before transferring it:

```sh
apksigner verify --verbose --print-certs Godowind.apk
unzip -Z1 Godowind.apk | grep '^lib/arm64-v8a/'
```

The standard arm64 export includes both `libgodowind.android.arm64.so` and `libffmpeg.so`. The bundled FFmpeg targets API 28 or later.

## WebAssembly

The portable build and Godot side module were built with Emscripten 3.1.62. From an installed emsdk checkout, activate the SDK in the current shell:

```sh
./emsdk install 3.1.62
./emsdk activate 3.1.62
source ./emsdk_env.sh
```

Return to the Kagrenac checkout and run `./build_wasm.sh` for the portable archives under `_app/library-wasm/`. Run `./build_wasm.sh --godot` to build `build/godot-wasm/godowind/libgodowind.so` and stage it as `_godot/addons/godowind/bin/libgodowind.web.threads.wasm`.

Build both native presets once to supply both architectures. Subsequent desktop or Android builds and installs collect available sibling preset outputs into the same editor project. A clean checkout requires both toolchains for a dual-platform project.

Use matching Godot export templates and enable **Extensions Support** and **Thread Support** in the Web preset. Serve the export on localhost or HTTPS with `Cross-Origin-Opener-Policy: same-origin` and `Cross-Origin-Embedder-Policy: require-corp`. Game data must be available in the browser virtual filesystem.

## API documentation

With Doxygen installed, run `cmake --build build --target docs`; HTML is written to `build/docs/html/`.

On Android, tap **Browse**, allow shared storage access in system settings, then tap **Browse** again and select `Morrowind/Data Files`. The native archive reader needs filesystem paths. On Android 11 and later the debug/sideload preset requests all-files access. A Play-distributed build should evaluate a directory-grant importer.
