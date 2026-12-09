shader_type sky;

uniform int world_style : hint_range(0, 1) = 0; // 0: Morrowind, 1: Oblivion.
uniform int weather_id : hint_range(-1, 9) = 0;
uniform vec3 sun_direction = vec3(0.0, 0.35, -1.0);
uniform float cloud_motion = 0.004;

float hash_cell(vec2 point) {
	return fract(sin(dot(point, vec2(127.1, 311.7))) * 43758.5453123);
}

float value_noise(vec2 point) {
	vec2 cell = floor(point);
	vec2 local = fract(point);
	local = local * local * (3.0 - 2.0 * local);
	float a = hash_cell(cell);
	float b = hash_cell(cell + vec2(1.0, 0.0));
	float c = hash_cell(cell + vec2(0.0, 1.0));
	float d = hash_cell(cell + vec2(1.0, 1.0));
	return mix(mix(a, b, local.x), mix(c, d, local.x), local.y);
}

float cloud_noise(vec2 point) {
	float total = 0.0;
	float amplitude = 0.55;
	for (int octave = 0; octave < 4; octave++) {
		total += value_noise(point) * amplitude;
		point = point * 2.03 + vec2(17.1, 9.2);
		amplitude *= 0.5;
	}
	return total;
}

void sky() {
	vec3 direction = normalize(EYEDIR);
	vec3 sun_dir = normalize(sun_direction);
	float daylight = smoothstep(-0.18, 0.12, sun_dir.y);
	float horizon = smoothstep(-0.16, 0.48, direction.y);

	vec3 mw_zenith = vec3(0.105, 0.205, 0.355);
	vec3 mw_horizon = vec3(0.59, 0.65, 0.70);
	vec3 ob_zenith = vec3(0.035, 0.205, 0.49);
	vec3 ob_horizon = vec3(0.48, 0.68, 0.84);
	vec3 night_zenith = vec3(0.006, 0.012, 0.045);
	vec3 night_horizon = vec3(0.018, 0.027, 0.075);

	vec3 zenith = mix(mw_zenith, ob_zenith, float(world_style));
	vec3 horizon_color = mix(mw_horizon, ob_horizon, float(world_style));
	vec3 color = mix(horizon_color, zenith, horizon);
	color = mix(mix(night_horizon, night_zenith, horizon), color, daylight);

	float sunset = pow(1.0 - abs(sun_dir.y), 5.0) * (1.0 - smoothstep(-0.22, 0.08, sun_dir.y));
	float sun_haze = pow(max(dot(direction, sun_dir), 0.0), 7.0) * sunset * (1.0 - horizon);
	vec3 sunset_color = mix(vec3(0.84, 0.30, 0.13), vec3(0.95, 0.48, 0.22), float(world_style));
	color = mix(color, sunset_color, clamp(sun_haze, 0.0, 0.62));

	float weather_clouds = 0.0;
	if (weather_id == 1) weather_clouds = 0.22;
	if (weather_id == 2 || weather_id == 3) weather_clouds = 0.42;
	if (weather_id == 4 || weather_id == 5 || weather_id == 8 || weather_id == 9) weather_clouds = 0.58;
	if (weather_id == 6 || weather_id == 7) weather_clouds = 0.72;
	float style_clouds = mix(0.0, 0.07, float(world_style));
	vec2 cloud_coordinates = vec2(direction.x * 2.0 + direction.y,
		direction.z * 2.0 - direction.y);
	float cloud_field = cloud_noise(cloud_coordinates * vec2(8.0, 5.0)
		+ vec2(TIME * cloud_motion, TIME * cloud_motion * 0.17));
	float cloud_cover = mix(0.68, 0.54, float(world_style)) - weather_clouds * 0.28 - style_clouds;
	float cloud = smoothstep(cloud_cover, cloud_cover + 0.20, cloud_field)
		* (1.0 - smoothstep(0.55, 0.9, abs(direction.y)));
	vec3 cloud_day = mix(vec3(0.78, 0.80, 0.79), vec3(0.94, 0.96, 1.0), float(world_style));
	vec3 cloud_night = vec3(0.09, 0.11, 0.18);
	vec3 cloud_color = mix(cloud_night, cloud_day, daylight);
	cloud_color = mix(cloud_color, sunset_color, sunset * 0.36);
	color = mix(color, cloud_color, cloud * (0.36 + daylight * 0.5));

	float sun_alignment = max(dot(direction, sun_dir), 0.0);
	float sun_disc = smoothstep(cos(0.012), cos(0.005), sun_alignment) * daylight;
	float sun_glow = pow(sun_alignment, 180.0) * 0.52 + pow(sun_alignment, 18.0) * 0.12;
	color += vec3(1.0, 0.76, 0.50) * (sun_disc + sun_glow * daylight);

	vec3 moon_dir = -sun_dir;
	float moon_alignment = max(dot(direction, moon_dir), 0.0);
	float moon = smoothstep(cos(0.009), cos(0.004), moon_alignment) * (1.0 - daylight);
	color += vec3(0.56, 0.68, 0.92) * moon * 0.72;

	float night = 1.0 - smoothstep(0.02, 0.28, daylight);
	vec2 star_coordinates = vec2(direction.x + direction.y * 0.37,
		direction.z - direction.y * 0.23);
	vec2 star_cell = floor(star_coordinates * 420.0);
	float star_seed = hash_cell(star_cell);
	float star = step(0.996, star_seed) * smoothstep(0.12, 0.32, direction.y);
	float twinkle = 0.68 + 0.32 * sin(TIME * (1.2 + star_seed * 3.5) + star_seed * TAU);
	color += vec3(0.72, 0.82, 1.0) * star * twinkle * night;

	COLOR = color;
}
