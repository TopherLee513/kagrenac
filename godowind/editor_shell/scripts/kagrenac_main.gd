extends Node3D

const Loader = preload("res://addons/godowind/terrain_loader.gd")
const CellData = preload("res://addons/godowind/tes3/cell_data.gd")
const PlayerController = preload("res://addons/godowind/tes3/player.gd")
const MorrowindIniResource = preload("res://addons/godowind/tes3/morrowind_ini.gd")
const TES3_CELL_SIZE_METERS: float = 8192.0 / 69.99

@export_dir var install_path: String = "${DATA_FILES_PATH}"
@export var game_id: String = "tes3"
@export var center_x: int = -2
@export var center_y: int = -9
@export var radius: int = 1
@export var debug_mode: bool = false
@export_range(0.0, 24.0) var game_hour: float = 8.0
@export_range(0.0, 240.0) var game_time_scale: float = 30.0

@onready var terrain: Node3D = $World/Terrain
@onready var camera: Camera3D = $World/Camera3D
@onready var menu: Control = $Menu
@onready var status_label: Label = $Menu/Panel/Margin/VBox/Status
@onready var install_path_edit: LineEdit = $Menu/Panel/Margin/VBox/InstallRow/InstallPath
@onready var plugin_list: ItemList = $Menu/Panel/Margin/VBox/PluginList
@onready var plugin_header_label: Label = $Menu/Panel/Margin/VBox/PluginHeader
@onready var game_choice: OptionButton = $Menu/Panel/Margin/VBox/GameRow/GameChoice
@onready var grid_x_edit: LineEdit = $Menu/Panel/Margin/VBox/GridRow/GridX
@onready var grid_y_edit: LineEdit = $Menu/Panel/Margin/VBox/GridRow/GridY
@onready var radius_box: SpinBox = $Menu/Panel/Margin/VBox/GridRow/Radius
@onready var file_dialog: FileDialog = $InstallDialog

var runtime: Node3D
var morrowind_ini
var _settings := {}
var _yaw := 0.0
var _pitch := -0.3
var _fly_speed := 40.0
var _flying := false
var _on_foot := false
var _playing_video := false
var _video_queue: PackedStringArray = PackedStringArray()
var _video_at := 0
var _menu_video_queue: PackedStringArray = PackedStringArray()
var _menu_video_at := 0
var _menu_loop_video_at := -1
var player
var video_layer: CanvasLayer
var video_player: VideoStreamPlayer
var title_layer: CanvasLayer
var menu_art: TextureRect
var menu_player: VideoStreamPlayer
var title_status: Label
var hud: Label
var _video_done := Callable()
var splash_layer: CanvasLayer
var splash_art: TextureRect
var splash_caption: Label
var _splash_paths := PackedStringArray()
var _splash_at := 0
var _in_interior := true
var _render_distance := 8000.0
var _title_menu_box: VBoxContainer
var _options_panel: VBoxContainer
var _volume_slider: HSlider
var _volume_value: Label
var _resolution_choice: OptionButton
var _fullscreen_toggle: CheckButton
var _render_distance_slider: HSlider
var _render_distance_value: Label
var _options_status: Label


func _ready() -> void:
	if install_path.begins_with("${"):
		install_path = ""
	if not ClassDB.can_instantiate("GodowindRuntime"):
		status_label.text = "Godowind extension unavailable. Check the editor output and reload the project."
		push_error(status_label.text)
		return
	runtime = ClassDB.instantiate("GodowindRuntime") as Node3D
	runtime.name = "GodowindRuntime"
	add_child(runtime)
	runtime.set_debug_mode(debug_mode)
	game_choice.add_item("Morrowind", 0)
	game_choice.set_item_metadata(0, "tes3")
	game_choice.add_item("Oblivion", 1)
	game_choice.set_item_metadata(1, "tes4")
	game_choice.item_selected.connect(_on_game_selected)
	$Menu/Panel/Margin/VBox/InstallRow/Browse.pressed.connect(_browse_install)
	$Menu/Panel/Margin/VBox/PluginRow/RefreshPlugins.pressed.connect(_refresh_plugins)
	plugin_list.item_selected.connect(_show_plugin_header)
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
	_apply_saved_options()
	grid_x_edit.text = str(center_x)
	grid_y_edit.text = str(center_y)
	radius_box.value = radius
	install_path_edit.text = Loader.install_path_for(_settings)
	_refresh_plugins()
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
	morrowind_ini = MorrowindIniResource.from_snapshot(runtime.read_morrowind_ini())
	runtime.set_meta("tes3_morrowind_ini", morrowind_ini)
	var plugins: PackedStringArray = runtime.scan_plugins()
	var plugin_headers: Dictionary = {}
	for header in runtime.inspect_plugin_headers():
		plugin_headers[str(header.get("plugin_name", ""))] = header
	var configured_order: PackedStringArray = morrowind_ini.get_game_file_order()
	var saved: PackedStringArray = _settings.get("plugins", PackedStringArray())
	var preferred := Loader.preferred_plugins(game_id, plugins)
	var use_saved := not saved.is_empty()
	for plugin in plugins:
		var index := plugin_list.add_item(plugin)
		plugin_list.set_item_metadata(index, plugin_headers.get(plugin, {}))
		if (use_saved and saved.has(plugin)) or (not use_saved and preferred.has(plugin)):
			plugin_list.select(index, false)
	var selected := plugin_list.get_selected_items()
	if selected.is_empty():
		plugin_header_label.text = "Select a plugin to inspect its header."
	else:
		_show_plugin_header(selected[0])
	if plugins.is_empty():
		status_label.text = "No plugins found. Select the game folder or its Data Files folder."
	elif game_id == "tes3":
		var ini_status := "Morrowind.ini lists %d plugin(s)." % configured_order.size() if morrowind_ini.available else "Morrowind.ini unavailable; selected-plugin order will be used."
		status_label.text = "%s Morrowind.esm and Bloodmoon.esm are selected when present. Tribunal is optional." % ini_status
	else:
		status_label.text = "Oblivion.esm is selected when present. Terrain streaming still requires Morrowind."


func _selected_plugins() -> PackedStringArray:
	var selected := PackedStringArray()
	for index in plugin_list.get_selected_items():
		selected.append(plugin_list.get_item_text(index))
	return selected


func _show_plugin_header(index: int) -> void:
	var header: Dictionary = plugin_list.get_item_metadata(index)
	if header.is_empty():
		plugin_header_label.text = "Plugin header is unavailable."
		return
	if not bool(header.get("readable", false)):
		plugin_header_label.text = "%s\nHeader error: %s" % [plugin_list.get_item_text(index), str(header.get("error", "unknown error"))]
		return
	var masters := PackedStringArray()
	for master in header.get("masters", []):
		masters.append(str(master.get("name", "")))
	var master_text := ", ".join(masters) if not masters.is_empty() else "none"
	var plugin_kind := "Master" if bool(header.get("is_master", false)) else "Plugin"
	plugin_header_label.text = "%s | v%s | %d records | by %s\n%s\nMasters: %s" % [
		plugin_kind,
		str(header.get("version", 0.0)),
		int(header.get("num_records", 0)),
		str(header.get("author", "unknown")),
		str(header.get("description", "")),
		master_text,
	]


func _start_game() -> void:
	_capture()
	title_status.text = ""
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
	var logo_path := str(runtime.find_video_path("bethesda logo.bik"))
	if not logo_path.is_empty():
		status_label.text = "Preparing Bethesda logo..."
		await get_tree().process_frame
		var logo_ogv := str(runtime.convert_bik_to_ogv(logo_path))
		if not logo_ogv.is_empty():
			_play_videos(PackedStringArray([logo_ogv]), _open_title_menu_after_logo)
			return
		title_status.text = runtime.get_last_error()
	await _open_title_menu_after_logo()


func _open_title_menu_after_logo() -> void:
	if not runtime.play_background_music("Music/Special/Morrowind Title.mp3"):
		title_status.text = runtime.get_last_error()
	await _load_title_menu()


func _load_title_menu() -> void:
	_splash_paths = PackedStringArray()
	await _show_loading_screen("Loading")
	if not runtime.load_terrain_data(_selected_plugins()):
		_hide_loading_screen()
		status_label.text = runtime.get_last_error()
		menu.visible = true
		return
	var art: Image = runtime.load_menu_background()
	if art != null and not art.is_empty():
		menu_art.texture = ImageTexture.create_from_image(art)
	else:
		menu_art.texture = null
	menu_art.modulate.a = 0.0
	var loop_video_path := str(runtime.menu_video_path())
	var menu_sources := PackedStringArray([str(runtime.find_video_path("mw_logo.bik")), loop_video_path])
	var prepared_menu_videos := PackedStringArray()
	_menu_loop_video_at = -1
	for source in menu_sources:
		if source.is_empty():
			continue
		status_label.text = "Preparing %s" % source.get_file()
		await get_tree().process_frame
		var ogv := str(runtime.convert_bik_to_ogv(source))
		if not ogv.is_empty():
			if source == loop_video_path:
				_menu_loop_video_at = prepared_menu_videos.size()
			prepared_menu_videos.append(ogv)
	menu.visible = false
	_hide_loading_screen()
	title_layer.visible = true
	_on_foot = false
	player.active = false
	if prepared_menu_videos.is_empty():
		_menu_video_queue.clear()
		menu_player.stop()
		menu_art.modulate.a = 1.0
		return
	_menu_video_queue = prepared_menu_videos
	_menu_video_at = 0
	_play_menu_video_at(_menu_video_at)


func _play_menu_video_at(index: int) -> void:
	if not title_layer.visible or _menu_video_queue.is_empty():
		return
	_menu_video_at = clampi(index, 0, _menu_video_queue.size() - 1)
	var stream := VideoStreamTheora.new()
	stream.file = _menu_video_queue[_menu_video_at]
	menu_player.stop()
	menu_player.stream = stream
	menu_player.modulate.a = 1.0
	menu_player.play()


func _advance_menu_video() -> void:
	if not title_layer.visible or _menu_video_queue.is_empty():
		return
	if _menu_video_at + 1 < _menu_video_queue.size():
		_play_menu_video_at(_menu_video_at + 1)
	elif _menu_video_at == _menu_loop_video_at:
		_play_menu_video_at(_menu_video_at)
	else:
		menu_player.stop()
		menu_art.modulate.a = 1.0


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
	player.active = false
	if not _menu_video_queue.is_empty():
		_play_menu_video_at(_menu_video_at)
	_options_panel.visible = false
	_title_menu_box.visible = true


func _open_options() -> void:
	_options_status.text = ""
	_volume_slider.value = float(_settings.get("audio_volume", 1.0))
	_update_volume_label(_volume_slider.value)
	_resolution_choice.select(0)
	var current_resolution := Vector2i(
		int(_settings.get("display_width", 1280)),
		int(_settings.get("display_height", 720))
	)
	for index in _resolution_choice.item_count:
		if _resolution_choice.get_item_metadata(index) == current_resolution:
			_resolution_choice.select(index)
			break
	_fullscreen_toggle.button_pressed = bool(_settings.get("fullscreen", false))
	_render_distance_slider.value = float(_settings.get("render_distance", 8000.0))
	_update_render_distance_label(_render_distance_slider.value)
	_title_menu_box.visible = false
	_options_panel.visible = true


func _close_options() -> void:
	_options_panel.visible = false
	_title_menu_box.visible = true


func _save_options() -> void:
	var resolution: Vector2i = _resolution_choice.get_item_metadata(_resolution_choice.selected)
	_settings["audio_volume"] = _volume_slider.value
	_settings["display_width"] = resolution.x
	_settings["display_height"] = resolution.y
	_settings["fullscreen"] = _fullscreen_toggle.button_pressed
	_settings["render_distance"] = _render_distance_slider.value
	_apply_saved_options()
	Loader.save_settings(_settings)
	_options_status.text = "Settings saved."


func _apply_saved_options() -> void:
	var volume := clampf(float(_settings.get("audio_volume", 1.0)), 0.0, 1.0)
	_render_distance = clampf(float(_settings.get("render_distance", 8000.0)), 500.0, 20000.0)
	if camera != null:
		camera.far = _render_distance
	if AudioServer.get_bus_count() > 0:
		AudioServer.set_bus_mute(0, volume <= 0.0)
		AudioServer.set_bus_volume_db(0, linear_to_db(maxf(volume, 0.0001)))
	if Engine.is_editor_hint() or DisplayServer.get_name() == "headless":
		return
	var resolution := Vector2i(
		int(_settings.get("display_width", 1280)),
		int(_settings.get("display_height", 720))
	)
	if bool(_settings.get("fullscreen", false)):
		DisplayServer.window_set_mode(DisplayServer.WINDOW_MODE_FULLSCREEN)
	else:
		DisplayServer.window_set_mode(DisplayServer.WINDOW_MODE_WINDOWED)
		DisplayServer.window_set_size(resolution)


func _update_volume_label(value: float) -> void:
	_volume_value.text = "%d%%" % roundi(value * 100.0)


func _update_render_distance_label(value: float) -> void:
	_render_distance_value.text = "%d m" % roundi(value)


func _play_credits() -> void:
	var credits_path := str(runtime.find_video_path("mw_credits.bik"))
	if credits_path.is_empty():
		title_status.text = "Credits video was not found in the installation."
		return
	title_status.text = "Preparing credits..."
	await get_tree().process_frame
	var credits_ogv := str(runtime.convert_bik_to_ogv(credits_path))
	if credits_ogv.is_empty():
		title_status.text = runtime.get_last_error()
		return
	runtime.stop_background_music()
	_play_videos(PackedStringArray([credits_ogv]), _finish_credits)


func _finish_credits() -> void:
	if not runtime.play_background_music("Music/Special/Morrowind Title.mp3"):
		title_status.text = runtime.get_last_error()
	_show_title_menu()


func _new_game() -> void:
	menu_player.stop()
	runtime.stop_background_music()
	title_layer.visible = false
	hud.text = "Preparing the intro..."
	hud.visible = true
	var sources: PackedStringArray = runtime.list_intro_videos()
	var prepared_videos := PackedStringArray()
	for source in sources:
		hud.text = "Preparing %s" % source.get_file()
		await get_tree().process_frame
		var ogv := str(runtime.convert_bik_to_ogv(source))
		if ogv.is_empty():
			continue
		prepared_videos.append(ogv)
	if prepared_videos.is_empty():
		_load_prison()
		return
	_play_videos(prepared_videos, _load_prison)


func _load_prison() -> void:
	title_layer.visible = false
	hud.visible = false
	await _show_loading_screen("Loading")
	runtime.unload_cells()
	runtime.unload_terrain()
	var cell: Node3D = runtime.load_cell_into("Imperial Prison Ship", $World/Cells)
	_hide_loading_screen()
	if cell == null:
		hud.visible = false
		title_layer.visible = true
		status_label.text = runtime.get_last_error()
		menu.visible = true
		return
	runtime.play_background_music("Music/Explore/mx_explore_1.mp3")
	_attach_cell_data(cell)
	_set_interior_mood(cell)
	var origin: Vector3 = cell.get_meta("kagrenac_center", Vector3.ZERO)
	_begin_walk(origin)


func _enter_door(body: Object) -> void:
	var cell_name := str(body.get_meta("kagrenac_dest_cell"))
	var pos: Vector3 = body.get_meta("kagrenac_dest_pos")
	var interior := bool(body.get_meta("kagrenac_dest_interior"))
	var gx := int(body.get_meta("kagrenac_dest_grid_x"))
	var gy := int(body.get_meta("kagrenac_dest_grid_y"))
	var source_cell := str(body.get_meta("kagrenac_source_cell", ""))
	if interior and cell_name.is_empty():
		hud.visible = true
		hud.text = "That door has no destination."
		if is_instance_valid(body):
			body.set_meta("kagrenac_door_busy", false)
		return
	_on_foot = false
	player.active = false
	hud.visible = false
	await _show_loading_screen("Loading")
	runtime.unload_cells()
	runtime.unload_terrain()
	if interior:
		var cell: Node3D = runtime.load_cell_into(cell_name, $World/Cells)
		_hide_loading_screen()
		if cell == null:
			_restore_walk_after_door_error(runtime.get_last_error())
			return
		_attach_cell_data(cell)
		_set_interior_mood(cell)
		_begin_walk(pos)
		_animate_destination_door_close(source_cell, pos)
		return
	var count: int = runtime.load_terrain_region(gx, gy, 1, terrain)
	_hide_loading_screen()
	if count <= 0:
		_restore_walk_after_door_error(runtime.get_last_error())
		return
	_sync_terrain_cell_data()
	_set_interior_mood(_active_terrain_cell(gx, gy))
	_begin_walk(pos)


func _restore_walk_after_door_error(message: String) -> void:
	_on_foot = true
	player.active = true
	hud.visible = true
	hud.text = message
	Input.mouse_mode = Input.MOUSE_MODE_CAPTURED


func _animate_destination_door_close(source_cell: String, spawn_position: Vector3) -> void:
	if source_cell.is_empty():
		return
	var nearest_door: Node3D
	var nearest_mesh: Node3D
	var nearest_distance := INF
	for candidate in get_tree().get_nodes_in_group("kagrenac_door"):
		if not is_instance_valid(candidate) or str(candidate.get_meta("kagrenac_dest_cell", "")).to_lower() != source_cell.to_lower():
			continue
		var candidate_mesh := candidate.get_meta("kagrenac_door_mesh") as Node3D
		if candidate_mesh == null:
			continue
		var distance: float = candidate.global_position.distance_squared_to(spawn_position)
		if distance < nearest_distance:
			nearest_distance = distance
			nearest_door = candidate
			nearest_mesh = candidate_mesh
	if nearest_door == null:
		return
	var direction := -1.0 if nearest_mesh.to_local(player.global_position).x < 0.0 else 1.0
	var closed_mesh_angle := nearest_mesh.rotation.y
	var closed_door_angle := nearest_door.rotation.y
	nearest_door.set_meta("kagrenac_door_busy", true)
	nearest_mesh.rotation.y += direction * PI * 0.5
	nearest_door.rotation.y += direction * PI * 0.5
	var tween := create_tween().set_trans(Tween.TRANS_SINE).set_ease(Tween.EASE_IN_OUT)
	tween.tween_property(nearest_mesh, "rotation:y", closed_mesh_angle, 0.35)
	tween.parallel().tween_property(nearest_door, "rotation:y", closed_door_angle, 0.35)
	tween.tween_callback(Callable(self, "_release_door").bind(nearest_door))


func _release_door(door: Node3D) -> void:
	if is_instance_valid(door):
		door.set_meta("kagrenac_door_busy", false)


func _animate_door_open(body: Object) -> void:
	if bool(body.get_meta("kagrenac_door_busy", false)):
		return
	body.set_meta("kagrenac_door_busy", true)
	var door := body as Node3D
	var door_mesh := body.get_meta("kagrenac_door_mesh") as Node3D
	if door == null or door_mesh == null:
		_enter_door(body)
		return
	var direction := -1.0 if door_mesh.to_local(player.global_position).x < 0.0 else 1.0
	var mesh_target := door_mesh.rotation.y + direction * PI * 0.5
	var body_target := door.rotation.y + direction * PI * 0.5
	var tween := create_tween().set_trans(Tween.TRANS_SINE).set_ease(Tween.EASE_IN_OUT)
	tween.tween_property(door_mesh, "rotation:y", mesh_target, 0.45)
	tween.parallel().tween_property(door, "rotation:y", body_target, 0.45)
	tween.tween_callback(Callable(self, "_enter_door").bind(body))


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
		_animate_door_open(collider)


func _color_from_tes3(raw: int, fallback: Color) -> Color:
	if raw < 0:
		return fallback
	return Color8((raw >> 16) & 255, (raw >> 8) & 255, raw & 255)


func _attach_cell_data(cell: Node3D):
	if cell == null:
		return null
	var data = CellData.new()
	data.editor_id = str(cell.get_meta("kagrenac_cell", ""))
	data.interior = bool(cell.get_meta("kagrenac_interior", true))
	data.flags = int(cell.get_meta("tes3_cell_flags", 0))
	data.grid = Vector2i(int(cell.get_meta("kagrenac_grid_x", 0)), int(cell.get_meta("kagrenac_grid_y", 0)))
	data.region_id = str(cell.get_meta("tes3_region", ""))
	data.illegal_to_sleep = bool(cell.get_meta("tes3_illegal_to_sleep", false))
	data.behave_like_exterior = bool(cell.get_meta("tes3_behave_like_exterior", false))
	data.reference_count = int(cell.get_meta("tes3_reference_count", 0))
	data.has_reference_count = bool(cell.get_meta("tes3_has_reference_count", false))
	data.nam9 = int(cell.get_meta("tes3_nam9", 0))
	data.map_color = int(cell.get_meta("tes3_map_color", 0))
	data.has_map_color = bool(cell.get_meta("tes3_has_map_color", false))
	data.has_water = bool(cell.get_meta("tes3_has_water", false))
	data.water_height = float(cell.get_meta("tes3_water_height", 0.0))
	data.has_water_height = bool(cell.get_meta("tes3_has_water_height", false))
	data.has_ambient = bool(cell.get_meta("tes3_has_ambient", false))
	data.ambient_color = _color_from_tes3(int(cell.get_meta("tes3_ambient_color", 0x404040)), Color(0.25, 0.25, 0.25))
	data.sunlight_color = _color_from_tes3(int(cell.get_meta("tes3_sunlight_color", 0xFFFFFF)), Color.WHITE)
	data.fog_color = _color_from_tes3(int(cell.get_meta("tes3_fog_color", 0x808080)), Color(0.5, 0.5, 0.5))
	data.fog_density = clampf(float(cell.get_meta("tes3_fog_density", 0.0)), 0.0, 1.0)
	data.weather_chances = cell.get_meta("tes3_weather_chances", PackedByteArray())
	data.region_sounds = cell.get_meta("tes3_region_sounds", PackedStringArray())
	data.weather_ids = cell.get_meta("tes3_weather_ids", PackedStringArray())
	data.region_name = str(cell.get_meta("tes3_region_name", ""))
	data.climate = Vector3(float(cell.get_meta("tes3_region_temperature", 0.0)),
		float(cell.get_meta("tes3_region_humidity", 0.0)),
		float(cell.get_meta("tes3_region_cloudiness", 0.0)))
	data.dialogue_ids = cell.get_meta("tes3_dialogue_ids", PackedStringArray())
	for child in cell.get_children():
		if child.has_meta("object_id"):
			var reference: Dictionary = child.get_meta("tes3_reference_data", {}).duplicate(true)
			reference.merge({
				"object_id": str(child.get_meta("object_id")),
				"position": child.position,
				"rotation": child.rotation,
				"scale": child.scale,
				"marker": bool(child.get_meta("kagrenac_marker", false)),
				"mesh": str(child.get_meta("modl", "")),
				"reference_index": int(child.get_meta("tes3_refr_index", 0)),
				"master_index": int(child.get_meta("tes3_master_index", 0)),
				"reference_flags": int(child.get_meta("tes3_ref_flags", 0)),
				"blocked": bool(child.get_meta("tes3_blocked", false)),
				"owner": str(child.get_meta("tes3_owner", "")),
				"owner_rank": int(child.get_meta("tes3_owner_rank", -1)),
				"script_id": str(child.get_meta("tes3_script_id", "")),
				"sound_id": str(child.get_meta("tes3_sound_id", "")),
				"destination_cell": str(child.get_meta("tes3_destination_cell", "")),
				"destination_position": child.get_meta("tes3_destination_position", Vector3.ZERO),
				"has_destination": bool(child.get_meta("tes3_has_destination", false)),
				"inventory_count": int(child.get_meta("tes3_inventory_count", 0)),
			}, true)
			data.placed_objects.append(reference)
	cell.set_meta("tes3_cell_data", data)
	return data


func _sync_terrain_cell_data() -> void:
	for tile in terrain.get_children():
		if tile is Node3D and tile.has_meta("tes3_cell_flags"):
			_attach_cell_data(tile)
			for child in tile.get_children():
				if child is Node3D and child.has_meta("kagrenac_cell"):
					_attach_cell_data(child)


func _active_terrain_cell(grid_x: int = -999999, grid_y: int = -999999) -> Node3D:
	for tile in terrain.get_children():
		if tile is Node3D and tile.has_meta("tes3_cell_data") and int(tile.get_meta("kagrenac_grid_x", -999999)) == grid_x and int(tile.get_meta("kagrenac_grid_y", -999999)) == grid_y:
			return tile
		if tile is Node3D:
			for child in tile.get_children():
				if child is Node3D and child.has_meta("tes3_cell_data") and int(child.get_meta("kagrenac_grid_x", -999999)) == grid_x and int(child.get_meta("kagrenac_grid_y", -999999)) == grid_y:
					return child
	for tile in terrain.get_children():
		if tile is Node3D and tile.has_meta("tes3_cell_data"):
			return tile
		if tile is Node3D:
			for child in tile.get_children():
				if child is Node3D and child.has_meta("tes3_cell_data"):
					return child
	return null


func _set_interior_mood(cell: Node3D) -> void:
	var env: Environment = $World/Environment.environment
	_in_interior = cell == null or bool(cell.get_meta("kagrenac_interior", true))
	var cell_data = cell.get_meta("tes3_cell_data") if cell != null and cell.has_meta("tes3_cell_data") else null
	env.fog_enabled = cell_data != null and cell_data.fog_density > 0.0
	if cell_data != null:
		env.fog_light_color = cell_data.fog_color
		env.fog_density = cell_data.fog_density * 0.02
	if _in_interior:
		env.background_mode = Environment.BG_COLOR
		env.background_color = Color(0.02, 0.018, 0.016)
		env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
		env.ambient_light_color = cell_data.ambient_color if cell_data != null else Color(0.42, 0.36, 0.3)
		env.ambient_light_energy = 0.75
		$World/Sun.visible = false
	else:
		env.background_mode = Environment.BG_SKY
		env.ambient_light_source = Environment.AMBIENT_SOURCE_SKY
		$World/Sun.visible = true
		if cell_data != null:
			env.ambient_light_color = cell_data.ambient_color
			env.ambient_light_energy = 0.8
			env.fog_enabled = cell_data.fog_density > 0.0
			env.fog_light_color = cell_data.fog_color
			env.fog_density = cell_data.fog_density * 0.02
		else:
			env.ambient_light_energy = 1.0
	_update_day_night(0.0, cell_data)


func _update_day_night(delta: float, cell_data = null) -> void:
	if _in_interior:
		return
	if delta > 0.0 and runtime != null:
		var time_scale: float = maxf(0.0, runtime.get_gmst_float("fTimeScale", game_time_scale))
		game_hour = fposmod(game_hour + delta * time_scale / 3600.0, 24.0)
	var daylight := clampf(sin((game_hour - 6.0) * TAU / 24.0), 0.0, 1.0)
	var sun: DirectionalLight3D = $World/Sun
	sun.rotation_degrees.x = -90.0 * sin((game_hour - 6.0) * TAU / 24.0)
	sun.light_energy = 0.035 + daylight * 1.25
	sun.light_color = cell_data.sunlight_color if cell_data != null else Color(1.0, 0.94, 0.82)
	var env: Environment = $World/Environment.environment
	env.ambient_light_energy = 0.12 + daylight * 0.82
	if cell_data != null:
		env.ambient_light_color = cell_data.ambient_color.lerp(cell_data.sunlight_color, daylight * 0.42)
	var sky := env.sky.sky_material as ProceduralSkyMaterial if env.sky != null else null
	if sky != null:
		sky.sky_top_color = Color(0.012, 0.018, 0.055).lerp(Color(0.24, 0.43, 0.78), daylight)
		sky.sky_horizon_color = Color(0.025, 0.025, 0.045).lerp(Color(0.78, 0.72, 0.62), daylight)


func _begin_walk(pos: Vector3) -> void:
	_on_foot = true
	_flying = false
	player.sneaking = false
	player.active = true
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
	Input.mouse_mode = Input.MOUSE_MODE_CAPTURED
	hud.text = "WASD move | mouse look | Shift run | Ctrl sneak | Space jump | E use | F3 debug markers"


func _build_player() -> void:
	player = PlayerController.new()
	player.name = "Player"
	player.configure(runtime, camera)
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
	menu_player.finished.connect(_advance_menu_video)
	_title_menu_box = VBoxContainer.new()
	var box := _title_menu_box
	box.name = "TitleMenu"
	box.set_anchors_preset(Control.PRESET_CENTER)
	box.offset_left = -160
	box.offset_top = -185
	box.offset_right = 160
	box.offset_bottom = 185
	box.alignment = BoxContainer.ALIGNMENT_CENTER
	box.add_theme_constant_override("separation", 14)
	var heading := Label.new()
	heading.text = "Morrowind"
	heading.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	var new_game := Button.new()
	new_game.name = "NewGame"
	new_game.text = "New Game"
	new_game.pressed.connect(_new_game)
	var load_game := Button.new()
	load_game.name = "Load"
	load_game.text = "Load"
	load_game.pressed.connect(func() -> void: title_status.text = "Load Game is not implemented yet.")
	var options := Button.new()
	options.name = "Options"
	options.text = "Options"
	options.pressed.connect(_open_options)
	var credits := Button.new()
	credits.name = "Credits"
	credits.text = "Credits"
	credits.pressed.connect(_play_credits)
	var back := Button.new()
	back.name = "Return"
	back.text = "Return"
	back.pressed.connect(func() -> void:
		menu_player.stop()
		title_layer.visible = false
		menu.visible = true
	)
	box.add_child(heading)
	box.add_child(new_game)
	box.add_child(load_game)
	box.add_child(options)
	box.add_child(credits)
	box.add_child(back)
	title_status = Label.new()
	title_status.name = "TitleStatus"
	title_status.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	title_status.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	box.add_child(title_status)
	_options_panel = VBoxContainer.new()
	_options_panel.name = "OptionsPanel"
	_options_panel.set_anchors_preset(Control.PRESET_CENTER)
	_options_panel.offset_left = -250
	_options_panel.offset_top = -190
	_options_panel.offset_right = 250
	_options_panel.offset_bottom = 190
	_options_panel.add_theme_constant_override("separation", 10)
	_options_panel.visible = false
	var options_heading := Label.new()
	options_heading.text = "Options"
	options_heading.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_options_panel.add_child(options_heading)
	var volume_row := HBoxContainer.new()
	var volume_label := Label.new()
	volume_label.text = "Master volume"
	volume_label.custom_minimum_size.x = 150
	_volume_slider = HSlider.new()
	_volume_slider.min_value = 0.0
	_volume_slider.max_value = 1.0
	_volume_slider.step = 0.01
	_volume_slider.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_volume_slider.value_changed.connect(_update_volume_label)
	_volume_value = Label.new()
	_volume_value.custom_minimum_size.x = 48
	volume_row.add_child(volume_label)
	volume_row.add_child(_volume_slider)
	volume_row.add_child(_volume_value)
	_options_panel.add_child(volume_row)
	var resolution_row := HBoxContainer.new()
	var resolution_label := Label.new()
	resolution_label.text = "Resolution"
	resolution_label.custom_minimum_size.x = 150
	_resolution_choice = OptionButton.new()
	_resolution_choice.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	for resolution in [Vector2i(1280, 720), Vector2i(1600, 900), Vector2i(1920, 1080), Vector2i(2560, 1440)]:
		_resolution_choice.add_item("%d × %d" % [resolution.x, resolution.y])
		_resolution_choice.set_item_metadata(_resolution_choice.item_count - 1, resolution)
	resolution_row.add_child(resolution_label)
	resolution_row.add_child(_resolution_choice)
	_options_panel.add_child(resolution_row)
	_fullscreen_toggle = CheckButton.new()
	_fullscreen_toggle.text = "Fullscreen"
	_options_panel.add_child(_fullscreen_toggle)
	var render_row := HBoxContainer.new()
	var render_label := Label.new()
	render_label.text = "Render distance"
	render_label.custom_minimum_size.x = 150
	_render_distance_slider = HSlider.new()
	_render_distance_slider.min_value = 500.0
	_render_distance_slider.max_value = 20000.0
	_render_distance_slider.step = 250.0
	_render_distance_slider.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_render_distance_slider.value_changed.connect(_update_render_distance_label)
	_render_distance_value = Label.new()
	_render_distance_value.custom_minimum_size.x = 72
	render_row.add_child(render_label)
	render_row.add_child(_render_distance_slider)
	render_row.add_child(_render_distance_value)
	_options_panel.add_child(render_row)
	_options_status = Label.new()
	_options_status.name = "OptionsStatus"
	_options_status.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_options_panel.add_child(_options_status)
	var options_actions := HBoxContainer.new()
	var save_options := Button.new()
	save_options.text = "Save"
	save_options.pressed.connect(_save_options)
	var back_to_menu := Button.new()
	back_to_menu.text = "Back"
	back_to_menu.pressed.connect(_close_options)
	options_actions.add_child(save_options)
	options_actions.add_child(back_to_menu)
	_options_panel.add_child(options_actions)
	title_layer.add_child(backdrop)
	title_layer.add_child(menu_art)
	title_layer.add_child(menu_player)
	title_layer.add_child(box)
	title_layer.add_child(_options_panel)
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
	var count: int = runtime.load_terrain_region(gx, gy, span, terrain)
	if count <= 0:
		status_label.text = runtime.get_last_error()
		return
	_sync_terrain_cell_data()
	Loader.frame_camera(camera, terrain)
	camera.far = _render_distance
	_on_foot = false
	player.active = false
	_flying = false
	if camera.get_parent() != $World:
		var kept := camera.global_transform
		camera.reparent($World)
		camera.global_transform = kept
	_set_interior_mood(_active_terrain_cell(gx, gy))
	_sync_look_from_camera()
	menu.visible = true
	hud.visible = false
	status_label.text = "Terrain tiles: %d. Morrowind CELL/LAND data streamed. F3 toggles marker meshes. %s" % [count, runtime.get_status()]


func _sync_look_from_camera() -> void:
	_yaw = camera.global_rotation.y
	_pitch = camera.global_rotation.x


func _unhandled_input(event: InputEvent) -> void:
	if event is InputEventKey and event.pressed and not event.echo and event.keycode == KEY_F3:
		debug_mode = not debug_mode
		if runtime != null:
			runtime.set_debug_mode(debug_mode)
		get_viewport().set_input_as_handled()
		return
	if _playing_video and event.is_pressed():
		var skip := false
		if event is InputEventMouseButton or event is InputEventKey or event is InputEventJoypadButton:
			skip = true
		if skip:
			_skip_video()
			get_viewport().set_input_as_handled()
		return
	if _on_foot and event is InputEventKey and event.pressed and event.keycode in [KEY_E, KEY_F] and not event.echo:
		_try_use()
		get_viewport().set_input_as_handled()
		return
	if _on_foot and event is InputEventKey and event.pressed and not event.echo and event.keycode == KEY_CTRL:
		player.sneaking = not player.sneaking
		get_viewport().set_input_as_handled()
		return
	if _on_foot and event is InputEventKey and event.pressed and event.keycode == KEY_ESCAPE:
		Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
		get_viewport().set_input_as_handled()
		return
	if _on_foot and event is InputEventMouseButton and event.pressed and Input.mouse_mode != Input.MOUSE_MODE_CAPTURED:
		Input.mouse_mode = Input.MOUSE_MODE_CAPTURED
		get_viewport().set_input_as_handled()
		return
	if not _on_foot and event is InputEventMouseButton and event.button_index == MOUSE_BUTTON_RIGHT:
		_flying = event.pressed
		Input.mouse_mode = Input.MOUSE_MODE_CAPTURED if event.pressed else Input.MOUSE_MODE_VISIBLE
		get_viewport().set_input_as_handled()
	elif event is InputEventMouseButton and event.pressed and _flying:
		if event.button_index == MOUSE_BUTTON_WHEEL_UP:
			_fly_speed = minf(_fly_speed * 1.15, 500.0)
		elif event.button_index == MOUSE_BUTTON_WHEEL_DOWN:
			_fly_speed = maxf(_fly_speed / 1.15, 4.0)
	elif event is InputEventMouseMotion and (_flying or (_on_foot and Input.mouse_mode == Input.MOUSE_MODE_CAPTURED)):
		_yaw -= event.relative.x * 0.0025
		_pitch = clampf(_pitch - event.relative.y * 0.0025, -1.45, 1.45)
		if _on_foot:
			player.rotation = Vector3(0, _yaw, 0)
			camera.rotation = Vector3(_pitch, 0, 0)
		else:
			camera.global_rotation = Vector3(_pitch, _yaw, 0.0)
	elif event is InputEventKey and event.pressed and event.keycode == KEY_ESCAPE and _flying:
		_flying = false
		Input.mouse_mode = Input.MOUSE_MODE_VISIBLE


func _process(delta: float) -> void:
	if not _in_interior and _on_foot:
		var grid_x := floori(player.global_position.x / TES3_CELL_SIZE_METERS)
		var grid_y := floori(-player.global_position.z / TES3_CELL_SIZE_METERS)
		var active_cell := _active_terrain_cell(grid_x, grid_y)
		var cell_data = active_cell.get_meta("tes3_cell_data") if active_cell != null and active_cell.has_meta("tes3_cell_data") else null
		_update_day_night(delta, cell_data)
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
