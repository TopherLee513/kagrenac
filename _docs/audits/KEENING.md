# Keening audit and TODO

Keening owns plugin containers, game record interpretation, load-order data,
serialization, and save metadata. It must remain usable without Sunder,
Wraithguard, Godot, or editor code. This checklist reflects the current source
and library documentation; checked items describe current foundations, not full
format compatibility.

## Current baseline

- [x] Shared ESM/ESP container reader supports TES3 and TES4-family records,
  TES4 GRUP ancestry, compressed records, and `XXXX` extended subrecords.
- [x] TES3 has typed record/world data, load-order layering, indexes, JSON and
  internal binary serialization, and a raw-record route for unsupported data.
- [x] TES4 has an Oblivion-oriented typed registry and partial semantic handlers.
- [x] TES4-family game identity can be explicitly supplied for Oblivion, FO3,
  and FNV where file magic alone is ambiguous.
- [x] Synthetic tests cover selected parser and serializer paths. Real TES3 and
  filtered Oblivion scans are documented in [`../milestones/KEENING.md`](../milestones/KEENING.md).

These foundations do **not** mean all TES3 records are fully typed, nor that
Oblivion, FO3, or FNV plugins are fully semantically supported or writable.

- [x] Decode the TES3 LAND VHGT offset, signed grid, and three trailer bytes in the typed reader. See `tes3_field_semantics_test`.

## Priority 0 — TES3 correctness, fidelity, and compatibility

- [ ] Inventory every TES3 record and subrecord against independently authored
  format references. Record field widths, signedness, ordering, optional data,
  repeated subrecords, and version/expansion differences in a coverage table.
- [ ] For every supported typed record, test raw bytes to typed fields and typed
  fields back to bytes. Include malformed, truncated, oversized, duplicate, and
  unknown subrecords.
- [ ] Preserve unknown fields and original ordering wherever a typed edit would
  otherwise discard information; report lossy transforms explicitly.
- [ ] Finish per-record JSON schemas and document compatibility/version rules.
  Round-trip every emitted JSON record through read and write helpers.
- [x] Preserve parsed LAND VHGT trailer bytes in typed JSON. Older JSON without
  the field defaults to zero bytes. See `keening_tes3_field_semantics`.
- [ ] Preserve parsed LAND VHGT trailer bytes in the internal binary cache
  with backwards-compatible reading of earlier cache versions.
- [ ] Verify TES3 terrain parsing with synthetic signed-delta fixtures and real
  base-game/expansion LAND records, including neighboring-cell continuity.
- [ ] Expand plugin layering tests for duplicate IDs, deleted records, override
  order, moved references, missing masters, duplicate masters, and cyclic or
  conflicting dependencies.
- [ ] Validate load-order identity and master compatibility before resolving a
  plugin. Keep record references intact while reporting unresolved targets.
- [ ] Specify a stable public plugin interchange format separately from the
  internal world cache. Version schemas and reject unsupported versions clearly.
- [ ] Define lossless edit operations for record creation, update, deletion,
  flags, subrecords, masters, and record order before exposing a general editor
  API.
- [ ] Add fuzzing and allocation/decompression limits for public binary readers.
- [ ] Make parse diagnostics identify plugin path, record type/FormID or TES3
  reference, subrecord, and byte offset where available.

## Priority 1 — TES4-family separation and expansion

Keep a shared TES4-family **container** layer where formats really match, while
placing game semantics in separately selectable TES4, FO3, and FNV components.
Do not infer those games from the common `TES4` magic alone.

- [ ] Separate common container behavior from Oblivion semantic handlers and
  from FO3/FNV game-specific policy. Keep shared subrecord/compression code in
  one implementation.
- [ ] Add TES4-only, FO3-only, and FNV-only build/test selections. A build that
  selects one game should not pull in unrelated typed handlers.
- [ ] Complete Oblivion record and subrecord semantics in coverage-driven
  increments, beginning with WRLD/CELL/LAND/TXST, placed references, masters,
  and common object records.
- [ ] Resolve FormIDs through ordered master metadata without destroying raw
  values. Preserve both raw IDs and resolved source-plugin identity.
- [ ] Implement override/deletion/reference behavior for TES4-family records,
  including parent/GRUP context and records whose parent labels are FormIDs.
- [ ] Add high-byte FormID remapping and master-table updates for plugin export.
  Test ordinary plugins, masters, and supported light-plugin variants separately
  where the target game uses them.
- [ ] Implement FO3 record differences and plugin behavior in FO3-specific
  tests; do not inherit Oblivion assumptions just because record tags match.
- [ ] Implement FNV record differences and plugin behavior independently of
  both Oblivion and FO3; explicitly test its master/FormID rules.
- [ ] Add TES4-family JSON and versioned binary interchange only after typed
  schemas have stable round-trip fixtures.
- [ ] Design and test GRUP-preserving TES4-family writing before enabling edits;
  the current general writer does not provide that capability.
- [ ] Establish synthetic and filtered real-install corpus gates for each game.
  Publish selected-record limits and resource requirements; do not equate a
  successful header/filtered scan with full plugin support.

## Priority 1 — MWScript, saves, and mod tooling

- [x] Preserve TES3 NPC and creature script attachments and expose effective
  base-object and reference scripts to the Godowind inspector.
- [x] Expose column-aware MWScript tokens for commands and expressions.
- [ ] Complete MWScript lexical and expression grammar, source spans, typed AST,
  diagnostics, and round-trip serialization of source and compiled payloads.
- [ ] Keep script parsing separate from execution. Specify command/event/runtime
  semantics before implementing an interpreter or GDScript translator.
- [ ] Expand `.ess` support from header inspection only after validating record
  and payload behavior against real saves. Treat `.omwsave` as a separate format.
- [ ] Define safe save-delta application over a chosen plugin/load-order state,
  with source provenance, missing-reference diagnostics, and conflict reporting.
- [ ] Keep future SQL-backed storage an optional I/O backend. It must preserve
  plugin/raw record semantics, work with in-memory and filesystem paths, and
  never become a parser or required platform dependency.

## Priority 2 — API, modularity, and maintainability

- [ ] Review compatibility forwarding headers and duplicate public API surfaces;
  document deprecation and removal policy before deleting them.
- [ ] Review the large cross-game `GameContext` interface. Replace string-valued
  game policy with typed capabilities or focused per-game interfaces only where
  call sites show a concrete need.
- [ ] Document borrowed pointer/reference lifetimes for `WorldData`, indexes,
  and plugin-layer views. Prefer stable IDs or explicit snapshot ownership at
  long-lived consumer boundaries.
- [ ] Add thread-safety and mutation rules for readers, parsed worlds, and
  indexes. Do not expose concurrent lookup guarantees without tests.
- [ ] Keep game-specific code and dependencies removable at build time; do not
  add empty future-game libraries or speculative abstractions.
- [ ] Keep public C++ APIs documented with ownership, error, and version
  behavior. Keep diagnostic output structured for CLI, UI, and Wraithguard.

## Verification gates

- [ ] Run the focused parser, malformed-input, serialization, load-order, and
  regression suites for each enabled game target.
- [ ] Run independent TES3 master/expansion and representative plugin checks;
  add small redistributable fixtures only when their licensing permits.
- [ ] Run TES4, FO3, and FNV checks independently. Record exact files, filters,
  test counts, and resource limits.
- [ ] Verify Keening public headers and downstream consumers build without
  Sunder, Wraithguard, or Godot dependencies.
- [ ] Keep compatibility claims in README/checklists aligned with test evidence.
