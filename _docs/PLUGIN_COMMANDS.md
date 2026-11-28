# Vivec plugin commands (Keening)

## Workspace

```bash
vivec use "/path/to/Morrowind/Data Files"   # set data files
vivec use Morrowind.esm                    # set working_plugin
vivec set-export ./export
```

`info`, `dump`, `validate`, `convert`, `plugin-json`, and `plugin-godot` default to
**working_plugin** when the plugin argument is omitted.

## Load order

`vivec load-order` sorts:

1. Morrowind.esm  
2. Tribunal.esm (if present)  
3. Bloodmoon.esm (if present)  
4. Other ESMs (alpha)  
5. ESPs (alpha)

## Export

```bash
vivec plugin-json              # all types → export/tes3/data_files/Morrowind.esm/json/*.json
vivec plugin-json CELL         # only CELL.json
vivec plugin-json Tribunal.esm LAND

vivec plugin-godot             # one .tres stub per record group
vivec plugin-godot CELL
```

JSON is lossless at the subrecord layer (string or hex prefix).  
`.tres` files are metadata stubs linking to sibling JSON until Wraithguard upgrades them.

## Coverage

`plugin-json` iterates **every** `ESMRecord` from `ESMReader::get_records()` —
no type filter unless you pass TYPE. That is the full-Morrowind dump path for
Keening’s lossless layer.
