extends PanelContainer

signal name_submitted(player_name: String)

@onready var _name_entry: LineEdit = %PlayerNameEntry
@onready var _okay_button: Button = %OkayButton


func _ready() -> void:
	theme = preload("res://themes/launcher_theme.tres")
	add_theme_stylebox_override("panel", preload("res://themes/menu_panel.tres"))
	set_anchors_preset(Control.PRESET_CENTER)
	_name_entry.text_submitted.connect(_submit)
	_okay_button.pressed.connect(_submit)


func initialize(current_name: String) -> void:
	_name_entry.text = current_name
	_name_entry.grab_focus()
	_name_entry.select_all()


func _submit(_value: String = "") -> void:
	var value := _name_entry.text.strip_edges()
	name_submitted.emit(value if not value.is_empty() else "Player")
