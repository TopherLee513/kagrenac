extends SceneTree

const TerrainDock = preload("res://addons/godowind/terrain_dock.gd")


func _initialize() -> void:
	call_deferred("_run")


func _run() -> void:
	var dock = TerrainDock.new()
	root.add_child(dock)
	dock._build_ui()
	var tabs := dock.get_child(1) as TabContainer
	if tabs == null or tabs.get_tab_count() != 1:
		_fail("dock did not create its tab container")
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
	print("EDITOR_DOCK_PASS")
	quit(0)


func _fail(message: String) -> void:
	push_error(message)
	quit(1)
