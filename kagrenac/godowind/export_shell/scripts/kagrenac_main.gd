extends Node3D

const GAME_IDS := ["tes3", "tes4", "fo3", "fnv"]

signal activator_used(object_id: String, script_id: String)
signal actor_interacted(actor: Dictionary)

const LoadingScreen = preload("res://scripts/loading_screen.gd")
const InspectionHud = preload("res://scripts/inspection_hud.gd")
const HudScene = preload("res://scenes/hud.tscn")
const WorldMapScene = preload("res://scenes/world_map.tscn")
const GameplayScreens = preload("res://scripts/gameplay_screens.gd")
const BookReaderScene = preload("res://scenes/book_reader.tscn")
const JournalWindowScene = preload("res://scenes/journal_window.tscn")
const HUD_ICON_ATLAS: Texture2D = preload("res://icons/hud_icons.png")
const Launcher = preload("res://scripts/launcher.gd")
const TitleMenu = preload("res://scripts/title_menu.gd")
const OptionsMenu = preload("res://scripts/options_menu.gd")
const PauseMenu = preload("res://scripts/pause_menu.gd")
const SPLASH_TEXTURE = preload("res://splash.png")
const Loader = preload("res://addons/godowind/terrain_loader.gd")
const RuntimeBaker = preload("res://addons/godowind/runtime_baker.gd")
const CellManager = preload("res://addons/godowind/tes3/cell_manager.gd")
const PlayerController = preload("res://addons/godowind/tes3/player.gd")
const CharacterCreation = preload("res://addons/godowind/tes3/character_creation.gd")
const CharacterCreationSystem = preload("res://scenes/chargen_system.tscn")
const ActorGrounding = preload("res://addons/godowind/tes3/actor_grounding.gd")
const TouchControls = preload("res://addons/godowind/tes3/touch_controls.gd")
const TouchHudScene = preload("res://scenes/touch_hud.tscn")
const MorrowindIniResource = preload("res://addons/godowind/tes3/morrowind_ini.gd")
const WeatherIniResource = preload("res://addons/godowind/tes3/weather_ini.gd")
const DoorActivator = preload("res://addons/godowind/tes3/door_activator.gd")
const WorldClock = preload("res://scripts/world_clock.gd")
const WeatherRules = preload("res://scripts/weather_rules.gd")
const RegionalAudio = preload("res://scripts/regional_audio.gd")
const VisualEffects = preload("res://scripts/visual_effects.gd")
const SkyController = preload("res://scripts/sky_controller.gd")
const NifSchemaLoader = preload("res://scripts/nif_schema_loader.gd")
const FIRE_SHADER: Shader = preload("res://shaders/fire.gdshader")
const WATER_SHADER: Shader = preload("res://shaders/water_low_cost.gdshader")
const TES3_CELL_SIZE_METERS: float = 8192.0 / 69.99
const TES3_WORLD_UNITS_PER_METER := 69.99

@export_dir var install_path: String = "${DATA_FILES_PATH}"
@export var game_id: String = "tes3"
@export var center_x: int = -2
@export var center_y: int = -9
@export var radius: int = 1
@export var debug_mode: bool = false
@export_range(0.0, 24.0) var game_hour: float = 8.0
@export_range(1, 30) var game_day: int = 16
@export_range(1, 12) var game_month: int = 8
@export_range(1, 9999) var game_year: int = 427
@export_range(0.0, 240.0) var game_time_scale: float = 30.0

var launcher_menu: Node

@onready var terrain: Node3D = $World/Terrain
@onready var camera: Camera3D = $World/Camera3D
@onready var menu: Launcher = launcher_menu as Launcher
@onready var status_label: Label = menu.status_label
@onready var install_path_edit: LineEdit = menu.install_path_edit
@onready var game_choice: OptionButton = menu.game_choice
@onready var weather_effects: Node3D = $World/WeatherEffects
@onready var _tes4_world_session: Node = $TES4WorldSession
@onready var _tes3_script_runtime: Node = $TES3ScriptRuntime
@onready var _tes3_faction_runtime: Node = $TES3FactionRuntime
@onready var _tes3_actor_ai: Node = $TES3ActorAIRuntime
@onready var _mwscript_dialog: AcceptDialog = $MWScriptDialog
@onready var _dialogue_controller: Node = $TES3DialogueController

var runtime: Node3D
var morrowind_ini
var morrowind_weather_ini
var _game_ini_snapshot: Dictionary = {}
var _settings := {}
var _launcher_music_key := ""
var _launcher_art_key := ""
var _launcher_bsa_key := ""
var _yaw := 0.0
var _pitch := -0.3
var _fly_speed := 20.0
var _flying := false
var _free_camera_enabled := false
var _third_person_view := false
var _player_character_model: Node3D
var _touch_move := Vector2.ZERO
var _touch_free_vertical := 0.0
var _hud_enabled := true
var _on_foot := false
var _playing_video := false
var _video_queue: PackedStringArray = PackedStringArray()
var _video_at := 0
var _menu_video_queue: PackedStringArray = PackedStringArray()
var _menu_video_at := 0
var _menu_loop_video_at := -1
var player
var _character_creation
var video_layer: CanvasLayer
var video_player: VideoStreamPlayer
var video_art: TextureRect
var title_layer: CanvasLayer
var menu_art: TextureRect
var menu_player: VideoStreamPlayer
var menu_video_art: TextureRect
var _native_bik_audio_player: AudioStreamPlayer
var _native_bik_audio_stream: AudioStreamGenerator
var _native_bik_audio_playback: AudioStreamGeneratorPlayback
var _native_bik_target: TextureRect
var _native_bik_texture: ImageTexture
var _native_bik_pending_video: Dictionary = {}
var _native_bik_pending_audio: Dictionary = {}
var _native_bik_path := ""
var _native_bik_clock := 0.0
var _native_bik_menu := false
var title_status: Label
var hud: Label
var _inspection_hud: InspectionHud
var debug_hud: Label
var _hud_cell_key := ""
var _video_done := Callable()
var loading := LoadingScreen.new()
var _in_interior := true
var _interior_cell := ""
var _exterior_lighting := false
var _streamed_grid := Vector2i(2147483647, 2147483647)
var _streaming_grid := false
var _light_effect_clock := 0.0
var _debug_hud_clock := 0.0
var _world_clock = WorldClock.new()
var _weather_rng := RandomNumberGenerator.new()
var _active_weather := 0
var _active_tes4_weather_id := 0
var _active_tes4_weather: Dictionary = {}
var _active_tes4_climate: Dictionary = {}
var _weather_region := ""
var _weather_day := -1
var _clock_hud: Label
var _date_hud: Label
var _weather_icon: TextureRect
var _phase_icon: TextureRect
var _weather_label: Label
var _phase_label: Label
var _cell_hud_panel: PanelContainer
var _clock_hud_panel: PanelContainer
var _hud_root: GodowindHUD
var _world_map: GodowindWorldMap
var _gameplay_screens: CanvasLayer
var _journal_window: GodowindJournalWindow
var _gameplay_screen_from_pause := false
var _minimap: GodowindMiniMap
var _minimap_clock := 0.0
var _hud_icon_atlas: Texture2D = HUD_ICON_ATLAS
var _last_hud_weather := -99
var _last_hud_phase := -1
var _debug_unlocked := {}
var _door_states := {}
var _render_distance := 8000.0
var _shader_debug_index := -1
var _title_menu: TitleMenu
var _options_menu: OptionsMenu
var _options_layer: CanvasLayer
var _visual_effects: CanvasLayer
var _sky_controller: Node
var _regional_audio: Node
var _water_material: ShaderMaterial
var _enhanced_shaders_enabled := false
var _water_state_timer := 0.0
var _terrain_effects_enabled := false
var _ground_coverage_enabled := false
var _opened_inventory: Array = []
var _opened_inventory_owner := ""
var _opened_inventory_key := ""
var _opened_inventory_owned_by_other := false
var _pause_menu: PauseMenu
var _nif_schema_loader: NifSchemaLoader
var _touch_controls: TouchControls
var _touch_hud: GodowindTouchHUD
var _options_from_pause := false
var _paused_was_on_foot := false
var _android_storage_granted := false
var _greeted_actor_ids: Dictionary = {}
var _actor_greeting_scan_remaining := 0.0


func set_launcher_menu(value: Node) -> void:
	launcher_menu = value


func _ready() -> void:
	_mwscript_dialog.theme = preload("res://themes/launcher_theme.tres")
	_mwscript_dialog.min_size = Vector2i(440, 220)
	_mwscript_dialog.title = "Morrowind"
	_nif_schema_loader = NifSchemaLoader.new()
	_nif_schema_loader.name = "NifSchemaLoader"
	add_child(_nif_schema_loader)
	_regional_audio = RegionalAudio.new()
	_regional_audio.name = "TES3RegionalAudio"
	add_child(_regional_audio)
	process_mode = Node.PROCESS_MODE_ALWAYS
	$World.process_mode = Node.PROCESS_MODE_PAUSABLE
	# Launcher Tools keep video conversion progress and preview playback live
	# while the world is paused behind the launcher.
	menu.process_mode = Node.PROCESS_MODE_ALWAYS
	_world_clock.hour = clampf(game_hour, 0.0, 23.999)
	_world_clock.day = clampi(game_day, 1, 30)
	_world_clock.month = clampi(game_month, 1, 12)
	_world_clock.year = maxi(game_year, 1)
	_weather_rng.randomize()
	get_tree().debug_collisions_hint = false
	if install_path.begins_with("${"):
		install_path = ""
	# Wire the launcher before probing the optional extension. The launcher must
	# remain usable for selecting a game and folders even when the runtime fails
	# to load, so users can still correct their setup from the UI.
	game_choice.item_selected.connect(_on_game_selected)
	_tes4_world_session.cell_loaded.connect(_on_tes4_cell_loaded)
	_tes4_world_session.loading_failed.connect(_on_tes4_cell_load_failed)
	_tes4_world_session.loading_progress.connect(_on_tes4_cell_loading_progress)
	_tes4_world_session.terrain_progress.connect(_on_terrain_region_progress)
	_tes3_script_runtime.message_box_requested.connect(_on_mwscript_message_box_requested)
	_tes3_script_runtime.actor_ai_action_requested.connect(_on_tes3_actor_ai_action_requested)
	_tes3_script_runtime.set_actor_ai_runtime(_tes3_actor_ai)
	_tes3_script_runtime.set_faction_runtime(_tes3_faction_runtime)
	_tes3_script_runtime.quest_journal_update_requested.connect(_on_quest_journal_update_requested)
	_tes3_script_runtime.magic_menu_enabled_changed.connect(_on_mwscript_magic_menu_changed)
	_tes3_script_runtime.script_error.connect(_on_mwscript_error)
	actor_interacted.connect(_on_actor_interacted)
	menu.browse_button.pressed.connect(_paste_install_path)
	menu.apply_path_button.pressed.connect(_apply_current_install_path)
	menu.grant_file_access_button.pressed.connect(_request_android_storage_access)
	menu.install_path_edit.text_submitted.connect(_on_install_path_submitted)
	menu.install_path_edit.focus_exited.connect(_on_install_path_focus_exited)
	menu.scan_button.pressed.connect(_rescan_plugins)
	menu.start_button.pressed.connect(_start_game)
	menu.options_button.pressed.connect(_open_options)
	menu.exit_button.pressed.connect(_exit_game)
	menu.save_path_changed.connect(_on_save_path_changed)
	menu.save_selected.connect(_on_save_selected)
	menu.save_load_requested.connect(_load_save_file)
	if OS.get_name() == "Android":
		_android_storage_granted = Loader.has_shared_storage_access()
		menu.grant_file_access_button.visible = not _android_storage_granted
		if not _android_storage_granted:
			status_label.text = "Requesting Android access to shared storage and SD-card game folders..."
			OS.request_permissions()
		get_window().focus_entered.connect(_refresh_android_storage_access)
	var configured_path := install_path
	_settings = Loader.load_settings()
	game_id = str(_settings.get("game_id", game_id))
	_select_game(game_id)
	_restore_install_path(configured_path)
	menu.refresh_debug_menu()
	menu.configure_save_browser(str(_settings.get("save_path", "")),
		str(_settings.get("selected_save", "")))
	_build_options()
	_build_visual_effects()
	_apply_saved_options()
	if not ClassDB.can_instantiate("GodowindRuntime"):
		status_label.text = "Godowind runtime extension is unavailable. Game and folder selection are ready; reload the project after installing the extension to scan plugins and start the game."
		menu.start_button.disabled = true
		menu.scan_button.disabled = true
		return
	runtime = ClassDB.instantiate("GodowindRuntime") as Node3D
	if runtime == null:
		status_label.text = "Godowind runtime could not be created. Check the editor output and extension compatibility."
		menu.start_button.disabled = true
		menu.scan_button.disabled = true
		return
	runtime.name = "GodowindRuntime"
	runtime.process_mode = Node.PROCESS_MODE_PAUSABLE
	add_child(runtime)
	if runtime.has_signal("tes3_area_triggered"):
		runtime.connect("tes3_area_triggered", _on_tes3_area_triggered)
	if OS.get_name() == "Android" and not runtime.configure_nif_schema_path(_nif_schema_loader.schema_path()):
		push_error("Godowind could not configure the Sunder NIF schema path: %s" % runtime.get_last_error())
	menu.set_runtime(runtime)
	if runtime.has_signal("load_progress"):
		runtime.load_progress.connect(_on_runtime_load_progress)
	runtime.set_debug_mode(debug_mode)
	_build_player()
	_build_video()
	_build_title()
	_build_pause_menu()
	_sky_controller = SkyController.new()
	_sky_controller.name = "SkyController"
	add_child(_sky_controller)
	_sky_controller.attach($World/Environment, game_id, runtime)
	_build_touch_controls()
	_build_hud()
	# The launcher is the active root UI when this controller is created from
	# it. Keep gameplay-only overlays out of that screen.
	if menu.visible:
		_hud_root.hide()
		_touch_controls.hide()
		_touch_hud.hide()
	add_child(loading)
	loading.process_mode = Node.PROCESS_MODE_PAUSABLE
	center_x = int(_settings.get("grid_x", center_x))
	center_y = int(_settings.get("grid_y", center_y))
	radius = clampi(int(_settings.get("radius", radius)), 0, 8)
	menu.configure_save_browser(str(_settings.get("save_path", "")),
		str(_settings.get("selected_save", "")))
	_apply_saved_options()
	menu.start_button.disabled = false
	menu.scan_button.disabled = false
	_refresh_plugins()
	_sync_look_from_camera()


func _select_game(id: String) -> void:
	game_id = Loader.normalize_game_id(id)
	if _sky_controller != null:
		_sky_controller.set_game(game_id)
	for i in mini(game_choice.item_count, GAME_IDS.size()):
		if GAME_IDS[i] == game_id:
			game_choice.select(i)
			return


func _capture() -> void:
	var key := Loader.install_key(game_id)
	_settings[key] = install_path
	_settings["game_id"] = game_id
	_settings["grid_x"] = center_x
	_settings["grid_y"] = center_y
	radius = clampi(radius, 0, 8)
	_settings["radius"] = radius
	if is_instance_valid(runtime):
		_settings["plugins"] = _selected_plugins()
	_settings["save_path"] = menu.save_path()
	_settings["selected_save"] = menu.selected_save_path()
	Loader.save_settings(_settings)


func _on_save_path_changed(_path: String) -> void:
	_capture()


func _on_save_selected(_path: String) -> void:
	_capture()


func _load_save_file(path: String) -> void:
	if not is_instance_valid(runtime) or game_id != "tes3":
		menu.status_label.text = "Loading vanilla Morrowind saves requires the TES3 runtime."
		return
	_capture()
	var save: Dictionary = runtime.call("inspect_save", path)
	var is_godowind_save := str(save.get("format", "")) == "Godowind save"
	var portable_state: Dictionary = {}
	if is_godowind_save:
		save = runtime.call("read_godowind_save", path)
		if not bool(save.get("readable", false)):
			menu.status_label.text = str(save.get("error", "Could not read Godowind save."))
			return
		var parsed_state: Variant = JSON.parse_string(str(save.get("runtime_state_json", "{}")))
		if parsed_state is Dictionary:
			portable_state = parsed_state
		elif not str(save.get("runtime_state_json", "{}")).is_empty():
			menu.status_label.text = "Godowind save contains invalid runtime state."
			return
	if not bool(save.get("readable", false)) or not bool(save.get("has_player_transform", false)):
		menu.status_label.text = str(save.get("error", "Save file has no readable player location."))
		return
	var save_plugins: PackedStringArray = save.get("required_plugins", PackedStringArray())
	var missing_save_plugins: PackedStringArray = menu.select_save_plugins(save_plugins)
	var save_load_order := PackedStringArray()
	for requested_plugin in save_plugins:
		var plugin_name := str(requested_plugin).get_file()
		var missing := false
		for missing_name in missing_save_plugins:
			if plugin_name.nocasecmp_to(str(missing_name)) == 0:
				missing = true
				break
		if not missing and not _contains_plugin_case_insensitive(save_load_order, plugin_name):
			save_load_order.append(plugin_name)
	if save_load_order.is_empty():
		menu.status_label.text = "The save does not list any installed plugins to load."
		return
	_capture()
	if not _nif_schema_loader.is_ready():
		menu.status_label.text = "Preparing the NIF asset schema..."
		var schema_result: Dictionary = await _nif_schema_loader.wait_until_ready()
		if not bool(schema_result.get("ok", false)):
			menu.status_label.text = str(schema_result.get("message", "NIF schema is unavailable."))
			return
	menu.status_label.text = "Loading saved world and player..."
	await loading.present(runtime, "Loading %s" % str(save.get("current_cell", "saved location")))
	runtime.set_game_id("tes3")
	runtime.set_data_files(install_path_edit.text.strip_edges())
	if not await _load_selected_game(save_load_order):
		loading.hide()
		menu.status_label.text = runtime.get_last_error()
		return
	_tes3_script_runtime.reset_world()
	var save_overlay_loaded := false
	if str(save.get("format", "")) == "Morrowind ESS":
		save_overlay_loaded = runtime.append_save_overlay(path)
	elif is_godowind_save:
		_door_states = save.get("door_open_states", {}).duplicate(true)
		var script_state: Variant = portable_state.get("script_state", {})
		if script_state is Dictionary and not script_state.is_empty() \
				and not _tes3_script_runtime.restore_state(script_state):
			loading.hide()
			menu.status_label.text = "Godowind save has unsupported script-state data."
			return
	runtime.unload_cells()
	runtime.unload_terrain()
	var cell: Node3D
	if bool(save.get("is_interior", false)):
		cell = runtime.load_cell_into(str(save.get("current_cell", "")), $World/Cells)
		if cell == null:
			loading.hide()
			menu.status_label.text = runtime.get_last_error()
			return
		_interior_cell = str(save.get("current_cell", ""))
		_in_interior = true
		_attach_cell_data(cell)
		_set_interior_mood(cell)
	else:
		var gx := int(save.get("grid_x", center_x))
		var gy := int(save.get("grid_y", center_y))
		if await _load_exterior_region(gx, gy) <= 0:
			loading.hide()
			menu.status_label.text = runtime.get_last_error()
			return
		_in_interior = false
		_streamed_grid = Vector2i(gx, gy)
		_sync_terrain_cell_data()
		cell = _active_terrain_cell(gx, gy)
		_apply_terrain_shaders()
		_set_interior_mood(cell)
		_in_interior = false
	var godot_position: Vector3
	var godot_yaw: float
	if is_godowind_save:
		godot_position = save.get("player_position", Vector3.ZERO)
		godot_yaw = float(save.get("player_yaw", 0.0))
	else:
		var saved_position: Vector3 = save.get("position", Vector3.ZERO)
		var saved_rotation: Vector3 = save.get("rotation", Vector3.ZERO)
		godot_position = Vector3(saved_position.x, saved_position.z, -saved_position.y) / 69.99
		godot_yaw = -saved_rotation.z
	game_hour = clampf(float(save.get("game_hour", game_hour)), 0.0, 23.999)
	game_day = clampi(int(save.get("day", game_day)), 1, 30)
	game_month = clampi(int(save.get("month", game_month)), 1, 12)
	game_year = maxi(int(save.get("year", game_year)), 1)
	_world_clock.hour = game_hour
	_world_clock.day = game_day
	_world_clock.month = game_month
	_world_clock.year = game_year
	if is_godowind_save:
		_world_clock.elapsed_days = int(int(save.get("elapsed_game_seconds", 0)) / 86400)
	if is_godowind_save:
		var player_state: Variant = portable_state.get("player_state", {})
		if player_state is Dictionary:
			player.restore_portable_state(player_state)
	else:
		player.apply_save_state(save)
	loading.hide()
	if _sky_controller != null:
		_sky_controller.load_game_sky_assets()
	_begin_walk(godot_position, godot_yaw, 0.0, 0.0)
	if is_godowind_save:
		_active_weather = clampi(int(save.get("weather_id", 0)), 0, 9)
		var restored_cell := _current_cell_node()
		_weather_region = str(restored_cell.get_meta("tes3_region_name", "")) \
			if restored_cell != null else ""
		_weather_day = _world_clock.elapsed_days
		weather_effects.call("set_weather", _active_weather, true, player)
	var load_note := "Loaded %s at %s." % [str(save.get("character_name", "Player")), str(save.get("current_cell", "saved location"))]
	if not missing_save_plugins.is_empty():
		load_note += " Missing plugins ignored: %s." % ", ".join(missing_save_plugins)
	if str(save.get("format", "")) == "Morrowind ESS" and not save_overlay_loaded:
		load_note += " Save-state records were not appended: %s" % runtime.get_last_error()
	menu.status_label.text = load_note


func _on_game_selected(index: int) -> void:
	_capture()
	if index < 0 or index >= GAME_IDS.size():
		return
	game_id = GAME_IDS[index]
	_settings["game_id"] = game_id
	_restore_install_path()
	menu.refresh_debug_menu()
	if str(_settings.get("save_path", "")).is_empty():
		menu.refresh_default_save_directory(true)
	_refresh_plugins()
	if game_id != "tes3":
		status_label.text = "%s selected. Starting-cell loading is experimental; streamed world gameplay is currently Morrowind-only." % _game_master_name()


func _game_master_name() -> String:
	return {"tes4": "Oblivion", "fo3": "Fallout3", "fnv": "FalloutNV"}.get(game_id, "Morrowind")


func _restore_install_path(configured_path: String = "") -> void:
	install_path = Loader.install_path_for(_settings)
	install_path = Loader.data_files_path(install_path)
	if not install_path.is_empty() and Loader.has_shared_storage_access():
		if not Loader.is_valid_master_file(install_path.path_join(_game_master_name() + ".esm"), game_id):
			install_path = ""
	if install_path.is_empty():
		install_path = Loader.find_install_path(game_id, configured_path)
		if not install_path.is_empty():
			_settings[Loader.install_key(game_id)] = install_path
			Loader.save_settings(_settings)
	install_path_edit.text = _master_file_path() if not install_path.is_empty() else ""


func _refresh_android_storage_access() -> void:
	var granted := Loader.has_shared_storage_access()
	_android_storage_granted = granted
	menu.grant_file_access_button.visible = not granted
	if not menu.visible:
		return
	if granted:
		if install_path_edit.text.strip_edges().is_empty():
			_restore_install_path()
		menu.refresh_default_save_directory()
	else:
		status_label.text = "Allow Godowind All files access in Android Settings before browsing or loading game files."
	_refresh_plugins()
func _master_file_path() -> String:
	return install_path.path_join(_game_master_name() + ".esm") if not install_path.is_empty() else ""


func _paste_install_path() -> void:
	var clipboard := DisplayServer.clipboard_get().strip_edges()
	if clipboard.is_empty():
		status_label.text = "Paste the full path to the game's .esm into the path field, then press Apply Path."
		return
	install_path_edit.text = clipboard
	_on_esm_file_selected(clipboard)


func _request_android_storage_access() -> void:
	if OS.get_name() != "Android":
		return
	OS.request_permissions()
	status_label.text = "Allow Godowind shared-storage access when Android prompts, then return to browse the SD card."


func _on_esm_file_selected(path: String) -> void:
	path = path.strip_edges().trim_prefix("\"").trim_suffix("\"")
	if path.is_empty():
		return
	if path.begins_with("content://"):
		status_label.text = "Use a filesystem path to the .esm file. Android document URIs cannot be read by the game runtime."
		return
	if DirAccess.dir_exists_absolute(path):
		path = path.path_join(_game_master_name() + ".esm")
	var detected_game := Loader.identify_master_game(path)
	if detected_game.is_empty():
		status_label.text = "That file is not a readable Morrowind, Oblivion, Fallout 3, or Fallout: New Vegas master .esm."
		return
	if detected_game != game_id:
		game_id = detected_game
		_select_game(game_id)
		_settings["game_id"] = game_id
		menu.refresh_debug_menu()
	install_path = path.get_base_dir()
	_settings[Loader.install_key(game_id)] = install_path
	install_path_edit.text = path
	menu.refresh_default_save_directory(true)
	_capture()
	_refresh_plugins()


func _on_install_path_submitted(text: String) -> void:
	_apply_install_path_text(text)


func _apply_current_install_path() -> void:
	_apply_install_path_text(install_path_edit.text)


func _on_install_path_focus_exited() -> void:
	_apply_install_path_text(install_path_edit.text)


func _apply_install_path_text(value: String) -> void:
	var path := value.strip_edges()
	if path.length() >= 2 and path.begins_with("\"") and path.ends_with("\""):
		path = path.substr(1, path.length() - 2)
	if path.length() >= 2 and path.begins_with("'") and path.ends_with("'"):
		path = path.substr(1, path.length() - 2)
	if path.is_empty():
		return
	_on_esm_file_selected(path)


func _rescan_plugins() -> void:
	_capture()
	_refresh_plugins()


func _refresh_plugins() -> void:
	var master_path := install_path_edit.text.strip_edges()
	if master_path.is_empty():
		menu.populate_plugins(PackedStringArray(), PackedStringArray(), {})
		menu.set_build_context(game_id, "", PackedStringArray())
		_clear_launcher_atmosphere()
		status_label.text = "Select %s.esm to locate the game's Data Files. Android needs All files access afterward to scan and load game assets." % _game_master_name() if OS.get_name() == "Android" else "Select %s.esm to locate the game's Data Files." % _game_master_name()
		return
	var path := Loader.data_files_path(master_path)
	if OS.get_name() == "Android" and not Loader.has_shared_storage_access():
		menu.populate_plugins(PackedStringArray(), PackedStringArray(), {})
		menu.set_build_context(game_id, path, PackedStringArray())
		status_label.text = "Master file location remembered. Enable Android All files access to scan sibling plugins and BSA archives."
		return
	if not is_instance_valid(runtime):
		menu.populate_plugins(PackedStringArray(), PackedStringArray(), {})
		menu.set_build_context(game_id, path, PackedStringArray())
		status_label.text = "Game folder selected. Plugin scanning needs the Godowind runtime extension; reload after installing it."
		return
	runtime.set_game_id(game_id)
	runtime.set_data_files(path)
	menu.refresh_debug_menu()
	var resolved_path := str(runtime.get_data_files())
	if not DirAccess.dir_exists_absolute(resolved_path):
		menu.populate_plugins(PackedStringArray(), PackedStringArray(), {})
		menu.set_build_context(game_id, resolved_path, PackedStringArray())
		status_label.text = "Cannot access folder: %s. Check the path and Android file permission." % resolved_path
		return
	var ini_snapshot: Dictionary = _read_game_ini_snapshot(resolved_path)
	_game_ini_snapshot = ini_snapshot
	morrowind_ini = MorrowindIniResource.from_snapshot(ini_snapshot)
	morrowind_weather_ini = WeatherIniResource.from_snapshot(morrowind_ini.to_snapshot())
	if game_id == "tes3" and not morrowind_weather_ini.available:
		for baked_path in ["user://data_files/tes3/settings/morrowind_world_settings.json",
			"res://data_files/tes3/settings/morrowind_world_settings.json"]:
			var baked_settings = WeatherIniResource.load_portable_file(baked_path)
			if baked_settings.available:
				morrowind_weather_ini = baked_settings
				morrowind_ini = MorrowindIniResource.from_snapshot(baked_settings.source_ini)
				break
	runtime.set_meta("tes3_morrowind_ini", morrowind_ini)
	runtime.set_meta("tes3_weather_ini", morrowind_weather_ini.portable_dictionary())
	if _sky_controller != null:
		_sky_controller.set_morrowind_weather_ini(morrowind_weather_ini)
	var plugins: PackedStringArray = runtime.scan_plugins()
	var plugin_headers: Dictionary = {}
	for header in runtime.inspect_plugin_headers():
		plugin_headers[str(header.get("plugin_name", ""))] = header
	var configured_order: PackedStringArray = morrowind_ini.get_game_file_order()
	var saved: PackedStringArray = _settings.get("plugins", PackedStringArray())
	var enabled := PackedStringArray()
	for plugin in plugins:
		if saved.has(plugin):
			enabled.append(plugin)
	if enabled.is_empty():
		enabled = Loader.preferred_plugins(game_id, plugins)
	var ordered := PackedStringArray()
	for configured in configured_order:
		for plugin in plugins:
			if configured.nocasecmp_to(plugin) == 0 and not ordered.has(plugin):
				ordered.append(plugin)
				break
	for plugin in plugins:
		if not ordered.has(plugin):
			ordered.append(plugin)
	menu.populate_plugins(ordered, enabled, plugin_headers)
	menu.set_build_context(game_id, resolved_path, enabled)
	_present_launcher_install(resolved_path)
	if plugins.is_empty():
		status_label.text = "Folder is accessible, but no .esm, .esp, or .omwaddon files were found in %s." % resolved_path
	elif game_id == "tes3":
		status_label.text = "%d plugin files found." % plugins.size()
	else:
		status_label.text = "%d %s plugin files found. Test starting-cell loading is available; streamed world gameplay is experimental." % [plugins.size(), _game_master_name()]


func _present_launcher_install(resolved_path: String) -> void:
	var key := "%s\n%s" % [game_id, resolved_path]
	if game_id == "tes3" and _launcher_bsa_key != key:
		runtime.open_bsa("Morrowind.bsa")
		_launcher_bsa_key = key
	if _launcher_music_key != key:
		if game_id == "tes3":
			runtime.play_background_music("Music/Special/Morrowind Title.mp3")
		else:
			runtime.stop_background_music()
		_launcher_music_key = key
	if _launcher_art_key == key:
		return
	var art: Image = null
	if game_id == "tes3":
		art = runtime.load_menu_background()
	if art == null or art.is_empty():
		var splashes: PackedStringArray = runtime.list_splash_images()
		if not splashes.is_empty():
			art = runtime.load_splash_image(splashes[0])
	if art != null and not art.is_empty():
		menu.set_background_texture(ImageTexture.create_from_image(art))
	else:
		menu.reset_background()
	_launcher_art_key = key


func _clear_launcher_atmosphere() -> void:
	_launcher_music_key = ""
	_launcher_art_key = ""
	_launcher_bsa_key = ""
	if is_instance_valid(runtime):
		runtime.stop_background_music()
	if menu != null:
		menu.reset_background()


func _read_game_ini_snapshot(data_files_path: String) -> Dictionary:
	if game_id == "tes3":
		return runtime.read_morrowind_ini()
	var install_root := data_files_path.get_base_dir()
	var candidates := PackedStringArray()
	match game_id:
		"tes4":
			candidates = PackedStringArray(["Oblivion_default.ini", "Oblivion.ini"])
		"fo3":
			candidates = PackedStringArray(["Fallout_default.ini", "Fallout3/FalloutPrefs.ini", "Fallout.ini"])
		"fnv":
			candidates = PackedStringArray(["Fallout_default.ini", "FalloutNVPrefs.ini", "Fallout.ini"])
	var sections: Dictionary = {}
	var comments := PackedStringArray()
	var selected_paths := PackedStringArray()
	for relative_path in candidates:
		var candidate := install_root.path_join(relative_path)
		if not FileAccess.file_exists(candidate):
			continue
		var file := FileAccess.open(candidate, FileAccess.READ)
		if file == null:
			continue
		_parse_ini_text(file.get_as_text(), sections, comments)
		selected_paths.append(candidate)
	return {
		"path": "\n".join(selected_paths),
		"available": not selected_paths.is_empty(),
		"sections": sections,
		"comments": comments,
		"error": "" if not selected_paths.is_empty() else "No game INI found beside the selected Data Files folder."
	}


func _parse_ini_text(contents: String, sections: Dictionary, comments: PackedStringArray) -> void:
	var section_name := "general"
	if not sections.has(section_name):
		sections[section_name] = {}
	for raw_line in contents.split("\n"):
		var line := str(raw_line).strip_edges()
		if line.is_empty():
			continue
		if line.begins_with(";") or line.begins_with("#"):
			comments.append(line)
			continue
		if line.begins_with("[") and line.ends_with("]"):
			section_name = line.substr(1, line.length() - 2).strip_edges().to_lower()
			if not sections.has(section_name):
				sections[section_name] = {}
			continue
		var split_at := line.find("=")
		if split_at < 1:
			continue
		var key := line.substr(0, split_at).strip_edges().to_lower()
		var value := line.substr(split_at + 1).strip_edges()
		sections[section_name][key] = value


func _game_ini_value(section_name: String, key: String, fallback: String = "") -> String:
	var sections: Dictionary = _game_ini_snapshot.get("sections", {})
	var section: Dictionary = sections.get(section_name.to_lower(), {})
	return str(section.get(key.to_lower(), fallback))


func _configured_video_names(section_name: String, key: String, comma_separated := false) -> PackedStringArray:
	var value := _game_ini_value(section_name, key).strip_edges()
	var names := PackedStringArray()
	if value.is_empty():
		return names
	var entries: PackedStringArray = PackedStringArray(value.split(",")) if comma_separated else PackedStringArray([value])
	for entry in entries:
		var filename := str(entry).strip_edges().replace("\\", "/").get_file()
		if not filename.is_empty():
			names.append(filename)
	return names


func _selected_plugins() -> PackedStringArray:
	return menu.selected_plugins()


func _load_selected_game(plugins: PackedStringArray) -> bool:
	var loaded := false
	if runtime.get_game_id() != "tes3" or not runtime.has_method("start_load_game_async"):
		loaded = runtime.load_game(plugins)
	else:
		if not runtime.start_load_game_async(plugins):
			return false
		while runtime.is_load_game_async_running():
			var progress: Dictionary = runtime.get_load_game_async_status()
			if loading.visible:
				loading.set_status(str(progress.get("phase", "Reading plugins")),
					int(progress.get("current", 0)), int(progress.get("total", 0)),
					str(progress.get("item", "")))
			await get_tree().process_frame
		loaded = runtime.finish_load_game_async()
	if loaded and runtime.get_game_id() == "tes3" \
			and runtime.has_method("get_tes3_faction_catalog"):
		_tes3_faction_runtime.set_faction_catalog(runtime.call("get_tes3_faction_catalog"))
	return loaded


func _contains_plugin_case_insensitive(plugins: PackedStringArray, wanted: String) -> bool:
	for plugin in plugins:
		if str(plugin).nocasecmp_to(wanted) == 0:
			return true
	return false


func _start_game() -> void:
	if not is_instance_valid(runtime):
		status_label.text = "The Godowind runtime extension is unavailable. Reload the project after installing it."
		return
	_debug_unlocked.clear()
	_capture()
	title_status.text = ""
	var path := install_path_edit.text.strip_edges()
	if path.is_empty():
		status_label.text = "Select the game's .esm master file first."
		return
	if not Loader.is_valid_master_file(path, game_id):
		status_label.text = "Apply a readable %s master .esm path before starting the game." % _game_master_name()
		return
	if OS.get_name() == "Android" and not Loader.has_shared_storage_access():
		status_label.text = "Enable Settings → Apps → Godowind → Special app access → All files access before loading game files."
		return
	status_label.text = "Starting %s..." % _game_master_name()
	await get_tree().process_frame
	runtime.set_game_id(game_id)
	runtime.set_data_files(path)
	if game_id != "tes3":
		if not _nif_schema_loader.is_ready():
			status_label.text = "Preparing the NIF asset schema..."
			var schema_result: Dictionary = await _nif_schema_loader.wait_until_ready()
			if not bool(schema_result.get("ok", false)):
				status_label.text = str(schema_result.get("message", "NIF schema is unavailable."))
				return
		await _start_non_tes3_title_flow()
		return
	var logo_path := str(runtime.find_video_path("bethesda logo.bik"))
	if not logo_path.is_empty():
		var logo_ogv := ""
		if OS.get_name() == "Android":
			logo_ogv = _cached_video_for_bik(logo_path)
		else:
			logo_ogv = await _prepare_bik_for_playback(logo_path, "Preparing Bethesda logo")
		if not logo_ogv.is_empty():
			_play_videos(PackedStringArray([logo_ogv]), _open_title_menu_after_logo)
			return
		if OS.get_name() != "Android" and not runtime.get_last_error().is_empty():
			title_status.text = runtime.get_last_error()
	await _open_title_menu_after_logo()


func _start_tes4_test_cell() -> void:
	status_label.text = "Loading %s exploration cell…" % _game_master_name()
	if is_instance_valid(_title_menu):
		_title_menu.status.text = "Loading %s…" % _tes4_world_session.exploration_cell_id(game_id)
	loading.reset_images()
	var cell_id: String = _tes4_world_session.exploration_cell_id(game_id)
	await loading.present(runtime, "Loading %s" % cell_id)
	_tes4_world_session.load_exploration_start(runtime, game_id, _selected_plugins(), $World/Cells)


func _start_non_tes3_title_flow() -> void:
	if _game_ini_snapshot.is_empty():
		_game_ini_snapshot = _read_game_ini_snapshot(str(runtime.get_data_files()))
	var intro_names := PackedStringArray()
	if game_id == "tes4":
		intro_names = _configured_video_names("General", "SIntroSequence", true)
	elif game_id == "fo3":
		intro_names = _configured_video_names("General", "sIntroMovie")
	var intro_paths := PackedStringArray()
	for filename in intro_names:
		var path := str(runtime.find_video_path(filename))
		if not path.is_empty():
			var playback_path := await _prepare_bik_for_playback(path, "Preparing %s" % filename)
			if not playback_path.is_empty():
				intro_paths.append(playback_path)
	if not intro_paths.is_empty():
		_play_videos(intro_paths, _open_configured_title_menu)
	else:
		await _open_configured_title_menu()


func _open_configured_title_menu() -> void:
	_mount_game_menu_archives()
	menu_art.texture = menu.background.texture if menu.background.texture != null else SPLASH_TEXTURE
	menu_art.modulate.a = 1.0
	_load_configured_static_menu_background()
	status_label.text = "%s Main Menu" % _game_master_name()
	_menu_video_queue.clear()
	_menu_video_at = 0
	_menu_loop_video_at = -1
	_show_title_menu()
	menu_player.stop()
	menu_video_art.hide()
	var title_intro_names := _configured_video_names("General", "SMainMenuMovieIntro")
	var loop_names := _configured_video_names("General", "SMainMenuMovie")
	var title_names := PackedStringArray()
	title_names.append_array(title_intro_names)
	title_names.append_array(loop_names)
	for filename in title_names:
		var source := str(runtime.find_video_path(filename))
		if source.is_empty():
			continue
		var playback_source := await _prepare_bik_for_playback(source, "Preparing %s" % filename)
		if playback_source.is_empty():
			continue
		if loop_names.has(filename):
			_menu_loop_video_at = _menu_video_queue.size()
		_menu_video_queue.append(playback_source)
	if not _menu_video_queue.is_empty():
		_play_menu_video_at(0)
	var title_music := _game_ini_value("General", "SMainMenuMusicTrack")
	if title_music.is_empty():
		title_music = _game_ini_value("General", "SMainMenuMusic")
	if title_music.is_empty():
		title_music = _game_ini_value("Loading", "sTitleMusic")
	if not title_music.is_empty() and not runtime.play_background_music(title_music.replace("\\", "/")):
		_title_menu.status.text = "Title screen loaded; configured music could not be opened: %s" % runtime.get_last_error()
	await get_tree().process_frame


func _mount_game_menu_archives() -> void:
	if not runtime.has_method("clear_bsa_archives"):
		return
	runtime.clear_bsa_archives()
	var data_files := str(runtime.get_data_files())
	var archive_names: Array[String] = []
	for filename in DirAccess.get_files_at(data_files):
		var lower_name := str(filename).to_lower()
		if not lower_name.ends_with(".bsa"):
			continue
		if lower_name.contains("voice"):
			continue
		if game_id == "tes4" and not lower_name.begins_with("oblivion"):
			continue
		if (game_id == "fo3" or game_id == "fnv") and not lower_name.begins_with("fallout -"):
			continue
		archive_names.append(str(filename))
	archive_names.sort()
	for filename in archive_names:
		if not runtime.open_bsa(filename):
			push_warning("Could not mount title-menu archive %s: %s" % [filename, runtime.get_last_error()])


func _load_configured_static_menu_background() -> void:
	if game_id == "tes3" or not runtime.has_method("load_asset_image"):
		return
	var asset_name := _game_ini_value("Loading", "sMainMenuBackground")
	if asset_name.is_empty():
		asset_name = _game_ini_value("General", "sMainMenuBackground")
	if asset_name.is_empty():
		return
	var normalized := asset_name.replace("\\", "/").strip_edges()
	var candidates := PackedStringArray()
	if normalized.contains("/") or normalized.contains("."):
		candidates.append(normalized)
	else:
		for base_path in ["textures/interface/mainmenu/", "textures/interface/"]:
			for extension in [".dds", ".tga", ".png"]:
				candidates.append(base_path + normalized + extension)
	for candidate in candidates:
		var image: Image = runtime.load_asset_image(candidate)
		if image != null and not image.is_empty():
			menu_art.texture = ImageTexture.create_from_image(image)
			return


func _on_tes4_cell_loaded(cell: Node3D, spawn: Vector3, yaw: float, marker: String) -> void:
	_interior_cell = str(cell.get_meta("kagrenac_cell", ""))
	if _interior_cell.is_empty():
		_interior_cell = _tes4_world_session.exploration_cell_id(game_id)
	_in_interior = true
	if game_id == "tes3":
		_attach_cell_data(cell)
	else:
		_apply_fire_effects(cell)
	_set_interior_mood(cell)
	loading.hide()
	if _sky_controller != null:
		_sky_controller.load_game_sky_assets()
	_begin_walk(spawn, yaw)
	status_label.text = "%s exploration cell loaded at %s. Debug U unlocks the targeted locked door." % [_game_master_name(), marker]


func _on_tes4_cell_load_failed(message: String) -> void:
	loading.hide()
	status_label.text = message
	if is_instance_valid(_title_menu):
		_title_menu.status.text = message
		_show_title_menu()


func _on_terrain_region_progress(current: int, total: int, grid_id: String) -> void:
	if loading.visible:
		loading.set_status("Building exterior cells", current, total, grid_id)


func _on_tes4_cell_loading_progress(phase: String, current: int, total: int, item: String) -> void:
	if loading.visible:
		loading.set_status(phase, current, total, item)


func _open_title_menu_after_logo() -> void:
	await _load_title_menu()
	if not runtime.play_background_music("Music/Special/Morrowind Title.mp3"):
		title_status.text = runtime.get_last_error()


func _load_title_menu() -> void:
	# Reuse the art already loaded for the launcher instead of synchronously
	# reopening archives during the transition into the title menu.
	menu_art.texture = menu.background.texture if menu.background.texture != null else SPLASH_TEXTURE
	menu_art.modulate.a = 1.0
	status_label.text = "Morrowind Main Menu"
	_menu_video_queue.clear()
	_menu_video_at = 0
	_menu_loop_video_at = -1
	_show_title_menu()
	menu_player.stop()
	menu_video_art.hide()
	var loop_video_path := str(runtime.menu_video_path())
	var menu_sources := PackedStringArray([str(runtime.find_video_path("mw_logo.bik")), loop_video_path])
	for source in menu_sources:
		if source.is_empty():
			continue
		var playback_source := await _prepare_bik_for_playback(source, "Preparing %s" % source.get_file())
		if playback_source.is_empty():
			continue
		if source == loop_video_path:
			_menu_loop_video_at = _menu_video_queue.size()
		_menu_video_queue.append(playback_source)
	if not _menu_video_queue.is_empty():
		_play_menu_video_at(0)
	else:
		_menu_video_queue.clear()
		_menu_loop_video_at = -1
		menu_art.modulate.a = 1.0
		if OS.get_name() == "Android":
			if ClassDB.can_instantiate("VideoStreamTheora"):
				title_status.text = "Main menu ready. Use Tools > Video to export the background movie."
			else:
				title_status.text = "Main menu ready. Ogg/Theora playback is unavailable in this Godot export."
	await get_tree().process_frame


func _cached_video_for_bik(source: String) -> String:
	if source.is_empty():
		return ""
	var output := "user://%s/data_files/video/%s_480x270_10.ogv" % [game_id, source.get_file().get_basename()]
	return output if FileAccess.file_exists(output) else ""


func _prepare_bik_for_playback(bik_path: String, status_text: String, force_convert := false) -> String:
	if not force_convert and runtime != null and runtime.has_method("start_bik_stream"):
		return "bik://" + bik_path
	if OS.get_name() == "Android":
		return _cached_video_for_bik(bik_path)
	if not ClassDB.can_instantiate("VideoStreamTheora"):
		push_warning("This Godot build has no Theora playback support for converted BIK video.")
		return ""
	if not runtime.has_method("start_bik_conversion") \
			or not runtime.has_method("get_bik_conversion_status"):
		push_warning("This Godowind runtime has no background BIK conversion support.")
		return ""
	var cached := _cached_video_for_bik(bik_path)
	if not cached.is_empty():
		return cached
	if not bool(runtime.call("start_bik_conversion", bik_path)):
		push_warning("BIK conversion could not start for %s." % bik_path.get_file())
		return ""
	_show_hud_message(status_text, 4.0)
	var last_progress := -1
	var status_refresh_msec := Time.get_ticks_msec()
	while true:
		var conversion: Dictionary = runtime.call("get_bik_conversion_status")
		if bool(conversion.get("done", false)):
			var output_path := str(conversion.get("path", ""))
			if output_path.is_empty():
				var error_message := str(conversion.get("error", "BIK conversion failed."))
				push_warning(error_message)
				title_status.text = error_message
			return output_path
		var progress := int(round(float(conversion.get("progress", 0.0)) * 100.0))
		if progress > 0 and progress != last_progress:
			last_progress = progress
			_show_hud_message("%s (%d%%)" % [status_text, progress], 4.0)
			status_refresh_msec = Time.get_ticks_msec()
		elif Time.get_ticks_msec() - status_refresh_msec >= 3000:
			_show_hud_message(status_text, 4.0)
			status_refresh_msec = Time.get_ticks_msec()
		await get_tree().process_frame
	return ""


func _play_menu_video_at(index: int) -> void:
	if not title_layer.visible or _menu_video_queue.is_empty():
		return
	_menu_video_at = clampi(index, 0, _menu_video_queue.size() - 1)
	var path := _menu_video_queue[_menu_video_at]
	if path.begins_with("bik://"):
		if _start_native_bik(path.substr(6), true):
			return
		_fallback_bik_playback.call_deferred(path.substr(6), true, _menu_video_at)
		return
	if path.is_empty() or not ClassDB.can_instantiate("VideoStreamTheora"):
		menu_player.stop()
		menu_video_art.hide()
		menu_art.modulate.a = 1.0
		return
	_stop_native_bik()
	var stream := VideoStreamTheora.new()
	stream.file = path
	menu_player.stop()
	menu_player.stream = stream
	menu_video_art.texture = null
	menu_video_art.show()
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
		menu_video_art.hide()
		menu_art.modulate.a = 1.0


func _play_videos(paths: PackedStringArray, done: Callable) -> void:
	_video_done = done
	_video_queue = paths
	_video_at = 0
	_playing_video = true
	menu.visible = false
	title_layer.visible = false
	menu_player.stop()
	_stop_native_bik()
	video_layer.visible = true
	_play_video_at(0)


func _play_video_at(index: int) -> void:
	if index >= _video_queue.size():
		_finish_videos()
		return
	_video_at = index
	var path := _video_queue[index]
	if path.begins_with("bik://"):
		if _start_native_bik(path.substr(6), false):
			return
		_fallback_bik_playback.call_deferred(path.substr(6), false, _video_at)
		return
	if path.is_empty() or not ClassDB.can_instantiate("VideoStreamTheora"):
		title_status.text = "BIK decoding failed and no playable OGV cache is available."
		_finish_videos()
		return
	_stop_native_bik()
	var stream := VideoStreamTheora.new()
	stream.file = path
	video_player.stream = stream
	video_art.texture = null
	video_art.show()
	video_player.play()


func _make_video_art() -> TextureRect:
	var art := TextureRect.new()
	art.set_anchors_preset(Control.PRESET_FULL_RECT)
	art.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	art.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_COVERED
	art.mouse_filter = Control.MOUSE_FILTER_IGNORE
	return art


func _update_video_texture(video: VideoStreamPlayer, art: TextureRect) -> void:
	if video == null or art == null or not video.is_playing():
		return
	var texture := video.get_video_texture()
	if texture != null and texture.get_width() > 0 and texture.get_height() > 0:
		if art.texture != texture:
			art.texture = texture


func _finish_videos() -> void:
	_playing_video = false
	_stop_native_bik()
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
	_stop_native_bik()
	video_player.stop()
	_playing_video = true
	_play_video_at(_video_at + 1)


func _start_native_bik(path: String, menu_video: bool) -> bool:
	if path.is_empty() or runtime == null or not runtime.has_method("start_bik_stream"):
		return false
	_stop_native_bik()
	if not bool(runtime.call("start_bik_stream", path)):
		push_warning("BIK stream could not start: " + str(runtime.get_last_error()))
		return false
	_native_bik_path = path
	_native_bik_menu = menu_video
	_native_bik_target = menu_video_art if menu_video else video_art
	_native_bik_clock = 0.0
	_native_bik_pending_video.clear()
	_native_bik_pending_audio.clear()
	_native_bik_texture = null
	_native_bik_audio_playback = null
	_native_bik_target.texture = null
	_native_bik_target.show()
	if menu_video:
		menu_player.stop()
	else:
		video_player.stop()
	return true


func _stop_native_bik() -> void:
	if not _native_bik_path.is_empty() and runtime != null and runtime.has_method("stop_bik_stream"):
		runtime.call("stop_bik_stream")
	if is_instance_valid(_native_bik_audio_player):
		_native_bik_audio_player.stop()
	_native_bik_audio_playback = null
	_native_bik_audio_stream = null
	_native_bik_pending_video.clear()
	_native_bik_pending_audio.clear()
	_native_bik_path = ""
	_native_bik_target = null
	_native_bik_texture = null


func _fallback_bik_playback(source_path: String, menu_video: bool, index: int) -> void:
	var cached := _cached_video_for_bik(source_path)
	if cached.is_empty():
		cached = await _prepare_bik_for_playback(source_path,
			"Converting %s" % source_path.get_file(), true)
	if menu_video:
		if index >= _menu_video_queue.size():
			return
		if cached.is_empty():
			menu_video_art.hide()
			menu_art.modulate.a = 1.0
			return
		_menu_video_queue[index] = cached
		_play_menu_video_at(index)
	else:
		if index >= _video_queue.size():
			return
		if cached.is_empty():
			title_status.text = "BIK stream and conversion failed; skipping video."
			_play_video_at(index + 1)
			return
		_video_queue[index] = cached
		_play_video_at(index)


func _process_native_bik(delta: float) -> void:
	if _native_bik_path.is_empty() or runtime == null:
		return
	_native_bik_clock += delta
	var stream_status: Dictionary = runtime.call("get_bik_stream_status")
	if bool(stream_status.get("has_audio", false)) and _native_bik_audio_playback == null:
		var rate := int(stream_status.get("audio_sample_rate", 0))
		if rate > 0 and is_instance_valid(_native_bik_audio_player):
			_native_bik_audio_stream = AudioStreamGenerator.new()
			_native_bik_audio_stream.mix_rate = rate
			_native_bik_audio_stream.buffer_length = 0.5
			_native_bik_audio_player.stream = _native_bik_audio_stream
			_native_bik_audio_player.play()
			_native_bik_audio_playback = _native_bik_audio_player.get_stream_playback() as AudioStreamGeneratorPlayback
	if _native_bik_pending_video.is_empty():
		_native_bik_pending_video = runtime.call("pop_bik_video_frame")
	while not _native_bik_pending_video.is_empty() \
			and float(_native_bik_pending_video.get("timestamp", 0.0)) <= _native_bik_clock + 0.01:
		var width := int(_native_bik_pending_video.get("width", 0))
		var height := int(_native_bik_pending_video.get("height", 0))
		var pixels: PackedByteArray = _native_bik_pending_video.get("pixels", PackedByteArray())
		if width > 0 and height > 0 and pixels.size() == width * height * 4:
			var image := Image.create_from_data(width, height, false, Image.FORMAT_RGBA8, pixels)
			if _native_bik_texture == null or _native_bik_texture.get_width() != width \
					or _native_bik_texture.get_height() != height:
				_native_bik_texture = ImageTexture.create_from_image(image)
			else:
				_native_bik_texture.update(image)
			if is_instance_valid(_native_bik_target):
				_native_bik_target.texture = _native_bik_texture
		_native_bik_pending_video = runtime.call("pop_bik_video_frame")
		if _native_bik_pending_video.is_empty():
			break
	if _native_bik_pending_audio.is_empty():
		_native_bik_pending_audio = runtime.call("pop_bik_audio_frame")
	if not _native_bik_pending_audio.is_empty() and _native_bik_audio_playback != null:
		var samples: PackedFloat32Array = _native_bik_pending_audio.get("samples", PackedFloat32Array())
		var channels := int(_native_bik_pending_audio.get("channels", 0))
		var available := _native_bik_audio_playback.get_frames_available()
		var frames := mini(available, samples.size() / maxi(channels, 1))
		if channels > 0 and frames > 0:
			var buffer := PackedVector2Array()
			buffer.resize(frames)
			for frame_index in range(frames):
				var sample_index := frame_index * channels
				var left := samples[sample_index]
				var right := samples[sample_index + 1] if channels > 1 else left
				buffer[frame_index] = Vector2(left, right)
			_native_bik_audio_playback.push_buffer(buffer)
			if frames == samples.size() / channels:
				_native_bik_pending_audio.clear()
			else:
				_native_bik_pending_audio["samples"] = samples.slice(frames * channels)
	if bool(stream_status.get("done", false)) \
			and int(stream_status.get("queued_video_frames", 0)) == 0 \
			and int(stream_status.get("queued_audio_frames", 0)) == 0 \
			and _native_bik_pending_video.is_empty() and _native_bik_pending_audio.is_empty():
		var was_menu := _native_bik_menu
		var source_path := _native_bik_path
		var error_message := str(stream_status.get("error", ""))
		_stop_native_bik()
		if not error_message.is_empty():
			push_warning("BIK stream ended: " + error_message)
			_fallback_bik_playback.call_deferred(source_path, was_menu,
				_menu_video_at if was_menu else _video_at)
			return
		if was_menu:
			_advance_menu_video()
		else:
			_play_video_at(_video_at + 1)


func _show_title_menu() -> void:
	menu.visible = false
	_hud_root.hide()
	_touch_controls.hide()
	_touch_hud.hide()
	video_layer.visible = false
	title_layer.visible = true
	_on_foot = false
	player.active = false
	if not _menu_video_queue.is_empty():
		_play_menu_video_at(_menu_video_at)
	_options_menu.hide()
	_title_menu.show()
	_title_menu.focus_start()


func _open_options() -> void:
	_options_from_pause = _pause_menu != null and _pause_menu.visible
	if _options_from_pause:
		_pause_menu.close()
	if title_layer != null and title_layer.visible:
		_title_menu.hide()
	else:
		menu.process_mode = Node.PROCESS_MODE_DISABLED
	_options_layer.process_mode = Node.PROCESS_MODE_ALWAYS
	_options_layer.show()
	_options_menu.open(_settings)


func _close_options() -> void:
	_options_menu.hide()
	_options_layer.hide()
	_apply_visual_options(_settings)
	menu.process_mode = Node.PROCESS_MODE_PAUSABLE
	if _options_from_pause:
		_options_from_pause = false
		_pause_menu.open(_pause_debug_text())
		_pause_menu.focus_options()
	elif title_layer != null and title_layer.visible:
		_title_menu.show()
		_title_menu.focus_options()
	else:
		menu.options_button.grab_focus()


func _save_options(values: Dictionary) -> void:
	var previous_radius := radius
	_settings.merge(values, true)
	center_x = int(_settings.get("grid_x", center_x))
	center_y = int(_settings.get("grid_y", center_y))
	radius = clampi(int(_settings.get("radius", radius)), 0, 8)
	_settings["radius"] = radius
	if radius != previous_radius and _on_foot and not _in_interior:
		_streamed_grid = Vector2i(2147483647, 2147483647)
	_apply_saved_options()
	Loader.save_settings(_settings)


func _preview_options(values: Dictionary) -> void:
	var preview_settings := _settings.duplicate(true)
	preview_settings.merge(values, true)
	_apply_visual_options(preview_settings)


func _build_visual_effects() -> void:
	_visual_effects = VisualEffects.new()
	add_child(_visual_effects)
	_water_material = ShaderMaterial.new()
	_water_material.shader = WATER_SHADER


func _apply_saved_options() -> void:
	var volume := clampf(float(_settings.get("audio_volume", 1.0)), 0.0, 1.0)
	_render_distance = clampf(float(_settings.get("render_distance", 8000.0)), 500.0, 20000.0)
	_apply_visual_options(_settings)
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


func _apply_visual_options(settings: Dictionary) -> void:
	if _visual_effects != null:
		_visual_effects.apply_settings(settings)
	_enhanced_shaders_enabled = bool(settings.get("enhanced_shaders", false))
	_terrain_effects_enabled = bool(settings.get("terrain_effects", false))
	_ground_coverage_enabled = bool(settings.get("ground_coverage", false))
	if _sky_controller != null:
		_sky_controller.set_enabled(_enhanced_shaders_enabled or bool(settings.get("enhanced_clouds", true)))
		_sky_controller.set_clouds_enabled(bool(settings.get("enhanced_clouds", true)))
		_sky_controller.set_god_rays_enabled(bool(settings.get("god_rays", false)))
	weather_effects.call("set_enhanced_rain", _enhanced_shaders_enabled)
	_apply_terrain_shaders()
	_apply_fire_effects($World/Cells)
	_apply_fire_effects(terrain)


func _apply_fire_effects(root: Node3D) -> void:
	for light in root.find_children("*", "OmniLight3D", true, false):
		if not bool(light.get_meta("tes3_light_fire", false)):
			continue
		var flame := light.get_node_or_null("KagrenacFlame") as MeshInstance3D
		if flame == null and _enhanced_shaders_enabled:
			flame = MeshInstance3D.new()
			flame.name = "KagrenacFlame"
			var quad := QuadMesh.new()
			quad.size = Vector2(0.10, 0.22)
			flame.mesh = quad
			var material := ShaderMaterial.new()
			material.shader = FIRE_SHADER
			flame.material_override = material
			flame.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
			# TES3 light references sit near the wick; keep the billow above it.
			flame.position = Vector3(0.0, 0.22, 0.0)
			light.add_child(flame)
		if flame != null:
			flame.visible = _enhanced_shaders_enabled


func _play_credits() -> void:
	var credits_path := str(runtime.find_video_path("mw_credits.bik"))
	if credits_path.is_empty():
		title_status.text = "Credits video was not found in the installation."
		return
	var credits_source := await _prepare_bik_for_playback(credits_path, "Preparing credits")
	if credits_source.is_empty():
		if OS.get_name() == "Android":
			title_status.text = "Export mw_credits.bik from Tools > Video before playing it."
		else:
			title_status.text = runtime.get_last_error()
		return
	runtime.stop_background_music()
	_play_videos(PackedStringArray([credits_source]), _finish_credits)


func _finish_credits() -> void:
	if not runtime.play_background_music("Music/Special/Morrowind Title.mp3"):
		title_status.text = runtime.get_last_error()
	_show_title_menu()


func _new_game() -> void:
	if game_id != "tes3":
		if game_id == "tes4" or game_id == "fo3" or game_id == "fnv":
			if game_id == "tes4":
				var intro_path := str(runtime.find_video_path("OblivionIntro.bik"))
				if not intro_path.is_empty():
					var intro_playback := await _prepare_bik_for_playback(intro_path, "Preparing Oblivion intro")
					if not intro_playback.is_empty():
						_play_videos(PackedStringArray([intro_playback]), _start_tes4_test_cell)
						return
					_title_menu.status.text = "Oblivion intro could not play; loading the prison cell."
			await _start_tes4_test_cell()
		return
	if not is_instance_valid(runtime):
		_title_menu.status.text = "The game runtime is unavailable."
		return
	if not _nif_schema_loader.is_ready():
		_title_menu.status.text = "Preparing the NIF asset schema..."
		var schema_result: Dictionary = await _nif_schema_loader.wait_until_ready()
		if not bool(schema_result.get("ok", false)):
			_title_menu.status.text = str(schema_result.get("message", "NIF schema is unavailable."))
			return
	_title_menu.status.text = "Reading %s plugins..." % _game_master_name()
	loading.reset_images()
	await loading.present(runtime, "Reading %s plugins" % _game_master_name())
	runtime.set_game_id(game_id)
	runtime.set_data_files(install_path_edit.text.strip_edges())
	if not await _load_selected_game(_selected_plugins()):
		loading.hide()
		_title_menu.status.text = runtime.get_last_error()
		menu.visible = false
		_show_title_menu()
		return
	loading.hide()
	if _sky_controller != null:
		_sky_controller.load_game_sky_assets()
	menu_player.stop()
	runtime.stop_background_music()
	title_layer.visible = false
	_show_hud_message("Preparing the intro...", 4.0)
	if runtime.has_method("start_cells_asset_prefetch"):
		var preload_cells: PackedStringArray = morrowind_ini.get_preload_cell_order() \
			if is_instance_valid(morrowind_ini) else PackedStringArray()
		var start_info: Dictionary = runtime.get_tes3_new_game_start()
		var start_cell := str(start_info.get("cell", "")) if bool(start_info.get("ok", false)) else ""
		if not start_cell.is_empty() and not _contains_cell_case_insensitive(preload_cells, start_cell):
			preload_cells.append(start_cell)
		if not preload_cells.is_empty() and not runtime.start_cells_asset_prefetch(preload_cells, false):
			push_warning("Morrowind startup-cell prefetch could not start: " + runtime.get_last_error())
	var sources: PackedStringArray = runtime.list_intro_videos()
	var prepared_videos := PackedStringArray()
	for source in sources:
		var playback_source := await _prepare_bik_for_playback(source, "Preparing %s" % source.get_file())
		if playback_source.is_empty():
			continue
		prepared_videos.append(playback_source)
	if prepared_videos.is_empty():
		_begin_new_game_chargen()
		return
	_play_videos(prepared_videos, _begin_new_game_chargen)


func _begin_new_game_chargen() -> void:
	if runtime.has_method("get_character_creation_catalog"):
		var catalog: Dictionary = runtime.call("get_character_creation_catalog")
		var chargen := CharacterCreationSystem.instantiate()
		add_child(chargen)
		chargen.begin(catalog, runtime, {"character_name": "Player"})
		var created_profile: Dictionary = await chargen.profile_completed
		player.apply_character_profile(created_profile)
	_load_prison()


func _load_prison() -> void:
	_greeted_actor_ids.clear()
	title_layer.visible = false
	_hide_hud_message()
	_tes3_script_runtime.reset_world()
	var start: Dictionary = runtime.get_tes3_new_game_start()
	if not bool(start.get("ok", false)):
		_show_start_error(str(start.get("error", "The game has no resolvable new-game start.")))
		return
	var cell_id := str(start.get("cell", ""))
	if cell_id.is_empty():
		_show_start_error("The CharGen start script has no destination cell.")
		return
	await loading.present(runtime, "Loading %s from %s" % [cell_id, str(start.get("script_id", "CharGen"))])
	while runtime.has_method("is_cell_asset_prefetch_running") and runtime.is_cell_asset_prefetch_running():
		var prefetch_status: Dictionary = runtime.get_cell_asset_prefetch_status()
		loading.set_status("Preparing prison ship assets",
			int(prefetch_status.get("current", 0)), int(prefetch_status.get("total", 0)),
			str(prefetch_status.get("item", "")))
		await get_tree().process_frame
	if runtime.has_method("finish_cell_asset_prefetch"):
		runtime.finish_cell_asset_prefetch()
		var prefetch_error := str(runtime.get_cell_asset_prefetch_status().get("error", ""))
		if not prefetch_error.is_empty():
			push_warning("Cell asset prefetch encountered an error: " + prefetch_error)
	runtime.unload_cells()
	runtime.unload_terrain()
	var cell: Node3D = runtime.load_cell_into(cell_id, $World/Cells)
	if cell == null:
		loading.hide()
		_hide_hud_message()
		title_layer.visible = true
		status_label.text = runtime.get_last_error()
		menu.visible = true
		return
	loading.hide()
	runtime.play_background_music("Music/Explore/mx_explore_1.mp3")
	_attach_cell_data(cell)
	_set_interior_mood(cell)
	var script_position: Vector3 = start.get("position_game_units", Vector3.ZERO)
	var spawn := _tes3_position_to_godot(script_position)
	var heading := float(start.get("heading_degrees", 0.0))
	var yaw := deg_to_rad(fposmod(360.0 - heading, 360.0))
	print("Godowind: new-game start resolved from ", start.get("script_id", ""),
		" PositionCell ", cell_id, " at ", spawn, " yaw=", yaw)
	# CharGen's PositionCell is already the authored start transform.  A broad
	# downward snap can pick an unrelated stair/upper-floor collider and move
	# the player out of the arrival room.  Preserve the ESM position here; door
	# transitions and save loads still use their own grounding behavior.
	_begin_walk(spawn, yaw, 0.0, 0.0)


func _show_start_error(message: String) -> void:
	title_layer.visible = true
	menu.visible = true
	status_label.text = message


func _enter_door(body: Object) -> void:
	_greeted_actor_ids.clear()
	var cell_name := str(body.get_meta("kagrenac_dest_cell"))
	var pos: Vector3 = body.get_meta("kagrenac_dest_pos")
	var interior := bool(body.get_meta("kagrenac_dest_interior"))
	var gx := int(body.get_meta("kagrenac_dest_grid_x"))
	var gy := int(body.get_meta("kagrenac_dest_grid_y"))
	var destination_yaw := float(body.get_meta("kagrenac_dest_yaw", _yaw))
	if interior and cell_name.is_empty():
		_show_hud_message("That door has no destination.", 4.0)
		if is_instance_valid(body):
			body.set_meta("kagrenac_door_busy", false)
		return
	var current := _current_cell_node()
	if interior and current != null and cell_name.nocasecmp_to(str(current.get_meta("kagrenac_cell", ""))) == 0:
		_begin_walk(pos, destination_yaw)
		return
	_on_foot = false
	player.active = false
	_hide_hud_message()
	_inspection_hud.hide()
	await loading.present(runtime, "Loading %s" % (cell_name if interior else "exterior cell %d, %d" % [gx, gy]))
	if interior:
		await _prefetch_cell_assets(cell_name, false)
		var cell: Node3D = runtime.load_cell_into(cell_name, $World/Cells)
		loading.hide()
		if cell == null:
			_restore_walk_after_door_error(runtime.get_last_error())
			return
		runtime.unload_cells(cell)
		runtime.unload_terrain()
		_attach_cell_data(cell)
		_set_interior_mood(cell)
		_begin_walk(pos, destination_yaw)
		return
	await _prefetch_cell_assets("%d_%d" % [gx, gy], true)
	var count := await _load_exterior_region(gx, gy)
	loading.hide()
	if count <= 0:
		_restore_walk_after_door_error(runtime.get_last_error())
		return
	_apply_terrain_shaders()
	runtime.unload_cells()
	_sync_terrain_cell_data()
	_set_interior_mood(_active_terrain_cell(gx, gy))
	_streamed_grid = Vector2i(gx, gy)
	_begin_walk(pos, destination_yaw)


func _restore_walk_after_door_error(message: String) -> void:
	_on_foot = true
	player.active = true
	_show_hud_message(message, 4.0)
	Input.mouse_mode = Input.MOUSE_MODE_CAPTURED


func _stream_exterior_grid(grid_x: int, grid_y: int) -> void:
	_streaming_grid = true
	var cell_id := "%d_%d" % [grid_x, grid_y]
	await _prefetch_cell_assets(cell_id, true)
	var count := await _load_exterior_region(grid_x, grid_y)
	if count > 0:
		_apply_terrain_shaders()
		_streamed_grid = Vector2i(grid_x, grid_y)
		_sync_terrain_cell_data()
		_set_interior_mood(_active_terrain_cell(grid_x, grid_y))
	else:
		push_warning("Exterior cell stream failed at %d,%d: %s" % [grid_x, grid_y, runtime.get_last_error()])
	_streaming_grid = false


func _load_exterior_region(grid_x: int, grid_y: int) -> int:
	var load_radius := clampi(radius, 0, 8)
	if game_id != "tes3":
		return await _tes4_world_session.load_terrain_region_incremental(
			runtime, grid_x, grid_y, load_radius, terrain)

	# TES3 terrain tiles also instantiate every reference in their CELL. Building
	# a 3x3 window in one native call can block the desktop and Android main
	# threads for several seconds. Add only missing tiles per frame, nearest
	# first, then let the runtime cull roots outside the configured window.
	var present := {}
	for tile in terrain.get_children():
		if tile.has_meta("kagrenac_grid_x") and tile.has_meta("kagrenac_grid_y"):
			var key := "%d_%d" % [int(tile.get_meta("kagrenac_grid_x")), int(tile.get_meta("kagrenac_grid_y"))]
			present[key] = true

	var pending: Array[Vector2i] = []
	for y in range(grid_y - load_radius, grid_y + load_radius + 1):
		for x in range(grid_x - load_radius, grid_x + load_radius + 1):
			var coordinate := Vector2i(x, y)
			var key := "%d_%d" % [x, y]
			if not present.has(key):
				pending.append(coordinate)
	pending.sort_custom(func(a: Vector2i, b: Vector2i) -> bool:
		var a_distance := maxi(absi(a.x - grid_x), absi(a.y - grid_y))
		var b_distance := maxi(absi(b.x - grid_x), absi(b.y - grid_y))
		if a_distance == b_distance:
			return a.y == b.y and a.x < b.x or a.y < b.y
		return a_distance < b_distance
	)

	var loaded_center := present.has("%d_%d" % [grid_x, grid_y])
	var completed := 0
	for coordinate in pending:
		var tile: Node3D = runtime.load_terrain(coordinate.x, coordinate.y, terrain)
		if tile != null:
			var key := "%d_%d" % [coordinate.x, coordinate.y]
			present[key] = true
			loaded_center = loaded_center or coordinate == Vector2i(grid_x, grid_y)
		completed += 1
		if loading.visible:
			loading.set_status("Building exterior cells", completed, pending.size(),
				"%d, %d" % [coordinate.x, coordinate.y])
		await get_tree().process_frame

	# This pass retains all loaded tiles in range, removes stale roots, and avoids
	# rebuilding tiles already added above.
	var loaded_count: int = runtime.load_terrain_region(grid_x, grid_y, load_radius, terrain)
	if not loaded_center:
		return 0
	return loaded_count


func _prefetch_cell_assets(cell_id: String, include_transition_destinations: bool) -> void:
	if runtime == null or not runtime.has_method("start_cell_asset_prefetch"):
		return
	var already_running: bool = runtime.is_cell_asset_prefetch_running()
	if not already_running and not runtime.start_cell_asset_prefetch(cell_id, include_transition_destinations):
		push_warning("Asset prefetch could not start for %s: %s" % [cell_id, runtime.get_last_error()])
		return
	while runtime.is_cell_asset_prefetch_running():
		if loading.visible:
			var status: Dictionary = runtime.get_cell_asset_prefetch_status()
			loading.set_status("Preparing %s assets" % cell_id,
				int(status.get("current", 0)), int(status.get("total", 0)), str(status.get("item", "")))
		await get_tree().process_frame
	runtime.finish_cell_asset_prefetch()
	var error := str(runtime.get_cell_asset_prefetch_status().get("error", ""))
	if not error.is_empty():
		push_warning("Asset prefetch for %s encountered an error: %s" % [cell_id, error])


func _current_exterior_grid() -> Vector2i:
	var world_position: Vector3 = camera.global_position if _free_camera_enabled else player.global_position
	var cell_size_meters := TES3_CELL_SIZE_METERS if game_id == "tes3" else (4096.0 / 69.99)
	return Vector2i(
		floori(world_position.x / cell_size_meters),
		floori(-world_position.z / cell_size_meters))


func _world_cell_size_meters() -> float:
	return TES3_CELL_SIZE_METERS if game_id == "tes3" else (4096.0 / 69.99)


func _look_target() -> CollisionObject3D:
	var origin := camera.global_position
	var target := origin - camera.global_transform.basis.z * 2.4
	# Aim only at explicit inspection targets. Static scenery can otherwise
	# occlude tiny misc-item target volumes behind furniture collision.
	var query := PhysicsRayQueryParameters3D.create(origin, target, 2)
	query.exclude = [player.get_rid()]
	query.collide_with_areas = true
	query.hit_back_faces = true
	var hit := camera.get_world_3d().direct_space_state.intersect_ray(query)
	return hit.get("collider") as CollisionObject3D


func _physics_process(_delta: float) -> void:
	if get_tree().paused or _inspection_hud == null:
		return
	var walking := _on_foot and not _free_camera_enabled and not _playing_video
	var target := _look_target() if walking else null
	var detail: Dictionary = target.get_meta("kagrenac_inspection", {}) if target != null else {}
	var action := ""
	if _is_locked(detail):
		action = "Locked  ·  U Unlock" if debug_mode else "Locked"
	elif detail.get("kind") == "door":
		action = "E  Close" if target.get_meta("kagrenac_open", false) else "E  Open"
	elif detail.get("kind") == "item" and detail.has("book_text"):
		action = "E  Read"
	elif detail.get("kind") == "item":
		action = "E  Take" if game_id == "tes3" else "E  Inspect"
	elif detail.get("kind") == "container":
		var can_quick_loot := bool(detail.get("quick_loot", false)) \
				and bool(_settings.get("flora_autoloot", false)) \
				and not bool(detail.get("owned_by_other", false))
		action = "E  Take all" if can_quick_loot else "E  Open"
	elif detail.get("kind") == "activator" and bool(detail.get("has_inventory", false)):
		action = "E  Open"
	elif detail.get("kind") == "activator":
		action = "E  Activate"
	elif detail.get("kind") == "actor":
		action = "E  Talk"
	elif detail.get("kind") == "creature":
		action = "E  Inspect"
	_inspection_hud.show_target(walking, detail, action, debug_mode, runtime)


func _try_use() -> void:
	if not _on_foot:
		return
	if _mwscript_dialog.visible or _dialogue_controller.is_open():
		return
	var target := _look_target()
	if target == null or not target.has_meta("kagrenac_inspection"):
		return
	var detail: Dictionary = target.get_meta("kagrenac_inspection")
	if game_id == "tes3":
		var script_id := str(detail.get("script", ""))
		if not script_id.is_empty():
			var actions: Array[Dictionary] = _tes3_script_runtime.dispatch(
				runtime, script_id, "OnActivate", str(detail.get("id", "")),
				_gameplay_screens != null and _gameplay_screens.visible)
			for action in actions:
				if str(action.get("kind", "")) == "message_box":
					return
	if _is_locked(detail):
		return
	if detail.get("kind") == "door":
		_activate_door(target)
	elif detail.get("kind") == "item" and detail.has("book_text"):
		_open_book(str(detail.get("name", "Book")), str(detail["book_text"]))
	elif detail.get("kind") == "item" and game_id == "tes3":
		_take_world_item(target, detail)
	elif detail.get("kind") == "container" and bool(detail.get("quick_loot", false)) \
			and bool(_settings.get("flora_autoloot", false)) \
			and not bool(detail.get("owned_by_other", false)):
		_quick_loot_container(detail)
	elif detail.get("kind") in ["actor", "creature"]:
		actor_interacted.emit(detail)
	elif detail.get("kind") in ["container", "activator"] \
			and bool(detail.get("has_inventory", false)):
		_opened_inventory = detail.get("inventory", [])
		_opened_inventory_owner = str(detail.get("name", "Container"))
		_opened_inventory_key = str(detail.get("container_key", ""))
		_opened_inventory_owned_by_other = bool(detail.get("owned_by_other", false))
		_open_gameplay_screen("Inventory")
	elif detail.get("kind") == "activator":
		activator_used.emit(str(detail["id"]), str(detail["script"]))


func _on_mwscript_message_box_requested(text: String, buttons: PackedStringArray) -> void:
	_mwscript_dialog.dialog_text = text
	_mwscript_dialog.ok_button_text = str(buttons[0]) if not buttons.is_empty() else "Ok"
	_mwscript_dialog.popup_centered()


func _on_actor_interacted(actor: Dictionary) -> void:
	if str(actor.get("kind", "")) != "actor" or runtime == null \
			or not runtime.has_method("get_tes3_dialogue_responses"):
		return
	_dialogue_controller.configure(runtime, _tes3_script_runtime, player,
		_gameplay_screens != null and _gameplay_screens.visible, _tes3_actor_ai,
		_tes3_faction_runtime)
	_dialogue_controller.begin_conversation(actor, _build_dialogue_speaker_context(actor))


func _build_dialogue_speaker_context(actor: Dictionary) -> Dictionary:
	var speaker := actor.duplicate()
	speaker["actor_id"] = str(actor.get("id", ""))
	speaker["player_race_id"] = str(player.get_meta("character_race", "")) \
		if player != null else ""
	speaker["player_class_id"] = str(player.get_meta("character_class", "")) \
		if player != null else ""
	var current_cell := _current_cell_node()
	speaker["player_cell_id"] = str(current_cell.get_meta("kagrenac_cell", "")) \
		if current_cell != null else ""
	speaker["journal_indices"] = _tes3_script_runtime.journal_indices.duplicate(true)
	speaker["globals"] = _tes3_script_runtime.global_values.duplicate(true)
	speaker["player_faction_ranks"] = _tes3_faction_runtime.member_ranks()
	_set_rank_requirement_function(speaker)
	var item_counts := {}
	if runtime.has_method("get_tes3_player_inventory"):
		for item in runtime.call("get_tes3_player_inventory"):
			var item_id := str(item.get("id", "")).to_lower()
			if not item_id.is_empty():
				item_counts[item_id] = int(item_counts.get(item_id, 0)) + int(item.get("count", 0))
	speaker["player_item_counts"] = item_counts
	return speaker


func _set_rank_requirement_function(speaker: Dictionary) -> void:
	var faction_id := str(speaker.get("faction_id", ""))
	if faction_id.is_empty() or player == null:
		return
	var status: Dictionary = _tes3_faction_runtime.promotion_status(faction_id,
		player.attributes, player.skills)
	var functions: Dictionary = speaker.get("functions", {}).duplicate(true)
	functions["02"] = int(status.get("rank_requirement_value", 0))
	speaker["functions"] = functions


func _on_tes3_area_triggered(body: Node3D, object_id: String, script_id: String) -> void:
	if body != player or not _on_foot or script_id.is_empty():
		return
	_tes3_script_runtime.dispatch(runtime, script_id, "OnActivate", object_id,
		_gameplay_screens != null and _gameplay_screens.visible)


func _tes3_greeting_responses(speaker: Dictionary) -> Array:
	for index in range(10):
		var topic_id := "Greeting %d" % index
		var responses: Array = runtime.call("get_tes3_dialogue_responses", topic_id, speaker)
		if not responses.is_empty():
			return responses
	return []


func _update_actor_greetings(delta: float) -> void:
	_actor_greeting_scan_remaining -= delta
	if _actor_greeting_scan_remaining > 0.0:
		return
	_actor_greeting_scan_remaining = 0.25
	if game_id != "tes3" or not _on_foot or player == null or runtime == null \
			or not runtime.has_method("get_tes3_dialogue_responses") \
			or not runtime.has_method("play_tes3_dialogue_voice"):
		return
	var cell := _current_cell_node()
	if cell == null:
		return
	var greet_multiplier := float(runtime.call("get_gmst_float", "iGreetDistanceMultiplier", 7.0)) \
		if runtime.has_method("get_gmst_float") else 7.0
	for candidate in cell.find_children("*", "Node3D", true, false):
		var target := candidate as Node3D
		if not target.has_meta("kagrenac_inspection"):
			continue
		var detail: Dictionary = target.get_meta("kagrenac_inspection")
		if str(detail.get("kind", "")) != "actor":
			continue
		var actor_id := str(detail.get("id", ""))
		var hello_value := int(detail.get("ai_hello", 0))
		if actor_id.is_empty() or hello_value <= 0:
			continue
		var hello_distance := clampf(float(hello_value) * greet_multiplier \
			/ TES3_WORLD_UNITS_PER_METER, 0.1, 100.0)
		if player.global_position.distance_to(target.global_position) > hello_distance:
			_greeted_actor_ids.erase(actor_id)
			continue
		if _greeted_actor_ids.has(actor_id):
			continue
		_greeted_actor_ids[actor_id] = true
		var speaker := detail.duplicate()
		speaker["actor_id"] = actor_id
		speaker["player_race_id"] = str(player.get_meta("character_race", ""))
		speaker["player_class_id"] = str(player.get_meta("character_class", ""))
		speaker["player_cell_id"] = str(cell.get_meta("kagrenac_cell", ""))
		speaker["player_faction_ranks"] = _tes3_faction_runtime.member_ranks()
		_set_rank_requirement_function(speaker)
		var responses := _tes3_greeting_responses(speaker)
		for entry in responses:
			if entry is Dictionary and not str(entry.get("sound", "")).is_empty():
				runtime.call("play_tes3_dialogue_voice", str(entry["sound"]), target.global_position)
				break


func _on_quest_journal_update_requested(quest_id: String, journal_index: int,
		quest_title: String, journal_text: String, added_entry: bool) -> void:
	if added_entry and is_instance_valid(_hud_root):
		var message := journal_text if not journal_text.is_empty() else "%s (%d)" % [quest_id, journal_index]
		_hud_root.show_notification("%s: %s" % [quest_title, message])


func _on_mwscript_magic_menu_changed(enabled: bool) -> void:
	if enabled and is_instance_valid(_hud_root):
		_hud_root.show_notification("The Morrowind magic menu is now available.")


func _on_mwscript_error(script_id: String, message: String) -> void:
	push_warning("MWScript %s: %s" % [script_id, message])


func _is_locked(detail: Dictionary) -> bool:
	return DoorActivator.is_locked(detail, _debug_unlocked)


func _debug_unlock_target() -> void:
	var target := _look_target()
	if target == null or not target.has_meta("kagrenac_inspection"):
		return
	var detail: Dictionary = target.get_meta("kagrenac_inspection")
	DoorActivator.unlock(detail, _debug_unlocked)


func _activate_door(body: Node3D) -> void:
	DoorActivator.activate(body, Callable(self, "_enter_door"), _door_states,
		Callable(runtime, "play_sound_effect"))


func _attach_cell_data(cell: Node3D):
	_apply_fire_effects(cell)
	if game_id != "tes3":
		return cell
	for door in cell.find_children("*", "StaticBody3D", true, false):
		var detail: Dictionary = door.get_meta("kagrenac_inspection", {})
		if detail.get("kind") == "door":
			DoorActivator.restore_state(door, _door_states)
	return CellManager.attach_cell_data(cell)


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
	if _regional_audio != null:
		var region_sounds: PackedStringArray = cell_data.region_sounds if cell_data != null and game_id == "tes3" else PackedStringArray()
		var region_sound_chances: PackedByteArray = cell_data.region_sound_chances if cell_data != null and game_id == "tes3" else PackedByteArray()
		_regional_audio.configure(runtime, region_sounds, region_sound_chances, player)
	var has_tes4_lighting := cell != null and cell.has_meta("tes4_form_id")
	var sun: DirectionalLight3D = $World/Sun
	_exterior_lighting = not _in_interior or (cell_data != null and cell_data.behave_like_exterior)
	if _exterior_lighting:
		_apply_weather_for_cell(cell_data)
		env.background_mode = Environment.BG_SKY
		env.ambient_light_source = Environment.AMBIENT_SOURCE_SKY
		env.reflected_light_source = Environment.REFLECTION_SOURCE_SKY
		env.fog_enabled = false
		sun.show()
		sun.rotation_degrees.y = -35.0
		sun.shadow_enabled = true
		_update_day_night(0.0)
		return
	_active_tes4_weather.clear()
	_active_tes4_climate.clear()
	_weather_region = ""
	_weather_day = -1
	if _sky_controller != null:
		_sky_controller.set_tes4_weather_data({}, game_hour)
	weather_effects.call("set_weather", -1, false, player if _on_foot else camera)

	var has_ambient: bool = (cell_data != null and cell_data.has_ambient) or has_tes4_lighting
	var ambient_color: Color = cell_data.ambient_color if cell_data != null and cell_data.has_ambient \
		else _tes4_color(cell.get_meta("tes4_ambient_color", 0x404040)) if has_tes4_lighting \
		else Color(0.25, 0.25, 0.25)
	var android_fill := OS.get_name() == "Android"
	if android_fill:
		# Some Android GLES drivers produce nearly black interiors when a CELL
		# relies on very low ambient values and many local point lights. Preserve
		# the game's color tint while adding a small platform-only visibility floor.
		ambient_color = Color(maxf(ambient_color.r, 0.18), maxf(ambient_color.g, 0.17),
			maxf(ambient_color.b, 0.15), 1.0)
	env.background_mode = Environment.BG_COLOR
	env.background_color = Color(0.02, 0.018, 0.016)
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.reflected_light_source = Environment.REFLECTION_SOURCE_DISABLED
	env.ambient_light_color = ambient_color
	env.ambient_light_energy = 1.15 if android_fill else 1.0
	var tes4_fog_range := 0.0
	if has_tes4_lighting:
		tes4_fog_range = maxf(0.0, float(cell.get_meta("tes4_fog_far", 0.0)) \
			- float(cell.get_meta("tes4_fog_near", 0.0))) / 70.0
	env.fog_enabled = (cell_data != null and cell_data.has_ambient and cell_data.fog_density > 0.0) \
		or tes4_fog_range > 0.0
	if env.fog_enabled:
		if cell_data != null and cell_data.has_ambient:
			env.fog_light_color = cell_data.fog_color
			env.fog_density = clampf(cell_data.fog_density, 0.0, 1.0) * 0.02
		else:
			env.fog_light_color = _tes4_color(cell.get_meta("tes4_fog_color", 0x808080))
			env.fog_density = clampf(8.0 / maxf(tes4_fog_range, 1.0), 0.0002, 0.02)
	sun.visible = android_fill or (has_ambient and (cell_data == null \
		or cell_data.sunlight_color != Color.BLACK))
	if has_tes4_lighting:
		sun.visible = android_fill or int(cell.get_meta("tes4_sunlight_color", 0xFFFFFF)) != 0
		sun.light_color = _tes4_color(cell.get_meta("tes4_sunlight_color", 0xFFFFFF))
	if android_fill:
		sun.light_color = Color(0.88, 0.79, 0.65)
	elif cell_data != null and cell_data.has_ambient:
		sun.light_color = cell_data.sunlight_color
	elif not has_tes4_lighting:
		sun.light_color = Color.BLACK
	sun.light_energy = 0.14 if android_fill else 1.0
	sun.rotation_degrees = Vector3(-32.0, -52.0, 0.0)
	sun.shadow_enabled = false


func _tes4_color(raw_value: Variant) -> Color:
	var raw := int(raw_value)
	return Color(float(raw & 255) / 255.0, float((raw >> 8) & 255) / 255.0, float((raw >> 16) & 255) / 255.0)


func _update_day_night(_delta: float) -> void:
	if not _exterior_lighting:
		return
	var uses_tes3_ini := game_id == "tes3" and morrowind_weather_ini != null \
		and bool(morrowind_weather_ini.available)
	var sunrise := float(runtime.get_gmst_float("fSunriseTime", 6.0)) if runtime != null else 6.0
	var sunset := float(runtime.get_gmst_float("fSunsetTime", 18.0)) if runtime != null else 18.0
	if uses_tes3_ini:
		sunrise = morrowind_weather_ini.sunrise_time
		sunset = morrowind_weather_ini.sunset_time
	elif game_id != "tes3" and _active_tes4_climate.has("timing"):
		var timing: PackedByteArray = _active_tes4_climate.get("timing", PackedByteArray())
		if timing.size() >= 4 and timing[1] > timing[0] and timing[3] > timing[2] \
				and timing[3] <= 24:
			sunrise = (float(timing[0]) + float(timing[1])) * 0.5
			sunset = (float(timing[2]) + float(timing[3])) * 0.5
	var daylight_span := maxf(fposmod(sunset - sunrise, 24.0), 0.1)
	var sun_phase := fposmod(game_hour - sunrise, 24.0)
	var daylight := clampf(sin(sun_phase * PI / daylight_span), 0.0, 1.0) if sun_phase <= daylight_span else 0.0
	var sun: DirectionalLight3D = $World/Sun
	var season := cos((float(game_month - 6) / 12.0) * TAU)
	sun.rotation_degrees = Vector3(-90.0 * sin(sun_phase * PI / daylight_span), -52.0 + season * 12.0, 0.0)
	var weather_sunlight := float(weather_effects.call("sunlight_multiplier"))
	sun.light_energy = 0.035 + daylight * 1.25 * weather_sunlight
	if uses_tes3_ini:
		sun.light_color = morrowind_weather_ini.color_at(_active_weather, "Sun", game_hour)
	elif game_id != "tes3" and not _active_tes4_weather.is_empty() and _sky_controller != null:
		sun.light_color = _sky_controller.tes4_color_for_time(_active_tes4_weather, 5,
			game_hour, _active_tes4_climate.get("timing", PackedByteArray()))
	else:
		var night_color := Color(0.24, 0.34, 0.58)
		var day_color := Color(1.0, 0.96, 0.88)
		var dawn_color := Color(1.0, 0.56, 0.30)
		var hours_from_sunrise := absf(fposmod(game_hour - sunrise + 12.0, 24.0) - 12.0)
		var hours_from_sunset := absf(fposmod(game_hour - sunset + 12.0, 24.0) - 12.0)
		var twilight := maxf(1.0 - smoothstep(0.0, 2.8, hours_from_sunrise),
			1.0 - smoothstep(0.0, 2.8, hours_from_sunset))
		sun.light_color = Color.WHITE.lerp(night_color, 1.0 - daylight)
		sun.light_color = sun.light_color.lerp(day_color, daylight)
		sun.light_color = sun.light_color.lerp(dawn_color, twilight * 0.72)
		if _active_weather in [2, 3, 4, 5, 6, 7, 8, 9]:
			var cloud_color := Color(0.68, 0.74, 0.82) if _active_weather not in [6, 7] else Color(0.75, 0.54, 0.40)
			sun.light_color = sun.light_color.lerp(cloud_color, (1.0 - weather_sunlight) * 0.44)
	var env: Environment = $World/Environment.environment
	env.ambient_light_energy = 0.12 + daylight * 0.82 * lerpf(weather_sunlight, 1.0, 0.32)
	if uses_tes3_ini:
		env.ambient_light_color = morrowind_weather_ini.color_at(_active_weather, "Ambient", game_hour)
	elif game_id != "tes3" and not _active_tes4_weather.is_empty() and _sky_controller != null:
		env.ambient_light_color = _sky_controller.tes4_color_for_time(_active_tes4_weather, 3,
			game_hour, _active_tes4_climate.get("timing", PackedByteArray()))
	else:
		env.ambient_light_color = Color(0.13, 0.17, 0.29).lerp(Color(0.62, 0.66, 0.70), daylight)
	sun.shadow_enabled = OS.get_name() != "Android" and daylight > 0.04
	var weather_fog := float(weather_effects.call("fog_density"))
	env.fog_enabled = weather_fog > 0.0
	if env.fog_enabled:
		if uses_tes3_ini:
			env.fog_light_color = morrowind_weather_ini.color_at(_active_weather, "Fog", game_hour)
		elif game_id != "tes3" and not _active_tes4_weather.is_empty() and _sky_controller != null:
			env.fog_light_color = _sky_controller.tes4_color_for_time(_active_tes4_weather, 1,
				game_hour, _active_tes4_climate.get("timing", PackedByteArray()))
		else:
			env.fog_light_color = Color(0.42, 0.24, 0.18) if _active_weather == 7 else Color(0.48, 0.49, 0.52)
		var fog_scale := 1.0
		if uses_tes3_ini:
			var profile: Dictionary = morrowind_weather_ini.weather_profile(_active_weather)
			var day_depth := float(profile.get("Land Fog Day Depth", 1.0))
			var night_depth := float(profile.get("Land Fog Night Depth", day_depth))
			fog_scale = 1.0 / maxf(lerpf(night_depth, day_depth, daylight), 0.1)
		env.fog_density = weather_fog * fog_scale
	if _sky_controller != null:
		_sky_controller.set_world_state(game_id, _active_weather, sun.global_transform.basis.z,
			game_hour, game_day, game_month, game_year)
		if game_id != "tes3":
			_sky_controller.set_tes4_weather_data(_active_tes4_weather, game_hour,
				_active_tes4_climate.get("timing", PackedByteArray()))


func _apply_weather_for_cell(cell_data) -> void:
	if game_id != "tes3":
		var cell := _current_cell_node()
		var environment: Dictionary = cell.get_meta("tes4_environment", {}) if cell != null else {}
		var climate: Dictionary = environment.get("climate", {})
		var region := str(climate.get("form_id", 0))
		if region != _weather_region or _world_clock.elapsed_days != _weather_day:
			_weather_region = region
			_weather_day = _world_clock.elapsed_days
			_active_tes4_climate = climate
			var choice := _choose_tes4_weather(climate.get("weather", []))
			_active_tes4_weather_id = int(choice.get("weather_id", 0))
			_active_tes4_weather = runtime.call("get_tes4_weather_data", _active_tes4_weather_id) \
				if not choice.is_empty() and runtime != null \
				and runtime.has_method("get_tes4_weather_data") else {}
		var anchor: Node3D = player if _on_foot and is_instance_valid(player) else camera
		weather_effects.call("set_weather", 0 if not _active_tes4_weather.is_empty() else -1,
			true, anchor)
		_apply_terrain_ground_cover()
		return
	var region := str(cell_data.region_name) if cell_data != null else ""
	if region != _weather_region or _world_clock.elapsed_days != _weather_day:
		_weather_region = region
		_weather_day = _world_clock.elapsed_days
		_active_weather = WeatherRules.choose_weather(
			cell_data.weather_chances if cell_data != null else PackedByteArray(), _weather_rng)
	var anchor: Node3D = player if _on_foot and is_instance_valid(player) else camera
	weather_effects.call("set_weather", _active_weather, true, anchor)
	_apply_terrain_ground_cover()


func _choose_tes4_weather(choices: Array) -> Dictionary:
	var total_weight := 0
	for choice in choices:
		if not bool(choice.get("resolved", false)) or int(choice.get("global_id", 0)) != 0:
			continue
		total_weight += maxi(0, int(choice.get("chance", 0)))
	if total_weight <= 0:
		return {}
	var roll := _weather_rng.randi_range(1, total_weight)
	for choice in choices:
		if not bool(choice.get("resolved", false)) or int(choice.get("global_id", 0)) != 0:
			continue
		roll -= maxi(0, int(choice.get("chance", 0)))
		if roll <= 0:
			return choice
	return {}


func _debug_next_weather() -> void:
	_debug_set_weather((_active_weather + 1) % WeatherRules.WEATHER_NAMES.size())


func _debug_set_weather(weather_id: int) -> void:
	if not debug_mode:
		_pause_menu.show_message("Enable Debug View to use weather testing.")
		return
	_active_weather = clampi(weather_id, 0, WeatherRules.WEATHER_NAMES.size() - 1)
	var anchor: Node3D = player if _on_foot and is_instance_valid(player) else camera
	weather_effects.call("set_weather", _active_weather, not _in_interior, anchor)
	_update_day_night(0.0)
	_apply_terrain_ground_cover()
	_pause_menu.set_debug_weather(_active_weather)
	_pause_menu.show_message("Test weather: %s" % WeatherRules.WEATHER_NAMES[_active_weather])


func _wait_game_hours(hours: float) -> void:
	if not _on_foot or runtime == null:
		_pause_menu.show_message("Wait is available while exploring the world.")
		return
	var time_scale := maxf(0.0, runtime.get_gmst_float("fTimeScale", game_time_scale))
	if time_scale <= 0.0:
		_pause_menu.show_message("The game time scale is zero, so time cannot advance.")
		return
	_advance_world_clock(maxf(hours, 0.0) * 3600.0 / time_scale)
	_pause_menu.show_message("Waited. It is now %s." % _world_clock.time_text())


func _wait_until_game_hour(target_hour: float) -> void:
	var hours := fposmod(target_hour - _world_clock.hour, 24.0)
	if hours < 0.01:
		hours = 24.0
	_wait_game_hours(hours)


func _apply_terrain_shaders() -> void:
	for water in terrain.find_children("CELL_Water", "MeshInstance3D", true, false):
		var water_mesh := water as MeshInstance3D
		if not water_mesh.has_meta("kagrenac_original_water_material"):
			water_mesh.set_meta("kagrenac_original_water_material", {
				"material": water_mesh.get_active_material(0)
			})
		var original_material: Dictionary = water_mesh.get_meta("kagrenac_original_water_material")
		if _enhanced_shaders_enabled:
			var enhanced_material := water_mesh.get_meta("kagrenac_enhanced_water_material") as ShaderMaterial
			if enhanced_material == null:
				enhanced_material = _water_material.duplicate() as ShaderMaterial
				var source_material := original_material.get("material") as StandardMaterial3D
				if source_material != null:
					var source_color := source_material.albedo_color
					enhanced_material.set_shader_parameter("water_color", source_color)
					enhanced_material.set_shader_parameter("shoreline_color", source_color.lightened(0.30))
				water_mesh.set_meta("kagrenac_enhanced_water_material", enhanced_material)
			water_mesh.material_override = enhanced_material
		else:
			water_mesh.material_override = original_material.get("material")
	_apply_terrain_ground_cover()


func _apply_terrain_ground_cover() -> void:
	var snow_amount := 0.58 if _exterior_lighting and _active_weather in [8, 9] else 0.0
	for terrain_root in terrain.get_children():
		if not terrain_root is Node3D:
			continue
		var land := terrain_root.find_child("LAND", true, false) as MeshInstance3D
		if land == null:
			land = terrain_root.find_child("Landscape", true, false) as MeshInstance3D
		if land == null:
			continue
		var material := land.get_active_material(0) as ShaderMaterial
		if material == null:
			continue
		material.set_shader_parameter("snow_strength", snow_amount)
		material.set_shader_parameter("enhanced_ground_cover", _ground_coverage_enabled)
		material.set_shader_parameter("dust_strength", 1.0 if _terrain_effects_enabled else 0.0)


func _update_player_water_state() -> void:
	if not is_instance_valid(player):
		return
	var surface_y := -INF
	if _on_foot:
		var water_nodes: Array[Node] = terrain.find_children("CELL_Water", "MeshInstance3D", true, false)
		water_nodes.append_array($World/Cells.find_children("CELL_Water", "MeshInstance3D", true, false))
		for candidate in water_nodes:
			var water := candidate as MeshInstance3D
			if water == null or not water.visible:
				continue
			var plane := water.mesh as PlaneMesh
			if plane == null:
				continue
			var relative: Vector3 = player.global_position - water.global_position
			if absf(relative.x) <= plane.size.x * 0.5 and absf(relative.z) <= plane.size.y * 0.5 \
				and water.global_position.y > player.global_position.y - 1.5:
				surface_y = maxf(surface_y, water.global_position.y)
	player.set_water_surface(surface_y)
	if _visual_effects != null:
		_visual_effects.set_underwater(player.is_underwater)
	if _touch_controls != null:
		_touch_controls.set_swimming_mode(player.is_swimming)


func _advance_world_clock(delta: float) -> void:
	if not _on_foot or _playing_video or runtime == null:
		return
	var time_scale: float = maxf(0.0, runtime.get_gmst_float("fTimeScale", game_time_scale))
	var previous_day: int = _world_clock.elapsed_days
	_world_clock.advance(delta, time_scale)
	game_hour = _world_clock.hour
	game_day = _world_clock.day
	game_month = _world_clock.month
	game_year = _world_clock.year
	if _world_clock.elapsed_days != previous_day:
		_weather_day = -1
		var active_cell := _current_cell_node()
		if _exterior_lighting and active_cell != null:
			_apply_weather_for_cell(active_cell.get_meta("tes3_cell_data", null))
	if _exterior_lighting:
		_update_day_night(0.0)
	_update_clock_hud()


func _update_clock_hud() -> void:
	if not is_instance_valid(_clock_hud):
		return
	_clock_hud_panel.visible = _hud_enabled and (_on_foot or _flying) and not _playing_video
	_clock_hud.text = _world_clock.time_text()
	_date_hud.text = _world_clock.date_text()
	var weather_id := int(weather_effects.get("weather_id"))
	if weather_id != _last_hud_weather:
		_last_hud_weather = weather_id
		_weather_icon.texture = _hud_icon_texture(14 if weather_id < 0 else clampi(weather_id, 0, 9))
		_weather_label.text = str(weather_effects.call("weather_name")).to_upper()
	var phase := 0
	var phase_name := "DAWN"
	if _world_clock.hour >= 7.0 and _world_clock.hour < 17.0:
		phase = 1
		phase_name = "DAYLIGHT"
	elif _world_clock.hour >= 17.0 and _world_clock.hour < 20.0:
		phase = 2
		phase_name = "DUSK"
	elif _world_clock.hour < 5.0 or _world_clock.hour >= 20.0:
		phase = 3
		phase_name = "NIGHT"
	if phase != _last_hud_phase:
		_last_hud_phase = phase
		var phase_icons := [12, 11, 10, 13]
		_phase_icon.texture = _hud_icon_texture(phase_icons[phase])
		_phase_label.text = phase_name


func _tes3_position_to_godot(position: Vector3) -> Vector3:
	return Vector3(position.x, position.z, -position.y) / TES3_WORLD_UNITS_PER_METER


func _on_tes3_actor_ai_action_requested(receiver: String, source_instance_id: String,
		action: Dictionary) -> void:
	_tes3_actor_ai.execute_action(receiver, source_instance_id, action)


func _begin_walk(pos: Vector3, yaw: float = _yaw, ground_snap_depth: float = 2.0,
		vertical_spawn_offset: float = 0.25) -> void:
	_on_foot = true
	_flying = false
	_free_camera_enabled = false
	player.sneaking = false
	player.active = true
	menu.visible = false
	_hud_root.visible = _hud_enabled
	_touch_controls.show()
	_set_touch_gameplay_active(true)
	title_layer.visible = false
	camera.reparent(player)
	camera.position = Vector3(0, 1.45, 0)
	camera.rotation = Vector3(_pitch, 0, 0)
	player.collision_layer = 1
	player.collision_mask = 1
	player.velocity = Vector3.ZERO
	player.global_position = pos + Vector3.UP * vertical_spawn_offset
	player.rotation = Vector3(0, yaw, 0)
	_refresh_player_character_model()
	_apply_view_mode()
	_update_magic_effect_icons()
	if ground_snap_depth > 0.0:
		call_deferred("_snap_player_to_ground", ground_snap_depth)
	else:
		call_deferred("_snap_loaded_actors_to_ground")
	_yaw = player.rotation.y
	if not _hud_enabled:
		_hide_hud_message()
	Input.mouse_mode = Input.MOUSE_MODE_CAPTURED
	_update_cell_hud()


func _snap_player_to_ground(max_drop: float = 2.0) -> void:
	if not is_instance_valid(player):
		return
	await get_tree().physics_frame
	if not is_instance_valid(player):
		return
	var actor_excludes: Array[RID] = []
	for node in get_tree().get_nodes_in_group("kagrenac_actor_collision"):
		if node is CollisionObject3D:
			actor_excludes.append(node.get_rid())
	ActorGrounding.snap_nodes_to_ground(
		[player], get_world_3d().direct_space_state, actor_excludes, maxf(0.1, max_drop), 1.5)
	if max_drop > 0.0:
		call_deferred("_snap_loaded_actors_to_ground")


func _snap_loaded_actors_to_ground() -> void:
	await get_tree().physics_frame
	var actors: Array[Node3D] = []
	var excluded: Array[RID] = []
	if is_instance_valid(player):
		excluded.append(player.get_rid())
	for node in get_tree().get_nodes_in_group("kagrenac_actor_collision"):
		if node is CollisionObject3D:
			excluded.append(node.get_rid())
	for node in get_tree().get_nodes_in_group("kagrenac_actor"):
		if node is Node3D and not node.has_meta("kagrenac_grounded"):
			actors.append(node)
	ActorGrounding.snap_nodes_to_ground(
		actors, get_world_3d().direct_space_state, excluded, 16.0, 2.5)


func _toggle_view_mode() -> void:
	_third_person_view = not _third_person_view
	_apply_view_mode()
	if is_instance_valid(_hud_root):
		_hud_root.show_notification("Third-person view." if _third_person_view else "First-person view.")


func _apply_view_mode() -> void:
	if camera == null or not _on_foot or _free_camera_enabled:
		return
	camera.position = Vector3(0.0, 1.45, 3.0) if _third_person_view else Vector3(0.0, 1.45, 0.0)
	camera.rotation = Vector3(-0.18 if _third_person_view else _pitch, 0.0, 0.0)
	if is_instance_valid(_player_character_model):
		_player_character_model.visible = _third_person_view


func _set_sneaking(enabled: bool) -> void:
	if player == null:
		return
	player.sneaking = enabled
	if is_instance_valid(_hud_root):
		_hud_root.set_sneak_state(enabled)
	if is_instance_valid(_touch_hud):
		_touch_hud.set_sneak_state(enabled)


func _refresh_player_character_model() -> void:
	if is_instance_valid(_player_character_model):
		_player_character_model.queue_free()
		_player_character_model = null
	if game_id != "tes3" or player == null or runtime == null \
			or not runtime.has_method("build_tes3_player_preview"):
		return
	var race_id := str(player.get_meta("character_race", ""))
	if race_id.is_empty():
		return
	_player_character_model = runtime.call("build_tes3_player_preview", race_id,
		bool(player.get_meta("character_female", false))) as Node3D
	if _player_character_model != null:
		player.add_child(_player_character_model)
		_apply_view_mode()


func _contains_cell_case_insensitive(cells: PackedStringArray, wanted: String) -> bool:
	for cell_name in cells:
		if cell_name.nocasecmp_to(wanted) == 0:
			return true
	return false


func _on_touch_look(delta: Vector2) -> void:
	if not _on_foot or get_tree().paused:
		return
	_yaw -= delta.x * 0.003
	_pitch = clampf(_pitch - delta.y * 0.003, -1.45, 1.45)
	if _free_camera_enabled:
		camera.global_rotation = Vector3(_pitch, _yaw, 0.0)
	else:
		player.rotation = Vector3(0, _yaw, 0)
		camera.rotation = Vector3(_pitch, 0, 0)


func _update_controller_look(delta: float) -> void:
	if not _on_foot or _playing_video or (_options_layer != null and _options_layer.visible):
		return
	var joypads := Input.get_connected_joypads()
	if joypads.is_empty():
		return
	var joypad := joypads[0]
	var look := Vector2(Input.get_joy_axis(joypad, JOY_AXIS_RIGHT_X),
		Input.get_joy_axis(joypad, JOY_AXIS_RIGHT_Y))
	var magnitude := look.length()
	if magnitude <= 0.18:
		return
	look = look.normalized() * minf(1.0, (magnitude - 0.18) / 0.82)
	_on_touch_look(look * delta * 3.0)


func _on_touch_movement(value: Vector2) -> void:
	_touch_move = value
	if player != null:
		player.set_touch_movement(value if not _free_camera_enabled else Vector2.ZERO)


func _build_player() -> void:
	player = PlayerController.new()
	player.name = "Player"
	player.configure(runtime, camera)
	player.footstep_requested.connect(Callable(runtime, "play_footstep"))
	player.attack_requested.connect(func() -> void:
		if is_instance_valid(_hud_root): _hud_root.show_notification("Attack received. Equipped-weapon combat is not implemented yet.")
	)
	player.cast_requested.connect(func() -> void:
		if is_instance_valid(_hud_root): _hud_root.show_notification("Cast received. Spell and enchantment effects are not implemented yet.")
	)
	player.health_changed.connect(func(current: float, _previous: float) -> void:
		if _on_foot and is_instance_valid(_hud_root):
			_hud_root.notify_health_update(current, player.max_health)
	)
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
	video_layer.process_mode = Node.PROCESS_MODE_PAUSABLE
	video_layer.visible = false
	video_layer.layer = 20
	var backdrop := ColorRect.new()
	backdrop.color = Color(0, 0, 0, 1)
	backdrop.set_anchors_preset(Control.PRESET_FULL_RECT)
	var video_view := Control.new()
	video_view.set_anchors_preset(Control.PRESET_FULL_RECT)
	video_view.clip_contents = true
	video_player = VideoStreamPlayer.new()
	video_player.set_anchors_preset(Control.PRESET_FULL_RECT)
	video_player.expand = true
	video_player.modulate.a = 0.0
	video_player.mouse_filter = Control.MOUSE_FILTER_IGNORE
	video_player.finished.connect(_skip_video)
	_native_bik_audio_player = AudioStreamPlayer.new()
	_native_bik_audio_player.process_mode = Node.PROCESS_MODE_ALWAYS
	add_child(_native_bik_audio_player)
	video_art = _make_video_art()
	video_view.add_child(video_player)
	video_view.add_child(video_art)
	var skip := Label.new()
	skip.text = "Tap or hold, Enter, Esc, or controller Start skips"
	skip.set_anchors_preset(Control.PRESET_BOTTOM_WIDE)
	skip.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	skip.offset_top = -36
	video_layer.add_child(backdrop)
	video_layer.add_child(video_view)
	video_layer.add_child(skip)
	add_child(video_layer)


func _build_title() -> void:
	title_layer = CanvasLayer.new()
	title_layer.process_mode = Node.PROCESS_MODE_PAUSABLE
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
	menu_art.texture = SPLASH_TEXTURE
	menu_player = VideoStreamPlayer.new()
	menu_player.set_anchors_preset(Control.PRESET_FULL_RECT)
	menu_player.expand = true
	menu_player.modulate.a = 0.0
	menu_player.mouse_filter = Control.MOUSE_FILTER_IGNORE
	menu_player.finished.connect(_advance_menu_video)
	menu_video_art = _make_video_art()
	_title_menu = TitleMenu.new()
	_title_menu.new_game_requested.connect(_new_game)
	_title_menu.load_game_requested.connect(_open_save_launcher)
	_title_menu.options_requested.connect(_open_options)
	_title_menu.credits_requested.connect(_play_credits)
	_title_menu.return_requested.connect(func() -> void:
		menu_player.stop()
		title_layer.hide()
		menu.show()
		menu.start_button.grab_focus()
	)
	title_layer.add_child(backdrop)
	title_layer.add_child(menu_art)
	title_layer.add_child(menu_player)
	title_layer.add_child(menu_video_art)
	title_layer.add_child(_title_menu)
	add_child(title_layer)
	title_status = _title_menu.status


func _build_options() -> void:
	_options_layer = CanvasLayer.new()
	_options_layer.layer = 16
	_options_layer.hide()
	var shade := ColorRect.new()
	shade.color = Color(0.02, 0.018, 0.014, 0.73)
	shade.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_options_layer.add_child(shade)
	_options_menu = OptionsMenu.new()
	_options_menu.save_requested.connect(_save_options)
	_options_menu.preview_requested.connect(_preview_options)
	_options_menu.back_requested.connect(_close_options)
	_options_layer.add_child(_options_menu)
	add_child(_options_layer)


func _build_pause_menu() -> void:
	_pause_menu = PauseMenu.new()
	_pause_menu.resume_requested.connect(_resume_game)
	_pause_menu.new_game_requested.connect(_pause_new_game)
	_pause_menu.save_game_requested.connect(_pause_save_game)
	_pause_menu.load_game_requested.connect(_pause_load_game)
	_pause_menu.inventory_requested.connect(func(): _open_gameplay_screen("Inventory"))
	_pause_menu.player_requested.connect(func(): _open_gameplay_screen("Player"))
	_pause_menu.spells_requested.connect(func(): _open_gameplay_screen("Spells"))
	_pause_menu.main_menu_requested.connect(_pause_main_menu)
	_pause_menu.launcher_requested.connect(_pause_launcher)
	_pause_menu.options_requested.connect(_open_options)
	_pause_menu.debug_markers_requested.connect(_toggle_debug_mode)
	_pause_menu.free_camera_requested.connect(_pause_toggle_free_camera)
	_pause_menu.hud_toggle_requested.connect(_pause_toggle_hud)
	_pause_menu.bake_cell_requested.connect(_bake_current_cell_scene)
	_pause_menu.debug_weather_requested.connect(_debug_next_weather)
	_pause_menu.debug_weather_selected.connect(_debug_set_weather)
	_pause_menu.wait_requested.connect(_wait_game_hours)
	_pause_menu.wait_until_time_requested.connect(_wait_until_game_hour)
	_pause_menu.quit_requested.connect(quit_game)
	add_child(_pause_menu)


func _build_touch_controls() -> void:
	_touch_controls = TouchControls.new()
	_touch_controls.movement_changed.connect(_on_touch_movement)
	_touch_controls.look_changed.connect(_on_touch_look)
	_touch_controls.jump_pressed.connect(func() -> void: player.set_touch_jump(true))
	_touch_controls.jump_released.connect(func() -> void: player.set_touch_jump(false))
	_touch_controls.dive_pressed.connect(func() -> void: player.touch_dive = true)
	_touch_controls.dive_released.connect(func() -> void: player.touch_dive = false)
	_touch_controls.use_pressed.connect(_try_use)
	_touch_controls.attack_pressed.connect(player.request_attack)
	_touch_controls.cast_pressed.connect(player.request_cast)
	_touch_controls.debug_pressed.connect(_toggle_debug_mode)
	_touch_controls.unlock_pressed.connect(_debug_unlock_target)
	_touch_controls.free_camera_exit_requested.connect(func() -> void: _set_free_camera(false))
	_touch_controls.free_camera_vertical_changed.connect(func(value: float) -> void: _touch_free_vertical = value)
	add_child(_touch_controls)
	_touch_controls.set_free_camera_mode(_free_camera_enabled)
	_touch_controls.set_debug_mode(debug_mode)
	_touch_hud = TouchHudScene.instantiate() as GodowindTouchHUD
	_touch_hud.pause_requested.connect(_open_pause_menu)
	_touch_hud.inventory_requested.connect(func(): _open_gameplay_screen("Inventory"))
	_touch_hud.player_requested.connect(func(): _open_gameplay_screen("Player"))
	_touch_hud.spells_requested.connect(func(): _open_gameplay_screen("Spells"))
	_touch_hud.journal_requested.connect(_open_journal)
	_touch_hud.view_mode_requested.connect(_toggle_view_mode)
	_touch_hud.sneak_toggle_requested.connect(func() -> void:
		if _on_foot and not _free_camera_enabled:
			_set_sneaking(not player.sneaking)
	)
	add_child(_touch_hud)


func _set_touch_gameplay_active(active: bool) -> void:
	if _touch_controls != null:
		_touch_controls.set_gameplay_active(active)
	if _touch_hud != null:
		_touch_hud.set_gameplay_active(active and _hud_enabled and not _free_camera_enabled)


func _build_hud() -> void:
	_hud_root = HudScene.instantiate() as GodowindHUD
	if _hud_root == null:
		push_error("Could not instantiate the HUD scene.")
		return
	_hud_root.process_mode = Node.PROCESS_MODE_PAUSABLE
	_hud_root.sneak_toggle_requested.connect(func() -> void:
		if _on_foot and not _free_camera_enabled:
			_set_sneaking(not player.sneaking)
	)
	add_child(_hud_root)
	_minimap = _hud_root.minimap
	_minimap.map_requested.connect(_toggle_world_map)
	if _touch_controls != null:
		_touch_controls.set_map_control(_minimap)
	if OS.has_feature("mobile") or DisplayServer.is_touchscreen_available():
		_hud_root.apply_touch_layout()
	_world_map = WorldMapScene.instantiate() as GodowindWorldMap
	_world_map.layer = 30
	_world_map.hide()
	add_child(_world_map)
	_world_map.close_requested.connect(_close_world_map)
	_build_gameplay_screens()
	_update_magic_effect_icons()


func _update_magic_effect_icons() -> void:
	if not is_instance_valid(_hud_root) or player == null or runtime == null \
			or not runtime.has_method("get_tes3_spell_icons"):
		return
	var power_ids: PackedStringArray = []
	for power_id in player.get_meta("character_power_ids", []):
		power_ids.append(str(power_id))
	_hud_root.set_magic_icons(runtime.call("get_tes3_spell_icons", power_ids), runtime)
	_hud_root.set_sneak_state(player.sneaking)
	hud = _hud_root.location_label
	hud.visible = false
	hud.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
	_cell_hud_panel = _hud_root.location_card
	_clock_hud_panel = _hud_root.world_status_card
	_phase_icon = _hud_root.day_night_icon
	_phase_label = _hud_root.phase_label
	_clock_hud = _hud_root.clock_label
	_date_hud = _hud_root.date_label
	_weather_icon = _hud_root.weather_icon
	_weather_label = _hud_root.weather_label
	debug_hud = _hud_root.debug_label
	_inspection_hud = InspectionHud.new()
	_inspection_hud.process_mode = Node.PROCESS_MODE_PAUSABLE
	add_child(_inspection_hud)
	_update_clock_hud()


func _hud_icon_texture(icon_index: int) -> AtlasTexture:
	var icon := AtlasTexture.new()
	icon.atlas = _hud_icon_atlas
	icon.region = Rect2((icon_index % 6) * 160, int(icon_index / 6) * 160, 160, 160)
	return icon


func _on_runtime_load_progress(phase: String, item: String, current: int, total: int) -> void:
	if not loading.visible:
		return
	loading.set_status(phase, current, total, item)


func _current_cell_node() -> Node3D:
	if _in_interior:
		for cell in $World/Cells.get_children():
			if cell is Node3D and cell.has_meta("kagrenac_cell"):
				return cell
		return null
	if not _on_foot:
		return _active_terrain_cell(center_x, center_y)
	var grid := _current_exterior_grid()
	return _active_terrain_cell(grid.x, grid.y)


func _update_cell_hud() -> void:
	if not is_instance_valid(hud):
		return
	var cell := _current_cell_node() if _on_foot or not terrain.get_children().is_empty() else null
	debug_hud.visible = _hud_enabled and debug_mode and cell != null and not title_layer.visible and not _playing_video
	if not _hud_enabled or not _on_foot:
		_hide_hud_message()
		if not _on_foot:
			_hud_cell_key = ""
	else:
		var cell_key := "Resolving cell…"
		var region_name := ""
		if cell != null:
			cell_key = str(cell.get_meta("kagrenac_cell", cell.name))
			if not _in_interior:
				cell_key += " (%d, %d)" % [
					int(cell.get_meta("kagrenac_grid_x", 0)), int(cell.get_meta("kagrenac_grid_y", 0))]
			var cell_data = cell.get_meta("tes3_cell_data", null)
			if cell_data != null:
				region_name = str(cell_data.region_name).strip_edges()
		var location_identity := cell_key + "|" + region_name
		if location_identity != _hud_cell_key:
			_hud_cell_key = location_identity
			var location_text := cell_key
			if not region_name.is_empty():
				location_text += " · " + region_name
			if cell != null:
				_show_hud_message(location_text, 4.0)
	if debug_hud.visible:
		_debug_hud_clock -= get_process_delta_time()
		if _debug_hud_clock <= 0.0:
			_debug_hud_clock = 0.5
			debug_hud.text = _build_debug_hud(cell)


func _show_hud_message(message: String, duration: float = 4.0) -> void:
	if not _hud_enabled or not is_instance_valid(hud):
		return
	hud.text = message
	hud.visible = true
	if is_instance_valid(_hud_root):
		_hud_root.show_location_notice(message, duration)


func _hide_hud_message() -> void:
	if is_instance_valid(hud):
		hud.visible = false
	if is_instance_valid(_hud_root):
		_hud_root.hide_location_notice()


func _build_debug_hud(cell: Node3D) -> String:
	var mesh_nodes := cell.find_children("*", "MeshInstance3D", true, false)
	var mesh_count := 0
	var visible_mesh_count := 0
	var surface_count := 0
	var textured_surface_count := 0
	var missing_mesh_count := 0
	for mesh_node in mesh_nodes:
		if not mesh_node is MeshInstance3D:
			continue
		var mesh_instance := mesh_node as MeshInstance3D
		if mesh_instance.mesh == null:
			continue
		mesh_count += 1
		var mesh_surfaces := mesh_instance.mesh.get_surface_count()
		surface_count += mesh_surfaces
		for surface_index in mesh_surfaces:
			var surface_material := mesh_instance.get_active_material(surface_index)
			if surface_material is BaseMaterial3D and (surface_material as BaseMaterial3D).albedo_texture != null:
				textured_surface_count += 1
		if mesh_instance.is_visible_in_tree():
			visible_mesh_count += 1
		if mesh_instance.has_meta("kagrenac_missing_mesh"):
			missing_mesh_count += 1
	var environment: Environment = $World/Environment.environment
	var sun: DirectionalLight3D = $World/Sun
	var lines := PackedStringArray([
		"Debug HUD · F3 or Dbg to hide",
		"CELL: %s  |  Position: %s" % [str(cell.get_meta("kagrenac_cell", cell.name)), (player.global_position if _on_foot else camera.global_position)],
		"Render: %s | FPS: %d" % [str(ProjectSettings.get_setting("rendering/renderer/rendering_method", "unknown")), Engine.get_frames_per_second()],
		"Meshes: %d nodes / %d visible / %d surfaces / %d textured / %d missing" % [mesh_count, visible_mesh_count, surface_count, textured_surface_count, missing_mesh_count],
		"Lighting: ambient %s × %.2f | sun %s × %.2f | fog %s" % [environment.ambient_light_color, environment.ambient_light_energy, str(sun.visible), sun.light_energy, str(environment.fog_enabled)],
	])
	var diagnostics := PackedStringArray()
	for root_node in [$World/Cells, terrain]:
		for cell_root in root_node.find_children("*", "Node3D", true, false):
			if not cell_root.has_meta("kagrenac_missing_assets"):
				continue
			for entry in cell_root.get_meta("kagrenac_missing_assets", PackedStringArray()):
				var message := "%s: %s" % [str(cell_root.get_meta("kagrenac_cell", cell_root.name)), str(entry)]
				if not diagnostics.has(message):
					diagnostics.append(message)
	lines.append("Missing assets: %d" % diagnostics.size())
	for index in mini(diagnostics.size(), 16):
		lines.append("  " + diagnostics[index])
	if diagnostics.size() > 16:
		lines.append("  ... and %d more; see Godot Output" % (diagnostics.size() - 16))
	return "\n".join(lines)


func _sync_look_from_camera() -> void:
	_yaw = camera.global_rotation.y
	_pitch = camera.global_rotation.x


func _input(event: InputEvent) -> void:
	if _playing_video:
		var skip_pressed := event.is_action_pressed("ui_cancel") or event.is_action_pressed("ui_accept")
		if event is InputEventScreenTouch:
			skip_pressed = (event as InputEventScreenTouch).pressed
		elif event is InputEventMouseButton:
			var mouse_event := event as InputEventMouseButton
			skip_pressed = mouse_event.pressed and mouse_event.button_index == MOUSE_BUTTON_LEFT
		elif event is InputEventJoypadButton:
			var joy_event := event as InputEventJoypadButton
			skip_pressed = joy_event.pressed and joy_event.button_index == JOY_BUTTON_START
		if skip_pressed:
			_skip_video()
			get_viewport().set_input_as_handled()
			return
	if is_instance_valid(_journal_window) and _journal_window.visible:
		if event.is_action_pressed("ui_cancel") or (event is InputEventKey \
				and event.pressed and not event.echo and event.keycode == KEY_J):
			_close_journal()
			get_viewport().set_input_as_handled()
		return
	if _is_pause_event(event):
		if _gameplay_screens != null and _gameplay_screens.visible:
			_close_gameplay_screen()
		elif _world_map != null and _world_map.visible:
			_close_world_map()
		elif _options_layer != null and _options_layer.visible:
			_close_options()
		elif _pause_menu.visible:
			_resume_game()
		elif _on_foot or _flying:
			_open_pause_menu()
		get_viewport().set_input_as_handled()
		return
	if _options_layer != null and _options_layer.visible and event.is_action_pressed("ui_cancel"):
		_close_options()
		get_viewport().set_input_as_handled()
		return
	if runtime != null and event is InputEventKey and event.pressed and not event.echo and event.keycode == KEY_F3:
		_toggle_debug_mode()
		get_viewport().set_input_as_handled()
		return


func _toggle_debug_mode() -> void:
	debug_mode = not debug_mode
	# Godot's engine collision overlay is independent of CollisionShape3D.visible.
	# Keep it in sync with the game's Debug View so editor collision proxies do
	# not appear during normal play.
	get_tree().debug_collisions_hint = debug_mode
	if _touch_controls != null:
		_touch_controls.set_debug_mode(debug_mode)
	if runtime != null:
		runtime.set_debug_mode(debug_mode)
	_debug_hud_clock = 0.0
	_update_cell_hud()
	if _pause_menu != null:
		_pause_menu.set_debug_controls(debug_mode, _free_camera_enabled, _hud_enabled)


func _toggle_world_map() -> void:
	if _world_map == null:
		push_error("The world map scene is unavailable.")
		return
	if _world_map.visible:
		_close_world_map()
		return
	if not _on_foot or _in_interior or _free_camera_enabled or get_tree().paused \
			or (_pause_menu != null and _pause_menu.visible) \
			or (_options_layer != null and _options_layer.visible):
		return
	if runtime == null or not runtime.has_method("list_exterior_cells"):
		status_label.text = "World map data is unavailable in this runtime build."
		return
	if runtime.has_method("get_exterior_map_data"):
		_world_map.set_world_map_data(runtime.get_exterior_map_data(), player.global_position, _world_cell_size_meters())
	else:
		_world_map.set_map_data(runtime.list_exterior_cells(), player.global_position, _world_cell_size_meters())
	_world_map.set_paper_map_path(str(_settings.get("paper_map_path", "")))
	_hud_root.hide()
	_set_touch_gameplay_active(false)
	_world_map.show()
	_world_map.focus_close_button()
	get_tree().paused = true
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE


func _close_world_map() -> void:
	if _world_map == null or not _world_map.visible:
		return
	_world_map.hide()
	_hud_root.visible = _hud_enabled
	var paper_map_path := _world_map.paper_map_path()
	if not paper_map_path.is_empty():
		_settings["paper_map_path"] = paper_map_path
		Loader.save_settings(_settings)
	get_tree().paused = false
	Input.mouse_mode = Input.MOUSE_MODE_CAPTURED
	_set_touch_gameplay_active(_on_foot and not _free_camera_enabled)


func _build_gameplay_screens() -> void:
	_gameplay_screens = GameplayScreens.new()
	_gameplay_screens.name = "GameplayScreens"
	_gameplay_screens.closed.connect(_close_gameplay_screen)
	_gameplay_screens.inventory_transfer_requested.connect(_transfer_inventory_item)
	_gameplay_screens.inventory_equipment_requested.connect(_set_inventory_equipped)
	add_child(_gameplay_screens)


func _open_journal() -> void:
	if game_id != "tes3" or not is_instance_valid(runtime) \
			or not runtime.has_method("get_tes3_quest_catalog"):
		return
	if _tes3_script_runtime == null or not _on_foot or _playing_video \
			or _free_camera_enabled or get_tree().paused or is_instance_valid(_journal_window):
		return
	_journal_window = JournalWindowScene.instantiate() as GodowindJournalWindow
	_journal_window.closed.connect(_close_journal)
	add_child(_journal_window)
	var catalog: Array = runtime.call("get_tes3_quest_catalog")
	_journal_window.open_entries(_tes3_script_runtime.journal_history(catalog))
	_set_touch_gameplay_active(false)
	if player != null:
		player.active = false
	if is_instance_valid(_hud_root):
		_hud_root.hide()
	get_tree().paused = true
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE


func _close_journal() -> void:
	if not is_instance_valid(_journal_window):
		return
	var window := _journal_window
	_journal_window = null
	window.queue_free()
	get_tree().paused = false
	if player != null:
		player.active = true
	if is_instance_valid(_hud_root):
		_hud_root.visible = _hud_enabled
	_set_touch_gameplay_active(_on_foot and not _free_camera_enabled)
	Input.mouse_mode = Input.MOUSE_MODE_CAPTURED


func _open_gameplay_screen(page: String) -> void:
	if _gameplay_screens == null or not _on_foot or _playing_video or _free_camera_enabled:
		return
	if _world_map != null and _world_map.visible:
		return
	_gameplay_screen_from_pause = get_tree().paused and _pause_menu != null and _pause_menu.visible
	if get_tree().paused and not _gameplay_screen_from_pause:
		return
	if _gameplay_screen_from_pause:
		_pause_menu.hide()
	_set_touch_gameplay_active(false)
	if player != null:
		player.active = false
	_hud_root.hide()
	var inventory_items: Array = _opened_inventory
	if _opened_inventory_owner.is_empty() and is_instance_valid(runtime) \
			and runtime.has_method("get_tes3_player_inventory"):
		inventory_items = runtime.call("get_tes3_player_inventory")
	elif not _opened_inventory_key.is_empty() and is_instance_valid(runtime) \
			and runtime.has_method("get_tes3_container_inventory"):
		inventory_items = runtime.call("get_tes3_container_inventory", _opened_inventory_key)
	var profile := {
		"character_name": str(player.get_meta("character_name", "Player")) if player != null else "Player",
		"race_id": str(player.get_meta("character_race", "")) if player != null else "",
		"female": bool(player.get_meta("character_female", false)) if player != null else false,
		"race_name": str(player.get_meta("character_race_name", "")) if player != null else "",
		"class_name": str(player.get_meta("character_class_name", "")) if player != null else "",
		"birthsign_name": str(player.get_meta("character_birthsign_name", "")) if player != null else "",
		"location": hud.text,
		"time": _world_clock.time_text(),
		"date": _world_clock.date_text(),
		"weather": str(weather_effects.call("weather_name")),
		"level": player.level if player != null else 1,
		"health": player.health if player != null else 0.0,
		"magicka": player.magicka if player != null else 0.0,
		"fatigue": player.fatigue if player != null else 0.0,
		"attributes": player.attributes if player != null else {},
		"skills": player.skills if player != null else {},
		"inventory": inventory_items,
		"equipment": runtime.call("get_tes3_equipment") if game_id == "tes3" \
			and is_instance_valid(runtime) and runtime.has_method("get_tes3_equipment") else [],
		"inventory_owner": _opened_inventory_owner,
		"inventory_key": _opened_inventory_key,
		"inventory_owned_by_other": _opened_inventory_owned_by_other,
		"debug_view": debug_mode,
	}
	_gameplay_screens.open(page, profile, runtime)
	if page == "Inventory":
		_opened_inventory = []
		_opened_inventory_owner = ""
	get_tree().paused = true
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE


func _close_gameplay_screen() -> void:
	if _gameplay_screens == null or not _gameplay_screens.visible:
		return
	_gameplay_screens.hide()
	_opened_inventory = []
	_opened_inventory_owner = ""
	_opened_inventory_key = ""
	_opened_inventory_owned_by_other = false
	if _gameplay_screen_from_pause:
		_gameplay_screen_from_pause = false
		_hud_root.hide()
		_pause_menu.open(_pause_debug_text())
		_pause_menu.set_debug_controls(debug_mode, _free_camera_enabled, _hud_enabled)
		_pause_menu.set_debug_weather(_active_weather)
		get_tree().paused = true
		Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
		return
	get_tree().paused = false
	_hud_root.visible = _hud_enabled
	if _on_foot and player != null:
		player.active = true
	_set_touch_gameplay_active(_on_foot and not _free_camera_enabled)


func _transfer_inventory_item(item_id: String, count: int, take_from_container: bool) -> void:
	if _opened_inventory_key.is_empty() or runtime == null \
			or not runtime.has_method("transfer_tes3_container_item"):
		_gameplay_screens.update_inventory(_opened_inventory,
			"This inventory cannot be changed in the current runtime.")
		return
	var result: Dictionary = runtime.call("transfer_tes3_container_item",
		_opened_inventory_key, item_id, count, take_from_container)
	var current_inventory: Array = runtime.call(
		"get_tes3_container_inventory", _opened_inventory_key)
	if not bool(result.get("ok", false)):
		_gameplay_screens.update_inventory(current_inventory,
			str(result.get("error", "Item transfer failed.")))
		return
	_opened_inventory = result.get("container_inventory", current_inventory)
	if take_from_container:
		var item_script_id := str(result.get("item_script_id", ""))
		if not item_script_id.is_empty():
			_dispatch_inventory_item_script(item_script_id, item_id)
	_gameplay_screens.update_inventory(_opened_inventory,
		"Moved %d × %s." % [count, item_id])
	if OS.has_feature("mobile") or DisplayServer.is_touchscreen_available():
		Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
	else:
		Input.mouse_mode = Input.MOUSE_MODE_CAPTURED


func _set_inventory_equipped(item_id: String, equipped: bool) -> void:
	if not is_instance_valid(runtime) or not runtime.has_method("set_tes3_item_equipped"):
		_gameplay_screens.update_inventory(_opened_inventory, "Equipment is unavailable in this runtime.")
		return
	var result: Dictionary = runtime.call("set_tes3_item_equipped", item_id, equipped)
	if not bool(result.get("ok", false)):
		_gameplay_screens.update_inventory(runtime.call("get_tes3_player_inventory"),
			str(result.get("error", "Equipment change failed.")))
		return
	_opened_inventory = result.get("player_inventory", runtime.call("get_tes3_player_inventory"))
	_gameplay_screens.update_inventory(_opened_inventory,
		"Equipped." if equipped else "Unequipped.")
	_gameplay_screens.update_equipment(result.get("equipment", runtime.call("get_tes3_equipment")))
	_refresh_player_character_model()


func _quick_loot_container(detail: Dictionary) -> void:
	var container_key := str(detail.get("container_key", ""))
	if container_key.is_empty() or runtime == null \
			or not runtime.has_method("quick_loot_tes3_container"):
		return
	var result: Dictionary = runtime.call("quick_loot_tes3_container", container_key)
	if not bool(result.get("ok", false)):
		push_warning("Quick loot failed: %s" % str(result.get("error", "Unknown error")))
		return
	var count := int(result.get("transferred_count", 0))
	for item_script_value in result.get("item_scripts", []):
		if not item_script_value is Dictionary:
			continue
		var item_script: Dictionary = item_script_value
		_dispatch_inventory_item_script(str(item_script.get("script_id", "")),
			str(item_script.get("item_id", "")))
	if is_instance_valid(_hud_root):
		if count == 0:
			_hud_root.show_notification("Nothing to take.")
		else:
			_hud_root.show_notification("Took %d item%s." % [count, "" if count == 1 else "s"])


func _dispatch_inventory_item_script(script_id: String, item_id: String) -> void:
	if script_id.is_empty() or item_id.is_empty():
		return
	_tes3_script_runtime.dispatch(runtime, script_id, "OnPCAdd",
		"player_inventory::" + item_id.to_lower(),
		_gameplay_screens != null and _gameplay_screens.visible)


func _take_world_item(target: CollisionObject3D, detail: Dictionary) -> void:
	if runtime == null or not runtime.has_method("take_tes3_world_item"):
		return
	var result: Dictionary = runtime.call("take_tes3_world_item",
		str(detail.get("reference_key", "")), str(detail.get("id", "")))
	if not bool(result.get("ok", false)):
		push_warning("Item pickup failed: %s" % str(result.get("error", "Unknown error")))
		return
	var pickup_node := target.get_meta("kagrenac_pickup_node", null) as Node3D
	if pickup_node != null and is_instance_valid(pickup_node):
		pickup_node.queue_free()
	if is_instance_valid(target):
		target.queue_free()
	if is_instance_valid(_hud_root):
		_hud_root.show_notification("Picked up %s." % str(detail.get("name", detail.get("id", "item"))))
	var item_script_id := str(result.get("item_script_id", ""))
	if not item_script_id.is_empty():
		_tes3_script_runtime.dispatch(runtime, item_script_id, "OnPCAdd",
			"player_inventory::" + str(detail.get("id", "")).to_lower(),
			_gameplay_screens != null and _gameplay_screens.visible)


func _unhandled_input(event: InputEvent) -> void:
	if is_instance_valid(_journal_window) and _journal_window.visible:
		return
	if _options_layer != null and _options_layer.visible:
		return
	if event is InputEventJoypadButton:
		var joy_button := event as InputEventJoypadButton
		if joy_button.button_index == JOY_BUTTON_B:
			if joy_button.pressed and _on_foot and not _free_camera_enabled:
				player.set_touch_jump(true)
			elif not joy_button.pressed and player != null:
				player.set_touch_jump(false)
			get_viewport().set_input_as_handled()
			return
		if joy_button.pressed and _on_foot and not get_tree().paused:
			match joy_button.button_index:
				JOY_BUTTON_A:
					if not _free_camera_enabled: _try_use()
				JOY_BUTTON_Y:
					_open_gameplay_screen("Inventory")
				JOY_BUTTON_X:
					_open_gameplay_screen("Player")
				JOY_BUTTON_BACK:
					_toggle_world_map()
				JOY_BUTTON_RIGHT_STICK:
					_toggle_debug_mode()
				_:
					return
			get_viewport().set_input_as_handled()
			return
	if _world_map != null and _world_map.visible:
		if (event is InputEventKey and event.pressed and not event.echo and event.keycode == KEY_M) \
				or (event is InputEventJoypadButton and event.pressed \
				and event.button_index == JOY_BUTTON_BACK):
			_close_world_map()
			get_viewport().set_input_as_handled()
		return
	if event is InputEventKey and event.pressed and not event.echo and event.keycode == KEY_J \
			and _on_foot and game_id == "tes3" and not _free_camera_enabled \
			and not get_tree().paused and not _pause_menu.visible:
		_open_journal()
		get_viewport().set_input_as_handled()
		return
	if event is InputEventKey and event.pressed and not event.echo and event.keycode == KEY_M \
			and _on_foot and not _in_interior and not _free_camera_enabled \
			and not get_tree().paused and not _pause_menu.visible:
		_toggle_world_map()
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
	if DoorActivator.is_unlock_key(event, debug_mode, _on_foot and not _free_camera_enabled):
		_debug_unlock_target()
		get_viewport().set_input_as_handled()
		return
	if _on_foot and not _free_camera_enabled and event is InputEventKey and event.pressed and event.keycode in [KEY_E, KEY_F] and not event.echo:
		_try_use()
		get_viewport().set_input_as_handled()
		return
	if _on_foot and not _free_camera_enabled and event is InputEventKey and event.pressed and not event.echo and event.keycode == KEY_CTRL:
		_set_sneaking(not player.sneaking)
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
	elif event is InputEventMouseMotion and (_free_camera_enabled or _flying or (_on_foot and Input.mouse_mode == Input.MOUSE_MODE_CAPTURED)):
		_yaw -= event.relative.x * 0.0025
		_pitch = clampf(_pitch - event.relative.y * 0.0025, -1.45, 1.45)
		if _on_foot and not _free_camera_enabled:
			player.rotation = Vector3(0, _yaw, 0)
			camera.rotation = Vector3(_pitch, 0, 0)
		else:
			camera.global_rotation = Vector3(_pitch, _yaw, 0.0)
	elif event is InputEventKey and event.pressed and event.keycode == KEY_ESCAPE and _flying:
		_flying = false
		Input.mouse_mode = Input.MOUSE_MODE_VISIBLE


func _process(delta: float) -> void:
	_process_native_bik(delta)
	_update_video_texture(video_player, video_art)
	_update_video_texture(menu_player, menu_video_art)
	if _visual_effects != null:
		_visual_effects.set_gameplay_active(_on_foot)
	if _touch_controls != null:
		var touch_active := _on_foot and not get_tree().paused \
			and (_options_layer == null or not _options_layer.visible)
		_set_touch_gameplay_active(touch_active)
		_touch_controls.set_free_camera_mode(_free_camera_enabled)
		if not touch_active and player != null:
			player.set_touch_movement(Vector2.ZERO)
			player.set_touch_jump(false)
			_touch_move = Vector2.ZERO
			_touch_free_vertical = 0.0
	_update_minimap(delta)
	if get_tree().paused:
		return
	_water_state_timer -= delta
	if _water_state_timer <= 0.0:
		_water_state_timer = 0.2
		_update_player_water_state()
	_update_controller_look(delta)
	_update_light_effects(delta)
	_update_cell_hud()
	_update_actor_greetings(delta)
	if not _in_interior and _on_foot:
		var grid := _current_exterior_grid()
		var grid_x := grid.x
		var grid_y := grid.y
		if _streamed_grid != grid and not _streaming_grid:
			_stream_exterior_grid(grid_x, grid_y)
	_advance_world_clock(delta)
	if game_id == "tes3" and _on_foot and runtime != null and player != null:
		_tes3_script_runtime.tick_references(runtime, player, delta,
			_gameplay_screens != null and _gameplay_screens.visible, false, _world_clock.hour)
	if (_on_foot and not _free_camera_enabled) or _playing_video or (_options_layer != null and _options_layer.visible):
		return
	var focus := get_viewport().gui_get_focus_owner()
	if focus is LineEdit:
		return
	var wish := Vector3.ZERO
	var cam_basis := camera.global_transform.basis
	wish += cam_basis.x * _touch_move.x + cam_basis.z * _touch_move.y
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
	wish += Vector3.UP * _touch_free_vertical
	if wish.length_squared() < 0.0001:
		return
	var speed := _fly_speed * (4.0 if Input.is_physical_key_pressed(KEY_SHIFT) else 1.0)
	camera.global_position += wish.normalized() * speed * delta


func _update_minimap(delta: float) -> void:
	if _world_map != null and _on_foot and not _in_interior:
		_world_map.record_explored(player.global_position)
	if _minimap == null:
		return
	var should_show := _hud_enabled and _on_foot and not _playing_video
	_minimap.visible = should_show
	if not should_show:
		_minimap_clock = 0.0
		return
	_minimap_clock -= delta
	if _minimap_clock > 0.0:
		return
	_minimap_clock = 0.2
	if _in_interior:
		_minimap.update_interior(player.global_position, player.global_rotation.y,
			get_viewport().world_3d, _interior_north_direction(), _loaded_door_pois())
	else:
		_minimap.update_map(player.global_position, player.global_rotation.y,
			_loaded_exterior_grids(), _loaded_door_pois(), get_viewport().world_3d, _world_cell_size_meters())


func _interior_north_direction() -> Vector3:
	for cell in _loaded_cell_nodes():
		for node in cell.find_children("*", "Node3D", true, false):
			if str(node.get_meta("kagrenac_marker_purpose", "")) != "north":
				continue
			var direction: Vector3 = -node.global_transform.basis.z
			direction.y = 0.0
			if direction.length_squared() > 0.001:
				return direction.normalized()
	return Vector3(0.0, 0.0, -1.0)


func _loaded_door_pois() -> PackedVector3Array:
	var points := PackedVector3Array()
	for cell in _loaded_cell_nodes():
		var data = cell.get_meta("tes3_cell_data", null)
		if data == null:
			continue
		for reference in data.placed_objects:
			if bool(reference.get("has_destination", false)):
				points.append(cell.global_position + reference.get("position", Vector3.ZERO))
	return points


func _loaded_cell_nodes() -> Array[Node3D]:
	var cells: Array[Node3D] = []
	for cell in $World/Cells.get_children():
		if cell is Node3D and cell.has_meta("tes3_cell_data"):
			cells.append(cell)
	for tile in terrain.get_children():
		if tile is not Node3D:
			continue
		if tile.has_meta("tes3_cell_data"):
			cells.append(tile)
	for tile in terrain.get_children():
		if tile is not Node3D:
			continue
		for child in tile.get_children():
			if child is Node3D and child.has_meta("tes3_cell_data"):
				cells.append(child)
	return cells


func _loaded_exterior_grids() -> Array[Vector2i]:
	var grids: Array[Vector2i] = []
	var cell_nodes: Array[Node] = terrain.get_children()
	for tile in terrain.get_children():
		if tile is Node3D:
			cell_nodes.append_array(tile.get_children())
	for cell in cell_nodes:
		if not cell.has_meta("kagrenac_grid_x") or not cell.has_meta("kagrenac_grid_y"):
			continue
		var grid := Vector2i(int(cell.get_meta("kagrenac_grid_x")), int(cell.get_meta("kagrenac_grid_y")))
		if not grids.has(grid):
			grids.append(grid)
	return grids


func _update_light_effects(delta: float) -> void:
	_light_effect_clock += delta
	for light in get_tree().get_nodes_in_group("kagrenac_animated_light"):
		if not is_instance_valid(light) or not light is OmniLight3D:
			continue
		var flags := int(light.get_meta("tes3_light_flags", 0))
		var speed := 3.5 if flags & (0x40 | 0x100) else 8.0
		var phase := float(light.get_instance_id() % 997) * 0.017
		var wave := _light_effect_clock * speed + phase
		var variation := 0.86 + 0.14 * sin(wave)
		if flags & (0x08 | 0x40):
			variation = 0.9 + 0.06 * sin(wave) + 0.04 * sin(wave * 1.7)
		light.light_energy = float(light.get_meta("tes3_light_base_energy", 1.0)) * variation


func _exit_game() -> void:
	quit_game()


func quit_game() -> void:
	get_tree().paused = false
	_on_foot = false
	_flying = false
	if player != null:
		player.active = false
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
	if video_player != null:
		video_player.stop()
	if menu_player != null:
		menu_player.stop()
	if runtime != null:
		runtime.stop_background_music()
		if runtime.has_method("is_cell_asset_prefetch_running") and runtime.is_cell_asset_prefetch_running():
			runtime.finish_cell_asset_prefetch()
		runtime.unload_cells()
		runtime.unload_terrain()
	get_tree().quit()


func _is_pause_event(event: InputEvent) -> bool:
	var start_pressed: bool = event is InputEventJoypadButton and event.pressed \
		and event.button_index == JOY_BUTTON_START
	return event.is_action_pressed("ui_cancel") or start_pressed


func _open_pause_menu() -> void:
	_paused_was_on_foot = _on_foot
	_set_touch_gameplay_active(false)
	if player != null:
		player.active = false
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
	_pause_menu.open(_pause_debug_text())
	_pause_menu.set_debug_controls(debug_mode, _free_camera_enabled, _hud_enabled)
	_pause_menu.set_debug_weather(_active_weather)
	get_tree().paused = true


func _resume_game() -> void:
	get_tree().paused = false
	_pause_menu.close()
	if _paused_was_on_foot and player != null:
		player.active = not _free_camera_enabled
		Input.mouse_mode = Input.MOUSE_MODE_CAPTURED
		_set_touch_gameplay_active(true)
	else:
		Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
	_paused_was_on_foot = false


func _pause_new_game() -> void:
	get_tree().paused = false
	_pause_menu.close()
	_new_game()


func _pause_save_game() -> void:
	if game_id != "tes3" or not is_instance_valid(runtime) \
			or not runtime.has_method("write_godowind_save") or not is_instance_valid(player):
		_pause_menu.show_message("Godowind saves are currently available for Morrowind only.")
		return
	var save_directory := menu.save_path().strip_edges()
	if save_directory.is_empty():
		save_directory = ProjectSettings.globalize_path("user://saves")
	var make_directory := DirAccess.make_dir_recursive_absolute(save_directory)
	if make_directory != OK and not DirAccess.dir_exists_absolute(save_directory):
		_pause_menu.show_message("Could not create the save directory: %s" % save_directory)
		return
	var current_cell := _current_cell_node()
	var cell_id := _interior_cell if _in_interior else (str(current_cell.get_meta("kagrenac_cell", "")) \
		if current_cell != null else "")
	var save_name := str(player.character_name).strip_edges().replace(" ", "_").validate_filename()
	if save_name.is_empty():
		save_name = "Player"
	var base_name := "%s_%d" % [save_name, int(Time.get_unix_time_from_system())]
	var save_path := save_directory.path_join(base_name + ".kwsave")
	var suffix := 1
	while FileAccess.file_exists(save_path):
		save_path = save_directory.path_join("%s_%d.kwsave" % [base_name, suffix])
		suffix += 1
	var grid := _current_exterior_grid()
	var snapshot := {
		"required_plugins": menu.selected_plugins(),
		"elapsed_game_seconds": int(_world_clock.elapsed_days * 86400.0 + game_hour * 3600.0),
		"game_hour": game_hour,
		"year": game_year,
		"month": game_month,
		"day": game_day,
		"weather_id": int(weather_effects.get("weather_id")),
		"current_cell": cell_id,
		"player_position": [player.global_position.x, player.global_position.y, player.global_position.z],
		"player_yaw": player.rotation.y,
		"is_interior": _in_interior,
		"grid_x": grid.x,
		"grid_y": grid.y,
		"door_open_states": _door_states.duplicate(true),
		"runtime_state": {
			"script_state": _tes3_script_runtime.export_state(),
			"player_state": player.export_portable_state(),
		},
	}
	if not runtime.call("write_godowind_save", save_path, JSON.stringify(snapshot)):
		_pause_menu.show_message("Save failed: %s" % runtime.get_last_error())
		return
	_pause_menu.show_message("Saved %s." % save_path.get_file())


func _pause_load_game() -> void:
	_pause_main_menu()
	_open_save_launcher()


func _open_save_launcher() -> void:
	get_tree().paused = false
	_on_foot = false
	if player != null:
		player.active = false
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
	if title_layer != null:
		title_layer.hide()
	menu.show()
	menu.call("show_save_browser")


func _open_book(title: String, text: String) -> void:
	var reader := BookReaderScene.instantiate() as GodowindBookReader
	reader.closed.connect(func() -> void:
		reader.queue_free()
		if is_instance_valid(player): player.active = true
		Input.mouse_mode = Input.MOUSE_MODE_CAPTURED)
	add_child(reader)
	reader.open_book(title, text)
	if is_instance_valid(player): player.active = false
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE


func _pause_toggle_free_camera() -> void:
	if not _free_camera_enabled and not _on_foot:
		_pause_menu.show_message("FreeCam requires a loaded player world.")
		return
	get_tree().paused = false
	_pause_menu.close()
	_set_free_camera(not _free_camera_enabled)


func _set_free_camera(enabled: bool) -> void:
	if enabled == _free_camera_enabled:
		return
	_free_camera_enabled = enabled
	_flying = false
	_touch_move = Vector2.ZERO
	_touch_free_vertical = 0.0
	if player != null:
		player.set_touch_movement(Vector2.ZERO)
	if _touch_controls != null:
		_touch_controls.set_free_camera_mode(enabled)
	if enabled:
		var camera_transform := camera.global_transform
		camera.reparent($World)
		camera.global_transform = camera_transform
		player.active = false
		Input.mouse_mode = Input.MOUSE_MODE_CAPTURED
	else:
		player.rotation = Vector3(0.0, _yaw, 0.0)
		camera.reparent(player)
		_apply_view_mode()
		player.active = true
		Input.mouse_mode = Input.MOUSE_MODE_CAPTURED
	_streamed_grid = Vector2i(2147483647, 2147483647)
	_set_touch_gameplay_active(_on_foot)
	_pause_menu.set_debug_controls(debug_mode, _free_camera_enabled, _hud_enabled)


func _pause_toggle_hud() -> void:
	_hud_enabled = not _hud_enabled
	if _on_foot:
		if not _hud_enabled:
			_hide_hud_message()
		_update_clock_hud()
	_update_cell_hud()
	_set_touch_gameplay_active(_on_foot and not get_tree().paused)
	_pause_menu.set_debug_controls(debug_mode, _free_camera_enabled, _hud_enabled)


func _bake_current_cell_scene() -> void:
	if not _on_foot or _gameplay_screens != null and _gameplay_screens.visible:
		_pause_menu.show_message("Enter the world and close gameplay screens before baking a cell.")
		return
	var cell := _current_cell_node()
	if cell == null:
		_pause_menu.show_message("No loaded cell is available to bake.")
		return
	var cell_name := str(cell.get_meta("kagrenac_cell", cell.name))
	if not _in_interior:
		cell_name += "_%d_%d" % [int(cell.get_meta("kagrenac_grid_x", 0)), int(cell.get_meta("kagrenac_grid_y", 0))]
	var result: Dictionary = RuntimeBaker.save_scene(cell, game_id, "Kagrenac.km", cell_name)
	if morrowind_weather_ini != null and morrowind_weather_ini.available:
		var settings_result: Dictionary = RuntimeBaker.save_weather_settings(
			morrowind_weather_ini.portable_dictionary(), game_id)
		if not bool(settings_result.get("ok", false)):
			_pause_menu.show_message("Cell saved, but Morrowind.ini settings could not be baked: %s" % settings_result.get("error", "unknown error"))
			return
	_pause_menu.show_message(str(result.get("path", "")) if bool(result.get("ok", false)) else str(result.get("error", "Cell bake failed.")))


func _pause_main_menu() -> void:
	get_tree().paused = false
	_pause_menu.close()
	_on_foot = false
	_flying = false
	_free_camera_enabled = false
	if player != null:
		player.active = false
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
	if runtime != null:
		runtime.stop_background_music()
	_show_title_menu()


func _pause_launcher() -> void:
	get_tree().paused = false
	_pause_menu.close()
	_on_foot = false
	_flying = false
	_free_camera_enabled = false
	if player != null:
		player.active = false
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
	_hide_hud_message()
	get_tree().change_scene_to_file("res://scenes/launcher.tscn")


func _pause_debug_text() -> String:
	var lines := PackedStringArray([
		"Runtime debug output",
		"Debug markers: %s" % ("on" if debug_mode else "off"),
		"Configured renderer: %s" % _configured_rendering_backend(),
	])
	if runtime != null:
		var status := str(runtime.get_status())
		var error := str(runtime.get_last_error())
		if not status.is_empty():
			lines.append(status)
		lines.append("Last error: " + (error if not error.is_empty() else "none"))
	lines.append("Clock: %s  %s" % [_world_clock.time_text(), _world_clock.date_text()])
	return "\n".join(lines)


func _configured_rendering_backend() -> String:
	var setting_name := "rendering/renderer/rendering_method.mobile" if OS.get_name() == "Android" else "rendering/renderer/rendering_method"
	return str(ProjectSettings.get_setting(setting_name, "gl_compatibility"))
