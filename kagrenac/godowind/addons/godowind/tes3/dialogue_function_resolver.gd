extends RefCounted
class_name TES3DialogueFunctionResolver

const SKILL_NAMES := ["Block", "Armorer", "Medium Armor", "Heavy Armor", "Blunt Weapon",
	"Long Blade", "Axe", "Spear", "Athletics", "Enchant", "Destruction", "Alteration",
	"Illusion", "Conjuration", "Mysticism", "Restoration", "Alchemy", "Unarmored",
	"Security", "Sneak", "Acrobatics", "Light Armor", "Short Blade", "Marksman",
	"Mercantile", "Speechcraft", "Hand-to-hand"]
const ATTRIBUTE_NAMES := ["Strength", "Intelligence", "Willpower", "Agility", "Speed",
	"Endurance", "Personality", "Luck"]


static func apply(speaker: Dictionary, player_state: Dictionary,
		player_reputation: int, faction_runtime: Node) -> void:
	var functions: Dictionary = speaker.get("functions", {}).duplicate(true)
	var attributes: Dictionary = player_state.get("attributes", {})
	var skills: Dictionary = player_state.get("skills", {})
	var faction_id := str(speaker.get("faction_id", ""))
	functions["05"] = player_reputation
	functions["06"] = int(player_state.get("level", 1))
	functions["03"] = int(speaker.get("actor_reputation", 0))
	functions["58"] = int(speaker.get("actor_level", 1))
	var maximum_health := maxf(1.0, float(player_state.get("max_health", 1.0)))
	var current_health := float(player_state.get("health", maximum_health))
	functions["07"] = current_health * 100.0 / maximum_health
	functions["08"] = float(player_state.get("magicka", 0.0))
	functions["09"] = float(player_state.get("fatigue", 0.0))
	functions["10"] = int(attributes.get("Strength", 0))
	for skill_index in SKILL_NAMES.size():
		functions["%02d" % (11 + skill_index)] = int(skills.get(SKILL_NAMES[skill_index], 0))
	functions["38"] = 1 if bool(player_state.get("female", false)) else 0
	functions["48"] = int(attributes.get("Intelligence", 0))
	functions["49"] = int(attributes.get("Willpower", 0))
	functions["50"] = int(attributes.get("Agility", 0))
	functions["51"] = int(attributes.get("Speed", 0))
	functions["52"] = int(attributes.get("Endurance", 0))
	functions["53"] = int(attributes.get("Personality", 0))
	functions["54"] = int(attributes.get("Luck", 0))
	functions["61"] = current_health
	var player_gender := 1 if bool(player_state.get("female", false)) else 0
	var speaker_gender := int(speaker.get("actor_gender", -1))
	functions["41"] = 1 if speaker_gender >= 0 and player_gender == speaker_gender else 0
	var player_race := str(player_state.get("race_id", "")).to_lower()
	var speaker_race := str(speaker.get("race_id", "")).to_lower()
	functions["42"] = 1 if not player_race.is_empty() and player_race == speaker_race else 0
	if faction_runtime != null:
		var rank_requirement_value := 0
		var faction_rank := -1
		var expelled := false
		var member := false
		if not faction_id.is_empty():
			var status: Dictionary = faction_runtime.call("promotion_status", faction_id,
				attributes, skills)
			rank_requirement_value = int(status.get("rank_requirement_value", 0))
			faction_rank = int(faction_runtime.call("get_rank", faction_id))
			expelled = bool(faction_runtime.call("is_expelled", faction_id))
			member = bool(faction_runtime.call("has_faction", faction_id))
		functions["02"] = rank_requirement_value
		functions["39"] = 1 if expelled else 0
		functions["43"] = 1 if member else 0
		functions["44"] = faction_rank - int(speaker.get("actor_rank", -1))
	speaker["functions"] = functions
