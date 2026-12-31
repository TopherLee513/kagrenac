extends CanvasLayer
class_name GodowindTouchHUD

signal pause_requested
signal inventory_requested
signal player_requested
signal spells_requested
signal journal_requested
signal view_mode_requested
signal sneak_toggle_requested

const PAUSE_ICON = preload("res://icons/touch_pause.svg")
const INVENTORY_ICON = preload("res://icons/touch_inventory.svg")
const PLAYER_ICON = preload("res://icons/touch_player.svg")
const SPELLS_ICON = preload("res://icons/touch_spells.svg")
const SNEAK_ICON = preload("res://icons/touch_sneak.svg")
const JOURNAL_ICON = preload("res://icons/touch_journal.svg")

@onready var pause_button: Button = %PauseButton
@onready var inventory_button: Button = %InventoryButton
@onready var player_button: Button = %PlayerButton
@onready var spells_button: Button = %SpellsButton
@onready var view_button: Button = %ViewButton
@onready var sneak_button: Button = %SneakButton
@onready var journal_button: Button = %JournalButton


func _ready() -> void:
	layer = 24
	pause_button.icon = PAUSE_ICON
	inventory_button.icon = INVENTORY_ICON
	player_button.icon = PLAYER_ICON
	spells_button.icon = SPELLS_ICON
	journal_button.icon = JOURNAL_ICON
	view_button.icon = PLAYER_ICON
	sneak_button.icon = SNEAK_ICON
	for button in [pause_button, inventory_button, player_button, spells_button, journal_button, view_button, sneak_button]:
		button.focus_mode = Control.FOCUS_NONE
		button.text = ""
		button.add_theme_constant_override("icon_max_width", 34)
		button.add_theme_stylebox_override("normal", preload("res://themes/menu_panel.tres"))
	pause_button.tooltip_text = "Pause"
	inventory_button.tooltip_text = "Inventory"
	player_button.tooltip_text = "Player"
	spells_button.tooltip_text = "Spells"
	journal_button.tooltip_text = "Journal"
	view_button.tooltip_text = "Change camera view"
	sneak_button.tooltip_text = "Toggle sneak"
	pause_button.pressed.connect(pause_requested.emit)
	inventory_button.pressed.connect(inventory_requested.emit)
	player_button.pressed.connect(player_requested.emit)
	spells_button.pressed.connect(spells_requested.emit)
	journal_button.pressed.connect(journal_requested.emit)
	view_button.pressed.connect(view_mode_requested.emit)
	sneak_button.pressed.connect(sneak_toggle_requested.emit)
	visible = OS.has_feature("mobile") or DisplayServer.is_touchscreen_available()


func set_gameplay_active(active: bool) -> void:
	visible = active and (OS.has_feature("mobile") or DisplayServer.is_touchscreen_available())


func set_sneak_state(enabled: bool) -> void:
	sneak_button.button_pressed = enabled
	sneak_button.tooltip_text = "Stop sneaking" if enabled else "Toggle sneak"
