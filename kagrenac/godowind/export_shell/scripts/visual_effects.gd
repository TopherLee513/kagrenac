extends CanvasLayer

const SCREEN_SHADER: Shader = preload("res://shaders/screen_adjustments.gdshader")

var _screen_rect: ColorRect
var _screen_material: ShaderMaterial
var _gameplay_active := false
var _saturation := 1.0
var _brightness := 1.0
var _cel_shading := false
var _underwater := false


func _ready() -> void:
	layer = 5
	_screen_rect = ColorRect.new()
	_screen_rect.name = "ScreenAdjustments"
	_screen_rect.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_screen_rect.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_screen_material = ShaderMaterial.new()
	_screen_material.shader = SCREEN_SHADER
	_screen_rect.material = _screen_material
	add_child(_screen_rect)
	apply_settings({})


func apply_settings(settings: Dictionary) -> void:
	_saturation = clampf(float(settings.get("screen_saturation", 1.0)), 0.0, 2.0)
	_brightness = clampf(float(settings.get("screen_brightness", 1.0)), 0.0, 2.0)
	_cel_shading = bool(settings.get("cell_shading", false))
	if _screen_material == null:
		return
	_screen_material.set_shader_parameter("saturation", _saturation)
	_screen_material.set_shader_parameter("brightness", _brightness)
	_screen_material.set_shader_parameter("cel_shading", 1.0 if _cel_shading else 0.0)
	_screen_material.set_shader_parameter("underwater_amount", 1.0 if _underwater else 0.0)
	_refresh_visibility()


func set_gameplay_active(active: bool) -> void:
	_gameplay_active = active
	_refresh_visibility()


func set_underwater(active: bool) -> void:
	_underwater = active
	if _screen_material != null:
		_screen_material.set_shader_parameter("underwater_amount", 1.0 if active else 0.0)
	_refresh_visibility()


func _refresh_visibility() -> void:
	if _screen_rect == null:
		return
	_screen_rect.visible = _gameplay_active and (
		not is_equal_approx(_saturation, 1.0)
		or not is_equal_approx(_brightness, 1.0)
		or _cel_shading
		or _underwater
	)
