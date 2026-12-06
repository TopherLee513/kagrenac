extends PanelContainer

signal save_requested(values: Dictionary)
signal back_requested

var _volume_slider: HSlider
var _volume_value: Label
var _resolution_choice: OptionButton
var _fullscreen_toggle: CheckButton
var _render_backend_choice: OptionButton
var _render_distance_slider: HSlider
var _render_distance_value: Label
var _options_status: Label
var _cell_x: SpinBox
var _cell_y: SpinBox
var _cell_radius: SpinBox


func _ready() -> void:
	name = "OptionsMenu"
	theme = preload("res://themes/menu_theme.tres")
	set_anchors_and_offsets_preset(Control.PRESET_CENTER)
	offset_left = -270
	offset_right = 270
	offset_top = -220
	offset_bottom = 220
	add_theme_stylebox_override("panel", preload("res://themes/menu_panel.tres"))
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", 12)
	add_child(box)
	hide()
	var options_heading := Label.new()
	options_heading.text = "Options"
	options_heading.theme_type_variation = &"PanelHeading"
	options_heading.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	box.add_child(options_heading)
	var volume_row := HBoxContainer.new()
	var volume_label := Label.new()
	volume_label.text = "Master volume"
	volume_label.custom_minimum_size.x = 150
	_volume_slider = HSlider.new()
	_volume_slider.min_value = 0.0
	_volume_slider.max_value = 1.0
	_volume_slider.step = 0.01
	_volume_slider.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_volume_slider.value_changed.connect(_update_volume_label)
	_volume_value = Label.new()
	_volume_value.custom_minimum_size.x = 48
	volume_row.add_child(volume_label)
	volume_row.add_child(_volume_slider)
	volume_row.add_child(_volume_value)
	box.add_child(volume_row)
	var resolution_row := HBoxContainer.new()
	var resolution_label := Label.new()
	resolution_label.text = "Resolution"
	resolution_label.custom_minimum_size.x = 150
	_resolution_choice = OptionButton.new()
	_resolution_choice.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	for resolution in [Vector2i(1280, 720), Vector2i(1600, 900), Vector2i(1920, 1080), Vector2i(2560, 1440)]:
		_resolution_choice.add_item("%d × %d" % [resolution.x, resolution.y])
		_resolution_choice.set_item_metadata(_resolution_choice.item_count - 1, resolution)
	resolution_row.add_child(resolution_label)
	resolution_row.add_child(_resolution_choice)
	box.add_child(resolution_row)
	_fullscreen_toggle = CheckButton.new()
	_fullscreen_toggle.text = "Fullscreen"
	box.add_child(_fullscreen_toggle)
	var backend_row := HBoxContainer.new()
	var backend_label := Label.new()
	backend_label.text = "Rendering backend"
	backend_label.custom_minimum_size.x = 150
	_render_backend_choice = OptionButton.new()
	_render_backend_choice.name = "RenderingBackendChoice"
	_render_backend_choice.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	for backend in ["mobile", "gl_compatibility", "forward_plus"]:
		_render_backend_choice.add_item(_backend_name(backend))
		_render_backend_choice.set_item_metadata(_render_backend_choice.item_count - 1, backend)
		if OS.get_name() == "Android" and backend == "forward_plus":
			_render_backend_choice.set_item_disabled(_render_backend_choice.item_count - 1, true)
	_render_backend_choice.tooltip_text = "Godot selects its renderer at startup. On exported Android apps, changing this requires a new APK."
	backend_row.add_child(backend_label)
	backend_row.add_child(_render_backend_choice)
	box.add_child(backend_row)
	var render_row := HBoxContainer.new()
	var render_label := Label.new()
	render_label.text = "Render distance"
	render_label.custom_minimum_size.x = 150
	_render_distance_slider = HSlider.new()
	_render_distance_slider.min_value = 500.0
	_render_distance_slider.max_value = 20000.0
	_render_distance_slider.step = 250.0
	_render_distance_slider.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_render_distance_slider.value_changed.connect(_update_render_distance_label)
	_render_distance_value = Label.new()
	_render_distance_value.custom_minimum_size.x = 72
	render_row.add_child(render_label)
	render_row.add_child(_render_distance_slider)
	render_row.add_child(_render_distance_value)
	box.add_child(render_row)
	var terrain_heading := Label.new()
	terrain_heading.text = "Terrain preview"
	terrain_heading.theme_type_variation = &"SectionLabel"
	box.add_child(terrain_heading)
	var terrain_row := HBoxContainer.new()
	terrain_row.add_theme_constant_override("separation", 8)
	box.add_child(terrain_row)
	_cell_x = _terrain_field(terrain_row, "Cell X", -32768, 32767)
	_cell_y = _terrain_field(terrain_row, "Cell Y", -32768, 32767)
	_cell_radius = _terrain_field(terrain_row, "Radius", 0, 8)
	_options_status = Label.new()
	_options_status.name = "OptionsStatus"
	_options_status.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	box.add_child(_options_status)
	var options_actions := HBoxContainer.new()
	var save_options := Button.new()
	save_options.text = "Save Settings"
	save_options.theme_type_variation = &"PrimaryButton"
	save_options.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	save_options.pressed.connect(_save)
	var back_to_menu := Button.new()
	back_to_menu.text = "Back"
	back_to_menu.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	back_to_menu.pressed.connect(back_requested.emit)
	options_actions.add_child(save_options)
	options_actions.add_child(back_to_menu)
	box.add_child(options_actions)


func _terrain_field(row: HBoxContainer, caption: String, minimum: int, maximum: int) -> SpinBox:
	var label := Label.new()
	label.text = caption
	row.add_child(label)
	var field := SpinBox.new()
	field.min_value = minimum
	field.max_value = maximum
	field.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	field.get_line_edit().add_theme_constant_override("minimum_character_width", 2)
	row.add_child(field)
	return field


func open(settings: Dictionary) -> void:
	_options_status.text = ""
	_volume_slider.value = float(settings.get("audio_volume", 1.0))
	_update_volume_label(_volume_slider.value)
	_resolution_choice.select(0)
	var current_resolution := Vector2i(
		int(settings.get("display_width", 1280)),
		int(settings.get("display_height", 720))
	)
	for index in _resolution_choice.item_count:
		if _resolution_choice.get_item_metadata(index) == current_resolution:
			_resolution_choice.select(index)
			break
	_fullscreen_toggle.button_pressed = bool(settings.get("fullscreen", false))
	var setting_name := "rendering/renderer/rendering_method.mobile" if OS.get_name() == "Android" else "rendering/renderer/rendering_method"
	var backend := str(settings.get("preferred_rendering_backend", ProjectSettings.get_setting(setting_name, "gl_compatibility")))
	_select_backend(backend)
	_render_distance_slider.value = float(settings.get("render_distance", 8000.0))
	_cell_x.value = int(settings.get("grid_x", -2))
	_cell_y.value = int(settings.get("grid_y", -9))
	_cell_radius.value = int(settings.get("radius", 1))
	_update_render_distance_label(_render_distance_slider.value)
	show()
	_volume_slider.grab_focus()


func _save() -> void:
	var resolution: Vector2i = _resolution_choice.get_item_metadata(_resolution_choice.selected)
	_options_status.text = "Settings saved."
	save_requested.emit({
		"audio_volume": _volume_slider.value,
		"display_width": resolution.x,
		"display_height": resolution.y,
		"fullscreen": _fullscreen_toggle.button_pressed,
		"preferred_rendering_backend": str(_render_backend_choice.get_item_metadata(_render_backend_choice.selected)),
		"render_distance": _render_distance_slider.value,
		"grid_x": int(_cell_x.value),
		"grid_y": int(_cell_y.value),
		"radius": int(_cell_radius.value),
	})


func set_backend_status(message: String) -> void:
	_options_status.text = message


func _backend_name(backend: String) -> String:
	match backend:
		"mobile": return "Mobile (Vulkan)"
		"forward_plus": return "Forward+ (Desktop)"
		_: return "Compatibility (OpenGL)"


func _select_backend(backend: String) -> void:
	for index in _render_backend_choice.item_count:
		if str(_render_backend_choice.get_item_metadata(index)) == backend:
			_render_backend_choice.select(index)
			return
	_render_backend_choice.select(0)


func _update_volume_label(value: float) -> void:
	_volume_value.text = "%d%%" % roundi(value * 100.0)


func _update_render_distance_label(value: float) -> void:
	_render_distance_value.text = "%d m" % roundi(value)
