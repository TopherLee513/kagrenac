extends Resource
class_name TES3WeatherINI

## Typed, read-only view of Morrowind.ini values that affect TES3 world display.
## The raw Keening snapshot remains available on `source_ini` so baking can
## preserve settings this runtime has not interpreted yet.

const WEATHER_PROFILES := [
	"Clear", "Cloudy", "Foggy", "Overcast", "Rain", "Thunderstorm",
	"Ashstorm", "Blight", "Snow", "Snow",
]

@export var source_path: String = ""
@export var available: bool = false
@export var source_ini: Dictionary = {}
@export var weather_options: Dictionary = {}
@export var weather_profiles: Dictionary = {}
@export var moons: Dictionary = {}
@export var sunrise_time: float = 6.0
@export var sunset_time: float = 18.0
@export var sunrise_duration: float = 2.0
@export var sunset_duration: float = 2.0
@export var sky_transition_times: Dictionary = {}


static func from_snapshot(snapshot: Dictionary) -> Resource:
	var result = load("res://addons/godowind/tes3/weather_ini.gd").new()
	result.source_path = str(snapshot.get("path", ""))
	result.available = bool(snapshot.get("available", false))
	result.source_ini = snapshot.duplicate(true)
	if not result.available:
		return result

	var sections: Dictionary = snapshot.get("sections", {})
	var weather_section: Dictionary = sections.get("Weather", {})
	result.weather_options = _parse_entries(weather_section)
	result.sunrise_time = _number(weather_section, "Sunrise Time", 6.0)
	result.sunset_time = _number(weather_section, "Sunset Time", 18.0)
	result.sunrise_duration = _number(weather_section, "Sunrise Duration", 2.0)
	result.sunset_duration = _number(weather_section, "Sunset Duration", 2.0)
	result.sky_transition_times = {
		"pre_sunrise": _number(weather_section, "Sky Pre-Sunrise Time", 0.5),
		"post_sunrise": _number(weather_section, "Sky Post-Sunrise Time", 1.0),
		"pre_sunset": _number(weather_section, "Sky Pre-Sunset Time", 1.5),
		"post_sunset": _number(weather_section, "Sky Post-Sunset Time", 0.5),
		"stars_post_sunset": _number(weather_section, "Stars Post-Sunset Start", 1.0),
		"stars_pre_sunrise": _number(weather_section, "Stars Pre-Sunrise Finish", 2.0),
		"stars_fade_duration": _number(weather_section, "Stars Fading Duration", 2.0),
	}

	for profile_name in ["Clear", "Cloudy", "Foggy", "Overcast", "Rain",
		"Thunderstorm", "Ashstorm", "Blight", "Snow"]:
		var section_name: String = "Weather " + str(profile_name)
		if sections.has(section_name):
			result.weather_profiles[profile_name] = _parse_entries(sections[section_name])

	var moon_section: Dictionary = sections.get("Moons", {})
	for moon_name in ["Masser", "Secunda"]:
		var moon: Dictionary = {}
		var prefix: String = str(moon_name) + " "
		for raw_key in moon_section:
			var key := str(raw_key)
			if key.begins_with(prefix):
				moon[key.trim_prefix(prefix).to_snake_case()] = _parse_value(key, str(moon_section[raw_key]))
		if not moon.is_empty():
			result.moons[moon_name.to_lower()] = moon
	return result


static func from_portable_dictionary(data: Dictionary) -> Resource:
	var snapshot: Dictionary = data.get("source_ini", {})
	return from_snapshot(snapshot)


static func load_portable_file(path: String) -> Resource:
	if not FileAccess.file_exists(path):
		return from_snapshot({})
	var file := FileAccess.open(path, FileAccess.READ)
	if file == null:
		return from_snapshot({})
	var parsed: Variant = JSON.parse_string(file.get_as_text())
	if not parsed is Dictionary:
		return from_snapshot({})
	return from_portable_dictionary(parsed)


func weather_profile(weather_id: int) -> Dictionary:
	if not available or weather_id < 0 or weather_id >= WEATHER_PROFILES.size():
		return {}
	return weather_profiles.get(WEATHER_PROFILES[weather_id], {})


func cloud_texture(weather_id: int) -> String:
	var path := str(weather_profile(weather_id).get("Cloud Texture", "" )).strip_edges()
	if path.is_empty():
		return ""
	if path.contains("/") or path.contains("\\"):
		return path.replace("\\", "/")
	return "Textures/" + path


func daylight(hour: float) -> float:
	if not available:
		return clampf(sin((hour - 6.0) * TAU / 24.0), 0.0, 1.0)
	var duration := fposmod(sunset_time - sunrise_time, 24.0)
	if duration <= 0.0:
		return 0.0
	var day_phase := fposmod(hour - sunrise_time, 24.0)
	if day_phase > duration:
		return 0.0
	return maxf(0.0, sin(day_phase * PI / duration))


func color_at(weather_id: int, channel: String, hour: float) -> Color:
	var profile := weather_profile(weather_id)
	if profile.is_empty():
		return Color.WHITE
	var night := _profile_color(profile, channel + " Night Color", Color(0.04, 0.05, 0.08))
	var sunrise := _profile_color(profile, channel + " Sunrise Color", night)
	var day := _profile_color(profile, channel + " Day Color", sunrise)
	var sunset := _profile_color(profile, channel + " Sunset Color", sunrise)
	var timing := weather_options
	var pre_sunrise := _number(timing, "" + channel + " Pre-Sunrise Time",
		float(sky_transition_times.get("pre_sunrise", 0.5)))
	var post_sunrise := _number(timing, "" + channel + " Post-Sunrise Time",
		float(sky_transition_times.get("post_sunrise", 1.0)))
	var pre_sunset := _number(timing, "" + channel + " Pre-Sunset Time",
		float(sky_transition_times.get("pre_sunset", 1.5)))
	var post_sunset := _number(timing, "" + channel + " Post-Sunset Time",
		float(sky_transition_times.get("post_sunset", 0.5)))
	var sunrise_start := fposmod(sunrise_time - pre_sunrise, 24.0)
	var sunrise_middle := fposmod(sunrise_time, 24.0)
	var sunrise_end := fposmod(sunrise_time + post_sunrise, 24.0)
	var sunset_start := fposmod(sunset_time - pre_sunset, 24.0)
	var sunset_middle := fposmod(sunset_time, 24.0)
	var sunset_end := fposmod(sunset_time + post_sunset, 24.0)
	var normalized_hour := fposmod(hour, 24.0)
	if _time_between(normalized_hour, sunrise_start, sunrise_middle):
		return night.lerp(sunrise, _time_fraction(normalized_hour, sunrise_start, sunrise_middle))
	if _time_between(normalized_hour, sunrise_middle, sunrise_end):
		return sunrise.lerp(day, _time_fraction(normalized_hour, sunrise_middle, sunrise_end))
	if _time_between(normalized_hour, sunset_start, sunset_middle):
		return day.lerp(sunset, _time_fraction(normalized_hour, sunset_start, sunset_middle))
	if _time_between(normalized_hour, sunset_middle, sunset_end):
		return sunset.lerp(night, _time_fraction(normalized_hour, sunset_middle, sunset_end))
	return day if daylight(hour) > 0.0 else night


func portable_dictionary() -> Dictionary:
	## Preserve the full parsed INI in generated/baked metadata. Callers choose
	## res:// for editor bakes or user:// for runtime bakes.
	return {
		"schema": "kagrenac.tes3.weather_ini.v1",
		"available": available,
		"source_path": source_path.get_file(),
		"source_ini": _portable_source_ini(),
		"weather_options": _json_compatible(weather_options),
		"weather_profiles": _json_compatible(weather_profiles),
		"moons": _json_compatible(moons),
		"sunrise_time": sunrise_time,
		"sunset_time": sunset_time,
		"sunrise_duration": sunrise_duration,
		"sunset_duration": sunset_duration,
		"sky_transition_times": _json_compatible(sky_transition_times),
	}


func _portable_source_ini() -> Dictionary:
	var result: Dictionary = source_ini.duplicate(true)
	result["path"] = source_path.get_file()
	result["comments"] = PackedStringArray()
	result["error"] = ""
	var sections: Dictionary = result.get("sections", {}).duplicate(true)
	# Plug-in selection is a separate, load-order-aware decision and must never
	# be frozen into a baked world settings snapshot.
	sections.erase("Game Files")
	result["sections"] = sections
	return result


static func _json_compatible(value: Variant) -> Variant:
	if value is Color:
		return [value.r, value.g, value.b, value.a]
	if value is Dictionary:
		var result: Dictionary = {}
		for key in value:
			result[str(key)] = _json_compatible(value[key])
		return result
	if value is Array:
		var result: Array = []
		for entry in value:
			result.append(_json_compatible(entry))
		return result
	if value is PackedStringArray or value is PackedByteArray or value is PackedInt32Array \
		or value is PackedInt64Array or value is PackedFloat32Array or value is PackedFloat64Array:
		var result: Array = []
		for entry in value:
			result.append(_json_compatible(entry))
		return result
	return value


static func _parse_entries(entries: Dictionary) -> Dictionary:
	var parsed: Dictionary = {}
	for raw_key in entries:
		var key := str(raw_key)
		parsed[key] = _parse_value(key, str(entries[raw_key]))
	return parsed


static func _parse_value(key: String, value: String) -> Variant:
	if key.ends_with("Color"):
		var components := value.split(",")
		if components.size() >= 3:
			return Color8(int(components[0].strip_edges()), int(components[1].strip_edges()),
				int(components[2].strip_edges()))
	if value.strip_edges().is_valid_float():
		return float(value)
	return value


static func _number(values: Dictionary, key: String, fallback: float) -> float:
	var raw: Variant = values.get(key, fallback)
	if raw is float or raw is int:
		return float(raw)
	var text := str(raw).strip_edges()
	return float(text) if text.is_valid_float() else fallback


static func _profile_color(profile: Dictionary, key: String, fallback: Color) -> Color:
	var value: Variant = profile.get(key, fallback)
	return value if value is Color else fallback


static func _time_between(hour: float, start: float, finish: float) -> bool:
	if start <= finish:
		return hour >= start and hour <= finish
	return hour >= start or hour <= finish


static func _time_fraction(hour: float, start: float, finish: float) -> float:
	var total := fposmod(finish - start, 24.0)
	if total <= 0.0001:
		return 1.0
	return clampf(fposmod(hour - start, 24.0) / total, 0.0, 1.0)
