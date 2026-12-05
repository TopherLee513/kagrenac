extends RefCounted


static func is_locked(detail: Dictionary, unlocked: Dictionary) -> bool:
	return bool(detail.get("locked", false)) and not unlocked.has(detail.get("lock_id", ""))


static func is_unlock_key(event: InputEvent, debug_mode: bool, on_foot: bool) -> bool:
	return debug_mode and on_foot and event is InputEventKey and event.pressed \
		and not event.echo and event.keycode == KEY_U


static func unlock(detail: Dictionary, unlocked: Dictionary) -> bool:
	if not is_locked(detail, unlocked):
		return false
	unlocked[detail.get("lock_id", "")] = true
	return true


static func activate(body: Node3D, transition: Callable) -> void:
	if body.get_meta("kagrenac_door_busy", false):
		return
	var has_destination := body.has_meta("kagrenac_dest_pos")
	var mesh := body.get_meta("kagrenac_door_mesh", null) as MeshInstance3D
	if has_destination and (mesh == null or bool(body.get_meta("kagrenac_open", false))):
		transition.call(body)
		return
	var tween := toggle(body)
	if tween == null:
		return
	await tween.finished
	if has_destination and is_instance_valid(body):
		transition.call(body)


static func toggle(body: Node3D) -> Tween:
	if body.get_meta("kagrenac_door_busy", false):
		return null
	var mesh := body.get_meta("kagrenac_door_mesh", null) as MeshInstance3D
	if mesh == null:
		return null
	var opening := not bool(body.get_meta("kagrenac_open", false))
	var yaw := float(body.get_meta("kagrenac_closed_yaw", body.rotation.y))
	if opening:
		yaw += PI / 2.0
	body.set_meta("kagrenac_open", opening)
	body.set_meta("kagrenac_door_busy", true)
	var tween := body.create_tween().set_parallel().set_trans(Tween.TRANS_SINE)
	tween.tween_property(body, "rotation:y", yaw, 0.35)
	tween.tween_property(mesh, "rotation:y", yaw, 0.35)
	tween.finished.connect(func() -> void: body.set_meta("kagrenac_door_busy", false))
	return tween
