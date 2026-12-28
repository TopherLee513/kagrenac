shader_type spatial;
render_mode blend_mix, depth_draw_opaque, cull_disabled;

uniform vec4 water_color : source_color = vec4(0.10, 0.30, 0.38, 0.78);
uniform vec4 water_highlight : source_color = vec4(0.32, 0.52, 0.56, 1.0);
uniform vec4 shoreline_color : source_color = vec4(0.33, 0.48, 0.39, 1.0);
uniform vec4 foam_color : source_color = vec4(0.78, 0.83, 0.75, 1.0);
uniform float wave_scale = 9.0;
uniform float wave_speed = 0.12;
uniform float wave_strength = 0.008;
uniform float shoreline_depth = 1.8;
uniform sampler2D scene_depth_texture : hint_depth_texture, repeat_disable, filter_nearest;

varying vec2 water_plane;
varying float water_view_depth;
varying float water_world_height;

void vertex() {
	water_plane = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xz;
	water_world_height = (MODEL_MATRIX * vec4(VERTEX, 1.0)).y;
	water_view_depth = -(MODELVIEW_MATRIX * vec4(VERTEX, 1.0)).z;
}

void fragment() {
	vec2 position = water_plane * wave_scale * 0.012;
	float t = TIME * wave_speed;
	float wave_a = sin(dot(position, vec2(0.82, 0.57)) + t);
	float wave_b = sin(dot(position, vec2(-0.43, 0.91)) - t * 0.83);
	vec2 slope = (vec2(0.82, 0.57) * wave_a + vec2(-0.43, 0.91) * wave_b) * wave_strength;
	NORMAL = normalize(NORMAL + TANGENT * slope.x + BINORMAL * slope.y);
	float fresnel = pow(1.0 - clamp(abs(dot(normalize(NORMAL), normalize(VIEW))), 0.0, 1.0), 3.0);
	float raw_scene_depth = texture(scene_depth_texture, SCREEN_UV).r;
	vec3 ndc = vec3(SCREEN_UV * 2.0 - 1.0, raw_scene_depth);
	vec4 scene_view = INV_PROJECTION_MATRIX * vec4(ndc, 1.0);
	float scene_view_depth = -scene_view.z / max(abs(scene_view.w), 0.00001);
	float water_thickness = max(scene_view_depth - water_view_depth, 0.0);
	float shoreline = 1.0 - smoothstep(0.12, max(shoreline_depth, 0.13), water_thickness);
	float foam_noise = sin(position.x * 1.7 + position.y * 1.2 + TIME * wave_speed * 1.8)
		* sin(position.y * 1.9 - TIME * wave_speed * 1.3);
	float foam = shoreline * smoothstep(0.72, 0.94, foam_noise * 0.5 + 0.5);
	float underwater = step(CAMERA_POSITION_WORLD.y, water_world_height - 0.02);
	ALBEDO = mix(water_color.rgb, water_highlight.rgb, fresnel * 0.12 + abs(wave_a - wave_b) * 0.025);
	ALBEDO = mix(ALBEDO, shoreline_color.rgb, shoreline * 0.22);
	ALBEDO = mix(ALBEDO, foam_color.rgb, foam * 0.18);
	ALBEDO = mix(ALBEDO, vec3(0.045, 0.20, 0.28), underwater * 0.48);
	ROUGHNESS = 0.22;
	SPECULAR = mix(0.48, 0.22, underwater);
	// Keep the original water tint visible through a restrained surface layer.
	// Depth intersection softens contact at banks; it is not a physics simulation.
	ALPHA = clamp(water_color.a * 0.70 + shoreline * 0.035 + foam * 0.05 + underwater * 0.12, 0.24, 0.76);
}
