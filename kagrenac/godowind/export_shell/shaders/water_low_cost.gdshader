shader_type spatial;
render_mode unshaded, blend_mix, depth_draw_never, cull_disabled;

uniform vec4 water_color : source_color = vec4(0.10, 0.30, 0.38, 0.78);
uniform vec4 water_highlight : source_color = vec4(0.32, 0.52, 0.56, 0.35);
uniform vec4 shoreline_color : source_color = vec4(0.33, 0.48, 0.39, 0.88);
uniform vec4 foam_color : source_color = vec4(0.78, 0.83, 0.75, 0.92);
uniform float wave_scale = 18.0;
uniform float wave_speed = 0.22;
uniform float wave_strength = 0.035;
uniform float shoreline_depth = 2.8;
uniform sampler2D scene_depth_texture : hint_depth_texture, repeat_disable, filter_nearest;

varying vec2 water_plane;
varying float water_view_depth;

void vertex() {
	water_plane = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xz;
	water_view_depth = -(MODELVIEW_MATRIX * vec4(VERTEX, 1.0)).z;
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
	float raw_scene_depth = texture(scene_depth_texture, SCREEN_UV).r;
	vec3 ndc = vec3(SCREEN_UV * 2.0 - 1.0, raw_scene_depth);
	vec4 scene_view = INV_PROJECTION_MATRIX * vec4(ndc, 1.0);
	float scene_view_depth = -scene_view.z / max(abs(scene_view.w), 0.00001);
	float water_thickness = max(scene_view_depth - water_view_depth, 0.0);
	float shoreline = 1.0 - smoothstep(0.12, max(shoreline_depth, 0.13), water_thickness);
	float foam_noise = sin(position.x * 3.1 + position.y * 2.2 + TIME * wave_speed * 4.0)
		* sin(position.y * 3.8 - TIME * wave_speed * 2.7);
	float foam = shoreline * smoothstep(0.35, 0.82, foam_noise * 0.5 + 0.5);
	vec3 deep_color = mix(water_color.rgb, water_highlight.rgb, clamp(rim * 0.60 + shimmer * 0.12, 0.0, 1.0));
	vec3 shallow_color = mix(deep_color, shoreline_color.rgb, shoreline * 0.72);
	ALBEDO = mix(shallow_color, foam_color.rgb, foam * 0.72);
	// Depth-buffer intersection gives a soft shoreline against terrain and
	// opaque props. It is a visual contact effect, not a physics simulation.
	ALPHA = mix(water_color.a, shoreline_color.a, shoreline * 0.48);
	ALPHA = mix(ALPHA, foam_color.a, foam * 0.55);
}
