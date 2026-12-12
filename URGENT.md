# Historical v0.1.4 terrain and character follow-up

This is a point-in-time audit note, not the current task list. Its code and
branch references describe the v0.1.4 review. Current work and promotion gates
live in [`_docs/milestones/ROADMAP.md`](_docs/milestones/ROADMAP.md),
[`KEENING_AUDIT.md`](KEENING_AUDIT.md), and the linked component milestones.

This is a focused audit of the Keening terrain fix and the rebased TES3
character profile change. The code and history were inspected, but CMake builds,
CTest, and Godot runtime verification were not run.

## Priority 0 — Verify terrain with the project’s own data and runtime

The regression was introduced by `864e490`: VHGT parsing began reading the
65x65 signed deltas one byte late. `2d17007` restores the four-byte offset
followed immediately by the deltas, and `tests/tes3_field_semantics_test.cpp`
checks the decoded samples and reconstructed heights.

Before treating the terrain fix as verified, run the focused Keening test and
load known exterior LAND records through Godowind. Confirm Seyda Neen terrain
shape, cell alignment, collision, and continuity at neighboring cell edges.
The new fixture is synthetic and does not establish behavior on the installed
Morrowind masters or the Godot mesh path.

## Historical finding — VHGT trailer serialization

The original review found the typed JSON and `KLND` binary serializers omitted
the three VHGT trailer bytes. JSON preservation has since been implemented and
is tracked in `KEENING_AUDIT.md`; backwards-compatible preservation in the
internal binary cache remains an open item. The original ESM serializer should
continue preserving unknown subrecords byte-for-byte.

## Priority 1 — Broaden LAND regression coverage

Extend the fixture to cover negative signed deltas, several rows with nonzero
first-column deltas, the shortest accepted VHGT payload, and truncated input.
Assert the exact reconstructed heightmap for those cases. This protects the
format boundary and the accumulation logic independently of the Godot renderer.

## Priority 2 — Complete player profile semantics

`CharacterCatalog::player_profile()` currently resolves the selected race,
class, and birthsign, then copies gender-specific race attributes, race skill
bonuses, and birthsign power/spell IDs. It does not apply class-derived
attribute or specialization effects, resolve birthsign ability records, or
calculate starting health, magicka, and fatigue. Keep those items explicitly
incomplete until their TES3 rules are implemented and covered by fixtures.

## Historical branch and verification record

- The parser optimization and terrain fix were recorded in `dev-v0.1.4`; the
  TES3 character profile was recorded in the then-current beta candidate.
- A Debug build and 21 CTest cases passed on historical beta commit `509c189`.
  Later candidate changes require their own verification.
- No in-game test with the installed Morrowind masters or Godot terrain renderer
  was performed for this audit. The remaining checks above are still open.
