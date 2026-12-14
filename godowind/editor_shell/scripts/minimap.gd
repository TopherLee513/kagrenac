extends Control
class_name GodowindMiniMap

const TOUCH_MAP_ICON = preload("res://icons/touch_map.svg")

signal map_requested

const CELL_SIZE_METERS := 8192.0 / 69.99
const VIEW_RADIUS_CELLS := 3.5

var _player_position := Vector3.ZERO
var _player_heading := 0.0
var _interior_north_heading := 0.0
var _cell_grids: Array[Vector2i] = []
var _door_pois := PackedVector3Array()
var _interior_view: SubViewportContainer
var _interior_viewport: SubViewport
var _interior_camera: Camera3D
var _interior_mode := false
var _map_icon: TextureRect


func _ready() -> void:
	mouse_filter = Control.MOUSE_FILTER_STOP
	_interior_view = SubViewportContainer.new()
	_interior_view.name = "InteriorTopView"
	_interior_view.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_interior_view.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_interior_view.stretch = true
	_interior_view.hide()
	add_child(_interior_view)
	_interior_viewport = SubViewport.new()
	_interior_viewport.size = Vector2i(192, 192)
	_interior_viewport.transparent_bg = false
	_interior_viewport.render_target_update_mode = SubViewport.UPDATE_ALWAYS
	_interior_view.add_child(_interior_viewport)
	_interior_camera = Camera3D.new()
	_interior_camera.name = "InteriorMapCamera"
	_interior_camera.projection = Camera3D.PROJECTION_ORTHOGONAL
	_interior_camera.size = 22.0
	_interior_camera.near = 0.1
	_interior_camera.far = 400.0
	_interior_camera.current = true
	_interior_viewport.add_child(_interior_camera)
	var environment := WorldEnvironment.new()
	var environment_resource := Environment.new()
	environment_resource.background_mode = Environment.BG_COLOR
	environment_resource.background_color = Color(0.035, 0.043, 0.047, 1.0)
	environment_resource.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	environment_resource.ambient_light_color = Color(0.8, 0.78, 0.72)
	environment_resource.ambient_light_energy = 0.9
	environment.environment = environment_resource
	_interior_camera.environment = environment_resource
	_interior_viewport.add_child(environment)
	var light := DirectionalLight3D.new()
	light.rotation_degrees = Vector3(-62.0, -25.0, 0.0)
	light.light_energy = 1.15
	_interior_viewport.add_child(light)
	_map_icon = TextureRect.new()
	_map_icon.name = "MapButtonIcon"
	_map_icon.texture = TOUCH_MAP_ICON
	_map_icon.position = Vector2(7, 7)
	_map_icon.size = Vector2(18, 18)
	_map_icon.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_map_icon.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	add_child(_map_icon)


func update_map(player_position: Vector3, player_heading: float, cell_grids: Array[Vector2i], door_pois: PackedVector3Array = PackedVector3Array()) -> void:
	_interior_mode = false
	_interior_north_heading = 0.0
	_interior_view.hide()
	_player_position = player_position
	_player_heading = player_heading
	_cell_grids.clear()
	_cell_grids.append_array(cell_grids)
	_door_pois = door_pois
	queue_redraw()


func update_interior(player_position: Vector3, player_heading: float, world_3d: World3D,
		north_direction: Vector3 = Vector3(0.0, 0.0, -1.0)) -> void:
	_interior_mode = true
	_cell_grids.clear()
	_door_pois.clear()
	_interior_viewport.world_3d = world_3d
	var camera_position := player_position + Vector3.UP * 28.0
	_interior_camera.global_position = camera_position
	var map_north := Vector3(north_direction.x, 0.0, north_direction.z).normalized()
	if map_north.length_squared() < 0.001:
		map_north = Vector3(0.0, 0.0, -1.0)
	_interior_north_heading = atan2(-map_north.x, -map_north.z)
	_interior_camera.look_at_from_position(camera_position, player_position, map_north)
	_interior_view.show()
	_player_position = player_position
	_player_heading = player_heading
	queue_redraw()


func _draw() -> void:
	var map_rect := Rect2(Vector2.ZERO, size).grow(-1.0)
	if _interior_mode:
		var center := map_rect.get_center()
		var relative_heading := _player_heading - _interior_north_heading
		var forward := Vector2(-sin(relative_heading), -cos(relative_heading))
		var side := Vector2(-forward.y, forward.x)
		draw_colored_polygon(PackedVector2Array([
			center + forward * 8.0,
			center - forward * 5.0 + side * 5.0,
			center - forward * 5.0 - side * 5.0,
		]), Color(1.0, 0.88, 0.62, 1.0))
		draw_rect(map_rect, Color(0.78, 0.66, 0.47, 0.85), false, 2.0)
		return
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
	for poi in _door_pois:
		var poi_offset := Vector2(poi.x / CELL_SIZE_METERS - world_x, -poi.z / CELL_SIZE_METERS - world_z)
		if absf(poi_offset.x) > VIEW_RADIUS_CELLS or absf(poi_offset.y) > VIEW_RADIUS_CELLS:
			continue
		var poi_position := map_rect.get_center() + poi_offset * tile_size
		draw_circle(poi_position, 3.2, Color(0.98, 0.78, 0.34, 1.0))
		draw_circle(poi_position, 5.0, Color(0.98, 0.78, 0.34, 0.45), false, 1.0)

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
	draw_string(get_theme_default_font(), map_rect.position + Vector2(7, 15), "MAP", HORIZONTAL_ALIGNMENT_LEFT, -1, 10, Color(0.95, 0.85, 0.68, 0.9))


func _gui_input(event: InputEvent) -> void:
	if event is InputEventScreenTouch and event.pressed:
		map_requested.emit()
		accept_event()
	elif event is InputEventMouseButton and event.button_index == MOUSE_BUTTON_LEFT and event.pressed:
		map_requested.emit()
		accept_event()
