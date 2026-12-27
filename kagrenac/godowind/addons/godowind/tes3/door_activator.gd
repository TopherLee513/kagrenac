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


static func activate(body: Node3D, transition: Callable, states: Dictionary = {}, play_sound: Callable = Callable()) -> void:
	if body.get_meta("kagrenac_door_busy", false):
		return
	var has_destination := body.has_meta("kagrenac_dest_pos")
	# Cell-transition doors are triggers. Their source game does not animate a
	# local open/close state, and that transient state must not enter the cache.
	if has_destination:
		transition.call(body)
		return
	var closing := bool(body.get_meta("kagrenac_open", false))
	var tween := toggle(body, states)
	if tween == null:
		return
	var detail: Dictionary = body.get_meta("kagrenac_inspection", {})
	var sound_key := "sound_close" if closing else "sound_open"
	var sound_id := str(detail.get(sound_key, ""))
	if not sound_id.is_empty() and play_sound.is_valid():
		play_sound.call(sound_id, body.global_position)
	await tween.finished


static func toggle(body: Node3D, states: Dictionary = {}) -> Tween:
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
	_store_state(body, states, opening)
	body.set_meta("kagrenac_door_busy", true)
	var tween := body.create_tween().set_parallel().set_trans(Tween.TRANS_SINE)
	tween.tween_property(body, "rotation:y", yaw, 0.35)
	tween.tween_property(mesh, "rotation:y", yaw, 0.35)
	tween.finished.connect(func() -> void: body.set_meta("kagrenac_door_busy", false))
	return tween


static func restore_state(body: Node3D, states: Dictionary) -> void:
	if body.has_meta("kagrenac_dest_pos"):
		return
	var state_id := _state_id(body)
	if state_id.is_empty() or not states.has(state_id):
		return
	var is_open := bool(states[state_id])
	var yaw := float(body.get_meta("kagrenac_closed_yaw", body.rotation.y))
	if is_open:
		yaw += PI / 2.0
	body.set_meta("kagrenac_open", is_open)
	body.rotation.y = yaw
	var mesh := body.get_meta("kagrenac_door_mesh", null) as MeshInstance3D
	if mesh != null:
		mesh.rotation.y = yaw


static func _store_state(body: Node3D, states: Dictionary, is_open: bool) -> void:
	var state_id := _state_id(body)
	if not state_id.is_empty():
		states[state_id] = is_open


static func _state_id(body: Node3D) -> String:
	var detail: Dictionary = body.get_meta("kagrenac_inspection", {})
	return str(detail.get("lock_id", ""))
