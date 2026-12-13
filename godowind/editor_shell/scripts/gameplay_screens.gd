extends CanvasLayer
class_name GodowindGameplayScreens

signal closed

var _tabs: TabContainer
var _inventory_message: Label
var _player_message: Label


func _ready() -> void:
	layer = 35
	process_mode = Node.PROCESS_MODE_ALWAYS
	var backdrop := ColorRect.new()
	backdrop.color = Color(0.012, 0.018, 0.022, 0.96)
	backdrop.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	backdrop.mouse_filter = Control.MOUSE_FILTER_STOP
	add_child(backdrop)
	var panel := PanelContainer.new()
	panel.theme = preload("res://themes/launcher_theme.tres")
	panel.add_theme_stylebox_override("panel", preload("res://themes/menu_panel.tres"))
	panel.set_anchors_preset(Control.PRESET_CENTER)
	var viewport_size := get_viewport().get_visible_rect().size
	var width := minf(760.0, viewport_size.x - 28.0)
	var height := minf(640.0, viewport_size.y - 36.0)
	panel.offset_left = -width * 0.5
	panel.offset_right = width * 0.5
	panel.offset_top = -height * 0.5
	panel.offset_bottom = height * 0.5
	backdrop.add_child(panel)
	var content := VBoxContainer.new()
	content.add_theme_constant_override("separation", 10)
	panel.add_child(content)
	var header := HBoxContainer.new()
	content.add_child(header)
	var heading := Label.new()
	heading.text = "ADVENTURER"
	heading.theme_type_variation = &"PanelHeading"
	heading.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	heading.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	heading.add_theme_font_size_override("font_size", 22)
	header.add_child(heading)
	var close_button := Button.new()
	close_button.text = "Close"
	close_button.custom_minimum_size = Vector2(120, 54)
	close_button.pressed.connect(closed.emit)
	header.add_child(close_button)
	_tabs = TabContainer.new()
	_tabs.size_flags_vertical = Control.SIZE_EXPAND_FILL
	content.add_child(_tabs)
	_inventory_message = _make_page("Inventory")
	_inventory_message.text = "Inventory and equipped-item data are not exposed by the player runtime yet. This screen will read the merged actor and equipment references once that runtime is available."
	_player_message = _make_page("Player")
	_player_message.text = "Character attributes and skills are not exposed by the player runtime yet."
	hide()


func _make_page(page_name: String) -> Label:
	var page := MarginContainer.new()
	page.name = page_name
	page.add_theme_constant_override("margin_left", 18)
	page.add_theme_constant_override("margin_top", 18)
	page.add_theme_constant_override("margin_right", 18)
	page.add_theme_constant_override("margin_bottom", 18)
	_tabs.add_child(page)
	var label := Label.new()
	label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	label.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	label.add_theme_font_size_override("font_size", 18)
	page.add_child(label)
	return label


func open(page_name: String, profile: Dictionary) -> void:
	_player_message.text = "CURRENT WORLD\n%s\n%s  ·  %s\nWeather: %s\n\nCharacter attributes and skills are not exposed by the player runtime yet." % [
		str(profile.get("location", "Unknown location")),
		str(profile.get("time", "")), str(profile.get("date", "")),
		str(profile.get("weather", "Unknown"))]
	_tabs.current_tab = 0 if page_name == "Inventory" else 1
	show()
	get_viewport().set_input_as_handled()


func _input(event: InputEvent) -> void:
	if visible and event.is_action_pressed("ui_cancel"):
		closed.emit()
		get_viewport().set_input_as_handled()
