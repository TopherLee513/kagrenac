# Vivec plugin commands (Keening)

## Workspace

```bash
vivec use "/path/to/Morrowind/Data Files"   # set data files
vivec use Morrowind.esm                    # set working_plugin
vivec set-data-files-output ./data_files
```

`info`, `dump`, `validate`, `convert`, `plugin-json`, and `plugin-godot` default to
**working_plugin** when the plugin argument is omitted. The selected output folder
is the `data_files` root; exports are separated as `<output>/<game_id>/<plugin>`
or `<output>/<game_id>/<bsa_name>`, with loose files grouped beneath the game id.

## Load order

`vivec load-order` sorts:

1. Morrowind.esm  
2. Tribunal.esm (if present)  
3. Bloodmoon.esm (if present)  
4. Other ESMs (alpha)  
5. ESPs (alpha)

## Export

```bash
vivec plugin-json              # supported groups → data_files/tes3/Morrowind.esm/json/
vivec plugin-json CELL         # only CELL.json
vivec plugin-json Tribunal.esm LAND

vivec plugin-godot             # one .tres stub per record group
vivec plugin-godot CELL
```

Dense LAND heightfield data is omitted from JSON exports; semantic world
exports store it in compact per-cell binary files. Small record lists remain
available as JSON. JSON is lossless at the subrecord layer (string or hex prefix).
`.tres` files are metadata stubs linking to sibling JSON until Wraithguard upgrades them.

## Coverage

Raw mode iterates `ESMRecord` values from `ESMReader::get_records()` unless a
type filter is provided. LAND grids are excluded from raw JSON because their
JSON representation is large and redundant with binary world exports.

## Kagrenac Master binary

`export-bin --merged [plugin]` parses the selected TES3 plugin and its declared
master chain in load order, then writes the layered Keening world container
(`KAGR`) as `Kagrenac.km`. Set `--output <file>` to choose another destination.
The container retains source layers and raw records alongside merged semantic
indexes. It is a Kagrenac compiled format, not a Bethesda ESM replacement yet.
Regular `export-bin [plugin]` continues to export one source plugin.
