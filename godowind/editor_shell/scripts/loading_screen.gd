extends CanvasLayer

const FALLBACK = preload("res://splash.png")
const HINTS := [
	"Place the crosshair over an item to see its name, weight, and value.",
	"Select a game folder or its Data Files directory in the launcher.",
	"The launcher’s Options panel controls the starting exterior cell and preview radius."
]

var caption := Label.new()
var progress := ProgressBar.new()
var _detail := Label.new()
var _hint := Label.new()
var _art := TextureRect.new()
var _paths := PackedStringArray()
var _index := 0


func _ready() -> void:
	layer = 40
	hide()
	var background := ColorRect.new()
	background.color = Color(0.035, 0.04, 0.043)
	add_child(background)
	background.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var row := HBoxContainer.new()
	background.add_child(row)
	row.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	row.add_theme_constant_override("separation", 0)
	row.resized.connect(func(): row.vertical = background.size.x < background.size.y)
	row.vertical = background.size.x < background.size.y

	var art_panel := Control.new()
	art_panel.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	art_panel.size_flags_vertical = Control.SIZE_EXPAND_FILL
	art_panel.size_flags_stretch_ratio = 1.12
	art_panel.clip_contents = true
	row.add_child(art_panel)
	_art.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_art.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	_art.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_COVERED
	_art.texture = FALLBACK
	art_panel.add_child(_art)
	var art_shade := ColorRect.new()
	art_shade.color = Color(0.02, 0.025, 0.03, 0.2)
	art_shade.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	art_panel.add_child(art_shade)

	var margin := MarginContainer.new()
	margin.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	margin.size_flags_vertical = Control.SIZE_EXPAND_FILL
	margin.add_theme_constant_override("margin_left", 30)
	margin.add_theme_constant_override("margin_right", 42)
	margin.add_theme_constant_override("margin_top", 32)
	margin.add_theme_constant_override("margin_bottom", 32)
	row.add_child(margin)
	var details := VBoxContainer.new()
	details.alignment = BoxContainer.ALIGNMENT_CENTER
	details.add_theme_constant_override("separation", 16)
	margin.add_child(details)
	var brand := Label.new()
	brand.text = "KAGRENAC  /  GODOWIND"
	brand.add_theme_color_override("font_color", Color(0.74, 0.59, 0.35))
	brand.add_theme_font_size_override("font_size", 13)
	details.add_child(brand)
	caption.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	caption.add_theme_color_override("font_color", Color(0.96, 0.88, 0.72))
	caption.add_theme_font_size_override("font_size", 27)
	details.add_child(caption)
	progress.custom_minimum_size.y = 8
	progress.show_percentage = false
	progress.max_value = 1.0
	progress.value = 0.0
	progress.add_theme_stylebox_override("background", _progress_style(Color(0.16, 0.16, 0.15)))
	progress.add_theme_stylebox_override("fill", _progress_style(Color(0.68, 0.49, 0.25)))
	details.add_child(progress)
	_detail.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_detail.text = "Preparing game data and resolving content…"
	_detail.add_theme_color_override("font_color", Color(0.77, 0.78, 0.76))
	details.add_child(_detail)
	_hint.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_hint.add_theme_color_override("font_color", Color(0.56, 0.59, 0.58))
	_hint.add_theme_font_size_override("font_size", 14)
	details.add_child(_hint)


func _progress_style(color: Color) -> StyleBoxFlat:
	var style := StyleBoxFlat.new()
	style.bg_color = color
	style.set_corner_radius_all(4)
	return style


func reset_images() -> void:
	_paths.clear()
	_index = 0


func present(runtime: Node, message: String) -> void:
	if _paths.is_empty():
		_paths = runtime.list_splash_images()
	_art.texture = FALLBACK
	if not _paths.is_empty():
		var image: Image = runtime.load_splash_image(_paths[_index % _paths.size()])
		if image != null and not image.is_empty():
			_art.texture = ImageTexture.create_from_image(image)
	caption.text = message
	_detail.text = "Preparing game data and resolving content…"
	progress.value = 0.0
	_hint.text = HINTS[_index % HINTS.size()]
	_index += 1
	show()
	await get_tree().process_frame


func set_status(phase: String, current: int, total: int, item: String) -> void:
	caption.text = phase
	if total > 0:
		progress.max_value = total
		progress.value = clampi(current, 0, total)
		_detail.text = "%d of %d complete" % [current, total]
	else:
		progress.max_value = 1.0
		progress.value = 0.0
		_detail.text = "Working…"
	if not item.is_empty():
		_detail.text += "\n" + item
