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


func apply_touch_layout() -> void:
	for card in [location_card, world_status_card]:
		card.anchor_left = 0.0
		card.anchor_right = 1.0
		card.offset_left = 12.0
		card.offset_right = -12.0
	location_card.anchor_top = 0.0
	location_card.anchor_bottom = 0.0
	location_card.offset_top = 10.0
	location_card.offset_bottom = 64.0
	world_status_card.anchor_top = 0.0
	world_status_card.anchor_bottom = 0.0
	world_status_card.offset_top = 70.0
	world_status_card.offset_bottom = 130.0
	location_label.add_theme_font_size_override("font_size", 14)
	day_night_icon.custom_minimum_size = Vector2(25, 25)
	weather_icon.custom_minimum_size = Vector2(25, 25)
	clock_label.add_theme_font_size_override("font_size", 16)
	date_label.add_theme_font_size_override("font_size", 8)
	phase_label.add_theme_font_size_override("font_size", 8)
	weather_label.add_theme_font_size_override("font_size", 9)
