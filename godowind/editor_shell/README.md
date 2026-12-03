# Godowind drop folder

This tree is what `godot-desktop` stages into `./_godot`.

Open `_godot` in Godot 4.3 or later, or copy `addons/godowind` plus `scenes/` and `scripts/` into an existing Godowind project. Enable the addon, press F5, choose the Morrowind folder, and use Show terrain.

Godowind streams Morrowind CELL/LAND/LTEX content from the selected load order, resolves model and audio assets through Sunder, and uses Keening's layered TES3 records for CELL lighting, doors, lights, GMST settings, and region metadata. F3 toggles hidden marker meshes. The runtime includes TES3-style first-person controls, exterior day/night lighting, CELL water planes, and spatial sound emitters. The Editor terrain dock and game runtime share the same Godowind extension. TES4/Fallout runtime loading and full weather simulation remain future work.
