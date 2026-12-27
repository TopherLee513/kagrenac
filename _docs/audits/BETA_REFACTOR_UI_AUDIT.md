# Beta refactor and UI audit

Audit date: 2026-12-27. This records source-level observations for the
`dev-v0.1.5` refactor. Historical verification statements below remain tied to
their recorded commit and do not claim current device verification.

## Current refactor status

- The working refactor branch is `dev-v0.1.5`, based on the pushed beta9 line.
- CMake now exposes `Kagrenac-GX` and `Workshop` build targets. Existing
  `godowind` and `vivec` binary/addon names remain compatibility outputs until
  their Godot descriptor and script-facing command migrations are verified.
- Presets include `kagrenac-gx-linux`, `kagrenac-gx-android`, and
  `workshop-cli`, alongside the existing Godowind export presets.
- Native GDExtension sources now live under `kagrenac/kagrenac-gx/`; Godot
  addon/export-shell sources are under `kagrenac/godowind/`; Workshop source
  ownership moved to `kagrenac/workshop/`. The exported `.so`, descriptor,
  addon path, and `vivec` executable remain compatible outputs for now.
- Godot staging defaults to `_godot` and accepts
  `KAGRENAC_GODOT_PROJECT_DIR` at configure time for a user-selected project
  folder. The stage operation overlays the owned files and preserves unrelated
  files in that project.
- `ANDROID_NDK_ROOT` is the Android preset's toolchain source. The old
  unsuffixed Android build tree had cached NDK r25b compiler/sysroot paths even
  after the environment moved to r30. Android presets now use separate `*-r30`
  build trees, and root CMake rejects a compiler outside the selected NDK.
  Fresh configuration selects NDK r30 Clang 21 and the r30 zlib sysroot; the
  package workflow pins `30.0.16248370`. An old Clang 14 Godot-C++ archive had
  been copied into the new cache through a broad fallback; that fallback is
  removed, and only the NDK-specific generated dependency cache is used.
- Android FFmpeg configuration now disables unused hardware-acceleration
  backends. This avoided duplicate Vulkan objects in the NDK r30 shared library.
  Generated Godot-C++ wrappers use batches of eight on Android, reducing the
  clean Godot-C++ build from 1,014 Ninja actions to 169 while keeping
  hand-written source files outside unity batches.
- The portable core families already compile as focused object/static targets.
  Godowind still has a 3,609-line `runtime.cpp`; the runtime decomposition is
  not complete and must preserve the existing Godot API and exported packages.

The Linux Kagrenac-GX target and Workshop CLI target built successfully before
the source moves; the desktop CLI suite passed 34/34 tests at that point. The
r30 Android dependency configure now completes and the extension is being
rebuilt against r30-cached dependencies. The moved-source Linux build, final
Android extension link, APK export, and device run still require verification.

## Refactor sequence

1. Keep user-facing binaries and addon ABI compatible while exposing the new
   CMake component names (`Kagrenac-GX`, `Workshop`) and moving implementation
   under the planned focused source trees.
2. Extract large runtime responsibilities behind narrow interfaces before
   changing target names. The TES4 world and terrain libraries already
   demonstrate this; BIK conversion is the next extracted runtime component.
3. Split Keening and Sunder by ownership, not file count. Shared format IO,
   TES3/TES4 record semantics, archive streaming, mesh, image, and video
   handling should remain independently testable and preserve the existing
   `libkeening.a` and `libsunder.a` outputs.
4. Update CMake presets and install/export paths with each move, then build
   CLI-only and Godot targets before proceeding to dependent modules. Keep
   parser tests and fixtures at repository scope until their ownership is
   stable.

## Current target graph

The source-level CMake graph has `keening` and `sunder` feeding
`wraithguard_core`; optional `wraithguard_godot` feeds the `Kagrenac-GX`
component (compatibility target `godowind`), whose
internal `godowind_runtime_video`, `godowind_runtime_terrain`, and
`godowind_runtime_world` archives compile runtime components into one
extension. `vivec_core` and `vivec` are CLI/TUI compatibility targets and are only added when
`ENABLE_CLI` is enabled. Godot and `godot-cpp` are only required when
`ENABLE_GODOT` is enabled. Registered tests are collected from root `tests/`.
The top-level source directories now match these names: `kagrenac/kagrenac-gx`,
`kagrenac/godowind`, and `kagrenac/workshop`.
Keening's shared, TES3, and TES4 sources now compile as `keening_core_obj`,
`keening_tes3_obj`, and `keening_tes4_obj` object targets folded into the
unchanged `keening` static library. This family split is intended to support
targeted incremental builds. The `godot-desktop` preset built all targets and
the all 24 CTest cases passed after the change.

Sunder compiles core asset operations, BSA archive IO, shared NIF document,
schema, scene contract and glTF writer, the TES3 block decoder and asset/KF
conversion, the TES4-plus Bethesda block decoder, image, and video sources
through `sunder_core_obj`, `sunder_archive_obj`, `sunder_mesh_obj`,
`sunder_tes3_mesh_obj`, `sunder_tes4plus_mesh_obj`, `sunder_image_obj`, and
`sunder_video_obj`, folded into the unchanged `sunder` static library. TES3
and TES4-plus block decoders now rebuild independently; file-header/version
dispatch and shared scene types remain in the common layer. FFmpeg include
requirements remain attached to the video component.

## C++ findings

- `kagrenac/kagrenac-gx/src/runtime.cpp` remains over 3,000 lines and combines plugin
  orchestration, archive/media access, audio, CELL realization, save data,
  and menu assets. Avoid extracting methods that depend on many anonymous
  helpers; move coherent ownership groups and promote only genuinely shared
  helpers into private runtime utilities.
- TES4 CELL and LAND implementations and the new BIK video component compile
  as separate static components. Worker thread state stays with
  `GodowindRuntime`; full desktop extension build and all 24 registered tests
  pass after extraction.
- `kagrenac/keening/src/tes4/record_parser.cpp` and `parse_extended.cpp`, and
  `kagrenac/sunder/src/nif_scene.cpp`, remain large parsing units. Split by record
  family/schema ownership after adding or preserving fixtures, not by arbitrary
  line ranges.
- Keep engine APIs in Wraithguard's Godot adapter and Godowind. Keening and
  Sunder remain engine-neutral. Never use a source-code import from OpenMW;
  documentation may be used as a reference with attribution where relevant.

## UI findings

- The launcher and gameplay surfaces have primary `.tscn` scenes, so their
  hierarchy can be edited in Godot. Preserve those as the source of truth and
  keep scripts focused on state, signals, and short-lived native pickers.
- `kagrenac/godowind/addons/godowind/terrain_dock.gd` still constructs most of the
  Editor dock through `add_child()`. Move its stable hierarchy into a `.tscn`
  and use unique-name references; keep dynamic plugin rows and transient file
  dialogs in code.
- The launcher includes large scene-defined controls, but responsive behavior
  and Android storage picker permissions still need device verification. Do
  not infer touch usability from source dimensions alone; verify 48 dp targets,
  safe areas, keyboard focus, and landscape layout on device.
- The staged `_godot` main project starts headless under Godot 4.3 for 120
  frames with `Godowind: Initialized` and no script/runtime error lines. This
  checks startup logic, not visual clipping or Android touch behavior.
- UI work should be performed after the runtime ownership split stabilizes so
  scene-facing API changes do not need to be repeated during module moves.
