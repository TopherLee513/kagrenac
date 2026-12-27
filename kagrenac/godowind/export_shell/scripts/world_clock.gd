extends RefCounted

const MONTHS := [
	"Morning Star", "Sun's Dawn", "First Seed", "Rain's Hand", "Second Seed", "Mid Year",
	"Sun's Height", "Last Seed", "Hearthfire", "Frostfall", "Sun's Dusk", "Evening Star",
]

var day: int = 16
var month: int = 8
var year: int = 427
var hour: float = 8.0
var elapsed_days: int = 0


func advance(real_seconds: float, game_seconds_per_real_second: float) -> int:
	if real_seconds <= 0.0 or game_seconds_per_real_second <= 0.0:
		return 0
	var total_seconds := hour * 3600.0 + real_seconds * game_seconds_per_real_second
	var days_advanced := floori(total_seconds / 86400.0)
	hour = fposmod(total_seconds / 3600.0, 24.0)
	for _day_index in days_advanced:
		day += 1
		elapsed_days += 1
		# TES3's game globals use a 1..30 day month range.
		if day > 30:
			day = 1
			month += 1
			if month > 12:
				month = 1
				year += 1
	return days_advanced


func time_text() -> String:
	var whole_minutes := int(floor(hour * 60.0))
	return "%02d:%02d" % [int(whole_minutes / 60), whole_minutes % 60]


func date_text() -> String:
	var month_name: String = MONTHS[clampi(month - 1, 0, MONTHS.size() - 1)]
	return "%d %s, 3E %d" % [day, month_name, year]
