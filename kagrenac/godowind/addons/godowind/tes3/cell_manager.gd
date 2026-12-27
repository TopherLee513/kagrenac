extends RefCounted
class_name TES3CellManager

const CellData = preload("res://addons/godowind/tes3/cell_data.gd")


static func color_from_tes3(raw: int, fallback: Color) -> Color:
	if raw < 0:
		return fallback
	return Color8(raw & 255, (raw >> 8) & 255, (raw >> 16) & 255)


## Create and attach a resource snapshot for a runtime cell node.
static func attach_cell_data(cell: Node3D):
	if cell == null:
		return null
	var data = CellData.new()
	data.editor_id = str(cell.get_meta("kagrenac_cell", ""))
	data.interior = bool(cell.get_meta("kagrenac_interior", true))
	data.flags = int(cell.get_meta("tes3_cell_flags", 0))
	data.grid = Vector2i(int(cell.get_meta("kagrenac_grid_x", 0)), int(cell.get_meta("kagrenac_grid_y", 0)))
	data.region_id = str(cell.get_meta("tes3_region", ""))
	data.illegal_to_sleep = bool(cell.get_meta("tes3_illegal_to_sleep", false))
	data.behave_like_exterior = bool(cell.get_meta("tes3_behave_like_exterior", false))
	data.reference_count = int(cell.get_meta("tes3_reference_count", 0))
	data.has_reference_count = bool(cell.get_meta("tes3_has_reference_count", false))
	data.nam9 = int(cell.get_meta("tes3_nam9", 0))
	data.map_color = int(cell.get_meta("tes3_map_color", 0))
	data.has_map_color = bool(cell.get_meta("tes3_has_map_color", false))
	data.has_water = bool(cell.get_meta("tes3_has_water", false))
	data.water_height = float(cell.get_meta("tes3_water_height", 0.0))
	data.has_water_height = bool(cell.get_meta("tes3_has_water_height", false))
	data.has_ambient = bool(cell.get_meta("tes3_has_ambient", false))
	data.ambient_color = color_from_tes3(int(cell.get_meta("tes3_ambient_color", 0x404040)), Color(0.25, 0.25, 0.25))
	data.sunlight_color = color_from_tes3(int(cell.get_meta("tes3_sunlight_color", 0xFFFFFF)), Color.WHITE)
	data.fog_color = color_from_tes3(int(cell.get_meta("tes3_fog_color", 0x808080)), Color(0.5, 0.5, 0.5))
	data.fog_density = clampf(float(cell.get_meta("tes3_fog_density", 0.0)), 0.0, 1.0)
	data.weather_chances = cell.get_meta("tes3_weather_chances", PackedByteArray())
	data.region_sounds = cell.get_meta("tes3_region_sounds", PackedStringArray())
	data.region_sound_chances = cell.get_meta("tes3_region_sound_chances", PackedByteArray())
	data.weather_ids = cell.get_meta("tes3_weather_ids", PackedStringArray())
	data.region_name = str(cell.get_meta("tes3_region_name", ""))
	data.climate = Vector3(float(cell.get_meta("tes3_region_temperature", 0.0)),
		float(cell.get_meta("tes3_region_humidity", 0.0)),
		float(cell.get_meta("tes3_region_cloudiness", 0.0)))
	data.dialogue_ids = cell.get_meta("tes3_dialogue_ids", PackedStringArray())
	for child in cell.get_children():
		if not child.has_meta("object_id"):
			continue
		var reference: Dictionary = child.get_meta("tes3_reference_data", {}).duplicate(true)
		reference.merge({
			"object_id": str(child.get_meta("object_id")),
			"position": child.position,
			"rotation": child.rotation,
			"scale": child.scale,
			"marker": bool(child.get_meta("kagrenac_marker", false)),
			"mesh": str(child.get_meta("modl", "")),
			"reference_index": int(child.get_meta("tes3_refr_index", 0)),
			"master_index": int(child.get_meta("tes3_master_index", 0)),
			"reference_flags": int(child.get_meta("tes3_ref_flags", 0)),
			"blocked": bool(child.get_meta("tes3_blocked", false)),
			"owner": str(child.get_meta("tes3_owner", "")),
			"owner_rank": int(child.get_meta("tes3_owner_rank", -1)),
			"script_id": str(child.get_meta("tes3_script_id", "")),
			"sound_id": str(child.get_meta("tes3_sound_id", "")),
			"destination_cell": str(child.get_meta("tes3_destination_cell", "")),
			"destination_position": child.get_meta("tes3_destination_position", Vector3.ZERO),
			"destination_rotation": child.get_meta("tes3_destination_rotation", Vector3.ZERO),
			"has_destination": bool(child.get_meta("tes3_has_destination", false)),
			"inventory_count": int(child.get_meta("tes3_inventory_count", 0)),
			"lock_level": int(child.get_meta("tes3_lock_level", 0)),
			"lock_id": str(child.get_meta("tes3_lock_id", "")),
			"key_id": str(child.get_meta("tes3_key_id", "")),
			"trap_id": str(child.get_meta("tes3_trap_id", "")),
		}, true)
		data.placed_objects.append(reference)
	cell.set_meta("tes3_cell_data", data)
	return data
