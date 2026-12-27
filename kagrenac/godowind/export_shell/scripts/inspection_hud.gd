extends CanvasLayer

const ITEM_FALLBACK_ICON = preload("res://icons/touch_inventory.svg")
const INSPECTABLE_KINDS := ["item", "container", "actor", "creature", "door", "activator"]

var _panel: PanelContainer
var _title: Label
var _icon: TextureRect
var _stats: Label
var _debug_details: Label
var _action: Label
var _rows: VBoxContainer
var _last_icon_id := ""
var _last_icon_path := ""


func _ready() -> void:
	layer = 11
	var crosshair := Label.new()
	crosshair.mouse_filter = Control.MOUSE_FILTER_IGNORE
	crosshair.set_anchors_and_offsets_preset(Control.PRESET_CENTER)
	crosshair.offset_left = -10
	crosshair.offset_top = -10
	crosshair.offset_right = 10
	crosshair.offset_bottom = 10
	crosshair.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	crosshair.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	crosshair.add_theme_font_size_override("font_size", 15)
	crosshair.add_theme_color_override("font_outline_color", Color(0, 0, 0, 0.9))
	crosshair.add_theme_constant_override("outline_size", 4)
	crosshair.text = "+"
	add_child(crosshair)

	_panel = PanelContainer.new()
	_panel.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_panel.set_anchors_and_offsets_preset(Control.PRESET_TOP_LEFT)
	var style := preload("res://themes/menu_panel.tres").duplicate() as StyleBoxFlat
	style.content_margin_left = 12
	style.content_margin_right = 12
	style.content_margin_top = 8
	style.content_margin_bottom = 8
	_panel.add_theme_stylebox_override("panel", style)
	add_child(_panel)

	_rows = VBoxContainer.new()
	_rows.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_rows.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_rows.add_theme_constant_override("separation", 3)
	_panel.add_child(_rows)
	var heading := HBoxContainer.new()
	heading.alignment = BoxContainer.ALIGNMENT_CENTER
	heading.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	heading.add_theme_constant_override("separation", 8)
	_rows.add_child(heading)
	_icon = TextureRect.new()
	_icon.custom_minimum_size = Vector2(30, 30)
	_icon.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	_icon.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
	_icon.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_icon.hide()
	heading.add_child(_icon)
	_title = _add_row(heading, Color(1.0, 0.94, 0.78), 18)
	_stats = _add_row(_rows, Color(0.88, 0.84, 0.77), 13)
	_debug_details = _add_row(_rows, Color(0.7, 0.8, 0.84), 11)
	_action = _add_row(_rows, Color(0.82, 0.74, 0.60), 13)
	hide()


func show_target(walking: bool, target: Dictionary, action: String = "",
		debug_view: bool = false, runtime: Node = null) -> void:
	visible = walking
	var kind := str(target.get("kind", "")).to_lower()
	_panel.visible = walking and INSPECTABLE_KINDS.has(kind) \
		and not str(target.get("name", "")).strip_edges().is_empty()
	if not _panel.visible:
		return
	_title.text = str(target.get("name", ""))
	_title.add_theme_color_override("font_color", Color(1.0, 0.36, 0.31) \
		if bool(target.get("owned_by_other", false)) else Color(1.0, 0.94, 0.78))
	var is_item := kind == "item"
	_icon.visible = is_item
	if is_item:
		_update_icon(str(target.get("id", "")), str(target.get("icon_path", "")), runtime)
	_stats.visible = is_item and (target.has("weight") or target.has("value"))
	if bool(target.get("locked", false)):
		_stats.visible = true
	if _stats.visible:
		var parts := PackedStringArray()
		if target.has("weight"):
			var weight := ("%.2f" % float(target["weight"])).rstrip("0").rstrip(".")
			parts.append("Weight  %s" % weight)
		if target.has("value"):
			parts.append("Value  %d" % roundi(float(target["value"])))
		if bool(target.get("locked", false)):
			parts.append("Lock  %d" % int(target.get("lock_level", 0)))
		_stats.text = "     ".join(parts)
	_debug_details.visible = debug_view
	if debug_view:
		var details := PackedStringArray()
		if not str(target.get("id", "")).is_empty(): details.append("ID: %s" % target["id"])
		if not str(target.get("owner", "")).is_empty(): details.append("Owner: %s" % target["owner"])
		if not str(target.get("script", "")).is_empty():
			details.append("%s script: %s" % [target.get("script_origin", "Attached"), target["script"]])
		if bool(target.get("locked", false)): details.append("Lock level: %d" % int(target.get("lock_level", 0)))
		if not str(target.get("source_plugin", "")).is_empty(): details.append("Plugin: %s" % target["source_plugin"])
		_debug_details.text = "  ·  ".join(details)
	_action.visible = not action.is_empty()
	_action.text = action
	call_deferred("_layout_panel")


func _layout_panel() -> void:
	if not is_instance_valid(_panel) or not _panel.visible:
		return
	var viewport_size := get_viewport().get_visible_rect().size
	var panel_width := maxf(1.0, minf(420.0, viewport_size.x - 24.0))
	_panel.custom_minimum_size = Vector2(panel_width, 0.0)
	_panel.size = Vector2(panel_width, 0.0)
	_panel.reset_size()
	var panel_height := _panel.size.y
	var panel_x := (viewport_size.x - panel_width) * 0.5
	var panel_y := viewport_size.y * 0.5 + 28.0
	if panel_y + panel_height > viewport_size.y - 12.0:
		panel_y = maxf(12.0, viewport_size.y * 0.5 - panel_height - 28.0)
	_panel.position = Vector2(panel_x, panel_y)


func _update_icon(item_id: String, icon_path: String, runtime: Node) -> void:
	if item_id == _last_icon_id and icon_path == _last_icon_path:
		return
	_last_icon_id = item_id
	_last_icon_path = icon_path
	var image: Image
	if runtime != null and not icon_path.is_empty() and runtime.has_method("load_asset_image"):
		image = runtime.load_asset_image(icon_path)
	if (image == null or image.is_empty()) and runtime != null and runtime.has_method("load_item_icon") and not item_id.is_empty():
		image = runtime.load_item_icon(item_id)
	if image != null and not image.is_empty():
		_icon.texture = ImageTexture.create_from_image(image)
	else:
		_icon.texture = ITEM_FALLBACK_ICON


func _add_row(parent: Control, color: Color, size: int) -> Label:
	var label := Label.new()
	label.mouse_filter = Control.MOUSE_FILTER_IGNORE
	label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	label.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	label.add_theme_font_size_override("font_size", size)
	label.add_theme_color_override("font_color", color)
	parent.add_child(label)
	return label
