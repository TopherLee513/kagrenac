extends Node3D

const Loader = preload("res://addons/godowind/terrain_loader.gd")

@export_dir var install_path: String = "${DATA_FILES_PATH}"
@export var game_id: String = "tes3"
@export var center_x: int = -2
@export var center_y: int = -9
@export var radius: int = 1

@onready var terrain: Node3D = $World/Terrain
@onready var camera: Camera3D = $World/Camera3D
@onready var menu: Control = $Menu
@onready var status_label: Label = $Menu/Panel/Margin/VBox/Status
@onready var install_path_edit: LineEdit = $Menu/Panel/Margin/VBox/InstallRow/InstallPath
@onready var plugin_list: ItemList = $Menu/Panel/Margin/VBox/PluginList
@onready var game_choice: OptionButton = $Menu/Panel/Margin/VBox/GameRow/GameChoice
@onready var grid_x_edit: LineEdit = $Menu/Panel/Margin/VBox/GridRow/GridX
@onready var grid_y_edit: LineEdit = $Menu/Panel/Margin/VBox/GridRow/GridY
@onready var radius_box: SpinBox = $Menu/Panel/Margin/VBox/GridRow/Radius
@onready var file_dialog: FileDialog = $InstallDialog

var runtime: GodowindRuntime
var _settings := {}
var _yaw := 0.0
var _pitch := -0.3
var _fly_speed := 40.0
var _flying := false
var _on_foot := false
var _playing_video := false
var _video_queue: PackedStringArray = PackedStringArray()
var _video_at := 0
var player: CharacterBody3D
var video_layer: CanvasLayer
var video_player: VideoStreamPlayer
var title_layer: CanvasLayer
var menu_art: TextureRect
var menu_player: VideoStreamPlayer
var hud: Label
var _video_done := Callable()
var splash_layer: CanvasLayer
var splash_art: TextureRect
var splash_caption: Label
var _splash_paths := PackedStringArray()
var _splash_at := 0


func _ready() -> void:
	if install_path.begins_with("${"):
		install_path = ""
	runtime = GodowindRuntime.new()
	runtime.name = "GodowindRuntime"
	add_child(runtime)
	game_choice.add_item("Morrowind", 0)
	game_choice.set_item_metadata(0, "tes3")
	game_choice.add_item("Oblivion", 1)
	game_choice.set_item_metadata(1, "tes4")
	game_choice.item_selected.connect(_on_game_selected)
	$Menu/Panel/Margin/VBox/InstallRow/Browse.pressed.connect(_browse_install)
	$Menu/Panel/Margin/VBox/PluginRow/RefreshPlugins.pressed.connect(_refresh_plugins)
	$Menu/Panel/Margin/VBox/ActionRow/Start.pressed.connect(_start_game)
	$Menu/Panel/Margin/VBox/ActionRow/ShowTerrain.pressed.connect(_show_terrain)
	$Menu/Panel/Margin/VBox/ActionRow/Exit.pressed.connect(_exit_game)
	_build_player()
	_build_video()
	_build_title()
	_build_splash()
	file_dialog.dir_selected.connect(_install_selected)
	_settings = Loader.load_settings()
	if str(_settings.get("morrowind_install", "")).is_empty() and not install_path.is_empty():
		_settings["morrowind_install"] = install_path
	game_id = str(_settings.get("game_id", game_id))
	_select_game(game_id)
	center_x = int(_settings.get("grid_x", center_x))
	center_y = int(_settings.get("grid_y", center_y))
	radius = int(_settings.get("radius", radius))
	grid_x_edit.text = str(center_x)
	grid_y_edit.text = str(center_y)
	radius_box.value = radius
	install_path_edit.text = Loader.install_path_for(_settings)
	_refresh_plugins()
	camera.far = 8000.0
	_sync_look_from_camera()
	status_label.text = "Start loads the game, plays the intro, then opens the main menu. Show terrain still streams a land patch."


func _select_game(id: String) -> void:
	game_id = Loader.normalize_game_id(id)
	for i in game_choice.item_count:
		if str(game_choice.get_item_metadata(i)) == game_id:
			game_choice.select(i)
			return


func _capture() -> void:
	var key := Loader.install_key(game_id)
	_settings[key] = install_path_edit.text.strip_edges()
	_settings["game_id"] = game_id
	_settings["grid_x"] = int(grid_x_edit.text)
	_settings["grid_y"] = int(grid_y_edit.text)
	_settings["radius"] = int(radius_box.value)
	_settings["plugins"] = _selected_plugins()
	Loader.save_settings(_settings)


func _on_game_selected(index: int) -> void:
	_capture()
	game_id = str(game_choice.get_item_metadata(index))
	_settings["game_id"] = game_id
	install_path_edit.text = Loader.install_path_for(_settings)
	_refresh_plugins()
	if game_id != "tes3":
		status_label.text = "Oblivion's install path is saved. Terrain streaming is Morrowind LAND and LTEX for now."


func _browse_install() -> void:
	file_dialog.current_path = install_path_edit.text
	file_dialog.popup_centered_ratio(0.85)


func _install_selected(path: String) -> void:
	install_path_edit.text = path
	_capture()
	_refresh_plugins()


func _refresh_plugins() -> void:
	plugin_list.clear()
	var path := install_path_edit.text.strip_edges()
	if path.is_empty():
		status_label.text = "Choose the game folder or its Data Files folder."
		return
	runtime.set_game_id(game_id)
	runtime.set_data_files(path)
	var plugins := runtime.scan_plugins()
	var saved: PackedStringArray = _settings.get("plugins", PackedStringArray())
	var preferred := Loader.preferred_plugins(game_id, plugins)
	var use_saved := not saved.is_empty()
	for plugin in plugins:
		var index := plugin_list.add_item(plugin)
		if (use_saved and saved.has(plugin)) or (not use_saved and preferred.has(plugin)):
			plugin_list.select(index, false)
	if plugins.is_empty():
		status_label.text = "No plugins found. Select the game folder or its Data Files folder."
	elif game_id == "tes3":
		status_label.text = "Morrowind.esm and Bloodmoon.esm are selected when present. Tribunal is optional."
	else:
		status_label.text = "Oblivion.esm is selected when present. Terrain streaming still requires Morrowind."


func _selected_plugins() -> PackedStringArray:
	var selected := PackedStringArray()
	for index in plugin_list.get_selected_items():
		selected.append(plugin_list.get_item_text(index))
	return selected


func _start_game() -> void:
	_capture()
	var path := install_path_edit.text.strip_edges()
	if path.is_empty():
		status_label.text = "Select the game folder or its Data Files folder."
		return
	status_label.text = "Reading plugins the way the game does..."
	await get_tree().process_frame
	runtime.set_game_id(game_id)
	runtime.set_data_files(path)
	if game_id != "tes3":
		status_label.text = "The intro and New Game path are Morrowind for now."
		return
	_splash_paths = PackedStringArray()
	await _show_loading_screen("Loading")
	if not runtime.load_terrain_data(_selected_plugins()):
		_hide_loading_screen()
		status_label.text = runtime.get_last_error()
		return
	var art: Image = runtime.load_menu_background()
	if art != null and not art.is_empty():
		menu_art.texture = ImageTexture.create_from_image(art)
	else:
		menu_art.texture = null
	menu_art.modulate.a = 0.0
	var menu_bik := str(runtime.menu_video_path())
	var menu_ogv := ""
	if not menu_bik.is_empty():
		status_label.text = "Preparing %s" % menu_bik.get_file()
		await get_tree().process_frame
		menu_ogv = str(runtime.convert_bik_to_ogv(menu_bik))
		if menu_ogv.is_empty():
			status_label.text = runtime.get_last_error()
	menu.visible = false
	_hide_loading_screen()
	title_layer.visible = true
	_on_foot = false
	if menu_ogv.is_empty():
		menu_player.stop()
		menu_art.modulate.a = 1.0
		return
	var stream := VideoStreamTheora.new()
	stream.file = menu_ogv
	menu_player.stream = stream
	menu_player.modulate.a = 1.0
	menu_player.play()


func _blend_menu_art() -> void:
	if not title_layer.visible:
		return
	var blend := create_tween()
	blend.set_parallel(true)
	blend.tween_property(menu_player, "modulate:a", 0.0, 1.4)
	blend.tween_property(menu_art, "modulate:a", 1.0, 1.4)


func _play_videos(paths: PackedStringArray, done: Callable) -> void:
	_video_done = done
	_video_queue = paths
	_video_at = 0
	_playing_video = true
	menu.visible = false
	title_layer.visible = false
	menu_player.stop()
	video_layer.visible = true
	_play_video_at(0)


func _play_video_at(index: int) -> void:
	if index >= _video_queue.size():
		_finish_videos()
		return
	_video_at = index
	var stream := VideoStreamTheora.new()
	stream.file = _video_queue[index]
	video_player.stream = stream
	video_player.play()


func _finish_videos() -> void:
	_playing_video = false
	video_player.stop()
	video_layer.visible = false
	var done := _video_done
	_video_done = Callable()
	if done.is_valid():
		done.call()


func _skip_video() -> void:
	if not _playing_video:
		return
	_playing_video = false
	video_player.stop()
	_playing_video = true
	_play_video_at(_video_at + 1)


func _show_title_menu() -> void:
	menu.visible = false
	video_layer.visible = false
	title_layer.visible = true
	_on_foot = false


func _new_game() -> void:
	menu_player.stop()
	title_layer.visible = false
	hud.text = "Preparing the intro..."
	hud.visible = true
	var sources: PackedStringArray = runtime.list_intro_videos()
	var ready := PackedStringArray()
	for source in sources:
		hud.text = "Preparing %s" % source.get_file()
		await get_tree().process_frame
		var ogv := str(runtime.convert_bik_to_ogv(source))
		if ogv.is_empty():
			continue
		ready.append(ogv)
	if ready.is_empty():
		_load_prison()
		return
	_play_videos(ready, _load_prison)


func _load_prison() -> void:
	title_layer.visible = false
	hud.visible = false
	await _show_loading_screen("Loading")
	runtime.unload_cells()
	runtime.unload_terrain()
	var cell := runtime.load_cell_into("Imperial Prison Ship", $World/Cells)
	_hide_loading_screen()
	if cell == null:
		hud.visible = false
		title_layer.visible = true
		status_label.text = runtime.get_last_error()
		menu.visible = true
		return
	_set_interior_mood(true)
	var origin: Vector3 = cell.get_meta("kagrenac_center", Vector3.ZERO)
	_begin_walk(origin)


func _enter_door(body: Object) -> void:
	var cell_name := str(body.get_meta("kagrenac_dest_cell"))
	var pos: Vector3 = body.get_meta("kagrenac_dest_pos")
	var interior := bool(body.get_meta("kagrenac_dest_interior"))
	var gx := int(body.get_meta("kagrenac_dest_grid_x"))
	var gy := int(body.get_meta("kagrenac_dest_grid_y"))
	hud.visible = false
	await _show_loading_screen("Loading")
	runtime.unload_cells()
	runtime.unload_terrain()
	if interior:
		if cell_name.is_empty():
			_hide_loading_screen()
			hud.visible = true
			hud.text = "That door has no destination."
			return
		var cell := runtime.load_cell_into(cell_name, $World/Cells)
		_hide_loading_screen()
		if cell == null:
			hud.visible = true
			hud.text = runtime.get_last_error()
			return
		_set_interior_mood(true)
		_begin_walk(pos)
		return
	var count := runtime.load_terrain_region(gx, gy, 1, terrain)
	_hide_loading_screen()
	if count <= 0:
		hud.visible = true
		hud.text = runtime.get_last_error()
		return
	_set_interior_mood(false)
	_begin_walk(pos)


func _try_use() -> void:
	if not _on_foot:
		return
	var origin := camera.global_position
	var target := origin - camera.global_transform.basis.z * 2.4
	var query := PhysicsRayQueryParameters3D.create(origin, target)
	var hit := camera.get_world_3d().direct_space_state.intersect_ray(query)
	if hit.is_empty():
		return
	var collider: Object = hit.collider
	if collider != null and collider.has_meta("kagrenac_dest_pos"):
		_enter_door(collider)


func _set_interior_mood(interior: bool) -> void:
	var env: Environment = $World/Environment.environment
	if interior:
		env.background_mode = Environment.BG_COLOR
		env.background_color = Color(0.02, 0.018, 0.016)
		env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
		env.ambient_light_color = Color(0.42, 0.36, 0.3)
		env.ambient_light_energy = 0.55
	else:
		env.background_mode = Environment.BG_SKY
		env.ambient_light_source = Environment.AMBIENT_SOURCE_SKY
		env.ambient_light_energy = 1.0


func _begin_walk(pos: Vector3) -> void:
	_on_foot = true
	_flying = false
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
	menu.visible = false
	title_layer.visible = false
	var kept := camera.global_transform
	camera.reparent(player)
	camera.position = Vector3(0, 1.45, 0)
	camera.rotation = Vector3(_pitch, 0, 0)
	player.collision_layer = 1
	player.collision_mask = 1
	player.velocity = Vector3.ZERO
	player.global_position = pos + Vector3(0, 0.25, 0)
	player.rotation = Vector3(0, kept.basis.get_euler().y, 0)
	_yaw = player.rotation.y
	hud.visible = true
	hud.text = "Right mouse looks. WASD walks, Shift runs, Space jumps, F uses a door."


func _build_player() -> void:
	player = CharacterBody3D.new()
	player.name = "Player"
	player.collision_layer = 0
	player.collision_mask = 0
	var shape := CollisionShape3D.new()
	var capsule := CapsuleShape3D.new()
	capsule.radius = 0.32
	capsule.height = 1.7
	shape.shape = capsule
	shape.position = Vector3(0, 0.85, 0)
	player.add_child(shape)
	$World.add_child(player)


func _build_video() -> void:
	video_layer = CanvasLayer.new()
	video_layer.visible = false
	video_layer.layer = 20
	var backdrop := ColorRect.new()
	backdrop.color = Color(0, 0, 0, 1)
	backdrop.set_anchors_preset(Control.PRESET_FULL_RECT)
	video_player = VideoStreamPlayer.new()
	video_player.set_anchors_preset(Control.PRESET_FULL_RECT)
	video_player.expand = true
	video_player.finished.connect(_skip_video)
	var skip := Label.new()
	skip.text = "Click, Enter, or Esc skips"
	skip.set_anchors_preset(Control.PRESET_BOTTOM_WIDE)
	skip.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	skip.offset_top = -36
	video_layer.add_child(backdrop)
	video_layer.add_child(video_player)
	video_layer.add_child(skip)
	add_child(video_layer)


func _build_splash() -> void:
	splash_layer = CanvasLayer.new()
	splash_layer.visible = false
	splash_layer.layer = 40
	var backdrop := ColorRect.new()
	backdrop.color = Color(0, 0, 0, 1)
	backdrop.set_anchors_preset(Control.PRESET_FULL_RECT)
	splash_art = TextureRect.new()
	splash_art.set_anchors_preset(Control.PRESET_FULL_RECT)
	splash_art.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	splash_art.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
	splash_art.mouse_filter = Control.MOUSE_FILTER_IGNORE
	var track := ColorRect.new()
	track.color = Color(0.12, 0.09, 0.06, 1)
	track.set_anchors_preset(Control.PRESET_CENTER_BOTTOM)
	track.offset_left = -280
	track.offset_right = 280
	track.offset_top = -56
	track.offset_bottom = -36
	var fill := ColorRect.new()
	fill.color = Color(0.75, 0.58, 0.28, 1)
	fill.set_anchors_preset(Control.PRESET_FULL_RECT)
	track.add_child(fill)
	splash_caption = Label.new()
	splash_caption.text = "Loading"
	splash_caption.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	splash_caption.set_anchors_preset(Control.PRESET_CENTER_BOTTOM)
	splash_caption.offset_left = -200
	splash_caption.offset_right = 200
	splash_caption.offset_top = -32
	splash_caption.offset_bottom = -8
	splash_layer.add_child(backdrop)
	splash_layer.add_child(splash_art)
	splash_layer.add_child(track)
	splash_layer.add_child(splash_caption)
	add_child(splash_layer)


func _show_loading_screen(caption: String) -> void:
	if _splash_paths.is_empty():
		_splash_paths = runtime.list_splash_images()
	if not _splash_paths.is_empty():
		var path := str(_splash_paths[_splash_at % _splash_paths.size()])
		_splash_at += 1
		var image: Image = runtime.load_splash_image(path)
		if image != null and not image.is_empty():
			splash_art.texture = ImageTexture.create_from_image(image)
	splash_caption.text = caption
	splash_layer.visible = true
	await get_tree().process_frame


func _hide_loading_screen() -> void:
	splash_layer.visible = false


func _build_title() -> void:
	title_layer = CanvasLayer.new()
	title_layer.visible = false
	title_layer.layer = 15
	var backdrop := ColorRect.new()
	backdrop.color = Color(0.03, 0.025, 0.02, 1)
	backdrop.set_anchors_preset(Control.PRESET_FULL_RECT)
	menu_art = TextureRect.new()
	menu_art.set_anchors_preset(Control.PRESET_FULL_RECT)
	menu_art.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	menu_art.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_COVERED
	menu_art.mouse_filter = Control.MOUSE_FILTER_IGNORE
	menu_art.modulate.a = 0.0
	menu_player = VideoStreamPlayer.new()
	menu_player.set_anchors_preset(Control.PRESET_FULL_RECT)
	menu_player.expand = true
	menu_player.mouse_filter = Control.MOUSE_FILTER_IGNORE
	menu_player.finished.connect(_blend_menu_art)
	var box := VBoxContainer.new()
	box.set_anchors_preset(Control.PRESET_CENTER)
	box.offset_left = -160
	box.offset_top = -80
	box.offset_right = 160
	box.offset_bottom = 80
	box.alignment = BoxContainer.ALIGNMENT_CENTER
	box.add_theme_constant_override("separation", 14)
	var heading := Label.new()
	heading.text = "Morrowind"
	heading.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	var new_game := Button.new()
	new_game.text = "New Game"
	new_game.pressed.connect(_new_game)
	var back := Button.new()
	back.text = "Return"
	back.pressed.connect(func() -> void:
		menu_player.stop()
		title_layer.visible = false
		menu.visible = true
	)
	box.add_child(heading)
	box.add_child(new_game)
	box.add_child(back)
	title_layer.add_child(backdrop)
	title_layer.add_child(menu_art)
	title_layer.add_child(menu_player)
	title_layer.add_child(box)
	add_child(title_layer)
	hud = Label.new()
	hud.visible = false
	hud.set_anchors_preset(Control.PRESET_BOTTOM_WIDE)
	hud.offset_top = -40
	hud.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	var hud_layer := CanvasLayer.new()
	hud_layer.layer = 10
	hud_layer.add_child(hud)
	add_child(hud_layer)


func _show_terrain() -> void:
	_capture()
	var path := install_path_edit.text.strip_edges()
	if path.is_empty():
		status_label.text = "Select the game folder or its Data Files folder."
		return
	status_label.text = "Reading LAND and LTEX..."
	await get_tree().process_frame
	runtime.set_game_id(game_id)
	runtime.set_data_files(path)
	if not runtime.load_terrain_data(_selected_plugins()):
		status_label.text = runtime.get_last_error()
		return
	var gx := int(grid_x_edit.text)
	var gy := int(grid_y_edit.text)
	var span := int(radius_box.value)
	var count := runtime.load_terrain_region(gx, gy, span, terrain)
	if count <= 0:
		status_label.text = runtime.get_last_error()
		return
	Loader.frame_camera(camera, terrain)
	camera.far = 8000.0
	_on_foot = false
	_flying = false
	if camera.get_parent() != $World:
		var kept := camera.global_transform
		camera.reparent($World)
		camera.global_transform = kept
	_set_interior_mood(false)
	_sync_look_from_camera()
	menu.visible = true
	hud.visible = false
	status_label.text = "Terrain tiles: %d. Hold right mouse to look. WASD moves, Q/E down/up, Shift is faster. %s" % [count, runtime.get_status()]


func _sync_look_from_camera() -> void:
	_yaw = camera.global_rotation.y
	_pitch = camera.global_rotation.x


func _unhandled_input(event: InputEvent) -> void:
	if _playing_video and event.is_pressed():
		var skip := false
		if event is InputEventMouseButton and event.button_index == MOUSE_BUTTON_LEFT:
			skip = true
		elif event is InputEventKey and event.keycode in [KEY_ESCAPE, KEY_ENTER, KEY_SPACE, KEY_KP_ENTER]:
			skip = true
		if skip:
			_skip_video()
			get_viewport().set_input_as_handled()
		return
	if _on_foot and event is InputEventKey and event.pressed and event.keycode == KEY_F and not event.echo:
		_try_use()
		get_viewport().set_input_as_handled()
		return
	if event is InputEventMouseButton and event.button_index == MOUSE_BUTTON_RIGHT:
		_flying = event.pressed
		Input.mouse_mode = Input.MOUSE_MODE_CAPTURED if event.pressed else Input.MOUSE_MODE_VISIBLE
		get_viewport().set_input_as_handled()
	elif event is InputEventMouseButton and event.pressed and _flying:
		if event.button_index == MOUSE_BUTTON_WHEEL_UP:
			_fly_speed = minf(_fly_speed * 1.15, 500.0)
		elif event.button_index == MOUSE_BUTTON_WHEEL_DOWN:
			_fly_speed = maxf(_fly_speed / 1.15, 4.0)
	elif event is InputEventMouseMotion and (_flying or (_on_foot and Input.mouse_mode == Input.MOUSE_MODE_CAPTURED)):
		_yaw -= event.relative.x * 0.003
		_pitch = clampf(_pitch - event.relative.y * 0.003, -1.45, 1.45)
		if _on_foot:
			player.rotation = Vector3(0, _yaw, 0)
			camera.rotation = Vector3(_pitch, 0, 0)
		else:
			camera.global_rotation = Vector3(_pitch, _yaw, 0.0)
	elif event is InputEventKey and event.pressed and event.keycode == KEY_ESCAPE and _flying:
		_flying = false
		Input.mouse_mode = Input.MOUSE_MODE_VISIBLE


func _physics_process(delta: float) -> void:
	if not _on_foot:
		return
	var cam_basis := camera.global_transform.basis
	var forward := Vector3(-cam_basis.z.x, 0, -cam_basis.z.z)
	var right := Vector3(cam_basis.x.x, 0, cam_basis.x.z)
	if forward.length_squared() > 0.0001:
		forward = forward.normalized()
	if right.length_squared() > 0.0001:
		right = right.normalized()
	var wish := Vector3.ZERO
	if Input.is_physical_key_pressed(KEY_W):
		wish += forward
	if Input.is_physical_key_pressed(KEY_S):
		wish -= forward
	if Input.is_physical_key_pressed(KEY_A):
		wish -= right
	if Input.is_physical_key_pressed(KEY_D):
		wish += right
	var speed := 3.4 * (1.7 if Input.is_physical_key_pressed(KEY_SHIFT) else 1.0)
	var vel := player.velocity
	if wish.length_squared() > 0.0001:
		wish = wish.normalized() * speed
		vel.x = wish.x
		vel.z = wish.z
	else:
		vel.x = move_toward(vel.x, 0.0, speed * 8.0 * delta)
		vel.z = move_toward(vel.z, 0.0, speed * 8.0 * delta)
	if player.is_on_floor():
		if Input.is_physical_key_pressed(KEY_SPACE):
			vel.y = 4.2
		elif vel.y < 0.0:
			vel.y = -0.2
	else:
		vel.y -= 16.0 * delta
	player.velocity = vel
	player.move_and_slide()


func _process(delta: float) -> void:
	if _on_foot or _playing_video:
		return
	var focus := get_viewport().gui_get_focus_owner()
	if focus is LineEdit:
		return
	var wish := Vector3.ZERO
	var cam_basis := camera.global_transform.basis
	if Input.is_physical_key_pressed(KEY_W):
		wish -= cam_basis.z
	if Input.is_physical_key_pressed(KEY_S):
		wish += cam_basis.z
	if Input.is_physical_key_pressed(KEY_A):
		wish -= cam_basis.x
	if Input.is_physical_key_pressed(KEY_D):
		wish += cam_basis.x
	if Input.is_physical_key_pressed(KEY_E) or Input.is_physical_key_pressed(KEY_SPACE):
		wish += Vector3.UP
	if Input.is_physical_key_pressed(KEY_Q):
		wish -= Vector3.UP
	if wish.length_squared() < 0.0001:
		return
	var speed := _fly_speed * (4.0 if Input.is_physical_key_pressed(KEY_SHIFT) else 1.0)
	camera.global_position += wish.normalized() * speed * delta


func _exit_game() -> void:
	get_tree().quit()
