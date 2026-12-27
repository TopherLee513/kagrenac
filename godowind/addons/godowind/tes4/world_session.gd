extends Node

signal loading_cell(cell_id: String)
signal cell_loaded(cell: Node3D, spawn: Vector3, yaw: float, marker: String)
signal loading_failed(message: String)


func exploration_cell_id(game_id: String) -> String:
	match game_id:
		"tes4":
			return "ImperialDungeon01"
		"fo3":
			return "Vault101a"
		"fnv":
			return "GoodSpringsDocMitchellHouse"
	return ""


func load_exploration_start(runtime: Node, game_id: String, plugins: PackedStringArray,
		cells_parent: Node3D) -> void:
	var cell_id := exploration_cell_id(game_id)
	if cell_id.is_empty():
		loading_failed.emit("No exploration start is configured for %s." % game_id)
		return
	loading_cell.emit(cell_id)
	if not runtime.load_game_for_cell(plugins, cell_id):
		loading_failed.emit(runtime.get_last_error())
		return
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
