extends SceneTree

const TerrainDock = preload("res://addons/godowind/terrain_dock.gd")
const TerrainBaker = preload("res://addons/godowind/terrain_baker.gd")
const MediaCopier = preload("res://addons/godowind/media_copier.gd")
const RuntimeBaker = preload("res://addons/godowind/runtime_baker.gd")


class ArchiveFixture extends RefCounted:
	var dds_data := PackedByteArray([1, 2, 3, 4])
	var decoder: Object

	func list_media_archive_entries() -> PackedStringArray:
		return PackedStringArray([
			"Music\\Special\\from_archive.ogg",
			"Music/../escape.ogg",
			"Video/unselected.dds",
			"Textures\\converted.dds",
			"Video\\intro.bik",
		])

	func read_media_archive_entry(entry: String) -> PackedByteArray:
		if entry == "Music\\Special\\from_archive.ogg":
			return PackedByteArray([9, 8, 7])
		if entry == "Textures\\converted.dds":
			return dds_data
		if entry == "Video\\intro.bik":
			return PackedByteArray([5, 6, 7, 8])
		return PackedByteArray()

	func decode_dds_bytes(bytes: PackedByteArray) -> Image:
		if decoder != null:
			return decoder.call("decode_dds_bytes", bytes)
		var image := Image.create(1, 1, false, Image.FORMAT_RGBA8)
		image.set_pixel(0, 0, Color(0.2, 0.4, 0.6, 1.0))
		return image

	func get_last_error() -> String:
		return "fixture entry is unavailable"

	func convert_video_to_ogv(input_path: String, output_path: String) -> bool:
		var input := FileAccess.open(input_path, FileAccess.READ)
		if input == null:
			return false
		var bytes := input.get_buffer(input.get_length())
		input.close()
		var output := FileAccess.open(output_path, FileAccess.WRITE)
		if output == null:
			return false
		output.store_buffer(bytes)
		output.close()
		return true


func _initialize() -> void:
	call_deferred("_run")


func _run() -> void:
	var dock = TerrainDock.new()
	root.add_child(dock)
	dock._build_ui()
	var tabs := dock.get_child(1) as TabContainer
	if tabs == null or tabs.get_tab_count() != 3:
		_fail("dock did not create Game & Load Order, Terrain, and Media tabs")
		return
	if tabs.get_tab_title(0) != "Game & Load Order":
		_fail("game and load order content is not in its named tab")
		return
	var page := tabs.get_child(0) as VBoxContainer
	if page == null or page.get_child(0) is not ScrollContainer:
		_fail("game and load order tab is not scrollable")
		return
	if not (dock._status.get_parent() is PanelContainer):
		_fail("persistent status panel is missing from the dock")
		return
	if tabs.get_tab_title(1) != "Terrain" or tabs.get_child(1).get_child(0) is not ScrollContainer:
		_fail("terrain controls are not in a scrollable Terrain tab")
		return
	if tabs.get_tab_title(2) != "Media" or tabs.get_child(2).get_child(0) is not ScrollContainer:
		_fail("media controls are not in a scrollable Media tab")
		return
	var terrain := Node3D.new()
	var tile := Node3D.new()
	tile.set_meta("kagrenac_grid_x", -3)
	tile.set_meta("kagrenac_grid_y", 7)
	var mesh_instance := MeshInstance3D.new()
	mesh_instance.name = "LAND"
	var mesh := ArrayMesh.new()
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = PackedVector3Array([Vector3.ZERO, Vector3.RIGHT, Vector3.UP])
	arrays[Mesh.ARRAY_INDEX] = PackedInt32Array([0, 1, 2])
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	mesh_instance.mesh = mesh
	tile.add_child(mesh_instance)
	terrain.add_child(tile)
	var cache_root := TerrainBaker.terrain_bake_dir("tes3")
	if cache_root != "res://data_files/tes3/Kagrenac.km/terrain":
		_fail("editor terrain bake did not use the canonical per-game project path")
		return
	var output := "%s/terrain_smoke_%d" % [cache_root, Time.get_ticks_usec()]
	var bake: Dictionary = TerrainBaker.bake_array_meshes(terrain, output)
	if not bool(bake.get("ok", false)) or int(bake.get("saved", 0)) != 1:
		_fail("terrain baker did not save the ArrayMesh fixture: %s" % str(bake.get("error", "unknown error")))
		return
	var baked := ResourceLoader.load(output + "/-3_7.res") as ArrayMesh
	if baked == null or baked.get_surface_count() != 1:
		_fail("saved terrain mesh did not reload with its ArrayMesh surface")
		return
	var packed := ResourceLoader.load(output + "/terrain_region.tscn") as PackedScene
	if packed == null:
		_fail("terrain bake did not create a reusable region scene")
		return
	var baked_scene := packed.instantiate()
	if baked_scene.get_child_count() != 1 or (baked_scene.get_child(0) as MeshInstance3D).mesh == null:
		_fail("baked region scene did not reference its saved ArrayMesh resource")
		return
	baked_scene.free()
	if bool(TerrainBaker.bake_array_meshes(terrain, output).get("ok", false)):
		_fail("terrain baker overwrote an existing output folder")
		return
	if bool(TerrainBaker.bake_array_meshes(terrain, "user://data_files/tes3/terrain_smoke_invalid").get("ok", false)):
		_fail("editor terrain baker accepted output outside res://data_files")
		return
	var cache_fixture := Node3D.new()
	cache_fixture.name = "SmokeCell"
	var cache_mesh := MeshInstance3D.new()
	cache_mesh.name = "GeneratedMesh"
	cache_mesh.mesh = mesh
	cache_fixture.add_child(cache_mesh)
	root.add_child(cache_fixture)
	var cache_scene_path := RuntimeBaker.cache_scene_path("tes3", "Morrowind.esm", "SmokeCell_%d" % Time.get_ticks_usec())
	if not cache_scene_path.begins_with("user://data_files/tes3/Morrowind.esm/scenes/"):
		_fail("runtime scene bake did not preserve the plugin-specific user-data path")
		return
	var scene_bake: Dictionary = RuntimeBaker.save_scene(cache_fixture, "tes3", "Morrowind.esm", cache_scene_path.get_file().get_basename())
	if not bool(scene_bake.get("ok", false)):
		_fail("runtime cell did not save as a loadable Godot scene: %s" % str(scene_bake.get("error", "unknown error")))
		return
	var cached_scene := ResourceLoader.load(cache_scene_path) as PackedScene
	if cached_scene == null:
		_fail("baked runtime scene did not reload with its generated mesh")
		return
	var cached_instance := cached_scene.instantiate()
	var cached_mesh := cached_instance.get_node_or_null("GeneratedMesh") as MeshInstance3D
	if cached_mesh == null or cached_mesh.mesh == null:
		_fail("baked runtime scene did not reload with its generated mesh")
		cached_instance.free()
		return
	cached_instance.free()
	var refused_overwrite: Dictionary = RuntimeBaker.save_scene(cache_fixture, "tes3", "Morrowind.esm", cache_scene_path.get_file().get_basename())
	if bool(refused_overwrite.get("ok", false)):
		_fail("runtime scene baker overwrote an existing resource")
		return
	cached_scene = null
	DirAccess.remove_absolute(ProjectSettings.globalize_path(cache_scene_path))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(cache_scene_path.get_base_dir()))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(cache_scene_path.get_base_dir().get_base_dir()))
	cache_fixture.free()
	DirAccess.remove_absolute(ProjectSettings.globalize_path(output + "/-3_7.res"))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(output + "/terrain_region.tscn"))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(output))
	DirAccess.remove_absolute(ProjectSettings.globalize_path("res://generated"))
	var suffix := str(Time.get_ticks_usec())
	var source := "user://kagrenac_media_smoke_%s" % suffix
	var source_file := source.path_join("Music").path_join("Special").path_join("theme.ogg")
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(source_file.get_base_dir()))
	var source_stream := FileAccess.open(source_file, FileAccess.WRITE)
	source_stream.store_buffer(PackedByteArray([0, 1, 2, 255]))
	source_stream.close()
	var media_output := MediaCopier.game_data_root("tes3")
	if media_output != "res://data_files/tes3" \
		or not MediaCopier.game_data_root("oblivion").ends_with("/tes4") \
		or bool(MediaCopier.copy_categories(ProjectSettings.globalize_path(source), "res://generated/media", PackedStringArray(["Music"])).get("ok", false)):
		_fail("EditorPlugin media baker did not enforce its res:// game-specific output root")
		return
	var copied: Dictionary = MediaCopier.copy_categories(
		ProjectSettings.globalize_path(source), media_output, PackedStringArray(["Music"]))
	if not bool(copied.get("ok", false)) or int(copied.get("copied", 0)) != 1:
		_fail("loose media copier failed: %s" % str(copied.get("errors", [])))
		return
	var copied_bytes := FileAccess.get_file_as_bytes(media_output + "/Music/Special/theme.ogg")
	if copied_bytes != PackedByteArray([0, 1, 2, 255]):
		_fail("loose media copy did not preserve bytes and relative path")
		return
	var repeated: Dictionary = MediaCopier.copy_categories(
		ProjectSettings.globalize_path(source), media_output, PackedStringArray(["Music"]))
	if int(repeated.get("copied", -1)) != 0 or int(repeated.get("skipped", 0)) != 1:
		_fail("loose media copier overwrote an existing file")
		return
	DirAccess.remove_absolute(ProjectSettings.globalize_path(media_output + "/Music/Special/theme.ogg"))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(media_output + "/Music/Special"))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(media_output + "/Music"))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(media_output))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(source_file))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(source_file.get_base_dir()))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(source.path_join("Music")))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(source))
	var archive_output := MediaCopier.game_data_root("tes3")
	var archive_name := "Fixture_%s.bsa" % suffix
	var archive_source := "user://kagrenac_media_smoke_%s" % suffix
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(archive_source))
	var archive_file := FileAccess.open(archive_source.path_join(archive_name), FileAccess.WRITE)
	archive_file.store_buffer(PackedByteArray([4, 3, 2, 1]))
	archive_file.close()
	var archive_copy: Dictionary = MediaCopier.copy_archive(
		ArchiveFixture.new(), archive_output, PackedStringArray(["Music"]), false, false,
		archive_name, ProjectSettings.globalize_path(archive_source.path_join(archive_name)))
	if not bool(archive_copy.get("ok", false)) or int(archive_copy.get("copied", 0)) != 2:
		_fail("archive media copier did not copy the selected entry")
		return
	var archive_root := archive_output.path_join(archive_name)
	var archive_bytes := FileAccess.get_file_as_bytes(archive_root + "/Music/Special/from_archive.ogg")
	if archive_bytes != PackedByteArray([9, 8, 7]):
		_fail("archive extraction changed bytes or lost the BSA folder")
		return
	if FileAccess.get_file_as_bytes(archive_output + "/archives/" + archive_name) != PackedByteArray([4, 3, 2, 1]):
		_fail("original BSA was not copied beneath archives/")
		return
	if FileAccess.file_exists(archive_output + "/escape.ogg"):
		_fail("archive path traversal escaped the selected category")
		return
	var texture_output := MediaCopier.game_data_root("tes3")
	var texture_archive_name := "Textures_%s.bsa" % suffix
	var texture_copy: Dictionary = MediaCopier.copy_archive(
		ArchiveFixture.new(), texture_output, PackedStringArray(["Textures"]), true, false, texture_archive_name)
	if not bool(texture_copy.get("ok", false)) or not FileAccess.file_exists(texture_output.path_join(texture_archive_name + "/Textures/converted.png")):
		_fail("DDS conversion did not write a PNG with the preserved relative path")
		return
	var converted_image := Image.load_from_file(ProjectSettings.globalize_path(texture_output.path_join(texture_archive_name + "/Textures/converted.png")))
	if converted_image == null or converted_image.is_empty():
		_fail("converted DDS PNG could not be loaded")
		return
	var runtime: Node = ClassDB.instantiate("GodowindRuntime")
	var texture_archive := ArchiveFixture.new()
	texture_archive.dds_data = _make_dds_fixture()
	texture_archive.decoder = runtime
	var dds_image: Image = runtime.call("decode_dds_bytes", texture_archive.dds_data)
	if dds_image == null or dds_image.is_empty() or dds_image.get_width() != 1 or dds_image.get_height() != 1:
		_fail("Godowind did not decode the valid DDS fixture through Sunder")
		return
	var dds_color := dds_image.get_pixel(0, 0)
	if not is_equal_approx(dds_color.r, 1.0 / 255.0) or not is_equal_approx(dds_color.g, 2.0 / 255.0) \
		or not is_equal_approx(dds_color.b, 3.0 / 255.0):
		_fail("Sunder DDS decoder returned incorrect channel values")
		return
	var real_texture_output := MediaCopier.game_data_root("tes3")
	var real_texture_archive_name := "Decoded_%s.bsa" % suffix
	var real_texture_copy: Dictionary = MediaCopier.copy_archive(
		texture_archive, real_texture_output, PackedStringArray(["Textures"]), true, false, real_texture_archive_name)
	if not bool(real_texture_copy.get("ok", false)) or not FileAccess.file_exists(real_texture_output.path_join(real_texture_archive_name + "/Textures/converted.png")):
		_fail("Sunder DDS decode did not produce a PNG through the media workflow")
		return
	runtime.free()
	var video_output := MediaCopier.game_data_root("tes3")
	var video_archive_name := "Video_%s.bsa" % suffix
	var video_copy: Dictionary = MediaCopier.copy_archive(
		ArchiveFixture.new(), video_output, PackedStringArray(["Video"]), false, true, video_archive_name)
	if not bool(video_copy.get("ok", false)) or not FileAccess.file_exists(video_output.path_join(video_archive_name + "/Video/intro.ogv")):
		_fail("BSA video conversion did not write an OGV with a preserved path")
		return
	var loose_video := source.path_join("Video").path_join("loose.bik")
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(loose_video.get_base_dir()))
	var loose_video_file := FileAccess.open(loose_video, FileAccess.WRITE)
	loose_video_file.store_buffer(PackedByteArray([2, 4, 6]))
	loose_video_file.close()
	var loose_video_output := MediaCopier.game_data_root("tes3")
	var loose_video_copy: Dictionary = MediaCopier.copy_categories(
		ProjectSettings.globalize_path(source), loose_video_output, PackedStringArray(["Video"]),
		ArchiveFixture.new(), false, true)
	if not bool(loose_video_copy.get("ok", false)) or not FileAccess.file_exists(loose_video_output + "/Video/loose.ogv"):
		_fail("loose BIK conversion did not write an OGV")
		return
	DirAccess.remove_absolute(ProjectSettings.globalize_path(loose_video_output + "/Video/loose.ogv"))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(loose_video_output + "/Video"))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(loose_video_output))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(loose_video))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(loose_video.get_base_dir()))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(archive_source.path_join(archive_name)))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(archive_source))
	DirAccess.remove_absolute(ProjectSettings.globalize_path("res://data_files/tes3"))
	baked = null
	terrain.free()
	dock.free()
	await process_frame
	print("EDITOR_DOCK_PASS")
	quit(0)


func _fail(message: String) -> void:
	push_error(message)
	quit(1)


func _make_dds_fixture() -> PackedByteArray:
	var bytes := PackedByteArray()
	bytes.resize(132)
	bytes[0] = 68
	bytes[1] = 68
	bytes[2] = 83
	bytes[3] = 32
	_write_u32(bytes, 4, 124)
	_write_u32(bytes, 8, 0x100F)
	_write_u32(bytes, 12, 1)
	_write_u32(bytes, 16, 1)
	_write_u32(bytes, 20, 4)
	_write_u32(bytes, 76, 32)
	_write_u32(bytes, 80, 65)
	_write_u32(bytes, 88, 32)
	_write_u32(bytes, 92, 0x00FF0000)
	_write_u32(bytes, 96, 0x0000FF00)
	_write_u32(bytes, 100, 0x000000FF)
	_write_u32(bytes, 104, 0xFF000000)
	_write_u32(bytes, 108, 0x1000)
	bytes[128] = 3
	bytes[129] = 2
	bytes[130] = 1
	bytes[131] = 255
	return bytes


func _write_u32(bytes: PackedByteArray, offset: int, value: int) -> void:
	for index in range(4):
		bytes[offset + index] = (value >> (index * 8)) & 0xFF
