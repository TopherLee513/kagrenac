extends SceneTree

const TerrainDock = preload("res://addons/godowind/terrain_dock.gd")
const TerrainBaker = preload("res://addons/godowind/terrain_baker.gd")


func _initialize() -> void:
	call_deferred("_run")


func _run() -> void:
	var dock = TerrainDock.new()
	root.add_child(dock)
	dock._build_ui()
	var tabs := dock.get_child(1) as TabContainer
	if tabs == null or tabs.get_tab_count() != 2:
		_fail("dock did not create Game & Load Order and Terrain tabs")
		return
	if tabs.get_tab_title(0) != "Game & Load Order":
		_fail("game and load order content is not in its named tab")
		return
	var page := tabs.get_child(0) as VBoxContainer
	if page == null or page.get_child(0) is not ScrollContainer:
		_fail("game and load order tab is not scrollable")
		return
	if not (dock._status.get_parent() is PanelContainer):
		_fail("persistent status panel is missing from the dock")
		return
	if tabs.get_tab_title(1) != "Terrain" or tabs.get_child(1).get_child(0) is not ScrollContainer:
		_fail("terrain controls are not in a scrollable Terrain tab")
		return
	var terrain := Node3D.new()
	var tile := Node3D.new()
	tile.set_meta("kagrenac_grid_x", -3)
	tile.set_meta("kagrenac_grid_y", 7)
	var mesh_instance := MeshInstance3D.new()
	mesh_instance.name = "LAND"
	var mesh := ArrayMesh.new()
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = PackedVector3Array([Vector3.ZERO, Vector3.RIGHT, Vector3.UP])
	arrays[Mesh.ARRAY_INDEX] = PackedInt32Array([0, 1, 2])
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	mesh_instance.mesh = mesh
	tile.add_child(mesh_instance)
	terrain.add_child(tile)
	var output := "res://generated/terrain_smoke_%d" % Time.get_ticks_usec()
	var bake: Dictionary = TerrainBaker.bake_array_meshes(terrain, output)
	if not bool(bake.get("ok", false)) or int(bake.get("saved", 0)) != 1:
		_fail("terrain baker did not save the ArrayMesh fixture: %s" % str(bake.get("error", "unknown error")))
		return
	var baked := ResourceLoader.load(output + "/-3_7.res") as ArrayMesh
	if baked == null or baked.get_surface_count() != 1:
		_fail("saved terrain mesh did not reload with its ArrayMesh surface")
		return
	var packed := ResourceLoader.load(output + "/terrain_region.tscn") as PackedScene
	if packed == null:
		_fail("terrain bake did not create a reusable region scene")
		return
	var baked_scene := packed.instantiate()
	if baked_scene.get_child_count() != 1 or (baked_scene.get_child(0) as MeshInstance3D).mesh == null:
		_fail("baked region scene did not reference its saved ArrayMesh resource")
		return
	baked_scene.free()
	if bool(TerrainBaker.bake_array_meshes(terrain, output).get("ok", false)):
		_fail("terrain baker overwrote an existing output folder")
		return
	if bool(TerrainBaker.bake_array_meshes(terrain, "user://not_project_output").get("ok", false)):
		_fail("terrain baker accepted output outside the project")
		return
	DirAccess.remove_absolute(ProjectSettings.globalize_path(output + "/-3_7.res"))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(output + "/terrain_region.tscn"))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(output))
	DirAccess.remove_absolute(ProjectSettings.globalize_path("res://generated"))
	baked = null
	terrain.free()
	dock.free()
	await process_frame
	print("EDITOR_DOCK_PASS")
	quit(0)


func _fail(message: String) -> void:
	push_error(message)
	quit(1)
