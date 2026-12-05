extends Control

const MASTER_ICON := preload("res://icons/master.svg")
const PLUGIN_ICON := preload("res://icons/plugin.svg")

@onready var status_label: Label = %Status
@onready var install_path_edit: LineEdit = %InstallPath
@onready var game_choice: OptionButton = %GameChoice
@onready var browse_button: Button = %Browse
@onready var scan_button: Button = %RefreshPlugins
@onready var start_button: Button = %Start
@onready var preview_button: Button = %ShowTerrain
@onready var options_button: Button = %Options
@onready var exit_button: Button = %Exit

@onready var _plugins: Tree = %PluginList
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


func _ready() -> void:
	_plugins.set_column_expand(0, false)
	_plugins.set_column_custom_minimum_width(0, 28)
	_plugins.set_column_expand(1, false)
	_plugins.set_column_custom_minimum_width(1, 30)
	_plugins.set_column_expand(2, true)
	_plugins.item_selected.connect(_inspect_selection)
	_plugins.item_edited.connect(_inspect_toggled)
	_show_plugin(null)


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
