shader_type spatial;
render_mode unshaded, blend_add, depth_draw_never, cull_disabled, shadows_disabled;

float hash(vec2 p) {
	return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

float noise(vec2 p) {
	vec2 cell = floor(p);
	vec2 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash(cell), hash(cell + vec2(1, 0)), f.x),
		mix(hash(cell + vec2(0, 1)), hash(cell + vec2(1)), f.x), f.y);
}

void vertex() {
	MODELVIEW_MATRIX = VIEW_MATRIX * mat4(
		INV_VIEW_MATRIX[0], INV_VIEW_MATRIX[1], INV_VIEW_MATRIX[2], MODEL_MATRIX[3]);
}

void fragment() {
	float height = 1.0 - UV.y;
	float wobble = (noise(vec2(height * 5.0 - TIME * 2.5, 8.0)) - 0.5) * height * 0.5;
	float width = mix(0.30, 0.04, height);
	float plume = 1.0 - smoothstep(width * 0.45, width, abs(UV.x - 0.5 + wobble));
	float turbulence = noise(vec2(UV.x * 14.0, height * 9.0 - TIME * 4.0));
	float heat = clamp(1.25 - height + turbulence * 0.35, 0.0, 1.0);
	ALBEDO = mix(vec3(0.65, 0.07, 0.01), vec3(1.0, 0.82, 0.34), heat);
	ALPHA = plume * smoothstep(0.0, 0.08, height) *
		(1.0 - smoothstep(0.68, 1.0, height + turbulence * 0.12)) * 0.72;
}
