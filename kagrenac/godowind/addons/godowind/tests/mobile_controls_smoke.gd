extends SceneTree

const OptionsMenu = preload("res://scripts/options_menu.gd")
const Player = preload("res://addons/godowind/tes3/player.gd")
const TouchControls = preload("res://addons/godowind/tes3/touch_controls.gd")
const TouchHudScene = preload("res://scenes/touch_hud.tscn")
const DebugMenu = preload("res://scripts/debug_menu.gd")

var observed_movement := Vector2.ZERO


func _initialize() -> void:
	call_deferred("_run")


func _run() -> void:
	var options := OptionsMenu.new()
	root.add_child(options)
	options.open({})
	var backend := options.find_child("RenderingBackendChoice", true, false) as OptionButton
	if backend != null:
		_fail("options menu exposes renderer backends that cannot be changed at runtime")
		return
	if options.find_child("EnhancedShadersToggle", true, false) == null:
		_fail("options menu is missing the enhanced shader toggle")
		return
	var player := Player.new()
	player.set_touch_movement(Vector2(0.4, -0.8))
	player.set_touch_jump(true)
	if player.touch_move != Vector2(0.4, -0.8) or not player.touch_jump:
		_fail("player controller rejected virtual touch input")
		return
	if player._jump_buffer_seconds <= 0.0:
		_fail("jump input should be buffered so a running jump is not dropped between physics frames")
		return
	var controls := TouchControls.new()
	root.add_child(controls)
	await process_frame
	controls.movement_changed.connect(func(value: Vector2) -> void: observed_movement = value)
	var stick := controls.get_node_or_null("TouchControlsRoot/MoveStickBase") as Panel
	if stick == null \
		or controls.get_node_or_null("TouchControlsRoot/Jump") == null \
		or controls.get_node_or_null("TouchControlsRoot/Use") == null:
		_fail("touch controls are missing their joystick, jump or use UI")
		return
	if not is_equal_approx(stick.anchor_left, 0.0) \
		or not is_equal_approx(stick.anchor_top, 1.0) \
		or not is_equal_approx(stick.anchor_right, 0.0) \
		or not is_equal_approx(stick.anchor_bottom, 1.0) \
		or not is_equal_approx(stick.offset_left, 30.0) \
		or not is_equal_approx(stick.offset_bottom, -30.0):
		_fail("movement joystick should stay anchored 30 units from the bottom-left corner")
		return
	controls._stick_origin = Vector2(100, 100)
	controls._update_stick(Vector2(100, 50))
	if observed_movement.y >= -0.5:
		_fail("pushing the movement stick up should produce forward input")
		return
	controls.set_free_camera_mode(true)
	var exit_free_camera := controls.get_node_or_null("TouchControlsRoot/ExitCam") as Button
	var ascend := controls.get_node_or_null("TouchControlsRoot/Up") as Button
	var descend := controls.get_node_or_null("TouchControlsRoot/Down") as Button
	if exit_free_camera == null or not exit_free_camera.visible \
		or ascend == null or not ascend.visible or descend == null or not descend.visible:
		_fail("touch FreeCam is missing its exit or vertical movement controls")
		return
	var jump_button := controls.get_node("TouchControlsRoot/Jump") as Button
	var use_button := controls.get_node("TouchControlsRoot/Use") as Button
	if jump_button.visible or use_button.visible:
		_fail("walk-only controls should be hidden while touch FreeCam is active")
		return
	controls.set_free_camera_mode(false)
	controls.set_debug_mode(true)
	var unlock_button := controls.get_node_or_null("TouchControlsRoot/Unlock") as Button
	if unlock_button == null or not unlock_button.visible:
		_fail("debug touch controls are missing the unlock action")
		return
	var debug_button := controls.get_node("TouchControlsRoot/Debug") as Button
	var touch_hud := TouchHudScene.instantiate()
	root.add_child(touch_hud)
	await process_frame
	var pause_button: Button = touch_hud.get_node("Root/PauseButton")
	var action_row: HBoxContainer = touch_hud.get_node("Root/ActionCenter/ActionRow")
	if pause_button.tooltip_text != "Pause" or debug_button.text != "Debug" \
		or pause_button.offset_right >= debug_button.offset_left:
		_fail("separate touch HUD Pause and touch-control Debug buttons overlap")
		return
	if action_row.get_child_count() != 3 or action_row.get_child(0).name != "InventoryButton" \
		or action_row.get_child(1).name != "PlayerButton" \
		or action_row.get_child(2).name != "SpellsButton":
		_fail("touch Inventory, Player and Spells controls are not in the bottom-center action row")
		return
	var debug_menu := DebugMenu.new()
	root.add_child(debug_menu)
	if debug_menu.process_mode != Node.PROCESS_MODE_ALWAYS:
		_fail("launcher Tools must keep conversion status polling active while the game is paused")
		return
	var debug_tabs := debug_menu.get_node_or_null("DebugTabs") as TabContainer
	if debug_tabs == null or debug_tabs.get_child_count() < 4:
		_fail("launcher Debug Menu is missing plugin, video, BSA or DDS parser tools")
		return
	player.free()
	controls.free()
	touch_hud.free()
	debug_menu.free()
	options.free()
	print("MOBILE_CONTROLS_PASS")
	quit(0)


func _fail(message: String) -> void:
	push_error(message)
	quit(1)
