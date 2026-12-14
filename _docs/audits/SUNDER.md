# Sunder audit and TODO

Sunder owns archive/loose-file access, asset provenance, bounded asset decoding,
and portable conversion. It must not interpret ESM/ESP gameplay records or
create Godot objects. It should return data and diagnostics that Wraithguard and
other consumers can use without duplicating format parsers.

## Current baseline

- [x] TES3 and selected TES4-era BSA indexing/extraction paths exist.
- [x] Loose-file and archive resolution tracks source provenance.
- [x] NIF reader/document/scene layers and glTF output cover selected layouts.
- [x] KF conversion paths, DDS/TGA image decoding, and optional BIK-to-OGV
  conversion exist.
- [x] Synthetic tests cover selected BSA, NIF schema, KF, and media paths.

These are format-specific foundations. They do not establish complete BSA,
NIF, KF, image, audio, or video compatibility for any whole game release.

## Priority 0 — Archive detection, correctness, and safety

- [ ] Separate archive-family detection from game identity. Current `BSA\0`
  detection labels the archive TES4; it does not distinguish Oblivion, FO3, or
  FNV. Use version, flags, game context, and known structural differences where
  required, and report ambiguity rather than guessing.
- [x] Validate TES3 and later BSA signatures in the bounded version probe.
  Share the supported later-version check with the archive parser. See
  `sunder_format_detection` for truncated, invalid, and unsupported headers.
- [ ] Test TES3, Oblivion, FO3, and FNV archive variants independently, including
  folder/file tables, default compression, per-file compression, embedded names,
  alignment, and version-specific flags.
- [ ] Fix and test zero-file/zero-folder archive behavior, duplicate names,
  case collisions, empty entries, invalid offsets, integer overflow, and very
  large declared counts.
- [ ] Validate compressed payload boundaries and decompressed-size limits before
  allocating. Return explicit error codes/messages for malformed and unsupported
  compression.
- [ ] Implement safe extraction that rejects absolute paths, drive prefixes,
  traversal, and symlink escapes; emit a manifest with archive, entry, output,
  and hash provenance.
- [ ] Specify resolver precedence for loose files, plugin/master archives, and
  fallback archives in one documented policy shared by runtime, Vivec, and
  baking. Test that all consumers choose the same source for conflicts.
- [ ] Define archive/cache ownership and thread-safety. Add concurrent read,
  archive replacement, cancellation, and stale-cache tests.
- [ ] Include source hashes or stable archive-entry identities in provenance so
  later reports can distinguish same-path assets from different sources.

## Priority 0 — NIF/KF decoding and portable scenes

- [ ] Publish a matrix of supported NIF versions, block types, fields, and
  conversion outputs. A recognized version must not imply full block support.
- [ ] Keep every block read bounded and preserve unsupported blocks/references
  sufficiently to continue safely or report why conversion stopped.
- [ ] Complete Morrowind NIF requirements first: transforms, geometry, normals,
  UVs, vertex colors, material properties, texture paths, alpha, skinning,
  collision, controllers, and animation dependencies.
- [ ] Add golden tests for mesh topology, transforms, winding, normals, UVs,
  material/alpha flags, node hierarchy, and collision extraction.
- [ ] Investigate hanging foliage orientation, missing/alternate meshes, and
  static model transform parity against small known NIF fixtures.
- [ ] Validate later Oblivion/FO3/FNV NIF variants independently. Add game/version
  policy only where the binary layout or semantics differ; do not duplicate the
  common reader.
- [ ] Complete KF interpolation, time/key formats, target naming, and NIF/KF
  binding cases. Preserve unmatched channels with diagnostics.
- [ ] Define the stable engine-neutral scene/material/animation contract and
  keep Sunder's existing `sunder::scene::Scene` as the reusable decoded scene.
  Do not add a second mesh or scene graph for Wraithguard.
- [ ] Complete glTF output for materials, textures, coordinate transforms,
  skinning, animation, collision policy, and embedded/external asset selection.
  Validate output with an independent glTF reader.
- [ ] Track NifTools-derived schema/generated-code provenance and resolve
  licensing/redistribution before shipping generated data.

## Priority 1 — Images, audio, and video

- [ ] Inventory actual TES3, TES4, FO3, and FNV image formats and variants,
  including DDS compression, palettes, alpha, color space, mipmaps, and normal
  maps. Add independently authored fixtures.
- [ ] Define deterministic image output options for PNG/JPEG, including alpha
  loss, quality, metadata, color space, and naming.
- [ ] Decide whether reusable sound decoding belongs in Sunder. Keep playback,
  spatialization, and record-to-audio selection in Wraithguard/adapters.
- [ ] Document audio source coverage (WAV/MP3 and any later-game formats) and
  provide metadata-only resolution without needlessly decoding during browsing.
- [ ] Test supported BIK variants against known inputs, FFmpeg builds, output
  duration/frame/audio properties, and failure reporting. Do not equate an
  FFmpeg binary being present with all BIK codecs working.
- [ ] Keep BIK source streaming available where consumers can play it; provide
  optional OGV/MP4 conversion only when the target requires it.
- [ ] Gate MP4 by explicit encoder configuration, patent/licensing review, and
  platform support; verify Android and desktop outputs independently.
- [x] Keep optional media backends isolated by platform and library target. Do
  not leak desktop/Android FFmpeg libraries into unrelated targets.

## Priority 1 — TES4, FO3, and FNV asset expansions

- [ ] Add game-aware archive resolver profiles for Oblivion, FO3, and FNV while
  keeping path normalization and common archive structures shared.
- [ ] Verify each game's archive compression/flags and path precedence against
  small archive fixtures and real-install inventories.
- [ ] Build game/version-specific NIF and KF fixture sets from assets that may
  legally be used in tests; never add proprietary game assets to the repository.
- [ ] Add later-game texture and audio variants based on observed file headers,
  not extensions alone.
- [ ] Keep `.bik`, `.nif`, `.kf`, texture, and audio dispatch based on bounded
  header/signature probing plus explicit game context where signatures overlap.
- [ ] Return structured `UnsupportedFormat`, `DecodeFailed`, and `MissingData`
  diagnostics with path, version, source archive, and byte/block context.

## Priority 2 — Performance, APIs, and platform constraints

- [ ] Avoid repeated archive indexing and asset reads across Vivec, Wraithguard,
  and Godowind. Expose cache hit/miss and byte/decode metrics behind stable APIs.
- [ ] Make `AssetResolver` precedence, mutation, lifetime, and concurrent-read
  rules explicit. Test cached archive invalidation and loose-file changes.
- [ ] Prefer bounded stream APIs for large assets; avoid unconditional full-file
  copies where formats can be safely read incrementally.
- [ ] Audit filesystem, zlib, FFmpeg, TinyGLTF, stb, and threading dependencies
  per target. Keep optional dependencies out of portable Sunder core.
- [ ] Add desktop, Android, WebAssembly, and console-toolchain support claims
  only after separate compile/link/runtime evidence. Do not claim console
  compatibility from desktop compilation.
- [ ] Document conversion ownership, temporary-file cleanup, overwrite policy,
  deterministic paths, and cancellation behavior.

## Verification gates

- [ ] Run format-specific malformed-input and fuzz tests for every parser.
- [ ] Verify archive entry extraction against independently computed hashes.
- [ ] Validate glTF and image outputs with independent consumers and deterministic
  golden fixtures.
- [ ] Run each optional media backend separately and report exact dependency and
  codec configuration.
- [ ] Ensure Sunder public headers do not depend on Keening, Wraithguard, Godot,
  UI, or runtime scene-tree types.
