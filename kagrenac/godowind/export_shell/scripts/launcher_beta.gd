extends Control
class_name LauncherBeta

signal game_changed(game_id: String)
signal install_path_changed(master_path: String)
signal plugins_scanned(files: PackedStringArray)
signal plugin_selection_changed(files: PackedStringArray)
signal launch_requested(game_id: String, master_path: String, plugins: PackedStringArray)
signal launch_finished(success: bool, message: String)
signal save_selected(path: String)
signal save_load_finished(success: bool, message: String)

@onready var setup: LauncherBetaSetup = $Center/Panel
@onready var save_browser: LauncherBetaSaveBrowser = $SaveBrowser
@onready var tools_overlay: Control = $ToolsOverlay
@onready var debug_menu: KagrenacDebugMenu = $ToolsOverlay/Center/Panel/Margin/Content/DebugMenu
@onready var tools_panel: PanelContainer = $ToolsOverlay/Center/Panel

var _runtime: Node
var _busy := false


func _ready() -> void:
	setup.game_changed.connect(game_changed.emit)
	setup.install_path_changed.connect(install_path_changed.emit)
	setup.plugins_scanned.connect(plugins_scanned.emit)
	setup.plugin_selection_changed.connect(plugin_selection_changed.emit)
	setup.launch_pressed.connect(_launch_game)
	setup.save_browser_requested.connect(_open_save_browser)
	setup.tools_requested.connect(_open_tools)
	save_browser.save_selected.connect(save_selected.emit)
	save_browser.load_requested.connect(_load_save)
	save_browser.required_plugins_found.connect(setup.select_plugins)
	if ClassDB.can_instantiate("GodowindRuntime"):
		var runtime := ClassDB.instantiate("GodowindRuntime") as Node
		if runtime != null:
			runtime.name = "GodowindRuntime"
			add_child(runtime)
			set_runtime(runtime)
	get_viewport().size_changed.connect(_apply_responsive_layout)
	_apply_responsive_layout()


func set_runtime(value: Node) -> void:
	_runtime = value
	setup.set_runtime(value)
	save_browser.set_runtime(value)
	setup.set_busy(_busy)


func _launch_game() -> void:
	if _busy or not is_instance_valid(_runtime):
		return
	var game_id := setup.selected_game_id()
	var master_path := setup.master_path_value()
	var selected := setup.selected_plugins()
	if selected.is_empty():
		setup.set_status("Select at least one plugin to load.")
		return
	launch_requested.emit(game_id, master_path, selected)
	_busy = true
	setup.set_busy(true)
	setup.set_status("Loading selected plugins…")
	var success := false
	if game_id == "tes3" and _runtime.has_method("start_load_game_async"):
		success = await _load_async(selected, false)
	elif game_id != "tes3" and _runtime.has_method("start_load_game_for_cell_async"):
		success = await _load_async(selected, true)
	else:
		success = bool(_runtime.call("load_game", selected))
	_busy = false
	var message := "Plugin data loaded." if success else str(_runtime.call("get_last_error"))
	setup.set_status(message)
	setup.set_busy(false)
	launch_finished.emit(success, message)


func _load_async(selected: PackedStringArray, tes4_family: bool) -> bool:
	var start_method := "start_load_game_for_cell_async" if tes4_family else "start_load_game_async"
	var status_method := "get_load_game_for_cell_async_status" if tes4_family else "get_load_game_async_status"
	var running_method := "is_load_game_for_cell_async_running" if tes4_family else "is_load_game_async_running"
	var finish_method := "finish_load_game_for_cell_async" if tes4_family else "finish_load_game_async"
	var started := bool(_runtime.call(start_method, selected, "")) if tes4_family \
		else bool(_runtime.call(start_method, selected))
	if not started:
		return false
	while bool(_runtime.call(running_method)):
		var progress: Dictionary = _runtime.call(status_method)
		setup.set_status("%s (%d/%d)" % [str(progress.get("item", progress.get("phase", "Loading plugins"))),
			int(progress.get("current", 0)), int(progress.get("total", 0))])
		await get_tree().process_frame
	return bool(_runtime.call(finish_method))


func _open_save_browser() -> void:
	if is_instance_valid(_runtime):
		save_browser.open_for_game(setup.selected_game_id(), setup.master_path_value())


func _open_tools() -> void:
	if not is_instance_valid(_runtime):
		return
	debug_menu.set_runtime(_runtime)
	debug_menu.set_data_files_path(setup.master_path_value())
	tools_overlay.show()


func _close_tools() -> void:
	tools_overlay.hide()


func _apply_responsive_layout() -> void:
	var viewport_size := get_viewport_rect().size
	var setup_panel := $Center/Panel as PanelContainer
	setup_panel.custom_minimum_size = Vector2(
		minf(500.0, maxf(280.0, viewport_size.x - 24.0)),
		minf(650.0, maxf(360.0, viewport_size.y - 24.0)))
	tools_panel.custom_minimum_size = Vector2(
		minf(900.0, maxf(300.0, viewport_size.x - 24.0)),
		minf(640.0, maxf(320.0, viewport_size.y - 24.0)))


func _load_save(path: String) -> void:
	var success := false
	var message := "Load plugin data before applying a save."
	if is_instance_valid(_runtime) and _runtime.has_method("append_save_overlay"):
		success = bool(_runtime.call("append_save_overlay", path))
		message = "Save data loaded." if success else str(_runtime.call("get_last_error"))
	save_browser.set_status(message)
	save_load_finished.emit(success, message)
