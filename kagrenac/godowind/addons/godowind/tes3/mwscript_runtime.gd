extends Node

const QuestStateStore = preload("res://addons/godowind/quest_state_store.gd")
const TES3_WORLD_UNITS_PER_METER := 69.99

signal message_box_requested(text: String, buttons: PackedStringArray)
signal magic_menu_enabled_changed(enabled: bool)
signal quest_journal_update_requested(quest_id: String, journal_index: int,
		quest_title: String, journal_text: String, added_entry: bool)
signal script_error(script_id: String, message: String)
signal actor_ai_action_requested(receiver: String, source_instance_id: String, action: Dictionary)
signal player_reputation_changed(reputation: int)

var _locals_by_instance: Dictionary = {}
var global_values: Dictionary = {}
var _quest_state = QuestStateStore.new()
var journal_indices: Dictionary:
	get:
		return _quest_state.journal_stage_map()
	set(value):
		_quest_state.replace_journal_stages(value)
var journal_entries: Dictionary:
	get:
		return _quest_state.journal_entry_map()
	set(value):
		_quest_state.replace_journal_entries(value)
var magic_menu_enabled := false
var player_reputation := 0
var enabled_capabilities: Dictionary = {}
var _dispatch_stack: Array[String] = []
var _reference_tick_elapsed := 0.0
var _actor_ai_runtime: Node
var _faction_runtime: Node
var _active_scripts: Dictionary = {}
var _known_topics: Dictionary = {}

const STATE_FORMAT_VERSION := 3


func set_actor_ai_runtime(value: Node) -> void:
	_actor_ai_runtime = value


func set_faction_runtime(value: Node) -> void:
	_faction_runtime = value


func known_topics() -> PackedStringArray:
	var topics := PackedStringArray()
	for topic_id in _known_topics.values():
		topics.append(str(topic_id))
	return topics


## Resolve persisted Journal stages to authored entries in global unlock order.
func journal_history(quest_catalog: Array) -> Array[Dictionary]:
	var definitions := {}
	for quest_value in quest_catalog:
		if not quest_value is Dictionary:
			continue
		var quest: Dictionary = quest_value
		definitions[str(quest.get("id", "")).strip_edges().to_lower()] = quest
	var result: Array[Dictionary] = []
	for order_value in _quest_state.journal_order():
		if not order_value is Dictionary:
			continue
		var quest_id := str(order_value.get("quest_id", "")).strip_edges()
		var definition: Dictionary = definitions.get(quest_id.to_lower(), {})
		var stage_id := int(order_value.get("entry_id", -1))
		for stage_value in definition.get("stages", []):
			if not stage_value is Dictionary or int(stage_value.get("id", -2)) != stage_id:
				continue
			for entry_value in stage_value.get("entries", []):
				if not entry_value is Dictionary:
					continue
				var entry: Dictionary = entry_value
				result.append({"quest_id": quest_id,
					"quest_title": str(definition.get("title", quest_id)),
					"entry_id": str(entry.get("id", "")),
					"stage": stage_id,
					"text": str(entry.get("text", ""))})
	return result


## Returns the quest and script state needed by a portable Godowind save.
func export_state() -> Dictionary:
	var faction_reputation := {}
	var faction_state := {}
	if is_instance_valid(_faction_runtime) and _faction_runtime.has_method("reputation_state"):
		faction_reputation = _faction_runtime.call("reputation_state")
	if is_instance_valid(_faction_runtime) and _faction_runtime.has_method("export_state"):
		faction_state = _faction_runtime.call("export_state")
	return {
		"format_version": STATE_FORMAT_VERSION,
		"locals_by_instance": _locals_by_instance.duplicate(true),
		"global_values": global_values.duplicate(true),
		"journal_indices": journal_indices.duplicate(true),
		"journal_entries": journal_entries.duplicate(true),
		"quest_state": _quest_state.export_state(),
		"magic_menu_enabled": magic_menu_enabled,
		"player_reputation": player_reputation,
		"enabled_capabilities": enabled_capabilities.duplicate(true),
		"active_scripts": _active_scripts.duplicate(true),
		"known_topics": _known_topics.duplicate(true),
		"faction_reputation": faction_reputation.duplicate(true),
		"faction_state": faction_state.duplicate(true),
	}


## Restores a snapshot produced by export_state(). Unknown future versions are rejected.
func restore_state(snapshot: Dictionary) -> bool:
	var version := int(snapshot.get("format_version", 0))
	if version < 1 or version > STATE_FORMAT_VERSION:
		return false
	_locals_by_instance = _dictionary_copy(snapshot.get("locals_by_instance", {}))
	global_values = _dictionary_copy(snapshot.get("global_values", {}))
	if version >= 2 and snapshot.get("quest_state", {}) is Dictionary \
			and not (snapshot.get("quest_state", {}) as Dictionary).is_empty():
		if not _quest_state.restore_state(snapshot["quest_state"]):
			return false
	else:
		journal_indices = _dictionary_copy(snapshot.get("journal_indices", {}))
		journal_entries = _dictionary_copy(snapshot.get("journal_entries", {}))
	magic_menu_enabled = bool(snapshot.get("magic_menu_enabled", false))
	player_reputation = int(snapshot.get("player_reputation", 0))
	enabled_capabilities = _dictionary_copy(snapshot.get("enabled_capabilities", {}))
	_active_scripts = _dictionary_copy(snapshot.get("active_scripts", {}))
	_known_topics = _dictionary_copy(snapshot.get("known_topics", {}))
	if is_instance_valid(_faction_runtime):
		var faction_state: Variant = snapshot.get("faction_state", {})
		if version >= 3 and faction_state is Dictionary and not faction_state.is_empty() \
				and _faction_runtime.has_method("restore_state"):
			if not _faction_runtime.call("restore_state", faction_state):
				return false
		elif _faction_runtime.has_method("restore_reputation_state"):
			_faction_runtime.call("restore_reputation_state",
				_dictionary_copy(snapshot.get("faction_reputation", {})))
	magic_menu_enabled_changed.emit(magic_menu_enabled)
	player_reputation_changed.emit(player_reputation)
	return true


func _dictionary_copy(value: Variant) -> Dictionary:
	return value.duplicate(true) if value is Dictionary else {}


func dispatch(runtime: Node, script_id: String, event: String, instance_id: String,
		menu_mode: bool = false, xbox: bool = false,
		function_values: Dictionary = {}) -> Array[Dictionary]:
	var script_key := script_id.to_lower()
	if _dispatch_stack.size() >= 8 or _dispatch_stack.has(script_key):
		return []
	_dispatch_stack.append(script_key)
	var state_key := "%s::%s" % [instance_id, script_id.to_lower()]
	var local_state: Dictionary = _locals_by_instance.get(state_key, {})
	var result: Dictionary = runtime.execute_tes3_script(
		script_id, event, local_state, journal_indices, menu_mode, xbox,
		global_values, function_values)
	if not bool(result.get("ok", false)):
		script_error.emit(script_id, str(result.get("error", "Script execution failed.")))
		_dispatch_stack.pop_back()
		return []
	_locals_by_instance[state_key] = result.get("local_state", {})
	journal_indices = result.get("journal_state", journal_indices)
	global_values = result.get("global_state", global_values)
	var actions: Array[Dictionary] = []
	var followup_scripts: Array[Dictionary] = []
	for action_value in result.get("actions", []):
		var action: Dictionary = action_value
		actions.append(action)
		match str(action.get("kind", "")):
			"message_box":
				var buttons: PackedStringArray = action.get("buttons", PackedStringArray())
				message_box_requested.emit(str(action.get("text", "")), buttons)
			"enable_magic_menu":
				magic_menu_enabled = true
				magic_menu_enabled_changed.emit(true)
			"disable_magic_menu":
				magic_menu_enabled = false
				magic_menu_enabled_changed.emit(false)
			"enable_map_menu", "enable_player_jumping", "enable_player_fighting", "enable_player_magic":
				enabled_capabilities[str(action.get("kind", ""))] = true
			"journal_update":
				var quest_id := str(action.get("quest_id", ""))
				var journal_index := int(action.get("journal_index", 0))
				var added_entry := bool(action.get("adds_journal_entry", false)) \
					and _quest_state.add_journal_entry(quest_id, journal_index)
				quest_journal_update_requested.emit(quest_id, journal_index,
					str(action.get("quest_title", quest_id)),
					str(action.get("journal_text", "")), added_entry)
			"add_item", "remove_item":
				if not bool(action.get("ok", false)):
					script_error.emit(script_id, str(action.get("error", "Inventory script action failed.")))
				elif str(action.get("kind", "")) == "add_item" \
						and bool(action.get("receiver_is_player", false)):
					var item_script := str(action.get("item_script_id", ""))
					if not item_script.is_empty():
						followup_scripts.append({
							"script_id": item_script,
							"instance_id": "player_inventory::" + str(action.get("item_id", "")).to_lower(),
						})
			"ai_travel", "ai_wander", "force_sneak", "clear_force_sneak", \
			"mod_disposition", "set_fight":
				actor_ai_action_requested.emit(str(action.get("receiver", "")),
					instance_id, action)
			"modify_player_faction_reputation":
				if is_instance_valid(_faction_runtime):
					_faction_runtime.modify_reputation(str(action.get("faction_id", "")),
						int(action.get("value", 0)))
			"modify_player_reputation":
				player_reputation += int(action.get("value", 0))
				player_reputation_changed.emit(player_reputation)
			"set_player_reputation":
				player_reputation = int(action.get("value", 0))
				player_reputation_changed.emit(player_reputation)
			"join_player_faction", "leave_player_faction", \
			"expel_player_faction", "clear_player_faction_expulsion", \
			"raise_player_faction_rank", "lower_player_faction_rank":
				if not is_instance_valid(_faction_runtime):
					script_error.emit(script_id, "Faction state is unavailable.")
					continue
				var faction_id := str(action.get("faction_id", ""))
				var succeeded := false
				match str(action.get("kind", "")):
					"join_player_faction":
						succeeded = _faction_runtime.join_faction(faction_id)
					"leave_player_faction":
						succeeded = _faction_runtime.leave_faction(faction_id)
					"expel_player_faction":
						succeeded = _faction_runtime.expel_faction(faction_id)
					"clear_player_faction_expulsion":
						succeeded = _faction_runtime.clear_expelled(faction_id)
					"raise_player_faction_rank":
						succeeded = _faction_runtime.raise_rank(faction_id)
					"lower_player_faction_rank":
						succeeded = _faction_runtime.lower_rank(faction_id)
				if not succeeded:
					script_error.emit(script_id,
						"Faction command failed for '%s'." % faction_id)
			"start_script":
				var started_id := str(action.get("script_id", ""))
				if not started_id.is_empty():
					_active_scripts[started_id.to_lower()] = started_id
			"stop_script":
				_active_scripts.erase(str(action.get("script_id", "")).to_lower())
			"add_topic":
				var topic_id := str(action.get("topic_id", "")).strip_edges()
				if not topic_id.is_empty():
					_known_topics[topic_id.to_lower()] = topic_id
	for followup in followup_scripts:
		actions.append_array(dispatch(runtime, str(followup.script_id), "OnPCAdd",
			str(followup.instance_id), menu_mode, xbox))
	_dispatch_stack.pop_back()
	return actions


func tick_references(runtime: Node, player: Node3D, delta: float,
		menu_mode: bool = false, xbox: bool = false, game_hour: float = 8.0) -> void:
	_reference_tick_elapsed += delta
	if _reference_tick_elapsed < 0.25:
		return
	var elapsed := _reference_tick_elapsed
	_reference_tick_elapsed = 0.0
	if player == null or not is_instance_valid(player):
		return
	var fargoth_distance_tes3 := 0.0
	if is_instance_valid(_actor_ai_runtime) and _actor_ai_runtime.has_method("distance_to_actor"):
		fargoth_distance_tes3 = float(_actor_ai_runtime.call("distance_to_actor", "Fargoth", player))
	for reference in get_tree().get_nodes_in_group("kagrenac_scripted_reference"):
		if not reference is Node3D or not is_instance_valid(reference):
			continue
		var script_id := str(reference.get_meta("tes3_script_id", ""))
		var instance_id := str(reference.get_meta("kagrenac_reference_key", ""))
		if script_id.is_empty() or instance_id.is_empty():
			continue
		var distance_tes3: float = reference.global_position.distance_to(player.global_position) \
			* TES3_WORLD_UNITS_PER_METER
		var functions := {
			"getdistance:player": distance_tes3,
			"getsecondspassed": elapsed,
			"gamehour": game_hour,
		}
		if is_instance_valid(_actor_ai_runtime) and _actor_ai_runtime.has_method("package_function_values"):
			functions.merge(_actor_ai_runtime.call("package_function_values"), true)
		dispatch(runtime, script_id, "Update", instance_id, menu_mode, xbox, functions)
	for script_key in _active_scripts.keys():
		var script_id := str(_active_scripts.get(script_key, ""))
		var functions := {
			"getdistance:player": fargoth_distance_tes3,
			"getsecondspassed": elapsed,
			"gamehour": game_hour,
		}
		if is_instance_valid(_actor_ai_runtime) and _actor_ai_runtime.has_method("package_function_values"):
			functions.merge(_actor_ai_runtime.call("package_function_values"), true)
		dispatch(runtime, script_id, "Update", "global::" + str(script_key),
			menu_mode, xbox, functions)


func reset_instance(instance_id: String) -> void:
	for key in _locals_by_instance.keys():
		if str(key).begins_with(instance_id + "::"):
			_locals_by_instance.erase(key)


func reset_world() -> void:
	_locals_by_instance.clear()
	global_values.clear()
	_quest_state.reset()
	player_reputation = 0
	_dispatch_stack.clear()
	_active_scripts.clear()
	_known_topics.clear()
	if is_instance_valid(_faction_runtime) and _faction_runtime.has_method("reset"):
		_faction_runtime.reset()
	_reference_tick_elapsed = 0.0
	enabled_capabilities.clear()
	if magic_menu_enabled:
		magic_menu_enabled = false
		magic_menu_enabled_changed.emit(false)
