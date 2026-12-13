extends RefCounted

## Saves streamed TES3 LAND ArrayMesh resources as reusable editor project assets.

static func load_order_bake_root(game_id: String) -> String:
	var normalized_game := game_id.strip_edges().to_lower()
	if normalized_game in ["morrowind"]:
		normalized_game = "tes3"
	elif normalized_game in ["oblivion"]:
		normalized_game = "tes4"
	elif normalized_game in ["fallout3", "fallout 3"]:
		normalized_game = "fo3"
	elif normalized_game in ["falloutnv", "fallout nv", "newvegas", "new vegas", "fallout new vegas"]:
		normalized_game = "fnv"
	if normalized_game not in ["tes3", "tes4", "fo3", "fnv"]:
		return ""
	return "res://data_files/%s/Kagrenac.km" % normalized_game


static func terrain_bake_dir(game_id: String) -> String:
	var root := load_order_bake_root(game_id)
	return "%s/terrain" % root if not root.is_empty() else ""


static func bake_array_meshes(terrain: Node3D, destination: String) -> Dictionary:
	var output := destination.simplify_path()
	if not output.begins_with("res://data_files/") or output.contains("/../"):
		return {"ok": false, "error": "Editor terrain output must be inside res://data_files/."}
	var output_base := output.trim_suffix("/") if output != "res://" else "res://"
	var separator := "" if output_base.ends_with("/") else "/"
	var scene_path := "%s%sterrain_region.tscn" % [output_base, separator]
	if FileAccess.file_exists(scene_path):
		return {"ok": false, "error": "Refusing to overwrite existing terrain scene: %s" % scene_path}
	var candidates: Array[Dictionary] = []
	var skipped := 0
	for tile in terrain.get_children():
		var mesh_node := tile.get_node_or_null("LAND") as MeshInstance3D
		if mesh_node == null or not mesh_node.mesh is ArrayMesh:
			skipped += 1
			continue
		var grid_x := int(tile.get_meta("kagrenac_grid_x", 0))
		var grid_y := int(tile.get_meta("kagrenac_grid_y", 0))
		var mesh_path := "%s%s%d_%d.res" % [output_base, separator, grid_x, grid_y]
		if FileAccess.file_exists(mesh_path):
			return {"ok": false, "error": "Refusing to overwrite existing terrain resource: %s" % mesh_path}
		candidates.append({"mesh": mesh_node.mesh, "path": mesh_path, "x": grid_x, "y": grid_y})
	if candidates.is_empty():
		return {"ok": false, "error": "The selected region did not produce any LAND ArrayMesh resources.", "skipped": skipped}
	var mkdir_error := DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(output))
	if mkdir_error != OK:
		return {"ok": false, "error": "Could not create terrain output folder (error %d)." % mkdir_error}
	var saved := 0
	var region := Node3D.new()
	region.name = "BakedTerrainRegion"
	for candidate in candidates:
		var mesh_path: String = candidate["path"]
		var save_error := ResourceSaver.save(candidate["mesh"], mesh_path, ResourceSaver.FLAG_COMPRESS)
		if save_error != OK:
			region.free()
			return {"ok": false, "error": "Could not save %s (error %d)." % [mesh_path, save_error], "saved": saved}
		var baked_instance := MeshInstance3D.new()
		baked_instance.name = "LAND_%d_%d" % [candidate["x"], candidate["y"]]
		baked_instance.mesh = ResourceLoader.load(mesh_path) as ArrayMesh
		region.add_child(baked_instance)
		baked_instance.owner = region
		saved += 1
	var packed := PackedScene.new()
	var pack_error := packed.pack(region)
	if pack_error == OK:
		pack_error = ResourceSaver.save(packed, scene_path)
	region.free()
	if pack_error != OK:
		return {"ok": false, "error": "Could not save terrain scene %s (error %d)." % [scene_path, pack_error], "saved": saved}
	return {"ok": true, "saved": saved, "skipped": skipped, "destination": output, "scene": scene_path}
