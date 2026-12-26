@tool
extends VBoxContainer

const Loader = preload("res://addons/godowind/terrain_loader.gd")
const WeatherINI = preload("res://addons/godowind/tes3/weather_ini.gd")
const RuntimeBaker = preload("res://addons/godowind/runtime_baker.gd")

var game_id := "tes3"
var data_files := ""
var load_order := PackedStringArray()
var _runtime: Node

@onready var cells: ItemList = %CellList
@onready var status: Label = %SceneStatus
@onready var build_button: Button = %BuildCellButton
@onready var bake_game_button: Button = %BakeGameButton

func _enter_tree() -> void:
	add_to_group("godowind_scene_dock")

func _exit_tree() -> void:
	remove_from_group("godowind_scene_dock")
	if is_instance_valid(_runtime):
		_runtime.free()

func refresh_cells(game: String, path: String, plugins: PackedStringArray) -> void:
	game_id = game
	data_files = path
	load_order = plugins
	cells.clear()
	if game_id != "tes3":
		status.text = "CELL scene baking currently supports Morrowind."
		return
	if not ClassDB.class_exists("GodowindRuntime"):
		status.text = "Godowind GDExtension is not loaded."
		return
	status.text = "Parsing selected load order to enumerate CELL records..."
	await get_tree().process_frame
	var runtime: Node = ClassDB.instantiate("GodowindRuntime")
	runtime.set("game_id", game_id)
	runtime.call("set_data_files", Loader.data_files_path(data_files))
	if not bool(runtime.call("load_game", load_order)):
		status.text = str(runtime.call("get_last_error"))
		runtime.free()
		return
	var names: PackedStringArray = runtime.call("list_interior_cells")
	var exterior: PackedStringArray = runtime.call("list_exterior_cells")
	names.append_array(exterior)
	names.sort()
	for cell in names:
		cells.add_item(cell)
	_runtime = runtime
	status.text = "%d CELL record(s). Select one to build its Godot scene." % cells.item_count

func _on_cell_selected(_index: int) -> void:
	build_button.disabled = cells.get_selected_items().is_empty()
	status.text = "Selected CELL: %s" % cells.get_item_text(cells.get_selected_items()[0])

func _on_build_cell_pressed() -> void:
	if cells.get_selected_items().is_empty():
		return
	if not is_instance_valid(_runtime):
		status.text = "Refresh and parse a load order first."
		return
	var cell_id := cells.get_item_text(cells.get_selected_items()[0])
	status.text = "Reconstructing %s through Wraithguard and the Godot adapter..." % cell_id
	await get_tree().process_frame
	var root := _runtime.call("load_cell", cell_id) as Node3D
	if root == null:
		status.text = str(_runtime.call("get_last_error"))
		return
	var directory := "res://data_files/%s/cells" % game_id
	var safe_name := cell_id.to_lower().replace("/", "_").replace("\\", "_").replace(" ", "_").replace(":", "_")
	var output := directory.path_join("%s.tscn" % safe_name)
	var err := DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(directory))
	if err != OK:
		root.free()
		status.text = "Could not create project bake directory (%s)." % error_string(err)
		return
	var packed := PackedScene.new()
	err = packed.pack(root)
	root.free()
	if err == OK:
		err = ResourceSaver.save(packed, output)
	if err != OK:
		status.text = "Could not save %s (%s)." % [output, error_string(err)]
		return
	var settings_result := _save_weather_settings(_runtime, "res://data_files")
	status.text = "Saved CELL scene: %s" % output
	if bool(settings_result.get("ok", false)):
		status.text += "\nMorrowind.ini world settings: %s" % settings_result.path
	else:
		status.text += "\nWorld settings were not baked: %s" % settings_result.get("error", "unknown error")

func _on_bake_game_pressed() -> void:
	if game_id != "tes3":
		status.text = "Full load-order baking currently supports Morrowind."
		return
	if not ClassDB.class_exists("GodowindRuntime"):
		status.text = "Godowind GDExtension is not loaded."
		return
	var runtime: Node = ClassDB.instantiate("GodowindRuntime")
	runtime.set("game_id", game_id)
	runtime.call("set_data_files", Loader.data_files_path(data_files))
	status.text = "Parsing load order and writing Kagrenac.km into the Godot project..."
	await get_tree().process_frame
	if not bool(runtime.call("load_game", load_order)):
		status.text = str(runtime.call("get_last_error"))
		runtime.free()
		return
	var settings_result := _save_weather_settings(runtime, "res://data_files")
	var output := ProjectSettings.globalize_path("res://data_files/%s/Kagrenac.km" % game_id)
	var result := str(runtime.call("bake_keening_world_cache", output))
	if result.is_empty():
		status.text = str(runtime.call("get_last_error"))
		runtime.free()
		return
	var names: PackedStringArray = runtime.call("list_interior_cells")
	names.append_array(runtime.call("list_exterior_cells"))
	var directory := "res://data_files/%s/cells" % game_id
	var err := DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(directory))
	if err != OK:
		status.text = "World cache saved, but could not create the CELL output directory."
		runtime.free()
		return
	var saved := 0
	for index in names.size():
		var cell_id: String = names[index]
		status.text = "Rebuilding CELL %d/%d: %s" % [index + 1, names.size(), cell_id]
		await get_tree().process_frame
		var root := runtime.call("load_cell", cell_id) as Node3D
		if root == null:
			continue
		var safe_name := cell_id.to_lower().replace("/", "_").replace("\\", "_").replace(" ", "_").replace(":", "_")
		var packed := PackedScene.new()
		err = packed.pack(root)
		root.free()
		if err == OK:
			err = ResourceSaver.save(packed, directory.path_join("%s.tscn" % safe_name))
		if err == OK:
			saved += 1
	runtime.free()
	status.text = "Rebuilt %d/%d CELL scenes plus Kagrenac.km under res://data_files/%s/." % [saved, names.size(), game_id]
	if bool(settings_result.get("ok", false)):
		status.text += "\nMorrowind.ini world settings: %s" % settings_result.path
	else:
		status.text += "\nWorld settings were not baked: %s" % settings_result.get("error", "unknown error")


func _save_weather_settings(runtime: Node, output_root: String) -> Dictionary:
	if game_id != "tes3":
		return {"ok": false, "error": "Morrowind.ini applies only to TES3."}
	var settings = WeatherINI.from_snapshot(runtime.call("read_morrowind_ini"))
	if not settings.available:
		return {"ok": false, "error": settings.error_message}
	return RuntimeBaker.save_weather_settings(settings.portable_dictionary(), game_id, output_root)
