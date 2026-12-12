shader_type spatial;
render_mode unshaded, blend_mix, depth_draw_never, cull_disabled;

uniform vec4 particle_color : source_color = vec4(0.8, 0.88, 0.96, 0.6);
// 0 = rain streak, 1 = snow flake, 2 = drifting dust/ash.
uniform int particle_style = 0;
uniform bool enhanced_rain = false;

void fragment() {
	vec2 centered = UV - vec2(0.5);
	float alpha_mask = 1.0;
	if (particle_style == 0) {
		float side = 1.0 - smoothstep(0.16, 0.5, abs(centered.x) * 2.0);
		float ends = smoothstep(0.0, 0.12, UV.y) * smoothstep(0.0, 0.12, 1.0 - UV.y);
		alpha_mask = side * ends;
		if (enhanced_rain) {
			float tapered = 1.0 - smoothstep(0.04, mix(0.12, 0.48, UV.y), abs(centered.x) * 2.0);
			alpha_mask = tapered * ends * mix(0.2, 1.0, UV.y);
		}
	} else {
		float radius = length(centered) * 2.0;
		alpha_mask = 1.0 - smoothstep(0.48, 0.95, radius);
	}
	ALBEDO = particle_color.rgb;
	ALPHA = particle_color.a * alpha_mask;
}
