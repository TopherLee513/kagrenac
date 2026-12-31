extends RefCounted
class_name KagrenacQuestStateStore

## Engine-neutral quest progress shared by TES3 and future TES4/FO3/FNV adapters.
const FORMAT_VERSION := 2

var _quests: Dictionary = {}
var _journal_order: Array[Dictionary] = []


func get_stage(quest_id: String) -> int:
	var record: Dictionary = _quests.get(_key(quest_id), {})
	return int(record.get("stage", 0))


func set_stage(quest_id: String, stage: int) -> void:
	var record := _get_or_create(quest_id)
	record["stage"] = stage
	if stage > 0 and str(record.get("status", "inactive")) == "inactive":
		record["status"] = "active"
	_write(quest_id, record)


func add_journal_entry(quest_id: String, entry_id: int) -> bool:
	var record := _get_or_create(quest_id)
	var entries: Array = record.get("journal_entries", [])
	if entries.has(entry_id):
		return false
	entries.append(entry_id)
	record["journal_entries"] = entries
	_journal_order.append({"quest_id": str(record.get("id", quest_id)), "entry_id": entry_id})
	if entry_id > 0 and str(record.get("status", "inactive")) == "inactive":
		record["status"] = "active"
	_write(quest_id, record)
	return true


func set_objective(quest_id: String, objective_id: String, state: String) -> void:
	var record := _get_or_create(quest_id)
	var objectives: Dictionary = record.get("objectives", {})
	objectives[_key(objective_id)] = {"id": objective_id, "state": state}
	record["objectives"] = objectives
	_write(quest_id, record)


func set_variable(quest_id: String, variable_id: String, value: Variant) -> void:
	var record := _get_or_create(quest_id)
	var variables: Dictionary = record.get("variables", {})
	variables[_key(variable_id)] = value
	record["variables"] = variables
	_write(quest_id, record)


func set_status(quest_id: String, status: String) -> void:
	var record := _get_or_create(quest_id)
	record["status"] = status.strip_edges().to_lower()
	_write(quest_id, record)


func get_quest(quest_id: String) -> Dictionary:
	return (_quests.get(_key(quest_id), {}) as Dictionary).duplicate(true)


func journal_stage_map() -> Dictionary:
	var result := {}
	for key in _quests:
		var record: Dictionary = _quests[key]
		result[key] = int(record.get("stage", 0))
	return result


func journal_entry_map() -> Dictionary:
	var result := {}
	for key in _quests:
		var record: Dictionary = _quests[key]
		var entries: Array = record.get("journal_entries", [])
		if not entries.is_empty():
			result[key] = entries.duplicate(true)
	return result


func replace_journal_stages(stage_map: Dictionary) -> void:
	for key in _quests.keys():
		var record: Dictionary = _quests[key]
		record.erase("stage")
		_quests[key] = record
	for quest_id in stage_map:
		set_stage(str(quest_id), int(stage_map[quest_id]))


func replace_journal_entries(entry_map: Dictionary) -> void:
	_journal_order.clear()
	for key in _quests.keys():
		var record: Dictionary = _quests[key]
		record["journal_entries"] = []
		_quests[key] = record
	for quest_id in entry_map:
		var record := _get_or_create(str(quest_id))
		var entries: Variant = entry_map[quest_id]
		record["journal_entries"] = entries.duplicate(true) if entries is Array else []
		_write(str(quest_id), record)
	_rebuild_journal_order()


func export_state() -> Dictionary:
	return {"format_version": FORMAT_VERSION, "quests": _quests.duplicate(true),
		"journal_order": _journal_order.duplicate(true)}


func restore_state(snapshot: Dictionary) -> bool:
	var version := int(snapshot.get("format_version", 0))
	if version < 1 or version > FORMAT_VERSION:
		return false
	var quests: Variant = snapshot.get("quests", {})
	if not quests is Dictionary:
		return false
	_quests.clear()
	_journal_order.clear()
	for quest_key in quests:
		if not quests[quest_key] is Dictionary:
			continue
		var record: Dictionary = quests[quest_key].duplicate(true)
		var quest_id := str(record.get("id", quest_key)).strip_edges()
		if quest_id.is_empty():
			continue
		record["id"] = quest_id
		_quests[_key(quest_id)] = record
	var journal_order: Variant = snapshot.get("journal_order", [])
	if snapshot.has("journal_order") and journal_order is Array:
		var ordered_keys := {}
		for entry_value in journal_order:
			if not entry_value is Dictionary:
				continue
			var quest_id := str(entry_value.get("quest_id", "")).strip_edges()
			var entry_id := int(entry_value.get("entry_id", -1))
			var record: Dictionary = _quests.get(_key(quest_id), {})
			var entries: Array = record.get("journal_entries", [])
			var order_key := "%s::%d" % [_key(quest_id), entry_id]
			if entries.has(entry_id) and not ordered_keys.has(order_key):
				_journal_order.append({"quest_id": str(record.get("id", quest_id)),
					"entry_id": entry_id})
				ordered_keys[order_key] = true
		for quest_key in _quests:
			var record: Dictionary = _quests[quest_key]
			for entry_id in record.get("journal_entries", []):
				var order_key := "%s::%d" % [quest_key, int(entry_id)]
				if ordered_keys.has(order_key):
					continue
				_journal_order.append({"quest_id": str(record.get("id", quest_key)),
					"entry_id": int(entry_id)})
				ordered_keys[order_key] = true
	else:
		_rebuild_journal_order()
	return true


func reset() -> void:
	_quests.clear()
	_journal_order.clear()


func journal_order() -> Array[Dictionary]:
	return _journal_order.duplicate(true)


func _get_or_create(quest_id: String) -> Dictionary:
	var key := _key(quest_id)
	if key.is_empty():
		return {}
	if not _quests.has(key):
		_quests[key] = {"id": quest_id.strip_edges(), "stage": 0,
			"journal_entries": [], "objectives": {}, "variables": {}, "status": "inactive"}
	return (_quests[key] as Dictionary).duplicate(true)


func _write(quest_id: String, record: Dictionary) -> void:
	var key := _key(quest_id)
	if not key.is_empty():
		_quests[key] = record


func _rebuild_journal_order() -> void:
	_journal_order.clear()
	for quest_key in _quests:
		var record: Dictionary = _quests[quest_key]
		for entry_id in record.get("journal_entries", []):
			_journal_order.append({"quest_id": str(record.get("id", quest_key)),
				"entry_id": int(entry_id)})


func _key(value: String) -> String:
	return value.strip_edges().to_lower()
