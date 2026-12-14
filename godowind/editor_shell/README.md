# Godowind drop folder

This tree is what `godot-desktop` stages into `./_godot`.

The Linux, Android, and Web export presets live in `export_presets.cfg`. CMake's `godowind-export-linux`, `godowind-export-android`, and `godowind-export-web` presets configure and build the full packages after staging each platform extension; they reuse the normal `godot-*` build directories. See [`_docs/BUILD.md`](../../_docs/BUILD.md) for editor path, SDK, export template, signing, and Web hosting requirements.

Renderer selection is fixed by the Godot export preset and cannot be changed from the running app. The Options panel omits renderer controls and applies supported visual settings immediately; saved values persist across launches.

Open `_godot` in Godot 4.3 or later, or copy `addons/godowind`, `scenes/`, `scripts/`, `themes/`, `fonts/`, and `splash.png` into an existing Godowind project. Enable the addon and press F5 to start in `scenes/launcher.tscn`. Select `Morrowind.esm` in the Game tab, then select **Start Game**; the TES3 runtime scene is `scenes/tes3_world.tscn`.

The launcher Build tab can export the checked TES3 load order as `user://data_files/tes3/Kagrenac.km/Kagrenac.km`, bake loaded CELL references as reusable scenes under `Kagrenac.km/scenes/`, bake exterior LAND tiles as scenes under `terrain/scenes/`, or clear the runtime bake cache after confirmation. Load-order export, CELL baking, and LAND baking currently support TES3; TES4-family runtime parsing is not ready. These scene bakes preserve the streamed Godot mesh resources, while full gameplay actor rigs and collision remain separate work.

The HUD minimap switches to an orthographic top-down render while inside an interior CELL and returns to the explored exterior cell map outdoors. Touch HUD clock/weather and location panels use compact bounds; location notices remain brief during cell transitions. On touch devices, Pause sits under the clock/weather card, and Inventory, Player, and Spells open from an icon row at the bottom center. Tapping the minimap opens the exterior map.

The launcher switches to a single-panel layout on compact viewports. Select **Plugin Details** to inspect the selected file, then use **Back** to return to the launcher.

The in-game HUD is authored in `scenes/hud.tscn`; `HUDWidgets` is the extension point for additional HUD components. Current location, world time/weather, and debug information remain connected to the TES3 runtime.

The outdoor minimap is a north-up grid of loaded TES3 exterior cells with the player's position and heading. The interior minimap is a live orthographic view of the active interior scene; it is not yet a persistent Morrowind-style explored floor map.

Press **M** or tap **Map** outdoors to open the world-map overlay; it pauses gameplay and plots exterior cells present in the selected load order. Tap **Return to Game**, press **Escape**, or press **M** again to close it. This is a coarse cell atlas, not a textured map, and it does not provide fast travel.

In the Game tab, select `Morrowind.esm` or `Oblivion.esm` directly. Godowind checks the TES3/TES4 master header and derives the Data Files directory from the selected file; startup discovery applies the same check. On Android, the app needs shared storage access because the runtime reads sibling plugins, archives, and assets through filesystem paths. If Android does not open the access prompt, enable **Settings → Apps → Godowind → Special app access → All files access**, return to the app, and select the master file from shared storage. SAF `content://` grants are not supported by this path-based runtime yet.

On touch devices, tap **Debug** to toggle diagnostics. The overlay reports loaded mesh nodes, visible meshes, NIF surfaces, unresolved meshes, renderer, FPS, ambient lighting, and cell asset diagnostics. This is useful for distinguishing a lighting issue from missing or invisible scene geometry on Android.

The crosshair popup keeps normal play information to item name, weight, value, and action. Items owned by someone other than the player are shown in red. Debug View adds the object ID, owner, source plugin, and attached script. Item ITEX icons are resolved through Sunder from loose files or mounted BSAs. The Inventory screen is organized into icon, item, weight, value, and count columns; the runtime does not yet expose a player inventory or spell collection, so those lists remain empty until that data path is implemented. Player stats currently come from the local player profile. A rendered player/equipment and selected-item 3D preview remains future work because equipped models are not exposed to these screens yet.

Desktop supports keyboard and mouse. Touch devices use the floating movement stick, swipe look, and icon controls. Gamepads use the left stick or D-pad to move, right stick to look, A to use, B to jump, X for Player, Y for Inventory, Back for Map, right-stick click for Debug, and Start to pause. Godot's focused menu controls support controller navigation.

Android fetches the pinned `nif.xml` schema during startup and stores the
checksum-verified file in `user://nif.xml`. A valid cached copy supports offline
startup; first-time use needs internet before starting a world so Sunder can
parse meshes.

Godowind streams Morrowind CELL/LAND/LTEX content from the selected load order, resolves model and audio assets through Sunder, and uses Keening's layered TES3 records for CELL lighting, doors, lights, GMST settings, and region metadata. F3 toggles hidden marker meshes. The runtime includes TES3-style first-person controls, exterior day/night lighting, CELL water planes, and spatial sound emitters. The Editor terrain dock and game runtime share the same Godowind extension. TES4/Fallout runtime loading and full weather simulation remain future work.

Godowind's shader resources live in `shaders/` and are staged into `_godot` with the editor project. The water shader uses a small procedural ripple calculation with no refraction or screen-texture sampling. The terrain blend shader preserves the existing four-layer LTEX blend and provides optional slope/height masks for grass tint and snow; it does not create grass geometry. Rain and snow particles use a small unlit shader. Saturation, brightness, and posterized cel shading are optional gameplay screen effects and remain disabled at their neutral defaults; the screen pass is hidden when no adjustment is active.

The launcher shows `splash.png` behind the Game & Load Order and Plugin Information panels. The load-order tree uses separate master/plugin icons and keeps the source filename as the load key. It displays a HEDR name/ID when a format provides one, then falls back to the filename; current TES3 HEDR fields have no dedicated title or plugin ID. The scrollable information panel shows file size, file kind, all parsed HEDR fields, description, and required masters. Labels have minimum heights to prevent clipped text. Keening uses `Morrowind.ini` to order selected plugins and loads required masters ahead of their dependents.

In the Godot Editor, the Godowind plugin keeps game/install selection and plugin load order in a scrollable `Game & Load Order` tab. The dock can be resized with the editor; its status panel stays visible while tabs scroll. The `Terrain` tab previews a Morrowind exterior grid region or saves the current LAND `ArrayMesh` resources and a reusable `terrain_region.tscn` under `res://data_files/tes3/Kagrenac.km/terrain/`. EditorPlugin media and Keening load-order bakes use `res://data_files/<game_id>/`, with BSA entries grouped under the archive filename, plugin data under the plugin filename, and loose files grouped by category. Runtime BIK conversions and runtime cell-scene bakes use per-game `user://data_files/`. Baking refuses to overwrite existing outputs. Real-game texture and collision parity still needs visual verification.

The `Media` tab can copy selected loose `Music`, `Sound`, `Video`, `Textures`, `Icons`, `Splash`, `BookArt`, and `Meshes` folders or matching entries from one discovered BSA to `res://`, preserving relative paths and leaving existing destination files untouched. WAV and MP3 audio are copied byte-for-byte and loaded directly from loose files or BSA streams by Godowind; audio does not need conversion. Optional DDS-to-PNG and BIK video conversion use Sunder. Desktop FFmpeg and the custom Android FFmpeg build can produce OGV for Godot's Theora player. Android conversion is packaged in the APK, but playback still needs on-device verification.

The opening sequence attempts the Bethesda logo video, then starts `Music/Special/Morrowind Title.mp3`. The main menu buttons appear directly over the game art or video. `mw_logo.bik` transitions into looping `mw_menu.bik`. New Game plays `mw_intro.bik`, and Credits plays `mw_credits.bik`. BIK conversion to OGV is configured for Android; actual video decode/render behavior on an Android device has not yet been verified.

Options opens a scrollable panel from the launcher, main menu, or pause menu. It exposes exterior cell load radius without manual cell coordinates. Radius 0 loads only the current exterior cell; larger values load a square region around the player, up to the runtime limit of 8. Shader controls preview saturation, brightness, cel shading, and enhanced water/sky materials immediately; Back discards unsaved visual previews and Save Settings persists them. Master volume, resolution, fullscreen, and render distance are saved in `user://godowind.cfg`. Display-mode changes are skipped in headless runs.

The optional canvas screen pass adjusts final rendered color and quantizes luminance into saturated toon bands with lifted cool shadows and softened navy outlines, aiming for a bright cel-animated look. Enhanced water and the procedural `bethesda_sky.gdshader` can be toggled live; disabling them restores the environment's fallback sky and each water surface's original material. The sky shader has separate Morrowind and Oblivion color profiles, time-of-day sun/moon lighting, weather-driven cloud cover, and night stars. These are procedural starting points: source-game sky textures, weather-specific art, and visual matching still need review with real installations and in-editor captures.

The crosshair keeps its center marker visible while walking, and shows an
information panel only when aimed at an item, container, actor, creature, door,
or activator. The panel sizes to the viewport and current content, moving above
the crosshair when there is not enough room below it.

Gameplay pause controls are implemented in `scripts/pause_menu.gd`: Escape or controller Start opens a compact grouped menu. Debug Options can toggle marker visibility, FreeCam, and the HUD, or show runtime status and the latest error. FreeCam detaches the view camera and returns it to the player when toggled off; exterior streaming follows its position while active. Options remain active over the paused world and preview shader changes immediately. Save Game and Load Game currently explain that save writing/restoration is not implemented. Door sounds play only when a non-transitioning door successfully starts its local open/close animation.

The menu uses MysticCards for headings and controls and DejaVu LGC Sans Mono for plugin filenames and metadata. The font files and matching licenses are in `fonts/`. The OpenMW font bundle also includes DemonicLetters and its license. [OpenMW font sources and licensing](https://github.com/OpenMW/openmw#font-licenses)

Interior door activators without a cell destination animate between open and closed states and retain their state across a cell reload. Doors that transition between cells activate immediately and do not play the local animation or persist an open/closed state. The distinction is shared by door sound routing.
