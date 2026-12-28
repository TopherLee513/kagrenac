extends VBoxContainer

signal new_game_requested
signal load_game_requested
signal options_requested
signal credits_requested
signal return_requested

var status: Label
var _new_game: Button
var _options: Button
var _button_row: HFlowContainer


func _ready() -> void:
	name = "TitleMenu"
	set_anchors_and_offsets_preset(Control.PRESET_BOTTOM_WIDE)
	offset_top = -112
	offset_bottom = -18
	add_theme_constant_override("separation", 8)
	theme = preload("res://themes/menu_theme.tres")
	status = Label.new()
	status.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	status.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	status.add_theme_font_size_override("font_size", 16)
	status.add_theme_color_override("font_outline_color", Color(0, 0, 0, 0.9))
	status.add_theme_constant_override("outline_size", 4)
	add_child(status)
	_button_row = HFlowContainer.new()
	_button_row.name = "TitleActions"
	_button_row.alignment = FlowContainer.ALIGNMENT_CENTER
	_button_row.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_button_row.add_theme_constant_override("h_separation", 12)
	_button_row.add_theme_constant_override("v_separation", 4)
	add_child(_button_row)
	_new_game = _add_button("New Game", new_game_requested.emit)
	_add_button("Load Game", load_game_requested.emit)
	_options = _add_button("Options", options_requested.emit)
	_add_button("Credits", credits_requested.emit)
	_add_button("Return to Launcher", return_requested.emit)


func focus_start() -> void:
	_new_game.grab_focus()


func focus_options() -> void:
	_options.grab_focus()


func _add_button(caption: String, action: Callable) -> Button:
	var button := Button.new()
	button.text = caption
	button.alignment = HORIZONTAL_ALIGNMENT_CENTER
	button.custom_minimum_size = Vector2(154 if caption == "Return to Launcher" else 112, 48)
	button.flat = true
	var floating_style := StyleBoxEmpty.new()
	floating_style.content_margin_right = 10
	for state in ["normal", "hover", "pressed", "focus", "disabled"]:
		button.add_theme_stylebox_override(state, floating_style)
	button.add_theme_font_size_override("font_size", 19)
	button.add_theme_color_override("font_outline_color", Color(0.025, 0.018, 0.008, 0.95))
	button.add_theme_constant_override("outline_size", 7)
	button.pressed.connect(action)
	_button_row.add_child(button)
	return button
