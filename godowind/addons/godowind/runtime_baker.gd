extends RefCounted

## Saves live, Keening-backed runtime nodes as loadable Godot scenes in user data.

static func cache_scene_path(game_id: String, plugin_name: String, scene_name: String) -> String:
	var game := game_id.strip_edges().to_lower()
	if game not in ["tes3", "tes4", "fo3", "fnv"]:
		return ""
	var plugin := _safe_component(plugin_name, false)
	var scene := _safe_component(scene_name, true)
	if plugin.is_empty() or scene.is_empty():
		return ""
	if plugin.to_lower() == "kagrenac.km":
		return "user://data_files/%s/cells/%s.tscn" % [game, scene]
	return "user://data_files/%s/%s/scenes/%s.tscn" % [game, plugin, scene]


static func save_scene(root: Node, game_id: String, plugin_name: String, scene_name: String) -> Dictionary:
	if root == null or not root is Node3D:
		return {"ok": false, "error": "Choose a loaded 3D cell or world node to bake."}
	var path := cache_scene_path(game_id, plugin_name, scene_name)
	if path.is_empty():
		return {"ok": false, "error": "Game, plugin, or scene name is not valid."}
	if FileAccess.file_exists(path):
		return {"ok": false, "error": "Refusing to overwrite existing baked scene: %s" % path}
	var mkdir_error := DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(path.get_base_dir()))
	if mkdir_error != OK:
		return {"ok": false, "error": "Could not create baked scene directory (error %d)." % mkdir_error}

	var previous_owners: Array[Dictionary] = []
	_set_scene_owners(root, root, previous_owners)
	var packed := PackedScene.new()
	var pack_error := packed.pack(root)
	for entry in previous_owners:
		(entry["node"] as Node).owner = entry["owner"] as Node
	if pack_error != OK:
		return {"ok": false, "error": "Could not pack scene (error %d)." % pack_error}
	var save_error := ResourceSaver.save(packed, path)
	if save_error != OK:
		return {"ok": false, "error": "Could not save baked scene (error %d)." % save_error}
	return {"ok": true, "path": path}


static func settings_path(game_id: String, output_root: String = "user://data_files") -> String:
	var game := game_id.strip_edges().to_lower()
	if game not in ["tes3", "tes4", "fo3", "fnv"]:
		return ""
	return output_root.path_join(game).path_join("settings/morrowind_world_settings.json")


static func save_weather_settings(settings: Dictionary, game_id: String,
		output_root: String = "user://data_files") -> Dictionary:
	if game_id.strip_edges().to_lower() != "tes3":
		return {"ok": false, "error": "Morrowind.ini world settings can only be baked for TES3."}
	var path := settings_path(game_id, output_root)
	var error := DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(path.get_base_dir()))
	if error != OK:
		return {"ok": false, "error": "Could not create INI settings output directory (%d)." % error}
	var temporary_path := path + ".tmp"
	var file := FileAccess.open(temporary_path, FileAccess.WRITE)
	if file == null:
		return {"ok": false, "error": "Could not open baked settings file (%d)." % FileAccess.get_open_error()}
	file.store_string(JSON.stringify(settings, "\t"))
	file.flush()
	if file.get_error() != OK:
		var write_error := file.get_error()
		file.close()
		DirAccess.remove_absolute(ProjectSettings.globalize_path(temporary_path))
		return {"ok": false, "error": "Could not write baked settings file (%d)." % write_error}
	file.close()
	var absolute_path := ProjectSettings.globalize_path(path)
	var absolute_temp := ProjectSettings.globalize_path(temporary_path)
	if FileAccess.file_exists(path):
		DirAccess.remove_absolute(absolute_path)
	error = DirAccess.rename_absolute(absolute_temp, absolute_path)
	if error != OK:
		DirAccess.remove_absolute(absolute_temp)
		return {"ok": false, "error": "Could not finalize baked settings file (%d)." % error}
	return {"ok": true, "path": path}


static func _set_scene_owners(node: Node, scene_root: Node, previous_owners: Array[Dictionary]) -> void:
	for child in node.get_children():
		previous_owners.append({"node": child, "owner": child.owner})
		child.owner = scene_root
		_set_scene_owners(child, scene_root, previous_owners)


static func _safe_component(value: String, remove_extension: bool) -> String:
	var component := value.strip_edges().replace("\\", "/").get_file()
	if remove_extension:
		component = component.get_basename()
	var safe := ""
	for character in component:
		var code := character.unicode_at(0)
		if code >= 48 and code <= 57 or code >= 65 and code <= 90 or code >= 97 and code <= 122 or character in ["_", "-", "."]:
			safe += character
		elif character == " ":
			safe += "_"
	return safe.strip_edges().trim_prefix(".").trim_suffix(".")
