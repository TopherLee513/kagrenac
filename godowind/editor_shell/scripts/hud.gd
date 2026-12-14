extends CanvasLayer
class_name GodowindHUD

signal pause_requested
signal inventory_requested
signal player_requested
signal spells_requested

const TOUCH_PAUSE_ICON = preload("res://icons/touch_pause.svg")
const TOUCH_INVENTORY_ICON = preload("res://icons/touch_inventory.svg")
const TOUCH_PLAYER_ICON = preload("res://icons/touch_player.svg")
const TOUCH_SPELLS_ICON = preload("res://icons/touch_spells.svg")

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
var _touch_pause: Button
var _touch_screen_row: HBoxContainer


func _ready() -> void:
	var has_touch := OS.has_feature("mobile") or DisplayServer.is_touchscreen_available()
	_touch_pause = _make_touch_button("Pause", TOUCH_PAUSE_ICON, pause_requested.emit)
	_touch_pause.text = ""
	_touch_pause.tooltip_text = "Pause"
	_touch_pause.set_anchors_preset(Control.PRESET_TOP_LEFT)
	_touch_pause.position = Vector2(12, 76)
	_touch_pause.size = Vector2(46, 46)
	# Pause is part of the shared HUD on desktop and touch layouts. Desktop users
	# can still use the normal pause action, while this keeps the control visible.
	_touch_pause.visible = true
	widget_layer.add_child(_touch_pause)
	_touch_screen_row = HBoxContainer.new()
	_touch_screen_row.name = "TouchScreenButtons"
	_touch_screen_row.set_anchors_preset(Control.PRESET_BOTTOM_WIDE)
	_touch_screen_row.anchor_left = 0.5
	_touch_screen_row.anchor_right = 0.5
	_touch_screen_row.offset_left = -194
	_touch_screen_row.offset_right = 194
	_touch_screen_row.offset_top = -62
	_touch_screen_row.offset_bottom = -8
	_touch_screen_row.alignment = BoxContainer.ALIGNMENT_CENTER
	_touch_screen_row.add_theme_constant_override("separation", 8)
	_touch_screen_row.mouse_filter = Control.MOUSE_FILTER_PASS
	_touch_screen_row.visible = has_touch
	widget_layer.add_child(_touch_screen_row)
	_touch_screen_row.add_child(_make_touch_button("Inventory", TOUCH_INVENTORY_ICON, inventory_requested.emit, true))
	_touch_screen_row.add_child(_make_touch_button("Player", TOUCH_PLAYER_ICON, player_requested.emit, true))
	_touch_screen_row.add_child(_make_touch_button("Spells", TOUCH_SPELLS_ICON, spells_requested.emit, true))


func _make_touch_button(label: String, icon: Texture2D, action: Callable, compact := false) -> Button:
	var button := Button.new()
	button.text = label
	button.icon = icon
	button.tooltip_text = label
	button.focus_mode = Control.FOCUS_NONE
	button.custom_minimum_size = Vector2(50 if compact else 46, 50 if compact else 46)
	button.add_theme_font_size_override("font_size", 12)
	button.add_theme_stylebox_override("normal", preload("res://themes/menu_panel.tres"))
	button.pressed.connect(action)
	return button


func _process(delta: float) -> void:
	if _location_notice_remaining <= 0.0:
		return
	_location_notice_remaining = maxf(0.0, _location_notice_remaining - delta)
	if _location_notice_remaining == 0.0:
		location_card.hide()


func show_location_notice(text: String, duration: float = 4.0) -> void:
	location_label.text = text
	_location_notice_remaining = maxf(0.0, duration)
	location_card.visible = _location_notice_remaining > 0.0


func hide_location_notice() -> void:
	_location_notice_remaining = 0.0
	location_card.hide()


func apply_touch_layout() -> void:
	world_status_card.size_flags_horizontal = Control.SIZE_SHRINK_BEGIN
	world_status_card.anchor_left = 0.0
	world_status_card.anchor_right = 0.0
	world_status_card.anchor_top = 0.0
	world_status_card.anchor_bottom = 0.0
	world_status_card.offset_left = 10.0
	world_status_card.offset_top = 10.0
	world_status_card.offset_right = 330.0
	world_status_card.offset_bottom = 66.0
	location_card.anchor_left = 1.0
	location_card.anchor_right = 1.0
	location_card.anchor_top = 0.0
	location_card.anchor_bottom = 0.0
	location_card.offset_left = -144.0
	location_card.offset_top = 148.0
	location_card.offset_right = -12.0
	location_card.offset_bottom = 188.0
	location_icon.custom_minimum_size = Vector2(18, 18)
	location_label.add_theme_font_size_override("font_size", 10)
	location_card.add_theme_constant_override("margin_left", 5)
	location_card.add_theme_constant_override("margin_right", 5)
	location_card.add_theme_constant_override("margin_top", 3)
	location_card.add_theme_constant_override("margin_bottom", 3)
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
