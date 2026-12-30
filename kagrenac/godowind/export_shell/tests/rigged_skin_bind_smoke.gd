extends SceneTree

func _initialize() -> void:
	call_deferred("_run")


func _run() -> void:
	if not ClassDB.can_instantiate("AssetBuilder"):
		_fail("AssetBuilder is unavailable")
		return
	var builder: Object = ClassDB.instantiate("AssetBuilder")
	var scene_data := {
		"version": 2,
		"root": 0,
		"nodes": [
			{"name": "Root", "children": [1, 2, 3]},
			{"name": "Bip01", "translation": [0.0, 2.0, 0.0]},
			{"name": "ShapeA", "translation": [0.0, 1.0, 0.0], "meshes": [0]},
			{"name": "ShapeB", "translation": [0.0, -1.0, 0.0], "meshes": [1]},
		],
		"meshes": [
			_mesh_data("PartA", 0),
			_mesh_data("PartB", 1),
		],
		"skins": [
			_skin_data(1, -1.0, -1.0),
			_skin_data(1, -3.0, 1.0),
		],
		"materials": [],
	}
	var rig := builder.call("build_rigged_scene_json", JSON.stringify(scene_data)) as Node3D
	if rig == null:
		_fail("Rig build failed: %s" % builder.call("last_error"))
		return
	var skeleton := rig.get_node_or_null("Skeleton3D") as Skeleton3D
	var mesh_instance := rig.get_node_or_null("SkinnedMesh") as MeshInstance3D
	if skeleton == null or mesh_instance == null:
		_fail("Rig build did not return Skeleton3D and SkinnedMesh")
		rig.free()
		return
	var skin := mesh_instance.get_skin()
	if skin == null or skin.get_bind_count() != 2 or skin.get_bind_bone(0) != 1 or skin.get_bind_bone(1) != 1:
		_fail("Per-shape skin binds were not kept on their shared skeleton bone")
		rig.free()
		return
	for bind_index in range(skin.get_bind_count()):
		var bind_at_rest := skeleton.get_bone_global_rest(1) * skin.get_bind_pose(bind_index)
		if not bind_at_rest.is_equal_approx(Transform3D.IDENTITY):
			_fail("Per-shape skin inverse bind does not preserve the baked model-root rest pose")
		rig.free()
		return
	var mesh := mesh_instance.get_mesh()
	if mesh == null or mesh.get_surface_count() != 1:
		_fail("Compatible per-shape skin surfaces were not batched")
		rig.free()
		return
	var arrays := mesh.surface_get_arrays(0)
	var bones: PackedInt32Array = arrays[Mesh.ARRAY_BONES]
	if bones.size() != 24:
		_fail("Expected two triangles worth of four-weight skin indices")
		rig.free()
		return
	for i in range(bones.size()):
		var expected_bind := 0 if i < 12 else 1
		if bones[i] != expected_bind:
			_fail("A source skin influence was not remapped to its shape bind")
			rig.free()
			return
	var static_data: Dictionary = scene_data.duplicate(true)
	static_data["skins"] = []
	for mesh_data in static_data["meshes"]:
		mesh_data["skin"] = -1
	var static_rig := builder.call("build_rigged_scene_json", JSON.stringify(static_data)) as Node3D
	if static_rig != null or str(builder.call("last_error")) != "NIF contains no skin instances":
		_fail("Unskinned vanilla BODY mesh was not distinguished from rig failure")
		if static_rig != null:
			static_rig.free()
		rig.free()
		return
	print("Wraithguard Godot adapter merged per-shape skin binds and preserved bind pose")
	rig.free()
	quit(0)


func _mesh_data(mesh_name: String, skin_index: int) -> Dictionary:
	return {
		"name": mesh_name,
		"positions": [0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0, 0.0],
		"indices": [0, 1, 2],
		"material": -1,
		"skin": skin_index,
		"skin_weights": [
			[{"bone": 0, "weight": 1.0}],
			[{"bone": 0, "weight": 1.0}],
			[{"bone": 0, "weight": 1.0}],
		],
	}


func _skin_data(bone_node: int, bind_y: float, skin_y: float) -> Dictionary:
	return {
		"skeleton_root": 0,
		"transform": {"translation": [0.0, skin_y, 0.0]},
		"bones": [{"node": bone_node, "bind_transform": {"translation": [0.0, bind_y, 0.0]}}],
	}


func _fail(message: String) -> void:
	push_error(message)
	quit(1)
