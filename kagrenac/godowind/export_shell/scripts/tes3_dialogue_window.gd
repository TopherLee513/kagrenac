extends Control
class_name TES3DialogueWindow

signal topic_selected(topic_id: String)
signal choice_selected(choice_value: int)
signal close_requested

@onready var _speaker: Label = $Center/Panel/Margin/Content/Heading/Speaker
@onready var _response: Label = $Center/Panel/Margin/Content/Response
@onready var _topic_list: VBoxContainer = $Center/Panel/Margin/Content/Topics/TopicList
@onready var _close: Button = $Center/Panel/Margin/Content/Footer/Close


func _ready() -> void:
	_close.pressed.connect(_on_close_pressed)
	if OS.get_name() == "Android":
		_close.custom_minimum_size.y = 56.0
		_close.add_theme_font_size_override("font_size", 18)
	get_viewport().size_changed.connect(_apply_responsive_layout)
	_apply_responsive_layout()


func open_conversation(speaker_name: String, response_text: String, topics: Array) -> void:
	_speaker.text = speaker_name
	show_response(response_text, topics)
	show()


func show_response(response_text: String, topics: Array) -> void:
	_response.text = response_text
	_clear_topic_list()
	for topic in topics:
		if not topic is Dictionary:
			continue
		var topic_id := str(topic.get("topic_id", ""))
		if topic_id.is_empty():
			continue
		_add_button(str(topic.get("title", topic_id)), _on_topic_pressed.bind(topic_id))
	if _topic_list.get_child_count() == 0:
		_add_message("There are no other topics to discuss.")


func show_choices(response_text: String, labels: PackedStringArray,
		values: PackedInt32Array) -> void:
	_response.text = response_text
	_clear_topic_list()
	for index in mini(labels.size(), values.size()):
		_add_button(labels[index], _on_choice_pressed.bind(values[index]))
	if _topic_list.get_child_count() == 0:
		_add_message("Continue")


func _clear_topic_list() -> void:
	for child in _topic_list.get_children():
		child.queue_free()


func _add_button(label: String, callback: Callable) -> void:
	var button := Button.new()
	button.text = label
	button.custom_minimum_size.y = 42.0
	button.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	button.alignment = HORIZONTAL_ALIGNMENT_LEFT
	button.pressed.connect(callback)
	_topic_list.add_child(button)


func _add_message(message: String) -> void:
	var empty := Label.new()
	empty.text = message
	empty.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	empty.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_topic_list.add_child(empty)


func _on_topic_pressed(topic_id: String) -> void:
	topic_selected.emit(topic_id)


func _on_choice_pressed(choice_value: int) -> void:
	choice_selected.emit(choice_value)


func _on_close_pressed() -> void:
	close_conversation()


func close_conversation() -> void:
	hide()
	close_requested.emit()


func _apply_responsive_layout() -> void:
	var available := get_viewport_rect().size
	var panel := $Center/Panel as PanelContainer
	panel.custom_minimum_size = Vector2(minf(720.0, maxf(300.0, available.x - 28.0)),
		minf(620.0, maxf(320.0, available.y - 28.0)))
