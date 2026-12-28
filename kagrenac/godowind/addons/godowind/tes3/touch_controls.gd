extends CanvasLayer
class_name TES3TouchControls

const TOUCH_DEBUG_ICON = preload("res://icons/touch_debug.svg")
const TOUCH_USE_ICON = preload("res://icons/touch_use.svg")
const TOUCH_JUMP_ICON = preload("res://icons/touch_jump.svg")
const TOUCH_ATTACK_ICON = preload("res://icons/touch_attack.svg")
const TOUCH_CAST_ICON = preload("res://icons/touch_cast.svg")

const MOVE_STICK_SIZE := Vector2(150.0, 150.0)
const MOVE_STICK_MARGIN := 30.0

signal movement_changed(value: Vector2)
signal look_changed(delta: Vector2)
signal jump_pressed
signal jump_released
signal dive_pressed
signal dive_released
signal use_pressed
signal attack_pressed
signal cast_pressed
signal debug_pressed
signal unlock_pressed
signal free_camera_exit_requested
signal free_camera_vertical_changed(value: float)

var _root: Control
var _map_control: Control
var _stick_base: Panel
var _stick_knob: Panel
var _jump_button: Button
var _dive_button: Button
var _use_button: Button
var _attack_button: Button
var _cast_button: Button
var _debug_button: Button
var _unlock_button: Button
var _free_camera_exit_button: Button
var _ascend_button: Button
var _descend_button: Button
var _button_touches: Dictionary = {}
var _stick_touch := -1
var _look_touch := -1
var _stick_origin := Vector2.ZERO
var _device_has_touch := false
var _free_camera_mode := false
var _debug_mode := false
var _swimming_mode := false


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
	if _device_has_touch:
		_debug_button.icon = TOUCH_DEBUG_ICON
		_use_button.icon = TOUCH_USE_ICON
		_jump_button.icon = TOUCH_JUMP_ICON
		_attack_button.icon = TOUCH_ATTACK_ICON
		_cast_button.icon = TOUCH_CAST_ICON
		for button in _all_buttons():
			button.mouse_filter = Control.MOUSE_FILTER_IGNORE
			button.icon_alignment = HORIZONTAL_ALIGNMENT_CENTER
			button.vertical_icon_alignment = VERTICAL_ALIGNMENT_CENTER
			button.add_theme_font_size_override("font_size", 12)
			button.add_theme_constant_override("icon_max_width", 34)
	_root.visible = false


func set_gameplay_active(active: bool) -> void:
	var should_show := _device_has_touch and active
	if _root.visible == should_show:
		return
	_root.visible = should_show
	if not should_show:
		for button in _button_touches.values():
			if is_instance_valid(button):
				_handle_button_up(button)
				button.set_pressed_no_signal(false)
		_button_touches.clear()
		_stick_touch = -1
		_look_touch = -1
		_set_stick_home()
		_stick_knob.position = Vector2(36, 36)
		movement_changed.emit(Vector2.ZERO)
		jump_released.emit()
		free_camera_vertical_changed.emit(0.0)


func set_map_control(control: Control) -> void:
	_map_control = control


func set_equipped_action_icons(weapon_icon: Texture2D, magic_icon: Texture2D, magic_name: String = "spell") -> void:
	if weapon_icon != null:
		_attack_button.icon = weapon_icon
		_attack_button.tooltip_text = "Attack with equipped weapon"
	if magic_icon != null:
		_cast_button.icon = magic_icon
		_cast_button.tooltip_text = "Use equipped %s or enchantment" % magic_name


func _build_stick() -> void:
	_stick_base = Panel.new()
	_stick_base.name = "MoveStickBase"
	_stick_base.set_anchors_preset(Control.PRESET_BOTTOM_LEFT)
	_set_stick_home()
	_stick_base.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_stick_base.add_theme_stylebox_override("panel", _button_style(Color("#211b16d8"), Color("#a78d59"), 48))
	_root.add_child(_stick_base)
	_stick_knob = Panel.new()
	_stick_knob.name = "MoveStickKnob"
	_stick_knob.position = Vector2(36, 36)
	_stick_knob.size = Vector2(78, 78)
	_stick_knob.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_stick_knob.add_theme_stylebox_override("panel", _button_style(Color("#655333e8"), Color("#e2ca8c"), 42))
	_stick_base.add_child(_stick_knob)


func _build_buttons() -> void:
	_debug_button = _button("Debug", Vector2(70, 76), Vector2(158, 134), Control.PRESET_TOP_LEFT)
	_debug_button.tooltip_text = "Toggle runtime diagnostics"
	_debug_button.pressed.connect(debug_pressed.emit)
	_unlock_button = _button("Unlock", Vector2(30, 170), Vector2(130, 230), Control.PRESET_TOP_LEFT)
	_unlock_button.visible = false
	_unlock_button.pressed.connect(unlock_pressed.emit)
	_use_button = _button("Use", Vector2(-178, -132), Vector2(-88, -42), Control.PRESET_BOTTOM_RIGHT)
	_use_button.pressed.connect(use_pressed.emit)
	_jump_button = _button("Jump", Vector2(-94, -232), Vector2(-18, -142), Control.PRESET_BOTTOM_RIGHT)
	_jump_button.tooltip_text = "Jump"
	_dive_button = _button("Dive", Vector2(-178, -232), Vector2(-102, -142), Control.PRESET_BOTTOM_RIGHT)
	_dive_button.tooltip_text = "Dive underwater"
	_dive_button.visible = false
	_dive_button.button_down.connect(dive_pressed.emit)
	_dive_button.button_up.connect(dive_released.emit)
	_attack_button = _button("Attack", Vector2(-280, -132), Vector2(-190, -42), Control.PRESET_BOTTOM_RIGHT)
	_attack_button.tooltip_text = "Attack with equipped weapon"
	_cast_button = _button("Cast", Vector2(-280, -232), Vector2(-190, -142), Control.PRESET_BOTTOM_RIGHT)
	_cast_button.tooltip_text = "Cast equipped spell or enchantment"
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
	button.add_theme_stylebox_override("normal", _button_style(Color("#211b16dc"), Color("#a78d59"), 18))
	button.add_theme_stylebox_override("hover", _button_style(Color("#463823e8"), Color("#d1b777"), 18))
	button.add_theme_stylebox_override("pressed", _button_style(Color("#5a482dee"), Color("#f0d48e"), 18))
	_root.add_child(button)
	return button


func set_free_camera_mode(enabled: bool) -> void:
	if _free_camera_mode == enabled:
		return
	_free_camera_mode = enabled
	_free_camera_exit_button.visible = enabled
	_ascend_button.visible = enabled
	_descend_button.visible = enabled
	_use_button.visible = not enabled
	_jump_button.visible = not enabled
	_attack_button.visible = not enabled
	_cast_button.visible = not enabled
	_unlock_button.visible = _debug_mode and not enabled
	_refresh_swim_buttons()
	if enabled:
		jump_released.emit()
	if not enabled:
		free_camera_vertical_changed.emit(0.0)


func set_debug_mode(enabled: bool) -> void:
	_debug_mode = enabled
	_unlock_button.visible = enabled and not _free_camera_mode


func set_swimming_mode(enabled: bool) -> void:
	_swimming_mode = enabled
	_refresh_swim_buttons()


func _refresh_swim_buttons() -> void:
	if _dive_button == null or _jump_button == null:
		return
	_dive_button.visible = _swimming_mode and not _free_camera_mode and _root.visible
	_jump_button.text = "Ascend" if _swimming_mode else "Jump"
	_jump_button.tooltip_text = "Swim upward" if _swimming_mode else "Jump"


func _input(event: InputEvent) -> void:
	if not _root.visible:
		return
	if event is InputEventScreenTouch:
		var touch := event as InputEventScreenTouch
		if touch.pressed:
			if _map_control != null and _map_control.visible and _map_control.get_global_rect().has_point(touch.position):
				return
			var action_button := _button_at(touch.position)
			if action_button != null:
				_button_touches[touch.index] = action_button
				action_button.set_pressed_no_signal(true)
				_handle_button_down(action_button)
				get_viewport().set_input_as_handled()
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
			if _button_touches.has(touch.index):
				var action_button := _button_touches[touch.index] as Button
				_button_touches.erase(touch.index)
				if is_instance_valid(action_button):
					action_button.set_pressed_no_signal(false)
					_handle_button_up(action_button)
				get_viewport().set_input_as_handled()
				return
			if touch.index == _stick_touch:
				_stick_touch = -1
				_set_stick_home()
				_stick_knob.position = Vector2(36, 36)
				movement_changed.emit(Vector2.ZERO)
			if touch.index == _look_touch:
				_look_touch = -1
	elif event is InputEventScreenDrag:
		var drag := event as InputEventScreenDrag
		if _button_touches.has(drag.index):
			get_viewport().set_input_as_handled()
		elif drag.index == _stick_touch:
			_update_stick(drag.position)
		elif drag.index == _look_touch:
			look_changed.emit(drag.relative)


func _button_at(point: Vector2) -> Button:
	for button in _all_buttons():
		if button.visible and button.get_global_rect().has_point(point):
			return button
	return null


func _all_buttons() -> Array[Button]:
	return [_debug_button, _use_button, _jump_button, _attack_button, _cast_button,
		_dive_button, _unlock_button, _free_camera_exit_button, _ascend_button, _descend_button]


func _handle_button_down(button: Button) -> void:
	match button.name:
		"Jump": jump_pressed.emit()
		"Dive": dive_pressed.emit()
		"Use": use_pressed.emit()
		"Attack": attack_pressed.emit()
		"Cast": cast_pressed.emit()
		"Debug": debug_pressed.emit()
		"Unlock": unlock_pressed.emit()
		"ExitCam": free_camera_exit_requested.emit()
		"Up": free_camera_vertical_changed.emit(1.0)
		"Down": free_camera_vertical_changed.emit(-1.0)


func _handle_button_up(button: Button) -> void:
	match button.name:
		"Jump": jump_released.emit()
		"Dive": dive_released.emit()
		"Up", "Down": free_camera_vertical_changed.emit(0.0)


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


func _button_style(background: Color, border: Color, radius: int = 5) -> StyleBoxFlat:
	var style := StyleBoxFlat.new()
	style.bg_color = background
	style.border_color = border
	style.set_border_width_all(2)
	style.set_corner_radius_all(radius)
	style.content_margin_left = 8
	style.content_margin_right = 8
	style.content_margin_top = 5
	style.content_margin_bottom = 5
	return style
