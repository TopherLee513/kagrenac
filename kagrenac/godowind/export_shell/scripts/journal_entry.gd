extends PanelContainer
class_name GodowindJournalEntry

@onready var _heading: Label = %Heading
@onready var _body: RichTextLabel = %Body


func set_entry(entry: Dictionary) -> void:
	_heading.text = str(entry.get("quest_title", entry.get("quest_id", "Journal")))
	_body.text = str(entry.get("text", ""))
