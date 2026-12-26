extends VBoxContainer
class_name KagrenacLauncherBuildMenu

const RuntimeBaker = preload("res://addons/godowind/runtime_baker.gd")
const WeatherINI = preload("res://addons/godowind/tes3/weather_ini.gd")

var _runtime: Node
var _game_id := "tes3"
var _data_files := ""
var _plugins := PackedStringArray()
var _status: Label
var _progress: ProgressBar
var _export_button: Button
var _cells_button: Button
var _terrain_button: Button
var _clear_button: Button
var _clear_confirmation: ConfirmationDialog
var _busy := false


func _ready() -> void:
	add_theme_constant_override("separation", 10)
	var intro := Label.new()
	intro.text = "Build reusable data from the selected game and plugin load order. Files are stored in user://data_files."
	intro.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	add_child(intro)
	_export_button = _add_button("Export Load Order", _export_load_order)
	_cells_button = _add_button("Bake Cells", _bake_cells)
	_terrain_button = _add_button("Bake Terrain", _bake_terrain)
	_clear_button = _add_button("Clear Runtime Bakes…", func() -> void: _clear_confirmation.popup_centered())
	_progress = ProgressBar.new()
	_progress.show_percentage = true
	_progress.visible = false
	add_child(_progress)
	_status = Label.new()
	_status.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_status.text = "Select a game master and plugins to enable build actions."
	add_child(_status)
	_clear_confirmation = ConfirmationDialog.new()
	_clear_confirmation.title = "Clear Runtime Bakes"
	_clear_confirmation.dialog_text = "Delete all cached and baked files under user://data_files/? This cannot be undone."
	_clear_confirmation.confirmed.connect(_clear_runtime_data)
	add_child(_clear_confirmation)
	_refresh_enabled()


func set_runtime(value: Node) -> void:
	_runtime = value
	_refresh_enabled()


func set_build_context(game_id: String, data_files: String, plugins: PackedStringArray) -> void:
	_game_id = game_id.strip_edges().to_lower()
	_data_files = data_files.strip_edges()
	_plugins = plugins.duplicate()
	_refresh_enabled()


func set_selected_plugins(plugins: PackedStringArray) -> void:
	_plugins = plugins.duplicate()
	_refresh_enabled()


func _add_button(label: String, callback: Callable) -> Button:
	var button := Button.new()
	button.text = label
	button.custom_minimum_size.y = 42
	button.pressed.connect(callback)
	add_child(button)
	return button


func _refresh_enabled() -> void:
	if not is_instance_valid(_export_button):
		return
	var ready := is_instance_valid(_runtime) and _game_id == "tes3" and not _data_files.is_empty() and not _plugins.is_empty() and not _busy
	_export_button.disabled = not ready
	_cells_button.disabled = not ready
	_terrain_button.disabled = not ready
	_clear_button.disabled = _busy


func _start_operation() -> bool:
	if _busy:
		return false
	_busy = true
	_refresh_enabled()
	return true


func _finish_operation() -> void:
	_progress.visible = false
	_busy = false
	_refresh_enabled()


func _load_selected_order() -> bool:
	_runtime.set_game_id(_game_id)
	_runtime.set_data_files(_data_files)
	_status.text = "Loading selected plugin load order…"
	await get_tree().process_frame
	if not _runtime.load_terrain_data(_plugins):
		_status.text = str(_runtime.get_last_error())
		return false
	return true


func _export_load_order() -> void:
	if not _start_operation():
		return
	if not await _load_selected_order():
		_finish_operation()
		return
	_status.text = "Writing merged Kagrenac.km…"
	await get_tree().process_frame
	var result := str(_runtime.bake_keening_world_cache())
	var settings_result := _bake_weather_settings()
	if result.is_empty():
		_status.text = str(_runtime.get_last_error())
	else:
		_status.text = "Merged load order exported: %s" % result
		if bool(settings_result.get("ok", false)):
			_status.text += "\nMorrowind.ini world settings: %s" % settings_result.path
		else:
			_status.text += "\nWorld settings were not cached: %s" % settings_result.get("error", "unknown error")
	_finish_operation()


func _bake_cells() -> void:
	if not _start_operation():
		return
	if not await _load_selected_order():
		_finish_operation()
		return
	var settings_result := _bake_weather_settings()
	var cells: PackedStringArray = _runtime.list_interior_cells()
	for exterior in _runtime.list_exterior_cells():
		cells.append(exterior)
	if cells.is_empty():
		_status.text = "The selected load order contains no CELL records."
		_finish_operation()
		return
	_progress.visible = true
	_progress.min_value = 0
	_progress.max_value = cells.size()
	_progress.value = 0
	var saved := 0
	var skipped := 0
	for cell_id in cells:
		_status.text = "Baking CELL %d of %d: %s" % [int(_progress.value) + 1, cells.size(), cell_id]
		var cell := _runtime.load_cell(str(cell_id)) as Node3D
		if cell == null:
			skipped += 1
		else:
			var name := str(cell.get_meta("kagrenac_cell", cell.name))
			if cell.has_meta("kagrenac_grid_x"):
				name += "_%d_%d" % [int(cell.get_meta("kagrenac_grid_x")), int(cell.get_meta("kagrenac_grid_y"))]
			var result: Dictionary = RuntimeBaker.save_scene(cell, _game_id, "Kagrenac.km", name)
			if bool(result.get("ok", false)):
				saved += 1
			else:
				skipped += 1
			cell.queue_free()
		_progress.value += 1
		if int(_progress.value) % 4 == 0:
			await get_tree().process_frame
	_status.text = "Cell bake finished: %d saved, %d skipped. Output: user://data_files/%s/cells/" % [saved, skipped, _game_id]
	if bool(settings_result.get("ok", false)):
		_status.text += "\nMorrowind.ini world settings: %s" % settings_result.path
	else:
		_status.text += "\nWorld settings were not cached: %s" % settings_result.get("error", "unknown error")
	_finish_operation()


func _bake_terrain() -> void:
	if not _start_operation():
		return
	if not await _load_selected_order():
		_finish_operation()
		return
	var settings_result := _bake_weather_settings()
	var cells: PackedStringArray = _runtime.list_exterior_cells()
	if cells.is_empty():
		_status.text = "The selected load order contains no exterior LAND cells."
		_finish_operation()
		return
	_progress.visible = true
	_progress.min_value = 0
	_progress.max_value = cells.size()
	_progress.value = 0
	var saved := 0
	var skipped := 0
	for grid_key in cells:
		var coords := str(grid_key).split("_")
		if coords.size() != 2:
			skipped += 1
			continue
		var tile_root := Node3D.new()
		_runtime.add_child(tile_root)
		var tile := _runtime.load_terrain(int(coords[0]), int(coords[1]), tile_root) as Node3D
		if tile == null:
			skipped += 1
		else:
			var name := "LAND_%s_%s" % [coords[0], coords[1]]
			var result: Dictionary = RuntimeBaker.save_scene(tile, _game_id, "terrain", name)
			if bool(result.get("ok", false)):
				saved += 1
			else:
				skipped += 1
		tile_root.queue_free()
		_progress.value += 1
		if int(_progress.value) % 4 == 0:
			await get_tree().process_frame
	_status.text = "Terrain bake finished: %d tiles saved, %d skipped. Outputs are loadable Godot scenes with LAND meshes under user://data_files/%s/terrain/scenes/." % [saved, skipped, _game_id]
	if bool(settings_result.get("ok", false)):
		_status.text += "\nMorrowind.ini world settings: %s" % settings_result.path
	else:
		_status.text += "\nWorld settings were not cached: %s" % settings_result.get("error", "unknown error")
	_finish_operation()


func _bake_weather_settings() -> Dictionary:
	var settings = WeatherINI.from_snapshot(_runtime.read_morrowind_ini())
	if not settings.available:
		return {"ok": false, "error": settings.error_message}
	return RuntimeBaker.save_weather_settings(settings.portable_dictionary(), _game_id)


func _clear_runtime_data() -> void:
	var root := ProjectSettings.globalize_path("user://data_files")
	if not DirAccess.dir_exists_absolute(root):
		_status.text = "No runtime bake data exists."
		return
	var error := _remove_directory_contents(root)
	_status.text = "Runtime bake data cleared." if error == OK else "Could not clear runtime bake data (error %d)." % error


func _remove_directory_contents(path: String) -> int:
	var dir := DirAccess.open(path)
	if dir == null:
		return DirAccess.get_open_error()
	dir.list_dir_begin()
	var entry := dir.get_next()
	while not entry.is_empty():
		if entry != "." and entry != "..":
			var child := path.path_join(entry)
			var error: int
			if dir.current_is_dir():
				error = _remove_directory_contents(child)
				if error == OK:
					error = DirAccess.remove_absolute(child)
			else:
				error = DirAccess.remove_absolute(child)
			if error != OK:
				dir.list_dir_end()
				return error
		entry = dir.get_next()
	dir.list_dir_end()
	return OK
