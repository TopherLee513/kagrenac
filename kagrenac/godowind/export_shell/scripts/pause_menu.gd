extends CanvasLayer
class_name GodowindPauseMenu

signal resume_requested
signal new_game_requested
signal save_game_requested
signal load_game_requested
signal inventory_requested
signal player_requested
signal spells_requested
signal main_menu_requested
signal launcher_requested
signal options_requested
signal debug_markers_requested
signal free_camera_requested
signal hud_toggle_requested
signal bake_cell_requested
signal debug_weather_requested
signal debug_weather_selected(weather_id: int)
signal wait_requested(hours: float)
signal wait_until_time_requested(hour: float)
signal quit_requested

var _panel: PanelContainer
var _heading: Label
var _buttons: VBoxContainer
var _debug_options: VBoxContainer
var _wait_options: VBoxContainer
var _debug_output: TextEdit
var _message: Label
var _wait_hours: HSlider
var _wait_value: Label
var _weather_selector: OptionButton
var _debug_visible := false


func _ready() -> void:
	name = "PauseMenu"
	process_mode = Node.PROCESS_MODE_ALWAYS
	layer = 30
	var backdrop := ColorRect.new()
	backdrop.color = Color(0.015, 0.02, 0.025, 0.78)
	backdrop.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	backdrop.mouse_filter = Control.MOUSE_FILTER_STOP
	add_child(backdrop)
	_panel = PanelContainer.new()
	_panel.theme = preload("res://themes/launcher_theme.tres")
	_panel.add_theme_stylebox_override("panel", preload("res://themes/menu_panel.tres"))
	_panel.set_anchors_preset(Control.PRESET_CENTER)
	var viewport_size := get_viewport().get_visible_rect().size
	var panel_width := minf(420.0, viewport_size.x - 32.0)
	var panel_height := minf(580.0, viewport_size.y - 32.0)
	_panel.offset_left = -panel_width * 0.5
	_panel.offset_right = panel_width * 0.5
	_panel.offset_top = -panel_height * 0.5
	_panel.offset_bottom = panel_height * 0.5
	backdrop.add_child(_panel)
	var content := VBoxContainer.new()
	content.add_theme_constant_override("separation", 8)
	_panel.add_child(content)
	_heading = Label.new()
	_heading.text = "Paused"
	_heading.theme_type_variation = &"PanelHeading"
	_heading.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	content.add_child(_heading)
	_buttons = VBoxContainer.new()
	_buttons.add_theme_constant_override("separation", 4)
	content.add_child(_buttons)
	_add_button("Resume", resume_requested.emit)
	_add_button("New Game", new_game_requested.emit)
	_add_button("Save Game", save_game_requested.emit)
	_add_button("Load Game", load_game_requested.emit)
	_add_button("Wait…", _show_wait_options)
	_add_button("Inventory", inventory_requested.emit)
	_add_button("Player", player_requested.emit)
	_add_button("Spells", spells_requested.emit)
	_add_separator()
	_add_button("Main Menu", main_menu_requested.emit)
	_add_button("Launcher", launcher_requested.emit)
	_add_button("Options", options_requested.emit)
	_add_separator()
	_add_button("Debug Options", _show_debug_options)
	_add_button("Quit", quit_requested.emit)
	_debug_options = VBoxContainer.new()
	_debug_options.add_theme_constant_override("separation", 5)
	_debug_options.hide()
	content.add_child(_debug_options)
	_add_button_to(_debug_options, "Debug Markers: Off", debug_markers_requested.emit)
	_add_button_to(_debug_options, "FreeCam: Off", free_camera_requested.emit)
	_add_button_to(_debug_options, "HUD: On", hud_toggle_requested.emit)
	_add_button_to(_debug_options, "Bake Current Cell", bake_cell_requested.emit)
	_weather_selector = OptionButton.new()
	_weather_selector.name = "DebugWeatherSelector"
	var weather_heading := Label.new()
	weather_heading.text = "Test weather (Debug View)"
	_debug_options.add_child(weather_heading)
	for weather_name in ["Clear", "Cloudy", "Fog", "Overcast", "Rain", "Thunderstorm", "Ashstorm", "Blight", "Snow", "Blizzard"]:
		_weather_selector.add_item(weather_name)
	_weather_selector.item_selected.connect(func(index: int) -> void: debug_weather_selected.emit(index))
	_debug_options.add_child(_weather_selector)
	_add_button_to(_debug_options, "Debug Info", _toggle_debug)
	_add_button_to(_debug_options, "Back to Pause Menu", _show_main_menu)
	_wait_options = VBoxContainer.new()
	_wait_options.name = "WaitOptions"
	_wait_options.add_theme_constant_override("separation", 8)
	_wait_options.hide()
	content.add_child(_wait_options)
	var wait_description := Label.new()
	wait_description.text = "Choose how long to wait. The world clock and sky will advance."
	wait_description.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_wait_options.add_child(wait_description)
	_wait_value = Label.new()
	_wait_value.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_wait_value.text = "1 hour"
	_wait_options.add_child(_wait_value)
	_wait_hours = HSlider.new()
	_wait_hours.name = "WaitHours"
	_wait_hours.min_value = 1.0
	_wait_hours.max_value = 24.0
	_wait_hours.step = 1.0
	_wait_hours.value = 1.0
	_wait_hours.custom_minimum_size.y = 42.0
	_wait_hours.value_changed.connect(_update_wait_value)
	_wait_options.add_child(_wait_hours)
	_add_button_to(_wait_options, "Wait", _confirm_wait)
	_add_button_to(_wait_options, "Until Night (20:00)", _wait_until_night)
	_add_button_to(_wait_options, "Until Morning (06:00)", _wait_until_morning)
	_add_button_to(_wait_options, "Back", _show_main_menu)
	_message = Label.new()
	_message.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_message.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	content.add_child(_message)
	_debug_output = TextEdit.new()
	_debug_output.custom_minimum_size = Vector2(0, 110)
	_debug_output.editable = false
	_debug_output.wrap_mode = TextEdit.LINE_WRAPPING_BOUNDARY
	_debug_output.visible = false
	content.add_child(_debug_output)
	hide()


func open(debug_text: String = "") -> void:
	_debug_output.text = debug_text
	_message.text = ""
	_debug_visible = false
	_debug_output.visible = false
	_heading.text = "Paused"
	_buttons.show()
	_debug_options.hide()
	_wait_options.hide()
	show()
	_focus_first()


func close() -> void:
	hide()


func set_debug_text(text: String) -> void:
	_debug_output.text = text


func show_message(text: String) -> void:
	_message.text = text


func focus_options() -> void:
	var options_button := _find_button("Options")
	if options_button != null:
		options_button.grab_focus()


func set_debug_controls(markers_enabled: bool, free_camera_enabled: bool, hud_enabled: bool) -> void:
	_set_button_text(_debug_options, "Debug Markers:", "On" if markers_enabled else "Off")
	_set_button_text(_debug_options, "FreeCam:", "On" if free_camera_enabled else "Off")
	_set_button_text(_debug_options, "HUD:", "On" if hud_enabled else "Off")


func _set_button_text(container: VBoxContainer, prefix: String, value: String) -> void:
	for child in container.get_children():
		if child is Button and child.text.begins_with(prefix):
			child.text = "%s %s" % [prefix, value]
			return


func _show_debug_options() -> void:
	_heading.text = "Debug Options"
	_buttons.hide()
	_debug_options.show()
	_wait_options.hide()
	_message.text = "FreeCam: WASD to move, Q/E vertical, mouse to look, Shift to boost. Toggle it again to return to the player."
	_focus_first()


func _show_main_menu() -> void:
	_heading.text = "Paused"
	_debug_options.hide()
	_wait_options.hide()
	_buttons.show()
	_message.text = ""
	_debug_output.hide()
	_debug_visible = false
	_focus_first()


func _show_wait_options() -> void:
	_heading.text = "Wait"
	_buttons.hide()
	_debug_options.hide()
	_wait_options.show()
	_message.text = ""
	_wait_hours.grab_focus()


func _update_wait_value(value: float) -> void:
	if _wait_value != null:
		_wait_value.text = "%d hour%s" % [roundi(value), "" if is_equal_approx(value, 1.0) else "s"]


func _confirm_wait() -> void:
	var hours := _wait_hours.value
	_show_main_menu()
	wait_requested.emit(hours)


func _wait_until_night() -> void:
	_show_main_menu()
	wait_until_time_requested.emit(20.0)


func _wait_until_morning() -> void:
	_show_main_menu()
	wait_until_time_requested.emit(6.0)


func set_debug_weather(weather_id: int) -> void:
	if _weather_selector != null:
		_weather_selector.select(clampi(weather_id, 0, _weather_selector.item_count - 1))


func _toggle_debug() -> void:
	_debug_visible = not _debug_visible
	_debug_output.visible = _debug_visible
	if _debug_visible:
		_debug_output.grab_focus()
	else:
		_focus_first()


func _add_button(caption: String, action: Callable) -> void:
	_add_button_to(_buttons, caption, action)


func _add_button_to(container: VBoxContainer, caption: String, action: Callable) -> Button:
	var button := Button.new()
	button.text = caption
	button.custom_minimum_size.y = 34
	button.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	button.pressed.connect(action)
	container.add_child(button)
	return button


func _add_separator() -> void:
	var separator := HSeparator.new()
	_buttons.add_child(separator)


func _find_button(caption: String) -> Button:
	for child in _buttons.get_children():
		if child is Button and child.text == caption:
			return child
	return null


func _focus_first() -> void:
	if _wait_options.visible:
		_wait_hours.grab_focus()
		return
	var active_menu: VBoxContainer = _debug_options if _debug_options.visible else _buttons
	for child in active_menu.get_children():
		if child is Button:
			child.grab_focus()
			return


func _input(event: InputEvent) -> void:
	if not visible:
		return
	var start_pressed: bool = event is InputEventJoypadButton and event.pressed \
		and event.button_index == JOY_BUTTON_START
	if event.is_action_pressed("ui_cancel") or start_pressed:
		resume_requested.emit()
		get_viewport().set_input_as_handled()
