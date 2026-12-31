extends Node
class_name TES3DialogueController

@onready var _window: Control = $"../TES3DialogueWindow"

var _runtime: Node
var _script_runtime: Node
var _player: Node3D
var _menu_mode := false
var _active_actor: Dictionary = {}
var _speaker_context: Dictionary = {}


func configure(runtime: Node, script_runtime: Node, player: Node3D,
		menu_mode: bool = false) -> void:
	_runtime = runtime
	_script_runtime = script_runtime
	_player = player
	_menu_mode = menu_mode


func _ready() -> void:
	_window.topic_selected.connect(_on_topic_selected)
	_window.close_requested.connect(_on_close_requested)


func is_open() -> bool:
	return _window.visible


func begin_conversation(actor: Dictionary, speaker_context: Dictionary) -> void:
	if _runtime == null or not _runtime.has_method("get_tes3_dialogue_responses"):
		return
	_active_actor = actor.duplicate(true)
	_speaker_context = speaker_context.duplicate(true)
	var responses := _greeting_responses()
	var response_text := ""
	var voice_path := ""
	var selected_response: Dictionary = {}
	for entry in responses:
		if not entry is Dictionary:
			continue
		if selected_response.is_empty():
			selected_response = entry
		if response_text.is_empty():
			response_text = str(entry.get("response_text", ""))
		if voice_path.is_empty():
			voice_path = str(entry.get("sound", ""))
		if not response_text.is_empty() and not voice_path.is_empty():
			break
	_execute_result(selected_response)
	if response_text.is_empty():
		response_text = "%s has nothing to say right now." % str(actor.get("name", "The NPC"))
	_window.theme = preload("res://themes/launcher_theme.tres")
	_window.open_conversation(str(actor.get("name", "Morrowind")), response_text,
		_get_topics())
	_play_voice(voice_path)


func _greeting_responses() -> Array:
	for index in range(10):
		var responses: Array = _runtime.call("get_tes3_dialogue_responses",
			"Greeting %d" % index, _speaker_context)
		if not responses.is_empty():
			return responses
	return []


func _get_topics() -> Array:
	if _runtime == null or not _runtime.has_method("get_tes3_dialogue_topics"):
		return []
	return _runtime.call("get_tes3_dialogue_topics", _speaker_context,
		_script_runtime.known_topics())


func _on_topic_selected(topic_id: String) -> void:
	if _runtime == null or topic_id.is_empty():
		return
	var responses: Array = _runtime.call("get_tes3_dialogue_responses", topic_id,
		_speaker_context)
	if responses.is_empty():
		_window.show_response("There is nothing more to say about that.", _get_topics())
		return
	var response: Dictionary = responses[0]
	_execute_result(response)
	_window.show_response(str(response.get("response_text", "")), _get_topics())
	_play_voice(str(response.get("sound", "")))


func _execute_result(response: Dictionary) -> void:
	var info_id := str(response.get("info_id", ""))
	if info_id.is_empty() or _script_runtime == null:
		return
	_script_runtime.dispatch(_runtime, info_id, "Dialogue",
		"dialogue::%s::%s" % [str(_active_actor.get("id", "")).to_lower(),
		info_id.to_lower()], _menu_mode, false,
		{"_dialogue_speaker_id": str(_active_actor.get("id", ""))})


func _play_voice(voice_path: String) -> void:
	if not voice_path.is_empty() and _runtime.has_method("play_tes3_dialogue_voice") \
			and _player != null:
		_runtime.call("play_tes3_dialogue_voice", voice_path, _player.global_position)


func _on_close_requested() -> void:
	_active_actor.clear()
	_speaker_context.clear()
