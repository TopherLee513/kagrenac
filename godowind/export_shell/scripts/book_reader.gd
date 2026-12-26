extends CanvasLayer
class_name GodowindBookReader

signal closed

@onready var panel: PanelContainer = %BookPanel
@onready var title_label: Label = %BookTitle
@onready var close_button: Button = %CloseButton
@onready var text_label: RichTextLabel = %BookText


func _ready() -> void:
	layer = 40
	process_mode = Node.PROCESS_MODE_ALWAYS
	close_button.pressed.connect(closed.emit)
	get_viewport().size_changed.connect(_resize_panel)
	_resize_panel()
	hide()


func open_book(title: String, text: String) -> void:
	title_label.text = title
	text_label.text = text.replace("\\n", "\n")
	show()
	_resize_panel()
	close_button.grab_focus()


func _resize_panel() -> void:
	if not is_instance_valid(panel):
		return
	var size := get_viewport().get_visible_rect().size
	var width := minf(760.0, size.x - 28.0)
	var height := minf(720.0, size.y - 28.0)
	panel.offset_left = -width * 0.5
	panel.offset_right = width * 0.5
	panel.offset_top = -height * 0.5
	panel.offset_bottom = height * 0.5
