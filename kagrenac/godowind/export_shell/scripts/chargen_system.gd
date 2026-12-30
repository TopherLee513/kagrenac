extends CanvasLayer

signal profile_completed(profile: Dictionary)

const CharacterCreation = preload("res://addons/godowind/tes3/character_creation.gd")
const NameScreen = preload("res://scenes/chargen_name_screen.tscn")
const RaceScreen = preload("res://scenes/chargen_race_screen.tscn")
const BirthsignScreen = preload("res://scenes/chargen_birthsign_screen.tscn")
const ClassScreen = preload("res://scenes/chargen_class_screen.tscn")

var _backdrop: ColorRect
var _state
var _runtime: Node
var _running := false


func _ready() -> void:
	layer = 50
	process_mode = Node.PROCESS_MODE_ALWAYS
	_backdrop = ColorRect.new()
	_backdrop.color = Color(0.015, 0.012, 0.009, 0.86)
	_backdrop.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_backdrop.mouse_filter = Control.MOUSE_FILTER_STOP
	add_child(_backdrop)


func begin(catalog: Dictionary, runtime: Node, current_profile: Dictionary = {}) -> void:
	if _running:
		return
	_running = true
	_runtime = runtime
	_state = CharacterCreation.new()
	_state.set_catalog(catalog.get("races", []), catalog.get("classes", []),
		catalog.get("birthsigns", []))
	var name_screen := NameScreen.instantiate()
	add_child(name_screen)
	name_screen.initialize(str(current_profile.get("character_name", "Player")))
	var player_name: String = await name_screen.name_submitted
	name_screen.queue_free()
	_state.set_character_name(player_name)

	var race_screen := RaceScreen.instantiate()
	add_child(race_screen)
	race_screen.initialize(_state.races, _runtime, _state.profile())
	var appearance: Dictionary = await race_screen.selection_confirmed
	race_screen.queue_free()
	_state.select_race_gender(str(appearance["race_id"]), bool(appearance["female"]),
		str(appearance["head_id"]), str(appearance["hair_id"]))

	var birthsign_screen := BirthsignScreen.instantiate()
	add_child(birthsign_screen)
	birthsign_screen.initialize(_state.birthsigns, _state.selected_birthsign)
	var birthsign_id: String = await birthsign_screen.selection_confirmed
	birthsign_screen.queue_free()
	_state.select_birthsign(birthsign_id)

	var class_screen := ClassScreen.instantiate()
	add_child(class_screen)
	class_screen.initialize(_state.classes, catalog.get("skills", []), _state.profile())
	var class_choice: Dictionary = await class_screen.selection_confirmed
	class_screen.queue_free()
	_state.select_class(str(class_choice["class_id"]), str(class_choice["class_name"]),
		class_choice["major_skills"], class_choice["minor_skills"])
	profile_completed.emit(_state.confirm())
	queue_free()
