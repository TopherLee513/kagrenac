extends Resource
class_name TES3CellData

## Engine-facing snapshot of a TES3 CELL and its resolved placed references.
## Positions remain in Godot metres after the adapter's TES3 coordinate conversion.
@export var editor_id: String = ""
@export var interior: bool = true
@export var flags: int = 0
@export var grid: Vector2i = Vector2i.ZERO
@export var region_id: String = ""
@export var illegal_to_sleep: bool = false
@export var behave_like_exterior: bool = false
@export var reference_count: int = 0
@export var has_reference_count: bool = false
@export var nam9: int = 0
@export var map_color: int = 0
@export var has_map_color: bool = false
@export var has_water: bool = false
@export var water_height: float = 0.0
@export var has_water_height: bool = false
@export var has_ambient: bool = false
@export var ambient_color: Color = Color(0.25, 0.25, 0.25)
@export var sunlight_color: Color = Color.WHITE
@export var fog_color: Color = Color(0.5, 0.5, 0.5)
@export_range(0.0, 1.0) var fog_density: float = 0.0
@export var weather_chances: PackedByteArray = PackedByteArray()
@export var region_sounds: PackedStringArray = PackedStringArray()
@export var region_sound_chances: PackedByteArray = PackedByteArray()
@export var weather_ids: PackedStringArray = PackedStringArray()
@export var region_name: String = ""
@export var climate: Vector3 = Vector3.ZERO
@export var dialogue_ids: PackedStringArray = PackedStringArray()
@export var placed_objects: Array[Dictionary] = []
