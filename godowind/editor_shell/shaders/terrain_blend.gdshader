shader_type spatial;
render_mode unshaded, cull_back, depth_draw_opaque;

uniform sampler2DArray land_textures : source_color, repeat_enable, filter_linear_mipmap;
uniform bool enhanced_ground_cover = false;
uniform float grass_tint_strength = 0.0;
uniform vec3 grass_tint : source_color = vec3(0.72, 0.92, 0.70);
uniform float grass_slope_start = 0.15;
uniform float grass_slope_end = 0.55;
uniform float snow_strength = 0.0;
uniform vec3 snow_color : source_color = vec3(0.91, 0.95, 1.0);
uniform float snow_line = 48.0;
uniform float snow_softness = 16.0;
uniform float snow_slope_start = 0.45;

varying vec4 v_weights;
varying flat vec4 v_layers;
varying vec3 v_baked;
varying float v_world_height;
varying vec2 v_world_xz;
varying vec3 v_world_normal;

void vertex() {
	v_weights = CUSTOM0;
	v_layers = CUSTOM1;
	v_baked = COLOR.rgb;
	vec4 world_position = MODEL_MATRIX * vec4(VERTEX, 1.0);
	v_world_height = world_position.y;
	v_world_xz = world_position.xz;
	v_world_normal = normalize(mat3(MODEL_MATRIX) * NORMAL);
}

void fragment() {
	vec3 color = texture(land_textures, vec3(UV, v_layers.r)).rgb * v_weights.r;
	color += texture(land_textures, vec3(UV, v_layers.g)).rgb * v_weights.g;
	color += texture(land_textures, vec3(UV, v_layers.b)).rgb * v_weights.b;
	color += texture(land_textures, vec3(UV, v_layers.a)).rgb * v_weights.a;
	vec3 light = clamp(v_baked * 1.45, vec3(0.42), vec3(1.0));
	color *= light;

	float upness = clamp(normalize(v_world_normal).y, 0.0, 1.0);
	float flat_mask = 1.0 - smoothstep(grass_slope_start, grass_slope_end, 1.0 - upness);
	float grass_mask = flat_mask * clamp(grass_tint_strength, 0.0, 1.0);
	color = mix(color, color * grass_tint, grass_mask);

	if (enhanced_ground_cover) {
		float green = smoothstep(0.015, 0.09, color.g - max(color.r, color.b));
		float wind = sin(dot(v_world_xz, vec2(0.41, 0.25)) + TIME * 1.6);
		float blades = sin(v_world_xz.x * 23.0 + sin(v_world_xz.y * 13.0) + wind * 0.9);
		float distance_fade = 1.0 - smoothstep(8.0, 30.0, length(VERTEX));
		color *= 1.0 + (blades * 0.10 + wind * 0.05) * green * flat_mask * distance_fade;
	}

	float snow_height = smoothstep(snow_line - max(snow_softness, 0.01), snow_line + max(snow_softness, 0.01), v_world_height);
	float snow_flatness = smoothstep(snow_slope_start, 1.0, upness);
	float snow_mask = snow_height * snow_flatness * clamp(snow_strength, 0.0, 1.0);
	color = mix(color, snow_color, snow_mask);
	ALBEDO = color;
}
