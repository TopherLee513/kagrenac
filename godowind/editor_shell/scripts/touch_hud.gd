extends CanvasLayer
class_name GodowindTouchHUD

signal pause_requested
signal inventory_requested
signal player_requested
signal spells_requested

const PAUSE_ICON = preload("res://icons/touch_pause.svg")
const INVENTORY_ICON = preload("res://icons/touch_inventory.svg")
const PLAYER_ICON = preload("res://icons/touch_player.svg")
const SPELLS_ICON = preload("res://icons/touch_spells.svg")

@onready var pause_button: Button = %TouchPauseButton
@onready var inventory_button: Button = %TouchInventoryButton
@onready var player_button: Button = %TouchPlayerButton
@onready var spells_button: Button = %TouchSpellsButton


func _ready() -> void:
	layer = 24
	pause_button.icon = PAUSE_ICON
	inventory_button.icon = INVENTORY_ICON
	player_button.icon = PLAYER_ICON
	spells_button.icon = SPELLS_ICON
	for button in [pause_button, inventory_button, player_button, spells_button]:
		button.focus_mode = Control.FOCUS_NONE
		button.text = ""
		button.add_theme_constant_override("icon_max_width", 34)
		button.add_theme_stylebox_override("normal", preload("res://themes/menu_panel.tres"))
	pause_button.tooltip_text = "Pause"
	inventory_button.tooltip_text = "Inventory"
	player_button.tooltip_text = "Player"
	spells_button.tooltip_text = "Spells"
	pause_button.pressed.connect(pause_requested.emit)
	inventory_button.pressed.connect(inventory_requested.emit)
	player_button.pressed.connect(player_requested.emit)
	spells_button.pressed.connect(spells_requested.emit)
	visible = OS.has_feature("mobile") or DisplayServer.is_touchscreen_available()


func set_gameplay_active(active: bool) -> void:
	visible = active and (OS.has_feature("mobile") or DisplayServer.is_touchscreen_available())
