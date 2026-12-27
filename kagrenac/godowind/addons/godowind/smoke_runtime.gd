## Smoke test for GodowindRuntime (attach to any Node in a test scene).
## Set data_files_path in the inspector or edit the constant below.
extends Node

const CellData = preload("res://addons/godowind/tes3/cell_data.gd")

@export var data_files_path: String = ""
@export var cell_id: String = "Imperial Prison Ship"

func _ready() -> void:
	if data_files_path.is_empty():
		push_warning("Godowind smoke: set data_files_path")
		return
	if not ClassDB.can_instantiate("GodowindRuntime"):
		push_error("Godowind smoke: extension unavailable")
		return
	var rt: Node3D = ClassDB.instantiate("GodowindRuntime") as Node3D
	add_child(rt)
	rt.set_data_files(data_files_path)
	print("plugins: ", rt.scan_plugins())
	if not rt.load_game():
		push_error(rt.get_last_error())
		return
	print(rt.get_status())
	print("interiors sample: ", rt.list_interior_cells().slice(0, 10))
	var cell: Node3D = rt.load_cell(cell_id)
	if cell:
		var data = CellData.new()
		data.editor_id = str(cell.get_meta("kagrenac_cell", ""))
		data.interior = bool(cell.get_meta("kagrenac_interior", true))
		data.region_id = str(cell.get_meta("tes3_region", ""))
		data.placed_objects = _placed_refs(cell)
		cell.set_meta("tes3_cell_data", data)
		assert(cell.get_meta("tes3_cell_data").editor_id == cell_id)
		assert(rt.get_gmst_float("fBaseRunMultiplier", -1.0) > 0.0)
		var markers: Array[Node] = []
		_collect_markers(cell, markers)
		for marker in markers:
			assert(marker is MeshInstance3D and (marker as MeshInstance3D).mesh != null,
				"marker objects must resolve to their source marker mesh")
			assert(not (marker as VisualInstance3D).visible, "marker meshes must start hidden")
		rt.set_debug_mode(true)
		assert(rt.get_debug_mode())
		for marker in markers:
			assert((marker as VisualInstance3D).visible)
		rt.set_debug_mode(false)
		assert(not rt.get_debug_mode())
		for marker in markers:
			assert(not (marker as VisualInstance3D).visible)
		assert(rt.play_background_music("Music/Explore/mx_explore_1.mp3"), rt.get_last_error())
		rt.stop_background_music()
		print("Loaded cell node: ", cell.name, " refs=", data.placed_objects.size(), " markers=", markers.size())
		print("Missing mesh references: ", cell.get_meta("kagrenac_missing_assets", PackedStringArray()))
	else:
		push_error("load_cell failed: ", rt.get_last_error())


func _collect_markers(node: Node, output: Array[Node]) -> void:
	if node.has_meta("kagrenac_marker"):
		output.append(node)
	for child in node.get_children():
		_collect_markers(child, output)


func _placed_refs(cell: Node3D) -> Array[Dictionary]:
	var output: Array[Dictionary] = []
	for child in cell.get_children():
		if child.has_meta("object_id"):
			output.append({"object_id": child.get_meta("object_id"), "position": child.position})
	return output
