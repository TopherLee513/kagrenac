# NIF scene, collision, and parser plan

## Current collision gap

The NIF reader already decodes the `NiAVObject.collision_object` block index,
but `sunder::scene::Scene::to_scene` used to discard it. Wraithguard's Godot
adapter therefore only received explicit collision meshes such as a named
Morrowind `RootCollisionNode`; it could not tell that a TES4 render node had
an attached Havok body. The current runtime patch preserves that fact and uses
a bounded mesh-AABB box as a temporary Godot collision proxy when no exact
collision geometry was decoded. This should improve walkable blocking while
the Havok shapes are implemented, but the proxy is approximate and may block
openings or omit hollow spaces. It is not a completion milestone.

## Target portable representation

Sunder should expose an engine-neutral scene document with render geometry and
physics geometry kept separate. A node can refer to a Havok body without
mislabeling its render mesh as collision. Decoded physics shapes should retain
their node transform, source block identity, material/filter data where known,
and a confidence/unsupported diagnostic. The first supported shape set should
be primitive box, sphere, capsule, and cylinder, then convex vertices and
convex/list/transform composites, followed by triangle strips and packed
triangle data. MOPP acceleration payloads can be retained as opaque source data
while their referenced triangle geometry is used for static collision.

Havok is serialized physics data in these files, not a requirement to ship or
run the Havok engine. Decode its NIF block graph into the portable shape
representation, then have each runtime adapter construct native bodies and
shapes. Godowind can use Godot's PhysicsServer backend (including Jolt where
the selected Godot build provides it), while a Proteus adapter could use Bullet
or another SDK-supported backend. This avoids embedding Havok runtime code or
tying Sunder/Wraithguard to one physics library. Keep source shape, transform,
material, collision filter, motion type, and understood constraints in the
portable representation; preserve unknown payloads with diagnostics instead
of guessing.

Backend-neutrality does not imply identical simulation results. Adapters must
document shape support and fallbacks, especially for Havok MOPP/packed mesh
data, constraints, contact behavior, and dynamic bodies. For static world
geometry, decode referenced triangles and build the target engine's static
triangle shape; use convex or primitive shapes for moving actors and items
where required by the backend. Validate Godot/Jolt and console/Bullet paths
independently against the same collision fixtures.

| Consumer | Planned collision output |
| --- | --- |
| Portable JSON | Versioned `physics_shapes` array with kind, local transform, primitive parameters or indexed vertices/triangles, material, and source block IDs |
| glTF | Render geometry remains ordinary glTF; collision uses named collision nodes or a sibling `_col.gltf` plus JSON sidecar for nonstandard physics fields |
| Godot scene/resource | `.tscn` Node3D hierarchy with StaticBody3D/CollisionShape3D, or shared `.tres` Shape3D resources when safe to reuse |
| Other adapters | Same portable shape values; target adapter decides whether a target physics backend can realize them |

The runtime should prefer exact decoded shapes. AABB proxies are a diagnosable
fallback only when a node advertises an attached collision body and decoding
did not yield supported shapes. Never derive player collision from every render
mesh: foliage, particles, editor markers, and decorative clutter need explicit
physics semantics or a deliberate no-collision classification.

## Replace the `nif.xml` runtime dependency

The current reader loads a process-wide XML schema and uses it to parse block
fields. The replacement should be a project-owned, compiled descriptor and
decoder system; it must not copy NifTools' schema, generated declarations,
NifSkope implementation, xEdit implementation, or OpenMW implementation.
External projects may be consulted as format references, with behavior
verified against independently authored layout notes and synthetic fixtures.

1. Split the reader into a bounded binary container layer (header, endian,
   version tuple, type/string tables, block sizes, roots, and raw blocks) and
   independent typed decoders. Unknown blocks stay available as raw spans.
2. Define project-owned `NifFormatProfile` values keyed by file version,
   user version, stream version, and game family. Profile selection is based
   only on the file header.
3. Store field descriptors and decoder functions in small compiled tables.
   Use explicit little-endian reads, validated counts/indices, checked size
   arithmetic, and exact consumed-byte checks. Do not generate these tables
   from `nif.xml`.
4. Keep common scene blocks separate from generation-specific Bethesda
   extensions. TES3 and TES4-family share only verified layouts. Fallout 4/76
   use their own later profile and Havok packfile decoder.
5. Preserve unrecognized version/block payloads and report coverage by block
   type/profile instead of rejecting an otherwise readable file.
6. Add original synthetic fixtures for each field boundary, version gate,
   malformed count/link, transform, collision primitive, and compressed or
   packed payload. Retail installs are local validation inputs only; never
   check proprietary files into Git.
7. Once parity evidence covers the supported profile matrix, remove
   `third_party/nif.xml` and the generated `nif_structs.hpp`, update CMake and
   dependency/provenance docs, and verify that offline CMake builds no longer
   fetch or read the schema.

Suggested build boundaries are `sunder-mesh-core` (bounded reader and
portable scene types), `sunder-nif-tes3`, `sunder-nif-tes4`, and later
`sunder-nif-tes5`; retain the public `libsunder.a` artifact while these
internal targets are introduced. KF shares container and animation primitives
but should not force unrelated image/video code to rebuild.

## Format-family collision sequence

- **TES3:** keep `RootCollisionNode` and bounding-box behavior; add independent
  fixture coverage before replacing current schema-driven parsing.
- **TES4 (Oblivion):** decode `bhkCollisionObject`/`bhkNiCollisionObject`,
  rigid body references, and Oblivion-era box/sphere/capsule/convex/triangle
  shape links. Retain Havok material and filtering where available.
- **FO3/FNV:** share verified TES4 shape decoders, then test their Bethesda
  stream versions and packed triangle layouts separately against retail
  samples. Do not infer compatibility only from Oblivion success.
- **FO4/76:** separate `bhkPhysicsSystem`/`bhkSystem` and newer physics payload
  handling from the earlier per-block `bhkRigidBody` graph. Preserve opaque
  packfile data until a bounded decoder exists; never interpret it as the
  older packed triangle format.

## Verification gates

- [ ] Portable scene keeps the collision-object link distinct from render
  mesh collision classification and round-trips it through JSON.
- [ ] Oblivion Imperial Prison walks surfaces and openings correctly with
  exact shapes, without proxy-only collision.
- [ ] FO3 and FNV interior and exterior fixtures validate their own profile
  and collision layouts.
- [ ] glTF/JSON exports preserve render and collision identity without
  drawing collision in normal view.
- [ ] Godot `.tscn`/`.tres` output instantiates tested Shape3D resources and
  player movement checks hit floors, walls, stairs, doorways, and transitions.
- [ ] An independent-profile build works without `nif.xml` present.

## References

Use the [NIF object reference](https://www.niftools.org/nifxml/niobject_list.html)
to check block names, version distinctions, and relationships only. The
project-owned format notes and fixtures remain the implementation source.
