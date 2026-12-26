# Morrowind installation settings initialization

Proposed feature branch: `feature/settings-init` from the latest accepted
development branch. This milestone separates read-only installation data,
game-provided defaults/state, and Kagrenac user preferences. It does not write
to the installed `Morrowind.ini`.

Keep parsing in Keening, effective portable settings in Wraithguard, and
settings controls/persistence UI in Godowind. Any Godot-specific value
conversion belongs at the adapter/extension boundary described by the planned
[`dev-v0.1.5` architecture](../ARCHITECTURE.md).

## Data ownership

| Source | Owner | Lifetime and use |
|---|---|---|
| `Morrowind.ini` | Keening parses the source as read-only; Wraithguard consumes a portable typed snapshot | Installation-specific defaults and configuration. Exclude `[Game Files]`; plugin selection and ordering are resolved by Kagrenac. |
| TES3 `GMST` records | Keening parses records; Wraithguard resolves the effective values in plugin order | Game-defined defaults and rules. Do not turn simulation values into UI preferences merely because they are configurable data. |
| TES3 `GLOB` records | Keening parses records; Wraithguard/runtime owns the effective values | Dynamic game state, such as time and other globals. Keep these distinct from static defaults and user preferences. |
| Kagrenac Settings/Options | Godowind UI plus a separate user-writable settings file | User-selected display, audio, controls, accessibility, and supported streaming preferences. Persist independently of the game installation. |
| Plugin load order | Keening/Wraithguard load-order services, selected plugins, dependency metadata, and game rules | Ignore `Morrowind.ini` `[Game Files]` as an ordering authority. Preserve required master relationships and the fixed `Morrowind.esm`, `Tribunal.esm`, `Bloodmoon.esm` order. |

## Implementation checklist

- [x] Add a Godowind TES3 typed view over Keening's generic INI snapshot for global weather timing, per-weather profiles, cloud texture/speed/coverage, and Masser/Secunda settings. Preserve the raw parsed INI (excluding `[Game Files]`) in versioned JSON metadata when runtime or editor baking is requested. Godot 4.3 synthetic smoke test passes; the settings are not yet a Wraithguard-owned portable snapshot or source-fingerprint cache.
- [x] Feed supported INI weather values into the TES3 sky controller: sunrise/sunset color transitions, weather profile colors, cloud paths and controls, and approximate moon size/visibility/orbit inputs. The moon directions are explicitly approximate; this does not establish visual parity with Morrowind.
- [ ] Audit and consume all remaining sky/weather keys, including star fades, transition behavior, rain parameters, sound settings, and exact moon positioning. Verify against a running game and actual Morrowind assets.
- [ ] Inventory every `Morrowind.ini` section and key encountered in real installations. Classify each as immutable installation input, user-adjustable preference, plugin/load-order data, obsolete/unknown, or a value that must be combined with a TES3 `GMST`/`GLOB`. Do not assume a field is invariant until this audit supports it.
- [ ] Keep Keening's parser lossless and engine-neutral. Add a typed, versioned extraction API for the settings snapshot without changing or saving the source INI.
- [ ] Define a portable Wraithguard installation-settings snapshot and serialization format. Do not put Godot types, `user://` strings, or UI controls in Wraithguard core.
- [ ] Store the first parsed snapshot in a platform-provided cache location, scoped to the installation identity and source fingerprint. Reuse it on later launches; refresh atomically if the INI fingerprint or snapshot schema changes. Report parse/cache failures and fall back to a fresh read where possible.
- [ ] Keep plugin selection and order out of this snapshot. Remove `[Game Files]` ordering from launcher display and runtime ordering; use the selected plugins, plugin master dependencies, deterministic tie-breaking, and explicit TES3 rules instead.
- [ ] Add a separate user settings file with defaults, validation, versioning, migration, and save/load behavior. Never route UI edits back into the installed `Morrowind.ini`.
- [ ] Define per-setting precedence rather than a single blanket merge: user preference for presentation controls, TES3 GMST for game defaults/rules, GLOB for mutable simulation state, and installation snapshot only for applicable install configuration.
- [ ] Expose effective settings through Wraithguard portable values to the Godot adapter/runtime. Keep Settings and Options menus as presentation/editing surfaces, not alternate INI parsers.
- [ ] Add deterministic tests for read-only behavior, snapshot serialization, source-change invalidation, load-order exclusion, GMST/GLOB combination, user-setting migration, and precedence. Use synthetic INIs and plugin fixtures.
- [ ] Verify a real installation without changing its `Morrowind.ini`; document fields not yet consumed and settings that intentionally have no UI.

## Acceptance evidence

- The source INI remains byte-identical after launch and after changing/saving every supported option.
- A second launch reuses a valid snapshot; changing the source INI invalidates only the installation snapshot and refreshes it safely.
- Plugin order does not depend on `Morrowind.ini` `[Game Files]` and the three official TES3 plugins remain in the required order when present.
- Effective game values can be traced to their source (INI snapshot, GMST, GLOB, or user preference), with conflicts resolved by documented per-setting rules.
- Portable serialization and resolver tests pass without Godot; Godot Settings/Options persistence passes its applicable smoke checks.

## Known starting point

Keening parses and exposes `Morrowind.ini` sections as strings. Godowind now
builds a typed TES3 weather view and can preserve parsed settings in versioned
JSON during runtime (`user://`) or editor (`res://`) baking. The sky controller
uses a subset of weather, time, cloud, and moon fields. This is still a
Godowind-side adapter/runtime implementation: no Wraithguard-owned portable
installation snapshot or source-fingerprint cache exists. The full INI audit,
INI/GMST/GLOB precedence, and exact visual validation remain open. Keep
`[Game Files]` separate from plugin load-order policy.
