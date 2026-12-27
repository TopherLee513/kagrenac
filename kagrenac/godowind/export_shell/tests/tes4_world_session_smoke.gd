extends SceneTree

const WorldSession = preload("res://addons/godowind/tes4/world_session.gd")


class FakeRuntime extends Node:
	var requested_cell := ""
	var loaded_cell: Node3D
	var error := "fixture runtime error"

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


func _initialize() -> void:
	call_deferred("_run")


func _run() -> void:
	var session := WorldSession.new()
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
	if runtime.requested_cell != "GoodSpringsDocMitchellHouse":
		_fail("New Vegas exploration start did not select the Doc Mitchell house")
	print("TES4_WORLD_SESSION_PASS")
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
