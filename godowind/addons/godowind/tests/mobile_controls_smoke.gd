extends SceneTree

const OptionsMenu = preload("res://scripts/options_menu.gd")
const Player = preload("res://addons/godowind/tes3/player.gd")
const TouchControls = preload("res://addons/godowind/tes3/touch_controls.gd")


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
	var controls := TouchControls.new()
	root.add_child(controls)
	if controls.get_node_or_null("TouchControlsRoot/MoveStickBase") == null \
		or controls.get_node_or_null("TouchControlsRoot/Jump") == null \
		or controls.get_node_or_null("TouchControlsRoot/Use") == null:
		_fail("touch controls are missing their joystick, jump or use UI")
		return
	player.free()
	controls.free()
	options.free()
	print("MOBILE_CONTROLS_PASS")
	quit(0)


func _fail(message: String) -> void:
	push_error(message)
	quit(1)
