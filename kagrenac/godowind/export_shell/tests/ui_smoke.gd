extends SceneTree

const PaperMapScript = preload("res://scripts/paper_map_view.gd")
const HudScene = preload("res://scenes/hud.tscn")
const WorldMapScene = preload("res://scenes/world_map.tscn")
const GameplayScreens = preload("res://scripts/gameplay_screens.gd")
const MiniMap = preload("res://scripts/minimap.gd")
const LoadingScreen = preload("res://scripts/loading_screen.gd")
const TouchHudScene = preload("res://scenes/touch_hud.tscn")
const LauncherScene = preload("res://scenes/launcher.tscn")


func _initialize() -> void:
	call_deferred("_run")


func _run() -> void:
	var launcher = LauncherScene.instantiate()
	root.add_child(launcher)
	await process_frame
	assert(launcher._browser_tabs.get_tab_count() == 3,
		"Game, Saves, and Tools tabs should be authored in launcher.tscn")
	assert(launcher._browser_tabs.get_tab_title(0) == "Game"
		and launcher._browser_tabs.get_tab_title(1) == "Saves"
		and launcher._browser_tabs.get_tab_title(2) == "Tools",
		"The prebuilt launcher tabs should retain their user-facing labels")
	assert(launcher._debug_menu.get_parent() == launcher._browser_tabs,
		"Tools should be an authored tab scene, not attached by launcher.gd")
	assert(launcher._builder_screen.get_parent() == launcher and not launcher._builder_screen.visible,
		"Builder should be a separate screen owned by the launcher")
	launcher._apply_responsive_layout_for(Vector2(390, 844), true)
	assert(launcher._android_navigation.visible, "Android should show its dedicated launcher navigation")
	assert(not launcher._browser_tabs.tabs_visible, "Android should hide the cramped TabContainer strip")
	assert(launcher._android_navigation.get_child_count() == 4, "Android navigation should expose all launcher sections")
	for nav in launcher._android_navigation.get_children():
		assert(not (nav as Button).text.is_empty(), "Android launcher navigation labels should remain visible")
		assert((nav as Button).size.y >= 48.0, "Android launcher navigation targets should be touch-sized")
	assert(launcher._browser_tabs.offset_top >= 144.0,
		"Android launcher content should begin below the navigation buttons")
	var builder_button := launcher._android_navigation.get_child(3) as Button
	builder_button.pressed.emit()
	await process_frame
	assert(launcher._builder_screen.visible,
		"The Android Builder navigation action should open its independent screen")
	assert(launcher._builder_screen._build_menu.get_node_or_null("ExportLoadOrder") != null,
		"The Builder action controls should come from an editable scene")
	launcher._builder_screen.close_requested.emit()
	await process_frame
	assert(not launcher._builder_screen.visible, "Builder should return to the launcher from its close action")
	launcher._apply_responsive_layout_for(Vector2(1280, 720), false)
	assert(not launcher._android_navigation.visible and launcher._browser_tabs.tabs_visible,
		"Desktop should use the shared scene tabs without the Android navigation grid")
	assert(launcher._desktop_builder_button.visible,
		"Desktop should expose Builder as a separate launcher screen")
	launcher._apply_responsive_layout_for(Vector2(390, 844), true)
	var tools_button := launcher._android_navigation.get_child(2) as Button
	tools_button.pressed.emit()
	await process_frame
	var tools_navigation: GridContainer = launcher._debug_menu._mobile_tabs
	assert(tools_navigation.get_child_count() == 4, "Android Tools should expose its four sections without a tab strip")
	for nav in tools_navigation.get_children():
		assert(not (nav as Button).text.is_empty(), "Android Tools navigation labels should remain visible")
		assert((nav as Button).size.y >= 48.0, "Android Tools navigation targets should be touch-sized")
	launcher.queue_free()
	await process_frame

	var hud: GodowindHUD = HudScene.instantiate()
	root.add_child(hud)
	await process_frame
	hud.apply_touch_layout()
	assert(hud.weather_icon != null and hud.day_night_icon != null, "HUD weather and phase icons must exist")
	assert(hud.location_card.size.x > 0.0 and hud.world_status_card.size.x > 0.0, "Touch HUD cards must have a layout")
	assert(hud.world_status_card.position.y < 20.0, "Time and weather should stay at the top-left")
	var viewport_size := get_root().get_viewport().get_visible_rect().size
	assert(hud.minimap.position.y < 20.0 and hud.minimap.position.x > viewport_size.x * 0.5, "Touch minimap should sit at the top-right")
	assert(not hud.location_card.visible, "Location should be hidden outside transitions")
	hud.show_location_notice("Balmora · West Gash", 0.1)
	assert(hud.location_card.visible, "A cell/region transition should show a brief location notice")
	hud._process(0.2)
	assert(not hud.location_card.visible, "Location notice should hide after its short timeout")

	var touch_hud = TouchHudScene.instantiate()
	root.add_child(touch_hud)
	await process_frame
	assert(touch_hud.pause_button != null and touch_hud.inventory_button != null, "Touch HUD buttons must resolve from the authored scene")
	assert(touch_hud.player_button != null and touch_hud.spells_button != null, "Touch HUD action buttons must resolve from the authored scene")

	var world_map: GodowindWorldMap = WorldMapScene.instantiate()
	root.add_child(world_map)
	await process_frame
	world_map.set_world_map_data([{
		"grid_x": 0,
		"grid_y": 0,
		"has_map_color": true,
		"map_color": 0x00608040,
		"pois": [{"name": "Balmora, South Wall", "position": Vector3.ZERO}],
	}], Vector3.ZERO)
	assert(world_map._close_button.visible, "The map must expose its close control")
	assert(world_map._canvas._cell_entries.size() == 1, "The map should accept ESM cell and POI data")
	assert(world_map.get_node_or_null("MapRoot/LocationCard") == null, "The map layer must not contain HUD cards")
	var close_requested := [false]
	world_map.close_requested.connect(func() -> void: close_requested[0] = true)
	world_map._close_button.pressed.emit()
	assert(close_requested[0], "The map close control must emit its close request")
	assert(PaperMapScript.MAP_300_URL == "https://dn721601.ca.archive.org/0/items/morrowind-map/Morrowind-300.jpg")
	assert(PaperMapScript.MAP_PATH == "user://data_files/tes3/Morrowind-300.jpg")
	var balmora := Vector2(-22130.61 / 8192.0, -8582.79 / 8192.0)
	var balmora_px: Vector2 = PaperMapScript.cell_to_pixel(balmora, Vector2(5409, 6298))
	assert(absf(balmora_px.x - 1950.0) < 0.2 and absf(balmora_px.y - 4140.0) < 0.2, "Balmora should land on the fitted paper-map pixel")
	var wolverine := Vector2(148881.7 / 8192.0, 28453.79 / 8192.0)
	var wolverine_px: Vector2 = PaperMapScript.cell_to_pixel(wolverine, Vector2(5409, 6298))
	assert(absf(wolverine_px.x - 4730.0) < 0.2 and absf(wolverine_px.y - 3550.0) < 0.2, "Wolverine Hall should land on the fitted paper-map pixel")
	var doubled: Vector2 = PaperMapScript.cell_to_pixel(balmora, Vector2(10818, 12596))
	assert(absf(doubled.x / balmora_px.x - 2.0) < 0.01, "The 600 dpi scan is double the 300 dpi grid")
	var round_trip: Vector2 = PaperMapScript.pixel_to_cell(balmora_px, Vector2(5409, 6298))
	assert(absf(round_trip.x - balmora.x) < 0.001 and absf(round_trip.y - balmora.y) < 0.001, "Cell coordinates should round-trip through the paper map")

	var screens: CanvasLayer = GameplayScreens.new()
	root.add_child(screens)
	await process_frame
	screens.open("Inventory", {})
	assert(screens.visible and screens._current_page == "Inventory", "Inventory must open as the active gameplay screen")
	screens.open("Player", {"location": "Balmora", "time": "08:00", "date": "16 Hearthfire", "weather": "Clear"})
	assert(screens._current_page == "Player", "Player must replace Inventory in the shared screen layer")

	var minimap = MiniMap.new()
	root.add_child(minimap)
	await process_frame
	var pressed := [false]
	minimap.map_requested.connect(func() -> void: pressed[0] = true)
	var click := InputEventMouseButton.new()
	click.button_index = MOUSE_BUTTON_LEFT
	click.pressed = true
	minimap._gui_input(click)
	assert(pressed[0], "The minimap must activate the Map screen")

	var loading = LoadingScreen.new()
	root.add_child(loading)
	await process_frame
	assert(loading.get_child_count() > 0, "The responsive loading screen must build its layout")
	quit(0)
