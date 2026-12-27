extends RefCounted
class_name TES3ActorGrounding

## Ground actors from resolved TES3 placements without treating ceilings or
## other actors as the floor. The caller must wait for a physics frame after
## attaching the cell and its collision nodes to the scene tree.
static func snap_nodes_to_ground(
		nodes: Array[Node3D],
		space: PhysicsDirectSpaceState3D,
		excluded_rids: Array[RID],
		max_drop: float = 16.0,
		start_height: float = 2.5) -> void:
	if space == null or max_drop <= 0.0:
		return
	for actor in nodes:
		if not is_instance_valid(actor):
			continue
		var start := actor.global_position
		var from := start + Vector3.UP * maxf(start_height, 0.1)
		var to := start - Vector3.UP * maxf(max_drop, 0.1)
		var query := PhysicsRayQueryParameters3D.create(from, to, 1)
		query.collide_with_areas = false
		var query_excludes := excluded_rids.duplicate()
		if actor is CollisionObject3D:
			query_excludes.append(actor.get_rid())
		query.exclude = query_excludes
		var grounded := false
		for _attempt in range(12):
			var hit := space.intersect_ray(query)
			if hit.is_empty():
				break
			var normal: Vector3 = hit.get("normal", Vector3.ZERO)
			if normal.y >= 0.55:
				var ground_offset := float(actor.get_meta("kagrenac_ground_snap_offset", 0.0))
				actor.global_position.y = float(hit.position.y) - ground_offset + 0.02
				grounded = true
				break
			var hit_rid: RID = hit.get("rid", RID())
			if not hit_rid.is_valid():
				break
			query.exclude.append(hit_rid)
		if grounded:
			actor.set_meta("kagrenac_grounded", true)
