extends Node3D

const WEATHER_NAMES := [
	"Clear", "Cloudy", "Fog", "Overcast", "Rain", "Thunderstorm", "Ashstorm", "Blight",
	"Snow", "Blizzard",
]
const PARTICLE_SHADER: Shader = preload("res://shaders/weather_particles.gdshader")

var weather_id: int = 0
var _anchor: Node3D
var _particles: GPUParticles3D
var _enhanced_rain := false


func set_enhanced_rain(enabled: bool) -> void:
	_enhanced_rain = enabled
	if is_instance_valid(_particles):
		var mesh := _particles.draw_pass_1 as QuadMesh
		var material := mesh.material as ShaderMaterial
		material.set_shader_parameter("enhanced_rain", enabled)


func set_weather(next_weather: int, outdoors: bool, anchor: Node3D) -> void:
	_anchor = anchor
	if not outdoors:
		next_weather = -1
	if weather_id == next_weather:
		return
	weather_id = next_weather
	if is_instance_valid(_particles):
		_particles.queue_free()
		_particles = null
	if outdoors and weather_id in [4, 5, 6, 7, 8, 9]:
		_particles = _make_particles(weather_id)
		add_child(_particles)
	set_meta("tes3_weather_id", weather_id)


func weather_name() -> String:
	if weather_id < 0 or weather_id >= WEATHER_NAMES.size():
		return "Indoors"
	return WEATHER_NAMES[weather_id]


func sunlight_multiplier() -> float:
	match weather_id:
		1: return 0.78
		2: return 0.62
		3: return 0.58
		4: return 0.68
		5: return 0.52
		6: return 0.48
		7: return 0.38
		8: return 0.72
		9: return 0.5
		_: return 1.0


func fog_density() -> float:
	match weather_id:
		2: return 0.012
		6: return 0.007
		7: return 0.011
		8: return 0.004
		9: return 0.008
		_: return 0.0


func _process(_delta: float) -> void:
	if is_instance_valid(_particles) and is_instance_valid(_anchor):
		global_position = _anchor.global_position + Vector3(0.0, 7.0, 0.0)


func _make_particles(kind: int) -> GPUParticles3D:
	var particles := GPUParticles3D.new()
	particles.name = "WeatherParticles"
	particles.amount = 650 if kind in [4, 5] else 280
	particles.lifetime = 1.8 if kind in [4, 5] else 4.0
	particles.preprocess = particles.lifetime
	particles.emitting = true
	particles.visibility_aabb = AABB(Vector3(-38, -28, -38), Vector3(76, 52, 76))
	var process := ParticleProcessMaterial.new()
	process.emission_shape = ParticleProcessMaterial.EMISSION_SHAPE_BOX
	process.emission_box_extents = Vector3(32.0, 14.0, 32.0)
	process.direction = Vector3(0.0, -1.0, 0.0)
	process.spread = 7.0 if kind in [4, 5] else 35.0
	var mesh := QuadMesh.new()
	var material := ShaderMaterial.new()
	material.shader = PARTICLE_SHADER
	material.set_shader_parameter("enhanced_rain", _enhanced_rain)
	if kind in [4, 5]:
		process.initial_velocity_min = 18.0
		process.initial_velocity_max = 25.0
		process.gravity = Vector3(0.0, -8.0, 0.0)
		mesh.size = Vector2(0.035, 0.7)
		material.set_shader_parameter("particle_color", Color(0.72, 0.82, 0.92, 0.52))
		material.set_shader_parameter("particle_style", 0)
	elif kind in [8, 9]:
		process.initial_velocity_min = 1.0
		process.initial_velocity_max = 3.4 if kind == 8 else 5.5
		process.gravity = Vector3(0.0, -0.8, 0.0)
		mesh.size = Vector2(0.11, 0.11)
		material.set_shader_parameter("particle_color", Color(0.92, 0.95, 1.0, 0.82))
		material.set_shader_parameter("particle_style", 1)
	else:
		process.initial_velocity_min = 0.3
		process.initial_velocity_max = 2.0
		process.gravity = Vector3(0.0, -0.15, 0.0)
		mesh.size = Vector2(0.16, 0.16)
		material.set_shader_parameter("particle_color", Color(0.42, 0.34, 0.25, 0.35 if kind == 6 else 0.48))
		material.set_shader_parameter("particle_style", 2)
	mesh.material = material
	particles.process_material = process
	particles.draw_pass_1 = mesh
	return particles
