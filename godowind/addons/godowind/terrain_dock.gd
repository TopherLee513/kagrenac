@tool
extends VBoxContainer

## Editor dock for the same install settings the main scene reads.
## Preview loads LAND and LTEX into the open scene's Terrain node.

const Loader = preload("res://addons/godowind/terrain_loader.gd")
const TerrainBaker = preload("res://addons/godowind/terrain_baker.gd")
const MediaCopier = preload("res://addons/godowind/media_copier.gd")

var _plugin: EditorPlugin
var _game_id := "tes3"
var _settings := {}
var _game_choice: OptionButton
var _path_edit: LineEdit
var _plugin_list: ItemList
var _grid_x: LineEdit
var _grid_y: LineEdit
var _radius: SpinBox
var _status: Label
var _file_dialog: FileDialog
var _output_path: LineEdit
var _media_output_path: LineEdit
var _archive_choice: OptionButton
var _media_categories: Dictionary = {}
var _convert_dds: CheckBox
var _convert_video: CheckBox
var _tabs: TabContainer


func setup(editor_plugin: EditorPlugin) -> void:
	_plugin = editor_plugin
	_settings = Loader.load_settings()
	_game_id = str(_settings.get("game_id", "tes3"))
	_settings["media_output"] = MediaCopier.game_data_root(_game_id)
	_build_ui()
	_apply_settings_to_fields()
	_scan_plugins()
	_scan_archives()


func _build_ui() -> void:
	custom_minimum_size = Vector2(340, 0)
	add_theme_constant_override("separation", 8)

	var title := Label.new()
	title.text = "Godowind"
	title.add_theme_font_size_override("font_size", 18)
	add_child(title)

	_tabs = TabContainer.new()
	_tabs.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_tabs.size_flags_vertical = Control.SIZE_EXPAND_FILL
	add_child(_tabs)
	var game_tab := VBoxContainer.new()
	game_tab.name = "Game & Load Order"
	game_tab.add_theme_constant_override("separation", 8)
	_tabs.add_child(game_tab)
	var scroll := ScrollContainer.new()
	scroll.size_flags_vertical = Control.SIZE_EXPAND_FILL
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	game_tab.add_child(scroll)
	var content := VBoxContainer.new()
	content.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	content.add_theme_constant_override("separation", 8)
	scroll.add_child(content)
	var status_bar := PanelContainer.new()
	add_child(status_bar)
	_status = Label.new()
	_status.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_status.text = "Open scenes/tes3_world.tscn, or press F5."
	status_bar.add_child(_status)

	var hint := Label.new()
	hint.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	hint.text = "Morrowind streams LAND and LTEX behind the menu. Oblivion keeps its install path. Sky, weather, and statics come next. Fallout 3 / New Vegas use game ids fo3 and fnv when that runtime exists."
	content.add_child(hint)

	_game_choice = OptionButton.new()
	_game_choice.add_item("Morrowind", 0)
	_game_choice.set_item_metadata(0, "tes3")
	_game_choice.add_item("Oblivion", 1)
	_game_choice.set_item_metadata(1, "tes4")
	_game_choice.item_selected.connect(_on_game_selected)
	content.add_child(_labeled("Game", _game_choice))

	_path_edit = LineEdit.new()
	_path_edit.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_path_edit.placeholder_text = "Game folder or Data Files"
	var browse := Button.new()
	browse.text = "Browse"
	browse.pressed.connect(_browse)
	var path_row := HBoxContainer.new()
	path_row.add_child(_path_edit)
	path_row.add_child(browse)
	content.add_child(path_row)
	var load_order_heading := Label.new()
	load_order_heading.text = "Load Order"
	load_order_heading.add_theme_font_size_override("font_size", 15)
	content.add_child(load_order_heading)

	var scan := Button.new()
	scan.text = "Scan plugins"
	scan.pressed.connect(_scan_plugins)
	content.add_child(scan)

	_plugin_list = ItemList.new()
	_plugin_list.custom_minimum_size = Vector2(0, 140)
	_plugin_list.select_mode = ItemList.SELECT_MULTI
	_plugin_list.size_flags_vertical = Control.SIZE_EXPAND_FILL
	content.add_child(_plugin_list)
	var bake_load_order := Button.new()
	bake_load_order.text = "Bake selected load order to Kagrenac.km"
	bake_load_order.pressed.connect(_bake_keening_cache)
	content.add_child(bake_load_order)

	var terrain_tab := VBoxContainer.new()
	terrain_tab.name = "Terrain"
	terrain_tab.add_theme_constant_override("separation", 8)
	_tabs.add_child(terrain_tab)
	var terrain_scroll := ScrollContainer.new()
	terrain_scroll.size_flags_vertical = Control.SIZE_EXPAND_FILL
	terrain_scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	terrain_tab.add_child(terrain_scroll)
	var terrain_content := VBoxContainer.new()
	terrain_content.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	terrain_content.add_theme_constant_override("separation", 8)
	terrain_scroll.add_child(terrain_content)
	var terrain_hint := Label.new()
	terrain_hint.text = "Preview streams LAND tiles from the selected load order. Editor baking saves reusable ArrayMesh resources and a PackedScene under res://data_files/<game_id>/Kagrenac.km/terrain/."
	terrain_hint.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	terrain_content.add_child(terrain_hint)

	_grid_x = LineEdit.new()
	_grid_x.custom_minimum_size = Vector2(64, 0)
	_grid_x.placeholder_text = "Grid X"
	_grid_y = LineEdit.new()
	_grid_y.custom_minimum_size = Vector2(64, 0)
	_grid_y.placeholder_text = "Grid Y"
	_radius = SpinBox.new()
	_radius.min_value = 0
	_radius.max_value = 8
	_radius.step = 1
	_radius.tooltip_text = "Number of cells from the center in each direction"
	var grid := HBoxContainer.new()
	grid.add_child(_grid_x)
	grid.add_child(_grid_y)
	grid.add_child(_radius)
	terrain_content.add_child(_labeled("Cell X  Y  radius", grid))

	var show_terrain := Button.new()
	show_terrain.text = "Preview terrain in open scene"
	show_terrain.pressed.connect(_preview)
	terrain_content.add_child(show_terrain)
	_output_path = LineEdit.new()
	_output_path.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_output_path.placeholder_text = "res://data_files/tes3/Kagrenac.km/terrain"
	_output_path.text = TerrainBaker.terrain_bake_dir(_game_id)
	_output_path.editable = false
	var output_row := HBoxContainer.new()
	output_row.add_child(_output_path)
	terrain_content.add_child(_labeled("Load-order cache destination", output_row))
	var bake_button := Button.new()
	bake_button.text = "Bake LAND ArrayMeshes"
	bake_button.pressed.connect(_bake_terrain)
	terrain_content.add_child(bake_button)
	var media_tab := VBoxContainer.new()
	media_tab.name = "Media"
	media_tab.add_theme_constant_override("separation", 8)
	_tabs.add_child(media_tab)
	var media_scroll := ScrollContainer.new()
	media_scroll.size_flags_vertical = Control.SIZE_EXPAND_FILL
	media_scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	media_tab.add_child(media_scroll)
	var media_content := VBoxContainer.new()
	media_content.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	media_content.add_theme_constant_override("separation", 6)
	media_scroll.add_child(media_content)
	var media_hint := Label.new()
	media_hint.text = "Bake converted assets into res://data_files/<game>. Loose folders keep their Data Files paths. BSA entries are grouped by archive name; original archives are copied under archives/."
	media_hint.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	media_content.add_child(media_hint)
	_convert_dds = CheckBox.new()
	_convert_dds.text = "Convert DDS textures to PNG"
	media_content.add_child(_convert_dds)
	_convert_video = CheckBox.new()
	_convert_video.text = "Convert BIK videos to OGV"
	media_content.add_child(_convert_video)
	_archive_choice = OptionButton.new()
	_archive_choice.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	var scan_archives := Button.new()
	scan_archives.text = "Rescan"
	scan_archives.pressed.connect(_scan_archives)
	var archive_row := HBoxContainer.new()
	archive_row.add_child(_archive_choice)
	archive_row.add_child(scan_archives)
	media_content.add_child(_labeled("BSA archive", archive_row))
	for category in ["Music", "Sound", "Video", "Textures", "Icons", "Splash", "BookArt", "Meshes"]:
		var option := CheckBox.new()
		option.text = category
		option.button_pressed = category in ["Music", "Sound"]
		_media_categories[category] = option
		media_content.add_child(option)
	_media_output_path = LineEdit.new()
	_media_output_path.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_media_output_path.placeholder_text = "res://data_files/tes3"
	_media_output_path.text = MediaCopier.game_data_root(_game_id)
	_media_output_path.editable = false
	var media_output_row := HBoxContainer.new()
	media_output_row.add_child(_media_output_path)
	media_content.add_child(_labeled("Editor project data_files output", media_output_row))
	var copy_button := Button.new()
	copy_button.text = "Copy selected loose assets"
	copy_button.pressed.connect(_copy_loose_media)
	media_content.add_child(copy_button)
	var copy_archive_button := Button.new()
	copy_archive_button.text = "Copy selected assets from BSA"
	copy_archive_button.pressed.connect(_copy_bsa_media)
	media_content.add_child(copy_archive_button)

	_file_dialog = FileDialog.new()
	_file_dialog.file_mode = FileDialog.FILE_MODE_OPEN_DIR
	_file_dialog.access = FileDialog.ACCESS_FILESYSTEM
	_file_dialog.use_native_dialog = false
	_file_dialog.title = "Select Data Files folder"
	_file_dialog.dir_selected.connect(_on_dir_selected)
	add_child(_file_dialog)


func _labeled(text: String, control: Control) -> Control:
	var box := VBoxContainer.new()
	var label := Label.new()
	label.text = text
	box.add_child(label)
	box.add_child(control)
	return box


func _apply_settings_to_fields() -> void:
	for i in _game_choice.item_count:
		if str(_game_choice.get_item_metadata(i)) == _game_id:
			_game_choice.select(i)
			break
	_path_edit.text = Loader.install_path_for(_settings)
	_grid_x.text = str(int(_settings.get("grid_x", -2)))
	_grid_y.text = str(int(_settings.get("grid_y", -9)))
	_radius.value = int(_settings.get("radius", 1))


func _capture_path() -> void:
	var key := Loader.install_key(_game_id)
	_settings[key] = _path_edit.text.strip_edges()
	_settings["game_id"] = _game_id
	_settings["grid_x"] = int(_grid_x.text)
	_settings["grid_y"] = int(_grid_y.text)
	_settings["radius"] = int(_radius.value)
	_settings["media_output"] = _media_output_path.text.strip_edges()
	var selected := PackedStringArray()
	for index in _plugin_list.get_selected_items():
		selected.append(_plugin_list.get_item_text(index))
	_settings["plugins"] = selected


func _on_game_selected(index: int) -> void:
	_capture_path()
	_game_id = str(_game_choice.get_item_metadata(index))
	_settings["game_id"] = _game_id
	_settings["media_output"] = MediaCopier.game_data_root(_game_id)
	_media_output_path.text = MediaCopier.game_data_root(_game_id)
	_output_path.text = TerrainBaker.terrain_bake_dir(_game_id)
	_path_edit.text = Loader.install_path_for(_settings)
	_scan_plugins()
	_scan_archives()
	if _game_id != "tes3":
		_status.text = "Oblivion's path is saved. Terrain streaming is still Morrowind LAND and LTEX."


func _browse() -> void:
	_file_dialog.current_path = _path_edit.text
	_file_dialog.popup_centered_ratio(0.7)


func _on_dir_selected(path: String) -> void:
	_path_edit.text = path
	_capture_path()
	Loader.save_settings(_settings)
	_scan_plugins()
	_scan_archives()


func _bake_keening_cache() -> void:
	_capture_path()
	Loader.save_settings(_settings)
	if _game_id != "tes3":
		_status.text = "Keening world-cache baking currently supports Morrowind (tes3)."
		return
	if not ClassDB.class_exists("GodowindRuntime"):
		_status.text = "Godowind GDExtension is not loaded. Build godot-desktop and reopen this project."
		return
	var data_path := Loader.install_path_for(_settings)
	if data_path.is_empty() or data_path.begins_with("${"):
		_status.text = "Set the Morrowind Data Files path before baking the load order."
		return
	var runtime: Node = ClassDB.instantiate("GodowindRuntime")
	runtime.set("game_id", _game_id)
	runtime.call("set_data_files", data_path)
	var plugins: PackedStringArray = _settings.get("plugins", PackedStringArray())
	_status.text = "Parsing the selected load order with Keening..."
	await get_tree().process_frame
	if not bool(runtime.call("load_game", plugins)):
		_status.text = str(runtime.call("get_last_error"))
		runtime.free()
		return
	var output_path := "res://data_files/%s/Kagrenac.km/Kagrenac.km" % _game_id
	var output := str(runtime.call("bake_keening_world_cache", ProjectSettings.globalize_path(output_path)))
	if output.is_empty():
		_status.text = str(runtime.call("get_last_error"))
	else:
		_status.text = "Saved load-order cache: %s" % output_path
	runtime.free()


func _scan_plugins() -> void:
	_plugin_list.clear()
	var path := _path_edit.text.strip_edges()
	if path.begins_with("${") or path.is_empty():
		_status.text = "Choose the Data Files folder for terrain tools."
		return
	if not ClassDB.class_exists("GodowindRuntime"):
		_status.text = "Godowind GDExtension is not loaded. Build godot-desktop and reopen this project."
		return
	var runtime: Node = ClassDB.instantiate("GodowindRuntime")
	runtime.set("game_id", _game_id)
	runtime.call("set_data_files", path)
	var scanned: PackedStringArray = runtime.call("scan_plugins")
	runtime.free()
	var saved: PackedStringArray = _settings.get("plugins", PackedStringArray())
	var preferred := Loader.preferred_plugins(_game_id, scanned)
	var use_saved := not saved.is_empty()
	for plugin in scanned:
		var index := _plugin_list.add_item(plugin)
		if (use_saved and saved.has(plugin)) or (not use_saved and preferred.has(plugin)):
			_plugin_list.select(index, false)
	if scanned.is_empty():
		_status.text = "No plugins found in that folder."
	else:
		_status.text = "Found %d plugin(s)." % scanned.size()


func _scan_archives() -> void:
	if _archive_choice == null:
		return
	_archive_choice.clear()
	var path := Loader.data_files_path(Loader.install_path_for(_settings)).strip_edges()
	if path.is_empty() or path.begins_with("${"):
		return
	var directory := DirAccess.open(path)
	if directory == null:
		return
	var archives := PackedStringArray()
	for filename in directory.get_files():
		if filename.to_lower().ends_with(".bsa"):
			archives.append(filename)
	archives.sort()
	for filename in archives:
		_archive_choice.add_item(filename)


func _preview() -> void:
	_capture_path()
	Loader.save_settings(_settings)
	if _plugin == null:
		_status.text = "Editor plugin is not ready."
		return
	var root := _plugin.get_editor_interface().get_edited_scene_root()
	if root == null:
		_status.text = "Open scenes/tes3_world.tscn, then preview. F5 runs the launcher."
		return
	var terrain := root.get_node_or_null("World/Terrain") as Node3D
	if terrain == null:
		_status.text = "The open scene has no World/Terrain node. Open scenes/tes3_world.tscn."
		return
	if not ClassDB.class_exists("GodowindRuntime"):
		_status.text = "Godowind GDExtension is not loaded."
		return
	var path := Loader.install_path_for(_settings)
	if path.is_empty() or path.begins_with("${"):
		_status.text = "Set the install path first."
		return
	_status.text = "Reading LAND and LTEX. The editor will pause until this finishes."
	await get_tree().process_frame

	var runtime := root.get_node_or_null("GodowindRuntimePreview")
	if runtime == null:
		runtime = ClassDB.instantiate("GodowindRuntime")
		runtime.name = "GodowindRuntimePreview"
		root.add_child(runtime)
	runtime.set("game_id", _game_id)
	runtime.call("set_data_files", path)
	var plugins: PackedStringArray = _settings.get("plugins", PackedStringArray())
	if not runtime.call("load_terrain_data", plugins):
		_status.text = str(runtime.call("get_last_error"))
		return
	var count := int(runtime.call("load_terrain_region", int(_settings["grid_x"]), int(_settings["grid_y"]), int(_settings["radius"]), terrain))
	if count <= 0:
		_status.text = str(runtime.call("get_last_error"))
		return
	var camera := root.get_node_or_null("World/Camera3D") as Camera3D
	if camera != null:
		Loader.frame_camera(camera, terrain)
	_status.text = "Previewed %d terrain tile(s). %s" % [count, str(runtime.call("get_status"))]


func _bake_terrain() -> void:
	_capture_path()
	Loader.save_settings(_settings)
	if _game_id != "tes3":
		_status.text = "Terrain baking currently supports Morrowind LAND records only."
		return
	var destination := TerrainBaker.terrain_bake_dir(_game_id)
	if destination.is_empty():
		_status.text = "Choose one of the supported game profiles before baking terrain."
		return
	if not ClassDB.class_exists("GodowindRuntime"):
		_status.text = "Godowind GDExtension is not loaded. Build godot-desktop and reopen this project."
		return
	var data_path := Loader.install_path_for(_settings)
	if data_path.is_empty() or data_path.begins_with("${"):
		_status.text = "Set the Morrowind Data Files path in Game & Load Order first."
		return
	_status.text = "Loading LAND records and baking the selected region..."
	await get_tree().process_frame
	var runtime: Node = ClassDB.instantiate("GodowindRuntime")
	runtime.set("game_id", _game_id)
	runtime.call("set_data_files", data_path)
	var plugins: PackedStringArray = _settings.get("plugins", PackedStringArray())
	if not runtime.call("load_terrain_data", plugins):
		_status.text = str(runtime.call("get_last_error"))
		runtime.free()
		return
	var staging := Node3D.new()
	var count := int(runtime.call("load_terrain_region", int(_settings["grid_x"]), int(_settings["grid_y"]), int(_settings["radius"]), staging))
	if count <= 0:
		_status.text = str(runtime.call("get_last_error"))
		runtime.call("unload_terrain")
		await get_tree().process_frame
		staging.free()
		runtime.free()
		return
	var result: Dictionary = TerrainBaker.bake_array_meshes(staging, destination)
	runtime.call("unload_terrain")
	await get_tree().process_frame
	staging.free()
	runtime.free()
	if not bool(result.get("ok", false)):
		_status.text = str(result.get("error", "Terrain bake failed."))
		return
	_status.text = "Saved %d ArrayMesh tile(s); skipped %d non-LAND tile(s) to %s." % [
		int(result.get("saved", 0)), int(result.get("skipped", 0)), destination]


func _copy_loose_media() -> void:
	_capture_path()
	Loader.save_settings(_settings)
	var destination := MediaCopier.game_data_root(_game_id)
	if destination.is_empty():
		_status.text = "Choose a supported game before copying media."
		return
	var categories := PackedStringArray()
	for category in _media_categories:
		if (_media_categories[category] as CheckBox).button_pressed:
			categories.append(category)
	if categories.is_empty():
		_status.text = "Select at least one loose media category."
		return
	var runtime: Node
	if _convert_dds.button_pressed or _convert_video.button_pressed:
		if not ClassDB.class_exists("GodowindRuntime"):
			_status.text = "Godowind GDExtension is required for media conversion."
			return
		runtime = ClassDB.instantiate("GodowindRuntime")
	var result: Dictionary = MediaCopier.copy_categories(
		Loader.data_files_path(Loader.install_path_for(_settings)), destination, categories,
		runtime, _convert_dds.button_pressed, _convert_video.button_pressed, _game_id)
	if runtime != null:
		runtime.free()
	var errors: PackedStringArray = result.get("errors", PackedStringArray())
	if not bool(result.get("ok", false)):
		_status.text = str(errors[0]) if not errors.is_empty() else str(result.get("error", "No loose assets were copied."))
		return
	_status.text = "Copied %d file(s), skipped %d existing file(s), %d issue(s)." % [
		int(result.get("copied", 0)), int(result.get("skipped", 0)), errors.size()]


func _copy_bsa_media() -> void:
	_capture_path()
	Loader.save_settings(_settings)
	if _archive_choice.item_count == 0 or _archive_choice.selected < 0:
		_status.text = "No BSA archive is selected. Rescan the configured Data Files folder."
		return
	var destination := MediaCopier.game_data_root(_game_id)
	if destination.is_empty():
		_status.text = "Choose a supported game before copying media."
		return
	var categories := PackedStringArray()
	for category in _media_categories:
		if (_media_categories[category] as CheckBox).button_pressed:
			categories.append(category)
	if categories.is_empty():
		_status.text = "Select at least one media category."
		return
	var data_path := Loader.data_files_path(Loader.install_path_for(_settings))
	var archive_path := data_path.path_join(_archive_choice.get_item_text(_archive_choice.selected))
	if not ClassDB.class_exists("GodowindRuntime"):
		_status.text = "Godowind GDExtension is not loaded."
		return
	var runtime: Node = ClassDB.instantiate("GodowindRuntime")
	if not runtime.call("open_media_archive", archive_path):
		_status.text = str(runtime.call("get_last_error"))
		runtime.free()
		return
	var result: Dictionary = MediaCopier.copy_archive(
		runtime, destination, categories, _convert_dds.button_pressed, _convert_video.button_pressed,
		_archive_choice.get_item_text(_archive_choice.selected), archive_path, _game_id)
	runtime.free()
	var errors: PackedStringArray = result.get("errors", PackedStringArray())
	if not bool(result.get("ok", false)):
		_status.text = str(errors[0]) if not errors.is_empty() else "No matching files were copied from the selected archive."
		return
	_status.text = "Copied %d BSA file(s), skipped %d existing file(s), %d issue(s)." % [
		int(result.get("copied", 0)), int(result.get("skipped", 0)), errors.size()]
