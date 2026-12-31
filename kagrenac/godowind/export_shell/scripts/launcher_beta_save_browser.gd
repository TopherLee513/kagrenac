extends Control
class_name LauncherBetaSaveBrowser

signal save_selected(path: String)
signal load_requested(path: String)
signal required_plugins_found(plugins: PackedStringArray)

@onready var directory_edit: LineEdit = $Center/Panel/Margin/Content/PathRow/Directory
@onready var save_list: ItemList = $Center/Panel/Margin/Content/Body/SaveList
@onready var status: Label = $Center/Panel/Margin/Content/Status
@onready var save_info: LauncherBetaSaveInfo = $Center/Panel/Margin/Content/Body/SaveInfo
@onready var browse_dialog: FileDialog = $DirectoryDialog
@onready var browse_button: Button = $Center/Panel/Margin/Content/PathRow/Browse
@onready var refresh_button: Button = $Center/Panel/Margin/Content/PathRow/Refresh
@onready var select_button: Button = $Center/Panel/Margin/Content/Buttons/Select
@onready var load_button: Button = $Center/Panel/Margin/Content/Buttons/Load
@onready var close_button: Button = $Center/Panel/Margin/Content/HeadingRow/Close

var _runtime: Node
var _game_id := "tes3"
var _save_paths := PackedStringArray()


func _ready() -> void:
	browse_button.pressed.connect(browse_dialog.popup_centered)
	browse_dialog.dir_selected.connect(_on_directory_selected)
	refresh_button.pressed.connect(scan_saves)
	directory_edit.text_submitted.connect(_on_directory_submitted)
	save_list.item_selected.connect(_on_save_selected)
	save_list.item_activated.connect(_select_save)
	select_button.pressed.connect(_select_save)
	load_button.pressed.connect(_load_selected)
	close_button.pressed.connect(hide)
	browse_dialog.use_native_dialog = OS.get_name() != "Android"
	if OS.get_name() == "Android":
		for button in [browse_button, refresh_button, select_button, load_button, close_button]:
			button.custom_minimum_size.y = maxf(button.custom_minimum_size.y, 56.0)
			button.add_theme_font_size_override("font_size", 18)
	get_viewport().size_changed.connect(_apply_responsive_layout)
	_apply_responsive_layout()


func set_runtime(value: Node) -> void:
	_runtime = value
	_update_controls()


func open_for_game(game_id: String, master_path: String) -> void:
	_game_id = game_id
	if directory_edit.text.strip_edges().is_empty():
		var data_files := master_path.get_base_dir()
		var game_root := data_files.get_base_dir() if data_files.get_file().to_lower() == "data files" else data_files
		directory_edit.text = game_root.path_join("Saves")
	show()
	scan_saves()


func set_status(message: String) -> void:
	status.text = message


func scan_saves() -> void:
	save_list.clear()
	_save_paths.clear()
	var directory := directory_edit.text.strip_edges()
	if directory.is_empty() or not DirAccess.dir_exists_absolute(directory):
		save_info.clear_info("Choose the game's Saves folder to inspect saves.")
		set_status("Save folder not found. Choose its location or verify the game install path.")
		_update_controls()
		return
	var filenames := DirAccess.get_files_at(directory)
	filenames.sort()
	for file in filenames:
		if file.get_extension().to_lower() not in ["ess", "ks", "omwsave", "kwsave"]:
			continue
		var path := directory.path_join(file)
		_save_paths.append(path)
		save_list.add_item(file)
		var index := save_list.item_count - 1
		save_list.set_item_metadata(index, path)
		save_list.set_item_tooltip(index, path)
	set_status("%d save file(s) found." % _save_paths.size())
	if not _save_paths.is_empty():
		save_list.select(0)
		_on_save_selected(0)
	else:
		save_info.clear_info("No ESS or OpenMW save files were found here.")
	_update_controls()


func _on_save_selected(index: int) -> void:
	if index < 0 or index >= _save_paths.size():
		return
	var path: String = _save_paths[index]
	if not is_instance_valid(_runtime) or not _runtime.has_method("inspect_save"):
		save_info.clear_info("The runtime cannot inspect save metadata.")
		return
	var info: Dictionary = _runtime.call("inspect_save", path)
	save_info.show_save(info)
	var required := PackedStringArray()
	for plugin in info.get("required_plugins", PackedStringArray()):
		required.append(str(plugin))
	if not required.is_empty():
		required_plugins_found.emit(required)
	_update_controls()


func _select_save() -> void:
	var index := save_list.get_selected_items()
	if index.is_empty():
		set_status("Select a save file first.")
		return
	var path := _save_paths[index[0]]
	save_selected.emit(path)
	set_status("Selected %s" % path.get_file())


func _load_selected() -> void:
	var index := save_list.get_selected_items()
	if index.is_empty():
		set_status("Select a save file first.")
		return
	var path := _save_paths[index[0]]
	if _game_id != "tes3" or path.get_extension().to_lower() != "ess":
		set_status("Save overlay loading currently supports Morrowind ESS files.")
		return
	save_selected.emit(path)
	load_requested.emit(path)


func _on_directory_selected(path: String) -> void:
	directory_edit.text = path
	scan_saves()


func _on_directory_submitted(_path: String) -> void:
	scan_saves()


func _apply_responsive_layout() -> void:
	var available := get_viewport_rect().size
	var panel := $Center/Panel as PanelContainer
	panel.custom_minimum_size = Vector2(minf(720.0, maxf(280.0, available.x - 28.0)),
		minf(620.0, maxf(280.0, available.y - 28.0)))


func _update_controls() -> void:
	if not is_node_ready():
		return
	var selected := save_list.get_selected_items()
	var has_selection := not selected.is_empty()
	select_button.disabled = not has_selection
	var loadable := false
	if has_selection:
		var path: String = _save_paths[selected[0]]
		loadable = _game_id == "tes3" and path.get_extension().to_lower() == "ess"
	load_button.disabled = not loadable
