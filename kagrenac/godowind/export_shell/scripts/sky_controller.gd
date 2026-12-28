extends Node

const SKY_SHADER: Shader = preload("res://shaders/bethesda_sky.gdshader")

var _material: ShaderMaterial
var _environment: Environment
var _enhanced_sky: Sky
var _fallback_sky: Sky
var _runtime: Node
var _sky_textures: Dictionary = {}
var _morrowind_weather_ini: Resource
var _current_weather_id: int = 0


func attach(world_environment: WorldEnvironment, game_id: String, runtime: Node = null) -> void:
	_runtime = runtime
	_environment = world_environment.environment
	_fallback_sky = _environment.sky
	if _fallback_sky == null:
		_fallback_sky = Sky.new()
		_fallback_sky.sky_material = ProceduralSkyMaterial.new()
	_enhanced_sky = Sky.new()
	_material = ShaderMaterial.new()
	_material.shader = SKY_SHADER
	_enhanced_sky.sky_material = _material
	load_game_sky_assets()
	set_game(game_id)
	set_enabled(false)


func set_enabled(enabled: bool) -> void:
	if _environment == null:
		return
	_environment.sky = _enhanced_sky if enabled else _fallback_sky
	_environment.background_mode = Environment.BG_SKY


func set_game(game_id: String) -> void:
	if _material == null:
		return
	_material.set_shader_parameter("world_style", 1 if game_id.to_lower() in ["tes4", "oblivion"] else 0)


func set_morrowind_weather_ini(settings: Resource) -> void:
	_morrowind_weather_ini = settings
	if _material != null:
		_select_weather_texture(_current_weather_id)


func set_tes4_weather_data(weather: Dictionary, game_hour: float,
		climate_timing: PackedByteArray = PackedByteArray()) -> void:
	if _material == null:
		return
	if weather.is_empty():
		_material.set_shader_parameter("use_tes4_sky_color", false)
		return
	var color_types: Array = weather.get("time_of_day_colors", [])
	if color_types.is_empty():
		_material.set_shader_parameter("use_tes4_sky_color", false)
		return
	var sky_colors: PackedColorArray = color_types[0]
	var time_count := mini(int(weather.get("time_of_day_count", 4)), sky_colors.size())
	if time_count <= 0:
		_material.set_shader_parameter("use_tes4_sky_color", false)
		return
	_material.set_shader_parameter("weather_id", -1)
	_material.set_shader_parameter("use_weather_sky", false)
	_material.set_shader_parameter("use_ini_sky_color", false)
	_material.set_shader_parameter("tes4_sky_color",
		_tes4_palette_color(sky_colors, game_hour, time_count, climate_timing))
	_material.set_shader_parameter("use_tes4_sky_color", true)


func tes4_color_for_time(weather: Dictionary, color_type: int, game_hour: float,
		climate_timing: PackedByteArray = PackedByteArray()) -> Color:
	var color_types: Array = weather.get("time_of_day_colors", [])
	if color_type < 0 or color_type >= color_types.size():
		return Color.WHITE
	var colors: PackedColorArray = color_types[color_type]
	var time_count := mini(int(weather.get("time_of_day_count", 4)), colors.size())
	if time_count <= 0:
		return Color.WHITE
	return _tes4_palette_color(colors, game_hour, time_count, climate_timing)


func _tes4_palette_color(colors: PackedColorArray, game_hour: float, time_count: int,
		climate_timing: PackedByteArray) -> Color:
	# New Vegas carries two extra palette slots (high noon and midnight); retain
	# their explicit selection while interpolating the shared four-band format.
	if time_count >= 6:
		return colors[_tes4_time_band(game_hour, time_count)]
	var anchors := PackedFloat32Array([6.0, 12.0, 18.0, 0.0])
	if climate_timing.size() >= 4:
		var sunrise_begin := float(climate_timing[0])
		var sunrise_end := float(climate_timing[1])
		var sunset_begin := float(climate_timing[2])
		var sunset_end := float(climate_timing[3])
		if sunrise_end > sunrise_begin and sunset_begin > sunrise_end \
				and sunset_end > sunset_begin and sunset_end <= 24.0:
			anchors[0] = (sunrise_begin + sunrise_end) * 0.5
			anchors[1] = (sunrise_end + sunset_begin) * 0.5
			anchors[2] = (sunset_begin + sunset_end) * 0.5
			anchors[3] = fposmod((sunset_end + sunrise_begin + 24.0) * 0.5, 24.0)
	var hour := fposmod(game_hour, 24.0)
	for index in 4:
		var next_index := (index + 1) % 4
		var start_hour := anchors[index]
		var end_hour := anchors[next_index]
		if end_hour <= start_hour:
			end_hour += 24.0
		var sample_hour := hour
		if sample_hour < start_hour:
			sample_hour += 24.0
		if sample_hour <= end_hour:
			var weight := (sample_hour - start_hour) / maxf(end_hour - start_hour, 0.001)
			return colors[index].lerp(colors[next_index], clampf(weight, 0.0, 1.0))
	return colors[1]


func _tes4_time_band(game_hour: float, time_count: int) -> int:
	var band := 1
	if time_count >= 6 and game_hour >= 11.0 and game_hour < 13.0:
		band = 4
	elif time_count >= 6 and (game_hour >= 23.0 or game_hour < 1.0):
		band = 5
	elif game_hour < 6.0:
		band = 3
	elif game_hour < 8.0:
		band = 0
	elif game_hour < 17.0:
		band = 1
	elif game_hour < 20.0:
		band = 2
	else:
		band = 3
	return clampi(band, 0, time_count - 1)


func set_world_state(game_id: String, weather_id: int, sun_direction: Vector3,
		game_hour: float = 12.0, game_day: int = 1, _game_month: int = 1,
		_game_year: int = 427) -> void:
	if _material == null:
		return
	set_game(game_id)
	_current_weather_id = weather_id
	_material.set_shader_parameter("weather_id", weather_id)
	_material.set_shader_parameter("sun_direction", sun_direction.normalized())
	_select_weather_texture(weather_id)
	var ini_enabled: bool = game_id.to_lower() == "tes3" and _morrowind_weather_ini != null \
		and _morrowind_weather_ini.available
	_material.set_shader_parameter("use_ini_sky_color", ini_enabled)
	if ini_enabled:
		_material.set_shader_parameter("ini_sky_color",
			_morrowind_weather_ini.color_at(weather_id, "Sky", game_hour))
		var profile: Dictionary = _morrowind_weather_ini.weather_profile(weather_id)
		var cloud_speed := float(profile.get("Cloud Speed", 1.25))
		_material.set_shader_parameter("cloud_motion", 0.0018 * cloud_speed)
		_material.set_shader_parameter("ini_cloud_coverage",
			clampf(float(profile.get("Clouds Maximum Percent", 1.0)), 0.0, 1.0))
		_apply_moon_settings(game_hour, game_day)
	else:
		_material.set_shader_parameter("masser_visible", 0.0)
		_material.set_shader_parameter("secunda_visible", 0.0)


func set_clouds_enabled(enabled: bool) -> void:
	if _material != null:
		_material.set_shader_parameter("enhanced_clouds", enabled)


func set_god_rays_enabled(enabled: bool) -> void:
	if _material != null:
		_material.set_shader_parameter("god_rays_enabled", enabled)


func load_game_sky_assets() -> void:
	if _runtime == null or not _runtime.has_method("load_asset_image"):
		return
	# Resolve Bethesda sky artwork through Sunder so loose textures and BSA
	# archives share the same path.
	var star_image: Image = _load_texture("Textures/Tx_Stars.dds")
	if star_image != null:
		_material.set_shader_parameter("starfield", ImageTexture.create_from_image(star_image))
		_material.set_shader_parameter("use_starfield", true)
	var moon_image: Image = _load_texture("Textures/Tx_MoonCircle_Full_M.dds")
	if moon_image != null:
		_material.set_shader_parameter("moon_texture", ImageTexture.create_from_image(moon_image))
		_material.set_shader_parameter("use_moon_texture", true)
	_select_weather_texture(0)


func _load_texture(path: String) -> Image:
	if _sky_textures.has(path):
		return _sky_textures[path]
	var image: Image = _runtime.load_asset_image(path)
	if image != null and not image.is_empty():
		_sky_textures[path] = image
		return image
	return null


func _select_weather_texture(weather_id: int) -> void:
	if _runtime == null or _material == null:
		return
	var ini_path: String = _morrowind_weather_ini.cloud_texture(weather_id) \
		if _morrowind_weather_ini != null and _morrowind_weather_ini.available else ""
	var paths := PackedStringArray(["Textures/Tx_Sky_Clear.dds", "Textures/Tx_Sky_Cloudy.dds",
		"Textures/Tx_Sky_Foggy.dds", "Textures/Tx_Sky_Overcast.dds",
		"Textures/Tx_Sky_Rainy.dds", "Textures/Tx_Sky_Thunder.dds",
		"Textures/Tx_Sky_Ashstorm.dds", "Textures/Tx_Sky_Blight.dds",
		"Textures/Tx_BM_Sky_Snow.dds", "Textures/Tx_BM_Sky_Blizzard.dds"])
	var path: String = ini_path if not ini_path.is_empty() \
		else paths[clampi(weather_id, 0, paths.size() - 1)]
	var image: Image = _load_texture(path)
	_material.set_shader_parameter("use_weather_sky", image != null)
	if image != null:
		_material.set_shader_parameter("weather_sky", ImageTexture.create_from_image(image))


func _apply_moon_settings(game_hour: float, game_day: int) -> void:
	if _morrowind_weather_ini == null or not _morrowind_weather_ini.available:
		return
	for moon_name in ["masser", "secunda"]:
		var moon: Dictionary = _morrowind_weather_ini.moons.get(moon_name, {})
		var visible: float = _moon_visibility(moon, game_hour)
		var size := float(moon.get("size", 94.0 if moon_name == "masser" else 40.0))
		var offset := float(moon.get("axis_offset", 0.0))
		var speed := float(moon.get("speed", 0.5))
		var daily_increment := float(moon.get("daily_increment", 1.0))
		# The INI gives the orbit rate and offset in game units. This compact
		# orbit is an approximation until the engine's full lunar ephemeris is
		# reconstructed; it does ensure the two authored speeds/sizes/fades are
		# represented rather than drawing a single fixed moon.
		var azimuth := deg_to_rad(fposmod(offset + (game_day - 1) * daily_increment
			+ game_hour * speed * 24.0, 360.0))
		var elevation := 0.28 + 0.24 * sin(azimuth)
		var direction := Vector3(cos(azimuth) * cos(elevation), sin(elevation),
			sin(azimuth) * cos(elevation)).normalized()
		var prefix: String = str(moon_name) + "_"
		_material.set_shader_parameter(prefix + "size", size)
		_material.set_shader_parameter(prefix + "direction", direction)
		_material.set_shader_parameter(prefix + "visible", visible)


func _moon_visibility(moon: Dictionary, game_hour: float) -> float:
	if moon.is_empty():
		return 0.0
	var fade_in_start := float(moon.get("fade_in_start", 14.0))
	var fade_in_finish := float(moon.get("fade_in_finish", 15.0))
	var fade_out_start := float(moon.get("fade_out_start", 7.0))
	var fade_out_finish := float(moon.get("fade_out_finish", 10.0))
	if game_hour >= fade_in_start and game_hour < fade_in_finish:
		return smoothstep(fade_in_start, fade_in_finish, game_hour)
	if game_hour >= fade_out_start and game_hour < fade_out_finish:
		return 1.0 - smoothstep(fade_out_start, fade_out_finish, game_hour)
	return 0.0 if game_hour >= fade_out_finish and game_hour < fade_in_start else 1.0
