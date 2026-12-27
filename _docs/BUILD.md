# Build configurations

Kagrenac uses CMake 3.22+, C++20, and Ninja (Make also works). Keep build trees separate by compiler, target OS, architecture, and Godot API version; do not reuse a native build directory for an Android or Emscripten toolchain.

## Component versions

Libraries use independent Semantic Versioning. CMake component project versions
are the source of truth for build/package metadata; increment MAJOR for
incompatible public API changes, MINOR for compatible features, and PATCH for
compatible fixes. Keening is `0.3.0`, Sunder `0.2.1`, Wraithguard core
`0.1.0`, Wraithguard Godot adapter (`wraithguard-gd`) `0.1.0`, and the
Kagrenac-GX GDExtension `0.1.3`. CMake exposes the `Kagrenac-GX` build target;
the shipped binary, extension symbol, and addon path retain their Godowind
names for existing projects during this refactor.

## Dependencies

- Desktop: C++20 compiler, CMake, Ninja, zlib, and `ffmpeg` if video conversion is needed. Raylib is optional and only used by the desktop `vivec-gui` compatibility target.
- Godot: Godot 4.3 and the matching `godot-cpp` `godot-4.3-stable` source. A 4.3-built extension can target later Godot 4.x minor releases; the reverse is not compatible with the 4.3 editor. Build the bindings, Wraithguard, and Godowind against the same API.
- Termux: `pkg install cmake clang ninja zlib`. `cli-termux` does not require Godot or Raylib and explicitly clears Termux's default Android target flags for a native Linux host build. For a Godowind extension, use the Android NDK preset instead of treating a Termux host build as an NDK cross-build.
- Android Godot from Termux: set `ANDROID_NDK_ROOT` to the installed NDK and use the `godot-termux` preset to build and stage the arm64 extension and editor project under `_godot`; open that project with the Android Godot Editor.
- Android NDK: set `ANDROID_NDK_ROOT` to NDK r30 LTS (`30.0.16248370`). The `godot-android` preset reads its toolchain from that environment variable and uses an NDK-r30-specific CMake build tree, so a cached r25 compiler cannot silently leak into the r30 build. GitHub package builds install and use the same pinned NDK.
- Emscripten: install and activate the Emscripten SDK so `emcmake` is available. CMake uses the Emscripten zlib port for compressed record support.

### Embedded FFmpeg

The `cli-desktop`, `godot-desktop`, and `library-desktop` presets use a local
static FFmpeg/Theora bundle for BIK conversion. On first CMake configuration,
the dependency setup downloads checksum-verified FFmpeg/Xiph source archives
into `_deps/ffmpeg-src/`, builds them, and installs the results under
`_build/linux-x86_64/ffmpeg/` before configuring Sunder. Subsequent
configurations reuse the completed bundle.
The `cli-desktop-clang` and `godot-desktop-clang` presets select `clang++`
and use separate build trees; Clang and its C++ standard-library development
files must be installed (for example, `libstdc++-dev` on Debian/Ubuntu).

```sh
cmake --preset cli-desktop -DKAGRENAC_FFMPEG_BUILD_JOBS=4
cmake --build --preset cli-desktop --parallel 2

cmake --preset cli-desktop-clang
cmake --build --preset cli-desktop-clang --parallel 2

GODOT_BIN="$HOME/bin/Godot_v4.3-stable_linux.x86_64" \
  cmake --preset godot-desktop
cmake --build --preset godot-desktop --parallel 2

GODOT_BIN="$HOME/bin/Godot_v4.3-stable_linux.x86_64" \
  cmake --preset godot-desktop-clang
cmake --build --preset godot-desktop-clang --parallel 2
```

`KAGRENAC_FFMPEG_ROOT` defaults to `_build/<platform>/ffmpeg` for native
platforms and `_build/android-armv8/ndk-r30/ffmpeg` for Android NDK r30; it can
point at another compatible local build. Set `KAGRENAC_FFMPEG_BUILD_JOBS` to
control the configure-time build parallelism (default: 2), or set
`-DKAGRENAC_FFMPEG_FORCE_REBUILD=ON` to reconfigure the bundled FFmpeg build.
A cold bundle build uses the upstream POSIX configure scripts, Make, and
pkg-config. Install NASM for the desktop x86_64 bundle. Kagrenac runs those tools directly from CMake. For a standalone
bundle build, use
`cmake -DFFMPEG_PLATFORM=desktop -P cmake/build_ffmpeg.cmake` (or
`-DFFMPEG_PLATFORM=android` with the Android NDK).
The bundle includes the Bink demuxer and Theora/Vorbis encoders.
`GODOT_BIN` sets the Godot editor used by `godot-export-*` targets. The
Android preset uses the Android NDK toolchain, which selects target Clang
automatically, and runs the corresponding arm64 FFmpeg bootstrap before
staging its shared `libffmpeg.so` bundle:

```sh
ANDROID_NDK_ROOT=/path/to/ndk \
GODOT_BIN="$HOME/bin/Godot_v4.3-stable_linux.x86_64" \
  cmake --preset godot-android
cmake --build --preset godot-android --parallel 2
cmake --build --preset godot-export-android
```

`godot-android` and `godot-termux` use the NDK-r30 Android arm64 bundle at
`_build/android-armv8/ndk-r30/ffmpeg`. `cli-termux` is a native Termux-host
build; when `ANDROID_NDK_ROOT` points to the same NDK it shares that Android
dependency cache. The installed CLI
finds `libffmpeg.so` in its sibling `lib/` directory. Cross-target portable
library and Web presets omit video conversion.

CMake shares pinned Godot 4.3 sources in `_deps/godot-cpp-src/` and FFmpeg in
`_deps/ffmpeg-src/`. Do not clone another `godot-cpp` tree. `_deps/` is
third-party source only. Each platform **installs** Keening, Sunder, Wraithguard,
godot-cpp, and FFmpeg into `_build/<platform>/`. Android's generated dependency
builds are separately cached in `_build/android-armv8/ndk-r30/`:

```
_build/<platform>/
  include/
  lib/libkeening.a
  lib/libkeening_tes3.a
  lib/libkeening_tes4.a
  lib/libsunder.a
  lib/libwraithguard_core.a
  lib/libwraithguard_tes3.a
  lib/libwraithguard_tes4.a
  lib/libgodot-cpp.a
  bin/
  godot-cpp/     # native shared bindings build
  ffmpeg/        # native FFmpeg bundle
  ndk-r30/       # Android-only compiled dependency cache
    godot-cpp/
    ffmpeg/
  <preset>/      # CMake/Ninja scratch (safe to delete)
```

Reserved names under the platform install root: `lib`, `include`, `bin`,
`godot-cpp`, and `ffmpeg`. Android's NDK-generated dependency cache is isolated
under `ndk-r30/`; its own `libgodot-cpp.a` is imported only by a build using
that NDK cache. Bindings compile from `_deps/godot-cpp-src`; generated headers
and compiled archives are retained for later builds using the same NDK major.
The Android extension and FFmpeg bundle still install/package through the
platform prefix and Godot project staging flow.
Debug uses `_build/<platform>-debug/`. Clang uses `_build/linux-x86_64-clang/`.
Android 64-bit trees use the Kagrenac id `android-armv8` (`_build/android-armv8/`). The NDK ABI is still `arm64-v8a`; Godot’s binary name remains `libgodowind.android.arm64.so`. A 32-bit tree would be `android-armv7`.
Compatible prebuilt archives can also be supplied with `GODOT_CPP_PREBUILT`
and `GODOT_CPP_PREBUILT_ROOT`.

Keep preset configure trees under `_build/<platform>/<preset>/` for
incremental application builds. `cmake --install` writes libraries and
headers into `_build/<platform>/`. Export presets still produce runnable
packages under `_app/godot-<platform>/`. Do not install libraries into
`_app/` or `_prefix/`.

### Incremental component builds

Keening and Sunder compile responsibility-specific object targets. Build one
component while iterating, then build the public archive or application target
to relink its consumers. For example, after configuring the TES4 preset:

```sh
cmake --build _build/linux-x86_64/library-tes4 --target keening_tes4 --parallel 4
cmake --build _build/linux-x86_64/library-tes4 --target sunder_tes4plus_mesh_obj --parallel 4
cmake --build _build/linux-x86_64/library-tes4 --target wraithguard_tes4 --parallel 4
```

Keening installs `libkeening.a` (core), `libkeening_tes3.a`, and
`libkeening_tes4.a`. The INTERFACE target `keening` links the enabled family
archives, so `target_link_libraries(... keening)` still pulls TES3 and TES4.
Sunder still installs one `libsunder.a` and exposes
`sunder_core_obj`, `sunder_archive_obj`, `sunder_mesh_obj`, `sunder_tes3_mesh_obj`,
`sunder_tes4plus_mesh_obj`, `sunder_image_obj`, and `sunder_video_obj`.
Wraithguard installs `libwraithguard_core.a`, `libwraithguard_tes3.a`, and
`libwraithguard_tes4.a`; the INTERFACE target `wraithguard_core` default-links
the enabled families. Keep the same configured build directory so Ninja can
reuse unchanged component objects.

Godowind also has internal `godowind_runtime_world`,
`godowind_runtime_cell`, `godowind_runtime_terrain`, and
`godowind_runtime_video` static targets. They isolate world resolution, CELL
realization, terrain streaming, and video/archive conversion respectively. The
final `godowind` extension target (exposed to CMake builds as `Kagrenac-GX`)
links those components with the adapter and Godot libraries; build that final
target after changing a runtime component. `Workshop` builds the CLI/TUI while
the `vivec` executable remains available for existing scripts.

See [DEPENDENCIES.md](DEPENDENCIES.md) for upstream projects and licenses. Preset build trees use `_build/<platform>/<preset>/`; CMake build outputs and generated dependency projects stay in that tree. Never reuse a configured build tree across platforms, ABIs, toolchains, or Godot API versions. CMake reports the selected `KAGRENAC_TARGET_PLATFORM`. Installed libraries belong under `_build/<platform>/`. Do not place game assets in these trees or commit them.

### Target-specific dependency selection

Each preset resolves and links dependencies for its target toolchain. Cross builds use their toolchain's sysroot and package configuration; host packages are not used as fallbacks for target libraries.

| Target | Dependency source and link policy |
|---|---|
| Native Linux/macOS/Windows | Target zlib from the native package manager; Godot Desktop links the local static FFmpeg bundle, while the CLI can use the optional host `ffmpeg` executable; Raylib only for native desktop `vivec-gui`. |
| Termux CLI | Termux zlib and the shared Android arm64 FFmpeg bundle. |
| Android arm64-v8a | Android NDK/sysroot dependencies; matching arm64 FFmpeg shared library only when embedding is enabled; no host `ffmpeg` executable or Raylib. Other Android ABIs must disable the arm64 FFmpeg bundle until a matching build is supplied. |
| Emscripten/WebAssembly | Emscripten zlib port and Emscripten-built dependencies; no host FFmpeg executable or Raylib. Godot Web bindings are acquired only by the Godot Web preset. |
| Wii U, PS3, original Xbox, Xbox 360 | SDK/toolchain headers and libraries, including target zlib where required; no desktop GUI, host FFmpeg executable, Android FFmpeg, or Godot dependency in the portable library presets. |

Godot-C++ source is shared at `_deps/godot-cpp-src`. Native builds cache the archive and generated wrappers under `_build/<platform>/`; Android NDK r30 uses `_build/android-armv8/ndk-r30/lib/libgodot-cpp.a` and `_build/android-armv8/ndk-r30/godot-cpp/gen/include`. Android does not reuse generic or old NDK archives. Do not leave compiled archives in the root of `_build/`. Set `GODOT_CPP_PREBUILT` only to a library built for the same compiler, target platform, architecture, and Godot API as the current preset. TES3-only and TES4-only library presets compile against the same prefix but do not install into it (`KAGRENAC_INSTALL_LIBRARIES=OFF`).

## Build matrix

| Configure/build preset | Use |
|---|---|
| `cli-desktop` | Desktop Workshop CLI/TUI (currently the `vivec` compatibility executable) and `vivec-gui` when Raylib is installed; Godot export commands are disabled. |
| `godot-desktop` | Full native pipeline and Godowind extension, built against Godot 4.3 API. |
| `cli-termux` | Native Termux CLI; no GUI, Godot bindings, or NDK cross-compilation. |
| `godot-android` / `kagrenac-gx-android` | Android NDK arm64-v8a extension. Requires `ANDROID_NDK_ROOT`; this does not package a Godot APK. |
| `godot-export-linux` | Build/stage the desktop extension, then export `_godot` to `_app/godot-desktop/Godowind.x86_64`. |
| `godot-export-android` | Build/stage Android arm64 plus bundled FFmpeg, then export `_godot` to `_app/godot-android/Godowind-0.1.3.apk` (Kagrenac-GX component version). |
| `godot-export-web` | Build/stage the Emscripten side module, then export the Web project to `_app/godot-web/index.html` and companion files. |
| `godowind-export-linux` | Configure and build the full Linux export, reusing `_build/linux-x86_64/godot-desktop`. |
| `godowind-export-android` | Configure and build the full debug APK export, reusing `_build/android-armv8/godot-android`. |
| `godowind-export-web` | Configure and build the full Web export, reusing `_build/wasm/godot-web`. |
| `library-desktop` | Standalone TES3 and TES4 Keening plus Sunder and Wraithguard core. |
| `library-tes3`, `library-tes4` | Portable TES3-only or TES4-only libraries with matching test suites. |
| `library-wasm` | Standalone TES3 Wraithguard core and dependencies for Emscripten. |
| `godot-wasm` (also `godot-web`) | Threaded Godot WebAssembly extension. |
| `library-wiiu`, `library-ps3`, `library-xbox` | Experimental portable library builds for devkitPro, PS3DEV and original Xbox nxdk. See the console build notes below. |
| `library-360` | Xbox 360. Set `XBOX360_TOOLCHAIN_FILE` to a C++20 toolchain with target zlib. |
| `cli-debug` | Desktop CLI debug build. |

## Common commands

```sh
cmake --preset cli-desktop
cmake --build --preset cli-desktop
ctest --preset cli-desktop

cmake --preset godot-desktop
cmake --build --preset godot-desktop
cmake --install _build/linux-x86_64/godot-desktop

cmake --preset cli-termux
cmake --build --preset cli-termux

ANDROID_NDK_ROOT=/path/to/ndk cmake --preset godowind-export-android
cmake --build --preset godowind-export-android
```

CTest suites can also be selected by format family with `ctest --test-dir _build/portable -L core`, `-L tes3`, `-L tes4`, `-L fo3`, or `-L fnv`. The TES4 parser is shared across Oblivion and Fallout 3/New Vegas containers; FO3/FNV selections currently verify the explicit family context and its archive-version policy, not independent game-specific record semantics. TES4 plugin headers alone do not distinguish those three games, so callers must provide the game context when the installation or filename cannot identify it.

## GitHub Actions builds and packages

The current workflow triggers and promotion order are documented in
[`RELEASING.md`](RELEASING.md). In brief, `dev` builds Debug binaries and
Godowind packages; `main` builds Release artifacts. Branch outputs are
downloadable Actions artifacts; a version tag creates a GitHub Release. Do not
assume a candidate branch is included in the workflow triggers; check the
current workflow files before relying on CI.

`scripts/build.sh --preset <name>` is an optional shortcut for configuring and
building a preset. CMake configure/build presets are the primary interface.
Build trees live under `_build/<platform>/<preset>`, and the install prefix
is `_build/<platform>/` (libraries, godot-cpp, FFmpeg). Godot exports stay
under `_app/godot-<platform>/`. Set `INSTALL_PREFIX=/custom/path` to override
an install directory. For a smaller
configure, set `-DENABLE_RAYLIB_GUI=OFF`, `-DENABLE_GODOT=OFF`, or
`-DSUNDER_BUILD_VIDEO=OFF` as needed.

### Android Release signing

Android Release exports require the three Actions repository secrets below.
Configure them under **Settings → Secrets and variables → Actions** before
relying on a Release package build:

| Secret | Value |
|---|---|
| `ANDROID_RELEASE_KEYSTORE_B64` | Base64 encoding of the release `.jks` file, with no line wrapping. |
| `ANDROID_RELEASE_KEY_ALIAS` | Alias of the signing key inside the keystore. |
| `ANDROID_RELEASE_KEY_PASSWORD` | Key password. Godot 4.3 expects this to match the keystore password. |

The forgotten password for an old keystore cannot be reset. Create a replacement signing key locally and keep both it and its password in a secure backup. Never add the key or password to Git. For Godot 4.3, use matching store and key passwords:

```sh
keytool -genkeypair -v -keystore kagrenac-release.jks -storetype JKS \
  -alias kagrenac-release -keyalg RSA -keysize 2048 -validity 10000
base64 -w 0 kagrenac-release.jks
```

Copy the base64 output into `ANDROID_RELEASE_KEYSTORE_B64`, then add the alias and password as the other two Actions secrets. On macOS, use `base64 < kagrenac-release.jks | tr -d '\n'` instead of `base64 -w 0`. The new signing identity differs from the forgotten key, so Android generally will not install these builds as updates over an app signed with the old key; uninstall that app first or use a different application ID.

For branch promotion, tag ancestry, and publishing rules, follow
[`RELEASING.md`](RELEASING.md). Do not tag an unverified candidate.

Tags are intentionally not created by branch builds. A tag push starts both platform builds, verifies the APK signature, checks that the tag points to `main`, then creates the GitHub Release and attaches the generated package assets.

## Console library builds

Run the wrapper from the checkout with the matching SDK environment variable set.

| Wrapper | SDK root | Verified build stage |
|---|---|---|
| `./scripts/build_wiiu.sh` | `DEVKITPRO` | devkitPPC GCC 16.2 requires host glibc 2.36. With a compatible loader, all three archives built and installed, and a Wraithguard consumer linked as a 32-bit big-endian PowerPC ELF. Hardware execution is pending. |
| `./scripts/build_ps3.sh` | `PS3DEV` | The installed PPU compiler requires host glibc 2.38. With a compatible loader, GCC 7.2 still rejects `-std=c++20`. A C++20 PPU toolchain is required. |
| `./scripts/build_xbox.sh` | `NXDK` | A fresh configure succeeds with the installed nxdk and Clang 14. This SDK disables C++ exceptions. Keening’s record serializer and Sunder’s NIF schema reader still require exception handling. |

For Wii U and PS3, run the SDK compiler's `--version` on the build host before configuring. A loader error identifying a missing glibc version requires a compatible host environment or a toolchain built for that host. These versions describe the installed compiler binaries.

For the original Xbox, build nxdk's zlib archive under `$NXDK/lib/libzlib.lib`. Kagrenac uses nxdk's `Z_SOLO` interface for compressed plugin records and BSA entries. If a previous configure reported that Clang has no known compile features, select a fresh build tree to repeat compiler detection:

```sh
cmake --preset library-xbox -B _build/xbox-nxdk/library-xbox-clean
cmake --build _build/xbox-nxdk/library-xbox-clean
```

## Godot 4.3 extension

The desktop preset uses the default `GODOT_CPP_TAG=godot-4.3-stable` and compiles generated wrappers at `-O1` to reduce build time on modest machines. Set `GODOT_CPP_OPTIMIZATION_LEVEL=3` for maximum wrapper optimization. To choose a different Godot minor, use a fresh build directory and set the tag, API version, and descriptor minimum together:

```sh
cmake -S . -B _build/linux-x86_64/godot-44 -DENABLE_GODOT=ON \
  -DGODOT_CPP_TAG=godot-4.4-stable \
  -DGODOTCPP_API_VERSION=4.4 \
  -DKAGRENAC_GODOT_COMPATIBILITY_MINIMUM=4.4
cmake --build _build/linux-x86_64/godot-44 --target godowind -j2
```

Do not lower only `compatibility_minimum`: it does not change the GDExtension interface used by the binary. Use a fresh build directory when changing API versions. For an offline build, set `-DGODOT_CPP_PATH=/path/to/matching/godot-cpp -DGODOT_CPP_FETCH=OFF`.

A Godowind build stages the editor project into `./_godot` by default. This is generated output, never the canonical source tree: edit `kagrenac/godowind/export_shell/` for project scenes/scripts and `kagrenac/godowind/addons/godowind/` for addon code. Set `-DKAGRENAC_GODOT_PROJECT_DIR=/path/to/project` at configure time to stage those sources into another Godot project. Staging copies files into that directory without deleting unrelated project content. Rebuild the `godowind_project` target to refresh it from source and the selected platform extension. The native extension sources are under `kagrenac/kagrenac-gx/`; the build target is `Kagrenac-GX`, while the current exported library and addon ABI names remain compatible. The runtime supports Morrowind exterior streaming and has an Oblivion path for loading the retail master, constructing `ImperialDungeon01`, resolving its start marker, and streaming sampled exterior terrain. The Oblivion build has not yet passed interactive gameplay validation; see the [Oblivion milestone](milestones/OBLIVION.md) for measured coverage and remaining work.

### Exporting Godot packages with CMake

The `godowind-export-*` presets have matching configure and build presets. Configure with `cmake --preset godowind-export-linux` (or `godowind-export-android` / `godowind-export-web`), then run `cmake --build --preset` with the same preset name. They reuse the matching `godot-*` build directory, so configuring an export does not create a second extension/dependency build tree. Legacy `godot-export-*` build preset names remain available. Linux and Web use `--export-release`; Android uses `--export-debug` for a locally installable test APK. CMake searches `PATH` and `~/bin`; set `KAGRENAC_GODOT_EXECUTABLE` to an explicit executable during configure when needed. Export targets check that their platform library exists before Godot runs. Android additionally requires the staged `libffmpeg.so` used for BIK conversion. Godot must be able to write its editor settings and cache, and its user settings must point to the Android SDK/JDK and debug signing key for Android exports.

```sh
# Linux desktop binary
cmake --preset godowind-export-linux \
  -DKAGRENAC_GODOT_EXECUTABLE="$HOME/bin/Godot_v4.3-stable_linux.x86_64"
cmake --build --preset godowind-export-linux

# Android APK (requires Android SDK/NDK, export templates, and signing setup)
ANDROID_NDK_ROOT=/path/to/ndk cmake --preset godowind-export-android \
  -DKAGRENAC_GODOT_EXECUTABLE="$HOME/bin/Godot_v4.3-stable_linux.x86_64"
cmake --build --preset godowind-export-android

# Web files (requires activated emsdk, compatible Godot Web export templates,
# and a browser deployment configured for cross-origin isolation)
cmake --preset godowind-export-web \
  -DKAGRENAC_GODOT_EXECUTABLE="$HOME/bin/Godot_v4.3-stable_linux.x86_64"
cmake --build --preset godowind-export-web
```

Each Godot build preset builds an extension for one platform. The staging step copies the current build and restores available companion platforms into `_godot/addons/godowind/bin/`. Use `cmake --install` to populate the install prefix. For a fresh project, build the matching preset first on a fresh checkout. Godot exports are written under `_app/godot-<platform>/`. The Android export uses Godot's debug export mode and configured debug keystore, suitable for local installation/testing. A release for distribution must be exported with the release keystore and credentials protected outside the repository. An Android export is not complete until the APK is created and verified; compiling the extension alone does not validate signing or packaging. The Web export enables extension and thread support; serve threaded output over HTTPS or localhost with `Cross-Origin-Opener-Policy: same-origin` and `Cross-Origin-Embedder-Policy: require-corp`. Building `library-wasm` alone does not provide a Godot Web runtime.

In this environment, the Linux preset exported a desktop executable, separate PCK, and extension successfully. The Android NDK extension and bundled FFmpeg staged successfully; a debug APK exported, passed APK signature verification, and contains both native libraries. The test used a temporary local keystore in the ignored build tree. The Emscripten SDK is not installed here, so the Web export preset has not yet been exercised end to end.

The `godot-termux` preset uses the host architecture to locate Android NDK
tools, including `linux-aarch64` on Termux devices.

The Android preset stages the arm64 extension, `libffmpeg.so`, and the descriptor in `_godot/addons/godowind/`. `godot-export-android` produces the APK after Android SDK/export template prerequisites are met. The editor cannot see Termux libraries, so `.bik` conversion uses that bundled FFmpeg. The `cli-termux` preset uses the same FFmpeg bundle.

The Android bundle uses Kagrenac's locally built FFmpeg with Ogg/Theora/Vorbis support because Godot 4.3's `VideoStreamTheora` cannot play MP4 output. CMake downloads and verifies pinned FFmpeg 7.1.1 and Xiph Ogg, Vorbis, and Theora source archives when the target bundle is missing. A target-compatible prebuilt bundle can be supplied through `KAGRENAC_FFMPEG_ROOT`; generated source/build files stay in ignored `_deps/` and are not committed. Android playback still requires device verification.

The editor shell defaults to Godot's Mobile renderer on Android while retaining Compatibility for the desktop default and Web. The renderer selector in Options writes project settings when the project file is writable. Godot initializes its renderer before game scripts run, so an exported APK cannot hot-switch renderers; change the project setting and export a new APK to apply another backend. Android interior lighting also uses a modest ambient and directional fill to avoid nearly black cells on GLES-class devices. Verify the result on the target device because this host cannot emulate its graphics driver.

## Signing an Android export

Enable **Package → Signed** in the Android export preset. CMake's debug export
target creates and reuses an ignored local debug keystore under its build tree
when no `GODOT_ANDROID_KEYSTORE_DEBUG_*` variables are set; GitHub Actions
caches and reuses its debug key across beta runs. Direct Godot Editor exports use the key configured
under **Editor Settings → Export → Android**. Updates require the same signing
key as the installed application. Keep a private backup of a key if future
builds must update an existing installation.

Verify the final APK with Android SDK Build Tools before transferring it:

```sh
apksigner verify --verbose --print-certs Godowind-0.1.3.apk
unzip -Z1 Godowind-0.1.3.apk | grep '^lib/arm64-v8a/'
```

The standard arm64 export includes both `libgodowind.android.arm64.so` and `libffmpeg.so`. The bundled FFmpeg targets API 28 or later.

## WebAssembly

The portable build and Godot side module were built with Emscripten 3.1.62. From an installed emsdk checkout, activate the SDK in the current shell:

```sh
./emsdk install 3.1.62
./emsdk activate 3.1.62
source ./emsdk_env.sh
```

Return to the Kagrenac checkout and run `./scripts/build_wasm.sh` for the portable archives under `_build/wasm/`. Run `./scripts/build_wasm.sh --godot` to build and install the Godowind Emscripten side module under `_build/wasm/`, then stage it as `_godot/addons/godowind/bin/libgodowind.web.threads.wasm`.

Build both native presets once to supply both architectures. Subsequent desktop or Android builds and installs collect available sibling preset outputs into the same editor project. A clean checkout requires both toolchains for a dual-platform project.

Use matching Godot export templates and enable **Extensions Support** and **Thread Support** in the Web preset. Serve the export on localhost or HTTPS with `Cross-Origin-Opener-Policy: same-origin` and `Cross-Origin-Embedder-Policy: require-corp`. Game data must be available in the browser virtual filesystem.

## Android game-data selection and permissions

On Android, select `Morrowind.esm` or `Oblivion.esm` directly in the launcher.
The install picker opens at the remembered Data Files path when available; the
save picker opens at the remembered save directory. File dialogs request the
platform-native picker. Godot 4.4+ supports native Android file dialogs; this
project currently targets Godot 4.3, where Android falls back to Godot's built-in
dialog until the engine and `godot-cpp` API are upgraded together. The Android
native picker has not been device-tested in this checkout.

Godowind validates the TES3/TES4 master header and uses that file's parent as
the Data Files path. Reading sibling plugins, archives, and assets still
requires Android **All files access** because the current runtime uses ordinary
filesystem paths; SAF `content://` URIs are not supported. The launcher no
longer hides behind `OS.request_permissions()` at startup: Android's
`MANAGE_EXTERNAL_STORAGE` special access cannot be granted by that runtime
permission API. Enable **Settings → Apps → Godowind → Special app access → All
files access** before scanning or loading the game. The export declares
`MANAGE_EXTERNAL_STORAGE` and `READ_EXTERNAL_STORAGE`; this broad access is
intended for sideload/debug builds. A Play-distributed build should use a
scoped directory-grant importer instead.

## API documentation

With Doxygen installed, run `cmake --build _build --target docs`; HTML is written to `_build/docs/html/`.

### Incremental builds and packaging

`godowind_project` stages the current extension and editor shell under
`_godot/`. Use the CMake install step separately to populate the install
prefix with the CLI and libraries. Linux and Web export targets select the
Godot debug template when configured with `CMAKE_BUILD_TYPE=Debug`. GitHub
Actions caches finished FFmpeg
bundles by platform and CMake bootstrap implementation, with Android entries scoped to
the NDK version. Linux jobs also cache C++ compilation through ccache.
