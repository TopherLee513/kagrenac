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
