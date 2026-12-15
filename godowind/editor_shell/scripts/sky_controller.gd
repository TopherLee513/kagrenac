extends Node

const SKY_SHADER: Shader = preload("res://shaders/bethesda_sky.gdshader")

var _material: ShaderMaterial
var _environment: Environment
var _enhanced_sky: Sky
var _fallback_sky: Sky
var _runtime: Node
var _sky_textures: Dictionary = {}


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


func set_world_state(game_id: String, weather_id: int, sun_direction: Vector3) -> void:
	if _material == null:
		return
	set_game(game_id)
	_material.set_shader_parameter("weather_id", weather_id)
	_material.set_shader_parameter("sun_direction", sun_direction.normalized())
	_select_weather_texture(weather_id)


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
	var paths := PackedStringArray(["Textures/Tx_Sky_Clear.dds", "Textures/Tx_Sky_Cloudy.dds",
		"Textures/Tx_Sky_Foggy.dds", "Textures/Tx_Sky_Overcast.dds",
		"Textures/Tx_Sky_Rainy.dds", "Textures/Tx_Sky_Thunder.dds",
		"Textures/Tx_Sky_Ashstorm.dds", "Textures/Tx_Sky_Blight.dds",
		"Textures/Tx_BM_Sky_Snow.dds", "Textures/Tx_BM_Sky_Blizzard.dds"])
	var path: String = paths[clampi(weather_id, 0, paths.size() - 1)]
	var image: Image = _load_texture(path)
	_material.set_shader_parameter("use_weather_sky", image != null)
	if image != null:
		_material.set_shader_parameter("weather_sky", ImageTexture.create_from_image(image))
