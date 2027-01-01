extends Node
class_name TES3FactionRuntime

signal reputation_changed(faction_id: String, reputation: int)
signal membership_changed(faction_id: String, rank: int, expelled: bool)

var _reputation_by_faction: Dictionary = {}
var _rank_by_faction: Dictionary = {}
var _expelled_factions: Dictionary = {}
var _definitions_by_faction: Dictionary = {}


func set_faction_catalog(catalog: Array) -> void:
	var definitions: Dictionary = {}
	for value in catalog:
		if not value is Dictionary:
			continue
		var faction_id := _key(str(value.get("id", "")))
		var ranks: Variant = value.get("ranks", [])
		if faction_id.is_empty() or not ranks is Array:
			continue
		definitions[faction_id] = {"name": str(value.get("name", faction_id)),
			"ranks": ranks.duplicate(true), "rank_count": mini(ranks.size(), 10)}
	_definitions_by_faction = definitions


func faction_definition(faction_id: String) -> Dictionary:
	return _definitions_by_faction.get(_key(faction_id), {}).duplicate(true)


func max_rank(faction_id: String) -> int:
	var key := _key(faction_id)
	if key.is_empty():
		return -1
	var definition: Dictionary = _definitions_by_faction.get(key, {})
	if not definition.is_empty():
		return int(definition.get("rank_count", 0)) - 1
	return 9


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


func join_faction(faction_id: String, rank: int = 0) -> bool:
	var key := _key(faction_id)
	if key.is_empty() or rank < 0 or rank > max_rank(faction_id) \
			or (_definitions_by_faction.size() > 0 and not _definitions_by_faction.has(key)) \
			or _expelled_factions.has(key):
		return false
	_rank_by_faction[key] = rank
	membership_changed.emit(faction_id, rank, false)
	return true


func leave_faction(faction_id: String) -> bool:
	var key := _key(faction_id)
	if key.is_empty() or not _rank_by_faction.has(key):
		return false
	_rank_by_faction.erase(key)
	_expelled_factions.erase(key)
	membership_changed.emit(faction_id, -1, false)
	return true


func has_faction(faction_id: String) -> bool:
	var key := _key(faction_id)
	return not key.is_empty() and _rank_by_faction.has(key) and not _expelled_factions.has(key)


func is_expelled(faction_id: String) -> bool:
	var key := _key(faction_id)
	return not key.is_empty() and _expelled_factions.has(key)


func get_rank(faction_id: String) -> int:
	var key := _key(faction_id)
	if key.is_empty() or _expelled_factions.has(key):
		return -1
	return int(_rank_by_faction.get(key, -1))


func set_rank(faction_id: String, rank: int) -> bool:
	var key := _key(faction_id)
	if key.is_empty() or rank < 0 or rank > max_rank(faction_id) or not has_faction(faction_id):
		return false
	_rank_by_faction[key] = rank
	membership_changed.emit(faction_id, rank, false)
	return true


func raise_rank(faction_id: String) -> bool:
	var rank := get_rank(faction_id)
	return rank >= 0 and set_rank(faction_id, rank + 1)


func lower_rank(faction_id: String) -> bool:
	var rank := get_rank(faction_id)
	return rank > 0 and set_rank(faction_id, rank - 1)


func expel_faction(faction_id: String) -> bool:
	var key := _key(faction_id)
	if key.is_empty() or not _rank_by_faction.has(key):
		return false
	_expelled_factions[key] = true
	membership_changed.emit(faction_id, -1, true)
	return true


func clear_expelled(faction_id: String) -> bool:
	var key := _key(faction_id)
	if key.is_empty() or not _expelled_factions.has(key):
		return false
	_expelled_factions.erase(key)
	membership_changed.emit(faction_id, int(_rank_by_faction.get(key, -1)), false)
	return true


func member_ranks() -> Dictionary:
	var result: Dictionary = {}
	for key in _rank_by_faction:
		if not _expelled_factions.has(key):
			result[key] = int(_rank_by_faction[key])
	return result


func reputation_state() -> Dictionary:
	return _reputation_by_faction.duplicate(true)


func export_state() -> Dictionary:
	return {
		"format_version": 1,
		"reputation": _reputation_by_faction.duplicate(true),
		"member_ranks": _rank_by_faction.duplicate(true),
		"expelled": _expelled_factions.duplicate(true),
	}


func restore_state(state: Dictionary) -> bool:
	if not state.has("format_version"):
		# Older script snapshots stored only the faction reputation map.
		restore_reputation_state(state)
		_rank_by_faction.clear()
		_expelled_factions.clear()
		return true
	if int(state.get("format_version", 0)) != 1:
		return false
	var reputations: Variant = state.get("reputation", {})
	var ranks: Variant = state.get("member_ranks", {})
	var expelled: Variant = state.get("expelled", {})
	if not reputations is Dictionary or not ranks is Dictionary or not expelled is Dictionary:
		return false
	var restored_reputation: Dictionary = {}
	for faction_id in reputations:
		var key := _key(str(faction_id))
		if key.is_empty() or not reputations[faction_id] is int:
			return false
		restored_reputation[key] = int(reputations[faction_id])
	var restored_ranks: Dictionary = {}
	for faction_id in ranks:
		var key := _key(str(faction_id))
		if key.is_empty() or not ranks[faction_id] is int or int(ranks[faction_id]) < 0:
			return false
		if int(ranks[faction_id]) > max_rank(key) \
				or (_definitions_by_faction.size() > 0 and not _definitions_by_faction.has(key)):
			return false
		restored_ranks[key] = int(ranks[faction_id])
	var restored_expelled: Dictionary = {}
	for faction_id in expelled:
		var key := _key(str(faction_id))
		if key.is_empty() or not expelled[faction_id] is bool:
			return false
		if bool(expelled[faction_id]):
			restored_expelled[key] = true
	_reputation_by_faction = restored_reputation
	_rank_by_faction = restored_ranks
	_expelled_factions = restored_expelled
	return true


func restore_reputation_state(state: Dictionary) -> void:
	_reputation_by_faction.clear()
	_rank_by_faction.clear()
	_expelled_factions.clear()
	for key in state:
		_reputation_by_faction[str(key).strip_edges().to_lower()] = int(state[key])


func reset() -> void:
	_reputation_by_faction.clear()
	_rank_by_faction.clear()
	_expelled_factions.clear()


func _key(value: String) -> String:
	return value.strip_edges().to_lower()
