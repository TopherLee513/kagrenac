extends CanvasLayer
class_name TES3TouchControls

signal movement_changed(value: Vector2)
signal look_changed(delta: Vector2)
signal jump_pressed
signal jump_released
signal use_pressed
signal pause_pressed
signal debug_pressed

var _root: Control
var _stick_base: Panel
var _stick_knob: Panel
var _jump_button: Button
var _use_button: Button
var _pause_button: Button
var _debug_button: Button
var _stick_touch := -1
var _look_touch := -1
var _stick_origin := Vector2.ZERO
var _device_has_touch := false


func _ready() -> void:
	name = "TouchControls"
	layer = 25
	process_mode = Node.PROCESS_MODE_ALWAYS
	_root = Control.new()
	_root.name = "TouchControlsRoot"
	_root.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_root.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(_root)
	_build_stick()
	_build_buttons()
	_device_has_touch = OS.has_feature("mobile") or DisplayServer.is_touchscreen_available()
	_root.visible = false


func set_gameplay_active(active: bool) -> void:
	var should_show := _device_has_touch and active
	if _root.visible == should_show:
		return
	_root.visible = should_show
	if not should_show:
		_stick_touch = -1
		_look_touch = -1
		_stick_knob.position = _stick_base.position + Vector2(36, 36)
		movement_changed.emit(Vector2.ZERO)


func _build_stick() -> void:
	_stick_base = Panel.new()
	_stick_base.name = "MoveStickBase"
	_stick_base.set_anchors_preset(Control.PRESET_BOTTOM_LEFT)
	_stick_base.position = Vector2(30, -190)
	_stick_base.size = Vector2(150, 150)
	_stick_base.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_stick_base.modulate = Color(0.8, 0.76, 0.68, 0.34)
	_root.add_child(_stick_base)
	_stick_knob = Panel.new()
	_stick_knob.name = "MoveStickKnob"
	_stick_knob.position = Vector2(36, 36)
	_stick_knob.size = Vector2(78, 78)
	_stick_knob.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_stick_knob.modulate = Color(0.96, 0.87, 0.68, 0.62)
	_stick_base.add_child(_stick_knob)


func _build_buttons() -> void:
	_pause_button = _button("Ⅱ", Vector2(-72, 20), Vector2(-18, 74), Control.PRESET_TOP_RIGHT)
	_pause_button.pressed.connect(pause_pressed.emit)
	_debug_button = _button("Dbg", Vector2(-132, 20), Vector2(-78, 74), Control.PRESET_TOP_RIGHT)
	_debug_button.tooltip_text = "Toggle runtime diagnostics"
	_debug_button.pressed.connect(debug_pressed.emit)
	_use_button = _button("Use", Vector2(-178, -132), Vector2(-88, -42), Control.PRESET_BOTTOM_RIGHT)
	_use_button.pressed.connect(use_pressed.emit)
	_jump_button = _button("Jump", Vector2(-94, -232), Vector2(-18, -142), Control.PRESET_BOTTOM_RIGHT)
	_jump_button.button_down.connect(jump_pressed.emit)
	_jump_button.button_up.connect(jump_released.emit)


func _button(caption: String, top_left: Vector2, bottom_right: Vector2, preset: Control.LayoutPreset) -> Button:
	var button := Button.new()
	button.name = caption.replace(" ", "")
	button.text = caption
	button.focus_mode = Control.FOCUS_NONE
	button.custom_minimum_size = Vector2(86, 72)
	button.set_anchors_preset(preset)
	button.offset_left = top_left.x
	button.offset_top = top_left.y
	button.offset_right = bottom_right.x
	button.offset_bottom = bottom_right.y
	button.add_theme_font_size_override("font_size", 19)
	button.modulate = Color(1, 1, 1, 0.78)
	_root.add_child(button)
	return button


func _input(event: InputEvent) -> void:
	if not _root.visible:
		return
	if event is InputEventScreenTouch:
		var touch := event as InputEventScreenTouch
		if touch.pressed:
			if _is_over_button(touch.position):
				return
			if touch.position.x < get_viewport().get_visible_rect().size.x * 0.46 and _stick_touch < 0:
				_stick_touch = touch.index
				_stick_origin = _stick_base.get_global_rect().get_center()
				_update_stick(touch.position)
			else:
				_look_touch = touch.index
		else:
			if touch.index == _stick_touch:
				_stick_touch = -1
				_stick_knob.position = Vector2(36, 36)
				movement_changed.emit(Vector2.ZERO)
			if touch.index == _look_touch:
				_look_touch = -1
	elif event is InputEventScreenDrag:
		var drag := event as InputEventScreenDrag
		if drag.index == _stick_touch:
			_update_stick(drag.position)
		elif drag.index == _look_touch:
			look_changed.emit(drag.relative)


func _is_over_button(point: Vector2) -> bool:
	return _pause_button.get_global_rect().has_point(point) \
		or _debug_button.get_global_rect().has_point(point) \
		or _use_button.get_global_rect().has_point(point) \
		or _jump_button.get_global_rect().has_point(point)


func _update_stick(point: Vector2) -> void:
	var delta := point - _stick_origin
	var radius := 58.0
	if delta.length() > radius:
		delta = delta.normalized() * radius
	_stick_knob.position = Vector2(36, 36) + delta
	movement_changed.emit(Vector2(delta.x / radius, -delta.y / radius).limit_length(1.0))
