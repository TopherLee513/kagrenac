shader_type spatial;
render_mode unshaded, blend_mix, depth_draw_never, cull_disabled;

uniform vec4 water_color : source_color = vec4(0.10, 0.30, 0.38, 0.78);
uniform vec4 water_highlight : source_color = vec4(0.32, 0.52, 0.56, 0.35);
uniform float wave_scale = 18.0;
uniform float wave_speed = 0.22;
uniform float wave_strength = 0.035;

void fragment() {
	float wave_a = sin((UV.x + UV.y * 0.63) * wave_scale + TIME * wave_speed);
	float wave_b = sin((UV.y - UV.x * 0.47) * (wave_scale * 0.71) - TIME * (wave_speed * 0.73));
	float ripple = (wave_a + wave_b) * 0.5;
	float highlight = smoothstep(0.62, 0.94, ripple) * wave_strength * 10.0;
	ALBEDO = mix(water_color.rgb, water_highlight.rgb, clamp(highlight, 0.0, 0.35));
	ALPHA = water_color.a;
}
