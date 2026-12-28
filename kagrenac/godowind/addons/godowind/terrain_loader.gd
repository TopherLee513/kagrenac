extends RefCounted

## Shared Bethesda game settings and terrain-camera helper.
## The running scene and the editor dock both use user://godowind.cfg.

const CONFIG_PATH := "user://godowind.cfg"

static var _android_sdk_level := -1


static func android_sdk_level() -> int:
	if OS.get_name() != "Android":
		return 0
	if _android_sdk_level == -1:
		# Avoid JNI calls during launcher startup. The platform property is enough
		# to distinguish legacy runtime storage permissions from Android 11+.
		var output: Array = []
		_android_sdk_level = 0
		if OS.execute("/system/bin/getprop", ["ro.build.version.sdk"], output) == 0 and not output.is_empty():
			_android_sdk_level = str(output[0]).strip_edges().to_int()
	return _android_sdk_level


static func normalize_game_id(game_id: String) -> String:
	var id := game_id.strip_edges().to_lower()
	if id == "morrowind" or id.is_empty():
		return "tes3"
	if id == "oblivion":
		return "tes4"
	if id == "fallout3" or id == "fallout 3":
		return "fo3"
	if id == "falloutnv" or id == "new vegas" or id == "newvegas":
		return "fnv"
	return id


static func install_key(game_id: String) -> String:
	match normalize_game_id(game_id):
		"tes4": return "oblivion_install"
		"fo3": return "fallout3_install"
		"fnv": return "falloutnv_install"
		_: return "morrowind_install"


static func load_settings() -> Dictionary:
	var data := {
		"game_id": "tes3",
		"morrowind_install": "",
		"oblivion_install": "",
		"fallout3_install": "",
		"falloutnv_install": "",
		"plugins": PackedStringArray(),
		"grid_x": -2,
		"grid_y": -9,
		"radius": 1,
		"media_output": "res://data_files/tes3",
		"audio_volume": 1.0,
		"display_width": 1280,
		"display_height": 720,
		"fullscreen": false,
		"render_distance": 8000.0,
		"screen_saturation": 1.0,
		"screen_brightness": 1.0,
		"cell_shading": false,
		"enhanced_shaders": false,
		"terrain_effects": false,
		"ground_coverage": false,
		"save_path": "",
		"selected_save": "",
	}
	var cfg := ConfigFile.new()
	if cfg.load(CONFIG_PATH) != OK:
		return data
	data["game_id"] = normalize_game_id(str(cfg.get_value("game", "active", "tes3")))
	data["morrowind_install"] = str(cfg.get_value("game", "morrowind_install", ""))
	data["oblivion_install"] = str(cfg.get_value("game", "oblivion_install", ""))
	data["fallout3_install"] = str(cfg.get_value("game", "fallout3_install", ""))
	data["falloutnv_install"] = str(cfg.get_value("game", "falloutnv_install", ""))
	var plugins: Variant = cfg.get_value("game", "selected_plugins", PackedStringArray())
	if plugins is PackedStringArray:
		data["plugins"] = plugins
	data["grid_x"] = int(cfg.get_value("game", "grid_x", -2))
	data["grid_y"] = int(cfg.get_value("game", "grid_y", -9))
	data["radius"] = int(cfg.get_value("game", "radius", 1))
	data["media_output"] = str(cfg.get_value("game", "media_output", "res://data_files/tes3"))
	data["audio_volume"] = clampf(float(cfg.get_value("display", "audio_volume", 1.0)), 0.0, 1.0)
	data["display_width"] = int(cfg.get_value("display", "width", 1280))
	data["display_height"] = int(cfg.get_value("display", "height", 720))
	data["fullscreen"] = bool(cfg.get_value("display", "fullscreen", false))
	data["render_distance"] = clampf(float(cfg.get_value("display", "render_distance", 8000.0)), 500.0, 20000.0)
	data["screen_saturation"] = clampf(float(cfg.get_value("display", "screen_saturation", 1.0)), 0.0, 2.0)
	data["screen_brightness"] = clampf(float(cfg.get_value("display", "screen_brightness", 1.0)), 0.0, 2.0)
	data["cell_shading"] = bool(cfg.get_value("display", "cell_shading", false))
	data["enhanced_shaders"] = bool(cfg.get_value("display", "enhanced_shaders", false))
	data["terrain_effects"] = bool(cfg.get_value("display", "terrain_effects", false))
	data["ground_coverage"] = bool(cfg.get_value("display", "ground_coverage", false))
	data["save_path"] = str(cfg.get_value("game", "save_path", ""))
	data["selected_save"] = str(cfg.get_value("game", "selected_save", ""))
	return data


static func save_settings(data: Dictionary) -> void:
	var cfg := ConfigFile.new()
	cfg.load(CONFIG_PATH)
	cfg.set_value("game", "active", normalize_game_id(str(data.get("game_id", "tes3"))))
	cfg.set_value("game", "morrowind_install", str(data.get("morrowind_install", "")))
	cfg.set_value("game", "oblivion_install", str(data.get("oblivion_install", "")))
	cfg.set_value("game", "fallout3_install", str(data.get("fallout3_install", "")))
	cfg.set_value("game", "falloutnv_install", str(data.get("falloutnv_install", "")))
	cfg.set_value("game", "selected_plugins", data.get("plugins", PackedStringArray()))
	cfg.set_value("game", "save_path", str(data.get("save_path", "")))
	cfg.set_value("game", "selected_save", str(data.get("selected_save", "")))
	cfg.set_value("game", "grid_x", int(data.get("grid_x", -2)))
	cfg.set_value("game", "grid_y", int(data.get("grid_y", -9)))
	cfg.set_value("game", "radius", int(data.get("radius", 1)))
	cfg.set_value("game", "media_output", str(data.get("media_output", "res://data_files/tes3")))
	cfg.set_value("display", "audio_volume", clampf(float(data.get("audio_volume", 1.0)), 0.0, 1.0))
	cfg.set_value("display", "width", int(data.get("display_width", 1280)))
	cfg.set_value("display", "height", int(data.get("display_height", 720)))
	cfg.set_value("display", "fullscreen", bool(data.get("fullscreen", false)))
	cfg.set_value("display", "render_distance", clampf(float(data.get("render_distance", 8000.0)), 500.0, 20000.0))
	cfg.set_value("display", "screen_saturation", clampf(float(data.get("screen_saturation", 1.0)), 0.0, 2.0))
	cfg.set_value("display", "screen_brightness", clampf(float(data.get("screen_brightness", 1.0)), 0.0, 2.0))
	cfg.set_value("display", "cell_shading", bool(data.get("cell_shading", false)))
	cfg.set_value("display", "enhanced_shaders", bool(data.get("enhanced_shaders", false)))
	cfg.set_value("display", "terrain_effects", bool(data.get("terrain_effects", false)))
	cfg.set_value("display", "ground_coverage", bool(data.get("ground_coverage", false)))
	cfg.save(CONFIG_PATH)


static func install_path_for(data: Dictionary) -> String:
	var key := install_key(str(data.get("game_id", "tes3")))
	return str(data.get(key, ""))


static func has_shared_storage_access() -> bool:
	if OS.get_name() != "Android":
		return true
	var permissions := OS.get_granted_permissions()
	if permissions.has("android.permission.MANAGE_EXTERNAL_STORAGE"):
		return true
	if not permissions.has("android.permission.READ_EXTERNAL_STORAGE"):
		return false
	if _android_sdk_level == -1:
		var output: Array = []
		_android_sdk_level = 0
		if OS.execute("/system/bin/getprop", ["ro.build.version.sdk"], output) == 0 and not output.is_empty():
			_android_sdk_level = str(output[0]).strip_edges().to_int()
	return _android_sdk_level > 0 and _android_sdk_level < 30
	return permissions.has("android.permission.READ_EXTERNAL_STORAGE")


static func find_install_path(game_id: String, configured_path: String) -> String:
	var id := normalize_game_id(game_id)
	var title := {"tes4": "Oblivion", "fo3": "Fallout 3", "fnv": "Fallout New Vegas"}.get(id, "Morrowind")
	var candidates := PackedStringArray([configured_path, OS.get_environment("DATA_FILES_PATH")])
	var roots := PackedStringArray([ProjectSettings.globalize_path("user://")])
	if OS.get_name() == "Android":
		if has_shared_storage_access():
			roots.append_array(PackedStringArray(["/storage/emulated/0", "/storage/emulated/0/Download", "/storage/emulated/0/Games"]))
			for volume in DirAccess.get_directories_at("/storage"):
				if volume not in ["emulated", "self"]:
					roots.append("/storage".path_join(volume))
	else:
		roots.append(OS.get_executable_path().get_base_dir())
		roots.append(OS.get_system_dir(OS.SYSTEM_DIR_DOCUMENTS))
	for root in roots:
		if not root.is_empty():
			candidates.append(root.path_join(title))
			candidates.append(root.path_join("Data Files"))
			candidates.append(root)
	for candidate in candidates:
		if candidate.is_empty():
			continue
		var folder := data_files_path(candidate)
		if not DirAccess.dir_exists_absolute(folder):
			continue
		for file in DirAccess.get_files_at(folder):
			if file.to_lower() == title.to_lower() + ".esm":
				if is_valid_master_file(folder.path_join(file), game_id):
					return folder
	return ""


static func identify_master_game(path: String) -> String:
	var expected_games := {
		"morrowind.esm": "tes3",
		"oblivion.esm": "tes4",
		"fallout3.esm": "fo3",
		"falloutnv.esm": "fnv",
	}
	var id := str(expected_games.get(path.get_file().to_lower(), ""))
	if id.is_empty():
		return ""
	var master := FileAccess.open(path, FileAccess.READ)
	if master == null or master.get_length() < 16:
		return ""
	var expected_header := "TES3" if id == "tes3" else "TES4"
	return id if master.get_buffer(4).get_string_from_ascii() == expected_header else ""


static func is_valid_master_file(path: String, game_id: String) -> bool:
	return identify_master_game(path) == normalize_game_id(game_id)


static func data_files_path(path: String) -> String:
	var selected := path.strip_edges().trim_suffix("/").trim_suffix("\\")
	var extension := selected.get_extension().to_lower()
	if extension in ["esm", "esp", "omwaddon"]:
		return selected.get_base_dir()
	var nested := selected.path_join("Data Files")
	return nested if DirAccess.dir_exists_absolute(nested) else selected


static func preferred_plugins(game_id: String, scanned: PackedStringArray) -> PackedStringArray:
	var id := normalize_game_id(game_id)
	var names := PackedStringArray([{"tes4": "Oblivion.esm", "fo3": "Fallout3.esm", "fnv": "FalloutNV.esm"}.get(id, "Morrowind.esm")])
	if id == "tes3":
		names.append_array(PackedStringArray(["Tribunal.esm", "Bloodmoon.esm"]))
	var out := PackedStringArray()
	for wanted in names:
		for plugin in scanned:
			if plugin.to_lower() == wanted.to_lower():
				out.append(plugin)
	return out


static func frame_camera(camera: Camera3D, terrain: Node3D) -> void:
	var box := AABB()
	var found := false
	for child in terrain.get_children():
		var mesh_node := child.get_node_or_null("LAND") as MeshInstance3D
		if mesh_node == null or mesh_node.mesh == null:
			continue
		var part := mesh_node.get_aabb()
		part.position += mesh_node.global_position
		if not found:
			box = part
			found = true
		else:
			box = box.merge(part)
	if not found:
		return
	var center := box.get_center()
	var lift := maxf(box.size.y, 8.0) + 30.0
	var back := maxf(box.size.z, 20.0) * 0.65
	camera.global_position = center + Vector3(0.0, lift, back)
	camera.look_at(center, Vector3.UP)
