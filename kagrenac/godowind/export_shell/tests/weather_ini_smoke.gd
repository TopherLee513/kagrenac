extends SceneTree

const WeatherINI = preload("res://addons/godowind/tes3/weather_ini.gd")
const MorrowindINI = preload("res://addons/godowind/tes3/morrowind_ini.gd")
const RuntimeBaker = preload("res://addons/godowind/runtime_baker.gd")


func _initialize() -> void:
	var ini = MorrowindINI.from_snapshot({
		"available": true,
		"sections": {"PreLoad": {
			"Cell 1": "Seyda Neen",
			"Cell 0": "Imperial Prison Ship",
			"Ignored": "not a numbered preload",
		}},
	})
	if ini.get_preload_cell_order() != PackedStringArray(["Imperial Prison Ship", "Seyda Neen"]):
		_fail("Morrowind.ini PreLoad cells were not returned in numeric order")
		return
	var snapshot := {
		"path": "/game/Morrowind.ini",
		"available": true,
		"sections": {
			"Weather": {
				"Sunrise Time": "6",
				"Sunset Time": "18",
				"Sky Pre-Sunrise Time": ".5",
				"Sky Post-Sunrise Time": "1",
			},
			"Weather Clear": {
				"Sky Sunrise Color": "117,141,164",
				"Sky Day Color": "095,135,203",
				"Sky Sunset Color": "056,089,129",
				"Sky Night Color": "009,010,011",
				"Cloud Texture": "Tx_Sky_Clear.tga",
				"Cloud Speed": "1.25",
			},
			"Weather Foggy": {
				"Fog Day Color": "150,187,209",
			},
			"Moons": {
				"Masser Size": "94",
				"Masser Speed": ".5",
				"Masser Daily Increment": "1",
				"Masser Fade In Start": "14",
				"Masser Fade In Finish": "15",
				"Masser Fade Out Start": "7",
				"Masser Fade Out Finish": "10",
				"Secunda Size": "40",
			},
		},
	}
	var settings = WeatherINI.from_snapshot(snapshot)
	if not settings.available or not is_equal_approx(settings.sunrise_time, 6.0):
		_fail("global weather times were not converted")
		return
	if settings.cloud_texture(0) != "Textures/Tx_Sky_Clear.tga":
		_fail("INI-authored sky texture path was not resolved")
		return
	if settings.weather_profile(2).get("Fog Day Color") != Color8(150, 187, 209):
		_fail("Fog weather profile was not typed as a color")
		return
	if not is_equal_approx(float(settings.moons.masser.speed), 0.5) \
		or not is_equal_approx(float(settings.moons.secunda.size), 40.0):
		_fail("Masser/Secunda settings were not retained")
		return
	if not is_equal_approx(settings.daylight(12.0), 1.0) \
		or not is_equal_approx(settings.daylight(0.0), 0.0):
		_fail("INI sunrise/sunset did not drive the daylight curve")
		return
	if settings.portable_dictionary().get("schema") != "kagrenac.tes3.weather_ini.v1":
		_fail("portable bake metadata is missing its schema version")
		return
	var written: Dictionary = RuntimeBaker.save_weather_settings(
		settings.portable_dictionary(), "tes3", "res://weather_ini_smoke_output")
	if not bool(written.get("ok", false)):
		_fail("weather settings could not be written for baking: %s" % written.get("error", "unknown"))
		return
	var restored = WeatherINI.load_portable_file(str(written.path))
	if not restored.available or not is_equal_approx(float(restored.moons.masser.speed), 0.5):
		_fail("baked weather settings did not restore their source profile")
		return
	var test_root := ProjectSettings.globalize_path("res://weather_ini_smoke_output")
	var settings_dir := test_root.path_join("tes3/settings")
	DirAccess.remove_absolute(settings_dir.path_join("morrowind_world_settings.json"))
	DirAccess.remove_absolute(settings_dir)
	DirAccess.remove_absolute(test_root.path_join("tes3"))
	DirAccess.remove_absolute(test_root)
	print("WEATHER_INI_PASS")
	quit(0)


func _fail(message: String) -> void:
	push_error(message)
	quit(1)
