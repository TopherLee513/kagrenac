extends RefCounted
class_name TES3CharacterCreation

## Engine-side character creation state. The runtime supplies catalog entries;
## this object keeps selection and derived starting values independent of UI.

signal profile_changed(profile: Dictionary)
signal profile_confirmed(profile: Dictionary)

var races: Array[Dictionary] = []
var classes: Array[Dictionary] = []
var birthsigns: Array[Dictionary] = []
var selected_race := ""
var selected_class := ""
var selected_birthsign := ""
var female := false
var character_name := "Player"
var _profile: Dictionary = {}


func set_catalog(race_entries: Array[Dictionary], class_entries: Array[Dictionary],
		birthsign_entries: Array[Dictionary]) -> void:
	races = race_entries.duplicate(true)
	classes = class_entries.duplicate(true)
	birthsigns = birthsign_entries.duplicate(true)
	selected_race = _first_id(races)
	selected_class = _first_id(classes)
	selected_birthsign = _first_id(birthsigns)
	_rebuild_profile()


func select(race_id: String, class_id: String, birthsign_id: String, is_female: bool) -> Dictionary:
	selected_race = race_id
	selected_class = class_id
	selected_birthsign = birthsign_id
	female = is_female
	_rebuild_profile()
	return _profile.duplicate(true)


func set_character_name(value: String) -> void:
	character_name = value.strip_edges()
	if character_name.is_empty():
		character_name = "Player"
	_rebuild_profile()


func confirm() -> Dictionary:
	if _profile.is_empty():
		_rebuild_profile()
	profile_confirmed.emit(_profile.duplicate(true))
	return _profile.duplicate(true)


func profile() -> Dictionary:
	return _profile.duplicate(true)


func _rebuild_profile() -> void:
	var race := _find_id(races, selected_race)
	var character_class := _find_id(classes, selected_class)
	var birthsign := _find_id(birthsigns, selected_birthsign)
	_profile = {
		"character_name": character_name,
		"race_id": selected_race,
		"race_name": str(race.get("name", "")),
		"class_id": selected_class,
		"class_name": str(character_class.get("name", "")),
		"birthsign_id": selected_birthsign,
		"birthsign_name": str(birthsign.get("name", "")),
		"female": female,
		"attributes": race.get("female_attributes" if female else "male_attributes", {}).duplicate(true),
		"skills": race.get("skills", {}).duplicate(true),
		"powers": birthsign.get("powers", []).duplicate(),
		"spells": birthsign.get("spells", []).duplicate(),
	}
	profile_changed.emit(_profile.duplicate(true))


func _first_id(entries: Array[Dictionary]) -> String:
	return str(entries[0].get("id", "")) if not entries.is_empty() else ""


func _find_id(entries: Array[Dictionary], id: String) -> Dictionary:
	for entry in entries:
		if str(entry.get("id", "")) == id:
			return entry
	return {}
