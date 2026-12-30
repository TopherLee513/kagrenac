extends Control
class_name LauncherBeta

signal game_changed(game_id: String)
signal install_path_changed(master_path: String)
signal plugins_scanned(files: PackedStringArray)
signal plugin_selection_changed(files: PackedStringArray)
signal launch_requested(game_id: String, master_path: String, plugins: PackedStringArray)
signal launch_finished(success: bool, message: String)

const GAME_IDS := ["tes3", "tes4", "fo3", "fnv"]
const MASTER_NAMES := ["Morrowind.esm", "Oblivion.esm", "Fallout3.esm", "FalloutNV.esm"]

@onready var game_picker: OptionButton = %GamePicker
@onready var master_path: LineEdit = %MasterPath
@onready var plugin_list: ItemList = %PluginList
@onready var status: Label = %Status
@onready var browse_button: Button = %Browse
@onready var scan_button: Button = %Scan
@onready var launch_button: Button = %Launch
@onready var file_dialog: FileDialog = %MasterDialog

var _runtime: Node
var _plugin_files := PackedStringArray()
var _headers: Dictionary = {}
var _busy := false


func _ready() -> void:
	game_picker.item_selected.connect(_on_game_selected)
	browse_button.pressed.connect(file_dialog.popup_centered)
	file_dialog.file_selected.connect(_on_master_selected)
	scan_button.pressed.connect(scan_game_files)
	launch_button.pressed.connect(_launch_game)
	plugin_list.multi_selected.connect(_on_plugin_selected)
	master_path.text_submitted.connect(_on_path_submitted)
	game_picker.select(0)
	if ClassDB.can_instantiate("GodowindRuntime"):
		var runtime := ClassDB.instantiate("GodowindRuntime") as Node
		if runtime != null:
			runtime.name = "GodowindRuntime"
			add_child(runtime)
			set_runtime(runtime)
	_update_controls()


func set_runtime(value: Node) -> void:
	_runtime = value
	_update_controls()


func set_master_path(path: String) -> void:
	master_path.text = path.strip_edges()
	install_path_changed.emit(master_path.text)
	_update_controls()


func scan_game_files() -> void:
	if not is_instance_valid(_runtime):
		_set_status("Godowind runtime is unavailable.")
		return
	var path := master_path.text.strip_edges()
	if path.is_empty():
		_set_status("Choose the game's .esm file first.")
		return
	var game_id := selected_game_id()
	if not _runtime.has_method("set_game_id") or not _runtime.has_method("set_data_files"):
		_set_status("This Godowind runtime does not expose game setup.")
		return
	_runtime.call("set_game_id", game_id)
	_runtime.call("set_data_files", path.get_base_dir())
	if _runtime.has_method("get_last_error") and not str(_runtime.call("get_last_error")).is_empty():
		_set_status(str(_runtime.call("get_last_error")))
		return
	_plugin_files = _runtime.call("scan_plugins")
	_headers.clear()
	if _runtime.has_method("inspect_plugin_headers"):
		for header in _runtime.call("inspect_plugin_headers"):
			_headers[str(header.get("plugin_name", ""))] = header
	_render_plugins()
	plugins_scanned.emit(_plugin_files)
	install_path_changed.emit(path)
	_set_status("%d plugin files found." % _plugin_files.size())
	_update_controls()


func selected_game_id() -> String:
	return GAME_IDS[clampi(game_picker.selected, 0, GAME_IDS.size() - 1)]


func selected_plugins() -> PackedStringArray:
	var selected := PackedStringArray()
	for index in plugin_list.item_count:
		if plugin_list.is_selected(index):
			selected.append(_plugin_files[index])
	return selected


func _on_game_selected(index: int) -> void:
	var game_id: String = GAME_IDS[clampi(index, 0, GAME_IDS.size() - 1)]
	game_changed.emit(game_id)
	_plugin_files = PackedStringArray()
	_headers.clear()
	plugin_list.clear()
	var current := master_path.text.strip_edges()
	if not current.is_empty():
		var parent := current.get_base_dir()
		var expected: String = MASTER_NAMES[clampi(index, 0, MASTER_NAMES.size() - 1)]
		if current.get_file().to_lower() != expected.to_lower():
			master_path.text = parent.path_join(expected)
	_set_status("Select the %s master file." % MASTER_NAMES[clampi(index, 0, MASTER_NAMES.size() - 1)])
	_update_controls()


func _on_master_selected(path: String) -> void:
	set_master_path(path)
	scan_game_files()


func _on_path_submitted(path: String) -> void:
	set_master_path(path)
	scan_game_files()


func _on_plugin_selected(_index: int, _selected: bool) -> void:
	plugin_selection_changed.emit(selected_plugins())


func _render_plugins() -> void:
	plugin_list.clear()
	for plugin in _plugin_files:
		var header: Dictionary = _headers.get(plugin, {})
		var kind := "Master" if bool(header.get("is_master", false)) else "Plugin"
		plugin_list.add_item("%s  ·  %s" % [plugin, kind])
		plugin_list.select(plugin_list.item_count - 1)
	plugin_selection_changed.emit(selected_plugins())


func _launch_game() -> void:
	if _busy or not is_instance_valid(_runtime):
		return
	var game_id := selected_game_id()
	var selected := selected_plugins()
	if selected.is_empty():
		_set_status("Select at least one plugin to load.")
		return
	launch_requested.emit(game_id, master_path.text.strip_edges(), selected)
	_busy = true
	_update_controls()
	_set_status("Loading selected plugins...")
	var success := false
	if game_id == "tes3" and _runtime.has_method("start_load_game_async"):
		success = await _load_async(selected, false)
	elif game_id != "tes3" and _runtime.has_method("start_load_game_for_cell_async"):
		# An empty cell id asks GX for a fast full plugin catalogue without
		# choosing or constructing a gameplay cell.
		success = await _load_async(selected, true)
	else:
		success = bool(_runtime.call("load_game", selected))
	_busy = false
	var message := "Plugin data loaded." if success else str(_runtime.call("get_last_error"))
	_set_status(message)
	launch_finished.emit(success, message)
	_update_controls()


func _load_async(selected: PackedStringArray, tes4_family: bool) -> bool:
	var start_method := "start_load_game_for_cell_async" if tes4_family else "start_load_game_async"
	var status_method := "get_load_game_for_cell_async_status" if tes4_family else "get_load_game_async_status"
	var running_method := "is_load_game_for_cell_async_running" if tes4_family else "is_load_game_async_running"
	var finish_method := "finish_load_game_for_cell_async" if tes4_family else "finish_load_game_async"
	var started := bool(_runtime.call(start_method, selected, "")) if tes4_family \
		else bool(_runtime.call(start_method, selected))
	if not started:
		return false
	while bool(_runtime.call(running_method)):
		var progress: Dictionary = _runtime.call(status_method)
		var detail := str(progress.get("item", progress.get("phase", "Loading plugins")))
		_set_status("%s (%d/%d)" % [detail,
			int(progress.get("current", 0)), int(progress.get("total", 0))])
		await get_tree().process_frame
	return bool(_runtime.call(finish_method))


func _set_status(message: String) -> void:
	status.text = message


func _update_controls() -> void:
	if not is_node_ready():
		return
	var available := is_instance_valid(_runtime)
	scan_button.disabled = _busy or not available or master_path.text.strip_edges().is_empty()
	launch_button.disabled = _busy or not available or _plugin_files.is_empty()
