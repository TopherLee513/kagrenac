@tool
extends VBoxContainer

const Loader = preload("res://addons/godowind/terrain_loader.gd")

var editor_plugin: EditorPlugin
var game_id := "tes3"
var settings: Dictionary = {}

@onready var game_choice: OptionButton = %GameChoice
@onready var data_path: LineEdit = %DataFilesPath
@onready var plugins: ItemList = %LoadOrder
@onready var archives: ItemList = %MountedArchives
@onready var loose_files: Tree = %LooseFiles
@onready var status: Label = %GameStatus
@onready var picker: FileDialog = %DataFilesPicker

func setup(plugin: EditorPlugin) -> void:
	editor_plugin = plugin
	game_choice.add_item("Morrowind")
	game_choice.set_item_metadata(0, "tes3")
	game_choice.add_item("Oblivion")
	game_choice.set_item_metadata(1, "tes4")
	game_choice.item_selected.connect(_on_game_selected)
	%BrowseButton.pressed.connect(_on_browse)
	%ScanButton.pressed.connect(_scan)
	%RefreshScenesButton.pressed.connect(_on_refresh_pressed)
	picker.dir_selected.connect(_on_directory_selected)
	settings = Loader.load_settings()
	game_id = str(settings.get("game_id", "tes3"))
	for i in game_choice.item_count:
		if str(game_choice.get_item_metadata(i)) == game_id:
			game_choice.select(i)
	data_path.text = Loader.install_path_for(settings)
	_scan()

func _on_game_selected(index: int) -> void:
	game_id = str(game_choice.get_item_metadata(index))
	settings["game_id"] = game_id
	_scan()

func _on_browse() -> void:
	picker.current_path = data_path.text
	picker.popup_centered_ratio(0.8)

func _on_directory_selected(path: String) -> void:
	data_path.text = path
	_scan()

func _capture() -> void:
	settings["game_id"] = game_id
	settings[Loader.install_key(game_id)] = data_path.text.strip_edges()
	var selected := PackedStringArray()
	for i in plugins.get_selected_items():
		selected.append(plugins.get_item_text(i))
	settings["plugins"] = selected
	Loader.save_settings(settings)

func _scan() -> void:
	if not is_node_ready():
		return
	settings["game_id"] = game_id
	settings[Loader.install_key(game_id)] = data_path.text.strip_edges()
	plugins.clear()
	archives.clear()
	loose_files.clear()
	var path := Loader.data_files_path(Loader.install_path_for(settings)).strip_edges()
	if path.is_empty() or path.begins_with("${"):
		status.text = "Choose a Data Files directory to scan plugins and assets."
		return
	if not ClassDB.class_exists("GodowindRuntime"):
		status.text = "Godowind GDExtension is not loaded."
		return
	var runtime: Node = ClassDB.instantiate("GodowindRuntime")
	runtime.set("game_id", game_id)
	runtime.call("set_data_files", path)
	var found: PackedStringArray = runtime.call("scan_plugins")
	var root := loose_files.create_item()
	root.set_text(0, path)
	var dir := DirAccess.open(path)
	if dir != null:
		var names := dir.get_files()
		names.sort()
		for name in names:
			if name.to_lower().ends_with(".bsa"):
				archives.add_item(name)
			else:
				var item := loose_files.create_item(root)
				item.set_text(0, name)
	var saved: PackedStringArray = settings.get("plugins", PackedStringArray())
	var preferred := Loader.preferred_plugins(game_id, found)
	for name in found:
		var index := plugins.add_item(name)
		if (not saved.is_empty() and saved.has(name)) or (saved.is_empty() and preferred.has(name)):
			plugins.select(index, false)
	runtime.free()
	status.text = "%d plugin(s); %d BSA archive(s). Select load order, then refresh scene list." % [found.size(), archives.item_count]
	_capture()

func selected_plugins() -> PackedStringArray:
	_capture()
	return settings.get("plugins", PackedStringArray())

func _on_refresh_pressed() -> void:
	_capture()
	get_tree().call_group("godowind_scene_dock", "refresh_cells", game_id, data_path.text, settings.get("plugins", PackedStringArray()))
