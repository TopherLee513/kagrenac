extends Node
class_name TES3FactionRuntime

signal reputation_changed(faction_id: String, reputation: int)

var _reputation_by_faction: Dictionary = {}


func modify_reputation(faction_id: String, amount: int) -> int:
	var key := faction_id.strip_edges().to_lower()
	if key.is_empty():
		return 0
	var reputation := int(_reputation_by_faction.get(key, 0)) + amount
	_reputation_by_faction[key] = reputation
	reputation_changed.emit(faction_id, reputation)
	return reputation


func get_reputation(faction_id: String) -> int:
	return int(_reputation_by_faction.get(faction_id.strip_edges().to_lower(), 0))


func reputation_state() -> Dictionary:
	return _reputation_by_faction.duplicate(true)


func restore_reputation_state(state: Dictionary) -> void:
	_reputation_by_faction.clear()
	for key in state:
		_reputation_by_faction[str(key).strip_edges().to_lower()] = int(state[key])


func reset() -> void:
	_reputation_by_faction.clear()
