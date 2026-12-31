extends Control
class_name GodowindMiniMap

const TOUCH_MAP_ICON = preload("res://icons/touch_map.svg")

signal map_requested

const EXTERIOR_MAP_SIZE_METERS := 180.0
const INTERIOR_MAP_SIZE_METERS := 16.0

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
var _cell_size_meters := 8192.0 / 69.99


func _ready() -> void:
	mouse_filter = Control.MOUSE_FILTER_STOP
	_interior_view = SubViewportContainer.new()
	_interior_view.name = "InteriorTopView"
	_interior_view.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_interior_view.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_interior_view.stretch = true
	_interior_view.z_index = -1
	_interior_view.hide()
	add_child(_interior_view)
	_interior_viewport = SubViewport.new()
	_interior_viewport.size = Vector2i(192, 192)
	_interior_viewport.transparent_bg = false
	_interior_viewport.render_target_update_mode = SubViewport.UPDATE_WHEN_VISIBLE
	_interior_view.add_child(_interior_viewport)
	_interior_camera = Camera3D.new()
	_interior_camera.name = "InteriorMapCamera"
	_interior_camera.projection = Camera3D.PROJECTION_ORTHOGONAL
	_interior_camera.size = INTERIOR_MAP_SIZE_METERS
	_interior_camera.near = 0.1
	_interior_camera.far = 2000.0
	# Layer 20 contains actors and small pickup items. They remain visible in
	# gameplay but do not clutter the top-down map render.
	_interior_camera.set_cull_mask_value(20, false)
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


func update_map(player_position: Vector3, player_heading: float, cell_grids: Array[Vector2i], door_pois: PackedVector3Array = PackedVector3Array(), world_3d: World3D = null, cell_size_meters: float = 8192.0 / 69.99) -> void:
	_interior_mode = false
	_interior_north_heading = 0.0
	_interior_view.show()
	if world_3d != null:
		_interior_viewport.world_3d = world_3d
	_player_position = player_position
	_cell_size_meters = maxf(cell_size_meters, 0.01)
	_player_heading = player_heading
	_cell_grids.clear()
	_cell_grids.append_array(cell_grids)
	_door_pois = door_pois
	var camera_height := EXTERIOR_MAP_SIZE_METERS * 2.2
	var camera_position := player_position + Vector3.UP * camera_height
	_interior_camera.size = EXTERIOR_MAP_SIZE_METERS
	_interior_camera.look_at_from_position(camera_position, player_position, Vector3(0.0, 0.0, -1.0))
	queue_redraw()


func update_interior(player_position: Vector3, player_heading: float, world_3d: World3D,
		north_direction: Vector3 = Vector3(0.0, 0.0, -1.0), door_pois: PackedVector3Array = PackedVector3Array()) -> void:
	_interior_mode = true
	_cell_grids.clear()
	_door_pois = door_pois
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
		_draw_door_markers(map_rect)
		draw_rect(map_rect, Color(0.78, 0.66, 0.47, 0.85), false, 2.0)
		return
	draw_rect(map_rect, Color(0.035, 0.043, 0.047, 0.91))
	_draw_door_markers(map_rect)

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


func _draw_door_markers(map_rect: Rect2) -> void:
	if _door_pois.is_empty() or _interior_viewport.size.x <= 0 or _interior_viewport.size.y <= 0:
		return
	var scale := Vector2(map_rect.size.x / float(_interior_viewport.size.x), map_rect.size.y / float(_interior_viewport.size.y))
	for poi in _door_pois:
		var viewport_point := _interior_camera.unproject_position(poi)
		var point := map_rect.position + viewport_point * scale
		if not map_rect.has_point(point):
			continue
		draw_colored_polygon(PackedVector2Array([
			point + Vector2(0, -5), point + Vector2(4, 4), point + Vector2(-4, 4),
		]), Color(1.0, 0.68, 0.24, 1.0))


func _gui_input(event: InputEvent) -> void:
	if event is InputEventScreenTouch and event.pressed:
		map_requested.emit()
		accept_event()
	elif event is InputEventMouseButton and event.button_index == MOUSE_BUTTON_LEFT and event.pressed:
		map_requested.emit()
		accept_event()
