extends PanelContainer

signal selection_confirmed(race_id: String, female: bool, head_id: String, hair_id: String)

@onready var _race_choice: OptionButton = %RaceChoice
@onready var _gender_choice: CheckButton = %FemaleChoice
@onready var _head_choice: OptionButton = %HeadChoice
@onready var _hair_choice: OptionButton = %HairChoice
@onready var _preview_viewport: SubViewport = %RacePreviewViewport
@onready var _preview_drag_area: SubViewportContainer = %PreviewDragArea
@onready var _continue_button: Button = %ContinueButton
var _races: Array[Dictionary] = []
var _runtime: Node
var _preview_root: Node3D
var _dragging := false


func _ready() -> void:
	theme = preload("res://themes/launcher_theme.tres")
	add_theme_stylebox_override("panel", preload("res://themes/menu_panel.tres"))
	set_anchors_preset(Control.PRESET_CENTER)
	var preview_world := World3D.new()
	var preview_environment := Environment.new()
	preview_environment.background_mode = Environment.BG_COLOR
	preview_environment.background_color = Color.BLACK
	preview_world.environment = preview_environment
	_preview_viewport.world_3d = preview_world
	_race_choice.item_selected.connect(_on_race_changed)
	_gender_choice.toggled.connect(_refresh_body_options)
	_head_choice.item_selected.connect(_refresh_preview)
	_hair_choice.item_selected.connect(_refresh_preview)
	_preview_drag_area.gui_input.connect(_on_preview_input)
	_continue_button.pressed.connect(_confirm)


func initialize(races: Array[Dictionary], runtime: Node, current: Dictionary) -> void:
	_races = races
	_runtime = runtime
	_race_choice.clear()
	var selected_index := 0
	for index in _races.size():
		var race := _races[index]
		_race_choice.add_item(str(race.get("name", race.get("id", "Race"))))
		_race_choice.set_item_metadata(index, str(race.get("id", "")))
		if str(race.get("id", "")) == str(current.get("race_id", "")):
			selected_index = index
	_race_choice.select(selected_index)
	_gender_choice.button_pressed = bool(current.get("female", false))
	_refresh_body_options()


func _selected_race() -> Dictionary:
	if _race_choice.item_count == 0:
		return {}
	var race_id := str(_race_choice.get_item_metadata(_race_choice.selected))
	for race in _races:
		if str(race.get("id", "")) == race_id:
			return race
	return {}


func _on_race_changed(_index: int) -> void:
	_refresh_body_options()


func _refresh_body_options(_value: bool = false) -> void:
	var race := _selected_race()
	var gender_female := _gender_choice.button_pressed
	_populate_body_choice(_head_choice, race.get("head_options", []), gender_female)
	_populate_body_choice(_hair_choice, race.get("hair_options", []), gender_female)
	_refresh_preview()


func _populate_body_choice(choice: OptionButton, options: Array, female: bool) -> void:
	var old_id := str(choice.get_item_metadata(choice.selected)) if choice.item_count > 0 else ""
	choice.clear()
	for option in options:
		if not option is Dictionary or bool(option.get("female", false)) != female:
			continue
		choice.add_item(str(option.get("name", option.get("id", "Body option"))))
		choice.set_item_metadata(choice.item_count - 1, str(option.get("id", "")))
		if str(option.get("id", "")) == old_id:
			choice.select(choice.item_count - 1)
	if choice.item_count > 0 and choice.selected < 0:
		choice.select(0)
	choice.disabled = choice.item_count == 0


func _selected_body_id(choice: OptionButton) -> String:
	return str(choice.get_item_metadata(choice.selected)) if choice.item_count > 0 else ""


func _refresh_preview(_index: int = -1) -> void:
	if is_instance_valid(_preview_root):
		_preview_root.queue_free()
		_preview_root = null
	var race := _selected_race()
	if _runtime == null or not _runtime.has_method("build_tes3_player_preview"):
		return
	_preview_root = _runtime.call("build_tes3_player_preview", str(race.get("id", "")),
		_gender_choice.button_pressed, _selected_body_id(_head_choice),
		_selected_body_id(_hair_choice)) as Node3D
	if _preview_root != null:
		_preview_root.rotation.y = 0.0
		_preview_viewport.add_child(_preview_root)


func _on_preview_input(event: InputEvent) -> void:
	if event is InputEventMouseButton and event.button_index == MOUSE_BUTTON_LEFT:
		_dragging = event.pressed
	elif event is InputEventMouseMotion and _dragging and is_instance_valid(_preview_root):
		_preview_root.rotate_y(event.relative.x * 0.012)
	elif event is InputEventScreenTouch:
		_dragging = event.pressed
	elif event is InputEventScreenDrag and _dragging and is_instance_valid(_preview_root):
		_preview_root.rotate_y(event.relative.x * 0.012)


func _confirm() -> void:
	var race := _selected_race()
	selection_confirmed.emit(str(race.get("id", "")), _gender_choice.button_pressed,
		_selected_body_id(_head_choice), _selected_body_id(_hair_choice))
