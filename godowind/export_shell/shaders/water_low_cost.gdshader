shader_type spatial;
render_mode unshaded, blend_mix, depth_draw_never, cull_disabled;

uniform vec4 water_color : source_color = vec4(0.10, 0.30, 0.38, 0.78);
uniform vec4 water_highlight : source_color = vec4(0.32, 0.52, 0.56, 0.35);
uniform float wave_scale = 18.0;
uniform float wave_speed = 0.22;
uniform float wave_strength = 0.035;

varying vec2 water_plane;

void vertex() {
	water_plane = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xz;
}

void fragment() {
	vec2 position = water_plane * wave_scale * 0.035;
	float t = TIME * wave_speed * 3.0;
	float wave_a = cos(dot(position, vec2(0.9, 0.62)) + t);
	float wave_b = cos(dot(position, vec2(-0.54, 1.26)) - t * 1.17);
	vec2 slope = (vec2(0.9, 0.62) * wave_a + vec2(-0.54, 1.26) * wave_b) * wave_strength;
	vec3 normal = normalize(NORMAL + TANGENT * slope.x + BINORMAL * slope.y);
	float rim = pow(1.0 - abs(dot(normal, VIEW)), 4.0);
	float shimmer = pow(clamp(wave_a * wave_b, 0.0, 1.0), 8.0);
	ALBEDO = mix(water_color.rgb, water_highlight.rgb, clamp(rim * 0.60 + shimmer * 0.12, 0.0, 1.0));
	ALPHA = mix(water_color.a, 0.94, rim);
}
