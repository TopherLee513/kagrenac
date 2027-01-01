extends SceneTree

const ScriptRuntime = preload("res://addons/godowind/tes3/mwscript_runtime.gd")
const FactionRuntime = preload("res://addons/godowind/tes3/faction_runtime.gd")
const DialogueFunctionResolver = preload("res://addons/godowind/tes3/dialogue_function_resolver.gd")

var _failures := 0


func _initialize() -> void:
	call_deferred("_run")


func _run() -> void:
	var faction_runtime := FactionRuntime.new()
	var script_runtime := ScriptRuntime.new()
	root.add_child(faction_runtime)
	root.add_child(script_runtime)
	faction_runtime.set_faction_catalog([
		{"id": "Fighters Guild", "name": "Fighters Guild", "ranks": [
			{"name": "Associate"}, {"name": "Protector",
				"attribute_requirements": PackedInt32Array([40, 45]), "skill1_requirement": 30,
				"skill2_requirement": 20, "faction_reputation_requirement": 5}],
			"favored_attributes": PackedInt32Array([0, 5]),
			"faction_skills": PackedInt32Array([5, 3, 6, -1, -1, -1, -1])},
		{"id": "Mages Guild", "name": "Mages Guild", "ranks": [{"name": "Associate"}]},
	])
	script_runtime.set_faction_runtime(faction_runtime)
	script_runtime._locals_by_instance["ref::quest_script"] = {"stage": 4.0}
	script_runtime.global_values["quest_global"] = 1.0
	var journal_indices: Dictionary = script_runtime.journal_indices
	journal_indices["quest_id"] = 20
	script_runtime.journal_indices = journal_indices
	var journal_entries: Dictionary = script_runtime.journal_entries
	journal_entries["quest_id"] = [10, 20]
	script_runtime.journal_entries = journal_entries
	script_runtime.enabled_capabilities["enable_player_fighting"] = true
	script_runtime._active_scripts["world_script"] = "World_Script"
	script_runtime._known_topics["latest_topic"] = "Latest Topic"
	script_runtime._quest_state.set_objective("quest_id", "collect_evidence", "active")
	script_runtime._quest_state.set_variable("quest_id", "evidence_count", 2)
	script_runtime._quest_state.set_status("quest_id", "active")
	faction_runtime.modify_reputation("fighters guild", 5)
	var promotion_attributes := {"Strength": 40, "Endurance": 45}
	var promotion_skills := {"Long Blade": 30, "Heavy Armor": 20, "Axe": 10}
	if not faction_runtime.join_faction("Fighters Guild"):
		_fail("player could not join Fighters Guild")
	var promotion := faction_runtime.promotion_status("Fighters Guild",
		promotion_attributes, promotion_skills)
	if not promotion.get("eligible", false) or int(promotion.get("target_rank", -1)) != 1 \
			or int(promotion.get("rank_requirement_value", -1)) != 3:
		_fail("valid faction promotion requirements were rejected: %s" % str(promotion))
	script_runtime.player_reputation = 42
	var dialogue_state := {"attributes": {"Strength": 40, "Intelligence": 51,
		"Willpower": 52, "Agility": 53, "Speed": 54, "Endurance": 45,
		"Personality": 55, "Luck": 56}, "skills": {"Block": 7, "Long Blade": 30,
		"Heavy Armor": 20},
		"level": 4, "health": 36.0, "max_health": 40.0, "magicka": 25.0,
		"fatigue": 17.0, "female": true, "race_id": "dark elf"}
	var dialogue_speaker := {"faction_id": "Fighters Guild", "actor_rank": 1,
		"actor_gender": 1, "actor_reputation": 8, "actor_level": 7,
		"race_id": "dark elf"}
	DialogueFunctionResolver.apply(dialogue_speaker, dialogue_state,
		script_runtime.player_reputation, faction_runtime)
	var dialogue_functions: Dictionary = dialogue_speaker["functions"]
	if int(dialogue_functions.get("02", -1)) != 3 \
			or int(dialogue_functions.get("03", -1)) != 8 \
			or int(dialogue_functions.get("05", -1)) != 42 \
			or int(dialogue_functions.get("06", -1)) != 4 \
			or not is_equal_approx(float(dialogue_functions.get("07", -1.0)), 90.0) \
			or int(dialogue_functions.get("10", -1)) != 40 \
			or int(dialogue_functions.get("11", -1)) != 7 \
			or int(dialogue_functions.get("16", -1)) != 30 \
			or int(dialogue_functions.get("38", -1)) != 1 \
			or int(dialogue_functions.get("41", -1)) != 1 \
			or int(dialogue_functions.get("42", -1)) != 1 \
			or int(dialogue_functions.get("43", -1)) != 1 \
			or int(dialogue_functions.get("44", 0)) != -1 \
			or int(dialogue_functions.get("48", -1)) != 51 \
			or int(dialogue_functions.get("54", -1)) != 56 \
			or int(dialogue_functions.get("58", -1)) != 7 \
			or not is_equal_approx(float(dialogue_functions.get("61", -1.0)), 36.0):
		_fail("TES3 dialogue player/stat/faction function values are incomplete: %s" % str(dialogue_functions))
	var low_attributes := promotion_attributes.duplicate()
	low_attributes["Endurance"] = 44
	var low_attribute_status := faction_runtime.promotion_status("Fighters Guild",
		low_attributes, promotion_skills)
	if low_attribute_status.get("eligible", true) \
			or int(low_attribute_status.get("rank_requirement_value", -1)) != 2:
		_fail("promotion ignored a favored attribute requirement")
	var low_skills := promotion_skills.duplicate()
	low_skills["Heavy Armor"] = 19
	var low_skill_status := faction_runtime.promotion_status("Fighters Guild",
		promotion_attributes, low_skills)
	if low_skill_status.get("eligible", true) \
			or int(low_skill_status.get("rank_requirement_value", -1)) != 2:
		_fail("promotion ignored the two-skill requirement")
	faction_runtime.modify_reputation("Fighters Guild", -1)
	var low_reputation_status := faction_runtime.promotion_status("Fighters Guild",
		promotion_attributes, promotion_skills)
	if low_reputation_status.get("eligible", true) \
			or int(low_reputation_status.get("rank_requirement_value", -1)) != 1:
		_fail("promotion ignored the faction reputation requirement")
	faction_runtime.modify_reputation("Fighters Guild", 1)
	if not faction_runtime.promote_if_eligible("Fighters Guild", promotion_attributes,
		promotion_skills) or faction_runtime.get_rank("Fighters Guild") != 1:
		_fail("eligible promotion did not update the faction rank")
	if not faction_runtime.join_faction("Fighters Guild") or not faction_runtime.raise_rank("fighters guild"):
		_fail("scripted faction rank command could not set an explicit rank")
	if faction_runtime.max_rank("Fighters Guild") != 1 \
			or faction_runtime.raise_rank("Fighters Guild") \
			or faction_runtime.set_rank("Fighters Guild", 2):
		_fail("player faction rank ignored the loaded faction rank cap")
	if not faction_runtime.join_faction("Mages Guild") or not faction_runtime.expel_faction("Mages Guild"):
		_fail("player faction expulsion could not be initialized")
	var expelled_speaker := {"faction_id": "Mages Guild", "actor_rank": 0,
		"actor_gender": 0, "race_id": "dark elf"}
	DialogueFunctionResolver.apply(expelled_speaker, dialogue_state,
		script_runtime.player_reputation, faction_runtime)
	var expelled_functions: Dictionary = expelled_speaker["functions"]
	if int(expelled_functions.get("39", 0)) != 1 \
			or int(expelled_functions.get("43", 1)) != 0:
		_fail("dialogue conditions did not observe faction expulsion")

	var snapshot: Dictionary = script_runtime.export_state()
	script_runtime.reset_world()
	if not script_runtime.restore_state(snapshot):
		_fail("valid TES3 script-state snapshot was rejected")
	if script_runtime._locals_by_instance.get("ref::quest_script", {}).get("stage") != 4.0:
		_fail("object script locals did not round-trip")
	if script_runtime.global_values.get("quest_global") != 1.0:
		_fail("global values did not round-trip")
	if script_runtime.journal_indices.get("quest_id") != 20 \
			or script_runtime.journal_entries.get("quest_id") != [10, 20]:
		_fail("journal stages or displayed entries did not round-trip: %s / %s" % [
			str(script_runtime.journal_indices), str(script_runtime.journal_entries)])
	var portable_quest: Dictionary = script_runtime._quest_state.get_quest("quest_id")
	if portable_quest.get("status") != "active" \
			or portable_quest.get("objectives", {}).get("collect_evidence", {}).get("state") != "active" \
			or portable_quest.get("variables", {}).get("evidence_count") != 2:
		_fail("portable objective, quest variable, or lifecycle state did not round-trip")
	if not script_runtime.enabled_capabilities.get("enable_player_fighting", false):
		_fail("enabled gameplay capability did not round-trip")
	if script_runtime._active_scripts.get("world_script") != "World_Script":
		_fail("active script did not round-trip")
	if not script_runtime.known_topics().has("Latest Topic"):
		_fail("learned dialogue topic did not round-trip")
	if faction_runtime.get_reputation("Fighters Guild") != 5:
		_fail("faction reputation did not round-trip case-insensitively")
	if faction_runtime.get_rank("Fighters Guild") != 1 \
			or faction_runtime.get_rank("Mages Guild") != -1 \
			or not faction_runtime.is_expelled("Mages Guild"):
		_fail("faction memberships, ranks, or expulsion did not round-trip")
	if not faction_runtime.clear_expelled("Mages Guild") \
			or faction_runtime.get_rank("Mages Guild") != 0:
		_fail("clearing expulsion did not restore the saved faction rank")
	if script_runtime.restore_state({"format_version": 4}):
		_fail("unknown future snapshot version was accepted")
	if script_runtime._quest_state.restore_state({
			"format_version": 2,
			"quests": {"broken_quest": "invalid record"},
			"journal_order": [],
		}):
		_fail("malformed quest state was accepted")
	var preserved_quest: Dictionary = script_runtime._quest_state.get_quest("quest_id")
	if preserved_quest.get("stage") != 20 or preserved_quest.get("variables", {}).get("evidence_count") != 2:
		_fail("rejected quest state changed the existing quest snapshot")
	var journal_order_count := script_runtime._quest_state.journal_order().size()
	if script_runtime._quest_state.add_journal_entry("", 99) \
			or script_runtime._quest_state.journal_order().size() != journal_order_count:
		_fail("empty quest ID added a journal entry")
	script_runtime._quest_state.set_status("quest_id", "unknown")
	if script_runtime._quest_state.get_quest("quest_id").get("status") != "active":
		_fail("unknown lifecycle status changed quest state")
	if not script_runtime._quest_state.restore_state({
			"format_version": 1,
			"quests": {"legacy_quest": {"id": "Legacy Quest", "stage": 10,
				"journal_entries": [5]}},
		}):
		_fail("legacy quest-state snapshot was rejected")
	var legacy_quest: Dictionary = script_runtime._quest_state.get_quest("Legacy Quest")
	var legacy_order: Array[Dictionary] = script_runtime._quest_state.journal_order()
	if legacy_quest.get("status") != "active" or legacy_order.size() != 1 \
			or int(legacy_order[0].get("entry_id", -1)) != 5:
		_fail("legacy quest-state snapshot did not rebuild lifecycle and journal order")
	if _failures > 0:
		quit(1)
		return
	print("MWSCRIPT_STATE_PASS")
	quit(0)


func _fail(message: String) -> void:
	_failures += 1
	printerr("FAIL: " + message)
