# Save format roadmap

Keening recognizes TES3 `.ess`, OpenMW `.omwsave`, and Godowind `.kwsave`
families through `SaveGameReader`. Vanilla ESS parsing currently extracts the
TES3 header's ordered MAST list, player name/class/level, containing CELL,
player transform, current actor values, attributes, and available date/time
metadata. OpenMW SAVE metadata is parsed from known subrecords. Neither path
restores the complete save payload: inventory, spells, equipment, and saved
reference/cell deltas remain incomplete. ESS files must not be treated as
ordinary source plugins outside the explicit post-load overlay step.

## Layering model

1. Keening reads the save descriptor and its ordered required-plugin list.
2. The launcher marks matching installed plugins and warns about missing ones.
   For save loading, the installed entries are passed to the runtime in the
   order recorded by the save; the runtime recursively resolves available
   plugin masters before parsing each child.
3. Load the plugin world first, then append the ESS as a highest-priority
   parsed layer, then load the save's containing CELL and place the player at
   the recorded transform. Do not ground-snap a restored save transform.
4. Apply decoded save changes as a separate, highest-priority runtime overlay.
   Save deltas must not be serialized as edits to source plugins.
5. For Godowind saves, write the overlay as versioned `.kwsave` JSON. The first
   version stores plugin requirements, elapsed game time/date/weather, current
   cell/player transform, and stable door open states. Actor state, inventories,
   quests, and cell/reference deltas will extend the versioned schema.

`wraithguard::tes3::SaveOverlay` and its read/write functions establish that
custom format boundary. Its JSON write/read round trip is tested, but the
Godowind UI/runtime does not yet persist it. Keening's ESS reader has synthetic
MAST/metadata coverage and has been checked against local installed saves;
complete record restoration and broader compatibility fixtures remain open.
Keep format-specific decoding in Keening, engine-neutral merge/state policy in
Wraithguard, and Godot file selection/resource realization/runtime application
in Godowind.

The original Morrowind launcher can inspect an `.ess` save to restore the
plugins it depends on ([Bethesda Support](https://help.bethesda.net/app/answers/detail/a_id/17001/~/how-can-i-tell-what-plugins-a-saved-game-needs-in-order-to-function-properly%3F)).
OpenMW keeps savegames in its configured savegames directory ([OpenMW paths](https://openmw.readthedocs.io/en/stable/reference/modding/paths.html)).
These save families remain distinct from the plugin load-order files.
