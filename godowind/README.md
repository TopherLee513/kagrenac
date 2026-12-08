# Godowind

For the wider plan, see the [Godowind editor milestones](../_docs/milestones/GODOWIND_EDITOR.md),
[Morrowind support checklist](../_docs/milestones/MORROWIND.md), and [loader review
plan](../_docs/LOADER_REVIEW.md). The Game & Load Order, Terrain, and Media tabs
are implemented with initial terrain baking and media copy/conversion. Remaining
work and verification limits are tracked in the editor checklist. Splitting
`kagrenac_main.gd` responsibilities and adding a wide-screen loading panel with
contextual hints remain planned.

Use `godot-desktop`, `godot-android`, or `godot-wasm` for the extension. Native builds install libraries under `_prefix/<platform>/` and collect available companion binaries under `_godot/addons/godowind/bin/`. Use the `godot-export-linux`, `godot-export-android`, and `godot-export-web` CMake build presets to create packages under `_app/godot-desktop/`, `_app/godot-android/`, and `_app/godot-web/`; these invoke the installed Godot editor after checking the matching extension library. The loading overlay owns art and hints; the player controller owns movement. Android Browse requests shared-storage access for the native reader. See the [export and signing guide](../_docs/BUILD.md).

Godowind is the Godot 4 GDExtension and runtime. It loads selected plugins and their masters, mounts matching BSAs, resolves loose files, and streams cells and terrain into Godot nodes. Stream mode keeps converted game assets out of the project; baked and hybrid project generation is owned by Vivec/Wraithguard.

The canonical installable Godot addon is
[`addons/godowind/`](addons/godowind/). CMake configures its
`godowind.gdextension.in` descriptor and stages the addon for Vivec/Wraithguard
project installation. Native libraries are installed in the addon `bin/`
directory by the build or project-deployment step.

The desktop build also installs a runnable editor project at `./_godot`
from [`editor_shell/`](editor_shell/). Open it in Godot 4.3+ and press F5.
Show terrain reads LAND and LTEX from the selected Morrowind plugins
(Morrowind.esm and Bloodmoon.esm by default) and leaves the menu up.
Copy `addons/godowind` plus `scenes/` and `scripts/` into another project
when `_godot` is only a staging folder. Oblivion can be selected and its
path is saved; TES4 terrain streaming is not implemented yet.

The standard CMake build stages `_godot` once through the `godowind_project`
target. A separate addon copy under the build tree is retained for Vivec's
project-deployment path; it is not a second copy inside the Godot project.

The Godot Editor plugin presents game selection, installation path, and plugin load order in a resizable, scrollable `Game & Load Order` dock tab. Its status panel stays visible while tab content scrolls.

The runtime now displays an in-game clock, date, and current weather in the HUD. Time advances while exploring on foot, drives a basic outdoor day/night lighting cycle, and triggers a daily weather roll using the selected region's TES3 `WEAT` probabilities. Basic fog, sunlight changes, and rain/ash/blight/snow particle effects are included. Weather transitions, weather audio, and visual parity with the original game remain unfinished. Placed creatures use their `MODL` assets; placed NPCs assemble available race/gender body-part meshes and resolve their textures. NPCs and creatures have basic interaction targets that emit `actor_interacted`; dialogue, AI, full body/equipment selection, skeletons, and animation are still open.

The runtime caches decoded TES3 sound streams, supports one-shot positional sound records, and routes DOOR open/close sounds only for local animated doors. Footsteps alternate Morrowind's explicit `FootBareLeft` and `FootBareRight` records; the player equipment/material context needed to select the Bare, Light, Medium, Heavy, or Water sets is not implemented yet. Cell-transition doors remain immediate and silent. Audible output still needs validation in a live game session. The gameplay pause menu is a separate script with Escape/controller Start, debug status/error output, Options return, and orderly quit handling. Save and Load actions are visible placeholders until runtime save writing and restore are implemented.

Touch devices show a virtual movement stick, drag-to-look area, Jump, Use, and Pause controls during gameplay. The TES3 player controller accepts these inputs alongside keyboard input. Godot's Mobile renderer is now the Android default; Android interior lighting adds a small visibility floor for cells that otherwise render nearly black. Options includes Mobile, Compatibility, and Forward+ renderer choices. Godot 4.3 selects a renderer before GDScript runs, so an existing APK cannot switch engines live: on an editable project the setting is saved for restart, and a packaged app requires a new export. On-device rendering and touch testing remain required.

The Terrain tab selects a Morrowind exterior grid center and radius, previews it in the edited scene, or bakes the runtime's LAND meshes as compressed `ArrayMesh` resources under a `res://` directory. It also writes a `terrain_region.tscn` that references those resources. Existing outputs are never overwritten; choose a new output folder for another bake. The headless smoke test verifies resource and scene save/reload using a synthetic mesh. A real-install visual check of texture bindings, collision, and parity with streamed terrain is still needed.

The Media tab copies selected loose folders or matching entries from one discovered BSA (`Music`, `Sound`, `Video`, `Textures`, `Icons`, `Splash`, `BookArt`, and `Meshes`) into the canonical `res://data_files/<game-id>/` tree while preserving relative paths and skipping existing files. Expanded entries from `Morrowind.bsa` go under `tes3/Morrowind.bsa/`; original archives are copied under `tes3/archives/`. Optional DDS-to-PNG and BIK-to-OGV conversions use Sunder; BIK conversion needs its FFmpeg backend. Godowind owns the editor UI and project writes, while Sunder owns archive reading and media conversion. Real game-video conversion, source provenance manifests, cross-archive deduplication, other image formats, and full Godot import validation remain open.

Wraithguard's baked and hybrid project pipeline uses the same `res://data_files/<game-id>/` root. Plugin-derived data is scoped under `<plugin>.esm/`; CELL scenes are stored under `scenes/interior/<cell-id>/` or `scenes/exterior/<x>_<y>/`, with CELL and reference metadata attached to their roots/nodes. The generated world scene links those per-CELL scenes. Runtime exterior prefetch now excludes cached NIF meshes and LAND textures, and the worker warms both missing model/body-part bytes and exterior LTEX image bytes from the target 3x3 region. Godot resources and nodes are still created on the main thread after prefetch joins; fully asynchronous scene realization, load scheduling ahead of cell boundaries, and hitch measurements remain planned.

## Godot API compatibility

The default binding is `godot-cpp` `godot-4.3-stable`, with extension minimum 4.3. Build the C++ extension, Wraithguard, and godot-cpp against the same API. Changing only `compatibility_minimum` does not change a compiled binary's interface. A 4.3-built extension can be used with later Godot 4.x minor versions; an extension built against a newer API cannot be loaded by Godot 4.3.

```sh
cmake -S . -B _build/godot43 -DENABLE_GODOT=ON \
  -DGODOT_CPP_TAG=godot-4.3-stable \
  -DGODOTCPP_API_VERSION=4.3 \
  -DKAGRENAC_GODOT_COMPATIBILITY_MINIMUM=4.3
cmake --build _build/godot43 --target godowind -j2
```

Use a separate build tree for each engine API and platform. For offline builds, point `GODOT_CPP_PATH` to the matching source checkout and disable fetching. Android NDK builds use `cmake --preset godot-android`; they do not build the Raylib GUI or package an APK. See [`_docs/BUILD.md`](../_docs/BUILD.md).

## Runtime boundaries

`GodowindRuntime` is the Godot-facing facade over Keening and Sunder. It defaults to `Morrowind.esm`; selected plugins pull in their masters. Keep Godot node creation and resource ownership here or in Wraithguard. Keening and Sunder remain independent of Godot so future browser, Unity, and Unreal adapters can reuse them.

The TES3 addon keeps `TES3CellData` as the Godot Resource snapshot for CELL and placed-reference metadata. `TES3CellManager.attach_cell_data()` maps metadata emitted by the C++ runtime into that Resource after a cell is loaded; it does not own scene nodes or source records. This keeps snapshot construction and the Resource schema independent of the main menu and player controller.

Cell references are interpreted by `wraithguard::tes3::resolve_cell_content()` before Godowind creates nodes. The Godot runtime is responsible for meshes, physics, lights, audio players and scene metadata. A missing or undecodable placed mesh uses the source game's `meshes\\marker_error.nif` when it can be resolved; the original reference remains in `kagrenac_missing_assets` and carries `kagrenac_missing_mesh` metadata. LIGH negative and off-by-default flags are respected. F3 toggles source marker meshes and debug location markers for transitions, lights, and resolved sound emitters; it does not disable the actual light or audio node.

The headless Morrowind data smoke check loaded the Imperial Prison Ship and Seyda Neen CELLs, decoded their placed model assets, generated fallback meshes for unresolved references, built available colliders and lights, started three Seyda Neen sound emitters after attaching their CELL to the scene tree, and toggled debug markers. This validates audio node creation and lifecycle but cannot verify audible output in headless mode. Visual inspection in the Editor is still needed for interior exposure and upside-down foliage.

Door interactions are handled by the TES3 `DoorActivator` helper rather than the main runtime script. In debug mode, `U` unlocks the looked-at locked reference while walking. Non-transitioning door activators animate between open and closed states, rotating their rendered mesh and collision body together; the state cache restores them after cell unload/reload. Doors with a destination transition immediately and never animate or enter that cache. The Godot 4.3 smoke check is `godot --headless --path _godot --script res://addons/godowind/tests/door_activator_smoke.gd` and covers the key gate, local animation/state restoration, immediate destination transition, and absence of destination-door state.

The Android arm64 Godowind extension and bundled FFmpeg build and stage with `godot-android`. The CMake target exports a debug APK containing both `libgodowind.android.arm64.so` and `libffmpeg.so`. The Android renderer override is set to Compatibility (OpenGL) for the Samsung A17 gray-screen investigation; this local APK still needs on-device verification. Godot fell back to Android build-tools 32.0.0, so aligning the SDK build-tools with the target is recommended. The tree foliage orientation is also not visually verified; the adapter currently flattens NIF scene geometry and does not apply camera-facing `NiBillboardNode` behavior.

Godowind reads MP3 streams directly through Godot's `AudioStreamMP3` and PCM WAV data through `AudioStreamWAV`, including assets streamed from BSA archives. The Media bake step copies WAV and MP3 bytes unchanged; there is no audio conversion requirement. Current WAV runtime decoding accepts PCM 8-bit or 16-bit mono/stereo.

Android's embedded FFmpeg currently writes MP4 when asked for OGV, while the project uses Godot 4.3's `VideoStreamTheora`, which expects OGV. Therefore BIK video playback is not supported on Android yet; this requires an Android-compatible video playback path or an available Theora encoder.

The Web CMake export preset and staging path are defined, but have not been run because Emscripten is not installed in this environment. Verify the Godot Web package in an activated emsdk environment. No Android Vivec GUI or browser world viewer is implemented yet.
