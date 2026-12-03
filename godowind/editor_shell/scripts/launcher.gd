extends Control

@onready var status_label: Label = %Status
@onready var install_path_edit: LineEdit = %InstallPath
@onready var game_choice: OptionButton = %GameChoice
@onready var grid_x_edit: LineEdit = %GridX
@onready var grid_y_edit: LineEdit = %GridY
@onready var radius_box: SpinBox = %Radius
@onready var browse_button: Button = %Browse
@onready var scan_button: Button = %RefreshPlugins
@onready var start_button: Button = %Start
@onready var preview_button: Button = %ShowTerrain
@onready var options_button: Button = %Options
@onready var exit_button: Button = %Exit

@onready var _plugins: Tree = %PluginList
@onready var _title: Label = %PluginTitle
@onready var _metadata: Label = %PluginMetadata
@onready var _description: Label = %PluginDescription
@onready var _masters_heading: Label = %MastersHeading
@onready var _masters: Label = %PluginMasters


func _ready() -> void:
	radius_box.get_line_edit().add_theme_constant_override("minimum_character_width", 2)
	_plugins.set_column_expand(0, false)
	_plugins.set_column_custom_minimum_width(0, 31)
	_plugins.set_column_expand(1, true)
	_plugins.item_selected.connect(_inspect_selection)
	_plugins.item_edited.connect(_inspect_toggled)
	_show_plugin(null)


func populate_plugins(files: PackedStringArray, enabled: PackedStringArray, headers: Dictionary) -> void:
	var previous := _plugins.get_selected()
	var previous_name := previous.get_text(1) if previous != null else ""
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
		item.set_text(1, file)
		item.set_metadata(1, headers.get(file, {}))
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
			selected.append(item.get_text(1))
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
	_metadata.hide()
	_masters_heading.hide()
	_masters.hide()
	if item == null:
		_title.text = "No plugin selected"
		_description.text = "Choose a plugin file to inspect its header."
		return
	_title.text = item.get_text(1)
	var header: Dictionary = item.get_metadata(1)
	if not bool(header.get("readable", false)):
		_description.text = str(header.get("error", "Plugin header is unavailable."))
		return

	var author := str(header.get("author", "")).strip_edges()
	var kind := "Master" if bool(header.get("is_master", false)) else "Plugin"
	_metadata.text = "%s · v%s\n%s records\nAuthor  %s" % [
		kind, str(header.get("version", 0.0)), str(header.get("num_records", 0)),
		author if not author.is_empty() else "Unknown"]
	_metadata.show()
	var description := str(header.get("description", "")).strip_edges()
	_description.text = description if not description.is_empty() else "No description provided."
	var masters := PackedStringArray()
	for master in header.get("masters", []):
		masters.append(str(master.get("name", "")))
	_masters.text = "\n".join(masters) if not masters.is_empty() else "None"
	_masters_heading.show()
	_masters.show()
