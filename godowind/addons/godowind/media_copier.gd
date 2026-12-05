extends RefCounted

## Copies selected loose Data Files folders into a Godot project's res:// tree.


static func copy_categories(
		data_files: String, destination: String, categories: PackedStringArray,
		runtime: Object = null, convert_dds: bool = false, convert_video: bool = false) -> Dictionary:
	var output := destination.simplify_path()
	if not output.begins_with("res://") or output.contains("/../"):
		return {"ok": false, "error": "Media output must be inside the Godot project (res://)."}
	if data_files.strip_edges().is_empty():
		return {"ok": false, "error": "Set the loose Data Files directory first."}
	var summary := {"copied": 0, "skipped": 0, "errors": PackedStringArray()}
	var output_base := output.trim_suffix("/") if output != "res://" else "res://"
	var separator := "" if output_base.ends_with("/") else "/"
	for category in categories:
		var folder := category.strip_edges()
		if folder.is_empty() or folder.contains("/") or folder.contains("\\") or folder in [".", ".."]:
			continue
		var source := data_files.path_join(folder)
		if not DirAccess.dir_exists_absolute(source):
			summary["errors"].append("Missing loose folder: %s" % source)
			continue
		_copy_folder(source, "%s%s%s" % [output_base, separator, folder], summary,
			runtime, convert_dds, convert_video, folder)
	var errors: PackedStringArray = summary["errors"]
	return {
		"ok": int(summary["copied"]) > 0 or int(summary["skipped"]) > 0,
		"copied": summary["copied"],
		"skipped": summary["skipped"],
		"errors": errors,
		"destination": output,
	}


static func copy_archive(
		runtime: Object, destination: String, categories: PackedStringArray,
		convert_dds: bool = false, convert_video: bool = false) -> Dictionary:
	var output := destination.simplify_path()
	if not output.begins_with("res://") or output.contains("/../"):
		return {"ok": false, "error": "Media output must be inside the Godot project (res://)."}
	var selected := {}
	for category in categories:
		selected[category.to_lower()] = true
	var summary := {"copied": 0, "skipped": 0, "errors": PackedStringArray()}
	var output_base := output.trim_suffix("/") if output != "res://" else "res://"
	var separator := "" if output_base.ends_with("/") else "/"
	var entries: PackedStringArray = runtime.call("list_media_archive_entries")
	for entry in entries:
		var relative := entry.replace("\\", "/")
		if relative.begins_with("/") or relative.contains(":"):
			summary["errors"].append("Skipped unsafe archive path: %s" % entry)
			continue
		var parts := relative.split("/", false)
		if parts.size() < 2 or parts.has(".") or parts.has("..") or not selected.has(parts[0].to_lower()):
			continue
		relative = "/".join(parts)
		var is_dds := convert_dds and relative.to_lower().ends_with(".dds")
		var is_video := convert_video and parts[0].to_lower() == "video" and relative.to_lower().ends_with(".bik")
		var output_relative := relative.get_basename() + ".png" if is_dds else relative.get_basename() + ".ogv" if is_video else relative
		var destination_file := "%s%s%s" % [output_base, separator, output_relative]
		if FileAccess.file_exists(destination_file):
			summary["skipped"] += 1
			continue
		var parent := destination_file.get_base_dir()
		var mkdir_error := DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(parent))
		if mkdir_error != OK:
			summary["errors"].append("Could not create %s (error %d)." % [parent, mkdir_error])
			continue
		var bytes: PackedByteArray = runtime.call("read_media_archive_entry", entry)
		if bytes.is_empty():
			summary["errors"].append(str(runtime.call("get_last_error")))
			continue
		if is_video:
			var temporary_input := "user://godowind_media_conversion".path_join(relative)
			var temporary_absolute := ProjectSettings.globalize_path(temporary_input)
			var temp_mkdir_error := DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(temporary_input.get_base_dir()))
			if temp_mkdir_error != OK:
				summary["errors"].append("Could not create temporary video folder (error %d)." % temp_mkdir_error)
				continue
			var temp_file := FileAccess.open(temporary_input, FileAccess.WRITE)
			if temp_file == null:
				summary["errors"].append("Could not stage BSA video %s for conversion." % entry)
				continue
			temp_file.store_buffer(bytes)
			temp_file.close()
			var converted := bool(runtime.call("convert_video_to_ogv", temporary_absolute,
				ProjectSettings.globalize_path(destination_file)))
			DirAccess.remove_absolute(temporary_absolute)
			if not converted:
				summary["errors"].append(str(runtime.call("get_last_error")))
				continue
			summary["copied"] += 1
			continue
		if convert_dds and relative.to_lower().ends_with(".dds"):
			var image: Image = runtime.call("decode_dds_bytes", bytes)
			if image == null or image.is_empty():
				summary["errors"].append(str(runtime.call("get_last_error")))
				continue
			var save_error := image.save_png(ProjectSettings.globalize_path(destination_file))
			if save_error != OK:
				summary["errors"].append("Could not save converted texture %s (error %d)." % [destination_file, save_error])
				continue
			summary["copied"] += 1
			continue
		var file := FileAccess.open(destination_file, FileAccess.WRITE)
		if file == null:
			summary["errors"].append("Could not write %s." % destination_file)
			continue
		file.store_buffer(bytes)
		var write_error := file.get_error()
		file.close()
		if write_error != OK:
			DirAccess.remove_absolute(ProjectSettings.globalize_path(destination_file))
			summary["errors"].append("Write failed for %s (error %d)." % [destination_file, write_error])
		else:
			summary["copied"] += 1
	var errors: PackedStringArray = summary["errors"]
	return {
		"ok": int(summary["copied"]) > 0 or int(summary["skipped"]) > 0,
		"copied": summary["copied"],
		"skipped": summary["skipped"],
		"errors": errors,
		"destination": output,
	}


static func _copy_folder(
		source: String, destination: String, summary: Dictionary,
		runtime: Object, convert_dds: bool, convert_video: bool, category: String) -> void:
	var source_dir := DirAccess.open(source)
	if source_dir == null:
		summary["errors"].append("Could not open loose folder: %s" % source)
		return
	var mkdir_error := DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(destination))
	if mkdir_error != OK:
		summary["errors"].append("Could not create project folder %s (error %d)." % [destination, mkdir_error])
		return
	for filename in source_dir.get_files():
		var source_file := source.path_join(filename)
		var is_video := convert_video and category.to_lower() == "video" and filename.to_lower().ends_with(".bik")
		var output_name := filename.get_basename() + ".png" if convert_dds and filename.to_lower().ends_with(".dds") else filename.get_basename() + ".ogv" if is_video else filename
		var destination_file := destination.path_join(output_name)
		if FileAccess.file_exists(destination_file):
			summary["skipped"] += 1
			continue
		if is_video:
			if runtime == null:
				summary["errors"].append("Godowind GDExtension is required to convert BIK videos.")
				continue
			var converted := bool(runtime.call("convert_video_to_ogv",
				ProjectSettings.globalize_path(source_file), ProjectSettings.globalize_path(destination_file)))
			if not converted:
				summary["errors"].append(str(runtime.call("get_last_error")))
				continue
			summary["copied"] += 1
			continue
		var input := FileAccess.open(source_file, FileAccess.READ)
		if input == null:
			summary["errors"].append("Could not read %s." % source_file)
			continue
		var bytes := input.get_buffer(input.get_length())
		var read_error := input.get_error()
		input.close()
		if read_error != OK:
			summary["errors"].append("Read failed for %s (error %d)." % [source_file, read_error])
			continue
		if convert_dds and filename.to_lower().ends_with(".dds"):
			if runtime == null:
				summary["errors"].append("Godowind GDExtension is required to convert DDS textures.")
				continue
			var image: Image = runtime.call("decode_dds_bytes", bytes)
			if image == null or image.is_empty():
				summary["errors"].append(str(runtime.call("get_last_error")))
				continue
			var save_error := image.save_png(ProjectSettings.globalize_path(destination_file))
			if save_error != OK:
				summary["errors"].append("Could not save converted texture %s (error %d)." % [destination_file, save_error])
				continue
			summary["copied"] += 1
			continue
		var output := FileAccess.open(destination_file, FileAccess.WRITE)
		if output == null:
			summary["errors"].append("Could not write %s." % destination_file)
			continue
		output.store_buffer(bytes)
		var write_error := output.get_error()
		output.close()
		if write_error != OK:
			DirAccess.remove_absolute(ProjectSettings.globalize_path(destination_file))
			summary["errors"].append("Write failed for %s (error %d)." % [destination_file, write_error])
		else:
			summary["copied"] += 1
	for child in source_dir.get_directories():
		_copy_folder(source.path_join(child), destination.path_join(child), summary,
			runtime, convert_dds, convert_video, category)
