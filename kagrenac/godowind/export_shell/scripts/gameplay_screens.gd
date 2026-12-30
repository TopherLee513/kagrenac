extends CanvasLayer
class_name GodowindGameplayScreens

signal closed
signal inventory_transfer_requested(item_id: String, count: int, take_from_container: bool)
signal inventory_equipment_requested(item_id: String, equipped: bool)

const SCREEN_DEFS := [
	{"name": "Inventory", "icon": preload("res://icons/touch_inventory.svg")},
	{"name": "Player", "icon": preload("res://icons/touch_player.svg")},
	{"name": "Spells", "icon": preload("res://icons/touch_spells.svg")},
]
const ITEM_FALLBACK_ICON = preload("res://icons/touch_inventory.svg")
const ITEM_ICON_SIZE := 32

var _panel: PanelContainer
var _heading: Label
var _page_host: Control
var _inventory_page: Control
var _inventory_tree: Tree
var _empty_inventory: Label
var _item_icon: TextureRect
var _item_name: Label
var _item_stats: Label
var _inventory_status: Label
var _take_stack_button: Button
var _equip_item_button: Button
var _item_preview_note: Label
var _player_preview_viewport: SubViewport
var _player_preview_root: Node3D
var _item_model_viewport: SubViewport
var _item_model_root: Node3D
var _player_page: Control
var _attributes_list: VBoxContainer
var _skills_list: VBoxContainer
var _spells_page: Control
var _page_buttons: Array[Button] = []
var _profile: Dictionary = {}
var _runtime: Node
var _inventory_items: Array = []
var _inventory_owned_by_other := false
var _current_page := "Inventory"
var _last_icon_id := ""


func _ready() -> void:
	layer = 35
	process_mode = Node.PROCESS_MODE_ALWAYS
	var backdrop := ColorRect.new()
	backdrop.color = Color(0.012, 0.018, 0.022, 0.96)
	backdrop.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	backdrop.mouse_filter = Control.MOUSE_FILTER_STOP
	add_child(backdrop)
	_panel = PanelContainer.new()
	_panel.theme = preload("res://themes/launcher_theme.tres")
	_panel.add_theme_stylebox_override("panel", preload("res://themes/menu_panel.tres"))
	_panel.set_anchors_preset(Control.PRESET_CENTER)
	var viewport_size := get_viewport().get_visible_rect().size
	var width := minf(1100.0, viewport_size.x - 28.0)
	var height := minf(700.0, viewport_size.y - 30.0)
	_panel.offset_left = -width * 0.5
	_panel.offset_right = width * 0.5
	_panel.offset_top = -height * 0.5
	_panel.offset_bottom = height * 0.5
	backdrop.add_child(_panel)
	var content := VBoxContainer.new()
	content.add_theme_constant_override("separation", 10)
	_panel.add_child(content)
	var header := HBoxContainer.new()
	content.add_child(header)
	_heading = Label.new()
	_heading.theme_type_variation = &"PanelHeading"
	_heading.add_theme_font_size_override("font_size", 22)
	_heading.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	header.add_child(_heading)
	var close_button := Button.new()
	close_button.text = "Close"
	close_button.custom_minimum_size = Vector2(100, 48)
	close_button.pressed.connect(closed.emit)
	header.add_child(close_button)
	var divider := HSeparator.new()
	content.add_child(divider)
	_page_host = Control.new()
	_page_host.size_flags_vertical = Control.SIZE_EXPAND_FILL
	content.add_child(_page_host)
	_inventory_page = _build_inventory_page()
	_player_page = _build_player_page()
	_spells_page = _build_spells_page()
	for page in [_inventory_page, _player_page, _spells_page]:
		page.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
		_page_host.add_child(page)
	var tab_row := HBoxContainer.new()
	tab_row.alignment = BoxContainer.ALIGNMENT_CENTER
	tab_row.add_theme_constant_override("separation", 12)
	content.add_child(tab_row)
	for definition in SCREEN_DEFS:
		var button := Button.new()
		button.text = definition["name"]
		button.icon = definition["icon"]
		button.custom_minimum_size = Vector2(150, 52)
		button.add_theme_font_size_override("font_size", 16)
		button.pressed.connect(_select_page.bind(definition["name"]))
		tab_row.add_child(button)
		_page_buttons.append(button)
	hide()


func _build_inventory_page() -> Control:
	var page := HBoxContainer.new()
	page.name = "Inventory"
	page.add_theme_constant_override("separation", 14)
	var list_panel := VBoxContainer.new()
	list_panel.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	page.add_child(list_panel)
	var column_header := HBoxContainer.new()
	column_header.add_theme_constant_override("separation", 8)
	list_panel.add_child(column_header)
	for entry in [["Icon", 42], ["Item", 0], ["Weight", 86], ["Value", 80], ["Count", 68]]:
		var label := Label.new()
		label.text = entry[0]
		label.custom_minimum_size.x = entry[1]
		if int(entry[1]) == 0:
			label.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		label.add_theme_font_size_override("font_size", 13)
		label.add_theme_color_override("font_color", Color("#cbb98f"))
		column_header.add_child(label)
	_inventory_tree = Tree.new()
	_inventory_tree.columns = 5
	_inventory_tree.hide_root = true
	_inventory_tree.size_flags_vertical = Control.SIZE_EXPAND_FILL
	_inventory_tree.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_inventory_tree.set_column_title(0, "Icon")
	_inventory_tree.set_column_title(1, "Item")
	_inventory_tree.set_column_title(2, "Weight")
	_inventory_tree.set_column_title(3, "Value")
	_inventory_tree.set_column_title(4, "Count")
	_inventory_tree.set_column_expand(0, false)
	_inventory_tree.set_column_expand(1, true)
	_inventory_tree.set_column_expand(2, false)
	_inventory_tree.set_column_expand(3, false)
	_inventory_tree.set_column_expand(4, false)
	_inventory_tree.set_column_custom_minimum_width(0, 36)
	_inventory_tree.add_theme_constant_override("item_height", 38)
	_inventory_tree.set_column_custom_minimum_width(2, 86)
	_inventory_tree.set_column_custom_minimum_width(3, 80)
	_inventory_tree.set_column_custom_minimum_width(4, 68)
	_inventory_tree.item_selected.connect(_on_inventory_selected)
	list_panel.add_child(_inventory_tree)
	_empty_inventory = Label.new()
	_empty_inventory.text = "Your inventory is empty."
	_empty_inventory.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_empty_inventory.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	_empty_inventory.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_empty_inventory.add_theme_font_size_override("font_size", 16)
	_empty_inventory.size_flags_vertical = Control.SIZE_EXPAND_FILL
	list_panel.add_child(_empty_inventory)
	var preview_panel := PanelContainer.new()
	preview_panel.custom_minimum_size.x = 250
	preview_panel.size_flags_vertical = Control.SIZE_EXPAND_FILL
	var preview_frame := SubViewportContainer.new()
	preview_frame.stretch = true
	preview_frame.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	preview_frame.size_flags_vertical = Control.SIZE_EXPAND_FILL
	preview_panel.add_child(preview_frame)
	_player_preview_viewport = SubViewport.new()
	_player_preview_viewport.name = "PlayerPreviewViewport"
	_player_preview_viewport.size = Vector2i(360, 520)
	_player_preview_viewport.own_world_3d = true
	_player_preview_viewport.render_target_update_mode = SubViewport.UPDATE_ALWAYS
	preview_frame.add_child(_player_preview_viewport)
	var preview_environment := Environment.new()
	preview_environment.background_mode = Environment.BG_COLOR
	preview_environment.background_color = Color.BLACK
	var preview_world := World3D.new()
	preview_world.environment = preview_environment
	_player_preview_viewport.world_3d = preview_world
	var preview_camera := Camera3D.new()
	preview_camera.position = Vector3(0.0, 0.95, 3.0)
	preview_camera.rotation.x = 0.01
	preview_camera.current = true
	_player_preview_viewport.add_child(preview_camera)
	var key_light := DirectionalLight3D.new()
	key_light.rotation_degrees = Vector3(-25.0, -20.0, 0.0)
	key_light.light_energy = 1.15
	_player_preview_viewport.add_child(key_light)
	var fill_light := DirectionalLight3D.new()
	fill_light.rotation_degrees = Vector3(-15.0, 155.0, 0.0)
	fill_light.light_energy = 0.45
	_player_preview_viewport.add_child(fill_light)
	page.add_child(preview_panel)
	var detail_panel := PanelContainer.new()
	detail_panel.custom_minimum_size.x = 250
	detail_panel.size_flags_vertical = Control.SIZE_EXPAND_FILL
	page.add_child(detail_panel)
	var detail := VBoxContainer.new()
	detail.add_theme_constant_override("separation", 10)
	detail_panel.add_child(detail)
	_item_icon = TextureRect.new()
	_item_icon.custom_minimum_size = Vector2(112, 112)
	_item_icon.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	_item_icon.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
	_item_icon.size_flags_horizontal = Control.SIZE_SHRINK_CENTER
	_item_icon.texture = ITEM_FALLBACK_ICON
	detail.add_child(_item_icon)
	_item_name = Label.new()
	_item_name.text = "Select an item"
	_item_name.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_item_name.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_item_name.add_theme_font_size_override("font_size", 18)
	detail.add_child(_item_name)
	_item_stats = Label.new()
	_item_stats.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_item_stats.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	detail.add_child(_item_stats)
	var item_model_panel := PanelContainer.new()
	item_model_panel.add_theme_stylebox_override("panel", _black_preview_style())
	item_model_panel.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	item_model_panel.custom_minimum_size.y = 150.0
	var item_model_frame := SubViewportContainer.new()
	item_model_frame.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	item_model_frame.size_flags_vertical = Control.SIZE_EXPAND_FILL
	item_model_frame.stretch = true
	item_model_panel.add_child(item_model_frame)
	_item_model_viewport = SubViewport.new()
	_item_model_viewport.size = Vector2i(360, 220)
	_item_model_viewport.own_world_3d = true
	_item_model_viewport.render_target_update_mode = SubViewport.UPDATE_ALWAYS
	var item_world := World3D.new()
	var item_environment := Environment.new()
	item_environment.background_mode = Environment.BG_COLOR
	item_environment.background_color = Color.BLACK
	item_world.environment = item_environment
	_item_model_viewport.world_3d = item_world
	item_model_frame.add_child(_item_model_viewport)
	var item_camera := Camera3D.new()
	item_camera.position = Vector3(0.0, 0.0, 1.5)
	item_camera.current = true
	_item_model_viewport.add_child(item_camera)
	var item_light := DirectionalLight3D.new()
	item_light.rotation_degrees = Vector3(-35.0, -25.0, 0.0)
	item_light.light_energy = 1.4
	_item_model_viewport.add_child(item_light)
	detail.add_child(item_model_panel)
	_take_stack_button = Button.new()
	_take_stack_button.text = "Take stack"
	_take_stack_button.custom_minimum_size = Vector2(140, 48)
	_take_stack_button.pressed.connect(_request_inventory_transfer.bind(true))
	detail.add_child(_take_stack_button)
	_equip_item_button = Button.new()
	_equip_item_button.text = "Equip"
	_equip_item_button.visible = false
	_equip_item_button.custom_minimum_size = Vector2(140, 44)
	_equip_item_button.pressed.connect(_request_equipment_toggle)
	detail.add_child(_equip_item_button)
	_inventory_status = Label.new()
	_inventory_status.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_inventory_status.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_inventory_status.add_theme_color_override("font_color", Color("#cbb98f"))
	detail.add_child(_inventory_status)
	_item_preview_note = Label.new()
	_item_preview_note.text = "3D preview becomes available when the selected inventory model is exposed by the runtime."
	_item_preview_note.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_item_preview_note.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	_item_preview_note.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_item_preview_note.size_flags_vertical = Control.SIZE_EXPAND_FILL
	_item_preview_note.add_theme_color_override("font_color", Color("#8d887d"))
	detail.add_child(_item_preview_note)
	return page


func _build_player_page() -> Control:
	var page := HBoxContainer.new()
	page.name = "Player"
	page.add_theme_constant_override("separation", 24)
	var summary := VBoxContainer.new()
	summary.name = "Summary"
	summary.custom_minimum_size.x = 240
	page.add_child(summary)
	var identity := Label.new()
	identity.name = "Identity"
	identity.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	identity.add_theme_font_size_override("font_size", 18)
	summary.add_child(identity)
	var level_label := Label.new()
	level_label.name = "Level"
	level_label.add_theme_font_size_override("font_size", 22)
	summary.add_child(level_label)
	for stat in ["Health", "Magicka", "Fatigue"]:
		var label := Label.new()
		label.name = stat
		summary.add_child(label)
	var equipment := Label.new()
	equipment.name = "EquipmentNote"
	equipment.text = "Equipment preview will populate as equipped-item references become available."
	equipment.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	equipment.size_flags_vertical = Control.SIZE_EXPAND_FILL
	summary.add_child(equipment)
	var columns := HBoxContainer.new()
	columns.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	columns.add_theme_constant_override("separation", 22)
	page.add_child(columns)
	var attributes_column := _make_stat_list("Attributes")
	var skills_column := _make_stat_list("Skills")
	columns.add_child(attributes_column)
	columns.add_child(skills_column)
	return page


func _make_stat_list(title: String) -> VBoxContainer:
	var column := VBoxContainer.new()
	column.name = title
	column.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	var heading := Label.new()
	heading.text = title
	heading.add_theme_font_size_override("font_size", 17)
	heading.add_theme_color_override("font_color", Color("#cbb98f"))
	column.add_child(heading)
	var scroll := ScrollContainer.new()
	scroll.name = "ScrollContainer"
	scroll.size_flags_vertical = Control.SIZE_EXPAND_FILL
	column.add_child(scroll)
	var list := VBoxContainer.new()
	list.name = title + "List"
	list.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	scroll.add_child(list)
	if title == "Attributes":
		_attributes_list = list
	else:
		_skills_list = list
	return column


func _build_spells_page() -> Control:
	var page := VBoxContainer.new()
	page.name = "Spells"
	var header := HBoxContainer.new()
	for title in ["Icon", "Spell", "Cost", "Effects"]:
		var label := Label.new()
		label.text = title
		label.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		label.add_theme_color_override("font_color", Color("#cbb98f"))
		header.add_child(label)
	page.add_child(header)
	var empty := Label.new()
	empty.text = "Known spells will appear here when the player spell collection is available."
	empty.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	empty.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	empty.size_flags_vertical = Control.SIZE_EXPAND_FILL
	empty.add_theme_font_size_override("font_size", 16)
	page.add_child(empty)
	return page


func open(page_name: String, profile: Dictionary, runtime: Node = null) -> void:
	_profile = profile
	_runtime = runtime
	_refresh_player_preview()
	_populate_profile()
	_populate_inventory(profile.get("inventory", []))
	_empty_inventory.text = "No items in %s." % str(profile.get("inventory_owner", "this container")) \
		if not str(profile.get("inventory_owner", "")).is_empty() else "Your inventory is empty."
	var has_open_inventory := not str(profile.get("inventory_key", "")).is_empty()
	_inventory_owned_by_other = bool(profile.get("inventory_owned_by_other", false))
	_take_stack_button.visible = has_open_inventory
	_take_stack_button.disabled = _inventory_owned_by_other
	_inventory_status.text = "This belongs to someone else. Theft rules are not implemented yet." \
		if _inventory_owned_by_other else ""
	_select_page(page_name)
	show()
	get_viewport().set_input_as_handled()


func _populate_profile() -> void:
	var identity := _player_page.get_node("Summary/Identity") as Label
	var identity_lines := [str(_profile.get("character_name", "Player"))]
	for field in ["race_name", "class_name", "birthsign_name"]:
		var value := str(_profile.get(field, ""))
		if not value.is_empty(): identity_lines.append(value)
	identity.text = "\n".join(identity_lines)
	var level := _player_page.get_node("Summary/Level") as Label
	level.text = "Level %d" % int(_profile.get("level", 1))
	for stat in ["Health", "Magicka", "Fatigue"]:
		(_player_page.get_node("Summary/" + stat) as Label).text = "%s  %s" % [stat, str(_profile.get(stat.to_lower(), 0))]
	_fill_stat_list(_attributes_list, _profile.get("attributes", {}))
	_fill_stat_list(_skills_list, _profile.get("skills", {}))
	var equipped: Array = _profile.get("equipment", [])
	var equipment_names: Array[String] = []
	for item in equipped:
		if item is Dictionary:
			equipment_names.append(str(item.get("name", item.get("id", "Item"))))
	(_player_page.get_node("Summary/EquipmentNote") as Label).text = "Equipped: " \
		+ (", ".join(equipment_names) if not equipment_names.is_empty() else "nothing")


func _fill_stat_list(parent: VBoxContainer, values: Dictionary) -> void:
	for child in parent.get_children(): child.queue_free()
	var keys: Array = values.keys()
	keys.sort()
	for key in keys:
		var row := HBoxContainer.new()
		var name_label := Label.new()
		name_label.text = str(key)
		name_label.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		var value_label := Label.new()
		value_label.text = str(values[key])
		row.add_child(name_label)
		row.add_child(value_label)
		parent.add_child(row)


func _populate_inventory(items: Array) -> void:
	_inventory_items = items
	_equip_item_button.visible = false
	_inventory_tree.clear()
	var root := _inventory_tree.create_item()
	for item_value in _inventory_items:
		if not item_value is Dictionary: continue
		var item: Dictionary = item_value
		var row := _inventory_tree.create_item(root)
		var item_owner := str(item.get("owner_id", ""))
		var stolen_if_taken := _inventory_owned_by_other or (not item_owner.is_empty()
			and item_owner.to_lower() != "player")
		row.set_text(1, str(item.get("name", item.get("id", "Unknown item"))))
		if stolen_if_taken:
			row.set_custom_color(1, Color("#d85d58"))
		row.set_text(2, "%.2f" % float(item.get("weight", 0.0)))
		row.set_text(3, str(item.get("value", 0)))
		row.set_text(4, str(item.get("count", 1)))
		row.set_metadata(0, item)
		var icon: Texture2D = item.get("icon", null)
		var image: Image
		var icon_path := str(item.get("icon_path", ""))
		if icon == null and not icon_path.is_empty() and _runtime != null and _runtime.has_method("load_asset_image"):
			image = _runtime.load_asset_image(icon_path)
		if (icon == null or image == null or image.is_empty()) and _runtime != null and _runtime.has_method("load_item_icon"):
			image = _runtime.load_item_icon(str(item.get("id", "")))
		if image != null and not image.is_empty():
			icon = _make_item_icon(image)
		if icon == null:
			icon = ITEM_FALLBACK_ICON
		if icon != null: row.set_icon(0, icon)
	_empty_inventory.visible = _inventory_items.is_empty()
	_inventory_tree.visible = not _inventory_items.is_empty()


func _make_item_icon(source: Image) -> Texture2D:
	var image := source.duplicate()
	var largest := maxi(image.get_width(), image.get_height())
	if largest > ITEM_ICON_SIZE:
		var scale := float(ITEM_ICON_SIZE) / float(largest)
		image.resize(maxi(1, roundi(image.get_width() * scale)),
			maxi(1, roundi(image.get_height() * scale)), Image.INTERPOLATE_LANCZOS)
	return ImageTexture.create_from_image(image)


func _on_inventory_selected() -> void:
	var selected := _inventory_tree.get_selected()
	if selected == null: return
	var item: Dictionary = selected.get_metadata(0)
	var item_owner := str(item.get("owner_id", ""))
	var stolen_if_taken := _inventory_owned_by_other or (not item_owner.is_empty()
		and item_owner.to_lower() != "player")
	_take_stack_button.disabled = int(item.get("count", 0)) <= 0 or stolen_if_taken
	var item_kind := int(item.get("kind", -1))
	var can_equip := item_kind in [0, 1, 2] and str(_profile.get("inventory_owner", "")).is_empty()
	_equip_item_button.visible = can_equip
	_equip_item_button.disabled = not can_equip
	_equip_item_button.text = "Unequip" if bool(item.get("equipped", false)) else "Equip"
	_item_name.text = str(item.get("name", item.get("id", "Unknown item")))
	_item_name.add_theme_color_override("font_color", Color("#d85d58") if stolen_if_taken else Color("#e7dfce"))
	var stats := ["Weight %.2f" % float(item.get("weight", 0.0)),
		"Value %s" % str(item.get("value", 0)), "Count %s" % str(item.get("count", 1))]
	if int(item.get("weapon_type", -1)) >= 0:
		stats.append("Chop %d–%d" % [int(item.get("chop_min", 0)), int(item.get("chop_max", 0))])
		stats.append("Slash %d–%d" % [int(item.get("slash_min", 0)), int(item.get("slash_max", 0))])
		stats.append("Thrust %d–%d" % [int(item.get("thrust_min", 0)), int(item.get("thrust_max", 0))])
		stats.append("Speed %.2f  Reach %.2f" % [float(item.get("weapon_speed", 0.0)), float(item.get("weapon_reach", 0.0))])
	if int(item.get("armor_type", -1)) >= 0:
		stats.append("Armor %d" % int(item.get("armor_rating", 0)))
	_item_stats.text = "     ".join(stats)
	_refresh_item_model_preview(item)
	var item_id := str(item.get("id", ""))
	if item_id == _last_icon_id: return
	_last_icon_id = item_id
	var image: Image
	var icon_path := str(item.get("icon_path", ""))
	if _runtime != null and not icon_path.is_empty() and _runtime.has_method("load_asset_image"):
		image = _runtime.load_asset_image(icon_path)
	if _runtime != null and _runtime.has_method("load_item_icon"):
		if image == null or image.is_empty():
			image = _runtime.load_item_icon(item_id)
	if image != null and not image.is_empty():
		_item_icon.texture = _make_item_icon(image)
	else:
		_item_icon.texture = ITEM_FALLBACK_ICON


func _refresh_item_model_preview(item: Dictionary) -> void:
	if _item_model_viewport == null:
		return
	if is_instance_valid(_item_model_root):
		_item_model_root.queue_free()
		_item_model_root = null
	if _runtime == null or not _runtime.has_method("build_tes3_item_preview"):
		return
	_item_model_root = _runtime.call("build_tes3_item_preview", str(item.get("id", ""))) as Node3D
	if _item_model_root != null:
		_item_model_viewport.add_child(_item_model_root)


func _black_preview_style() -> StyleBoxFlat:
	var style := StyleBoxFlat.new()
	style.bg_color = Color.BLACK
	style.border_color = Color("#4c3c27")
	style.set_border_width_all(1)
	return style


func _request_equipment_toggle() -> void:
	var selected := _inventory_tree.get_selected()
	if selected == null: return
	var item: Dictionary = selected.get_metadata(0)
	inventory_equipment_requested.emit(str(item.get("id", "")), not bool(item.get("equipped", false)))


func _request_inventory_transfer(take_from_container: bool) -> void:
	var selected := _inventory_tree.get_selected()
	if selected == null:
		return
	var item: Dictionary = selected.get_metadata(0)
	var item_owner := str(item.get("owner_id", ""))
	if _inventory_owned_by_other or (not item_owner.is_empty()
			and item_owner.to_lower() != "player"):
		_inventory_status.text = "This item belongs to someone else. Theft rules are not implemented yet."
		return
	inventory_transfer_requested.emit(str(item.get("id", "")),
		int(item.get("count", 0)), take_from_container)


func update_inventory(items: Array, status: String = "") -> void:
	_profile["inventory"] = items
	_populate_inventory(items)
	_inventory_status.text = status


func update_equipment(items: Array) -> void:
	_profile["equipment"] = items
	_populate_profile()
	_refresh_player_preview()


func _refresh_player_preview() -> void:
	if _player_preview_viewport == null:
		return
	if is_instance_valid(_player_preview_root):
		_player_preview_root.queue_free()
		_player_preview_root = null
	if _runtime == null or not _runtime.has_method("build_tes3_player_preview"):
		return
	var race_id := str(_profile.get("race_id", ""))
	if race_id.is_empty():
		return
	_player_preview_root = _runtime.call("build_tes3_player_preview", race_id,
		bool(_profile.get("female", false))) as Node3D
	if _player_preview_root != null:
		_player_preview_viewport.add_child(_player_preview_root)


func _select_page(page_name: String) -> void:
	_current_page = page_name if ["Inventory", "Player", "Spells"].has(page_name) else "Inventory"
	_heading.text = _current_page.to_upper()
	for page in _page_host.get_children(): page.visible = page.name == _current_page
	for i in _page_buttons.size():
		_page_buttons[i].disabled = SCREEN_DEFS[i]["name"] == _current_page


func _page_index() -> int:
	for i in SCREEN_DEFS.size():
		if SCREEN_DEFS[i]["name"] == _current_page:
			return i
	return 0


func _input(event: InputEvent) -> void:
	if not visible: return
	if event.is_action_pressed("ui_cancel"):
		closed.emit()
		get_viewport().set_input_as_handled()
	elif event.is_action_pressed("ui_left"):
		var index: int = _page_index()
		_select_page(SCREEN_DEFS[(index + 2) % 3]["name"])
		get_viewport().set_input_as_handled()
	elif event.is_action_pressed("ui_right"):
		var index: int = _page_index()
		_select_page(SCREEN_DEFS[(index + 1) % 3]["name"])
		get_viewport().set_input_as_handled()
