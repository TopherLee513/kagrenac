extends CharacterBody3D
class_name TES3Player

const kJumpBufferSeconds := 0.18
const kCoyoteTimeSeconds := 0.12
const TES3_SKILL_NAMES := ["Block", "Armorer", "Medium Armor", "Heavy Armor", "Blunt Weapon",
	"Long Blade", "Axe", "Spear", "Athletics", "Enchant", "Destruction", "Alteration",
	"Illusion", "Conjuration", "Mysticism", "Restoration", "Alchemy", "Unarmored", "Security",
	"Sneak", "Acrobatics", "Light Armor", "Short Blade", "Marksman", "Mercantile", "Speechcraft",
	"Hand-to-hand"]

signal footstep_requested(position: Vector3)
signal attack_requested
signal cast_requested
signal health_changed(current: float, previous: float)

## TES3 player controller and portable actor-state snapshot.
## Speeds are Godot metres per second; the adapter supplies TES3 GMST values.

@export var attributes: Dictionary = {
	"Strength": 40, "Intelligence": 40, "Willpower": 40, "Agility": 40,
	"Speed": 40, "Endurance": 40, "Personality": 40, "Luck": 40,
}
@export var skills: Dictionary = {
	"Block": 5, "Armorer": 5, "Medium Armor": 5, "Heavy Armor": 5,
	"Blunt Weapon": 5, "Long Blade": 5, "Axe": 5, "Spear": 5,
	"Athletics": 5, "Enchant": 5, "Destruction": 5, "Alteration": 5,
	"Illusion": 5, "Conjuration": 5, "Mysticism": 5, "Restoration": 5,
	"Alchemy": 5, "Unarmored": 5, "Security": 5, "Sneak": 5,
	"Acrobatics": 5, "Light Armor": 5, "Short Blade": 5, "Marksman": 5,
	"Mercantile": 5, "Speechcraft": 5, "Hand-to-hand": 5,
}
@export var level: int = 1
@export var character_name: String = "Player"
@export var max_health: float = 30.0
@export var health: float = 30.0:
	set(value):
		var previous := health
		health = clampf(value, 0.0, max_health)
		if not is_equal_approx(previous, health):
			health_changed.emit(health, previous)
@export var magicka: float = 30.0
@export var fatigue: float = 30.0
@export var base_walk_speed: float = 3.0
@export var jump_height: float = 1.5

var game_runtime: Node
var view_camera: Camera3D
var active: bool = false
var sneaking: bool = false
var touch_move := Vector2.ZERO
var touch_jump := false
var touch_dive := false
var water_surface_y := -INF
var is_swimming := false
var is_underwater := false
var _footstep_distance: float = 0.0
var _jump_buffer_seconds := 0.0
var _coyote_time_seconds := 0.0


func apply_save_state(save: Dictionary) -> void:
	level = maxi(1, int(save.get("level", 1)))
	health = float(save.get("current_health", health))
	magicka = float(save.get("current_magicka", magicka))
	fatigue = float(save.get("current_fatigue", fatigue))
	var values: PackedFloat32Array = save.get("attributes", PackedFloat32Array())
	var names := ["Strength", "Intelligence", "Willpower", "Agility", "Speed", "Endurance", "Personality", "Luck"]
	for index in mini(values.size(), names.size()):
		attributes[names[index]] = values[index]
	set_meta("character_name", str(save.get("character_name", "Player")))
	set_meta("character_class", str(save.get("class_name", "")))
	character_name = str(save.get("character_name", "Player"))
	set_meta("character_race_name", str(save.get("race_name", "")))
	set_meta("character_birthsign_name", str(save.get("birthsign_name", "")))


func export_portable_state() -> Dictionary:
	return {
		"character_name": character_name,
		"level": level,
		"health": health,
		"max_health": max_health,
		"magicka": magicka,
		"fatigue": fatigue,
		"attributes": attributes.duplicate(true),
		"skills": skills.duplicate(true),
		"race_id": str(get_meta("character_race", "")),
		"race_name": str(get_meta("character_race_name", "")),
		"class_id": str(get_meta("character_class", "")),
		"class_name": str(get_meta("character_class_name", "")),
		"birthsign_id": str(get_meta("character_birthsign", "")),
		"birthsign_name": str(get_meta("character_birthsign_name", "")),
		"female": bool(get_meta("character_female", false)),
		"head_id": str(get_meta("character_head", "")),
		"hair_id": str(get_meta("character_hair", "")),
		"power_ids": get_meta("character_power_ids", []).duplicate(true),
	}


func restore_portable_state(state: Dictionary) -> void:
	character_name = str(state.get("character_name", "Player"))
	level = maxi(1, int(state.get("level", 1)))
	max_health = maxf(1.0, float(state.get("max_health", max_health)))
	health = float(state.get("health", health))
	magicka = float(state.get("magicka", magicka))
	fatigue = float(state.get("fatigue", fatigue))
	var saved_attributes: Variant = state.get("attributes", {})
	if saved_attributes is Dictionary:
		attributes = saved_attributes.duplicate(true)
	var saved_skills: Variant = state.get("skills", {})
	if saved_skills is Dictionary:
		skills = saved_skills.duplicate(true)
	set_meta("character_name", character_name)
	set_meta("character_race", str(state.get("race_id", "")))
	set_meta("character_race_name", str(state.get("race_name", "")))
	set_meta("character_class", str(state.get("class_id", "")))
	set_meta("character_class_name", str(state.get("class_name", "")))
	set_meta("character_birthsign", str(state.get("birthsign_id", "")))
	set_meta("character_birthsign_name", str(state.get("birthsign_name", "")))
	set_meta("character_female", bool(state.get("female", false)))
	set_meta("character_head", str(state.get("head_id", "")))
	set_meta("character_hair", str(state.get("hair_id", "")))
	var saved_power_ids: Variant = state.get("power_ids", [])
	set_meta("character_power_ids", saved_power_ids.duplicate(true) if saved_power_ids is Array else [])


func apply_character_profile(profile: Dictionary) -> void:
	character_name = str(profile.get("character_name", "Player"))
	set_meta("character_name", character_name)
	var profile_attributes: Dictionary = profile.get("attributes", {})
	for name in profile_attributes:
		attributes[str(name)] = 40 + int(profile_attributes[name])
	var profile_skills: Dictionary = profile.get("skills", {})
	for name in profile_skills:
		skills[str(name)] = 5 + int(profile_skills[name])
	for skill_id in profile.get("major_skills", []):
		var index := int(skill_id)
		if index >= 0 and index < TES3_SKILL_NAMES.size():
			var skill_name: String = TES3_SKILL_NAMES[index]
			skills[skill_name] = 30 + int(profile_skills.get(skill_name, 0))
	for skill_id in profile.get("minor_skills", []):
		var index := int(skill_id)
		if index >= 0 and index < TES3_SKILL_NAMES.size():
			var skill_name: String = TES3_SKILL_NAMES[index]
			skills[skill_name] = 15 + int(profile_skills.get(skill_name, 0))
	set_meta("character_race", str(profile.get("race_id", "")))
	set_meta("character_race_name", str(profile.get("race_name", "")))
	set_meta("character_class", str(profile.get("class_id", "")))
	set_meta("character_class_name", str(profile.get("class_name", "")))
	set_meta("character_birthsign", str(profile.get("birthsign_id", "")))
	set_meta("character_birthsign_name", str(profile.get("birthsign_name", "")))
	set_meta("character_female", bool(profile.get("female", false)))
	set_meta("character_head", str(profile.get("head_id", "")))
	set_meta("character_hair", str(profile.get("hair_id", "")))
	var power_ids: Array = profile.get("race_powers", []).duplicate()
	for power_id in profile.get("powers", []):
		if not power_ids.has(power_id):
			power_ids.append(power_id)
	for spell_id in profile.get("spells", []):
		if not power_ids.has(spell_id):
			power_ids.append(spell_id)
	set_meta("character_power_ids", power_ids)


func configure(runtime: Node, camera: Camera3D) -> void:
	game_runtime = runtime
	view_camera = camera


func set_touch_movement(value: Vector2) -> void:
	touch_move = value.limit_length(1.0)


func set_touch_jump(pressed: bool) -> void:
	touch_jump = pressed
	if pressed:
		_jump_buffer_seconds = kJumpBufferSeconds


func set_water_surface(level: float) -> void:
	water_surface_y = level


func request_attack() -> void:
	if active:
		attack_requested.emit()


func request_cast() -> void:
	if active:
		cast_requested.emit()


func _physics_process(delta: float) -> void:
	if not active or view_camera == null:
		return
	var keyboard_enabled := Input.mouse_mode == Input.MOUSE_MODE_CAPTURED
	var camera_basis := view_camera.global_transform.basis
	var forward := Vector3(-camera_basis.z.x, 0.0, -camera_basis.z.z).normalized()
	var right := Vector3(camera_basis.x.x, 0.0, camera_basis.x.z).normalized()
	var keyboard_move := Vector2.ZERO
	if keyboard_enabled:
		keyboard_move.x = float(Input.is_physical_key_pressed(KEY_D)) - float(Input.is_physical_key_pressed(KEY_A))
		keyboard_move.y = float(Input.is_physical_key_pressed(KEY_S)) - float(Input.is_physical_key_pressed(KEY_W))
	var controller_move := Vector2.ZERO
	var joypads := Input.get_connected_joypads()
	if not joypads.is_empty():
		var joypad := joypads[0]
		controller_move = Vector2(Input.get_joy_axis(joypad, JOY_AXIS_LEFT_X),
			Input.get_joy_axis(joypad, JOY_AXIS_LEFT_Y))
		controller_move.x += float(Input.is_joy_button_pressed(joypad, JOY_BUTTON_DPAD_RIGHT)) \
			- float(Input.is_joy_button_pressed(joypad, JOY_BUTTON_DPAD_LEFT))
		controller_move.y += float(Input.is_joy_button_pressed(joypad, JOY_BUTTON_DPAD_DOWN)) \
			- float(Input.is_joy_button_pressed(joypad, JOY_BUTTON_DPAD_UP))
		if controller_move.length() < 0.18:
			controller_move = Vector2.ZERO
		else:
			controller_move = controller_move.normalized() * minf(1.0, (controller_move.length() - 0.18) / 0.82)
	var move_input := (keyboard_move + controller_move + touch_move).limit_length(1.0)
	var wish := right * move_input.x - forward * move_input.y
	var camera_y := view_camera.global_position.y
	is_swimming = is_finite(water_surface_y) and water_surface_y > global_position.y + 0.35
	is_underwater = is_swimming and water_surface_y > camera_y

	var speed := base_walk_speed
	if keyboard_enabled and Input.is_physical_key_pressed(KEY_SHIFT):
		speed *= _gmst("fBaseRunMultiplier", 1.75)
	if sneaking:
		speed *= _gmst("fSneakSpeedMultiplier", 0.75)
	var horizontal_speed := speed
	if is_swimming:
		horizontal_speed *= 0.72
	if wish.length_squared() > 0.0001:
		wish *= horizontal_speed
		velocity.x = wish.x
		velocity.z = wish.z
	else:
		velocity.x = move_toward(velocity.x, 0.0, horizontal_speed * 5.0 * delta)
		velocity.z = move_toward(velocity.z, 0.0, horizontal_speed * 5.0 * delta)

	var jump_held := (keyboard_enabled and Input.is_physical_key_pressed(KEY_SPACE)) or touch_jump
	var dive_held := (keyboard_enabled and Input.is_physical_key_pressed(KEY_CTRL)) or touch_dive
	var joy_dive := false
	var joy_swim_up := false
	var joypads_for_vertical := Input.get_connected_joypads()
	if not joypads_for_vertical.is_empty():
		joy_dive = Input.is_joy_button_pressed(joypads_for_vertical[0], JOY_BUTTON_B)
		joy_swim_up = Input.is_joy_button_pressed(joypads_for_vertical[0], JOY_BUTTON_A)
	jump_held = jump_held or joy_swim_up
	if is_swimming:
		var swim_vertical := (1.0 if jump_held else 0.0) - (1.0 if dive_held or joy_dive else 0.0)
		var target_buoyancy := clampf((water_surface_y - global_position.y - 0.8) * 1.6, -1.6, 1.6)
		velocity.y = move_toward(velocity.y, target_buoyancy + swim_vertical * 2.4, 5.5 * delta)
		move_and_slide()
		return
	if jump_held:
		_jump_buffer_seconds = kJumpBufferSeconds
	else:
		_jump_buffer_seconds = maxf(0.0, _jump_buffer_seconds - delta)
	if is_on_floor():
		_coyote_time_seconds = kCoyoteTimeSeconds
	elif _coyote_time_seconds > 0.0:
		_coyote_time_seconds = maxf(0.0, _coyote_time_seconds - delta)

	if _jump_buffer_seconds > 0.0 and (is_on_floor() or _coyote_time_seconds > 0.0):
		velocity.y = sqrt(2.0 * 16.0 * jump_height * _gmst("fJumpMoveBase", 0.75))
		_jump_buffer_seconds = 0.0
		_coyote_time_seconds = 0.0
	elif is_on_floor():
		if velocity.y < 0.0:
			velocity.y = -0.2
	else:
		velocity.y -= maxf(1.0, absf(_gmst("fGravity", 800.0)) / 69.99) * delta
	move_and_slide()
	if is_on_floor():
		var traveled := Vector2(velocity.x, velocity.z).length() * delta
		_footstep_distance += traveled
		if _footstep_distance >= 1.8:
			_footstep_distance = fmod(_footstep_distance, 1.8)
			footstep_requested.emit(global_position)
	else:
		_footstep_distance = 0.0


func _gmst(setting_name: String, fallback: float) -> float:
	if game_runtime != null and game_runtime.has_method("get_gmst_float"):
		return game_runtime.get_gmst_float(setting_name, fallback)
	return fallback
