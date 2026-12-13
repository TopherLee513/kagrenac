extends CanvasLayer
class_name GodowindWorldMap

signal close_requested

@onready var _canvas: GodowindWorldMapCanvas = %MapCanvas
@onready var _summary: Label = %MapSummary
@onready var _close_button: Button = %CloseMap
@onready var _scan_button: Button = %ViewPaperMap
@onready var _scan_dialog: FileDialog = %PaperMapDialog
@onready var _scan_texture: TextureRect = %PaperMapTexture
@onready var _map_root: Control = %MapRoot
const EXPLORED_MAP_PATH := "user://world_map_explored.cfg"
var _explored := {}
var _last_recorded_grid := Vector2i(2147483647, 2147483647)
var _cell_entries: Array[Dictionary] = []


func _ready() -> void:
	process_mode = Node.PROCESS_MODE_ALWAYS
	_load_explored()
	_close_button.pressed.connect(close_requested.emit)
	_scan_button.pressed.connect(_toggle_paper_map)
	_scan_dialog.file_selected.connect(_load_paper_map)
	_scan_dialog.add_theme_font_size_override("font_size", 20)
	_scan_dialog.min_size = Vector2i(480, 360)
	_scan_dialog.get_ok_button().custom_minimum_size.y = 52
	_scan_dialog.get_cancel_button().custom_minimum_size.y = 52


func focus_close_button() -> void:
	_close_button.grab_focus()


func set_map_data(exterior_cells: PackedStringArray, player_position: Vector3) -> void:
	var grids: Array[Vector2i] = []
	_cell_entries.clear()
	for cell_id in exterior_cells:
		var separator := cell_id.find("_")
		if separator < 0:
			continue
		var x_text := cell_id.substr(0, separator)
		var y_text := cell_id.substr(separator + 1)
		if not x_text.is_valid_int() or not y_text.is_valid_int():
			continue
		var grid := Vector2i(x_text.to_int(), y_text.to_int())
		if not grids.has(grid):
			grids.append(grid)
		_cell_entries.append({"grid": grid, "name": cell_id, "map_color": 0, "has_map_color": false, "pois": []})
	record_explored(player_position)
	_canvas.update_map(_cell_entries, player_position, _explored)
	if grids.is_empty():
		_summary.text = "No exterior cell coordinates are available."
		return
	var player_grid := Vector2i(
		floori(player_position.x / GodowindWorldMapCanvas.CELL_SIZE_METERS),
		floori(-player_position.z / GodowindWorldMapCanvas.CELL_SIZE_METERS))
	_summary.text = "Current cell: %d, %d  ·  %d exterior cells" % [
		player_grid.x, player_grid.y, grids.size()]


func set_world_map_data(cell_data: Array, player_position: Vector3) -> void:
	_cell_entries.clear()
	var grids: Array[Vector2i] = []
	for value in cell_data:
		if not value is Dictionary:
			continue
		var entry: Dictionary = value
		var grid := Vector2i(int(entry.get("grid_x", 0)), int(entry.get("grid_y", 0)))
		entry["grid"] = grid
		_cell_entries.append(entry)
		grids.append(grid)
	record_explored(player_position)
	_canvas.update_map(_cell_entries, player_position, _explored)
	if grids.is_empty():
		_summary.text = "No exterior cell coordinates are available."
		return
	var player_grid := Vector2i(
		floori(player_position.x / GodowindWorldMapCanvas.CELL_SIZE_METERS),
		floori(-player_position.z / GodowindWorldMapCanvas.CELL_SIZE_METERS))
	_summary.text = "Cell %d, %d  ·  %d map cells" % [player_grid.x, player_grid.y, grids.size()]


func record_explored(player_position: Vector3) -> void:
	var grid := Vector2i(
		floori(player_position.x / GodowindWorldMapCanvas.CELL_SIZE_METERS),
		floori(-player_position.z / GodowindWorldMapCanvas.CELL_SIZE_METERS))
	if grid == _last_recorded_grid:
		return
	_last_recorded_grid = grid
	var key := "%d_%d" % [grid.x, grid.y]
	if _explored.has(key):
		return
	_explored[key] = true
	var config := ConfigFile.new()
	config.load(EXPLORED_MAP_PATH)
	var cells: PackedStringArray = config.get_value("world_map", "explored", PackedStringArray())
	if not cells.has(key):
		cells.append(key)
	config.set_value("world_map", "explored", cells)
	config.save(EXPLORED_MAP_PATH)


func _load_explored() -> void:
	var config := ConfigFile.new()
	if config.load(EXPLORED_MAP_PATH) != OK:
		return
	for key in config.get_value("world_map", "explored", PackedStringArray()):
		_explored[str(key)] = true


func set_paper_map_path(path: String) -> void:
	if path.is_empty() or not FileAccess.file_exists(path):
		return
	_load_paper_map(path, false)


func _toggle_paper_map() -> void:
	if _scan_texture.visible:
		_scan_texture.hide()
		_map_root.show()
		_scan_button.text = "Paper Map"
	elif _scan_texture.texture != null:
		_scan_texture.show()
		_map_root.hide()
		_scan_button.text = "Return to atlas"
	else:
		_open_paper_map_dialog()


func _open_paper_map_dialog() -> void:
	_scan_dialog.filters = PackedStringArray(["*.png ; PNG image", "*.jpg,*.jpeg ; JPEG image", "*.webp ; WebP image"])
	var viewport_size := get_viewport().get_visible_rect().size
	_scan_dialog.size = Vector2i(viewport_size * 0.96)
	_scan_dialog.popup_centered_ratio(0.96)


func _load_paper_map(path: String, display: bool = true) -> void:
	var image := Image.new()
	var error := image.load(path)
	if error != OK:
		_summary.text = "Could not open map scan (%s)." % error_string(error)
		return
	var longest_side := maxi(image.get_width(), image.get_height())
	if longest_side > 4096:
		var scale := 4096.0 / float(longest_side)
		image.resize(roundi(image.get_width() * scale), roundi(image.get_height() * scale), Image.INTERPOLATE_LANCZOS)
	_scan_texture.texture = ImageTexture.create_from_image(image)
	_scan_texture.set_meta("paper_map_path", path)
	if display:
		_scan_texture.show()
		_map_root.hide()
		_scan_button.text = "Return to atlas"


func _input(event: InputEvent) -> void:
	if not visible:
		return
	if event is InputEventKey and event.pressed and not event.echo:
		if event.keycode == KEY_ESCAPE:
			if _scan_texture.visible:
				_scan_texture.hide()
				_map_root.show()
				_scan_button.text = "Paper Map"
				get_viewport().set_input_as_handled()
			else:
				close_requested.emit()
				get_viewport().set_input_as_handled()


func paper_map_path() -> String:
	return str(_scan_texture.get_meta("paper_map_path", ""))
