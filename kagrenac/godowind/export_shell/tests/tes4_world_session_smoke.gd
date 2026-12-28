extends SceneTree

const WorldSession = preload("res://addons/godowind/tes4/world_session.gd")


class FakeRuntime extends Node:
	var requested_cell := ""
	var loaded_cell: Node3D
	var error := "fixture runtime error"
	var terrain_worldspace := -1
	var prepared_region := Vector3i.ZERO
	var loaded_grids: Array[Vector2i] = []
	var loaded_lods: Array[int] = []
	var finalized_region := false

	func load_game_for_cell(_plugins: PackedStringArray, cell_id: String) -> bool:
		requested_cell = cell_id
		return true

	func unload_cells() -> void:
		pass

	func unload_terrain() -> void:
		pass

	func load_cell_into(cell_id: String, _parent: Node3D) -> Node3D:
		loaded_cell = Node3D.new()
		loaded_cell.set_meta("kagrenac_cell", cell_id)
		loaded_cell.set_meta("kagrenac_has_player_start", true)
		loaded_cell.set_meta("kagrenac_player_start_position", Vector3(10.0, 2.0, -4.0))
		loaded_cell.set_meta("kagrenac_player_start_yaw", 1.25)
		loaded_cell.set_meta("kagrenac_player_start_marker", "VaultExitMarker")
		return loaded_cell

	func get_last_error() -> String:
		return error

	func get_terrain_worldspace_id(_grid_x: int, _grid_y: int) -> int:
		return 42

	func prepare_terrain_region_world(worldspace_id: int, grid_x: int,
			grid_y: int, radius: int) -> bool:
		terrain_worldspace = worldspace_id
		prepared_region = Vector3i(grid_x, grid_y, radius)
		return true

	func list_terrain_grids(_worldspace_id: int) -> PackedStringArray:
		var grids := PackedStringArray()
		for y in range(-2, 3):
			for x in range(-2, 3):
				grids.append("%d_%d" % [x, y])
		return grids

	func load_terrain_world(worldspace_id: int, grid_x: int, grid_y: int,
			parent: Node3D, lod_step: int) -> Node3D:
		if worldspace_id != terrain_worldspace:
			return null
		var tile := Node3D.new()
		tile.set_meta("tes4_worldspace_id", worldspace_id)
		tile.set_meta("kagrenac_grid_x", grid_x)
		tile.set_meta("kagrenac_grid_y", grid_y)
		tile.set_meta("tes4_lod_step", lod_step)
		parent.add_child(tile)
		loaded_grids.append(Vector2i(grid_x, grid_y))
		loaded_lods.append(lod_step)
		return tile

	func load_terrain_region_world(_worldspace_id: int, _grid_x: int,
			_grid_y: int, _radius: int, _parent: Node3D) -> int:
		finalized_region = true
		return loaded_grids.size()


func _initialize() -> void:
	call_deferred("_run")


func _run() -> void:
	var session := WorldSession.new()
	root.add_child(session)
	var runtime := FakeRuntime.new()
	var cells := Node3D.new()
	session.cell_loaded.connect(_on_cell_loaded)
	session.loading_failed.connect(_on_failed)
	session.load_exploration_start(runtime, "fo3", PackedStringArray(["Fallout3.esm"]), cells)
	if runtime.requested_cell != "Vault101a":
		_fail("Fallout 3 exploration start did not select Vault101a")
	if runtime.loaded_cell == null or runtime.loaded_cell.get_parent() != null:
		_fail("test runtime did not provide an unattached cell for the owner")
	runtime.loaded_cell.free()
	runtime.loaded_cell = null
	session.load_exploration_start(runtime, "tes4", PackedStringArray(["Oblivion.esm"]), cells)
	if runtime.requested_cell != "ImperialDungeon01":
		_fail("Oblivion exploration start did not select the Imperial Prison cell")
	runtime.loaded_cell.free()
	runtime.loaded_cell = null
	session.load_exploration_start(runtime, "fnv", PackedStringArray(["FalloutNV.esm"]), cells)
	if runtime.requested_cell != "GSDocMitchellHouse":
		_fail("New Vegas exploration start did not select the Doc Mitchell house")
	var terrain_parent := Node3D.new()
	var tile_count := await session.load_terrain_region_incremental(
		runtime, 0, 0, 2, terrain_parent)
	if tile_count != 25 or runtime.loaded_grids.size() != 25:
		_fail("TES4 terrain loader did not build every available region tile")
	if runtime.loaded_grids.front() != Vector2i.ZERO:
		_fail("TES4 terrain loader did not build the center tile first")
	if runtime.loaded_lods[runtime.loaded_grids.find(Vector2i(2, 0))] != 2:
		_fail("TES4 terrain loader did not apply the 2-cell distance LOD")
	if runtime.prepared_region != Vector3i(0, 0, 2) or not runtime.finalized_region:
		_fail("TES4 terrain loader did not prepare references and finalize the region")
	print("TES4_WORLD_SESSION_PASS")
	terrain_parent.free()
	runtime.loaded_cell.free()
	session.free()
	runtime.free()
	cells.free()
	quit(0)


func _on_cell_loaded(_cell: Node3D, spawn: Vector3, yaw: float, marker: String) -> void:
	if spawn != Vector3(10.0, 2.0, -4.0) or not is_equal_approx(yaw, 1.25):
		_fail("session did not forward the marker transform")
	if marker != "VaultExitMarker":
		_fail("session did not forward the selected start-marker name")


func _on_failed(message: String) -> void:
	_fail("unexpected world-session failure: " + message)


func _fail(message: String) -> void:
	push_error(message)
	quit(1)
