extends SceneTree

const ActorGrounding = preload("res://addons/godowind/tes3/actor_grounding.gd")


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var world_root := Node3D.new()
	world_root.name = "GroundingFixture"
	root.add_child(world_root)

	var floor_body := StaticBody3D.new()
	floor_body.name = "Floor"
	var floor_shape := CollisionShape3D.new()
	var floor_box := BoxShape3D.new()
	floor_box.size = Vector3(40.0, 0.2, 40.0)
	floor_shape.shape = floor_box
	floor_body.add_child(floor_shape)
	floor_body.position.y = -0.1
	world_root.add_child(floor_body)

	var actor := CharacterBody3D.new()
	actor.name = "FixtureActor"
	actor.position = Vector3(0.0, 4.0, 0.0)
	actor.set_meta("kagrenac_ground_snap_offset", 0.0)
	var actor_shape := CollisionShape3D.new()
	var capsule := CapsuleShape3D.new()
	capsule.radius = 0.4
	capsule.height = 1.8
	actor_shape.shape = capsule
	actor_shape.position.y = 0.9
	actor.add_child(actor_shape)
	world_root.add_child(actor)

	await physics_frame
	ActorGrounding.snap_nodes_to_ground(
		[actor], world_root.get_world_3d().direct_space_state, [], 12.0, 2.5)
	if not is_equal_approx(actor.global_position.y, 0.02):
		printerr("FAIL: actor did not land on the floor: y=%f" % actor.global_position.y)
		quit(1)
		return
	if not actor.has_meta("kagrenac_grounded"):
		printerr("FAIL: successfully snapped actor was not marked grounded")
		quit(1)
		return
	print("ACTOR_GROUNDING_PASS")
	quit(0)
