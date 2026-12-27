extends Control
class_name KagrenacLauncherBuilderScreen

signal close_requested

const BuildMenuScript = preload("res://scripts/launcher_build_menu.gd")

@onready var _build_menu: BuildMenuScript = %BuildActions
@onready var _back_button: Button = %BackToLauncher


func _ready() -> void:
	process_mode = Node.PROCESS_MODE_ALWAYS
	_back_button.pressed.connect(func() -> void: close_requested.emit())
	if OS.get_name() == "Android":
		_back_button.custom_minimum_size.y = 60.0
		_back_button.add_theme_font_size_override("font_size", 19)


func _unhandled_input(event: InputEvent) -> void:
	if visible and event.is_action_pressed("ui_cancel"):
		close_requested.emit()
		get_viewport().set_input_as_handled()


func set_runtime(value: Node) -> void:
	_build_menu.set_runtime(value)


func set_build_context(game_id: String, data_files: String, plugins: PackedStringArray) -> void:
	_build_menu.set_build_context(game_id, data_files, plugins)


func set_selected_plugins(plugins: PackedStringArray) -> void:
	_build_menu.set_selected_plugins(plugins)


func show_screen() -> void:
	show()
	move_to_front()
	_back_button.grab_focus()


func hide_screen() -> void:
	hide()
