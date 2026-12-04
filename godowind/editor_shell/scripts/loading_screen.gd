extends CanvasLayer

const FALLBACK = preload("res://splash.png")
const HINTS := [
	"Place the crosshair over an item to see its name, weight, and value.",
	"Select a game folder or its Data Files directory in the launcher.",
	"The launcher’s Options panel controls the starting exterior cell and preview radius."
]

var caption := Label.new()
var _hint := Label.new()
var _art := TextureRect.new()
var _paths := PackedStringArray()
var _index := 0


func _ready() -> void:
	layer = 40
	hide()
	var background := ColorRect.new()
	background.color = Color(0.08, 0.065, 0.05)
	add_child(background)
	background.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var row := BoxContainer.new()
	background.add_child(row)
	row.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	background.resized.connect(func(): row.vertical = background.size.x < background.size.y)
	row.vertical = background.size.x < background.size.y
	_art.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	_art.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
	_art.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_art.size_flags_vertical = Control.SIZE_EXPAND_FILL
	_art.size_flags_stretch_ratio = 3
	row.add_child(_art)
	var margin := MarginContainer.new()
	margin.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	margin.size_flags_vertical = Control.SIZE_EXPAND_FILL
	for edge in ["left", "right", "top", "bottom"]:
		margin.add_theme_constant_override("margin_" + edge, 20)
	row.add_child(margin)
	var details := VBoxContainer.new()
	details.alignment = BoxContainer.ALIGNMENT_CENTER
	details.add_theme_constant_override("separation", 20)
	margin.add_child(details)
	caption.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	caption.add_theme_color_override("font_color", Color(0.92, 0.76, 0.47))
	details.add_child(caption)
	_hint.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	details.add_child(_hint)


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
	_hint.text = HINTS[_index % HINTS.size()]
	_index += 1
	show()
	await get_tree().process_frame
