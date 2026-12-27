extends SceneTree

const DoorActivator = preload("res://addons/godowind/tes3/door_activator.gd")

var transition_count := 0


func _initialize() -> void:
	call_deferred("_run")


func _run() -> void:
	var local_door := _make_door()
	root.add_child(local_door)
	var unlocked := {}
	var inspection := {"locked": true, "lock_id": "fixture:door"}
	local_door.set_meta("kagrenac_inspection", inspection)
	var unlock_event := InputEventKey.new()
	unlock_event.keycode = KEY_U
	unlock_event.pressed = true
	if not DoorActivator.is_unlock_key(unlock_event, true, true):
		_fail("debug U key was not recognized while walking")
	if DoorActivator.is_unlock_key(unlock_event, false, true) \
		or DoorActivator.is_unlock_key(unlock_event, true, false):
		_fail("debug U key was accepted outside debug walking mode")
	if not DoorActivator.is_locked(inspection, unlocked):
		_fail("locked door was treated as unlocked")
	if local_door.get_meta("kagrenac_open", false):
		_fail("locked door opened before debug unlock")
	if not DoorActivator.unlock(inspection, unlocked):
		_fail("debug unlock did not unlock the targeted door")
	if DoorActivator.is_locked(inspection, unlocked):
		_fail("debug-unlocked door remained locked")
	var door_states := {}
	var open_tween := DoorActivator.toggle(local_door, door_states)
	if open_tween == null:
		_fail("unlocked local door did not start opening")
	await open_tween.finished
	if not local_door.get_meta("kagrenac_open", false):
		_fail("debug unlock did not allow local door to open")
	if not is_equal_approx(local_door.rotation.y, PI / 2.0):
		_fail("door collision did not rotate with the open state")
	var local_mesh := local_door.get_meta("kagrenac_door_mesh") as MeshInstance3D
	if not is_equal_approx(local_mesh.rotation.y, PI / 2.0):
		_fail("door mesh did not reach the open state")
	var reloaded_door := _make_door()
	reloaded_door.set_meta("kagrenac_inspection", inspection)
	root.add_child(reloaded_door)
	DoorActivator.restore_state(reloaded_door, door_states)
	if not reloaded_door.get_meta("kagrenac_open", false) \
		or not is_equal_approx(reloaded_door.rotation.y, PI / 2.0):
		_fail("door open state did not survive a simulated cell unload and reload")

	var close_tween := DoorActivator.toggle(local_door, door_states)
	if close_tween == null:
		_fail("open local door did not start closing")
	await close_tween.finished
	if local_door.get_meta("kagrenac_open", true):
		_fail("local door did not close")
	if not is_equal_approx(local_door.rotation.y, 0.0):
		_fail("door collision did not return to the closed state")
	if bool(door_states.get("fixture:door", true)):
		_fail("closed state was not saved for the next cell reload")

	var destination_door := _make_door()
	root.add_child(destination_door)
	destination_door.set_meta("kagrenac_dest_pos", Vector3.ZERO)
	destination_door.set_meta("kagrenac_inspection", {"kind": "door"})
	var destination_states := {}
	await DoorActivator.activate(destination_door, Callable(self, "_on_transition"), destination_states)
	if transition_count != 1:
		_fail("destination door did not transition immediately")
	if destination_door.get_meta("kagrenac_open", false) or not destination_states.is_empty():
		_fail("destination door played or persisted a local open animation state")
	await DoorActivator.activate(destination_door, Callable(self, "_on_transition"), destination_states)
	if transition_count != 2:
		_fail("destination door could not be activated again")

	print("DOOR_ACTIVATOR_PASS")
	quit(0)


func _make_door() -> StaticBody3D:
	var body := StaticBody3D.new()
	var collision := CollisionShape3D.new()
	var shape := BoxShape3D.new()
	shape.size = Vector3(1.0, 2.0, 0.1)
	collision.shape = shape
	body.add_child(collision)
	var mesh := MeshInstance3D.new()
	body.add_child(mesh)
	body.set_meta("kagrenac_door_mesh", mesh)
	body.set_meta("kagrenac_closed_yaw", 0.0)
	body.set_meta("kagrenac_inspection", {"kind": "door", "lock_id": "fixture:door"})
	return body


func _on_transition(_body: Node3D) -> void:
	transition_count += 1


func _fail(message: String) -> void:
	push_error(message)
	quit(1)
