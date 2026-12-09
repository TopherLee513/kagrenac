extends Node

const SKY_SHADER: Shader = preload("res://shaders/bethesda_sky.gdshader")

var _material: ShaderMaterial
var _environment: Environment
var _enhanced_sky: Sky
var _fallback_sky: Sky


func attach(world_environment: WorldEnvironment, game_id: String) -> void:
	_environment = world_environment.environment
	_fallback_sky = _environment.sky
	if _fallback_sky == null:
		_fallback_sky = Sky.new()
		_fallback_sky.sky_material = ProceduralSkyMaterial.new()
	_enhanced_sky = Sky.new()
	_material = ShaderMaterial.new()
	_material.shader = SKY_SHADER
	_enhanced_sky.sky_material = _material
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
