extends CanvasLayer
class_name GodowindHUD

@onready var location_card: PanelContainer = %LocationCard
@onready var location_icon: TextureRect = %LocationIcon
@onready var location_label: Label = %LocationLabel
@onready var world_status_card: PanelContainer = %WorldStatusCard
@onready var day_night_icon: TextureRect = %DayNightIcon
@onready var phase_label: Label = %PhaseLabel
@onready var clock_label: Label = %ClockLabel
@onready var date_label: Label = %DateLabel
@onready var weather_icon: TextureRect = %WeatherIcon
@onready var weather_label: Label = %WeatherLabel
@onready var debug_label: Label = %DebugHud
@onready var widget_layer: Control = %HUDWidgets
@onready var minimap: GodowindMiniMap = %Minimap
var _location_notice_remaining := 0.0
var _vital_bars: Dictionary = {}
var _vital_values: Dictionary = {}
var _weapon_icon: TextureRect
var _spell_icon: TextureRect
var _weapon_label: Label
var _spell_label: Label
var _last_weapon_id := "<uninitialized>"
var _last_spell_id := "<uninitialized>"


func _ready() -> void:
	_build_vitals()
	_build_equipment()


func _process(delta: float) -> void:
	if _location_notice_remaining <= 0.0:
		return
	_location_notice_remaining = maxf(0.0, _location_notice_remaining - delta)
	if _location_notice_remaining == 0.0:
		location_card.hide()


func _build_vitals() -> void:
	var panel := PanelContainer.new()
	panel.name = "PlayerVitals"
	panel.set_anchors_preset(Control.PRESET_TOP_LEFT)
	panel.position = Vector2(18, 84)
	panel.custom_minimum_size = Vector2(286, 104)
	panel.mouse_filter = Control.MOUSE_FILTER_IGNORE
	panel.add_theme_stylebox_override("panel", preload("res://themes/hud_card.tres"))
	widget_layer.add_child(panel)
	var rows := VBoxContainer.new()
	rows.add_theme_constant_override("separation", 4)
	panel.add_child(rows)
	_add_vital_row(rows, "Health", Color("#c9554c"))
	_add_vital_row(rows, "Fatigue", Color("#6caa5e"))
	_add_vital_row(rows, "Magicka", Color("#568bd0"))


func _add_vital_row(parent: VBoxContainer, name: String, fill_color: Color) -> void:
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 7)
	row.mouse_filter = Control.MOUSE_FILTER_IGNORE
	parent.add_child(row)
	var title := Label.new()
	title.text = name.to_upper()
	title.custom_minimum_size.x = 58
	title.add_theme_font_size_override("font_size", 9)
	title.add_theme_color_override("font_color", Color("#d5c39a"))
	title.mouse_filter = Control.MOUSE_FILTER_IGNORE
	row.add_child(title)
	var bar := ProgressBar.new()
	bar.name = name + "Bar"
	bar.min_value = 0.0
	bar.max_value = 1.0
	bar.value = 1.0
	bar.show_percentage = false
	bar.custom_minimum_size = Vector2(90, 13)
	bar.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	bar.mouse_filter = Control.MOUSE_FILTER_IGNORE
	var background := StyleBoxFlat.new()
	background.bg_color = Color("#161817")
	background.set_corner_radius_all(3)
	bar.add_theme_stylebox_override("background", background)
	var fill := StyleBoxFlat.new()
	fill.bg_color = fill_color
	fill.set_corner_radius_all(3)
	bar.add_theme_stylebox_override("fill", fill)
	row.add_child(bar)
	var value := Label.new()
	value.name = name + "Value"
	value.text = "0 / 0"
	value.custom_minimum_size.x = 54
	value.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	value.add_theme_font_size_override("font_size", 9)
	value.add_theme_color_override("font_color", Color("#eee3cb"))
	value.mouse_filter = Control.MOUSE_FILTER_IGNORE
	row.add_child(value)
	_vital_bars[name] = bar
	_vital_values[name] = value


func _build_equipment() -> void:
	var panel := PanelContainer.new()
	panel.name = "EquippedItems"
	panel.set_anchors_preset(Control.PRESET_TOP_RIGHT)
	panel.offset_left = -186
	panel.offset_top = 246
	panel.offset_right = -12
	panel.offset_bottom = 342
	panel.mouse_filter = Control.MOUSE_FILTER_IGNORE
	panel.add_theme_stylebox_override("panel", preload("res://themes/hud_card.tres"))
	widget_layer.add_child(panel)
	var row := HBoxContainer.new()
	row.alignment = BoxContainer.ALIGNMENT_CENTER
	row.add_theme_constant_override("separation", 12)
	panel.add_child(row)
	var weapon_slot := _make_equipment_slot(row, "WEAPON")
	_weapon_icon = weapon_slot[0] as TextureRect
	_weapon_label = weapon_slot[1] as Label
	var spell_slot := _make_equipment_slot(row, "SPELL")
	_spell_icon = spell_slot[0] as TextureRect
	_spell_label = spell_slot[1] as Label


func _make_equipment_slot(parent: HBoxContainer, title: String) -> Array:
	var column := VBoxContainer.new()
	column.custom_minimum_size.x = 68
	column.alignment = BoxContainer.ALIGNMENT_CENTER
	column.add_theme_constant_override("separation", 2)
	column.mouse_filter = Control.MOUSE_FILTER_IGNORE
	parent.add_child(column)
	var icon := TextureRect.new()
	icon.custom_minimum_size = Vector2(52, 52)
	icon.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	icon.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
	icon.mouse_filter = Control.MOUSE_FILTER_IGNORE
	column.add_child(icon)
	var label := Label.new()
	label.text = title
	label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	label.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
	label.custom_minimum_size.x = 68
	label.add_theme_font_size_override("font_size", 9)
	label.add_theme_color_override("font_color", Color("#d5c39a"))
	label.mouse_filter = Control.MOUSE_FILTER_IGNORE
	column.add_child(label)
	return [icon, label]


func set_player_vitals(health: float, max_health: float, fatigue: float, max_fatigue: float,
		magicka: float, max_magicka: float) -> void:
	_set_vital("Health", health, max_health)
	_set_vital("Fatigue", fatigue, max_fatigue)
	_set_vital("Magicka", magicka, max_magicka)


func _set_vital(name: String, current: float, maximum: float) -> void:
	if not _vital_bars.has(name):
		return
	var safe_max := maxf(0.0, maximum)
	var safe_current := clampf(current, 0.0, safe_max) if safe_max > 0.0 else 0.0
	(_vital_bars[name] as ProgressBar).value = safe_current / safe_max if safe_max > 0.0 else 0.0
	(_vital_values[name] as Label).text = "%.0f / %.0f" % [safe_current, safe_max]


func set_equipment(weapon_id: String, spell_id: String, runtime: Node) -> void:
	if weapon_id != _last_weapon_id:
		_last_weapon_id = weapon_id
		_weapon_label.text = weapon_id if not weapon_id.is_empty() else "UNARMED"
		_weapon_icon.texture = _load_equipment_icon(runtime, "load_item_icon", weapon_id)
	if spell_id != _last_spell_id:
		_last_spell_id = spell_id
		_spell_label.text = spell_id if not spell_id.is_empty() else "NO SPELL"
		_spell_icon.texture = _load_equipment_icon(runtime, "load_spell_icon", spell_id)


func _load_equipment_icon(runtime: Node, method: String, record_id: String) -> Texture2D:
	if record_id.is_empty() or not is_instance_valid(runtime) or not runtime.has_method(method):
		return null
	var image: Image = runtime.call(method, record_id)
	return ImageTexture.create_from_image(image) if image != null and not image.is_empty() else null


func show_location_notice(text: String, duration: float = 4.0) -> void:
	location_label.text = text
	_location_notice_remaining = maxf(0.0, duration)
	location_card.visible = _location_notice_remaining > 0.0


func hide_location_notice() -> void:
	_location_notice_remaining = 0.0
	location_card.hide()


func apply_touch_layout() -> void:
	world_status_card.anchor_left = 0.0
	world_status_card.anchor_right = 0.72
	world_status_card.anchor_top = 0.0
	world_status_card.anchor_bottom = 0.0
	world_status_card.offset_left = 10.0
	world_status_card.offset_top = 10.0
	world_status_card.offset_right = -8.0
	world_status_card.offset_bottom = 70.0
	location_card.anchor_left = 0.0
	location_card.anchor_right = 0.82
	location_card.anchor_top = 0.0
	location_card.anchor_bottom = 0.0
	location_card.offset_left = 10.0
	location_card.offset_top = 78.0
	location_card.offset_right = -8.0
	location_card.offset_bottom = 136.0
	minimap.anchor_left = 1.0
	minimap.anchor_right = 1.0
	minimap.anchor_top = 0.0
	minimap.anchor_bottom = 0.0
	minimap.custom_minimum_size = Vector2(132, 132)
	minimap.offset_left = -144.0
	minimap.offset_top = 10.0
	minimap.offset_right = -12.0
	minimap.offset_bottom = 142.0
	location_label.add_theme_font_size_override("font_size", 14)
	day_night_icon.custom_minimum_size = Vector2(25, 25)
	weather_icon.custom_minimum_size = Vector2(25, 25)
	clock_label.add_theme_font_size_override("font_size", 16)
	date_label.add_theme_font_size_override("font_size", 8)
	phase_label.add_theme_font_size_override("font_size", 8)
	weather_label.add_theme_font_size_override("font_size", 9)
