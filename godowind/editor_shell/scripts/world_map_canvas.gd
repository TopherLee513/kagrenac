extends Control
class_name GodowindWorldMapCanvas

const CELL_SIZE_METERS := 8192.0 / 69.99

var _cell_grids: Array[Vector2i] = []
var _player_position := Vector3.ZERO


func _ready() -> void:
	resized.connect(queue_redraw)


func update_map(cell_grids: Array[Vector2i], player_position: Vector3) -> void:
	_cell_grids.clear()
	_cell_grids.append_array(cell_grids)
	_player_position = player_position
	queue_redraw()


func _draw() -> void:
	draw_rect(Rect2(Vector2.ZERO, size), Color(0.035, 0.043, 0.047, 0.96))
	if _cell_grids.is_empty():
		return

	var min_x := _cell_grids[0].x
	var max_x := min_x
	var min_y := _cell_grids[0].y
	var max_y := min_y
	for grid in _cell_grids:
		min_x = mini(min_x, grid.x)
		max_x = maxi(max_x, grid.x)
		min_y = mini(min_y, grid.y)
		max_y = maxi(max_y, grid.y)

	var columns := max_x - min_x + 1
	var rows := max_y - min_y + 1
	var available := size - Vector2(40.0, 40.0)
	var cell_pixels := minf(available.x / float(columns), available.y / float(rows))
	cell_pixels = minf(cell_pixels, 28.0)
	if cell_pixels <= 0.0:
		return
	var grid_size := Vector2(columns, rows) * cell_pixels
	var origin := (size - grid_size) * 0.5
	var player_grid := _player_grid()

	for grid in _cell_grids:
		var cell_position := Vector2(grid.x - min_x, max_y - grid.y)
		var cell_rect := Rect2(origin + cell_position * cell_pixels, Vector2.ONE * cell_pixels).grow(-0.35)
		var fill := Color(0.32, 0.28, 0.21, 0.92)
		if grid == player_grid:
			fill = Color(0.57, 0.42, 0.24, 1.0)
		draw_rect(cell_rect, fill)
		draw_rect(cell_rect, Color(0.76, 0.65, 0.47, 0.55), false, 1.0)

	var player_map_position := Vector2(
		_player_position.x / CELL_SIZE_METERS - float(min_x),
		float(max_y + 1) + _player_position.z / CELL_SIZE_METERS
	)
	var marker_position := origin + player_map_position * cell_pixels
	var map_rect := Rect2(origin, grid_size)
	if map_rect.has_point(marker_position):
		draw_circle(marker_position, maxf(3.0, cell_pixels * 0.34), Color(1.0, 0.88, 0.62, 1.0))

	draw_rect(map_rect, Color(0.78, 0.66, 0.47, 0.72), false, 1.0)


func _player_grid() -> Vector2i:
	return Vector2i(
		floori(_player_position.x / CELL_SIZE_METERS),
		floori(-_player_position.z / CELL_SIZE_METERS))
