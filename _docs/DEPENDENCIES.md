# Dependencies

## Vendored inputs

| Input | Upstream | License |
| --- | --- | --- |
| `third_party/nlohmann/json.hpp` | [JSON for Modern C++](https://github.com/nlohmann/json) | MIT |
| `third_party/rapidxml/` | [RapidXML](https://sourceforge.net/projects/rapidxml/) | Boost Software License 1.0 or MIT, per the bundled notice |
| `third_party/stb/` | [stb](https://github.com/nothings/stb) | MIT or public-domain dedication, per the headers |
| `third_party/tinygltf/` | [TinyGLTF](https://github.com/syoyo/tinygltf) | MIT, with incorporated code notices in the bundled files |
| `third_party/nif.xml` | [NifTools nifxml](https://github.com/niftools/nifxml) | Upstream GPL-3.0. See the [provenance review](PROVENANCE.md) for the pinned Android copy and generated `kagrenac/sunder/include/sunder/nif_structs.hpp`. |
| Godowind launcher fonts | [OpenMW font distribution](https://github.com/OpenMW/openmw/tree/master/files/data/fonts), [DejaVu Fonts](https://github.com/dejavu-fonts/dejavu-fonts) | Mystic Cards and Demonic Letters use SIL OFL 1.1. DejaVu uses Bitstream Vera and Arev terms. See the [bundled font notices](../kagrenac/godowind/export_shell/fonts/). |

## Build and runtime dependencies

| Dependency | Upstream | License and use |
| --- | --- | --- |
| Godot Engine and export templates | [Godot](https://github.com/godotengine/godot) | MIT with third-party notices. The project targets Godot 4.3. |
| Godot C++ bindings | [godot-cpp](https://github.com/godotengine/godot-cpp/tree/godot-4.3-stable) | MIT. Shared default source checkout at `_deps/godot-cpp-src`. |
| FFmpeg 7.1.1 | [FFmpeg](https://github.com/FFmpeg/FFmpeg/tree/n7.1.1), [license details](https://ffmpeg.org/legal.html) | LGPL-2.1-or-later for the bundled configuration. Optional system FFmpeg builds follow their own configuration and terms. |
| libogg 1.3.5, libvorbis 1.3.7, libtheora 1.1.1 | [Ogg](https://github.com/xiph/ogg), [Vorbis](https://github.com/xiph/vorbis), [Theora](https://github.com/xiph/theora) | BSD-3-Clause. Built as part of the pinned FFmpeg bundle. |
| zlib | [zlib](https://github.com/madler/zlib) | zlib license. Provided by the target system, SDK, or Emscripten port. |
| Raylib | [raylib](https://github.com/raysan5/raylib) | zlib license with bundled dependency notices. Optional desktop GUI. |
| Threading and C/C++ runtimes | Target system and compiler SDK | Terms vary by target. Android uses the NDK libc++ runtime for the extension. |

Build tools include [CMake](https://github.com/Kitware/CMake) (BSD-3-Clause),
[Ninja](https://github.com/ninja-build/ninja) (Apache-2.0),
[Python](https://github.com/python/cpython) (PSF License),
[Doxygen](https://github.com/doxygen/doxygen) (GPL-2.0),
[ccache](https://github.com/ccache/ccache) (GPL-3.0-or-later), and
[pkgconf](https://github.com/pkgconf/pkgconf) (ISC) or
[pkg-config](https://gitlab.freedesktop.org/pkg-config/pkg-config) (GPL-2.0-or-later).
A cold FFmpeg build uses a POSIX shell for the upstream configure scripts
and [GNU Make](https://www.gnu.org/software/make/) (GPL-3.0-or-later). CMake
handles downloads, checksums, and extraction. The optional build shortcuts
use [Bash](https://www.gnu.org/software/bash/) (GPL-3.0-or-later).

Target toolchains and SDK packages follow their own component notices.
See [LLVM](https://github.com/llvm/llvm-project) (Apache-2.0 with LLVM
exceptions), [GCC](https://gcc.gnu.org/git.html) (GPL-3.0-or-later with runtime
exceptions for applicable libraries), [Android NDK](https://github.com/android/ndk)
and [Android SDK](https://developer.android.com/studio/terms),
[Emscripten](https://github.com/emscripten-core/emscripten) (MIT or University
of Illinois/NCSA), [devkitPro](https://github.com/devkitPro),
[PS3DEV](https://github.com/ps3dev), and [nxdk](https://github.com/XboxDev/nxdk)
(CC0 for nxdk itself, with separate component terms). The optional Xbox 360
preset accepts a caller-provided toolchain.

See [BUILD.md](BUILD.md) for dependency paths and platform setup.
