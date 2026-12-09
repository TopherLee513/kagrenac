# Urgent follow-up from the v0.1.4 audit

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

## Priority 1 — Preserve VHGT trailer bytes through serialization

`LandRecord` now retains three VHGT trailer bytes, but the TES3 LAND JSON
conversion in `keening/src/tes3/record_serializer.cpp` and the `KLND` binary
writer omit them. A parse/serialize round trip therefore loses these bytes.
Decide whether the typed serializers promise lossless LAND preservation; if so,
add trailer fields to JSON and a versioned binary representation, with round-trip
tests. The original ESM record serializer should continue preserving unknown
subrecords byte-for-byte.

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

## Branch and verification state

- The parser optimization and terrain fix are included in `dev-v0.1.4`; the
  TES3 character profile is included in the beta candidate.
- The Debug build and all 21 CTest cases passed on beta commit `509c189`.
  The latest beta commit `5b58d48` adds optional desktop FFmpeg embedding; its
  GitHub build and package workflows are running separately.
- No in-game test with the installed Morrowind masters or Godot terrain renderer
  was performed for this audit. The remaining checks above are still open.
