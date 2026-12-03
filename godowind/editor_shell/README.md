# Godowind drop folder

This tree is what `godot-desktop` stages into `./_godot`.

Open `_godot` in Godot 4.3 or later, or copy `addons/godowind` plus `scenes/` and `scripts/` into an existing Godowind project. Enable the addon, press F5, choose the Morrowind folder, and use Show terrain.

Godowind streams Morrowind CELL/LAND/LTEX content from the selected load order, resolves model and audio assets through Sunder, and uses Keening's layered TES3 records for CELL lighting, doors, lights, GMST settings, and region metadata. F3 toggles hidden marker meshes. The runtime includes TES3-style first-person controls, exterior day/night lighting, CELL water planes, and spatial sound emitters. The Editor terrain dock and game runtime share the same Godowind extension. TES4/Fallout runtime loading and full weather simulation remain future work.

The selected installation's `Morrowind.ini` is parsed by Keening. Godowind exposes a Godot-safe snapshot through `GodowindRuntime.read_morrowind_ini()` and the serializable `TES3MorrowindIni` resource; values remain strings for target-specific interpretation. The start screen reports the number of configured `Game Files` entries, and the runtime load-order resolver continues to use Keening's parsed order.

The plugin list reads headers without loading plugin records. Selecting an entry displays its HEDR version, record count, author, description, and masters, including a readable error if Keening cannot parse that plugin header.

The opening sequence uses the Bethesda logo video, then starts `Music/Special/Morrowind Title.mp3` while the title menu appears. `mw_logo.bik` transitions into looping `mw_menu.bik`; New Game plays `mw_intro.bik`, and Credits plays `mw_credits.bik`. These BIK assets are converted by Sunder and cached as OGV for Godot playback. Load remains a placeholder; Options is functional.

The title-menu Options panel exposes master volume, window resolution, fullscreen, and camera render distance. Save persists these values in the shared `user://godowind.cfg` used by the game shell and editor dock. Render distance is bounded to 500–20,000 metres; display-mode application is skipped by headless runs.

Interior teleport doors retain their source cell, destination, and visual mesh association. Use swings the selected door open before transition, then the nearest reciprocal door swings closed after the destination cell loads.
