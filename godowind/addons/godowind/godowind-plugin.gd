@tool
extends EditorPlugin

const SETTINGS_SECTION: String = "godowind"
const SETTING_DATA_FILES_PATH: String = "data_files_path"

const TES3_TO_GODOT: float = 1.0 / 69.99
const CELL_SIZE: float = 8192.0 * TES3_TO_GODOT
const LAND_SIZE: int = 65
const STEP: float = CELL_SIZE / 64.0

var dock: Control = null
var file_dialog: FileDialog = null
var data_files_path: String = ""
var work_thread: Thread = null
var is_busy: bool = false


func _enter_tree() -> void:
	dock = preload("res://addons/godowind/ui/godowind_dock.tscn").instantiate() as Control
	if dock.has_method("set_editor_plugin"):
		dock.call("set_editor_plugin", self)
	add_control_to_dock(DOCK_SLOT_LEFT_UL, dock)
	_setup_file_dialog()
	_load_settings()
	call_deferred("_deferred_boot")


func _deferred_boot() -> void:
	_scan_for_plugins()
	_set_busy(false)


func _exit_tree() -> void:
	if work_thread != null and work_thread.is_started():
		work_thread.wait_to_finish()
	work_thread = null
	if file_dialog != null:
		file_dialog.queue_free()
		file_dialog = null
	if dock != null:
		remove_control_from_docks(dock)
		dock.queue_free()
		dock = null


func _setup_file_dialog() -> void:
	file_dialog = FileDialog.new()
	file_dialog.file_mode = FileDialog.FILE_MODE_OPEN_DIR
	file_dialog.title = "Select Data Files Directory"
	file_dialog.access = FileDialog.ACCESS_FILESYSTEM
	file_dialog.dir_selected.connect(_on_data_files_path_selected)
	add_child(file_dialog)


func _load_settings() -> void:
	var key: String = "%s/%s" % [SETTINGS_SECTION, SETTING_DATA_FILES_PATH]
	data_files_path = str(ProjectSettings.get_setting(key, ""))
	if dock != null and dock.has_method("update_path"):
		if data_files_path.is_empty():
			dock.call("update_path", "No path set")
		else:
			dock.call("update_path", data_files_path)


func _save_settings() -> void:
	var key: String = "%s/%s" % [SETTINGS_SECTION, SETTING_DATA_FILES_PATH]
	ProjectSettings.set_setting(key, data_files_path)
	ProjectSettings.save()


func _scan_for_plugins() -> void:
	if dock != null and dock.has_method("clear_plugin_list"):
		dock.call("clear_plugin_list")
	if data_files_path.is_empty():
		_log("Set Data Files path first.")
		return
	var root: String = data_files_path.rstrip("/").rstrip("\\")
	if not DirAccess.dir_exists_absolute(root):
		_log("Path missing: %s" % root)
		return
	var dir: DirAccess = DirAccess.open(root)
	if dir == null:
		_log("Cannot open %s" % root)
		return
	var count: int = 0
	dir.list_dir_begin()
	var file_name: String = dir.get_next()
	while file_name != "":
		if file_name != "." and file_name != ".." and not dir.current_is_dir():
			var ext: String = file_name.get_extension().to_lower()
			if ext == "esm" or ext == "esp" or ext == "omwaddon":
				var full: String = root.path_join(file_name)
				if dock != null and dock.has_method("add_plugin_item"):
					dock.call("add_plugin_item", file_name, full)
				count += 1
		file_name = dir.get_next()
	dir.list_dir_end()
	_log("Found %d plugin(s)" % count)


func _on_select_data_files_path() -> void:
	if file_dialog != null:
		file_dialog.popup_centered_ratio(0.6)


func _on_data_files_path_selected(path: String) -> void:
	data_files_path = path
	_save_settings()
	_load_settings()
	_scan_for_plugins()


func _on_refresh() -> void:
	_scan_for_plugins()


func _on_import_pressed() -> void:
	if is_busy or dock == null:
		return
	var meta: Dictionary = dock.call("get_selected_plugin") as Dictionary
	if meta.is_empty():
		_log("Select a plugin.")
		return
	_set_busy(true)
	work_thread = Thread.new()
	var plugin_name: String = str(meta.get("name", ""))
	var plugin_path: String = str(meta.get("path", ""))
	work_thread.start(_import_plugin.bind(plugin_name, plugin_path))


func _import_plugin(plugin_name: String, plugin_path: String) -> void:
	_log("Import %s" % plugin_name)
	_progress(0.0)
	if not ClassDB.class_exists("EsmPluginResource"):
		_log("ERROR: Godowind GDExtension not loaded")
		_done()
		return
	var plugin: Object = ClassDB.instantiate("EsmPluginResource")
	var err: Error = plugin.call("load_types", plugin_path, PackedStringArray(["LAND", "CELL"])) as int
	if err != OK:
		_log("ERROR: %s" % str(plugin.call("get_last_error")))
		_done()
		return
	_progress(50.0)
	var game_id: String = "tes3"
	if dock != null and dock.has_method("get_game_id"):
		game_id = dock.call("get_game_id") as String
	err = plugin.call("save_for_game", game_id) as int
	if err != OK:
		_log("ERROR: %s" % str(plugin.call("get_last_error")))
		_done()
		return
	_progress(100.0)
	_log("Saved res://%s/data/" % game_id)
	_done()


# --- LAND helpers -----------------------------------------------------------

func _land_tres_path() -> String:
	var game: String = "tes3"
	var stem: String = "Morrowind"
	if dock != null:
		if dock.has_method("get_game_id"):
			game = dock.call("get_game_id") as String
		if dock.has_method("get_plugin_stem"):
			stem = dock.call("get_plugin_stem") as String
	return "res://%s/data/%s/LAND.tres" % [game, stem]


func _meshes_dir() -> String:
	var game: String = "tes3"
	var stem: String = "Morrowind"
	if dock != null:
		if dock.has_method("get_game_id"):
			game = dock.call("get_game_id") as String
		if dock.has_method("get_plugin_stem"):
			stem = dock.call("get_plugin_stem") as String
	return "res://%s/world/%s/terrain_meshes" % [game, stem]


func _world_scene_path() -> String:
	var game: String = "tes3"
	var stem: String = "Morrowind"
	if dock != null:
		if dock.has_method("get_game_id"):
			game = dock.call("get_game_id") as String
		if dock.has_method("get_plugin_stem"):
			stem = dock.call("get_plugin_stem") as String
	return "res://%s/world/%s/world.tscn" % [game, stem]


func _land_distance_sq(land: Dictionary) -> int:
	var gx: int = int(land.get("grid_x", 0))
	var gy: int = int(land.get("grid_y", 0))
	return gx * gx + gy * gy


func _sorted_lands_near_origin(records: Array, max_cells: int) -> Array[Dictionary]:
	var with_heights: Array[Dictionary] = []
	for item: Variant in records:
		if typeof(item) != TYPE_DICTIONARY:
			continue
		var land: Dictionary = item as Dictionary
		if not land.has("heights"):
			continue
		with_heights.append(land)

	with_heights.sort_custom(func(a: Dictionary, b: Dictionary) -> bool:
		return _land_distance_sq(a) < _land_distance_sq(b)
	)

	var out: Array[Dictionary] = []
	var limit: int = with_heights.size()
	if max_cells > 0:
		limit = mini(limit, max_cells)
	for i: int in range(limit):
		out.append(with_heights[i])
	return out


func _load_land_records() -> Array:
	var land_path: String = _land_tres_path()
	var list: Resource = ResourceLoader.load(land_path, "", ResourceLoader.CACHE_MODE_IGNORE)
	if list == null:
		return []
	var records: Array = []
	var raw: Variant = list.get("records")
	if raw != null and typeof(raw) == TYPE_ARRAY:
		records = raw as Array
	elif list.has_method("get_records"):
		records = list.call("get_records") as Array
	return records


# --- Local-space ArrayMesh --------------------------------------------------

func _make_array_mesh_local(land: Dictionary) -> ArrayMesh:
	var heights: PackedFloat32Array = land["heights"] as PackedFloat32Array

	var verts: PackedVector3Array = PackedVector3Array()
	var norms: PackedVector3Array = PackedVector3Array()
	var uvs: PackedVector2Array = PackedVector2Array()
	verts.resize(LAND_SIZE * LAND_SIZE)
	norms.resize(LAND_SIZE * LAND_SIZE)
	uvs.resize(LAND_SIZE * LAND_SIZE)

	for y: int in range(LAND_SIZE):
		for x: int in range(LAND_SIZE):
			var i: int = y * LAND_SIZE + x
			var h: float = 0.0
			if i < heights.size():
				h = heights[i]
			verts[i] = Vector3(float(x) * STEP, h * TES3_TO_GODOT, float(y) * STEP)
			uvs[i] = Vector2(float(x) / 64.0, float(y) / 64.0)
			norms[i] = Vector3.UP

	for y: int in range(64):
		for x: int in range(64):
			var i: int = y * LAND_SIZE + x
			var v0: Vector3 = verts[i]
			var v1: Vector3 = verts[i + 1]
			var v2: Vector3 = verts[i + LAND_SIZE]
			var v3: Vector3 = verts[i + LAND_SIZE + 1]
			var n0: Vector3 = (v2 - v0).cross(v1 - v0)
			var n1: Vector3 = (v1 - v3).cross(v2 - v3)
			norms[i] += n0
			norms[i + 1] += n0 + n1
			norms[i + LAND_SIZE] += n0 + n1
			norms[i + LAND_SIZE + 1] += n1

	for i: int in range(norms.size()):
		if norms[i].length_squared() > 0.0001:
			norms[i] = norms[i].normalized()
		else:
			norms[i] = Vector3.UP

	var indices: PackedInt32Array = PackedInt32Array()
	indices.resize(64 * 64 * 6)
	var t: int = 0
	for y: int in range(64):
		for x: int in range(64):
			var i: int = y * LAND_SIZE + x
			indices[t + 0] = i
			indices[t + 1] = i + LAND_SIZE
			indices[t + 2] = i + 1
			indices[t + 3] = i + 1
			indices[t + 4] = i + LAND_SIZE
			indices[t + 5] = i + LAND_SIZE + 1
			t += 6

	var arrays: Array = []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = verts
	arrays[Mesh.ARRAY_NORMAL] = norms
	arrays[Mesh.ARRAY_TEX_UV] = uvs
	arrays[Mesh.ARRAY_INDEX] = indices

	var mesh: ArrayMesh = ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	return mesh


# --- Build meshes job -------------------------------------------------------

func _on_build_meshes_pressed() -> void:
	if is_busy:
		return
	_set_busy(true)
	work_thread = Thread.new()
	work_thread.start(_build_meshes_job)


func _build_meshes_job() -> void:
	var land_path: String = _land_tres_path()
	_log("Loading %s" % land_path)
	_progress(0.0)

	var records: Array = _load_land_records()
	if records.is_empty():
		_log("ERROR: no LAND records — import plugin first (%s)" % land_path)
		_done()
		return

	var max_cells: int = 16
	if dock != null and dock.has_method("get_max_cells"):
		max_cells = dock.call("get_max_cells") as int

	var lands: Array[Dictionary] = _sorted_lands_near_origin(records, max_cells)
	_log("Using %d LAND cell(s) nearest grid (0,0)" % lands.size())
	if lands.size() > 0:
		var first: Dictionary = lands[0]
		_log("  closest: (%d, %d)" % [int(first.get("grid_x", 0)), int(first.get("grid_y", 0))])

	var out_dir: String = _meshes_dir()
	var abs_dir: String = ProjectSettings.globalize_path(out_dir)
	DirAccess.make_dir_recursive_absolute(abs_dir)

	var built: int = 0
	var total: int = lands.size()
	for land: Dictionary in lands:
		var gx: int = int(land.get("grid_x", 0))
		var gy: int = int(land.get("grid_y", 0))
		var mesh: ArrayMesh = _make_array_mesh_local(land)
		var fname: String = "land_%d_%d.res" % [gx, gy]
		var save_path: String = out_dir.path_join(fname)
		var err: Error = ResourceSaver.save(mesh, save_path)
		if err != OK:
			_log("Failed save %s (%s)" % [save_path, error_string(err)])
		else:
			built += 1
		if built % 5 == 0:
			_progress(100.0 * float(built) / float(maxi(total, 1)))
			_log("Meshes: %d / %d" % [built, total])

	_progress(100.0)
	_log("Wrote %d ArrayMesh resources → %s" % [built, out_dir])
	call_deferred("_scan_fs")
	_done()


# --- Build world scene ------------------------------------------------------

func _on_build_world_pressed() -> void:
	if is_busy:
		return
	_set_busy(true)
	# Scene packing on main thread
	_build_world_job()


func _build_world_job() -> void:
	var land_path: String = _land_tres_path()
	_log("Building world from %s" % land_path)

	var records: Array = _load_land_records()
	if records.is_empty():
		_log("ERROR: missing LAND data — import first")
		_set_busy(false)
		return

	var max_cells: int = 16
	if dock != null and dock.has_method("get_max_cells"):
		max_cells = dock.call("get_max_cells") as int

	var lands: Array[Dictionary] = _sorted_lands_near_origin(records, max_cells)
	_log("World: %d cell(s) nearest (0,0)" % lands.size())

	var root: Node3D = Node3D.new()
	root.name = "TES3_World"

	var meshes_dir: String = _meshes_dir()
	var built: int = 0

	for land: Dictionary in lands:
		var gx: int = int(land.get("grid_x", 0))
		var gy: int = int(land.get("grid_y", 0))

		var mesh: ArrayMesh = null
		var mesh_path: String = meshes_dir.path_join("land_%d_%d.res" % [gx, gy])
		if ResourceLoader.exists(mesh_path):
			mesh = load(mesh_path) as ArrayMesh
		if mesh == null:
			mesh = _make_array_mesh_local(land)
		if mesh == null:
			continue

		_add_land_cell(root, land, mesh)
		built += 1
		_progress(100.0 * float(built) / float(maxi(lands.size(), 1)))

	# Preview camera above first (nearest) cell
	if built > 0:
		var first: Dictionary = lands[0]
		var fgx: int = int(first.get("grid_x", 0))
		var fgy: int = int(first.get("grid_y", 0))
		var cam: Camera3D = Camera3D.new()
		cam.name = "PreviewCamera"
		var center: Vector3 = Vector3(
			float(fgx) * CELL_SIZE + CELL_SIZE * 0.5,
			2500.0 * TES3_TO_GODOT,
			float(fgy) * CELL_SIZE + CELL_SIZE * 0.5
		)
		cam.position = center
		cam.look_at(Vector3(center.x, 0.0, center.z + 1.0))
		root.add_child(cam)

	_set_owners(root, root)
	var scene: PackedScene = PackedScene.new()
	var pack_err: Error = scene.pack(root)
	if pack_err != OK:
		_log("pack failed: %s" % error_string(pack_err))
		root.free()
		_set_busy(false)
		return

	var out: String = _world_scene_path()
	var out_abs_dir: String = ProjectSettings.globalize_path(out.get_base_dir())
	DirAccess.make_dir_recursive_absolute(out_abs_dir)
	var save_err: Error = ResourceSaver.save(scene, out)
	root.free()
	if save_err != OK:
		_log("save world failed: %s" % error_string(save_err))
	else:
		_log("World scene: %s (%d cells)" % [out, built])
		_scan_fs()
	_progress(100.0)
	_set_busy(false)


func _add_land_cell(root: Node3D, land: Dictionary, mesh: ArrayMesh) -> void:
	var gx: int = int(land.get("grid_x", 0))
	var gy: int = int(land.get("grid_y", 0))

	var cell: Node3D = Node3D.new()
	cell.name = "LAND_%d_%d" % [gx, gy]
	cell.position = Vector3(float(gx) * CELL_SIZE, 0.0, float(gy) * CELL_SIZE)

	var mi: MeshInstance3D = MeshInstance3D.new()
	mi.name = "Mesh"
	mi.mesh = mesh
	cell.add_child(mi)

	var body: StaticBody3D = StaticBody3D.new()
	body.name = "Body"

	var col: CollisionShape3D = CollisionShape3D.new()
	col.name = "Shape"

	var shape: HeightMapShape3D = HeightMapShape3D.new()
	shape.map_width = LAND_SIZE
	shape.map_depth = LAND_SIZE
	var scaled_heights: PackedFloat32Array = land["heights"] as PackedFloat32Array
	for i: int in range(scaled_heights.size()):
		scaled_heights[i] *= TES3_TO_GODOT
	shape.map_data = scaled_heights

	col.shape = shape
	col.position = Vector3(CELL_SIZE * 0.5, 0.0, CELL_SIZE * 0.5)
	col.scale = Vector3(STEP, 1.0, STEP)

	body.add_child(col)
	cell.add_child(body)
	root.add_child(cell)


func _set_owners(node: Node, owner: Node) -> void:
	for c: Node in node.get_children():
		c.owner = owner
		_set_owners(c, owner)


func _scan_fs() -> void:
	EditorInterface.get_resource_filesystem().scan()


func _set_busy(v: bool) -> void:
	is_busy = v
	if dock != null and dock.has_method("set_busy"):
		dock.call("set_busy", v)


func _progress(v: float) -> void:
	if dock != null and dock.has_method("update_progress"):
		dock.call_deferred("update_progress", v)


func _done() -> void:
	call_deferred("_finish_thread")


func _finish_thread() -> void:
	_set_busy(false)
	if work_thread != null:
		work_thread.wait_to_finish()
		work_thread = null


func _log(msg: String) -> void:
	if dock != null and dock.has_method("log_message"):
		dock.call_deferred("log_message", msg)
	else:
		print("[Godowind] ", msg)


func _get_plugin_name() -> String:
	return "Godowind"
