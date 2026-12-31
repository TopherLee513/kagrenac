extends Control
class_name TES3DialogueWindow

signal topic_selected(topic_id: String)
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
	for child in _topic_list.get_children():
		child.queue_free()
	for topic in topics:
		if not topic is Dictionary:
			continue
		var topic_id := str(topic.get("topic_id", ""))
		if topic_id.is_empty():
			continue
		var button := Button.new()
		button.text = str(topic.get("title", topic_id))
		button.custom_minimum_size.y = 42.0
		button.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		button.alignment = HORIZONTAL_ALIGNMENT_LEFT
		button.pressed.connect(_on_topic_pressed.bind(topic_id))
		_topic_list.add_child(button)
	if _topic_list.get_child_count() == 0:
		var empty := Label.new()
		empty.text = "There are no other topics to discuss."
		empty.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		empty.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		_topic_list.add_child(empty)


func _on_topic_pressed(topic_id: String) -> void:
	topic_selected.emit(topic_id)


func _on_close_pressed() -> void:
	hide()
	close_requested.emit()


func _apply_responsive_layout() -> void:
	var available := get_viewport_rect().size
	var panel := $Center/Panel as PanelContainer
	panel.custom_minimum_size = Vector2(minf(720.0, maxf(300.0, available.x - 28.0)),
		minf(620.0, maxf(320.0, available.y - 28.0)))
