extends CanvasLayer
class_name TES3TouchControls

const MOVE_STICK_SIZE := Vector2(150.0, 150.0)
const MOVE_STICK_MARGIN := 30.0

signal movement_changed(value: Vector2)
signal look_changed(delta: Vector2)
signal jump_pressed
signal jump_released
signal use_pressed
signal pause_pressed
signal inventory_requested
signal player_requested
signal debug_pressed
signal unlock_pressed
signal free_camera_exit_requested
signal free_camera_vertical_changed(value: float)

var _root: Control
var _map_control: Control
var _stick_base: Panel
var _stick_knob: Panel
var _jump_button: Button
var _use_button: Button
var _pause_button: Button
var _inventory_button: Button
var _player_button: Button
var _debug_button: Button
var _unlock_button: Button
var _free_camera_exit_button: Button
var _ascend_button: Button
var _descend_button: Button
var _stick_touch := -1
var _look_touch := -1
var _stick_origin := Vector2.ZERO
var _device_has_touch := false
var _free_camera_mode := false
var _debug_mode := false


func _ready() -> void:
	name = "TouchControls"
	layer = 25
	process_mode = Node.PROCESS_MODE_ALWAYS
	_root = Control.new()
	_root.name = "TouchControlsRoot"
	_root.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_root.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(_root)
	_apply_morrowind_theme()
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
		_set_stick_home()
		_stick_knob.position = Vector2(36, 36)
		movement_changed.emit(Vector2.ZERO)
		jump_released.emit()
		free_camera_vertical_changed.emit(0.0)


func set_map_control(control: Control) -> void:
	_map_control = control


func _build_stick() -> void:
	_stick_base = Panel.new()
	_stick_base.name = "MoveStickBase"
	_stick_base.set_anchors_preset(Control.PRESET_BOTTOM_LEFT)
	_set_stick_home()
	_stick_base.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_stick_base.add_theme_stylebox_override("panel", _button_style(Color(0.12, 0.095, 0.065, 0.46), Color(0.65, 0.53, 0.32, 0.8)))
	_root.add_child(_stick_base)
	_stick_knob = Panel.new()
	_stick_knob.name = "MoveStickKnob"
	_stick_knob.position = Vector2(36, 36)
	_stick_knob.size = Vector2(78, 78)
	_stick_knob.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_stick_knob.add_theme_stylebox_override("panel", _button_style(Color(0.43, 0.34, 0.2, 0.74), Color(0.83, 0.7, 0.45, 0.9)))
	_stick_base.add_child(_stick_knob)


func _build_buttons() -> void:
	_pause_button = _button("Pause", Vector2(-358, 140), Vector2(-276, 198), Control.PRESET_TOP_RIGHT)
	_pause_button.pressed.connect(pause_pressed.emit)
	_debug_button = _button("Debug", Vector2(-272, 140), Vector2(-190, 198), Control.PRESET_TOP_RIGHT)
	_debug_button.tooltip_text = "Toggle runtime diagnostics"
	_debug_button.pressed.connect(debug_pressed.emit)
	_inventory_button = _button("Inventory", Vector2(-186, 140), Vector2(-86, 198), Control.PRESET_TOP_RIGHT)
	_inventory_button.pressed.connect(inventory_requested.emit)
	_player_button = _button("Player", Vector2(-82, 140), Vector2(-12, 198), Control.PRESET_TOP_RIGHT)
	_player_button.pressed.connect(player_requested.emit)
	_unlock_button = _button("Unlock", Vector2(30, 170), Vector2(130, 230), Control.PRESET_TOP_LEFT)
	_unlock_button.visible = false
	_unlock_button.pressed.connect(unlock_pressed.emit)
	_use_button = _button("Use", Vector2(-178, -132), Vector2(-88, -42), Control.PRESET_BOTTOM_RIGHT)
	_use_button.pressed.connect(use_pressed.emit)
	_jump_button = _button("Jump", Vector2(-94, -232), Vector2(-18, -142), Control.PRESET_BOTTOM_RIGHT)
	_jump_button.button_down.connect(jump_pressed.emit)
	_jump_button.button_up.connect(jump_released.emit)
	_free_camera_exit_button = _button("Exit Cam", Vector2(-148, 88), Vector2(-18, 142), Control.PRESET_TOP_RIGHT)
	_free_camera_exit_button.visible = false
	_free_camera_exit_button.pressed.connect(free_camera_exit_requested.emit)
	_ascend_button = _button("Up", Vector2(-104, -336), Vector2(-18, -282), Control.PRESET_BOTTOM_RIGHT)
	_ascend_button.visible = false
	_ascend_button.button_down.connect(func() -> void: free_camera_vertical_changed.emit(1.0))
	_ascend_button.button_up.connect(func() -> void: free_camera_vertical_changed.emit(0.0))
	_descend_button = _button("Down", Vector2(-104, -274), Vector2(-18, -220), Control.PRESET_BOTTOM_RIGHT)
	_descend_button.visible = false
	_descend_button.button_down.connect(func() -> void: free_camera_vertical_changed.emit(-1.0))
	_descend_button.button_up.connect(func() -> void: free_camera_vertical_changed.emit(0.0))


func _button(caption: String, top_left: Vector2, bottom_right: Vector2, preset: Control.LayoutPreset) -> Button:
	var button := Button.new()
	button.name = caption.replace(" ", "")
	button.text = caption
	button.focus_mode = Control.FOCUS_NONE
	button.custom_minimum_size = Vector2(72, 58)
	button.set_anchors_preset(preset)
	button.offset_left = top_left.x
	button.offset_top = top_left.y
	button.offset_right = bottom_right.x
	button.offset_bottom = bottom_right.y
	button.add_theme_font_size_override("font_size", 19)
	button.add_theme_color_override("font_color", Color("#e7d6ad"))
	button.add_theme_color_override("font_hover_color", Color("#fff0c9"))
	button.add_theme_color_override("font_pressed_color", Color("#d1ba82"))
	button.add_theme_stylebox_override("normal", _button_style(Color("#30271d"), Color("#988052")))
	button.add_theme_stylebox_override("hover", _button_style(Color("#463823"), Color("#c1a66b")))
	button.add_theme_stylebox_override("pressed", _button_style(Color("#5a482d"), Color("#d0b677")))
	_root.add_child(button)
	return button


func set_free_camera_mode(enabled: bool) -> void:
	if _free_camera_mode == enabled:
		return
	_free_camera_mode = enabled
	_free_camera_exit_button.visible = enabled
	_ascend_button.visible = enabled
	_descend_button.visible = enabled
	_inventory_button.visible = not enabled
	_player_button.visible = not enabled
	_use_button.visible = not enabled
	_jump_button.visible = not enabled
	_unlock_button.visible = _debug_mode and not enabled
	if enabled:
		jump_released.emit()
	if not enabled:
		free_camera_vertical_changed.emit(0.0)


func set_debug_mode(enabled: bool) -> void:
	_debug_mode = enabled
	_unlock_button.visible = enabled and not _free_camera_mode


func _input(event: InputEvent) -> void:
	if not _root.visible:
		return
	if event is InputEventScreenTouch:
		var touch := event as InputEventScreenTouch
		if touch.pressed:
			if _map_control != null and _map_control.visible and _map_control.get_global_rect().has_point(touch.position):
				return
			if _is_over_button(touch.position):
				return
			if touch.position.x < get_viewport().get_visible_rect().size.x * 0.5 and _stick_touch < 0:
				_stick_touch = touch.index
				# Use a floating stick so movement can start anywhere in the left
				# half of a phone screen, including when the thumb rests off the UI.
				var view_size := get_viewport().get_visible_rect().size
				var half_size := _stick_base.size * 0.5
				_stick_origin = Vector2(
					clampf(touch.position.x, half_size.x, view_size.x * 0.5 - half_size.x),
					clampf(touch.position.y, half_size.y, view_size.y - half_size.y)
				)
				var origin_in_root := _root.get_global_transform_with_canvas().affine_inverse() * _stick_origin
				_stick_base.position = origin_in_root - half_size
				_update_stick(touch.position)
			elif _look_touch < 0:
				_look_touch = touch.index
		else:
			if touch.index == _stick_touch:
				_stick_touch = -1
				_set_stick_home()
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
	for button in [_pause_button, _debug_button, _use_button, _jump_button,
		_inventory_button, _player_button, _unlock_button, _free_camera_exit_button, _ascend_button, _descend_button]:
		if button.visible and button.get_global_rect().has_point(point):
			return true
	return false


func _update_stick(point: Vector2) -> void:
	var delta := point - _stick_origin
	var radius := minf(_stick_base.size.x, _stick_base.size.y) * 0.39
	if delta.length() > radius:
		delta = delta.normalized() * radius
	_stick_knob.position = Vector2(36, 36) + delta
	# Match Input.get_vector: up/forward is negative Y, right is positive X.
	var movement := Vector2(delta.x / radius, delta.y / radius).limit_length(1.0)
	var deadzone := 0.12
	if movement.length() <= deadzone:
		movement = Vector2.ZERO
	else:
		movement = movement.normalized() * ((movement.length() - deadzone) / (1.0 - deadzone))
	movement_changed.emit(movement)


func _set_stick_home() -> void:
	_stick_base.offset_left = MOVE_STICK_MARGIN
	_stick_base.offset_top = -MOVE_STICK_SIZE.y - MOVE_STICK_MARGIN
	_stick_base.offset_right = MOVE_STICK_SIZE.x + MOVE_STICK_MARGIN
	_stick_base.offset_bottom = -MOVE_STICK_MARGIN


func _apply_morrowind_theme() -> void:
	# TES3 palette: aged parchment lettering over dark ash wood and brass trim.
	var theme := Theme.new()
	theme.set_color("font_color", "Label", Color("#e7d6ad"))
	_root.theme = theme


func _button_style(background: Color, border: Color) -> StyleBoxFlat:
	var style := StyleBoxFlat.new()
	style.bg_color = background
	style.border_color = border
	style.set_border_width_all(2)
	style.set_corner_radius_all(5)
	style.content_margin_left = 8
	style.content_margin_right = 8
	style.content_margin_top = 5
	style.content_margin_bottom = 5
	return style
