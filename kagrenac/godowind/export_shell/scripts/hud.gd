extends CanvasLayer
class_name GodowindHUD

signal sneak_toggle_requested

@onready var location_card: PanelContainer = %LocationCard
@onready var location_icon: TextureRect = %LocationIcon
@onready var location_label: Label = %LocationLabel
@onready var notification_card: PanelContainer = %NotificationCard
@onready var notification_list: VBoxContainer = %NotificationList
@onready var world_status_card: PanelContainer = %WorldStatusCard
@onready var day_night_icon: TextureRect = %DayNightIcon
@onready var phase_label: Label = %PhaseLabel
@onready var clock_label: Label = %ClockLabel
@onready var date_label: Label = %DateLabel
@onready var weather_icon: TextureRect = %WeatherIcon
@onready var weather_label: Label = %WeatherLabel
@onready var debug_label: Label = %DebugHud
@onready var minimap: GodowindMiniMap = %Minimap
@onready var _magic_effect_row: HBoxContainer = %MagicEffectRow
@onready var _sneak_button: Button = %SneakButton
@onready var _sneak_status: Label = %SneakStatus
var _location_notice_remaining := 0.0
var _location_layout_revision := 0
var _notifications: Array[Dictionary] = []
func _ready() -> void:
	location_label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	location_card.hide()
	notification_card.hide()
	_sneak_button.icon = preload("res://icons/touch_sneak.svg")
	_sneak_button.text = ""
	_sneak_button.tooltip_text = "Toggle sneak (Ctrl)"
	_sneak_button.pressed.connect(sneak_toggle_requested.emit)
	set_sneak_state(false)


func set_sneak_state(enabled: bool) -> void:
	_sneak_status.text = "SNEAK ON · AWARENESS N/A" if enabled else "SNEAK OFF"
	_sneak_status.visible = true
	_sneak_button.button_pressed = enabled


func _process(delta: float) -> void:
	if _location_notice_remaining > 0.0:
		_location_notice_remaining = maxf(0.0, _location_notice_remaining - delta)
		if _location_notice_remaining == 0.0:
			location_card.hide()
	for index in range(_notifications.size() - 1, -1, -1):
		_notifications[index].remaining = float(_notifications[index].remaining) - delta
		if float(_notifications[index].remaining) <= 0.0:
			var expired := _notifications[index].label as Label
			if is_instance_valid(expired): expired.queue_free()
			_notifications.remove_at(index)
	notification_card.visible = not _notifications.is_empty()


func show_location_notice(text: String, duration: float = 4.0) -> void:
	location_label.text = text
	_location_notice_remaining = maxf(0.0, duration)
	location_card.visible = _location_notice_remaining > 0.0
	_fit_location_card()


func show_notification(text: String, duration: float = 5.0) -> void:
	var label := Label.new()
	label.text = text
	label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	label.add_theme_font_size_override("font_size", 13)
	label.add_theme_color_override("font_color", Color("#eee0bd"))
	label.mouse_filter = Control.MOUSE_FILTER_IGNORE
	label.custom_minimum_size.x = 252.0
	if _notifications.size() >= 4:
		var oldest: Dictionary = _notifications.pop_front()
		var oldest_label := oldest.label as Label
		if is_instance_valid(oldest_label): oldest_label.queue_free()
	notification_list.add_child(label)
	_notifications.append({"label": label, "remaining": maxf(duration, 0.5)})
	notification_card.show()
	_layout_notification_card()


func notify_quest_update(title: String, detail: String = "") -> void:
	var message := "Quest updated: %s" % title
	if not detail.is_empty():
		message += "\n" + detail
	show_notification(message, 8.0)


func notify_health_update(current: float, maximum: float) -> void:
	show_notification("Health: %d / %d" % [roundi(current), roundi(maximum)], 4.0)


func set_magic_icons(entries: Array, runtime: Node) -> void:
	for child in _magic_effect_row.get_children():
		child.queue_free()
	for entry_value in entries:
		if not entry_value is Dictionary:
			continue
		var entry: Dictionary = entry_value
		var icon := TextureRect.new()
		icon.custom_minimum_size = Vector2(22.0, 22.0)
		icon.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
		icon.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
		icon.mouse_filter = Control.MOUSE_FILTER_IGNORE
		icon.texture = preload("res://icons/touch_spells.svg")
		var icon_path := str(entry.get("icon_path", ""))
		if runtime != null and not icon_path.is_empty() and runtime.has_method("load_asset_image"):
			var image: Image = runtime.call("load_asset_image", icon_path)
			if image != null and not image.is_empty():
				var icon_image := image.duplicate()
				var scale := 22.0 / float(maxi(icon_image.get_width(), icon_image.get_height()))
				icon_image.resize(maxi(1, roundi(icon_image.get_width() * scale)),
					maxi(1, roundi(icon_image.get_height() * scale)), Image.INTERPOLATE_LANCZOS)
				icon.texture = ImageTexture.create_from_image(icon_image)
		var label := str(entry.get("name", entry.get("id", "Magic effect")))
		var duration := float(entry.get("duration", -1.0))
		if duration >= 0.0:
			label += " · %ds" % ceili(duration)
		icon.tooltip_text = label
		_magic_effect_row.add_child(icon)


func _fit_location_card() -> void:
	_location_layout_revision += 1
	var revision := _location_layout_revision
	var max_width := maxf(170.0, get_viewport().get_visible_rect().size.x - 24.0)
	location_label.custom_minimum_size.x = 0.0
	var text_width := location_label.get_minimum_size().x
	var card_width := clampf(text_width + 66.0, 170.0, minf(420.0, max_width))
	var label_width := card_width - 66.0
	location_label.custom_minimum_size.x = label_width
	if location_card.anchor_right >= 0.99:
		location_card.offset_left = -12.0 - card_width
		location_card.offset_right = -12.0
	else:
		location_card.offset_left = 18.0
		location_card.offset_right = 18.0 + card_width
	await get_tree().process_frame
	if revision != _location_layout_revision:
		return
	var card_top := location_card.offset_top
	location_card.offset_bottom = card_top + maxf(44.0, location_label.get_combined_minimum_size().y + 14.0)
	_layout_notification_card()


func _layout_notification_card() -> void:
	if notification_card == null:
		return
	notification_card.anchor_left = 1.0
	notification_card.anchor_right = 1.0
	notification_card.anchor_top = 0.0
	notification_card.anchor_bottom = 0.0
	notification_card.offset_left = -292.0
	notification_card.offset_right = -12.0
	notification_card.offset_top = location_card.offset_bottom + 8.0
	notification_card.offset_bottom = notification_card.offset_top + notification_card.get_combined_minimum_size().y


func hide_location_notice() -> void:
	_location_notice_remaining = 0.0
	location_card.hide()


func apply_touch_layout() -> void:
	world_status_card.size_flags_horizontal = Control.SIZE_SHRINK_BEGIN
	world_status_card.anchor_left = 0.0
	world_status_card.anchor_right = 0.0
	world_status_card.anchor_top = 0.0
	world_status_card.anchor_bottom = 0.0
	world_status_card.offset_left = 10.0
	world_status_card.offset_top = 10.0
	world_status_card.offset_right = 330.0
	world_status_card.offset_bottom = 66.0
	location_card.anchor_left = 1.0
	location_card.anchor_right = 1.0
	location_card.anchor_top = 0.0
	location_card.anchor_bottom = 0.0
	location_card.offset_left = -144.0
	location_card.offset_top = 148.0
	location_card.offset_right = -12.0
	location_card.offset_bottom = 194.0
	location_icon.custom_minimum_size = Vector2(18, 18)
	location_label.add_theme_font_size_override("font_size", 10)
	location_card.add_theme_constant_override("margin_left", 5)
	location_card.add_theme_constant_override("margin_right", 5)
	location_card.add_theme_constant_override("margin_top", 3)
	location_card.add_theme_constant_override("margin_bottom", 3)
	minimap.anchor_left = 1.0
	minimap.anchor_right = 1.0
	minimap.anchor_top = 0.0
	minimap.anchor_bottom = 0.0
	minimap.custom_minimum_size = Vector2(132, 132)
	minimap.offset_left = -144.0
	minimap.offset_top = 10.0
	minimap.offset_right = -12.0
	minimap.offset_bottom = 142.0
	location_label.add_theme_font_size_override("font_size", 14)
	day_night_icon.custom_minimum_size = Vector2(25, 25)
	weather_icon.custom_minimum_size = Vector2(25, 25)
	clock_label.add_theme_font_size_override("font_size", 16)
	date_label.add_theme_font_size_override("font_size", 8)
	phase_label.add_theme_font_size_override("font_size", 8)
	weather_label.add_theme_font_size_override("font_size", 9)
	debug_label.anchor_left = 0.0
	debug_label.anchor_right = 0.0
	debug_label.anchor_top = 1.0
	debug_label.anchor_bottom = 1.0
	debug_label.offset_left = 12.0
	debug_label.offset_right = 300.0
	debug_label.offset_top = -220.0
	debug_label.offset_bottom = -8.0
	_fit_location_card()
