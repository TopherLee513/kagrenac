# PLATFORM SUPPORT

All items are initially unchecked. Mark complete only with implementation and verification evidence.

## Desktop and mobile

- [x] Linux x86_64 desktop build and CTest baseline
- [ ] Windows
- [ ] Native Termux default target
- [ ] NDK ARM32
- [x] NDK ARM64 build and debug APK packaging (device verification remains open)
- [x] Clear unversioned target flags in the native Termux preset
- [x] Godot 4.3 desktop editor and launcher smoke tests
- [x] Persistent platform dependency cache and shared sources (desktop reuse verified)

## Console

- [ ] Wii devkitPPC/GX
- [x] Wii U portable archives and downstream ELF link with devkitPPC
- [ ] Wii U execution and GX2 rendering
- [ ] PS3 PSL1GHT/RSX
- [ ] Original Xbox nxdk
- [ ] WebAssembly
- [ ] Threading and synchronous fallback
- [ ] Endianness and alignment
- [ ] Filesystem and memory constraints
- [ ] Exceptions, RTTI and atomics
- [ ] Separate hardware execution verification

## Modularization

- [x] Independent TES3 build and test suite
- [x] Independent TES4 build and test suite
- [ ] Independent FO3 build
- [ ] Independent FNV build
- [ ] Fallout 3 and New Vegas game modules implemented and independently built
- [ ] Shared parsers without duplication
- [x] No Godot dependency in portable library presets

The planned v0.1.5 runtime migration is separate from game/platform target
modularization: Wraithguard core remains portable, while the optional Godot
adapter and GDExtension are enabled only for Godot consumers. Do not infer
hardware support from this architecture; record configure, build, link,
package, and device evidence per target.

## Verification log

| Commit | Build/test evidence | Status or blocker |
|---|---|---|
| `dd7206f` + local changes | Original Xbox preset configured with nxdk and Clang 14. The ESM reader and plugin binary reader passed target syntax checks. | Keening record serialization and Sunder NIF schema parsing require exception recovery on a toolchain built with `-fno-exceptions`. |
| `dd7206f` | The PS3 PPU compiler ran with a compatible host loader and reported GCC 7.2. Its C++20 probe failed. | Requires a C++20 PPU compiler and matching target standard library. |
| `dd7206f` + local changes | `library-wiiu`, devkitPPC GCC 16.2, target zlib 1.3.1, C++20, `-O0`. Built and installed Keening, Sunder and Wraithguard core. Linked a consumer calling `ModelIndex::model_path` as a big-endian PowerPC ELF. | Used a compatible host loader for the SDK tools and static CMake probes. Hardware execution and game-data endianness remain unverified. |
| `dd7206f` + local changes | `cmake --build --preset cli-desktop` and `ctest --preset cli-desktop`: 10/10 passed, including the solo-zlib decompression regression. | Desktop regression suite passed. |
| `dd7206f` + local changes | `cmake --build --preset godot-desktop --parallel 2` and `ctest --preset godot-desktop`: 12/12 passed. Godowind editor project staging completed. | Desktop Godot build and registered tests passed. |
| `00fafac` + local changes | `library-tes3` built Keening, Sunder, and Wraithguard core with Godot/CLI disabled; 8/8 tests passed. `library-tes4` built Keening, Sunder, and Wraithguard core with TES3/Godot/CLI disabled; 7/7 tests passed. | Independent TES3 and TES4 build switches work. FO3/FNV semantics do not exist yet and remain planned, not buildable targets. Shared parsing and library responsibilities still need the full loader audit. |
