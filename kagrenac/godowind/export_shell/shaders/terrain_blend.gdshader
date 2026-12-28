shader_type spatial;
render_mode unshaded, cull_back, depth_draw_opaque;

uniform sampler2DArray land_textures : source_color, repeat_enable, filter_linear_mipmap;
uniform bool enhanced_ground_cover = false;
uniform float dust_strength = 0.0;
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
varying vec4 v_weights_b;
varying flat vec4 v_layers_b;
varying float v_weight_9;
varying flat float v_layer_9;
varying vec3 v_baked;
varying float v_world_height;
varying vec2 v_world_xz;
varying vec3 v_world_position;
varying vec3 v_world_normal;

float terrain_hash(vec2 p) {
	return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

float value_noise(vec2 p) {
	vec2 cell = floor(p);
	vec2 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(terrain_hash(cell), terrain_hash(cell + vec2(1.0, 0.0)), f.x),
		mix(terrain_hash(cell + vec2(0.0, 1.0)), terrain_hash(cell + vec2(1.0, 1.0)), f.x), f.y);
}

float blade_shape(vec2 p, float width, float height) {
	float taper = mix(width, 0.0, clamp(p.y / max(height, 0.001), 0.0, 1.0));
	float side = abs(p.x - 0.5);
	return (1.0 - smoothstep(taper - 0.025, taper + 0.025, side))
		* (1.0 - smoothstep(height - 0.03, height + 0.03, p.y));
}

void vertex() {
	v_weights = CUSTOM0;
	v_layers = CUSTOM1;
	v_weights_b = CUSTOM2;
	v_layers_b = CUSTOM3;
	v_weight_9 = UV2.x;
	v_layer_9 = UV2.y;
	v_baked = COLOR.rgb;
	vec4 world_position = MODEL_MATRIX * vec4(VERTEX, 1.0);
	v_world_height = world_position.y;
	v_world_xz = world_position.xz;
	v_world_position = world_position.xyz;
	v_world_normal = normalize(mat3(MODEL_MATRIX) * NORMAL);
}

void fragment() {
	vec3 color = texture(land_textures, vec3(UV, v_layers.r)).rgb * v_weights.r;
	color += texture(land_textures, vec3(UV, v_layers.g)).rgb * v_weights.g;
	color += texture(land_textures, vec3(UV, v_layers.b)).rgb * v_weights.b;
	color += texture(land_textures, vec3(UV, v_layers.a)).rgb * v_weights.a;
	color += texture(land_textures, vec3(UV, v_layers_b.r)).rgb * v_weights_b.r;
	color += texture(land_textures, vec3(UV, v_layers_b.g)).rgb * v_weights_b.g;
	color += texture(land_textures, vec3(UV, v_layers_b.b)).rgb * v_weights_b.b;
	color += texture(land_textures, vec3(UV, v_layers_b.a)).rgb * v_weights_b.a;
	color += texture(land_textures, vec3(UV, v_layer_9)).rgb * v_weight_9;
	vec3 light = clamp(v_baked * 1.45, vec3(0.42), vec3(1.0));
	color *= light;

	float upness = clamp(normalize(v_world_normal).y, 0.0, 1.0);
	float flat_mask = 1.0 - smoothstep(grass_slope_start, grass_slope_end, 1.0 - upness);
	float grass_mask = flat_mask * clamp(grass_tint_strength, 0.0, 1.0);
	color = mix(color, color * grass_tint, grass_mask);

	if (enhanced_ground_cover) {
		float green = smoothstep(0.015, 0.09, color.g - max(color.r, color.b));
		float suitable_soil = smoothstep(0.12, 0.30, color.g) * (1.0 - smoothstep(0.38, 0.62, max(color.r, color.b)));
		float ground_mask = max(green, suitable_soil * 0.58) * flat_mask;
		// Terrain meshes can be authored in world-space or cell-local space.
		// Fade relative to the camera in either case; distance(VERTEX) fades
		// everything away on cells whose origin is far from world (0, 0, 0).
		float camera_distance = distance(v_world_position, CAMERA_POSITION_WORLD);
		float distance_fade = 1.0 - smoothstep(18.0, 58.0, camera_distance);
		// Small repeated tufts give this independent option a useful coverage
		// preview without spawning geometry or changing collision.
		vec2 tuft_grid = v_world_xz * 2.8;
		vec2 tuft_cell = floor(tuft_grid);
		vec2 tuft_uv = fract(tuft_grid);
		float tuft_seed = terrain_hash(tuft_cell);
		float tuft_visible = step(0.48, tuft_seed) * ground_mask * distance_fade;
		float wind = sin(dot(v_world_xz, vec2(0.41, 0.25)) + TIME * 1.6);
		float blade_a = blade_shape(tuft_uv + vec2(wind * 0.035, 0.0), 0.20, 0.78);
		float blade_b = blade_shape(tuft_uv + vec2(-0.22 + wind * 0.025, -0.05), 0.16, 0.57);
		float blade_c = blade_shape(tuft_uv + vec2(0.23 + wind * 0.02, -0.08), 0.15, 0.52);
		float blades = max(blade_a, max(blade_b, blade_c)) * tuft_visible;
		color = mix(color, mix(color, vec3(0.20, 0.38, 0.14), 0.48 + 0.08 * wind), blades * 0.62);
		// A sparse golden flower head and short stem reads as dandelion cover
		// from the top view while remaining a terrain material test.
		vec2 flower_center = vec2(0.36 + terrain_hash(tuft_cell + vec2(7.0, 3.0)) * 0.28, 0.33);
		float flower_radius = mix(0.035, 0.065, terrain_hash(tuft_cell + vec2(2.0, 9.0)));
		float flower = 1.0 - smoothstep(flower_radius * 0.72, flower_radius, distance(tuft_uv, flower_center));
		float stem = blade_shape(tuft_uv + vec2(flower_center.x - 0.5, -0.02), 0.035, 0.30);
		float bloom_density = step(0.84, terrain_hash(tuft_cell + vec2(13.0, 5.0)));
		color = mix(color, vec3(0.28, 0.42, 0.16), stem * tuft_visible * bloom_density * 0.52);
		color = mix(color, vec3(0.96, 0.78, 0.20), flower * tuft_visible * bloom_density * 0.85);
	}
	if (dust_strength > 0.0) {
		// Keep the legacy dust option independent from the ground-cover test.
		float green = smoothstep(0.015, 0.09, color.g - max(color.r, color.b));
		float dry_material = smoothstep(0.10, 0.28, color.r - color.g * 0.72)
			* (1.0 - smoothstep(0.18, 0.36, green));
		float dust = smoothstep(0.64, 0.88, value_noise(v_world_xz * 0.72 + vec2(TIME * 0.11, -TIME * 0.07)));
		color = mix(color, color * vec3(1.12, 1.045, 0.92), dust * dry_material * clamp(dust_strength, 0.0, 1.0) * 0.22);
	}

	float snow_height = smoothstep(snow_line - max(snow_softness, 0.01), snow_line + max(snow_softness, 0.01), v_world_height);
	float snow_flatness = smoothstep(snow_slope_start, 1.0, upness);
	float snow_mask = snow_height * snow_flatness * clamp(snow_strength, 0.0, 1.0);
	color = mix(color, snow_color, snow_mask);
	ALBEDO = color;
}
