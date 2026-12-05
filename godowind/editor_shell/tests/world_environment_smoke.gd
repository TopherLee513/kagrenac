extends SceneTree

const WorldClock = preload("res://scripts/world_clock.gd")
const WeatherRules = preload("res://scripts/weather_rules.gd")


func _initialize() -> void:
	var clock = WorldClock.new()
	clock.day = 30
	clock.month = 12
	clock.year = 427
	clock.hour = 23.99
	if clock.advance(2.0, 30.0) != 1 or clock.day != 1 or clock.month != 1 or clock.year != 428:
		_fail("clock did not advance across month and year boundaries")
		return
	if clock.time_text() != "00:00":
		_fail("clock did not preserve the hour after midnight")
		return

	var rng := RandomNumberGenerator.new()
	rng.seed = 0x4b414752
	var rain_chances := PackedByteArray([0, 0, 0, 0, 100, 0, 0, 0])
	if WeatherRules.choose_weather(rain_chances, rng) != 4:
		_fail("region weather probabilities did not select rain")
		return
	if WeatherRules.choose_weather(PackedByteArray(), rng) != 0:
		_fail("empty region weather probabilities did not fall back to clear")
		return

	print("WORLD_ENVIRONMENT_PASS")
	quit(0)


func _fail(message: String) -> void:
	push_error(message)
	quit(1)
