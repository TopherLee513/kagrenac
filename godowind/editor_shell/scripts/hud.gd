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
@onready var world_map: GodowindWorldMap = %WorldMap
