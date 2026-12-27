extends Control

signal save_path_changed(path: String)
signal save_selected(path: String)
signal save_load_requested(path: String)

const SPLASH_TEXTURE := preload("res://splash.png")
const MASTER_ICON := preload("res://icons/master.svg")
const PLUGIN_ICON := preload("res://icons/plugin.svg")
const Loader = preload("res://addons/godowind/terrain_loader.gd")
const DebugMenuScript = preload("res://scripts/debug_menu.gd")
const BuilderScreenScript = preload("res://scripts/launcher_builder_screen.gd")
const GAME_IDS := ["tes3", "tes4", "fo3", "fnv"]

@onready var background: TextureRect = %Background
@onready var status_label: Label = %Status
@onready var install_path_edit: LineEdit = %InstallPath
@onready var game_choice: OptionButton = %GameChoice
@onready var browse_button: Button = %Browse
@onready var apply_path_button: Button = %ApplyPath
@onready var grant_file_access_button: Button = %GrantFileAccess
@onready var scan_button: Button = %RefreshPlugins
@onready var start_button: Button = %Start
@onready var options_button: Button = %Options
@onready var exit_button: Button = %Exit
@onready var install_dialog: FileDialog = %InstallDialog

@onready var _browser_tabs: TabContainer = %LauncherTabs
@onready var _android_navigation: GridContainer = %AndroidNavigation
@onready var _desktop_builder_button: Button = %BuilderButton
@onready var _builder_screen: BuilderScreenScript = %BuilderScreen
@onready var _debug_menu: DebugMenuScript = $LauncherTabs/ToolsPanel
@onready var _plugin_info: PanelContainer = %PluginInfo
@onready var _plugin_info_button: Button = %ShowPluginInfo
@onready var _close_plugin_info_button: Button = %ClosePluginInfo
@onready var _save_path_edit: LineEdit = %SavePath
@onready var _save_list: Tree = %SaveList
@onready var _save_status: Label = %SaveStatus
@onready var _debug_video_player: VideoStreamPlayer = %DebugVideoStreamPlayer
@onready var _debug_video_art: TextureRect = %DebugVideoTexture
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
var _selected_save_path := ""
var _compact_layout := false
var _android_tab_buttons: Array[Button] = []


func set_background_texture(texture: Texture2D) -> void:
	if background == null or texture == null:
		return
	background.texture = texture


func reset_background() -> void:
	set_background_texture(SPLASH_TEXTURE)


func _ready() -> void:
	# The launcher can be opened over a paused game. Its input, conversion
	# status, and video texture updates must continue in that state.
	process_mode = Node.PROCESS_MODE_ALWAYS
	_debug_video_player.process_mode = Node.PROCESS_MODE_ALWAYS
	game_choice.select(0)
	_debug_menu.play_video_requested.connect(_play_debug_video)
	_debug_menu.stop_video_requested.connect(_stop_debug_video)
	_builder_screen.close_requested.connect(_close_builder)
	_builder_screen.set_build_context("tes3", install_path_edit.text, selected_plugins())
	_desktop_builder_button.pressed.connect(_open_builder)
	if OS.get_name() == "Android":
		for control in find_children("*", "Button", true, false):
			var button := control as Button
			button.custom_minimum_size.y = maxf(button.custom_minimum_size.y, 56.0)
			button.add_theme_font_size_override("font_size", 19)
	_plugin_info_button.pressed.connect(_show_plugin_info)
	_close_plugin_info_button.pressed.connect(_hide_plugin_info)
	get_viewport().size_changed.connect(_apply_responsive_layout)
	_apply_responsive_layout()
	_plugins.set_column_expand(0, false)
	_plugins.set_column_custom_minimum_width(0, 28)
	_plugins.set_column_expand(1, false)
	_plugins.set_column_custom_minimum_width(1, 30)
	_plugins.set_column_expand(2, true)
	_plugins.item_selected.connect(_inspect_selection)
	_plugins.item_edited.connect(_inspect_toggled)
	_browser_tabs.set_tab_title(0, "Game")
	_browser_tabs.set_tab_title(1, "Saves")
	_browser_tabs.set_tab_title(2, "Tools")
	_browser_tabs.tab_changed.connect(_on_browser_tab_changed)
	for index in _android_navigation.get_child_count():
		var nav_button := _android_navigation.get_child(index) as Button
		nav_button.add_theme_font_size_override("font_size", 19)
		if nav_button == %BuildNav:
			nav_button.pressed.connect(_open_builder)
		else:
			nav_button.pressed.connect(_select_browser_tab.bind(index))
		_android_tab_buttons.append(nav_button)
	_save_path_edit.text_submitted.connect(_on_save_path_submitted)
	_save_list.item_selected.connect(_on_save_item_selected)
	_save_list.item_activated.connect(_confirm_save_selection)
	%ChooseSaveFolder.pressed.connect(_open_save_dialog)
	%RescanSaves.pressed.connect(_scan_saves)
	%SelectSave.pressed.connect(_confirm_save_selection)
	%LoadSave.pressed.connect(_load_selected_save)
	_debug_video_player.finished.connect(_on_debug_video_finished)
	_save_dialog = FileDialog.new()
	_save_dialog.title = "Choose Save Files folder"
	_save_dialog.file_mode = FileDialog.FILE_MODE_OPEN_DIR
	_save_dialog.access = FileDialog.ACCESS_FILESYSTEM
	_save_dialog.use_native_dialog = OS.get_name() != "Android"
	_configure_picker(_save_dialog)
	_save_dialog.dir_selected.connect(_on_save_directory_selected)
	add_child(_save_dialog)
	_show_plugin(null)
	_scan_saves()
	_create_world.call_deferred()


func _apply_responsive_layout() -> void:
	_apply_responsive_layout_for(get_viewport_rect().size, OS.get_name() == "Android")


func _apply_responsive_layout_for(viewport_size: Vector2, android: bool) -> void:
	_compact_layout = viewport_size.x < 980.0 or viewport_size.y < 680.0
	_plugin_info_button.visible = _compact_layout
	_close_plugin_info_button.visible = _compact_layout
	_android_navigation.visible = android
	_desktop_builder_button.visible = not android
	_browser_tabs.tabs_visible = not android
	if _compact_layout:
		_browser_tabs.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
		_browser_tabs.offset_left = 18.0
		_browser_tabs.offset_top = 144.0 if android else 68.0
		_browser_tabs.offset_right = -18.0
		_browser_tabs.offset_bottom = -18.0
		_plugin_info.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
		_plugin_info.offset_left = 18.0
		_plugin_info.offset_top = 18.0
		_plugin_info.offset_right = -18.0
		_plugin_info.offset_bottom = -18.0
		_plugin_info.hide()
		return
	_browser_tabs.anchor_left = 0.0
	_browser_tabs.anchor_right = 0.0
	_browser_tabs.anchor_top = 0.5
	_browser_tabs.anchor_bottom = 0.5
	_browser_tabs.offset_left = 42.0
	var vertical_half := minf(316.0, maxf(0.0, (viewport_size.y - 52.0) * 0.5))
	_browser_tabs.offset_top = -vertical_half
	_browser_tabs.offset_right = 466.0
	_browser_tabs.offset_bottom = vertical_half
	_plugin_info.anchor_left = 1.0
	_plugin_info.anchor_right = 1.0
	_plugin_info.anchor_top = 0.5
	_plugin_info.anchor_bottom = 0.5
	_plugin_info.offset_left = -466.0
	_plugin_info.offset_top = -vertical_half
	_plugin_info.offset_right = -42.0
	_plugin_info.offset_bottom = vertical_half
	_plugin_info.show()


func _show_plugin_info() -> void:
	if not _compact_layout:
		return
	_plugin_info.show()
	_plugin_info.move_to_front()


func _select_browser_tab(index: int) -> void:
	if index >= 0 and index < _browser_tabs.get_tab_count():
		_browser_tabs.current_tab = index


func _open_builder() -> void:
	_builder_screen.set_build_context(_selected_game_id(), install_path_edit.text, selected_plugins())
	_builder_screen.show_screen()


func _close_builder() -> void:
	_builder_screen.hide_screen()


func _selected_game_id() -> String:
	var index := clampi(game_choice.selected, 0, GAME_IDS.size() - 1)
	return GAME_IDS[index]


func _sync_android_tab_buttons(index: int) -> void:
	for i in _android_tab_buttons.size():
		_android_tab_buttons[i].disabled = i == index


func _hide_plugin_info() -> void:
	if _compact_layout:
		_plugin_info.hide()


func _configure_picker(dialog: FileDialog) -> void:
	dialog.access = FileDialog.ACCESS_FILESYSTEM
	dialog.use_native_dialog = OS.get_name() != "Android"
	if OS.get_name() == "Android" and int(Engine.get_version_info().get("minor", 0)) < 4:
		# Godot 4.3 has no native Android dialog and falls back to this control.
		# Keep its touch targets usable until the project moves to 4.4+.
		dialog.add_theme_font_size_override("font_size", 22)
		dialog.get_ok_button().custom_minimum_size.y = 72.0
		dialog.get_cancel_button().custom_minimum_size.y = 72.0


func set_build_context(game_id: String, data_files: String, plugins: PackedStringArray) -> void:
	_builder_screen.set_build_context(game_id, data_files, plugins)


func _create_world() -> void:
	var world_scene := load("res://scenes/tes3_world.tscn") as PackedScene
	if world_scene == null:
		push_error("Could not load the TES3 world scene.")
		status_label.text = "The TES3 world scene is unavailable."
		start_button.disabled = true
		return
	var world := world_scene.instantiate() as Node3D
	if world == null:
		push_error("The TES3 world scene root is not a Node3D.")
		status_label.text = "The TES3 world scene could not be created."
		start_button.disabled = true
		return
	if not world.has_method("set_launcher_menu"):
		push_error("The TES3 world scene does not accept a launcher instance.")
		status_label.text = "The TES3 world scene is incompatible with this launcher."
		start_button.disabled = true
		world.free()
		return
	world.name = "TES3World"
	world.call("set_launcher_menu", self)
	var scene_root := get_tree().current_scene
	if scene_root != null:
		scene_root.add_child(world)
	else:
		get_tree().root.add_child(world)


func set_runtime(value: Node) -> void:
	_runtime = value
	_scan_saves()
	_builder_screen.set_runtime(value)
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


func _play_debug_video(path: String) -> void:
	if not ClassDB.can_instantiate("VideoStreamTheora"):
		_debug_menu.set_video_status("This Godot build does not include the Theora video decoder.")
		return
	var stream := VideoStreamTheora.new()
	stream.file = path
	_debug_video_player.stream = stream
	_debug_video_art.texture = null
	_debug_video_art.hide()
	if _debug_menu != null:
		_debug_menu.set_video_preview(null)
	_debug_video_player.play()


func _stop_debug_video() -> void:
	_debug_video_player.stop()
	_debug_video_art.texture = null
	_debug_video_art.hide()
	if _debug_menu != null:
		_debug_menu.set_video_preview(null)


func _on_debug_video_finished() -> void:
	_debug_video_art.hide()
	if _debug_menu != null:
		_debug_menu.set_video_preview(null)
		_debug_menu.set_video_status("Video finished.")


func _process(_delta: float) -> void:
	if _debug_video_player == null or not _debug_video_player.is_playing():
		return
	var texture := _debug_video_player.get_video_texture()
	if texture != null and texture.get_width() > 0 and texture.get_height() > 0:
		if _debug_video_art.texture != texture:
			_debug_video_art.texture = texture
			if _debug_menu != null:
				_debug_menu.set_video_preview(texture)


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


func _load_selected_save() -> void:
	var item := _save_list.get_selected()
	if item == null:
		_save_status.text = "Select a save file first."
		return
	_selected_save_path = str(item.get_metadata(0))
	save_selected.emit(_selected_save_path)
	save_load_requested.emit(_selected_save_path)


func _on_save_path_submitted(_text: String) -> void:
	save_path_changed.emit(_save_path_edit.text.strip_edges())
	_scan_saves()


func _on_save_directory_selected(path: String) -> void:
	_save_path_edit.text = path
	save_path_changed.emit(path)
	_scan_saves()


func _on_browser_tab_changed(tab_index: int) -> void:
	_sync_android_tab_buttons(tab_index)
	if tab_index == 0:
		_show_plugin(_plugins.get_selected())
	elif tab_index == 1:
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


func select_save_plugins(required_plugins: PackedStringArray) -> PackedStringArray:
	var available: Dictionary = {}
	var root := _plugins.get_root()
	if root != null:
		var item := root.get_first_child()
		while item != null:
			var metadata: Dictionary = item.get_metadata(2)
			var filename := str(metadata.get("filename", ""))
			if not filename.is_empty():
				available[filename.to_lower()] = item
			item = item.get_next()
	var missing := PackedStringArray()
	# A save's MAST list is the complete intended plugin order. Reflect its set
	# in the launcher and let the save loader pass that exact order to Keening.
	for item in available.values():
		(item as TreeItem).set_checked(0, false)
	for requested in required_plugins:
		var name := str(requested).get_file()
		var found: TreeItem = available.get(name.to_lower())
		if found == null:
			missing.append(name)
			continue
		found.set_checked(0, true)
	_builder_screen.set_selected_plugins(selected_plugins())
	return missing


func show_save_browser() -> void:
	_browser_tabs.current_tab = 1
	var item := _save_list.get_selected()
	if item != null:
		_inspect_save_path(str(item.get_metadata(0)))


func _inspect_selection() -> void:
	_show_plugin(_plugins.get_selected())


func _inspect_toggled() -> void:
	var item := _plugins.get_edited()
	if item != null:
		item.select(1)
		_show_plugin(item)
		_builder_screen.set_selected_plugins(selected_plugins())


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
	var current_path := _save_path_edit.text.strip_edges()
	if not current_path.is_empty() and DirAccess.dir_exists_absolute(current_path):
		_save_dialog.current_dir = current_path
	elif OS.get_name() == "Android":
		_save_dialog.current_dir = _android_storage_start_directory()
	else:
		var documents := OS.get_system_dir(OS.SYSTEM_DIR_DOCUMENTS)
		_save_dialog.current_dir = documents if DirAccess.dir_exists_absolute(documents) else ProjectSettings.globalize_path("res://")
	_save_dialog.size = Vector2i(get_viewport_rect().size * 0.96)
	_save_dialog.popup_centered_ratio(0.96)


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
	var missing_plugins := select_save_plugins(PackedStringArray(dependencies))
	_save_status.text = "Missing plugins: %s" % ", ".join(missing_plugins) if not missing_plugins.is_empty() else "Save plugin references selected."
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
