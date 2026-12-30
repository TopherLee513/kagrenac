extends PanelContainer

signal save_requested(values: Dictionary)
signal preview_requested(values: Dictionary)
signal back_requested

var _volume_slider: HSlider
var _volume_value: Label
var _resolution_choice: OptionButton
var _fullscreen_toggle: CheckButton
var _render_distance_slider: HSlider
var _render_distance_value: Label
var _saturation_slider: HSlider
var _saturation_value: Label
var _brightness_slider: HSlider
var _brightness_value: Label
var _cel_shading_toggle: CheckButton
var _enhanced_shaders_toggle: CheckButton
var _enhanced_clouds_toggle: CheckButton
var _god_rays_toggle: CheckButton
var _terrain_effects_toggle: CheckButton
var _ground_coverage_toggle: CheckButton
var _flora_autoloot_toggle: CheckButton
var _options_status: Label
var _cell_radius: SpinBox


func _ready() -> void:
	name = "OptionsMenu"
	theme = preload("res://themes/launcher_theme.tres")
	set_anchors_preset(Control.PRESET_CENTER)
	var viewport_size := get_viewport().get_visible_rect().size
	var panel_width := minf(540.0, viewport_size.x - 32.0)
	var panel_height := minf(620.0, viewport_size.y - 32.0)
	offset_left = -panel_width * 0.5
	offset_right = panel_width * 0.5
	offset_top = -panel_height * 0.5
	offset_bottom = panel_height * 0.5
	add_theme_stylebox_override("panel", preload("res://themes/menu_panel.tres"))
	var content := VBoxContainer.new()
	content.add_theme_constant_override("separation", 8)
	add_child(content)
	hide()
	var options_heading := Label.new()
	options_heading.text = "Options"
	options_heading.theme_type_variation = &"PanelHeading"
	options_heading.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	content.add_child(options_heading)
	var scroll := ScrollContainer.new()
	scroll.size_flags_vertical = Control.SIZE_EXPAND_FILL
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	content.add_child(scroll)
	var box := VBoxContainer.new()
	box.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	box.add_theme_constant_override("separation", 8)
	scroll.add_child(box)
	var volume_row := HBoxContainer.new()
	var volume_label := Label.new()
	volume_label.text = "Master volume"
	volume_label.custom_minimum_size.x = 128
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
	resolution_label.custom_minimum_size.x = 128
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
	_fullscreen_toggle.visible = OS.get_name() in ["Linux", "Windows", "Web"]
	box.add_child(_fullscreen_toggle)
	var render_row := HBoxContainer.new()
	var render_label := Label.new()
	render_label.text = "Render distance"
	render_label.custom_minimum_size.x = 128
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
	var saturation_row := HBoxContainer.new()
	var saturation_label := Label.new()
	saturation_label.text = "Saturation"
	saturation_label.custom_minimum_size.x = 128
	_saturation_slider = HSlider.new()
	_saturation_slider.min_value = 0.0
	_saturation_slider.max_value = 2.0
	_saturation_slider.step = 0.05
	_saturation_slider.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_saturation_slider.value_changed.connect(_update_saturation_label)
	_saturation_slider.value_changed.connect(_preview_shader_settings)
	_saturation_value = Label.new()
	_saturation_value.custom_minimum_size.x = 48
	saturation_row.add_child(saturation_label)
	saturation_row.add_child(_saturation_slider)
	saturation_row.add_child(_saturation_value)
	box.add_child(saturation_row)
	var brightness_row := HBoxContainer.new()
	var brightness_label := Label.new()
	brightness_label.text = "Brightness"
	brightness_label.custom_minimum_size.x = 128
	_brightness_slider = HSlider.new()
	_brightness_slider.min_value = 0.5
	_brightness_slider.max_value = 1.5
	_brightness_slider.step = 0.025
	_brightness_slider.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_brightness_slider.value_changed.connect(_update_brightness_label)
	_brightness_slider.value_changed.connect(_preview_shader_settings)
	_brightness_value = Label.new()
	_brightness_value.custom_minimum_size.x = 48
	brightness_row.add_child(brightness_label)
	brightness_row.add_child(_brightness_slider)
	brightness_row.add_child(_brightness_value)
	box.add_child(brightness_row)
	_cel_shading_toggle = CheckButton.new()
	_cel_shading_toggle.text = "Cel shading (light bands + outlines)"
	_cel_shading_toggle.tooltip_text = "Experimental screen-space toon treatment. Best tested on opaque scene geometry."
	_cel_shading_toggle.toggled.connect(_preview_shader_settings)
	box.add_child(_cel_shading_toggle)
	_enhanced_shaders_toggle = CheckButton.new()
	_enhanced_shaders_toggle.name = "EnhancedShadersToggle"
	_enhanced_shaders_toggle.text = "Enhanced environment shaders"
	_enhanced_shaders_toggle.tooltip_text = "Enables animated fire, water ripples, and enhanced rain streaks."
	_enhanced_shaders_toggle.toggled.connect(_preview_shader_settings)
	box.add_child(_enhanced_shaders_toggle)
	_enhanced_clouds_toggle = CheckButton.new()
	_enhanced_clouds_toggle.name = "EnhancedCloudsToggle"
	_enhanced_clouds_toggle.text = "Enhanced clouds and storm lighting"
	_enhanced_clouds_toggle.tooltip_text = "Adds layered cloud banks and intermittent lightning during thunderstorms."
	_enhanced_clouds_toggle.toggled.connect(_preview_shader_settings)
	box.add_child(_enhanced_clouds_toggle)
	_god_rays_toggle = CheckButton.new()
	_god_rays_toggle.name = "GodRaysToggle"
	_god_rays_toggle.text = "Sun shafts (god rays)"
	_god_rays_toggle.tooltip_text = "Adds a lightweight, stylized fan of light around the sun in the enhanced sky."
	_god_rays_toggle.toggled.connect(_preview_shader_settings)
	box.add_child(_god_rays_toggle)
	_terrain_effects_toggle = CheckButton.new()
	_terrain_effects_toggle.name = "TerrainEffectsToggle"
	_terrain_effects_toggle.text = "Material-tinted terrain dust"
	_terrain_effects_toggle.tooltip_text = "Adds subtle drifting dust to dry terrain. Ground coverage has its own toggle."
	_terrain_effects_toggle.toggled.connect(_preview_shader_settings)
	box.add_child(_terrain_effects_toggle)
	_ground_coverage_toggle = CheckButton.new()
	_ground_coverage_toggle.name = "GroundCoverageToggle"
	_ground_coverage_toggle.text = "Ground coverage prototype (grass + dandelions)"
	_ground_coverage_toggle.tooltip_text = "Paints a lightweight procedural grass and dandelion coverage test onto suitable flat terrain. Independent of water, fire, rain, and cel shading."
	_ground_coverage_toggle.toggled.connect(_preview_shader_settings)
	box.add_child(_ground_coverage_toggle)
	_flora_autoloot_toggle = CheckButton.new()
	_flora_autoloot_toggle.name = "FloraAutoLootToggle"
	_flora_autoloot_toggle.text = "Automatically harvest flowers and mushrooms"
	_flora_autoloot_toggle.tooltip_text = "Take all items from organic flora containers on interaction without opening the inventory screen."
	box.add_child(_flora_autoloot_toggle)
	var terrain_heading := Label.new()
	terrain_heading.text = "World loading"
	terrain_heading.theme_type_variation = &"SectionLabel"
	box.add_child(terrain_heading)
	var terrain_row := HBoxContainer.new()
	terrain_row.add_theme_constant_override("separation", 8)
	box.add_child(terrain_row)
	var radius_label := Label.new()
	radius_label.text = "Exterior cell radius"
	radius_label.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	radius_label.tooltip_text = "Loads this many neighboring cells around the player's current exterior cell."
	terrain_row.add_child(radius_label)
	_cell_radius = SpinBox.new()
	_cell_radius.min_value = 0
	_cell_radius.max_value = 8
	_cell_radius.step = 1
	_cell_radius.value = 1
	_cell_radius.tooltip_text = "0 loads only the current cell; 1 loads a 3×3 region."
	terrain_row.add_child(_cell_radius)
	_options_status = Label.new()
	_options_status.name = "OptionsStatus"
	_options_status.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	content.add_child(_options_status)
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
	content.add_child(options_actions)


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
	_fullscreen_toggle.button_pressed = _fullscreen_toggle.visible and bool(settings.get("fullscreen", false))
	_render_distance_slider.value = float(settings.get("render_distance", 8000.0))
	_cell_radius.value = clampi(int(settings.get("radius", 1)), 0, 8)
	_saturation_slider.value = float(settings.get("screen_saturation", 1.0))
	_brightness_slider.value = float(settings.get("screen_brightness", 1.0))
	_cel_shading_toggle.button_pressed = bool(settings.get("cell_shading", false))
	_enhanced_shaders_toggle.button_pressed = bool(settings.get("enhanced_shaders", false))
	_enhanced_clouds_toggle.button_pressed = bool(settings.get("enhanced_clouds", true))
	_god_rays_toggle.button_pressed = bool(settings.get("god_rays", false))
	_terrain_effects_toggle.button_pressed = bool(settings.get("terrain_effects", false))
	_ground_coverage_toggle.button_pressed = bool(settings.get("ground_coverage", false))
	_flora_autoloot_toggle.button_pressed = bool(settings.get("flora_autoloot", false))
	_update_render_distance_label(_render_distance_slider.value)
	_update_saturation_label(_saturation_slider.value)
	_update_brightness_label(_brightness_slider.value)
	show()
	_volume_slider.grab_focus()


func _save() -> void:
	_options_status.text = "Settings saved."
	save_requested.emit(_collect_settings())


func _collect_settings() -> Dictionary:
	var resolution: Vector2i = _resolution_choice.get_item_metadata(_resolution_choice.selected)
	return {
		"audio_volume": _volume_slider.value,
		"display_width": resolution.x,
		"display_height": resolution.y,
		"fullscreen": _fullscreen_toggle.visible and _fullscreen_toggle.button_pressed,
		"render_distance": _render_distance_slider.value,
		"screen_saturation": _saturation_slider.value,
		"screen_brightness": _brightness_slider.value,
		"cell_shading": _cel_shading_toggle.button_pressed,
		"enhanced_shaders": _enhanced_shaders_toggle.button_pressed,
		"enhanced_clouds": _enhanced_clouds_toggle.button_pressed,
		"god_rays": _god_rays_toggle.button_pressed,
		"terrain_effects": _terrain_effects_toggle.button_pressed,
		"ground_coverage": _ground_coverage_toggle.button_pressed,
		"flora_autoloot": _flora_autoloot_toggle.button_pressed,
		"radius": int(_cell_radius.value),
	}


func _preview_shader_settings(_value: Variant = null) -> void:
	preview_requested.emit(_collect_settings())


func _update_volume_label(value: float) -> void:
	_volume_value.text = "%d%%" % roundi(value * 100.0)


func _update_render_distance_label(value: float) -> void:
	_render_distance_value.text = "%d m" % roundi(value)


func _update_saturation_label(value: float) -> void:
	_saturation_value.text = "%d%%" % roundi(value * 100.0)


func _update_brightness_label(value: float) -> void:
	_brightness_value.text = "%d%%" % roundi(value * 100.0)
