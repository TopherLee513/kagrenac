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
	if _key(quest_id).is_empty():
		return false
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
	if _key(quest_id).is_empty() or _key(objective_id).is_empty() or state.strip_edges().is_empty():
		return
	var record := _get_or_create(quest_id)
	var objectives: Dictionary = record.get("objectives", {})
	objectives[_key(objective_id)] = {"id": objective_id, "state": state}
	record["objectives"] = objectives
	_write(quest_id, record)


func set_variable(quest_id: String, variable_id: String, value: Variant) -> void:
	if _key(quest_id).is_empty() or _key(variable_id).is_empty():
		return
	var record := _get_or_create(quest_id)
	var variables: Dictionary = record.get("variables", {})
	variables[_key(variable_id)] = value
	record["variables"] = variables
	_write(quest_id, record)


func set_status(quest_id: String, status: String) -> void:
	if _key(quest_id).is_empty():
		return
	var normalized_status := status.strip_edges().to_lower()
	if not _is_valid_status(normalized_status):
		return
	var record := _get_or_create(quest_id)
	record["status"] = normalized_status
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
	var quests_value: Variant = snapshot.get("quests", {})
	if not quests_value is Dictionary:
		return false
	var restored_quests: Dictionary = {}
	for quest_key in quests_value:
		var source_record: Variant = quests_value[quest_key]
		if not source_record is Dictionary:
			return false
		var record: Dictionary = source_record.duplicate(true)
		var quest_id := str(record.get("id", quest_key)).strip_edges()
		if quest_id.is_empty():
			return false
		var quest_key_normalized := _key(quest_id)
		if restored_quests.has(quest_key_normalized):
			return false
		var stage_value: Variant = record.get("stage", 0)
		var entries_value: Variant = record.get("journal_entries", [])
		var objectives_value: Variant = record.get("objectives", {})
		var variables_value: Variant = record.get("variables", {})
		if not stage_value is int or not entries_value is Array \
				or not objectives_value is Dictionary or not variables_value is Dictionary:
			return false
		var normalized_entries: Array[int] = []
		for entry_value in entries_value:
			if not entry_value is int:
				return false
			var entry_id := int(entry_value)
			if not normalized_entries.has(entry_id):
				normalized_entries.append(entry_id)
		var default_status := "active" if int(stage_value) > 0 or not normalized_entries.is_empty() else "inactive"
		var status := str(record.get("status", default_status)).strip_edges().to_lower()
		if not _is_valid_status(status):
			return false
		record["id"] = quest_id
		record["journal_entries"] = normalized_entries
		record["status"] = status
		restored_quests[quest_key_normalized] = record
	var journal_order_value: Variant = snapshot.get("journal_order", [])
	if not journal_order_value is Array:
		return false
	var restored_journal_order: Array[Dictionary] = []
	var ordered_keys: Dictionary = {}
	for entry_value in journal_order_value:
		if not entry_value is Dictionary:
			return false
		var quest_id := str(entry_value.get("quest_id", "")).strip_edges()
		var entry_id_value: Variant = entry_value.get("entry_id", -1)
		if quest_id.is_empty() or not entry_id_value is int:
			return false
		var normalized_quest_id := _key(quest_id)
		var record: Dictionary = restored_quests.get(normalized_quest_id, {})
		var entries: Array = record.get("journal_entries", [])
		var entry_id := int(entry_id_value)
		var order_key := "%s::%d" % [normalized_quest_id, entry_id]
		if entries.has(entry_id) and not ordered_keys.has(order_key):
			restored_journal_order.append({"quest_id": str(record.get("id", quest_id)),
				"entry_id": entry_id})
			ordered_keys[order_key] = true
	for quest_key in restored_quests:
		var record: Dictionary = restored_quests[quest_key]
		for entry_id in record.get("journal_entries", []):
			var order_key := "%s::%d" % [quest_key, int(entry_id)]
			if ordered_keys.has(order_key):
				continue
			restored_journal_order.append({"quest_id": str(record.get("id", quest_key)),
				"entry_id": int(entry_id)})
			ordered_keys[order_key] = true
	_quests = restored_quests
	_journal_order = restored_journal_order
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


func _is_valid_status(value: String) -> bool:
	return value in ["inactive", "active", "completed", "failed", "suspended"]
