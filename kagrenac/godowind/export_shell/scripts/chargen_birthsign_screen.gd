extends PanelContainer

signal selection_confirmed(birthsign_id: String)

@onready var _birthsign_choice: OptionButton = %BirthsignChoice
@onready var _description: Label = %BirthsignDescription
@onready var _effects: Label = %BirthsignEffects
@onready var _continue_button: Button = %ContinueButton
var _birthsigns: Array[Dictionary] = []


func _ready() -> void:
	theme = preload("res://themes/launcher_theme.tres")
	add_theme_stylebox_override("panel", preload("res://themes/menu_panel.tres"))
	set_anchors_preset(Control.PRESET_CENTER)
	_birthsign_choice.item_selected.connect(_show_details)
	_continue_button.pressed.connect(_confirm)


func initialize(birthsigns: Array[Dictionary], current_id: String) -> void:
	_birthsigns = birthsigns
	_birthsign_choice.clear()
	var selected_index := 0
	for index in _birthsigns.size():
		var sign: Dictionary = _birthsigns[index]
		_birthsign_choice.add_item(str(sign.get("name", sign.get("id", "Birthsign"))))
		_birthsign_choice.set_item_metadata(index, str(sign.get("id", "")))
		if str(sign.get("id", "")) == current_id:
			selected_index = index
	if _birthsign_choice.item_count > 0:
		_birthsign_choice.select(selected_index)
		_show_details(selected_index)
	else:
		_continue_button.disabled = true


func _show_details(index: int) -> void:
	if index < 0 or index >= _birthsign_choice.item_count:
		return
	var wanted := str(_birthsign_choice.get_item_metadata(index))
	for sign in _birthsigns:
		if str(sign.get("id", "")) != wanted:
			continue
		_description.text = str(sign.get("description", "No description is available for this birthsign."))
		var powers: Array = sign.get("powers", [])
		var spells: Array = sign.get("spells", [])
		var lines := ["Powers"]
		lines.append_array(powers.map(func(value: Variant) -> String: return "• " + str(value)))
		lines.append("Spells")
		lines.append_array(spells.map(func(value: Variant) -> String: return "• " + str(value)))
		_effects.text = "\n".join(lines)
		return


func _confirm() -> void:
	if _birthsign_choice.item_count > 0:
		selection_confirmed.emit(str(_birthsign_choice.get_item_metadata(_birthsign_choice.selected)))
