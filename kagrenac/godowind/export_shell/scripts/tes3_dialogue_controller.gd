extends Node
class_name TES3DialogueController

@onready var _window: Control = $"../TES3DialogueWindow"

var _runtime: Node
var _script_runtime: Node
var _player: Node3D
var _actor_ai_runtime: Node
var _faction_runtime: Node
var _menu_mode := false
var _active_actor: Dictionary = {}
var _speaker_context: Dictionary = {}
var _active_topic_id := ""
var _active_choice_info_id := ""


func configure(runtime: Node, script_runtime: Node, player: Node3D,
		menu_mode: bool = false, actor_ai_runtime: Node = null,
		faction_runtime: Node = null) -> void:
	_runtime = runtime
	_script_runtime = script_runtime
	_player = player
	_menu_mode = menu_mode
	_actor_ai_runtime = actor_ai_runtime
	_faction_runtime = faction_runtime


func _ready() -> void:
	_window.topic_selected.connect(_on_topic_selected)
	_window.choice_selected.connect(_on_choice_selected)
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
	var result_actions: Array = _execute_result(selected_response)
	if response_text.is_empty():
		response_text = "%s has nothing to say right now." % str(actor.get("name", "The NPC"))
	_window.theme = preload("res://themes/launcher_theme.tres")
	_window.open_conversation(str(actor.get("name", "Morrowind")), response_text,
		_get_topics())
	_apply_choice_action(selected_response, response_text, result_actions)
	_play_voice(voice_path)


func _greeting_responses() -> Array:
	_refresh_speaker_context()
	for index in range(10):
		var topic_id := "Greeting %d" % index
		var responses: Array = _runtime.call("get_tes3_dialogue_responses",
			topic_id, _speaker_context)
		if not responses.is_empty():
			_active_topic_id = topic_id
			return responses
	return []


func _get_topics() -> Array:
	_refresh_speaker_context()
	if _runtime == null or not _runtime.has_method("get_tes3_dialogue_topics"):
		return []
	return _runtime.call("get_tes3_dialogue_topics", _speaker_context,
		_script_runtime.known_topics())


func _on_topic_selected(topic_id: String) -> void:
	if _runtime == null or topic_id.is_empty():
		return
	_active_topic_id = topic_id
	_refresh_speaker_context()
	var responses: Array = _runtime.call("get_tes3_dialogue_responses", topic_id,
		_speaker_context)
	if responses.is_empty():
		_window.show_response("There is nothing more to say about that.", _get_topics())
		return
	var response: Dictionary = responses[0]
	var text := str(response.get("response_text", ""))
	var actions: Array = _execute_result(response)
	_window.show_response(text, _get_topics())
	_apply_choice_action(response, text, actions)
	_play_voice(str(response.get("sound", "")))


func _execute_result(response: Dictionary) -> Array:
	var info_id := str(response.get("info_id", ""))
	if info_id.is_empty() or _script_runtime == null:
		return []
	return _script_runtime.dispatch(_runtime, info_id, "Dialogue",
		"dialogue::%s::%s" % [str(_active_actor.get("id", "")).to_lower(),
		info_id.to_lower()], _menu_mode, false,
		{"_dialogue_speaker_id": str(_active_actor.get("id", ""))})


func _apply_choice_action(response: Dictionary, text: String, actions: Array) -> void:
	for action_value in actions:
		if not action_value is Dictionary:
			continue
		var action: Dictionary = action_value
		if str(action.get("kind", "")) == "goodbye":
			_window.close_conversation()
			return
		if str(action.get("kind", "")) != "dialogue_choice":
			continue
		_active_choice_info_id = str(response.get("info_id", ""))
		_window.show_choices(text, action.get("labels", PackedStringArray()),
			action.get("values", PackedInt32Array()))
		return


func _on_choice_selected(choice_value: int) -> void:
	if _runtime == null or _active_topic_id.is_empty():
		return
	var functions: Dictionary = _speaker_context.get("functions", {})
	functions["47"] = choice_value
	_speaker_context["functions"] = functions
	_refresh_speaker_context()
	var responses: Array = _runtime.call("get_tes3_dialogue_responses", _active_topic_id,
		_speaker_context)
	for response_value in responses:
		if not response_value is Dictionary:
			continue
		var response: Dictionary = response_value
		if str(response.get("info_id", "")) == _active_choice_info_id:
			continue
		_active_choice_info_id = ""
		var text := str(response.get("response_text", ""))
		var actions: Array = _execute_result(response)
		_window.show_response(text, _get_topics())
		_apply_choice_action(response, text, actions)
		_play_voice(str(response.get("sound", "")))
		return
	_active_choice_info_id = ""
	_window.show_response("Your answer has been recorded.", _get_topics())


func _play_voice(voice_path: String) -> void:
	if not voice_path.is_empty() and _runtime.has_method("play_tes3_dialogue_voice") \
			and _player != null:
		_runtime.call("play_tes3_dialogue_voice", voice_path, _player.global_position)


func _refresh_speaker_context() -> void:
	if _actor_ai_runtime != null and _actor_ai_runtime.has_method("get_actor_disposition"):
		var disposition := int(_actor_ai_runtime.call("get_actor_disposition",
			str(_active_actor.get("id", ""))))
		if disposition >= 0:
			_speaker_context["disposition"] = disposition
	if _faction_runtime != null and _faction_runtime.has_method("promotion_status") \
			and _player != null:
		var faction_id := str(_active_actor.get("faction_id", ""))
		if not faction_id.is_empty():
			var functions: Dictionary = _speaker_context.get("functions", {}).duplicate(true)
			var status: Dictionary = _faction_runtime.call("promotion_status", faction_id,
				_player.get("attributes"), _player.get("skills"))
			functions["02"] = int(status.get("rank_requirement_value", 0))
			_speaker_context["functions"] = functions


func _on_close_requested() -> void:
	_active_actor.clear()
	_speaker_context.clear()
	_active_topic_id = ""
	_active_choice_info_id = ""
