extends CanvasLayer
class_name GodowindJournalWindow

signal closed

@export var entry_scene: PackedScene
@onready var _panel: PanelContainer = $Panel
@onready var _entries: VBoxContainer = %Entries
@onready var _empty_label: Label = %EmptyLabel
@onready var _close_button: Button = %CloseButton


func _ready() -> void:
	_close_button.pressed.connect(closed.emit)
	process_mode = Node.PROCESS_MODE_ALWAYS
	var viewport_size := get_viewport().get_visible_rect().size
	var panel_width := minf(820.0, maxf(300.0, viewport_size.x - 24.0))
	var panel_height := minf(660.0, maxf(250.0, viewport_size.y - 24.0))
	_panel.offset_left = -panel_width * 0.5
	_panel.offset_right = panel_width * 0.5
	_panel.offset_top = -panel_height * 0.5
	_panel.offset_bottom = panel_height * 0.5


func open_entries(journal_entries: Array) -> void:
	for child in _entries.get_children():
		if child != _empty_label:
			child.queue_free()
	_empty_label.visible = journal_entries.is_empty()
	for entry_value in journal_entries:
		if not entry_value is Dictionary or entry_scene == null:
			continue
		var entry := entry_scene.instantiate() as GodowindJournalEntry
		_entries.add_child(entry)
		entry.set_entry(entry_value)
	show()
