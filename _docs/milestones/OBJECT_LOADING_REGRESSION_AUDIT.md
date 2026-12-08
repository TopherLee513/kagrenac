# Object-loading regression audit

## Baseline availability

This checkout has no `dev-v0.0.1` branch or tag. The oldest local tag is
`v0.1.1`. Commit `556b3ad` is an available earlier prototype whose summary says
the prison ship loads, but it is not a reproducible `dev-v0.0.1` release
baseline. The comparison below therefore identifies likely regressions from
history; it does not claim an exact release-to-release bisect.

## Collision-shape rendering candidate

Commit `866475d` taught Sunder to synthesize geometry for NIF `Bounding Box`
nodes and mark it as collision. The Godot asset builder then routes collision
surfaces into collision metadata instead of normal render surfaces. Commit
`40c08db` added F3-controlled `CollisionShape3D.visible` updates. This separates
two drawing paths: the runtime's explicit marker/shape visibility and Godot's
physics debug collision overlay. If the Editor's collision overlay is enabled,
changing a shape node's `visible` property may not be sufficient to hide that
overlay. This is the strongest source-history candidate for the cyan outlines;
confirm it in the Editor with its collision overlay disabled and F3 off/on.

## Exterior ship path

The stream path is `player grid -> load_terrain_region -> load_terrain ->
find_cell(grid) -> load_cell_into -> CELL references -> Wraithguard model lookup
-> Sunder asset lookup/decode -> Godot mesh`. Exterior grids are traversed in a
square around the destination and cells with LAND still call `load_cell_into`
after building terrain. A missing exterior ship can therefore arise if the
door's destination grid is wrong, `find_cell` cannot match the CELL coordinates,
the CELL reference has no effective model record, or its NIF fails asset
resolution/decode. The available history and static path review do not yet
identify which of these occurs in the Editor build.

The next diagnostic should log the door destination grid, the loaded terrain
grid keys, the matched CELL reference count, and the `chargen boat` model path
and decode result in the same run. Compare those values against the installed
Morrowind CELL record and verify `x\\Ex_DE_ship.NIF` resolves from the active
loose-file/archive set before changing cell or model semantics.

## Known limit

No visual Godot Editor run or exact `dev-v0.0.1` checkout was available during
this audit. Treat the collision finding as a likely cause and the exterior ship
path as an instrument-first investigation, not a confirmed fix.
