# Keening reader / writer boundary

Keening now exposes `keening_reader` and `keening_writer` static libraries, with the historical `keening` target retained as an interface compatibility target.

## Reader

`keening_reader` owns ESM/ESP container decoding and semantic record parsing. TES3 Morrowind and TES4 Oblivion parsing share the format-neutral raw primitives but keep game-specific semantics separate.

TES3 validation against the supplied Morrowind.esm and Bloodmoon.esm confirms every record type encountered is registered and dispatched semantically. Raw record primitives are retained in `WorldData` so semantic parsing is a view of the source, not a lossy replacement for it.

## Writer

`keening_writer` owns KAGR compiled output, world caches, plugin documents, and mutation support. `ESMWriter` provides byte-for-byte TES3 re-emission when the document is unchanged, and `ESMManipulator` now supports basic add/delete/modify/save operations for TES3.

TES4 native writing still requires preservation of GRUP topology; the reader currently flattens that topology into parent context, so the writer deliberately refuses to claim lossless TES4 re-emission rather than emitting a structurally unsafe plugin.

## JSON policy

Plugin record data is not exported to JSON files. `plugin-json` is retired. JSON remains appropriate for settings/configuration and in-memory APIs where a caller explicitly requests a JSON representation.

## NIF/KF schema

`third_party/nif.xml` is runtime schema data. `NifSchema` is a process-wide singleton and is loaded once; subsequent attempts to replace the schema are rejected. `NIFConverter` and direct `nif::Scene` parsing initialize it before parsing. Keyframe block skipping now uses the schema instead of a separate hard-coded skip routine, and every parsed block type is required to exist in the schema.

Sunder retains the semantic decoder needed to turn Bethesda assets into an engine-independent scene, but the schema is the authority for the format's block/type vocabulary and versioned layout.
