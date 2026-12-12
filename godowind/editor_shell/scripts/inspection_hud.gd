extends CanvasLayer

var _panel: PanelContainer
var _title: Label
var _stats: Label
var _script: Label
var _action: Label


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
	_panel.set_anchors_and_offsets_preset(Control.PRESET_CENTER)
	_panel.offset_left = -150
	_panel.offset_right = 150
	_panel.offset_top = 24
	var style := preload("res://themes/menu_panel.tres").duplicate() as StyleBoxFlat
	style.content_margin_top = 9
	style.content_margin_bottom = 9
	_panel.add_theme_stylebox_override("panel", style)
	add_child(_panel)

	var rows := VBoxContainer.new()
	rows.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_panel.add_child(rows)
	_title = _add_row(rows, Color(1.0, 0.94, 0.78), 19)
	_stats = _add_row(rows, Color(0.88, 0.84, 0.77), 14)
	_script = _add_row(rows, Color(0.88, 0.84, 0.77), 14)
	_action = _add_row(rows, Color(0.82, 0.74, 0.60), 14)
	hide()


func show_target(walking: bool, target: Dictionary, action: String = "") -> void:
	visible = walking
	_panel.visible = walking and not str(target.get("name", "")).is_empty()
	if not _panel.visible:
		return
	_title.text = str(target.get("name", ""))
	_stats.visible = target.has("weight") and target.has("value")
	if _stats.visible:
		var weight := "%.2f" % float(target["weight"])
		weight = weight.rstrip("0").rstrip(".")
		_stats.text = "Weight  %s     Value  %d" % [weight, roundi(float(target["value"]))]
	var script_id := str(target.get("script", ""))
	_script.visible = not script_id.is_empty()
	if _script.visible:
		_script.text = "%s script  %s" % [target.get("script_origin", "Attached"), script_id]
	_action.visible = not action.is_empty()
	_action.text = action


func _add_row(rows: VBoxContainer, color: Color, size: int) -> Label:
	var label := Label.new()
	label.mouse_filter = Control.MOUSE_FILTER_IGNORE
	label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	label.add_theme_font_size_override("font_size", size)
	label.add_theme_color_override("font_color", color)
	rows.add_child(label)
	return label
