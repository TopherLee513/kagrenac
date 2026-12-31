extends Node
class_name TES3ActorAIRuntime

const TES3_WORLD_UNITS_PER_METER := 69.99
const TRAVEL_SPEED_METERS_PER_SECOND := 2.4
const ARRIVAL_DISTANCE_METERS := 0.12

var _travel_targets: Dictionary = {}
var _package_done: Dictionary = {}


func execute_action(receiver: String, source_instance_id: String, action: Dictionary) -> void:
	var actor := _find_actor(receiver, source_instance_id)
	if actor == null:
		return
	var actor_key := str(actor.get_instance_id())
	match str(action.get("kind", "")):
		"ai_travel":
			var arguments: Array = action.get("arguments", [])
			if arguments.size() < 3:
				return
			var game_position := Vector3(float(arguments[0]), float(arguments[1]), float(arguments[2]))
			var target := Vector3(game_position.x, game_position.z, -game_position.y) \
				/ TES3_WORLD_UNITS_PER_METER
			_travel_targets[actor_key] = {"actor": actor, "target": target}
			_package_done[actor_key] = false
		"ai_wander":
			_travel_targets.erase(actor_key)
			_package_done[actor_key] = true
		"force_sneak":
			actor.set_meta("kagrenac_force_sneak", true)
		"clear_force_sneak":
			actor.set_meta("kagrenac_force_sneak", false)
		"mod_disposition":
			var disposition := int(actor.get_meta("kagrenac_disposition", 50))
			actor.set_meta("kagrenac_disposition", clampi(disposition + int(action.get("value", 0)), 0, 100))
		"set_fight":
			actor.set_meta("kagrenac_fight_value", clampi(int(action.get("value", 0)), 0, 100))


func package_function_values() -> Dictionary:
	var values := {}
	for actor in get_tree().get_nodes_in_group("kagrenac_actor"):
		if not actor is Node3D or not is_instance_valid(actor):
			continue
		var actor_name := str(actor.get_meta("kagrenac_actor_name", "")).to_lower()
		if not actor_name.is_empty():
			values["getaipackagedone:%s" % actor_name] = bool(
				_package_done.get(str(actor.get_instance_id()), true))
	return values


func distance_to_actor(receiver: String, target: Node3D) -> float:
	var actor := _find_actor(receiver, "")
	if actor == null or not is_instance_valid(target):
		return 0.0
	return actor.global_position.distance_to(target.global_position) * TES3_WORLD_UNITS_PER_METER


func get_actor_disposition(receiver: String) -> int:
	var actor := _find_actor(receiver, "")
	if actor == null:
		return -1
	return int(actor.get_meta("kagrenac_disposition", -1))


func _process(delta: float) -> void:
	for actor_key in _travel_targets.keys():
		var package: Dictionary = _travel_targets[actor_key]
		var actor: Node3D = package.get("actor")
		if not is_instance_valid(actor):
			_travel_targets.erase(actor_key)
			_package_done.erase(actor_key)
			continue
		var target: Vector3 = package.get("target", actor.global_position)
		actor.global_position = actor.global_position.move_toward(
			target, TRAVEL_SPEED_METERS_PER_SECOND * delta)
		if actor.global_position.distance_to(target) <= ARRIVAL_DISTANCE_METERS:
			actor.global_position = target
			_travel_targets.erase(actor_key)
			_package_done[actor_key] = true


func _find_actor(receiver: String, source_instance_id: String) -> Node3D:
	var wanted := receiver.strip_edges().to_lower()
	for value in get_tree().get_nodes_in_group("kagrenac_actor"):
		var actor := value as Node3D
		if actor == null:
			continue
		if not wanted.is_empty() and str(actor.get_meta("kagrenac_actor_name", "")).to_lower() == wanted:
			return actor
		if wanted.is_empty() and str(actor.get_meta("kagrenac_reference_key", "")) == source_instance_id:
			return actor
	return null
