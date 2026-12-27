extends Control
class_name GodowindPaperMap

signal atlas_requested
signal file_requested

## Zoomable Vvardenfell paper map. The installed file is
## user://data_files/tes3/Morrowind-300.jpg, the same relative path as
## wraithguard::tes3::kPaperMapRelativePath. The scan is 5409×6298 at 300 dpi
## on both axes. The cell grid is fitted to that painted poster and scales with
## the loaded image. Image Y grows south and cell Y grows north.

const MAP_300_URL := "https://dn721601.ca.archive.org/0/items/morrowind-map/Morrowind-300.jpg"
const MAP_PATH := "user://data_files/tes3/Morrowind-300.jpg"
const MAP_DOWNLOAD_PATH := "user://data_files/tes3/Morrowind-300.jpg.download"
const REF_SIZE := Vector2(5409, 6298)
## Pixel on the 300 dpi scan of cell coordinate (0, 0).
const REF_ORIGIN := Vector2(2309.7583, 4003.2745)
## Pixels per cell on the 300 dpi scan. Image Y grows south, cell Y grows north.
const REF_SCALE := Vector2(133.1703, -130.5002)

var _image: Image
var _texture: ImageTexture
var _texture_origin := Vector2.ZERO
var _origin := Vector2.ZERO
var _zoom := 1.0
var _dragging := false
var _show_grid := true
var _player := Vector3.ZERO
var _has_player := false
var _cell_size_meters := 8192.0 / 69.99
var _path := ""
var _prompt: PanelContainer
var _status: Label
var _download: HTTPRequest
var _download_button: Button


static func cell_to_pixel(cell: Vector2, image_size: Vector2) -> Vector2:
	var scale := Vector2(image_size.x / REF_SIZE.x, image_size.y / REF_SIZE.y)
	return Vector2(
		(REF_ORIGIN.x + cell.x * REF_SCALE.x) * scale.x,
		(REF_ORIGIN.y + cell.y * REF_SCALE.y) * scale.y)


static func pixel_to_cell(pixel: Vector2, image_size: Vector2) -> Vector2:
	var scale := Vector2(image_size.x / REF_SIZE.x, image_size.y / REF_SIZE.y)
	var reference := Vector2(pixel.x / scale.x, pixel.y / scale.y)
	return Vector2(
		(reference.x - REF_ORIGIN.x) / REF_SCALE.x,
		(reference.y - REF_ORIGIN.y) / REF_SCALE.y)


static func install_directory() -> String:
	var path := ProjectSettings.globalize_path(MAP_PATH).get_base_dir()
	DirAccess.make_dir_recursive_absolute(path)
	return path


static func installed_map_path() -> String:
	var candidates := [
		MAP_PATH,
		"user://data_files/tes3/worldmap/Morrowind-300.jpg",
		"user://data_files/tes3/worldmap/Morrowind-600.jpg",
	]
	for candidate in candidates:
		if FileAccess.file_exists(candidate):
			return candidate
	return ""


func _ready() -> void:
	mouse_filter = Control.MOUSE_FILTER_STOP
	clip_contents = true
	resized.connect(_fit_if_needed)
	_download = HTTPRequest.new()
	_download.timeout = 120.0
	_download.max_redirects = 8
	_download.body_size_limit = 32 * 1024 * 1024
	_download.request_completed.connect(_on_download_completed)
	add_child(_download)
	_build_chrome()


func has_image() -> bool:
	return _image != null


func loaded_path() -> String:
	return _path


func set_player_position(player_position: Vector3) -> void:
	_player = player_position
	_has_player = true
	queue_redraw()


func set_cell_size(cell_size_meters: float) -> void:
	_cell_size_meters = maxf(cell_size_meters, 0.01)
	queue_redraw()


func load_file(path: String) -> bool:
	if path == _path and _image != null:
		return true
	if path.is_empty() or not FileAccess.file_exists(path):
		_set_status("The map installs as %s." % MAP_PATH)
		return false
	var image := Image.new()
	var error := image.load(path)
	if error != OK:
		_set_status("Could not open map scan (%s)." % error_string(error))
		return false
	_image = image
	_path = path
	_texture = null
	_prompt.hide()
	_fit_map()
	_set_status("%s  ·  %d × %d  ·  drag to pan, wheel or pinch to zoom" % [
		path.get_file(), image.get_width(), image.get_height()])
	return true


func load_installed_default() -> bool:
	var path := installed_map_path()
	if path.is_empty():
		show_downloads()
		return false
	return load_file(path)


func show_downloads() -> void:
	_prompt.show()


func _build_chrome() -> void:
	var bar := HBoxContainer.new()
	bar.set_anchors_preset(Control.PRESET_TOP_WIDE)
	bar.offset_left = 12
	bar.offset_top = 8
	bar.offset_right = -12
	bar.offset_bottom = 60
	bar.add_theme_constant_override("separation", 8)
	add_child(bar)
	_add_button(bar, "Atlas", atlas_requested.emit)
	_add_button(bar, "Grid", func() -> void:
		_show_grid = not _show_grid
		queue_redraw())
	_add_button(bar, "−", func() -> void: _zoom_at(_content_rect().get_center(), 1.0 / 1.25))
	_add_button(bar, "+", func() -> void: _zoom_at(_content_rect().get_center(), 1.25))
	_add_button(bar, "Player", _center_on_player)
	_add_button(bar, "Downloads", show_downloads)
	_status = Label.new()
	_status.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_status.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_status.add_theme_font_size_override("font_size", 16)
	bar.add_child(_status)

	_prompt = PanelContainer.new()
	_prompt.set_anchors_preset(Control.PRESET_FULL_RECT)
	_prompt.offset_top = 68
	_prompt.offset_left = 24
	_prompt.offset_right = -24
	_prompt.offset_bottom = -24
	add_child(_prompt)
	var margin := MarginContainer.new()
	margin.add_theme_constant_override("margin_left", 18)
	margin.add_theme_constant_override("margin_top", 18)
	margin.add_theme_constant_override("margin_right", 18)
	margin.add_theme_constant_override("margin_bottom", 18)
	_prompt.add_child(margin)
	var column := VBoxContainer.new()
	column.add_theme_constant_override("separation", 12)
	margin.add_child(column)
	var title := Label.new()
	title.text = "Vvardenfell paper map"
	title.add_theme_font_size_override("font_size", 28)
	column.add_child(title)
	var body := Label.new()
	body.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	body.text = "Godowind downloads the 300 dpi Vvardenfell scan and installs it as %s. The file is square-pixel. The cell grid is fitted to the painted poster, so a cell is slightly taller than it is wide. Drag to pan, and use the wheel, pinch, or + and − to zoom." % MAP_PATH
	column.add_child(body)
	var folder := Label.new()
	folder.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	folder.text = MAP_PATH
	column.add_child(folder)
	var links := HBoxContainer.new()
	links.add_theme_constant_override("separation", 8)
	column.add_child(links)
	_download_button = _add_button(links, "Download map", _start_download)
	_add_button(links, "Open in browser", func() -> void: OS.shell_open(MAP_300_URL))
	_add_button(links, "Choose image", file_requested.emit)
	_prompt.hide()


func _add_button(parent: Node, label: String, callback: Callable) -> Button:
	var button := Button.new()
	button.text = label
	button.custom_minimum_size = Vector2(0, 48)
	button.pressed.connect(callback)
	parent.add_child(button)
	return button


func _start_download() -> void:
	if _download.get_http_client_status() != HTTPClient.STATUS_DISCONNECTED:
		_set_status("The map download is already running.")
		return
	install_directory()
	if _download_button != null:
		_download_button.disabled = true
	_set_status("Downloading the Vvardenfell map…")
	var error := _download.request(MAP_300_URL)
	if error != OK:
		if _download_button != null:
			_download_button.disabled = false
		_set_status("Could not start the map download (%s)." % error_string(error))


func _on_download_completed(result: int, response_code: int, _headers: PackedStringArray, body: PackedByteArray) -> void:
	if _download_button != null:
		_download_button.disabled = false
	if result != HTTPRequest.RESULT_SUCCESS or response_code != 200 or not _looks_like_jpeg(body):
		_set_status("Map download failed (network %d, HTTP %d)." % [result, response_code])
		show_downloads()
		return
	var temporary := FileAccess.open(MAP_DOWNLOAD_PATH, FileAccess.WRITE)
	if temporary == null:
		_set_status("Could not write %s (%s)." % [MAP_DOWNLOAD_PATH, error_string(FileAccess.get_open_error())])
		return
	temporary.store_buffer(body)
	temporary.close()
	var destination := ProjectSettings.globalize_path(MAP_PATH)
	var staged := ProjectSettings.globalize_path(MAP_DOWNLOAD_PATH)
	if FileAccess.file_exists(MAP_PATH):
		DirAccess.remove_absolute(destination)
	var rename_error := DirAccess.rename_absolute(staged, destination)
	if rename_error != OK:
		DirAccess.remove_absolute(staged)
		_set_status("Could not install the map (%s)." % error_string(rename_error))
		return
	if not load_file(MAP_PATH):
		show_downloads()


func _looks_like_jpeg(body: PackedByteArray) -> bool:
	return body.size() > 1024 and body[0] == 0xff and body[1] == 0xd8


func _set_status(text: String) -> void:
	if _status != null:
		_status.text = text


func _content_rect() -> Rect2:
	return Rect2(Vector2(0, 68), Vector2(size.x, maxf(1.0, size.y - 68.0)))


func _fit_if_needed() -> void:
	if _image != null and _zoom <= 0.0:
		_fit_map()
	elif _image != null:
		_refresh_texture()


func _fit_map() -> void:
	var content := _content_rect().size
	if _image == null or content.x < 2.0 or content.y < 2.0:
		_zoom = 0.0
		return
	_zoom = minf(content.x / float(_image.get_width()), content.y / float(_image.get_height()))
	var view := content / _zoom
	_origin = (Vector2(_image.get_width(), _image.get_height()) - view) * 0.5
	_refresh_texture()


func _zoom_at(screen_point: Vector2, factor: float) -> void:
	if _image == null:
		return
	var content := _content_rect()
	var local := screen_point - content.position
	var image_point := _origin + local / _zoom
	var fit := minf(content.size.x / float(_image.get_width()), content.size.y / float(_image.get_height()))
	_zoom = clampf(_zoom * factor, fit, 8.0)
	_origin = image_point - local / _zoom
	_refresh_texture()


func _center_on_player() -> void:
	if _image == null or not _has_player:
		return
	var pixel := cell_to_pixel(_player_cell(), Vector2(_image.get_width(), _image.get_height()))
	var content := _content_rect().size
	_origin = pixel - content / _zoom * 0.5
	_refresh_texture()


func _player_cell() -> Vector2:
	return Vector2(
		_player.x / _cell_size_meters,
		-_player.z / _cell_size_meters)


func _refresh_texture() -> void:
	if _image == null:
		return
	var content := _content_rect()
	var view := content.size / _zoom
	_origin.x = clampf(_origin.x, 0.0, maxf(0.0, float(_image.get_width()) - view.x))
	_origin.y = clampf(_origin.y, 0.0, maxf(0.0, float(_image.get_height()) - view.y))
	var x0 := maxi(0, floori(_origin.x))
	var y0 := maxi(0, floori(_origin.y))
	var x1 := mini(_image.get_width(), ceili(_origin.x + view.x))
	var y1 := mini(_image.get_height(), ceili(_origin.y + view.y))
	if x1 <= x0 or y1 <= y0:
		return
	var region := _image.get_region(Rect2i(x0, y0, x1 - x0, y1 - y0))
	var dest_w := maxi(1, roundi(float(x1 - x0) * _zoom))
	var dest_h := maxi(1, roundi(float(y1 - y0) * _zoom))
	region.resize(dest_w, dest_h, Image.INTERPOLATE_BILINEAR)
	_texture = ImageTexture.create_from_image(region)
	_texture_origin = Vector2(x0, y0)
	queue_redraw()


func _gui_input(event: InputEvent) -> void:
	if _image == null or _prompt.visible:
		return
	if event is InputEventMouseButton and event.pressed:
		if event.button_index == MOUSE_BUTTON_WHEEL_UP:
			_zoom_at(event.position, 1.15)
			accept_event()
		elif event.button_index == MOUSE_BUTTON_WHEEL_DOWN:
			_zoom_at(event.position, 1.0 / 1.15)
			accept_event()
		elif event.button_index == MOUSE_BUTTON_LEFT:
			_dragging = true
	elif event is InputEventMouseButton and not event.pressed and event.button_index == MOUSE_BUTTON_LEFT:
		_dragging = false
	elif event is InputEventMouseMotion and _dragging:
		_origin -= event.relative / _zoom
		_refresh_texture()
		accept_event()
	elif event is InputEventScreenDrag:
		_origin -= event.relative / _zoom
		_refresh_texture()
		accept_event()
	elif event is InputEventMagnifyGesture:
		_zoom_at(event.position, event.factor)
		accept_event()


func _draw() -> void:
	var content := _content_rect()
	draw_rect(Rect2(Vector2.ZERO, size), Color(0.04, 0.032, 0.025, 1.0))
	if _texture != null:
		var screen := content.position + (_texture_origin - _origin) * _zoom
		draw_texture(_texture, screen)
	if _image != null and _show_grid:
		_draw_grid(content)
	if _image != null and _has_player:
		var pixel := cell_to_pixel(_player_cell(), Vector2(_image.get_width(), _image.get_height()))
		var marker := content.position + (pixel - _origin) * _zoom
		if content.has_point(marker):
			draw_circle(marker, 7.0, Color(0.95, 0.78, 0.35, 1.0))
			draw_arc(marker, 11.0, 0.0, TAU, 24, Color(0.15, 0.08, 0.03, 0.9), 2.0)


func _draw_grid(content: Rect2) -> void:
	var image_size := Vector2(_image.get_width(), _image.get_height())
	var top_left := pixel_to_cell(_origin, image_size)
	var bottom_right := pixel_to_cell(_origin + content.size / _zoom, image_size)
	var min_x := int(floorf(minf(top_left.x, bottom_right.x))) - 1
	var max_x := int(ceilf(maxf(top_left.x, bottom_right.x))) + 1
	var min_y := int(floorf(minf(top_left.y, bottom_right.y))) - 1
	var max_y := int(ceilf(maxf(top_left.y, bottom_right.y))) + 1
	var cell_px := absf(REF_SCALE.x) * (image_size.x / REF_SIZE.x) * _zoom
	var step := 1
	if cell_px < 28.0:
		step = 5
	if cell_px < 10.0:
		step = 10
	var line := Color(0.18, 0.1, 0.05, 0.55)
	var font := get_theme_default_font()
	for cell_x in range(min_x, max_x + 1):
		if cell_x % step != 0:
			continue
		var pixel := cell_to_pixel(Vector2(cell_x, 0), image_size)
		var x := content.position.x + (pixel.x - _origin.x) * _zoom
		draw_line(Vector2(x, content.position.y), Vector2(x, content.end.y), line, 1.0)
	for cell_y in range(min_y, max_y + 1):
		if cell_y % step != 0:
			continue
		var pixel := cell_to_pixel(Vector2(0, cell_y), image_size)
		var y := content.position.y + (pixel.y - _origin.y) * _zoom
		draw_line(Vector2(content.position.x, y), Vector2(content.end.x, y), line, 1.0)
	if cell_px < 48.0 or font == null:
		return
	for cell_x in range(min_x, max_x + 1):
		if cell_x % step != 0:
			continue
		for cell_y in range(min_y, max_y + 1):
			if cell_y % step != 0:
				continue
			var center := cell_to_pixel(Vector2(cell_x + 0.08, cell_y + 0.82), image_size)
			var screen := content.position + (center - _origin) * _zoom
			if not content.has_point(screen):
				continue
			var label := "%d,%d" % [cell_x, cell_y]
			draw_string(font, screen + Vector2(1, 1), label, HORIZONTAL_ALIGNMENT_LEFT, -1, 14, Color(0.96, 0.91, 0.78, 0.9))
			draw_string(font, screen, label, HORIZONTAL_ALIGNMENT_LEFT, -1, 14, Color(0.12, 0.07, 0.04, 0.95))
