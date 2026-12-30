extends Node

signal loading_cell(cell_id: String)
signal cell_loaded(cell: Node3D, spawn: Vector3, yaw: float, marker: String)
signal loading_failed(message: String)
signal loading_progress(phase: String, current: int, total: int, item: String)
signal terrain_progress(current: int, total: int, grid_id: String)


func exploration_cell_id(game_id: String) -> String:
	match game_id:
		"tes4":
			return "ImperialDungeon01"
		"fo3":
			return "Vault101a"
		"fnv":
			return "GSDocMitchellHouse"
	return ""


func load_exploration_start(runtime: Node, game_id: String, plugins: PackedStringArray,
		cells_parent: Node3D) -> void:
	var cell_id := exploration_cell_id(game_id)
	if cell_id.is_empty():
		loading_failed.emit("No exploration start is configured for %s." % game_id)
		return
	loading_cell.emit(cell_id)
	if runtime.has_method("start_load_game_for_cell_async"):
		if not runtime.start_load_game_for_cell_async(plugins, cell_id):
			loading_failed.emit(runtime.get_last_error())
			return
		while runtime.is_load_game_for_cell_async_running():
			var status: Dictionary = runtime.get_load_game_for_cell_async_status()
			loading_progress.emit(str(status.get("phase", "Reading starting-cell plugins")),
				int(status.get("current", 0)), int(status.get("total", 0)),
				str(status.get("item", "")))
			await get_tree().process_frame
		if not runtime.finish_load_game_for_cell_async():
			loading_failed.emit(runtime.get_last_error())
			return
	elif not runtime.load_game_for_cell(plugins, cell_id):
		loading_failed.emit(runtime.get_last_error())
		return
	if runtime.has_method("start_cell_asset_prefetch"):
		if runtime.start_cell_asset_prefetch(cell_id, false):
			while runtime.is_cell_asset_prefetch_running():
				var prefetch: Dictionary = runtime.get_cell_asset_prefetch_status()
				loading_progress.emit("Preparing %s assets" % cell_id,
					int(prefetch.get("current", 0)), int(prefetch.get("total", 0)),
					str(prefetch.get("item", "")))
				await get_tree().process_frame
			runtime.finish_cell_asset_prefetch()
			var prefetch_error := str(runtime.get_cell_asset_prefetch_status().get("error", ""))
			if not prefetch_error.is_empty():
				push_warning("Asset prefetch for %s encountered an error: %s" % [cell_id, prefetch_error])
	runtime.unload_cells()
	runtime.unload_terrain()
	var cell := runtime.load_cell_into(cell_id, cells_parent) as Node3D
	if cell == null:
		loading_failed.emit(runtime.get_last_error())
		return
	if not bool(cell.get_meta("kagrenac_has_player_start", false)):
		var message := "No supported exploration start marker was found in %s." % cell_id
		if game_id == "tes4":
			message = "Oblivion's Imperial Prison cell has no XMarkerHeading start reference."
		elif game_id == "fnv":
			message = "Goodsprings Doc Mitchell's house has no COC or XMarkerHeading start."
		else:
			message = "Vault101a has no COC, Vault Exit, or XMarkerHeading start."
		runtime.unload_cells()
		loading_failed.emit(message)
		return
	var spawn: Vector3 = cell.get_meta("kagrenac_player_start_position", Vector3.ZERO)
	var yaw := float(cell.get_meta("kagrenac_player_start_yaw", 0.0))
	var marker := str(cell.get_meta("kagrenac_player_start_marker", ""))
	cell_loaded.emit(cell, spawn, yaw, marker)


func load_terrain_region_incremental(runtime: Node, grid_x: int, grid_y: int,
		radius: int, terrain_parent: Node3D) -> int:
	var load_radius := clampi(radius, 0, 8)
	var worldspace_id := int(runtime.get_terrain_worldspace_id(grid_x, grid_y))
	if worldspace_id < 0:
		push_warning("No TES4 worldspace has terrain at %d, %d." % [grid_x, grid_y])
		return 0
	if not runtime.prepare_terrain_region_world(worldspace_id, grid_x, grid_y, load_radius):
		return 0

	var available := {}
	for grid_id in runtime.list_terrain_grids(worldspace_id):
		available[str(grid_id)] = true
	var present := {}
	for tile in terrain_parent.get_children():
		if not tile is Node3D or not tile.has_meta("tes4_worldspace_id"):
			continue
		if int(tile.get_meta("tes4_worldspace_id")) != worldspace_id:
			continue
		var tile_x := int(tile.get_meta("kagrenac_grid_x", 2147483647))
		var tile_y := int(tile.get_meta("kagrenac_grid_y", 2147483647))
		var distance := maxi(absi(tile_x - grid_x), absi(tile_y - grid_y))
		var lod := 4 if distance >= 5 else 2 if distance >= 2 else 1
		if int(tile.get_meta("tes4_lod_step", 1)) == lod:
			present["%d_%d" % [tile_x, tile_y]] = true

	var pending: Array[Vector2i] = []
	for y in range(grid_y - load_radius, grid_y + load_radius + 1):
		for x in range(grid_x - load_radius, grid_x + load_radius + 1):
			var grid_id := "%d_%d" % [x, y]
			if available.has(grid_id) and not present.has(grid_id):
				pending.append(Vector2i(x, y))
	pending.sort_custom(func(a: Vector2i, b: Vector2i) -> bool:
		var a_distance := maxi(absi(a.x - grid_x), absi(a.y - grid_y))
		var b_distance := maxi(absi(b.x - grid_x), absi(b.y - grid_y))
		if a_distance == b_distance:
			return a.y == b.y and a.x < b.x or a.y < b.y
		return a_distance < b_distance
	)

	var total := pending.size()
	var completed := 0
	for coordinate in pending:
		var distance := maxi(absi(coordinate.x - grid_x), absi(coordinate.y - grid_y))
		var lod := 4 if distance >= 5 else 2 if distance >= 2 else 1
		var tile := runtime.load_terrain_world(
			worldspace_id, coordinate.x, coordinate.y, terrain_parent, lod) as Node3D
		if tile != null:
			present["%d_%d" % [coordinate.x, coordinate.y]] = true
		completed += 1
		terrain_progress.emit(completed, total, "%d, %d" % [coordinate.x, coordinate.y])
		await get_tree().process_frame

	var loaded := int(runtime.load_terrain_region_world(
		worldspace_id, grid_x, grid_y, load_radius, terrain_parent))
	if loaded <= 0:
		push_warning("TES4 exterior region load failed: %s" % runtime.get_last_error())
	return loaded
