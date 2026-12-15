@tool
extends EditorPlugin

var _game_dock: Control
var _scene_dock: Control
var _terrain_dock: Control


func _enter_tree() -> void:
	_game_dock = preload("res://addons/godowind/scenes/game_dock.tscn").instantiate()
	_scene_dock = preload("res://addons/godowind/scenes/scene_dock.tscn").instantiate()
	_terrain_dock = preload("res://addons/godowind/terrain_dock.gd").new()
	_game_dock.name = "Godowind Game and Data"
	_scene_dock.name = "Godowind Scene Builder"
	_terrain_dock.name = "Godowind Terrain and Media"
	add_control_to_dock(DOCK_SLOT_LEFT_UL, _game_dock)
	add_control_to_dock(DOCK_SLOT_RIGHT_UL, _scene_dock)
	add_control_to_dock(DOCK_SLOT_RIGHT_BL, _terrain_dock)
	_game_dock.call_deferred("setup", self)
	_terrain_dock.call_deferred("setup", self)


func _exit_tree() -> void:
	for dock in [_game_dock, _scene_dock, _terrain_dock]:
		if dock != null:
			remove_control_from_docks(dock)
			dock.queue_free()
	_game_dock = null
	_scene_dock = null
	_terrain_dock = null


func _get_plugin_name() -> String:
	return "Godowind"
