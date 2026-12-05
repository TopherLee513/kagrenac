# Save format roadmap

Keening now recognizes TES3 `.ess`, OpenMW `.omwsave`, and Godowind `.kwsave`
families through `SaveGameReader`. This is extension and file metadata probing
only: ESS and OMW save payloads are not yet decoded. Save files must not be
passed to `ESMReader` as if they were plugins.

## Layering model

1. Read a save descriptor and extract its required plugin list with a
   format-specific Keening reader.
2. Start with the user's selected plugin order and append any save-required
   plugins that are missing. Wraithguard provides `append_save_plugins()` for
   this stable, case-insensitive operation.
3. Load and resolve those plugins normally, including their masters.
4. Apply decoded save changes as a separate, highest-priority runtime overlay.
   Save deltas must not be serialized as edits to source plugins.
5. For Godowind saves, write the overlay as versioned `.kwsave` JSON. The first
   version stores plugin requirements, elapsed game time/date/weather, current
   cell/player transform, and stable door open states. Actor state, inventories,
   quests, and cell/reference deltas will extend the versioned schema.

`wraithguard::tes3::SaveOverlay` and its read/write functions establish that
custom format boundary. The Godowind UI/runtime does not yet load or save it.
ESS and OMW readers still need binary/container parsers, metadata fixtures,
compatibility checks, and conversion policy. Keep format-specific decoding in
Keening; keep engine-neutral merge/state policy in Wraithguard; keep Godot file
selection, resource realization, and runtime state application in Godowind.

The original Morrowind launcher can inspect an `.ess` save to restore the
plugins it depends on ([Bethesda Support](https://help.bethesda.net/app/answers/detail/a_id/17001/~/how-can-i-tell-what-plugins-a-saved-game-needs-in-order-to-function-properly%3F)).
OpenMW keeps savegames in its configured savegames directory ([OpenMW paths](https://openmw.readthedocs.io/en/stable/reference/modding/paths.html)).
These save families remain distinct from the plugin load-order files.
