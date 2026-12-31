extends PanelContainer
class_name LauncherBetaSetup

signal game_changed(game_id: String)
signal install_path_changed(master_path: String)
signal plugins_scanned(files: PackedStringArray)
signal plugin_selection_changed(files: PackedStringArray)
signal launch_pressed
signal save_browser_requested
signal tools_requested

const GAME_IDS := ["tes3", "tes4", "fo3", "fnv"]
const MASTER_NAMES := ["Morrowind.esm", "Oblivion.esm", "Fallout3.esm", "FalloutNV.esm"]

@onready var game_picker: OptionButton = $Margin/Content/GamePicker
@onready var master_path: LineEdit = $Margin/Content/PathRow/MasterPath
@onready var plugin_list: ItemList = $Margin/Content/PluginList
@onready var status: Label = $Margin/Content/Status
@onready var browse_button: Button = $Margin/Content/PathRow/Browse
@onready var scan_button: Button = $Margin/Content/Actions/Scan
@onready var launch_button: Button = $Margin/Content/Actions/Launch
@onready var save_button: Button = $Margin/Content/Actions/Saves
@onready var tools_button: Button = $Margin/Content/Actions/Tools
@onready var file_dialog: FileDialog = get_node("../../MasterDialog") as FileDialog
@onready var plugin_info: LauncherBetaPluginInfo = $Margin/Content/PluginInfo

var _runtime: Node
var _plugin_files := PackedStringArray()
var _headers: Dictionary = {}
var _busy := false
var _master_paths: Dictionary = {}
var _active_game_id := ""


func _ready() -> void:
	game_picker.item_selected.connect(_on_game_selected)
	browse_button.pressed.connect(file_dialog.popup_centered)
	file_dialog.file_selected.connect(_on_master_selected)
	scan_button.pressed.connect(scan_game_files)
	launch_button.pressed.connect(func() -> void: launch_pressed.emit())
	save_button.pressed.connect(func() -> void: save_browser_requested.emit())
	tools_button.pressed.connect(func() -> void: tools_requested.emit())
	plugin_list.multi_selected.connect(_on_plugin_selected)
	plugin_list.item_selected.connect(_on_plugin_focused)
	master_path.text_submitted.connect(_on_path_submitted)
	_load_master_paths()
	var saved_path := str(_master_paths.get(selected_game_id(), ""))
	if not saved_path.is_empty():
		master_path.text = saved_path
	file_dialog.use_native_dialog = OS.get_name() != "Android"
	if OS.get_name() == "Android":
		for control in find_children("*", "Button", true, false):
			var button := control as Button
			button.custom_minimum_size.y = maxf(button.custom_minimum_size.y, 56.0)
			button.add_theme_font_size_override("font_size", 18)
	game_picker.select(0)
	_active_game_id = selected_game_id()
	_update_controls()


func set_runtime(value: Node) -> void:
	_runtime = value
	_update_controls()


func selected_game_id() -> String:
	return GAME_IDS[clampi(game_picker.selected, 0, GAME_IDS.size() - 1)]


func master_path_value() -> String:
	return master_path.text.strip_edges()


func selected_plugins() -> PackedStringArray:
	var selected := PackedStringArray()
	for index in plugin_list.item_count:
		if plugin_list.is_selected(index):
			selected.append(_plugin_files[index])
	return selected


func select_plugins(required_plugins: PackedStringArray) -> PackedStringArray:
	var available: Dictionary = {}
	for index in plugin_list.item_count:
		available[_plugin_files[index].get_file().to_lower()] = index
		plugin_list.deselect(index)
	var missing := PackedStringArray()
	for requested in required_plugins:
		var plugin_name := str(requested).get_file()
		var index := int(available.get(plugin_name.to_lower(), -1))
		if index < 0:
			missing.append(plugin_name)
		else:
			plugin_list.select(index)
	if not missing.is_empty():
		set_status("Save references missing plugins: %s" % ", ".join(missing))
	else:
		set_status("Selected the save's required plugin load order.")
	plugin_selection_changed.emit(selected_plugins())
	return missing


func set_status(message: String) -> void:
	status.text = message


func set_busy(value: bool) -> void:
	_busy = value
	_update_controls()


func scan_game_files() -> void:
	if not is_instance_valid(_runtime):
		set_status("Godowind runtime is unavailable.")
		return
	var path := master_path_value()
	if path.is_empty():
		set_status("Choose the game's .esm file first.")
		return
	var game_id := selected_game_id()
	if not _runtime.has_method("set_game_id") or not _runtime.has_method("set_data_files"):
		set_status("This Godowind runtime does not expose game setup.")
		return
	_runtime.call("set_game_id", game_id)
	_runtime.call("set_data_files", path.get_base_dir())
	if _runtime.has_method("get_last_error") and not str(_runtime.call("get_last_error")).is_empty():
		set_status(str(_runtime.call("get_last_error")))
		return
	_plugin_files = _runtime.call("scan_plugins")
	_headers.clear()
	if _runtime.has_method("inspect_plugin_headers"):
		for header in _runtime.call("inspect_plugin_headers"):
			_headers[str(header.get("plugin_name", ""))] = header
	_render_plugins()
	plugins_scanned.emit(_plugin_files)
	install_path_changed.emit(path)
	set_status("%d plugin files found." % _plugin_files.size())
	_update_controls()


func _on_game_selected(index: int) -> void:
	if not _active_game_id.is_empty():
		_master_paths[_active_game_id] = master_path_value()
	_save_master_paths()
	var game_id: String = GAME_IDS[clampi(index, 0, GAME_IDS.size() - 1)]
	_active_game_id = game_id
	game_changed.emit(game_id)
	_plugin_files = PackedStringArray()
	_headers.clear()
	plugin_list.clear()
	var current := str(_master_paths.get(game_id, ""))
	if current.is_empty():
		current = master_path_value()
	if not current.is_empty():
		var expected: String = MASTER_NAMES[clampi(index, 0, MASTER_NAMES.size() - 1)]
		if current.get_file().to_lower() != expected.to_lower():
			master_path.text = current.get_base_dir().path_join(expected)
		else:
			master_path.text = current
	else:
		master_path.clear()
	set_status("Select the %s master file." % MASTER_NAMES[clampi(index, 0, MASTER_NAMES.size() - 1)])
	_update_controls()


func _on_master_selected(path: String) -> void:
	master_path.text = path.strip_edges()
	_store_current_path()
	install_path_changed.emit(master_path.text)
	scan_game_files()


func _on_path_submitted(path: String) -> void:
	master_path.text = path.strip_edges()
	_store_current_path()
	install_path_changed.emit(master_path.text)
	scan_game_files()


func _on_plugin_selected(_index: int, _selected: bool) -> void:
	plugin_selection_changed.emit(selected_plugins())


func _on_plugin_focused(index: int) -> void:
	if index >= 0 and index < _plugin_files.size():
		plugin_info.show_header(_plugin_files[index], _headers.get(_plugin_files[index], {}))


func _render_plugins() -> void:
	plugin_list.clear()
	for plugin in _plugin_files:
		var header: Dictionary = _headers.get(plugin, {})
		var kind := "Master" if bool(header.get("is_master", false)) else "Plugin"
		plugin_list.add_item("%s  ·  %s" % [plugin, kind])
		plugin_list.select(plugin_list.item_count - 1)
	if not _plugin_files.is_empty():
		plugin_info.show_header(_plugin_files[0], _headers.get(_plugin_files[0], {}))
	else:
		plugin_info.clear_info()
	plugin_selection_changed.emit(selected_plugins())


func _store_current_path() -> void:
	_master_paths[selected_game_id()] = master_path_value()
	_save_master_paths()


func _load_master_paths() -> void:
	var config := ConfigFile.new()
	if config.load("user://launcher_beta.cfg") != OK:
		return
	for game_id in GAME_IDS:
		_master_paths[game_id] = str(config.get_value("games", game_id, ""))


func _save_master_paths() -> void:
	var config := ConfigFile.new()
	for game_id in GAME_IDS:
		config.set_value("games", game_id, str(_master_paths.get(game_id, "")))
	config.save("user://launcher_beta.cfg")


func _update_controls() -> void:
	if not is_node_ready():
		return
	var available := is_instance_valid(_runtime)
	scan_button.disabled = _busy or not available or master_path_value().is_empty()
	launch_button.disabled = _busy or not available or _plugin_files.is_empty()
	save_button.disabled = not available
	tools_button.disabled = not available
