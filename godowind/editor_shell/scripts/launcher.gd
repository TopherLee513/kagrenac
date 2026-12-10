extends Control

signal save_path_changed(path: String)
signal save_selected(path: String)
signal install_plugin_requested
signal install_path_submitted(path: String)
signal storage_access_requested

const MASTER_ICON := preload("res://icons/master.svg")
const PLUGIN_ICON := preload("res://icons/plugin.svg")
const Loader = preload("res://addons/godowind/terrain_loader.gd")
const DebugMenu = preload("res://scripts/debug_menu.gd")

@onready var status_label: Label = %Status
@onready var install_path_edit: LineEdit = %InstallPath
@onready var game_choice: OptionButton = %GameChoice
@onready var browse_button: Button = %Browse
@onready var apply_path_button: Button = %ApplyInstallPath
@onready var select_plugin_button: Button = %SelectPlugin
@onready var scan_button: Button = %RefreshPlugins
@onready var start_button: Button = %Start
@onready var preview_button: Button = %ShowTerrain
@onready var options_button: Button = %Options
@onready var exit_button: Button = %Exit

@onready var _plugins: Tree = %PluginList
@onready var _info_scroll: ScrollContainer = %InfoScroll
@onready var _title: Label = %PluginTitle
@onready var _filename: Label = %PluginFilename
@onready var _file_type: Label = %FileTypeValue
@onready var _file_size: Label = %FileSizeValue
@onready var _version: Label = %VersionValue
@onready var _hedr_type: Label = %HedrTypeValue
@onready var _record_count: Label = %RecordCountValue
@onready var _next_object_id: Label = %NextObjectIdValue
@onready var _author: Label = %AuthorValue
@onready var _description: Label = %DescriptionValue
@onready var _masters: Label = %MastersValue
@onready var _info_heading: Label = %PluginInfoHeading
@onready var _save_thumbnail: TextureRect = %SaveThumbnail
@onready var _file_type_label: Label = %FileTypeLabel
@onready var _version_label: Label = %VersionLabel
@onready var _hedr_type_label: Label = %HedrTypeLabel
@onready var _record_count_label: Label = %RecordCountLabel
@onready var _next_object_id_label: Label = %NextObjectIdLabel
@onready var _author_heading: Label = %AuthorHeading
@onready var _description_heading: Label = %DescriptionHeading
@onready var _masters_heading: Label = %MastersHeading
var _runtime: Node
var _save_dialog: FileDialog
var _browser_tabs: TabContainer
var _save_path_edit: LineEdit
var _save_list: Tree
var _save_status: Label
var _selected_save_path := ""
var _debug_menu: KagrenacDebugMenu
var _debug_video_player: VideoStreamPlayer
var _debug_video_art: TextureRect


func _ready() -> void:
	_build_debug_video_layer()
	_build_browser_tabs()
	select_plugin_button.pressed.connect(install_plugin_requested.emit)
	apply_path_button.pressed.connect(func() -> void: install_path_submitted.emit(install_path_edit.text))
	_plugins.set_column_expand(0, false)
	_plugins.set_column_custom_minimum_width(0, 28)
	_plugins.set_column_expand(1, false)
	_plugins.set_column_custom_minimum_width(1, 30)
	_plugins.set_column_expand(2, true)
	_plugins.item_selected.connect(_inspect_selection)
	_plugins.item_edited.connect(_inspect_toggled)
	_browser_tabs.tab_changed.connect(_on_browser_tab_changed)
	_save_dialog = FileDialog.new()
	_save_dialog.title = "Choose Save Files folder"
	_save_dialog.file_mode = FileDialog.FILE_MODE_OPEN_DIR
	_save_dialog.access = FileDialog.ACCESS_FILESYSTEM
	_save_dialog.use_native_dialog = false
	_save_dialog.dir_selected.connect(_on_save_directory_selected)
	add_child(_save_dialog)
	_show_plugin(null)
	_scan_saves()


func set_runtime(value: Node) -> void:
	_runtime = value
	_scan_saves()
	if _debug_menu != null:
		_debug_menu.set_runtime(value)


func refresh_debug_menu() -> void:
	if _debug_menu != null:
		_debug_menu.set_data_files_path(install_path_edit.text)
		_debug_menu.refresh()


func configure_save_browser(path: String, selected_path: String) -> void:
	_selected_save_path = selected_path
	_save_path_edit.text = path if not path.is_empty() else _default_save_directory(install_path_edit.text)
	if not _save_path_edit.text.is_empty() and DirAccess.dir_exists_absolute(_save_path_edit.text):
		_save_dialog.current_dir = _save_path_edit.text
	_scan_saves()


func refresh_default_save_directory(force: bool = false) -> void:
	if force or _save_path_edit.text.is_empty():
		_save_path_edit.text = _default_save_directory(install_path_edit.text)
		_scan_saves()


func selected_save_path() -> String:
	return _selected_save_path


func save_path() -> String:
	return _save_path_edit.text.strip_edges()


func _build_browser_tabs() -> void:
	var content := get_node("GamePanel/Content") as VBoxContainer
	_browser_tabs = TabContainer.new()
	_browser_tabs.name = "LauncherTabs"
	_browser_tabs.size_flags_vertical = Control.SIZE_EXPAND_FILL
	content.add_child(_browser_tabs)
	var game_page := VBoxContainer.new()
	game_page.name = "Game & Load Order"
	game_page.add_theme_constant_override("separation", 8)
	_browser_tabs.add_child(game_page)
	for child_name in ["Heading", "Divider", "GameRow", "InstallRow", "PluginRow", "PluginList",
		"LoadHint", "ActionRow", "AuxActions", "Status"]:
		var child := content.get_node_or_null(child_name)
		if child != null:
			child.reparent(game_page)

	var save_page := VBoxContainer.new()
	save_page.name = "Save Files"
	save_page.add_theme_constant_override("separation", 8)
	_browser_tabs.add_child(save_page)
	var save_hint := Label.new()
	save_hint.text = "Saves beside Data Files are scanned automatically."
	save_hint.theme_type_variation = &"SupportingText"
	save_page.add_child(save_hint)
	var save_path_row := HBoxContainer.new()
	save_path_row.add_theme_constant_override("separation", 8)
	save_page.add_child(save_path_row)
	_save_path_edit = LineEdit.new()
	_save_path_edit.name = "SavePath"
	_save_path_edit.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_save_path_edit.placeholder_text = "Saves folder"
	_save_path_edit.text_submitted.connect(_on_save_path_submitted)
	save_path_row.add_child(_save_path_edit)
	var browse_button := Button.new()
	browse_button.text = "Choose Save Folder…"
	browse_button.pressed.connect(_open_save_dialog)
	save_path_row.add_child(browse_button)
	var save_list_row := HBoxContainer.new()
	save_list_row.add_theme_constant_override("separation", 8)
	save_page.add_child(save_list_row)
	var save_heading := Label.new()
	save_heading.text = "Save files"
	save_heading.theme_type_variation = &"SectionLabel"
	save_heading.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	save_list_row.add_child(save_heading)
	var scan_button := Button.new()
	scan_button.text = "Rescan"
	scan_button.pressed.connect(_scan_saves)
	save_list_row.add_child(scan_button)
	_save_list = Tree.new()
	_save_list.name = "SaveList"
	_save_list.columns = 1
	_save_list.hide_root = true
	_save_list.hide_folding = true
	_save_list.select_mode = Tree.SELECT_ROW
	_save_list.size_flags_vertical = Control.SIZE_EXPAND_FILL
	_save_list.custom_minimum_size.y = 190
	_save_list.item_selected.connect(_on_save_item_selected)
	_save_list.item_activated.connect(_confirm_save_selection)
	save_page.add_child(_save_list)
	var save_action_row := HBoxContainer.new()
	save_action_row.add_theme_constant_override("separation", 8)
	save_page.add_child(save_action_row)
	var select_button := Button.new()
	select_button.text = "Select Save"
	select_button.theme_type_variation = &"PrimaryButton"
	select_button.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	select_button.pressed.connect(_confirm_save_selection)
	save_action_row.add_child(select_button)
	_save_status = Label.new()
	_save_status.name = "SaveStatus"
	_save_status.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_save_status.theme_type_variation = &"SupportingText"
	save_page.add_child(_save_status)

	_debug_menu = DebugMenu.new()
	_debug_menu.name = "Debug Menu"
	_debug_menu.size_flags_vertical = Control.SIZE_EXPAND_FILL
	_debug_menu.play_video_requested.connect(_play_debug_video)
	_debug_menu.stop_video_requested.connect(_stop_debug_video)
	_debug_menu.storage_access_requested.connect(func() -> void: storage_access_requested.emit())
	_browser_tabs.add_child(_debug_menu)


func _build_debug_video_layer() -> void:
	_debug_video_player = VideoStreamPlayer.new()
	_debug_video_player.name = "DebugVideoStreamPlayer"
	_debug_video_player.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_debug_video_player.expand = true
	_debug_video_player.modulate.a = 0.0
	_debug_video_player.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_debug_video_player.finished.connect(_on_debug_video_finished)
	add_child(_debug_video_player)
	move_child(_debug_video_player, 1)
	_debug_video_art = TextureRect.new()
	_debug_video_art.name = "DebugVideoTexture"
	_debug_video_art.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_debug_video_art.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	_debug_video_art.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_COVERED
	_debug_video_art.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(_debug_video_art)
	move_child(_debug_video_art, 2)


func _play_debug_video(path: String) -> void:
	if not ClassDB.can_instantiate("VideoStreamTheora"):
		_debug_menu.set_video_status("This Godot build does not include the Theora video decoder.")
		return
	var stream := VideoStreamTheora.new()
	stream.file = path
	_debug_video_player.stream = stream
	_debug_video_art.texture = null
	_debug_video_art.show()
	_debug_video_player.play()


func _stop_debug_video() -> void:
	_debug_video_player.stop()
	_debug_video_art.texture = null
	_debug_video_art.hide()


func _on_debug_video_finished() -> void:
	_debug_video_art.hide()
	if _debug_menu != null:
		_debug_menu.set_video_status("Video finished.")


func _process(_delta: float) -> void:
	if _debug_video_player == null or not _debug_video_player.is_playing():
		return
	var texture := _debug_video_player.get_video_texture()
	if texture != null and texture.get_width() > 0 and texture.get_height() > 0:
		if _debug_video_art.texture != texture:
			_debug_video_art.texture = texture


func _default_save_directory(game_path: String) -> String:
	if game_path.strip_edges().is_empty():
		return ""
	var data_files: String = Loader.data_files_path(game_path)
	var game_root: String = data_files.get_base_dir() if data_files.get_file().to_lower() == "data files" else data_files
	return game_root.path_join("Saves")


func _scan_saves() -> void:
	if _save_list == null:
		return
	var previous_path := _selected_save_path
	_save_list.clear()
	var root := _save_list.create_item()
	var directory := _save_path_edit.text.strip_edges()
	if directory.is_empty() or not DirAccess.dir_exists_absolute(directory):
		_save_status.text = "Saves folder not found. Choose its location or verify the game install path."
		return
	var filenames := DirAccess.get_files_at(directory)
	filenames.sort()
	var selected_item: TreeItem
	var first_item: TreeItem
	var save_count := 0
	for filename in filenames:
		var extension := filename.get_extension().to_lower()
		if extension not in ["ess", "ks", "omwsave", "kwsave"]:
			continue
		var path := directory.path_join(filename)
		var item := _save_list.create_item(root)
		item.set_text(0, filename)
		item.set_metadata(0, path)
		item.set_tooltip_text(0, path)
		save_count += 1
		if first_item == null:
			first_item = item
		if path == previous_path:
			selected_item = item
	_save_status.text = "%d save file(s) found." % save_count
	if selected_item == null:
		selected_item = first_item
	if selected_item != null:
		selected_item.select(0)
		_inspect_save_path(str(selected_item.get_metadata(0)))
	else:
		_show_save_error(directory, "No .ess, .ks, .omwsave, or .kwsave files were found here.")


func _on_save_item_selected() -> void:
	var item := _save_list.get_selected()
	if item != null:
		_inspect_save_path(str(item.get_metadata(0)))


func _confirm_save_selection(_item: TreeItem = null, _column: int = 0, _id: int = 0) -> void:
	var item := _save_list.get_selected()
	if item == null:
		_save_status.text = "Select a save file first."
		return
	_selected_save_path = str(item.get_metadata(0))
	_save_status.text = "Selected %s" % _selected_save_path.get_file()
	save_selected.emit(_selected_save_path)


func _on_save_path_submitted(_text: String) -> void:
	save_path_changed.emit(_save_path_edit.text.strip_edges())
	_scan_saves()


func _on_save_directory_selected(path: String) -> void:
	_save_path_edit.text = path
	save_path_changed.emit(path)
	_scan_saves()


func _on_browser_tab_changed(tab_index: int) -> void:
	if tab_index == 0:
		_show_plugin(_plugins.get_selected())
	else:
		var item := _save_list.get_selected()
		if item != null:
			_inspect_save_path(str(item.get_metadata(0)))
		else:
			_show_save_error(_save_path_edit.text, "Select a save file to inspect its metadata.")


func populate_plugins(files: PackedStringArray, enabled: PackedStringArray, headers: Dictionary) -> void:
	var previous := _plugins.get_selected()
	var previous_name := _plugin_filename(previous) if previous != null else ""
	_plugins.clear()
	var root := _plugins.create_item()
	var current: TreeItem
	var first_enabled: TreeItem
	for file in files:
		var item := _plugins.create_item(root)
		item.set_cell_mode(0, TreeItem.CELL_MODE_CHECK)
		item.set_editable(0, true)
		item.set_checked(0, enabled.has(file))
		item.set_tooltip_text(0, "Include in load order")
		var header: Dictionary = headers.get(file, {})
		var display_name := _header_display_name(header, file)
		item.set_text(2, display_name)
		item.set_icon(1, MASTER_ICON if bool(header.get("is_master", false)) else PLUGIN_ICON)
		item.set_tooltip_text(1, "Master file" if bool(header.get("is_master", false)) else "Plugin file")
		item.set_metadata(2, {"filename": file, "header": header})
		if item.is_checked(0) and first_enabled == null:
			first_enabled = item
		if file == previous_name:
			current = item
	if current == null:
		current = first_enabled if first_enabled != null else root.get_first_child()
	if current != null:
		current.select(1)
	_show_plugin(current)


func selected_plugins() -> PackedStringArray:
	var selected := PackedStringArray()
	var root := _plugins.get_root()
	if root == null:
		return selected
	var item := root.get_first_child()
	while item != null:
		if item.is_checked(0):
			selected.append(_plugin_filename(item))
		item = item.get_next()
	return selected


func set_preview(active: bool) -> void:
	%Background.visible = not active


func _inspect_selection() -> void:
	_show_plugin(_plugins.get_selected())


func _inspect_toggled() -> void:
	var item := _plugins.get_edited()
	if item != null:
		item.select(1)
		_show_plugin(item)


func _show_plugin(item: TreeItem) -> void:
	_set_info_mode(false)
	%InfoScroll.scroll_vertical = 0
	if item == null:
		_title.text = "No plugin selected"
		_filename.text = "Select a file to inspect its metadata."
		_clear_info_values()
		_description.text = "Choose a plugin file to inspect its header."
		return
	var metadata: Dictionary = item.get_metadata(2)
	var file := str(metadata.get("filename", ""))
	var header: Dictionary = metadata.get("header", {})
	_title.text = item.get_text(2)
	_filename.text = str(header.get("file_path", file))
	if not bool(header.get("readable", false)):
		_clear_info_values()
		_description.text = str(header.get("error", "Plugin header is unavailable."))
		return

	_file_type.text = "Master (.ESM)" if bool(header.get("is_master", false)) else "Plugin (.%s)" % file.get_extension().to_upper()
	_file_size.text = _format_file_size(int(header.get("file_size", 0)))
	_version.text = str(header.get("version", 0.0))
	_hedr_type.text = str(header.get("file_type", 0))
	_record_count.text = str(header.get("num_records", 0))
	_next_object_id.text = str(header.get("next_object_id", 0))
	_author.text = _value_or_fallback(str(header.get("author", "")), "Not specified")
	_description.text = _value_or_fallback(str(header.get("description", "")), "No description provided.")
	var masters := PackedStringArray()
	for master in header.get("masters", []):
		var master_name := str(master.get("name", "")).strip_edges()
		if not master_name.is_empty():
			masters.append("%s  ·  %s" % [master_name, _format_file_size(int(master.get("size", 0)))])
	_masters.text = "\n".join(masters) if not masters.is_empty() else "None"
	_save_thumbnail.texture = null


func _open_save_dialog() -> void:
	if OS.get_name() == "Android" and not OS.get_granted_permissions().has("android.permission.MANAGE_EXTERNAL_STORAGE"):
		storage_access_requested.emit()
		_save_status.text = "Allow Godowind's all-files access in Android Settings, then tap Choose Save Folder again."
		return
	var current_path := _save_path_edit.text.strip_edges()
	if not current_path.is_empty() and DirAccess.dir_exists_absolute(current_path):
		_save_dialog.current_dir = current_path
	elif OS.get_name() == "Android":
		_save_dialog.current_dir = _android_storage_start_directory()
	else:
		var documents := OS.get_system_dir(OS.SYSTEM_DIR_DOCUMENTS)
		_save_dialog.current_dir = documents if DirAccess.dir_exists_absolute(documents) else ProjectSettings.globalize_path("res://")
	_save_dialog.popup_centered_ratio(0.72)


func _android_storage_start_directory() -> String:
	# OS.get_system_dir() is unavailable on Android. Start at the shared storage
	# mount root so removable SD card volumes can be browsed as well.
	for path in ["/storage", "/storage/emulated/0", "/storage/self/primary"]:
		if DirAccess.dir_exists_absolute(path):
			return path
	return "/"


func _inspect_save_path(path: String) -> void:
	if not is_instance_valid(_runtime) or not _runtime.has_method("inspect_save"):
		_show_save_error(path, "Save inspection is unavailable in this runtime build.")
		return
	var info: Dictionary = _runtime.call("inspect_save", path)
	_set_info_mode(true)
	%InfoScroll.scroll_vertical = 0
	_title.text = _value_or_fallback(str(info.get("character_name", "")), path.get_file())
	_filename.text = str(info.get("path", path))
	_file_type.text = str(info.get("format", "Save file"))
	_file_size.text = _format_file_size(int(info.get("file_size", 0)))
	_version.text = _positive_or_fallback(int(info.get("level", 0)), "Not available")
	_hedr_type.text = _value_or_fallback(str(info.get("class_name", "")), "Not available")
	_record_count.text = _save_date(info)
	_next_object_id.text = _play_time(float(info.get("time_played_seconds", 0.0)))
	_author.text = _value_or_fallback(str(info.get("current_cell", "")), "Not available")
	_description.text = _save_description(info)
	var dependencies := PackedStringArray()
	for plugin in info.get("required_plugins", PackedStringArray()):
		dependencies.append(str(plugin))
	_masters.text = "\n".join(dependencies) if not dependencies.is_empty() else "Not recorded"
	_save_thumbnail.texture = null
	var screenshot: PackedByteArray = info.get("screenshot_jpeg", PackedByteArray())
	if not screenshot.is_empty():
		var image := Image.new()
		if image.load_jpg_from_buffer(screenshot) == OK:
			_save_thumbnail.texture = ImageTexture.create_from_image(image)
	_save_thumbnail.visible = _save_thumbnail.texture != null
	if not bool(info.get("readable", false)):
		_description.text = str(info.get("error", "Could not inspect save file."))
	elif not bool(info.get("metadata_parsed", false)):
		_description.text = str(info.get("error", "Save header metadata was not recognized."))


func _show_save_error(path: String, message: String) -> void:
	_set_info_mode(true)
	_title.text = path.get_file()
	_filename.text = path
	_clear_info_values()
	_description.text = message


func _set_info_mode(is_save: bool) -> void:
	_info_heading.text = "SAVE INFORMATION" if is_save else "PLUGIN INFORMATION"
	_file_type_label.text = "Save format" if is_save else "Kind"
	_version_label.text = "Level" if is_save else "Version"
	_hedr_type_label.text = "Class" if is_save else "HEDR type"
	_record_count_label.text = "In-game date" if is_save else "Records"
	_next_object_id_label.text = "Play time" if is_save else "Next object ID"
	_author_heading.text = "LOCATION" if is_save else "AUTHOR"
	_description_heading.text = "SAVE DETAILS" if is_save else "DESCRIPTION"
	_masters_heading.text = "REQUIRED PLUGINS" if is_save else "REQUIRED MASTERS"
	_save_thumbnail.visible = is_save and _save_thumbnail.texture != null


func _save_date(info: Dictionary) -> String:
	var year := int(info.get("year", 0))
	var month := int(info.get("month", 0))
	var day := int(info.get("day", 0))
	if year <= 0 or month <= 0 or day <= 0:
		return "Not available"
	return "%02d/%02d/%04d  %05.2f h" % [month, day, year, float(info.get("game_hour", 0.0))]


func _play_time(seconds: float) -> String:
	if seconds <= 0.0:
		return "Not available"
	var total_minutes := int(seconds / 60.0)
	return "%d h %02d min" % [total_minutes / 60, total_minutes % 60]


func _save_description(info: Dictionary) -> String:
	var description := str(info.get("description", "")).strip_edges()
	var current_health := float(info.get("current_health", 0.0))
	var maximum_health := float(info.get("maximum_health", 0.0))
	if maximum_health > 0.0:
		var health_text := "Health: %.1f / %.1f" % [current_health, maximum_health]
		description = health_text if description.is_empty() else description + "\n" + health_text
	return _value_or_fallback(description, "No save description was stored.")


func _header_display_name(header: Dictionary, filename: String) -> String:
	# TES3 HEDR currently has no title/ID field, but keep name/ID aware for
	# formats that expose one. Never substitute the filename-derived bridge key.
	for key in ["name", "id", "plugin_id"]:
		var value := str(header.get(key, "")).strip_edges()
		if not value.is_empty():
			return value
	return filename


func _plugin_filename(item: TreeItem) -> String:
	if item == null:
		return ""
	var metadata: Dictionary = item.get_metadata(2)
	return str(metadata.get("filename", ""))


func _format_file_size(byte_count: int) -> String:
	if byte_count < 1024:
		return "%d B" % byte_count
	if byte_count < 1024 * 1024:
		return "%.1f KiB" % (float(byte_count) / 1024.0)
	if byte_count < 1024 * 1024 * 1024:
		return "%.2f MiB" % (float(byte_count) / (1024.0 * 1024.0))
	return "%.2f GiB" % (float(byte_count) / (1024.0 * 1024.0 * 1024.0))


func _value_or_fallback(value: String, fallback: String) -> String:
	var clean := value.strip_edges()
	return clean if not clean.is_empty() else fallback


func _positive_or_fallback(value: int, fallback: String) -> String:
	return str(value) if value > 0 else fallback


func _clear_info_values() -> void:
	_file_type.text = "—"
	_file_size.text = "—"
	_version.text = "—"
	_hedr_type.text = "—"
	_record_count.text = "—"
	_next_object_id.text = "—"
	_author.text = "—"
	_description.text = "—"
	_masters.text = "—"
	_save_thumbnail.texture = null
	_save_thumbnail.visible = false
