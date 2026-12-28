extends VBoxContainer
class_name KagrenacDebugMenu

signal play_video_requested(path: String)
signal stop_video_requested
const Loader = preload("res://addons/godowind/terrain_loader.gd")
const MAX_ARCHIVE_ROWS := 3000

var _runtime: Node
var _data_files_path := ""
var _tabs: TabContainer
var _mobile_tabs: GridContainer
var _mobile_tab_buttons: Array[Button] = []
var _video_tree: Tree
var _video_status: Label
var _video_progress: ProgressBar
var _video_preview: TextureRect
var _plugin_output: TextEdit
var _bsa_path: LineEdit
var _bsa_tree: Tree
var _bsa_status: Label
var _dds_status: Label
var _dds_preview: TextureRect
var _video_dialog: FileDialog
var _bsa_dialog: FileDialog
var _dds_dialog: FileDialog
var _selected_video := ""
var _selected_dds := ""
var _bik_conversion_pending := false
var _video_export_only := false


func _ready() -> void:
	# The Tools tab can be opened from the paused in-game launcher. Conversion
	# status polling must continue while the game tree is paused.
	process_mode = Node.PROCESS_MODE_ALWAYS
	add_theme_constant_override("separation", 8)
	_build_tabs()
	_build_dialogs()
	_refresh_video_files()


func set_runtime(value: Node) -> void:
	_runtime = value
	_refresh_video_files()
	_parse_plugin_headers()


func set_data_files_path(path: String) -> void:
	_data_files_path = Loader.data_files_path(path)
	_refresh_video_files()


func refresh() -> void:
	_refresh_video_files()
	_parse_plugin_headers()


func set_video_status(message: String) -> void:
	if _video_status != null:
		_video_status.text = message


func set_video_preview(texture: Texture2D) -> void:
	if _video_preview == null:
		return
	_video_preview.texture = texture
	_video_preview.visible = texture != null


func _build_tabs() -> void:
	_mobile_tabs = GridContainer.new()
	_mobile_tabs.name = "AndroidToolsNavigation"
	_mobile_tabs.columns = 2
	_mobile_tabs.add_theme_constant_override("h_separation", 8)
	_mobile_tabs.add_theme_constant_override("v_separation", 8)
	_mobile_tabs.visible = OS.get_name() == "Android"
	add_child(_mobile_tabs)
	_tabs = TabContainer.new()
	_tabs.name = "DebugTabs"
	_tabs.size_flags_vertical = Control.SIZE_EXPAND_FILL
	_tabs.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_tabs.tabs_visible = OS.get_name() != "Android"
	_tabs.tab_changed.connect(_sync_mobile_tabs)
	add_child(_tabs)
	_build_plugins_page()
	_build_video_page()
	_build_bsa_page()
	_build_dds_page()
	for index in _tabs.get_tab_count():
		var button := Button.new()
		button.text = _tabs.get_tab_title(index)
		button.custom_minimum_size = Vector2(0.0, 54.0)
		button.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		button.add_theme_font_size_override("font_size", 18)
		button.pressed.connect(_select_mobile_tab.bind(index))
		_mobile_tabs.add_child(button)
		_mobile_tab_buttons.append(button)
	_sync_mobile_tabs(_tabs.current_tab)


func _sync_mobile_tabs(index: int) -> void:
	for i in _mobile_tab_buttons.size():
		_mobile_tab_buttons[i].disabled = i == index


func _select_mobile_tab(index: int) -> void:
	_tabs.current_tab = index


func _build_plugins_page() -> void:
	var page := _page("Plugins")
	var refresh_button := Button.new()
	refresh_button.text = "Parse Plugin Headers"
	refresh_button.pressed.connect(_parse_plugin_headers)
	page.add_child(refresh_button)
	_plugin_output = TextEdit.new()
	_plugin_output.name = "ParsedPluginHeaders"
	_plugin_output.editable = false
	_plugin_output.size_flags_vertical = Control.SIZE_EXPAND_FILL
	_plugin_output.custom_minimum_size.y = 260
	_plugin_output.placeholder_text = "Select the game's master .esm, then parse plugin headers."
	page.add_child(_plugin_output)


func _build_video_page() -> void:
	var page := _page("Video")
	var actions := HBoxContainer.new()
	page.add_child(actions)
	var refresh_button := Button.new()
	refresh_button.text = "Rescan"
	refresh_button.pressed.connect(_refresh_video_files)
	actions.add_child(refresh_button)
	var browse_button := Button.new()
	browse_button.text = "Choose Video…"
	browse_button.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	browse_button.pressed.connect(_browse_video)
	actions.add_child(browse_button)
	_video_tree = Tree.new()
	_video_tree.name = "VideoFiles"
	_video_tree.columns = 1
	_video_tree.hide_root = true
	_video_tree.hide_folding = true
	_video_tree.select_mode = Tree.SELECT_ROW
	_video_tree.size_flags_vertical = Control.SIZE_EXPAND_FILL
	_video_tree.custom_minimum_size.y = 210
	_video_tree.item_selected.connect(_on_video_selected)
	_video_tree.item_activated.connect(_play_selected_video)
	page.add_child(_video_tree)
	_video_preview = TextureRect.new()
	_video_preview.name = "VideoPreview"
	_video_preview.custom_minimum_size = Vector2(0.0, 180.0)
	_video_preview.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_video_preview.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	_video_preview.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
	_video_preview.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_video_preview.visible = false
	page.add_child(_video_preview)
	var playback := HBoxContainer.new()
	page.add_child(playback)
	var play_button := Button.new()
	play_button.text = "Play Selected"
	play_button.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	play_button.pressed.connect(_play_selected_video)
	playback.add_child(play_button)
	var export_row := HBoxContainer.new()
	page.add_child(export_row)
	var export_button := Button.new()
	export_button.name = "ExportOgv"
	export_button.text = "Export OGV to Game Data"
	export_button.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	export_button.custom_minimum_size.y = 56.0
	export_button.visible = OS.get_name() == "Android"
	export_button.pressed.connect(_export_selected_video)
	export_row.add_child(export_button)
	var stop_button := Button.new()
	stop_button.text = "Stop"
	stop_button.pressed.connect(_stop_video)
	playback.add_child(stop_button)
	_video_status = Label.new()
	_video_status.name = "VideoParseStatus"
	_video_status.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_video_status.theme_type_variation = &"SupportingText"
	page.add_child(_video_status)
	_video_progress = ProgressBar.new()
	_video_progress.name = "VideoConversionProgress"
	_video_progress.min_value = 0.0
	_video_progress.max_value = 1.0
	_video_progress.show_percentage = true
	_video_progress.visible = false
	page.add_child(_video_progress)


func _build_bsa_page() -> void:
	var page := _page("BSA")
	var row := HBoxContainer.new()
	page.add_child(row)
	_bsa_path = LineEdit.new()
	_bsa_path.name = "BsaPath"
	_bsa_path.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_bsa_path.placeholder_text = "Path to a BSA archive"
	row.add_child(_bsa_path)
	var browse_button := Button.new()
	browse_button.text = "Browse…"
	browse_button.pressed.connect(_browse_bsa)
	row.add_child(browse_button)
	var open_button := Button.new()
	open_button.text = "Open and Parse BSA"
	open_button.pressed.connect(_open_bsa)
	page.add_child(open_button)
	_bsa_tree = Tree.new()
	_bsa_tree.name = "BsaEntries"
	_bsa_tree.columns = 1
	_bsa_tree.hide_root = true
	_bsa_tree.hide_folding = true
	_bsa_tree.size_flags_vertical = Control.SIZE_EXPAND_FILL
	_bsa_tree.custom_minimum_size.y = 210
	page.add_child(_bsa_tree)
	_bsa_status = Label.new()
	_bsa_status.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_bsa_status.theme_type_variation = &"SupportingText"
	page.add_child(_bsa_status)


func _build_dds_page() -> void:
	var page := _page("DDS")
	var browse_button := Button.new()
	browse_button.text = "Choose DDS Texture…"
	browse_button.pressed.connect(_browse_dds)
	page.add_child(browse_button)
	_dds_preview = TextureRect.new()
	_dds_preview.name = "DdsPreview"
	_dds_preview.custom_minimum_size = Vector2(0, 190)
	_dds_preview.size_flags_vertical = Control.SIZE_EXPAND_FILL
	_dds_preview.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	_dds_preview.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
	page.add_child(_dds_preview)
	_dds_status = Label.new()
	_dds_status.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_dds_status.theme_type_variation = &"SupportingText"
	page.add_child(_dds_status)


func _page(tab_name: String) -> VBoxContainer:
	var page := VBoxContainer.new()
	page.name = tab_name
	page.add_theme_constant_override("separation", 8)
	_tabs.add_child(page)
	return page


func _build_dialogs() -> void:
	_video_dialog = _make_dialog("Select a BIK or OGV video", PackedStringArray(["*.bik", "*.ogv"]))
	_video_dialog.file_selected.connect(_on_video_file_selected)
	_bsa_dialog = _make_dialog("Select a BSA archive", PackedStringArray(["*.bsa"]))
	_bsa_dialog.file_selected.connect(func(path: String) -> void:
		_bsa_path.text = path
		_open_bsa())
	_dds_dialog = _make_dialog("Select a DDS texture", PackedStringArray(["*.dds"]))
	_dds_dialog.file_selected.connect(_on_dds_file_selected)


func _make_dialog(dialog_title: String, filters: PackedStringArray) -> FileDialog:
	var dialog := FileDialog.new()
	dialog.title = dialog_title
	dialog.file_mode = FileDialog.FILE_MODE_OPEN_FILE
	dialog.access = FileDialog.ACCESS_FILESYSTEM
	dialog.use_native_dialog = true
	dialog.filters = filters
	add_child(dialog)
	return dialog


func _browse_video() -> void:
	_open_maximized_picker(_video_dialog)


func _browse_bsa() -> void:
	_open_maximized_picker(_bsa_dialog)


func _browse_dds() -> void:
	_open_maximized_picker(_dds_dialog)


func _open_maximized_picker(dialog: FileDialog) -> void:
	dialog.size = Vector2i(get_viewport_rect().size * 0.96)
	dialog.popup_centered_ratio(0.96)


func _refresh_video_files() -> void:
	if _video_tree == null:
		return
	_video_tree.clear()
	var root := _video_tree.create_item()
	var data_files := _data_files_path
	if is_instance_valid(_runtime) and _runtime.has_method("get_data_files"):
		var runtime_path := str(_runtime.call("get_data_files"))
		if not runtime_path.is_empty():
			data_files = runtime_path
	if data_files.is_empty():
		_video_status.text = "Select a game master .esm before scanning for videos."
		return
	var directories := [data_files.path_join("Video"), data_files.path_join("video")]
	var parent := data_files.get_base_dir()
	directories.append(parent.path_join("Video"))
	directories.append(parent.path_join("video"))
	var paths := PackedStringArray()
	for directory in directories:
		if not DirAccess.dir_exists_absolute(directory):
			continue
		for filename in DirAccess.get_files_at(directory):
			if filename.get_extension().to_lower() in ["bik", "ogv"]:
				paths.append(directory.path_join(filename))
	var exported_dir := "user://%s/data_files/video" % str(_runtime.call("get_game_id")) if is_instance_valid(_runtime) and _runtime.has_method("get_game_id") else ""
	if not exported_dir.is_empty() and DirAccess.dir_exists_absolute(ProjectSettings.globalize_path(exported_dir)):
		for filename in DirAccess.get_files_at(ProjectSettings.globalize_path(exported_dir)):
			if filename.get_extension().to_lower() == "ogv":
				paths.append(exported_dir.path_join(filename))
	paths.sort()
	for path in paths:
		var item := _video_tree.create_item(root)
		item.set_text(0, path.get_file())
		item.set_metadata(0, path)
		item.set_tooltip_text(0, path)
	var playback_status := "Ogg/Theora playback available" if ClassDB.can_instantiate("VideoStreamTheora") else "Ogg/Theora playback unavailable in this export"
	_video_status.text = "%d video(s) found. %s. Android exports go to %s." % [paths.size(), playback_status, exported_dir if not exported_dir.is_empty() else "user://<game_id>/data_files/video"]
	if not paths.is_empty():
		root.get_first_child().select(0)
		_on_video_selected()


func _on_video_selected() -> void:
	var item := _video_tree.get_selected()
	_selected_video = str(item.get_metadata(0)) if item != null else ""


func _on_video_file_selected(path: String) -> void:
	_selected_video = path
	_video_status.text = path
	_play_selected_video()


func _play_selected_video() -> void:
	_convert_or_play_selected(false)


func _export_selected_video() -> void:
	_convert_or_play_selected(true)


func _convert_or_play_selected(export_only: bool) -> void:
	if _selected_video.is_empty():
		_on_video_selected()
	if _selected_video.is_empty():
		_video_status.text = "Select a video file first."
		return
	var playback_path := _selected_video
	if playback_path.get_extension().to_lower() == "bik":
		if not is_instance_valid(_runtime) or not _runtime.has_method("start_bik_conversion"):
			_video_status.text = "BIK playback requires the Godowind runtime converter."
			return
		if _bik_conversion_pending:
			_video_status.text = "A BIK conversion is already running."
			return
		_video_export_only = export_only
		if not bool(_runtime.call("start_bik_conversion", playback_path)):
			_video_status.text = "A BIK conversion is already running."
			return
		_bik_conversion_pending = true
		_video_progress.value = 0.0
		_video_progress.indeterminate = true
		_video_progress.visible = true
		_video_status.text = "%s %s in the background…" % ["Exporting" if export_only else "Preparing", playback_path.get_file()]
		return
	if playback_path.get_extension().to_lower() != "ogv":
		_video_status.text = "Select a BIK file to export, or choose an OGV file."
		return
	if export_only:
		_video_status.text = "This file is already OGV: %s" % playback_path
		return
	play_video_requested.emit(playback_path)
	_video_status.text = "Playing %s" % _selected_video.get_file()


func _stop_video() -> void:
	_bik_conversion_pending = false
	_video_export_only = false
	if _video_progress != null:
		_video_progress.visible = false
	stop_video_requested.emit()
	_video_status.text = "Playback stopped."


func _process(_delta: float) -> void:
	if not _bik_conversion_pending or not is_instance_valid(_runtime):
		return
	var status: Dictionary = _runtime.call("get_bik_conversion_status")
	_video_progress.value = float(status.get("progress", 0.0))
	_video_progress.indeterminate = _video_progress.value <= 0.0
	if bool(status.get("running", false)) or not bool(status.get("done", false)):
		return
	_bik_conversion_pending = false
	_video_progress.visible = false
	var playback_path := str(status.get("path", ""))
	if playback_path.is_empty():
		_video_status.text = str(status.get("error", "BIK conversion failed."))
		_video_export_only = false
		return
	if _video_export_only:
		_video_status.text = "Exported OGV: %s" % playback_path
		_video_export_only = false
		return
	play_video_requested.emit(playback_path)
	_video_status.text = "Playing %s" % _selected_video.get_file()


func _parse_plugin_headers() -> void:
	if _plugin_output == null:
		return
	if not is_instance_valid(_runtime) or not _runtime.has_method("inspect_plugin_headers"):
		_plugin_output.text = "Plugin header parsing needs the Godowind runtime and a selected game install."
		return
	var plugins: PackedStringArray = _runtime.call("scan_plugins")
	var headers: Array = _runtime.call("inspect_plugin_headers")
	if headers.is_empty():
		_plugin_output.text = "No plugin headers were parsed. Check the selected Data Files folder and runtime diagnostics."
		return
	var lines := PackedStringArray()
	lines.append("Found %d plugin(s); %d header(s) parsed." % [plugins.size(), headers.size()])
	for header in headers:
		var plugin_name := str(header.get("plugin_name", "(unnamed)"))
		var kind := "master" if bool(header.get("is_master", false)) else "plugin"
		lines.append("\n%s  [%s]" % [plugin_name, kind])
		lines.append("  version: %s    records: %s" % [str(header.get("version", "?")), str(header.get("num_records", "?"))])
		lines.append("  author: %s" % str(header.get("author", "")))
		lines.append("  masters: %s" % str(header.get("masters", [])))
	_plugin_output.text = "\n".join(lines)


func _open_bsa() -> void:
	_bsa_tree.clear()
	var path := _bsa_path.text.strip_edges()
	if path.is_empty() or not is_instance_valid(_runtime) or not _runtime.has_method("open_media_archive"):
		_bsa_status.text = "Choose a BSA file and make sure the Godowind runtime is available."
		return
	if not bool(_runtime.call("open_media_archive", path)):
		_bsa_status.text = str(_runtime.call("get_last_error"))
		return
	var entries: PackedStringArray = _runtime.call("list_media_archive_entries")
	var root := _bsa_tree.create_item()
	var display_count := mini(entries.size(), MAX_ARCHIVE_ROWS)
	for index in display_count:
		var item := _bsa_tree.create_item(root)
		item.set_text(0, entries[index])
	var suffix := ""
	if entries.size() > display_count:
		suffix = " (first %d shown)" % display_count
	_bsa_status.text = "%d entries parsed%s." % [entries.size(), suffix]


func _on_dds_file_selected(path: String) -> void:
	_selected_dds = path
	if not is_instance_valid(_runtime) or not _runtime.has_method("decode_dds_bytes"):
		_dds_status.text = "DDS decoding needs the Godowind runtime."
		return
	var bytes := FileAccess.get_file_as_bytes(path)
	if bytes.is_empty():
		_dds_status.text = "Could not read %s." % path
		return
	var image := _runtime.call("decode_dds_bytes", bytes) as Image
	if image == null or image.is_empty():
		_dds_status.text = str(_runtime.call("get_last_error"))
		return
	_dds_preview.texture = ImageTexture.create_from_image(image)
	_dds_status.text = "Decoded %s · %d × %d" % [path.get_file(), image.get_width(), image.get_height()]
