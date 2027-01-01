extends Node
class_name TES3FactionRuntime

signal reputation_changed(faction_id: String, reputation: int)
signal membership_changed(faction_id: String, rank: int, expelled: bool)

var _reputation_by_faction: Dictionary = {}
var _rank_by_faction: Dictionary = {}
var _expelled_factions: Dictionary = {}
var _definitions_by_faction: Dictionary = {}

const ATTRIBUTE_NAMES := ["Strength", "Intelligence", "Willpower", "Agility",
	"Speed", "Endurance", "Personality", "Luck"]
const SKILL_NAMES := ["Block", "Armorer", "Medium Armor", "Heavy Armor", "Blunt Weapon",
	"Long Blade", "Axe", "Spear", "Athletics", "Enchant", "Destruction", "Alteration",
	"Illusion", "Conjuration", "Mysticism", "Restoration", "Alchemy", "Unarmored",
	"Security", "Sneak", "Acrobatics", "Light Armor", "Short Blade", "Marksman",
	"Mercantile", "Speechcraft", "Hand-to-hand"]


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
			"ranks": ranks.duplicate(true), "rank_count": mini(ranks.size(), 10),
			"faction_skills": value.get("faction_skills", PackedInt32Array()).duplicate(),
			"favored_attributes": value.get("favored_attributes", PackedInt32Array()).duplicate()}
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


func promotion_status(faction_id: String, attributes: Dictionary,
		skills: Dictionary) -> Dictionary:
	var key := _key(faction_id)
	var current_rank := get_rank(key)
	var definition: Dictionary = _definitions_by_faction.get(key, {})
	var reasons: Array[String] = []
	var result := {"eligible": false, "faction_id": key,
		"current_rank": current_rank, "target_rank": current_rank + 1,
		"skill_requirements_met": false, "reputation_requirement_met": false,
		"rank_requirement_value": 0, "reasons": reasons}
	if current_rank < 0:
		reasons.append("not a current member")
		return result
	if definition.is_empty():
		reasons.append("faction definition is unavailable")
		return result
	var ranks: Array = definition.get("ranks", [])
	var next_rank := current_rank + 1
	if next_rank >= ranks.size():
		reasons.append("already at the highest defined rank")
		return result
	var rank_data: Dictionary = ranks[next_rank]
	var favored_attributes: Array = definition.get("favored_attributes", [])
	var attribute_requirements: Variant = rank_data.get("attribute_requirements", [])
	for index in mini(favored_attributes.size(), attribute_requirements.size()):
		var attribute_id := int(favored_attributes[index])
		var required := int(attribute_requirements[index])
		if required <= 0:
			continue
		if attribute_id < 0 or attribute_id >= ATTRIBUTE_NAMES.size():
			reasons.append("faction has an invalid favored attribute")
			continue
		var attribute_name: String = ATTRIBUTE_NAMES[attribute_id]
		if int(attributes.get(attribute_name, -1)) < required:
			reasons.append("%s must be at least %d" % [attribute_name, required])
	var faction_skills: Variant = definition.get("faction_skills", [])
	var skill1_requirement := int(rank_data.get("skill1_requirement", 0))
	var skill2_requirement := int(rank_data.get("skill2_requirement", 0))
	var skill1_count := 0
	var skill2_count := 0
	for skill_id in faction_skills:
		var index := int(skill_id)
		if index < 0 or index >= SKILL_NAMES.size():
			continue
		var skill_value := int(skills.get(SKILL_NAMES[index], -1))
		if skill_value >= skill1_requirement:
			skill1_count += 1
		if skill_value >= skill2_requirement:
			skill2_count += 1
	if skill1_requirement > 0 and skill1_count < 1:
		reasons.append("at least one faction skill must be %d or higher" % skill1_requirement)
	if skill2_requirement > 0 and skill2_count < 2:
		reasons.append("at least two faction skills must be %d or higher" % skill2_requirement)
	var skill_requirements_met := reasons.is_empty()
	var reputation_requirement := int(rank_data.get("faction_reputation_requirement",
		rank_data.get("reaction", 0)))
	var reputation_requirement_met := get_reputation(key) >= reputation_requirement
	if not reputation_requirement_met:
		reasons.append("faction reputation must be at least %d" % reputation_requirement)
	result["skill_requirements_met"] = skill_requirements_met
	result["reputation_requirement_met"] = reputation_requirement_met
	result["rank_requirement_value"] = 3 if skill_requirements_met and reputation_requirement_met \
		else (1 if skill_requirements_met else (2 if reputation_requirement_met else 0))
	result["eligible"] = reasons.is_empty()
	return result


func promote_if_eligible(faction_id: String, attributes: Dictionary,
		skills: Dictionary) -> bool:
	var status := promotion_status(faction_id, attributes, skills)
	return bool(status["eligible"]) and set_rank(faction_id, int(status["target_rank"]))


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
