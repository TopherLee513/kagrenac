# Godowind drop folder

This tree is what `godot-desktop` stages into `./_godot`.

The Linux, Android, and Web export presets live in `export_presets.cfg`. CMake's `godot-export-linux`, `godot-export-android`, and `godot-export-web` build presets call the matching Godot editor after staging the platform extension. See [`_docs/BUILD.md`](../../_docs/BUILD.md) for editor path, SDK, export template, signing, and Web hosting requirements.

Android uses Godot's Compatibility renderer (OpenGL) by default while mobile rendering is under device verification; the desktop renderer remains unchanged. This backend trial is intended to avoid the gray-only output reported on the Samsung A17 5G. The pause menu's renderer setting is saved for an editable project restart; changing renderer selection in an already exported APK requires rebuilding that APK. A fresh Android export is required to test this change on the device.

Open `_godot` in Godot 4.3 or later, or copy `addons/godowind`, `scenes/`, `scripts/`, `themes/`, `fonts/`, and `splash.png` into an existing Godowind project. Enable the addon, press F5, choose the Morrowind folder, and use Preview Terrain.

Godowind streams Morrowind CELL/LAND/LTEX content from the selected load order, resolves model and audio assets through Sunder, and uses Keening's layered TES3 records for CELL lighting, doors, lights, GMST settings, and region metadata. F3 toggles hidden marker meshes. The runtime includes TES3-style first-person controls, exterior day/night lighting, CELL water planes, and spatial sound emitters. The Editor terrain dock and game runtime share the same Godowind extension. TES4/Fallout runtime loading and full weather simulation remain future work.

The launcher shows `splash.png` behind the Game & Load Order and Plugin Information panels. The load-order tree uses separate master/plugin icons and keeps the source filename as the load key. It displays a HEDR name/ID when a format provides one, then falls back to the filename; current TES3 HEDR fields have no dedicated title or plugin ID. The scrollable information panel shows file size, file kind, all parsed HEDR fields, description, and required masters. Labels have minimum heights to prevent clipped text. Keening uses `Morrowind.ini` to order selected plugins and loads required masters ahead of their dependents.

In the Godot Editor, the Godowind plugin keeps game/install selection and plugin load order in a scrollable `Game & Load Order` tab. The dock can be resized with the editor; its status panel stays visible while tabs scroll. The `Terrain` tab previews a Morrowind exterior grid region or saves the current LAND `ArrayMesh` resources and a reusable `terrain_region.tscn` under a project `res://` directory. Baking refuses to overwrite existing outputs. Real-game texture and collision parity still needs visual verification.

The `Media` tab can copy selected loose `Music`, `Sound`, `Video`, `Textures`, `Icons`, `Splash`, `BookArt`, and `Meshes` folders or matching entries from one discovered BSA to `res://`, preserving relative paths and leaving existing destination files untouched. WAV and MP3 audio are copied byte-for-byte and loaded directly from loose files or BSA streams by Godowind; audio does not need conversion. Optional DDS-to-PNG and BIK video conversion use Sunder. Desktop FFmpeg can produce OGV for Godot's Theora player. Android's embedded FFmpeg currently falls back to MP4, which Godot 4.3's built-in `VideoStreamTheora` cannot play; native Android BIK playback remains unfinished.

The opening sequence attempts the Bethesda logo video, then starts `Music/Special/Morrowind Title.mp3`. The main menu buttons appear directly over the game art or video. `mw_logo.bik` transitions into looping `mw_menu.bik`. New Game plays `mw_intro.bik`, and Credits plays `mw_credits.bik`. BIK playback is supported where Sunder can produce OGV; Android playback is a known gap because the embedded converter emits MP4 and no MP4 `VideoStream` backend is included.

Options opens a separate panel from the launcher and main menu. It saves master volume, resolution, fullscreen, and render distance in `user://godowind.cfg`. Display-mode changes are skipped in headless runs.

Gameplay pause controls are implemented in `scripts/pause_menu.gd`: Escape or controller Start opens the menu, the Debug view shows runtime status and the latest error, and Quit stops audio/video, joins pending asset reads, unloads cells, and exits. Save Game and Load Game currently explain that save writing/restoration is not implemented. Door sounds play only when a non-transitioning door successfully starts its local open/close animation.

The menu uses MysticCards for headings and controls and DejaVu LGC Sans Mono for plugin filenames and metadata. The font files and matching licenses are in `fonts/`. The OpenMW font bundle also includes DemonicLetters and its license. [OpenMW font sources and licensing](https://github.com/OpenMW/openmw#font-licenses)

Interior door activators without a cell destination animate between open and closed states and retain their state across a cell reload. Doors that transition between cells activate immediately and do not play the local animation or persist an open/closed state. The distinction is shared by door sound routing.
