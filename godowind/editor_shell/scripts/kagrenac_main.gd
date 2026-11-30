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
	$Menu/Panel/Margin/VBox/ActionRow/ShowTerrain.pressed.connect(_show_terrain)
	$Menu/Panel/Margin/VBox/ActionRow/Exit.pressed.connect(_exit_game)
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
	status_label.text = "Pick an install, then show terrain. Hold right mouse to look. WASD moves, Q/E down/up, Shift is faster."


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
	_sync_look_from_camera()
	menu.visible = true
	status_label.text = "Terrain tiles: %d. Hold right mouse to look. WASD moves, Q/E down/up, Shift is faster. %s" % [count, runtime.get_status()]


func _sync_look_from_camera() -> void:
	_yaw = camera.global_rotation.y
	_pitch = camera.global_rotation.x


func _unhandled_input(event: InputEvent) -> void:
	if event is InputEventMouseButton and event.button_index == MOUSE_BUTTON_RIGHT:
		_flying = event.pressed
		Input.mouse_mode = Input.MOUSE_MODE_CAPTURED if event.pressed else Input.MOUSE_MODE_VISIBLE
		get_viewport().set_input_as_handled()
	elif event is InputEventMouseButton and event.pressed and _flying:
		if event.button_index == MOUSE_BUTTON_WHEEL_UP:
			_fly_speed = minf(_fly_speed * 1.15, 500.0)
		elif event.button_index == MOUSE_BUTTON_WHEEL_DOWN:
			_fly_speed = maxf(_fly_speed / 1.15, 4.0)
	elif event is InputEventMouseMotion and _flying:
		_yaw -= event.relative.x * 0.003
		_pitch = clampf(_pitch - event.relative.y * 0.003, -1.45, 1.45)
		camera.global_rotation = Vector3(_pitch, _yaw, 0.0)
	elif event is InputEventKey and event.pressed and event.keycode == KEY_ESCAPE and _flying:
		_flying = false
		Input.mouse_mode = Input.MOUSE_MODE_VISIBLE


func _process(delta: float) -> void:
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
