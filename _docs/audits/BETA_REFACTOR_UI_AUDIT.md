# Beta refactor and UI audit

Audit date: 2026-12-19. This records source-level observations for the initial
`dev-v0.1.5-beta` refactor. It is not a build or device verification report.

## Refactor sequence

1. Keep user-facing targets stable (`keening`, `sunder`, `wraithguard_godot`,
   `godowind`, `vivec`) while moving implementation under the planned
   `kagrenac/` source tree and adding real component boundaries.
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
`wraithguard_core`; optional `wraithguard_godot` feeds `godowind`, whose
internal `godowind_runtime_video`, `godowind_runtime_terrain`, and
`godowind_runtime_world` archives compile runtime components into one
extension. `vivec_core` and `vivec` are CLI/TUI targets and are only added when
`ENABLE_CLI` is enabled. Godot and `godot-cpp` are only required when
`ENABLE_GODOT` is enabled. Registered tests are collected from root `tests/`.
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

- `godowind/src/runtime.cpp` remains over 3,000 lines and combines plugin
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
- `godowind/addons/godowind/terrain_dock.gd` still constructs most of the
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
