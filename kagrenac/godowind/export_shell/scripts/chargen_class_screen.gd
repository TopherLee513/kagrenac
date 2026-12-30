extends PanelContainer

signal selection_confirmed(class_id: String, class_label: String,
	major_skills: Array, minor_skills: Array)

@onready var _class_choice: OptionButton = %ClassChoice
@onready var _class_name: LineEdit = %ClassName
@onready var _major_list: VBoxContainer = %MajorList
@onready var _minor_list: VBoxContainer = %MinorList
@onready var _status: Label = %ClassStatus
@onready var _continue_button: Button = %ContinueButton
var _classes: Array[Dictionary] = []
var _skills: Array[Dictionary] = []
var _skill_choices: Array[OptionButton] = []
var _custom := false


func _ready() -> void:
	theme = preload("res://themes/launcher_theme.tres")
	add_theme_stylebox_override("panel", preload("res://themes/menu_panel.tres"))
	set_anchors_preset(Control.PRESET_CENTER)
	_class_choice.item_selected.connect(_on_class_changed)
	_class_name.text_changed.connect(_validate_selection)
	_continue_button.pressed.connect(_confirm)


func initialize(classes: Array[Dictionary], skills: Array[Dictionary], current: Dictionary) -> void:
	_classes = classes
	_skills = skills
	_class_choice.clear()
	var selected_index := 0
	for index in _classes.size():
		var entry := _classes[index]
		_class_choice.add_item(str(entry.get("name", entry.get("id", "Class"))))
		_class_choice.set_item_metadata(index, str(entry.get("id", "")))
		if str(entry.get("id", "")) == str(current.get("class_id", "")):
			selected_index = index
	_class_choice.add_item("Create a Custom Class")
	_class_choice.set_item_metadata(_class_choice.item_count - 1, "custom")
	if str(current.get("class_id", "")) == "custom":
		selected_index = _class_choice.item_count - 1
	_class_choice.select(selected_index)
	_build_skill_choices(current.get("major_skills", []), current.get("minor_skills", []))
	_apply_class_data(current)


func _build_skill_choices(major: Variant, minor: Variant) -> void:
	var major_defaults: Array = Array(major)
	var minor_defaults: Array = Array(minor)
	for list in [_major_list, _minor_list]:
		for child in list.get_children(): child.queue_free()
	_skill_choices.clear()
	for group in ["Major", "Minor"]:
		var target: VBoxContainer = _major_list if group == "Major" else _minor_list
		var defaults: Array = major_defaults if group == "Major" else minor_defaults
		for slot in 5:
			var row := HBoxContainer.new()
			var label := Label.new()
			label.text = "%s %d" % [group, slot + 1]
			label.custom_minimum_size.x = 82
			var choice := OptionButton.new()
			choice.custom_minimum_size = Vector2(220, 42)
			choice.size_flags_horizontal = Control.SIZE_EXPAND_FILL
			for skill in _skills:
				choice.add_item(str(skill.get("name", "Skill")))
				choice.set_item_metadata(choice.item_count - 1, int(skill.get("id", -1)))
			var wanted := int(defaults[slot]) if slot < defaults.size() else -1
			var selection := 0
			for index in choice.item_count:
				if int(choice.get_item_metadata(index)) == wanted:
					selection = index
					break
			choice.select(selection)
			choice.item_selected.connect(_validate_selection)
			row.add_child(label)
			row.add_child(choice)
			target.add_child(row)
			_skill_choices.append(choice)


func _on_class_changed(_index: int) -> void:
	_apply_class_data()


func _apply_class_data(current: Dictionary = {}) -> void:
	_custom = str(_class_choice.get_item_metadata(_class_choice.selected)) == "custom"
	_class_name.editable = _custom
	if not current.is_empty():
		_class_name.text = str(current.get("class_name", ""))
	elif _custom:
		_class_name.text = "Custom Class"
	else:
		_class_name.text = _class_choice.get_item_text(_class_choice.selected)
	if not current.is_empty():
		_validate_selection()
		return
	if not _custom:
		var class_id := str(_class_choice.get_item_metadata(_class_choice.selected))
		for entry in _classes:
			if str(entry.get("id", "")) == class_id:
				_build_skill_choices(entry.get("major_skills", []), entry.get("minor_skills", []))
				break
	_validate_selection()


func _selected_skills(start: int, count: int) -> Array:
	var selected: Array = []
	for index in range(start, mini(start + count, _skill_choices.size())):
		var choice := _skill_choices[index]
		selected.append(int(choice.get_item_metadata(choice.selected)))
	return selected


func _validate_selection(_value: Variant = null) -> void:
	var major := _selected_skills(0, 5)
	var minor := _selected_skills(5, 5)
	var all_skills := major + minor
	var unique_skills := {}
	for skill_id in all_skills:
		unique_skills[skill_id] = true
	var valid := all_skills.size() == 10 and unique_skills.size() == all_skills.size()
	valid = valid and _skills.size() >= 10 and not _class_name.text.strip_edges().is_empty()
	_continue_button.disabled = not valid
	_status.text = "Choose ten different skills across five major and five minor slots." \
		if not valid else "Five major skills · five minor skills"


func _confirm() -> void:
	if _continue_button.disabled:
		return
	selection_confirmed.emit(str(_class_choice.get_item_metadata(_class_choice.selected)),
		_class_name.text.strip_edges(), _selected_skills(0, 5), _selected_skills(5, 5))
