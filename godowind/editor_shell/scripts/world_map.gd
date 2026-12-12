extends Control
class_name GodowindWorldMap

signal close_requested

@onready var _canvas: GodowindWorldMapCanvas = %MapCanvas
@onready var _summary: Label = %MapSummary
@onready var _close_button: Button = %CloseMap


func _ready() -> void:
	process_mode = Node.PROCESS_MODE_ALWAYS
	_close_button.pressed.connect(close_requested.emit)


func focus_close_button() -> void:
	_close_button.grab_focus()


func set_map_data(exterior_cells: PackedStringArray, player_position: Vector3) -> void:
	var grids: Array[Vector2i] = []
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
	_canvas.update_map(grids, player_position)
	if grids.is_empty():
		_summary.text = "No exterior cell coordinates are available."
		return
	var player_grid := Vector2i(
		floori(player_position.x / GodowindWorldMapCanvas.CELL_SIZE_METERS),
		floori(-player_position.z / GodowindWorldMapCanvas.CELL_SIZE_METERS))
	_summary.text = "Current cell: %d, %d  ·  %d exterior cells" % [
		player_grid.x, player_grid.y, grids.size()]
