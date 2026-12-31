extends PanelContainer
class_name LauncherBetaSaveInfo

@onready var title: Label = $Margin/Content/Title
@onready var summary: Label = $Margin/Content/Summary
@onready var required_plugins: Label = $Margin/Content/RequiredPlugins
@onready var thumbnail: TextureRect = $Margin/Content/Thumbnail


func show_save(info: Dictionary) -> void:
	title.text = str(info.get("character_name", "Save information"))
	var lines := PackedStringArray()
	lines.append(str(info.get("path", "")))
	lines.append(str(info.get("format", "Save file")))
	var cell := str(info.get("current_cell", "")).strip_edges()
	if not cell.is_empty():
		lines.append("Location: %s" % cell)
	var level := int(info.get("level", 0))
	if level > 0:
		lines.append("Level %d" % level)
	var play_seconds := float(info.get("time_played_seconds", 0.0))
	if play_seconds > 0.0:
		lines.append("Play time: %d h %02d min" % [int(play_seconds / 3600.0), int(play_seconds / 60.0) % 60])
	var description := str(info.get("description", "")).strip_edges()
	if not description.is_empty():
		lines.append(description)
	summary.text = "\n".join(lines)
	var plugins := PackedStringArray()
	for plugin in info.get("required_plugins", PackedStringArray()):
		plugins.append(str(plugin))
	required_plugins.text = "Required plugins\n%s" % ("\n".join(plugins) if not plugins.is_empty() else "Not recorded")
	thumbnail.texture = null
	var jpeg: PackedByteArray = info.get("screenshot_jpeg", PackedByteArray())
	if not jpeg.is_empty():
		var image := Image.new()
		if image.load_jpg_from_buffer(jpeg) == OK:
			thumbnail.texture = ImageTexture.create_from_image(image)
	thumbnail.visible = thumbnail.texture != null
	if not bool(info.get("readable", false)):
		summary.text = str(info.get("error", "Could not inspect this save file."))


func clear_info(message: String = "Select a save file to inspect its metadata.") -> void:
	title.text = "Save information"
	summary.text = message
	required_plugins.text = "Required plugins"
	thumbnail.texture = null
	thumbnail.hide()
