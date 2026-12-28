shader_type canvas_item;
render_mode unshaded, blend_mix;

uniform sampler2D screen_texture : hint_screen_texture, repeat_disable, filter_linear;
uniform float saturation : hint_range(0.0, 2.0) = 1.0;
uniform float brightness : hint_range(0.0, 2.0) = 1.0;
uniform float cel_shading : hint_range(0.0, 1.0) = 0.0;
uniform float underwater_amount : hint_range(0.0, 1.0) = 0.0;
uniform float color_bands : hint_range(2.0, 6.0) = 4.0;
uniform float outline_strength : hint_range(0.0, 0.5) = 0.14;
uniform float outline_threshold : hint_range(0.03, 0.6) = 0.22;
uniform vec3 outline_color : source_color = vec3(0.08, 0.13, 0.20);
uniform vec3 shadow_tint : source_color = vec3(0.38, 0.53, 0.69);

const vec3 LUMA = vec3(0.2126, 0.7152, 0.0722);

float luma_at(vec2 uv) {
	return dot(texture(screen_texture, uv).rgb, LUMA);
}

void fragment() {
	vec3 source = texture(screen_texture, SCREEN_UV).rgb;
	vec3 color = mix(vec3(dot(source, LUMA)), source, saturation) * brightness;

	if (cel_shading > 0.001) {
		float luma = clamp(dot(color, LUMA), 0.0, 1.0);
		float bands = max(color_bands, 2.0);
		float band = floor(luma * (bands - 1.0) + 0.5) / (bands - 1.0);

		// Quantize lighting gently while retaining the source hue and bright
		// material colors. The old pass pushed the darkest band toward black.
		float light_factor = mix(0.82, 1.14, band);
		vec3 toon = color * light_factor;
		float shadow_weight = (1.0 - smoothstep(0.08, 0.38, luma)) * 0.18;
		toon = mix(toon, max(toon, shadow_tint * 0.16), shadow_weight);
		color = mix(color, toon, cel_shading);

		vec2 px = SCREEN_PIXEL_SIZE;
		float edge = max(
			abs(luma_at(SCREEN_UV + vec2(px.x, 0.0)) - luma_at(SCREEN_UV - vec2(px.x, 0.0))),
			abs(luma_at(SCREEN_UV + vec2(0.0, px.y)) - luma_at(SCREEN_UV - vec2(0.0, px.y))));
		float line = smoothstep(outline_threshold, outline_threshold + 0.12, edge);
		color = mix(color, outline_color, line * outline_strength * cel_shading);
	}
	vec3 underwater_color = color * vec3(0.40, 0.72, 0.88) + vec3(0.005, 0.025, 0.045);
	color = mix(color, underwater_color, clamp(underwater_amount, 0.0, 1.0) * 0.72);

	COLOR = vec4(clamp(color, vec3(0.0), vec3(1.0)), 1.0);
}
