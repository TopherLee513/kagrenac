extends SceneTree

const WorldMapScene = preload("res://scenes/world_map.tscn")
const PaperMapView = preload("res://scripts/paper_map_view.gd")

func _initialize() -> void:
	call_deferred("_run")

func _run() -> void:
	var world_map: GodowindWorldMap = WorldMapScene.instantiate()
	root.add_child(world_map)
	await process_frame
	var balmora := Vector2(-22130.61 / 8192.0, -8582.79 / 8192.0)
	var balmora_px: Vector2 = PaperMapView.cell_to_pixel(balmora, Vector2(5409, 6298))
	assert(absf(balmora_px.x - 1950.0) < 0.2 and absf(balmora_px.y - 4140.0) < 0.2)
	var wolverine := Vector2(148881.7 / 8192.0, 28453.79 / 8192.0)
	var wolverine_px: Vector2 = PaperMapView.cell_to_pixel(wolverine, Vector2(5409, 6298))
	assert(absf(wolverine_px.x - 4730.0) < 0.2 and absf(wolverine_px.y - 3550.0) < 0.2)
	var doubled: Vector2 = PaperMapView.cell_to_pixel(balmora, Vector2(10818, 12596))
	assert(absf(doubled.x / balmora_px.x - 2.0) < 0.01)
	var round_trip: Vector2 = PaperMapView.pixel_to_cell(balmora_px, Vector2(5409, 6298))
	assert(absf(round_trip.x - balmora.x) < 0.001 and absf(round_trip.y - balmora.y) < 0.001)
	assert(PaperMapView.MAP_300_URL.ends_with("Morrowind-300.jpg"))
	assert(PaperMapView.MAP_PATH == "user://data_files/tes3/Morrowind-300.jpg")
	var paper = world_map.get_node("%PaperMap")
	assert(paper != null)
	var image := Image.create(64, 80, false, Image.FORMAT_RGB8)
	image.fill(Color(0.4, 0.3, 0.2))
	var path := ProjectSettings.globalize_path("user://paper_map_smoke.png")
	assert(image.save_png(path) == OK)
	assert(paper.load_file(path))
	paper.show()
	world_map._show_paper()
	await process_frame
	paper.set_player_position(Vector3.ZERO)
	paper._zoom_at(paper._content_rect().get_center(), 2.0)
	await process_frame
	assert(paper.has_image())
	print("paper_map_smoke_ok")
	quit(0)
