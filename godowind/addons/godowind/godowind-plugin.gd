@tool
extends EditorPlugin

var _dock: Control


func _enter_tree() -> void:
	_dock = preload("res://addons/godowind/terrain_dock.gd").new()
	_dock.name = "Godowind"
	add_control_to_dock(DOCK_SLOT_LEFT_UL, _dock)
	if _dock.has_method("setup"):
		_dock.call("setup", self)


func _exit_tree() -> void:
	if _dock != null:
		remove_control_from_docks(_dock)
		_dock.queue_free()
		_dock = null


func _get_plugin_name() -> String:
	return "Godowind"
