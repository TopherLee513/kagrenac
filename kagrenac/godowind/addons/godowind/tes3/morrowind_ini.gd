extends Resource
class_name TES3MorrowindIni

## Serializable Godot-side snapshot of Keening's engine-neutral Morrowind.ini data.
## Values remain strings so callers choose their own platform-specific conversions.

@export var source_path: String = ""
@export var available: bool = false
@export var sections: Dictionary = {}
@export var comments: PackedStringArray = PackedStringArray()
@export var error_message: String = ""


static func from_snapshot(snapshot: Dictionary):
	var ini = load("res://addons/godowind/tes3/morrowind_ini.gd").new()
	ini.source_path = str(snapshot.get("path", ""))
	ini.available = bool(snapshot.get("available", false))
	ini.sections = snapshot.get("sections", {})
	ini.comments = snapshot.get("comments", PackedStringArray())
	ini.error_message = str(snapshot.get("error", ""))
	return ini


func get_value(section: String, key: String, fallback: String = "") -> String:
	var values: Dictionary = sections.get(section, {})
	return str(values.get(key, fallback))


func get_game_file_order() -> PackedStringArray:
	var entries: Array[Dictionary] = []
	var game_files: Dictionary = sections.get("Game Files", {})
	for key in game_files:
		var normalized_key := str(key).to_lower()
		if not normalized_key.begins_with("gamefile"):
			continue
		var suffix := normalized_key.trim_prefix("gamefile")
		if not suffix.is_valid_int():
			continue
		entries.append({"index": int(suffix), "plugin": str(game_files[key])})
	entries.sort_custom(func(a: Dictionary, b: Dictionary) -> bool: return int(a.index) < int(b.index))
	var order := PackedStringArray()
	for entry in entries:
		order.append(str(entry.plugin))
	return order


func get_preload_cell_order() -> PackedStringArray:
	var cells: Array[Dictionary] = []
	var preload_section: Dictionary = sections.get("PreLoad", {})
	for key in preload_section:
		var normalized_key := str(key).strip_edges().to_lower()
		if not normalized_key.begins_with("cell "):
			continue
		var suffix := normalized_key.trim_prefix("cell ").strip_edges()
		if not suffix.is_valid_int():
			continue
		var cell_name := str(preload_section[key]).strip_edges()
		if not cell_name.is_empty():
			cells.append({"index": int(suffix), "cell": cell_name})
	cells.sort_custom(func(a: Dictionary, b: Dictionary) -> bool: return int(a.index) < int(b.index))
	var ordered_cells := PackedStringArray()
	for entry in cells:
		ordered_cells.append(str(entry.cell))
	return ordered_cells


func to_snapshot() -> Dictionary:
	return {
		"path": source_path,
		"available": available,
		"sections": sections.duplicate(true),
		"comments": comments.duplicate(),
		"error": error_message,
	}
