# Wraithguard portable value types

Wraithguard uses a shared value vocabulary for prepared content. Its public header,
`<wraithguard/core/types.hpp>`, contains plain C++ values and typed collection
aliases. It has no Godot headers, engine SDK dependency, or target-engine ABI.

## Current foundation

- `Vector2`, `Vector3`, and `Vector4` store components in source-defined axes
  and units.
- `Quaternion` stores `x, y, z, w` and defaults to identity.
- `EulerAngles` stores radians; source axis order and handedness stay with the
  source-specific interpretation.
- `Transform`/`Transform3` combines translation, quaternion rotation, and
  per-axis scale. It is shared by all game-family interpretations.
- `Transform2` combines 2D translation, radian rotation, and 2D scale.
- `Color` stores RGBA floats; whether values are linear or encoded comes from
  source metadata, not the type.
- `Bounds3` stores minimum and maximum corners in the owning content's space.
- `Array<T>` and `Dictionary<T>` are standard C++ vector/map aliases. The map is
  ordered by key so serialization and conversion output can be deterministic.

These types intentionally do not mimic Godot's dynamic `Variant`, `Array`, or
`Dictionary` ABI. Runtime content should remain typed. If untyped plugin
properties become necessary, add a portable value model only for that concrete
use case, then convert it in the target adapter.

## Existing formats and conversion boundary

Sunder's `sunder::scene::Scene` remains the shared decoded NIF/KF scene and mesh
representation; this work does not introduce a duplicate mesh or scene graph.
Keening retains source-format vectors, records, and plugin semantics. Wraithguard
copies interpreted placement into its own `types::Vector3` and
`types::EulerAngles` so prepared cell content does not expose Keening math types
for these fields. Borrowed record pointers in existing TES3 query results still
require the source `WorldData` to outlive the query result.

Godot conversion remains in `wraithguard_godot`: TES3 Z-up coordinates, TES3
world units, source Euler order, and target scale are converted at that adapter
boundary. The common types do not assume Godot's Y-up space or meter scaling.
Other adapters can convert the same portable values into their own native
representations. TES4, FO3, and FNV-specific Wraithguard records should reuse
these common vector and transform types rather than redeclaring them; their
record layouts, units, and interpretation remain game-specific. Vivec can
serialize these typed values without linking a renderer.

The Godot adapter's `<wraithguard/godot_types.hpp>` converts portable vectors,
quaternions, colors, transforms, and bounds to Godot built-ins and back. It also
provides mapper-based conversions for portable arrays and ordered dictionaries.
Asset construction and TES3 coordinate conversion use this adapter surface
before values enter Godot resources or the `godowind` GDExtension. The
GDExtension continues to expose native Godot built-ins to GDScript; it does not
expose the portable C++ structs as unmarshalable GDExtension argument types.

## Follow-up work

- Move world, cell, placement, lighting, terrain, collision, and audio metadata
  into owning portable descriptions incrementally, preserving Keening and
  Sunder as the format authorities. This is part of the planned
  [`dev-v0.1.5` reconstruction boundary](DEV_V0.1.5.md).
- Replace borrowed record pointers in adapter-facing prepared content with
  owned snapshots or stable IDs plus a resolver, with explicit lifetime rules.
- Add adapter conversion helpers for Proteus or other targets only when those
  adapters exist; keep target-specific behavior out of this header. Godot
  compatibility does not make Wraithguard core depend on Godot.
- Define coordinate and unit policy per game family before normalizing source
  values. Conversion must preserve source data and provenance.
