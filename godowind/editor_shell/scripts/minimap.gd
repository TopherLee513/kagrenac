extends Control
class_name GodowindMiniMap

const CELL_SIZE_METERS := 8192.0 / 69.99
const VIEW_RADIUS_CELLS := 3.5

var _player_position := Vector3.ZERO
var _player_heading := 0.0
var _cell_grids: Array[Vector2i] = []


func _ready() -> void:
	if OS.has_feature("mobile") or DisplayServer.is_touchscreen_available():
		anchor_left = 0.5
		anchor_right = 0.5
		offset_left = -80.0
		offset_right = 80.0
		offset_top = -174.0
		offset_bottom = -14.0


func update_map(player_position: Vector3, player_heading: float, cell_grids: Array[Vector2i]) -> void:
	_player_position = player_position
	_player_heading = player_heading
	_cell_grids.clear()
	_cell_grids.append_array(cell_grids)
	queue_redraw()


func _draw() -> void:
	var map_rect := Rect2(Vector2.ZERO, size).grow(-1.0)
	draw_rect(map_rect, Color(0.035, 0.043, 0.047, 0.91))

	var tile_size := minf(map_rect.size.x, map_rect.size.y) / (VIEW_RADIUS_CELLS * 2.0)
	var world_x := _player_position.x / CELL_SIZE_METERS
	var world_z := _player_position.z / CELL_SIZE_METERS
	var player_grid := Vector2i(floori(world_x), floori(-world_z))
	for grid in _cell_grids:
		var offset := Vector2(float(grid.x) + 0.5 - world_x, -float(grid.y) - 0.5 - world_z)
		if absf(offset.x) > VIEW_RADIUS_CELLS or absf(offset.y) > VIEW_RADIUS_CELLS:
			continue
		var cell_center := map_rect.get_center() + offset * tile_size
		var cell_rect := Rect2(cell_center - Vector2.ONE * tile_size * 0.46, Vector2.ONE * tile_size * 0.92)
		var fill := Color(0.36, 0.31, 0.23, 0.76)
		if grid == player_grid:
			fill = Color(0.55, 0.41, 0.24, 0.92)
		draw_rect(cell_rect, fill)
		draw_rect(cell_rect, Color(0.78, 0.66, 0.47, 0.58), false, 1.0)

	var center := map_rect.get_center()
	var forward := Vector2(-sin(_player_heading), -cos(_player_heading))
	var side := Vector2(-forward.y, forward.x)
	var marker := PackedVector2Array([
		center + forward * 9.0,
		center - forward * 5.0 + side * 5.0,
		center - forward * 5.0 - side * 5.0,
	])
	draw_colored_polygon(marker, Color(1.0, 0.88, 0.62, 1.0))
	draw_rect(map_rect, Color(0.78, 0.66, 0.47, 0.85), false, 2.0)
