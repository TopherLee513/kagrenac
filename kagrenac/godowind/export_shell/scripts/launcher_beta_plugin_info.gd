extends PanelContainer
class_name LauncherBetaPluginInfo

@onready var title: Label = $Margin/Content/Title
@onready var filename: Label = $Margin/Content/Filename
@onready var detail: Label = $Margin/Content/Detail


func show_header(plugin_name: String, header: Dictionary) -> void:
	title.text = str(header.get("author", "No author specified"))
	filename.text = plugin_name
	var parts := PackedStringArray()
	parts.append("Master" if bool(header.get("is_master", false)) else "Plugin")
	if header.has("version"):
		parts.append("Version %s" % str(header.get("version")))
	if header.has("num_records"):
		parts.append("%d records" % int(header.get("num_records", 0)))
	var description := str(header.get("description", "")).strip_edges()
	if not description.is_empty():
		parts.append(description)
	var masters := PackedStringArray()
	for master in header.get("masters", []):
		masters.append(str(master.get("name", "")))
	if not masters.is_empty():
		parts.append("Requires: %s" % ", ".join(masters))
	detail.text = "\n".join(parts)


func clear_info() -> void:
	title.text = "Plugin information"
	filename.text = "Select a plugin to inspect its header."
	detail.text = "The plugin HEDR and master dependencies will appear here."
