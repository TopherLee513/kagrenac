# TES3 Field-Level Typed Semantics

Keening keeps each plugin's original `ESMRecord` and `SubRecord` payloads as
the lossless source representation. TES3 record structs are decoded views over
those bytes. This lets callers use typed fields without losing unknown data
when records are inspected or re-emitted.

## Corrected layouts

| Record | Typed interpretation |
| --- | --- |
| `CLAS/CLDT` | Two attribute IDs, specialization, five minor/major skill ID pairs, class flags, and autocalculation flags. `playable` is derived from flag bit 0. |
| `RACE/RADT` | Seven skill ID/bonus pairs, eight male/female attribute pairs, male/female heights and weights, and race flags. |
| `WEAP/WPDT` | 16-bit weapon type, signed health, floating-point speed/reach, byte-sized damage bounds, and 32-bit flags. |
| `ARMO/AODT` | 32-bit class/value/health/enchantment/armor fields; repeated `INDX` + `BNAM`/`CNAM` tuples represent gendered body-part models. |
| `CLOT/CTDT` | 32-bit clothing type, float weight, signed 16-bit value/enchantment, and repeated body-part model tuples. |
| `GLOB` | Type from `FNAM`; `FLTV` is decoded as short, long, or float according to that type. |
| `ENCH/ENDT` | Four 32-bit fields; the last field is autocalculation, not a fifth max-charge member. |
| `SCPT/SCHD` | Fixed 32-byte name followed by short/long/float counts, compiled-data size, and local-variable size. SCVR names retain their declared variable type and index. |
| `SOUN/DATA` | Three bytes for volume, minimum range, and maximum range. |
| `LAND/VHGT` | 4-byte height offset, preserved unknown byte, 65×65 signed deltas, and two preserved trailing bytes. |
| `DIAL/INFO` | INFO filters map `ONAM` actor, `RNAM` race, `CNAM` class, `FNAM` faction, `ANAM` cell, and `DNAM` player faction; record flags come from the INFO header. The 12-byte `DATA` payload is retained as type/unknown, disposition, speaker rank, speaker gender, player rank, and reserved byte. |

The old single-body-part armor/clothing members and several earlier field names
remain as compatibility views. New code should use the typed body-part vectors,
class ID arrays, race gender arrays, and exact-width values.

## Verification

`keening_tes3_field_semantics_test` builds a synthetic plugin without game
assets and checks the layouts above, including unknown subrecord retention.
The portable TES3 test label currently passes 7/7 tests:

```sh
cmake --build _build/portable --target keening_tes3_field_semantics_test
ctest --test-dir _build/portable -L tes3 --output-on-failure
```

Installed dialogue masters were separately parsed and JSON-round-tripped:
Morrowind.esm (21,204 INFO), Tribunal.esm (4,500), and Bloodmoon.esm (4,107).
All 29,811 INFO records round-tripped with zero malformed `SCVR`/value pairs.

## Remaining work

This milestone fixes and tests the listed high-impact layouts; it is not a claim
that every field in every TES3 record has been independently validated. Continue
the record-by-record audit against primary format references and real plugin
fixtures. `FACT` `FADT` favored attributes, rank tuples, skill slots and hidden
flag are decoded and covered by a synthetic parse/JSON round-trip fixture;
several legacy actor/AI packed fields, full TES3 semantic JSON round-tripping, and typed coverage for every
registered record still need dedicated fixtures and verification. Lossless raw
records remain available while that work proceeds.
