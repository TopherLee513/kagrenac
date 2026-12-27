extends Node
class_name TES3RegionalAudio

## Plays TES3 REGN.SNAM ambience near the active player. Sound IDs and their
## chance bytes come from the loaded CELL's resolved region; asset lookup and
## spatial attenuation remain in GodowindRuntime/Sunder.

var _runtime: Node
var _player: Node3D
var _sound_ids := PackedStringArray()
var _chances := PackedByteArray()
var _rng := RandomNumberGenerator.new()
var _until_next_sound := 0.0


func _ready() -> void:
	_rng.randomize()
	process_mode = Node.PROCESS_MODE_PAUSABLE


func configure(runtime: Node, sound_ids: PackedStringArray,
		sound_chances: PackedByteArray, player: Node3D) -> void:
	_runtime = runtime
	_player = player
	_sound_ids = sound_ids
	_chances = sound_chances
	_until_next_sound = _rng.randf_range(5.0, 11.0) if not sound_ids.is_empty() else 0.0


func _process(delta: float) -> void:
	if (_runtime == null or not is_instance_valid(_runtime)
		or _player == null or not is_instance_valid(_player)
		or _sound_ids.is_empty() or not bool(_player.get("active"))):
		return
	_until_next_sound -= delta
	if _until_next_sound > 0.0:
		return
	_until_next_sound = _rng.randf_range(15.0, 32.0)

	var eligible: Array[String] = []
	for index in range(_sound_ids.size()):
		var chance := int(_chances[index]) if index < _chances.size() else 100
		if chance > 0 and _rng.randi_range(1, 100) <= chance:
			eligible.append(_sound_ids[index])
	if eligible.is_empty():
		return
	var sound_id := eligible[_rng.randi_range(0, eligible.size() - 1)]
	var angle := _rng.randf_range(0.0, TAU)
	var radius := _rng.randf_range(2.0, 8.0)
	var position := _player.global_position + Vector3(cos(angle) * radius, 0.0, sin(angle) * radius)
	_runtime.call("play_sound_effect", sound_id, position)
