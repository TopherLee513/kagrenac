@tool
extends VBoxContainer

## Editor dock for the same install settings the main scene reads.
## Preview loads LAND and LTEX into the open scene's Terrain node.

const Loader = preload("res://addons/godowind/terrain_loader.gd")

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
var _tabs: TabContainer


func setup(editor_plugin: EditorPlugin) -> void:
	_plugin = editor_plugin
	_settings = Loader.load_settings()
	_game_id = str(_settings.get("game_id", "tes3"))
	_build_ui()
	_apply_settings_to_fields()
	_scan_plugins()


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
	_status.text = "Open scenes/main.tscn, or press F5."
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

	_grid_x = LineEdit.new()
	_grid_x.custom_minimum_size = Vector2(64, 0)
	_grid_y = LineEdit.new()
	_grid_y.custom_minimum_size = Vector2(64, 0)
	_radius = SpinBox.new()
	_radius.min_value = 0
	_radius.max_value = 8
	_radius.step = 1
	var grid := HBoxContainer.new()
	grid.add_child(_grid_x)
	grid.add_child(_grid_y)
	grid.add_child(_radius)
	content.add_child(_labeled("Cell X  Y  radius", grid))

	var show_terrain := Button.new()
	show_terrain.text = "Preview terrain in open scene"
	show_terrain.pressed.connect(_preview)
	content.add_child(show_terrain)

	_file_dialog = FileDialog.new()
	_file_dialog.file_mode = FileDialog.FILE_MODE_OPEN_DIR
	_file_dialog.access = FileDialog.ACCESS_FILESYSTEM
	_file_dialog.title = "Select game folder or Data Files"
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
	var selected := PackedStringArray()
	for index in _plugin_list.get_selected_items():
		selected.append(_plugin_list.get_item_text(index))
	_settings["plugins"] = selected


func _on_game_selected(index: int) -> void:
	_capture_path()
	_game_id = str(_game_choice.get_item_metadata(index))
	_settings["game_id"] = _game_id
	_path_edit.text = Loader.install_path_for(_settings)
	_scan_plugins()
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


func _scan_plugins() -> void:
	_plugin_list.clear()
	var path := _path_edit.text.strip_edges()
	if path.begins_with("${") or path.is_empty():
		_status.text = "Choose the game folder or its Data Files folder."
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


func _preview() -> void:
	_capture_path()
	Loader.save_settings(_settings)
	if _plugin == null:
		_status.text = "Editor plugin is not ready."
		return
	var root := _plugin.get_editor_interface().get_edited_scene_root()
	if root == null:
		_status.text = "Open scenes/main.tscn, then preview. F5 runs the menu."
		return
	var terrain := root.get_node_or_null("World/Terrain") as Node3D
	if terrain == null:
		_status.text = "The open scene has no World/Terrain node. Open scenes/main.tscn."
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
