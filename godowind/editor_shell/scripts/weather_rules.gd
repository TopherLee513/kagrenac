extends RefCounted

const WEATHER_NAMES := [
	"Clear", "Cloudy", "Fog", "Overcast", "Rain", "Thunderstorm", "Ashstorm", "Blight",
	"Snow", "Blizzard",
]


static func choose_weather(chances: PackedByteArray, rng: RandomNumberGenerator) -> int:
	var total := 0
	for index in mini(chances.size(), WEATHER_NAMES.size()):
		total += int(chances[index])
	if total <= 0:
		return 0
	var roll := rng.randi_range(1, total)
	for index in mini(chances.size(), WEATHER_NAMES.size()):
		roll -= int(chances[index])
		if roll <= 0:
			return index
	return 0


static func weather_name(weather_id: int) -> String:
	if weather_id < 0 or weather_id >= WEATHER_NAMES.size():
		return "Unknown"
	return WEATHER_NAMES[weather_id]
