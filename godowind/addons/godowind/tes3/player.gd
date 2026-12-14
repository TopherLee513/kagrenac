extends CharacterBody3D
class_name TES3Player

const kJumpBufferSeconds := 0.18
const kCoyoteTimeSeconds := 0.12

signal footstep_requested(position: Vector3)
signal equipment_changed(weapon_id: String, spell_id: String)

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
@export var health: float = 30.0
@export var maximum_health: float = 30.0
@export var magicka: float = 30.0
@export var maximum_magicka: float = 30.0
@export var fatigue: float = 30.0
@export var maximum_fatigue: float = 30.0
@export var base_walk_speed: float = 3.0
@export var jump_height: float = 1.5

var game_runtime: Node
var view_camera: Camera3D
var active: bool = false
var sneaking: bool = false
var touch_move := Vector2.ZERO
var touch_jump := false
var _footstep_distance: float = 0.0
var _jump_buffer_seconds := 0.0
var _coyote_time_seconds := 0.0
var equipped_weapon_id := ""
var equipped_spell_id := ""


func set_equipped_weapon(item_id: String) -> void:
	equipped_weapon_id = item_id.strip_edges()
	equipment_changed.emit(equipped_weapon_id, equipped_spell_id)


func set_equipped_spell(spell_id: String) -> void:
	equipped_spell_id = spell_id.strip_edges()
	equipment_changed.emit(equipped_weapon_id, equipped_spell_id)


func configure(runtime: Node, camera: Camera3D) -> void:
	game_runtime = runtime
	view_camera = camera


func set_touch_movement(value: Vector2) -> void:
	touch_move = value.limit_length(1.0)


func set_touch_jump(pressed: bool) -> void:
	touch_jump = pressed
	if pressed:
		_jump_buffer_seconds = kJumpBufferSeconds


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
	var move_input := (keyboard_move + touch_move).limit_length(1.0)
	var wish := right * move_input.x - forward * move_input.y

	var speed := base_walk_speed
	if keyboard_enabled and Input.is_physical_key_pressed(KEY_SHIFT):
		speed *= _gmst("fBaseRunMultiplier", 1.75)
	if sneaking:
		speed *= _gmst("fSneakSpeedMultiplier", 0.75)
	var horizontal_speed := speed
	if wish.length_squared() > 0.0001:
		wish *= speed
		velocity.x = wish.x
		velocity.z = wish.z
	else:
		velocity.x = move_toward(velocity.x, 0.0, horizontal_speed * 5.0 * delta)
		velocity.z = move_toward(velocity.z, 0.0, horizontal_speed * 5.0 * delta)

	var jump_held := (keyboard_enabled and Input.is_physical_key_pressed(KEY_SPACE)) or touch_jump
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
