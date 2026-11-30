# Godowind drop folder

This tree is what `godot-desktop` stages into `./_godot`.

Open `_godot` in Godot 4.3 or later, or copy `addons/godowind` plus `scenes/` and `scripts/` into an existing Godowind project. Enable the addon, press F5, choose the Morrowind folder, and use Show terrain.

The first slice reads LAND and LTEX from Morrowind.esm and Bloodmoon.esm and mounts the matching BSAs for land textures. The menu stays visible. Oblivion can store an install path; its terrain stream is not implemented yet. Sky, weather, and static meshes follow.
