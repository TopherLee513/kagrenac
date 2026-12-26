shader_type canvas_item;
render_mode unshaded;

uniform sampler2D screen_texture : hint_screen_texture, repeat_disable, filter_linear;
uniform float saturation : hint_range(0.0, 2.0) = 1.0;
uniform float brightness : hint_range(0.0, 2.0) = 1.0;
uniform float cel_shading : hint_range(0.0, 1.0) = 0.0;
uniform float color_bands : hint_range(2.0, 8.0) = 5.0;
uniform float outline_strength : hint_range(0.0, 1.0) = 0.46;
uniform float outline_threshold : hint_range(0.01, 0.5) = 0.16;
uniform vec3 outline_color : source_color = vec3(0.055, 0.075, 0.12);
uniform vec3 shadow_tint : source_color = vec3(0.20, 0.31, 0.48);
uniform vec2 viewport_size = vec2(1280.0, 720.0);

float luminance_at(vec2 uv) {
	return dot(texture(screen_texture, clamp(uv, vec2(0.0), vec2(1.0))).rgb,
		vec3(0.2126, 0.7152, 0.0722));
}

void fragment() {
	vec3 source = texture(screen_texture, SCREEN_UV).rgb;
	float source_luminance = dot(source, vec3(0.2126, 0.7152, 0.0722));
	float color_strength = min(saturation + (cel_shading > 0.0 ? 0.22 : 0.0), 2.0);
	vec3 color = mix(vec3(source_luminance), source, color_strength) * brightness;
	if (cel_shading > 0.0) {
		float luminance = dot(color, vec3(0.2126, 0.7152, 0.0722));
		float band_count = max(color_bands - 1.0, 1.0);
		float band_luminance = floor(clamp(luminance, 0.0, 1.0) * band_count + 0.5) / band_count;
		float band_light = 0.52 + band_luminance * 0.62;
		vec3 toon_color = color * band_light;
		float shadow_amount = 1.0 - smoothstep(0.04, 0.42, luminance);
		toon_color = mix(toon_color, mix(shadow_tint, color, 0.42), shadow_amount * 0.55);
		color = mix(color, toon_color, cel_shading);

		vec2 pixel = 1.0 / max(viewport_size, vec2(1.0)) * 1.5;
		float center = luminance_at(SCREEN_UV);
		float edge = max(max(abs(center - luminance_at(SCREEN_UV + vec2(pixel.x, 0.0))),
			abs(center - luminance_at(SCREEN_UV - vec2(pixel.x, 0.0)))),
			max(abs(center - luminance_at(SCREEN_UV + vec2(0.0, pixel.y))),
			abs(center - luminance_at(SCREEN_UV - vec2(0.0, pixel.y)))));
		float outline = smoothstep(outline_threshold, outline_threshold * 2.2, edge);
		color = mix(color, outline_color, outline * outline_strength * cel_shading);
	}
	COLOR = vec4(color, 1.0);
}
