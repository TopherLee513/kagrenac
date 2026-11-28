## Smoke test for GodowindRuntime (attach to any Node in a test scene).
## Set data_files_path in the inspector or edit the constant below.
extends Node

@export var data_files_path: String = ""
@export var cell_id: String = "Imperial Prison Ship"

func _ready() -> void:
	if data_files_path.is_empty():
		push_warning("Godowind smoke: set data_files_path")
		return
	var rt := GodowindRuntime.new()
	add_child(rt)
	rt.set_data_files(data_files_path)
	print("plugins: ", rt.scan_plugins())
	if not rt.load_game():
		push_error(rt.get_last_error())
		return
	print(rt.get_status())
	print("interiors sample: ", rt.list_interior_cells().slice(0, 10))
	var cell := rt.load_cell(cell_id)
	if cell:
		print("Loaded cell node: ", cell.name, " children=", cell.get_child_count())
	else:
		push_error("load_cell failed: ", rt.get_last_error())
