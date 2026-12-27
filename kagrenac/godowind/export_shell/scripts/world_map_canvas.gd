extends Control
class_name GodowindWorldMapCanvas

var _cell_entries: Array[Dictionary] = []
var _player_position := Vector3.ZERO
var _explored := {}
var _cell_size_meters := 8192.0 / 69.99


func _ready() -> void:
	resized.connect(queue_redraw)


func update_map(cell_entries: Array[Dictionary], player_position: Vector3, explored: Dictionary = {}, cell_size_meters: float = 8192.0 / 69.99) -> void:
	_cell_entries.clear()
	_cell_entries.append_array(cell_entries)
	_player_position = player_position
	_explored = explored
	_cell_size_meters = maxf(cell_size_meters, 0.01)
	queue_redraw()


func set_cell_size(cell_size_meters: float) -> void:
	_cell_size_meters = maxf(cell_size_meters, 0.01)
	queue_redraw()


func _draw() -> void:
	draw_rect(Rect2(Vector2.ZERO, size), Color(0.035, 0.043, 0.047, 0.96))
	if _cell_entries.is_empty():
		return

	var first_grid: Vector2i = _cell_entries[0].get("grid", Vector2i.ZERO)
	var min_x := first_grid.x
	var max_x := min_x
	var min_y := first_grid.y
	var max_y := min_y
	for entry in _cell_entries:
		var grid: Vector2i = entry.get("grid", Vector2i.ZERO)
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

	var city_labels := {}
	for entry in _cell_entries:
		var grid: Vector2i = entry.get("grid", Vector2i.ZERO)
		var grid_key := "%d_%d" % [grid.x, grid.y]
		var cell_position := Vector2(grid.x - min_x, max_y - grid.y)
		var cell_rect := Rect2(origin + cell_position * cell_pixels, Vector2.ONE * cell_pixels).grow(-0.35)
		var is_explored: bool = bool(_explored.get(grid_key, false))
		var fill := Color(0.025, 0.034, 0.038, 0.99)
		if is_explored:
			fill = _cell_fill(entry)
		if grid == player_grid:
			fill = Color(0.71, 0.48, 0.22, 1.0)
		draw_rect(cell_rect, fill)
		draw_rect(cell_rect, Color(0.54, 0.45, 0.33, 0.4) if is_explored else Color(0.15, 0.19, 0.19, 0.55), false, 1.0)
		if not is_explored:
			continue
		for poi_value in entry.get("pois", []):
			if not poi_value is Dictionary:
				continue
			var poi: Dictionary = poi_value
			var local: Vector3 = poi.get("position", Vector3.ZERO)
			var point := origin + Vector2(
				float(grid.x - min_x) + local.x / _cell_size_meters,
				float(max_y - grid.y) + 1.0 - local.z / _cell_size_meters) * cell_pixels
			var location_name := str(poi.get("name", ""))
			var city_name := _city_name(location_name)
			if not city_name.is_empty():
				city_labels[city_name] = point
				draw_colored_polygon(PackedVector2Array([
					point + Vector2(0, -6), point + Vector2(6, 0),
					point + Vector2(0, 6), point + Vector2(-6, 0)]), Color(1.0, 0.78, 0.36))
			else:
				draw_circle(point, 2.6, Color(0.97, 0.81, 0.49, 0.95))
	for city_name in city_labels:
		var city_point: Vector2 = city_labels[city_name]
		draw_string(get_theme_default_font(), city_point + Vector2(8, -4), city_name, HORIZONTAL_ALIGNMENT_LEFT, -1, 12, Color(1.0, 0.87, 0.62))

	var player_map_position := Vector2(
		_player_position.x / _cell_size_meters - float(min_x),
		float(max_y + 1) + _player_position.z / _cell_size_meters
	)
	var marker_position := origin + player_map_position * cell_pixels
	var map_rect := Rect2(origin, grid_size)
	if map_rect.has_point(marker_position):
		draw_circle(marker_position, maxf(3.0, cell_pixels * 0.34), Color(1.0, 0.88, 0.62, 1.0))

	draw_rect(map_rect, Color(0.78, 0.66, 0.47, 0.72), false, 1.0)


func _player_grid() -> Vector2i:
	return Vector2i(
		floori(_player_position.x / _cell_size_meters),
		floori(-_player_position.z / _cell_size_meters))


func _cell_fill(entry: Dictionary) -> Color:
	if not bool(entry.get("has_map_color", false)):
		return Color(0.33, 0.28, 0.20, 0.96)
	var raw := int(entry.get("map_color", 0))
	var source := Color8(raw & 255, (raw >> 8) & 255, (raw >> 16) & 255)
	return Color(source.r * 0.74, source.g * 0.70, source.b * 0.64, 0.98)


func _city_name(location_name: String) -> String:
	var candidates := ["Balmora", "Ald'ruhn", "Ald-ruhn", "Vivec", "Sadrith Mora", "Suran", "Gnisis", "Maar Gan", "Molag Mar", "Caldera", "Pelagiad", "Khuul", "Dagon Fel", "Ebonheart"]
	var folded := location_name.to_lower()
	for candidate in candidates:
		if folded.begins_with(candidate.to_lower() + ",") or folded == candidate.to_lower():
			return candidate
	return ""
