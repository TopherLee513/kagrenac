extends CanvasLayer
class_name GodowindPauseMenu

signal resume_requested
signal new_game_requested
signal save_game_requested
signal load_game_requested
signal main_menu_requested
signal launcher_requested
signal options_requested
signal quit_requested

var _panel: PanelContainer
var _buttons: VBoxContainer
var _debug_output: TextEdit
var _message: Label
var _debug_visible := false


func _ready() -> void:
	name = "PauseMenu"
	process_mode = Node.PROCESS_MODE_ALWAYS
	layer = 30
	var backdrop := ColorRect.new()
	backdrop.color = Color(0.015, 0.02, 0.025, 0.78)
	backdrop.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	backdrop.mouse_filter = Control.MOUSE_FILTER_STOP
	add_child(backdrop)
	_panel = PanelContainer.new()
	_panel.theme = preload("res://themes/menu_theme.tres")
	_panel.add_theme_stylebox_override("panel", preload("res://themes/menu_panel.tres"))
	_panel.set_anchors_preset(Control.PRESET_CENTER)
	_panel.offset_left = -230
	_panel.offset_right = 230
	_panel.offset_top = -300
	_panel.offset_bottom = 300
	backdrop.add_child(_panel)
	var content := VBoxContainer.new()
	content.add_theme_constant_override("separation", 8)
	_panel.add_child(content)
	var heading := Label.new()
	heading.text = "Paused"
	heading.theme_type_variation = &"PanelHeading"
	heading.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	content.add_child(heading)
	_buttons = VBoxContainer.new()
	_buttons.add_theme_constant_override("separation", 3)
	content.add_child(_buttons)
	_add_button("Resume", resume_requested.emit)
	_add_button("New Game", new_game_requested.emit)
	_add_button("Save Game", save_game_requested.emit)
	_add_button("Load Game", load_game_requested.emit)
	_add_button("Main Menu", main_menu_requested.emit)
	_add_button("Launcher", launcher_requested.emit)
	_add_button("Options", options_requested.emit)
	_add_button("Debug", _toggle_debug)
	_add_button("Quit", quit_requested.emit)
	_message = Label.new()
	_message.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_message.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	content.add_child(_message)
	_debug_output = TextEdit.new()
	_debug_output.custom_minimum_size = Vector2(0, 150)
	_debug_output.editable = false
	_debug_output.wrap_mode = TextEdit.LINE_WRAPPING_BOUNDARY
	_debug_output.visible = false
	content.add_child(_debug_output)
	hide()


func open(debug_text: String = "") -> void:
	_debug_output.text = debug_text
	_message.text = ""
	_debug_visible = false
	_debug_output.visible = false
	show()
	_focus_first()


func close() -> void:
	hide()


func set_debug_text(text: String) -> void:
	_debug_output.text = text


func show_message(text: String) -> void:
	_message.text = text


func focus_options() -> void:
	var options_button := _find_button("Options")
	if options_button != null:
		options_button.grab_focus()


func _toggle_debug() -> void:
	_debug_visible = not _debug_visible
	_debug_output.visible = _debug_visible
	if _debug_visible:
		_debug_output.grab_focus()
	else:
		_focus_first()


func _add_button(caption: String, action: Callable) -> void:
	var button := Button.new()
	button.text = caption
	button.custom_minimum_size.y = 38
	button.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	button.pressed.connect(action)
	_buttons.add_child(button)


func _find_button(caption: String) -> Button:
	for child in _buttons.get_children():
		if child is Button and child.text == caption:
			return child
	return null


func _focus_first() -> void:
	if _buttons.get_child_count() > 0:
		(_buttons.get_child(0) as Button).grab_focus()


func _input(event: InputEvent) -> void:
	if not visible:
		return
	var start_pressed: bool = event is InputEventJoypadButton and event.pressed \
		and event.button_index == JOY_BUTTON_START
	if event.is_action_pressed("ui_cancel") or start_pressed:
		resume_requested.emit()
		get_viewport().set_input_as_handled()
