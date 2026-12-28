shader_type sky;

uniform int world_style : hint_range(0, 1) = 0;
uniform int weather_id : hint_range(-1, 9) = 0;
uniform vec3 sun_direction = vec3(0.0, 0.35, -1.0);
uniform sampler2D starfield : source_color, filter_linear, repeat_enable;
uniform bool use_starfield = false;
uniform sampler2D weather_sky : source_color, filter_linear, repeat_enable;
uniform bool use_weather_sky = false;
uniform sampler2D moon_texture : source_color, filter_linear, repeat_disable;
uniform bool use_moon_texture = false;
uniform bool use_ini_sky_color = false;
uniform vec3 ini_sky_color = vec3(0.35, 0.45, 0.55);
uniform bool use_tes4_sky_color = false;
uniform vec3 tes4_sky_color = vec3(0.35, 0.45, 0.55);
uniform float ini_cloud_coverage = 1.0;
uniform vec3 masser_direction = vec3(0.0, 0.25, 1.0);
uniform vec3 secunda_direction = vec3(0.0, 0.25, 1.0);
uniform float masser_size = 94.0;
uniform float secunda_size = 40.0;
uniform float masser_visible = 0.0;
uniform float secunda_visible = 0.0;
uniform bool enhanced_clouds = true;
uniform bool god_rays_enabled = false;
uniform float cloud_motion = 0.0018;

float hash_cell(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }

float value_noise(vec2 p) {
	vec2 cell = floor(p);
	vec2 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash_cell(cell), hash_cell(cell + vec2(1.0, 0.0)), f.x),
		mix(hash_cell(cell + vec2(0.0, 1.0)), hash_cell(cell + vec2(1.0, 1.0)), f.x), f.y);
}

float cloud_noise(vec2 p) {
	float n = 0.0;
	float weight = 0.56;
	for (int i = 0; i < 5; i++) {
		n += value_noise(p) * weight;
		p = p * 2.02 + vec2(13.7, 8.3);
		weight *= 0.48;
	}
	return n;
}

void sky() {
	vec3 direction = normalize(EYEDIR);
	vec3 sun_dir = normalize(sun_direction);
	float daylight = smoothstep(-0.17, 0.14, sun_dir.y);
	float horizon = smoothstep(-0.18, 0.40, direction.y);
	vec3 zenith = mix(vec3(0.10, 0.20, 0.34), vec3(0.035, 0.19, 0.46), float(world_style));
	vec3 horizon_color = mix(vec3(0.57, 0.64, 0.69), vec3(0.49, 0.68, 0.84), float(world_style));
	vec3 color = mix(vec3(0.014, 0.020, 0.055), mix(horizon_color, zenith, horizon), daylight);
	float sunset = pow(1.0 - abs(sun_dir.y), 5.0) * (1.0 - smoothstep(-0.22, 0.08, sun_dir.y));
	vec3 sunset_color = mix(vec3(0.91, 0.36, 0.19), vec3(0.98, 0.49, 0.26), float(world_style));
	color = mix(color, sunset_color, sunset * (1.0 - horizon) * 0.55);

	// Godot sky UVs are not used here: direction-to-equirectangular mapping keeps
	// installed Morrowind panoramas upright instead of turning the horizon 90°.
	float azimuth = atan(direction.z, direction.x) / TAU + 0.5;
	float elevation = acos(clamp(direction.y, -1.0, 1.0)) / PI;
	vec2 sky_uv = vec2(fract(azimuth), clamp(elevation, 0.0, 1.0));
	float night = 1.0 - smoothstep(0.04, 0.30, daylight);
	if (use_weather_sky && daylight > 0.01) {
		vec3 authored_sky = texture(weather_sky, sky_uv).rgb;
		color = mix(color, authored_sky, daylight * 0.86);
	}
	if (use_ini_sky_color) {
		color = mix(color, ini_sky_color, 0.28);
	}
	if (use_tes4_sky_color) {
		color = mix(color, tes4_sky_color, 0.62);
	}
	if (use_starfield) {
		vec3 stars = texture(starfield, sky_uv).rgb;
		color += stars * night * smoothstep(0.03, 0.45, direction.y) * 0.78;
	} else {
		float stars = step(0.997, hash_cell(floor(vec2(azimuth, elevation) * vec2(420.0, 220.0))));
		color += vec3(0.75, 0.83, 1.0) * stars * night * smoothstep(0.05, 0.35, direction.y);
	}

	float weather_cover = 0.0;
	if (weather_id == 1) weather_cover = 0.24;
	if (weather_id == 2 || weather_id == 3) weather_cover = 0.43;
	if (weather_id == 4 || weather_id == 8) weather_cover = 0.58;
	if (weather_id == 5 || weather_id == 6 || weather_id == 7 || weather_id == 9) weather_cover = 0.72;
	if (enhanced_clouds && weather_cover > 0.0) {
		// Equirectangular x/y coordinates; the old x/z blend sheared clouds and
		// made their travel direction feel rotated relative to the horizon.
		vec2 cloud_uv = vec2(azimuth * 2.2, elevation * 1.8);
		vec2 drift = vec2(TIME * cloud_motion, TIME * cloud_motion * 0.23);
		float broad = cloud_noise(cloud_uv * vec2(9.0, 5.0) + drift);
		float detail = cloud_noise(cloud_uv * vec2(19.0, 11.0) - drift * 1.8);
		float field = broad * 0.76 + detail * 0.24;
		float cover = mix(0.76, 0.46, weather_cover);
		float clouds = smoothstep(cover - 0.13, cover + 0.10, field)
			* (1.0 - smoothstep(0.48, 0.83, abs(direction.y)));
		float storm = float(weather_id == 5 || weather_id == 6 || weather_id == 7 || weather_id == 9);
		vec3 cloud_day = mix(vec3(0.76, 0.79, 0.81), vec3(0.88, 0.93, 1.0), float(world_style));
		vec3 cloud_night = vec3(0.07, 0.085, 0.14);
		vec3 cloud_color = mix(cloud_night, cloud_day, daylight);
		cloud_color = mix(cloud_color, vec3(0.20, 0.23, 0.31), storm * weather_cover * 0.58);
		cloud_color = mix(cloud_color, sunset_color, sunset * 0.24);
		color = mix(color, cloud_color, clouds * (0.42 + daylight * 0.42));
		if (weather_id == 5) {
			float pulse = pow(max(0.0, sin(TIME * 1.7 + hash_cell(floor(cloud_uv * 7.0)) * TAU)), 36.0);
			color += vec3(0.62, 0.72, 0.92) * clouds * pulse * 0.48;
		}
	}

	float sun_dot = max(dot(direction, sun_dir), 0.0);
	color += vec3(1.0, 0.76, 0.52) * (smoothstep(cos(0.012), cos(0.005), sun_dot)
		+ pow(sun_dot, 24.0) * 0.10) * daylight;
	if (god_rays_enabled && daylight > 0.01) {
		// A restrained sky-only shaft hint. This is intentionally broad and dim:
		// sky shaders cannot be occluded by scene geometry, so strong contrast
		// reads as a graphic sunburst instead of atmospheric scattering.
		vec3 ray_right = normalize(cross(sun_dir, vec3(0.0, 1.0, 0.0)) + vec3(0.0001, 0.0, 0.0));
		vec3 ray_up = normalize(cross(ray_right, sun_dir));
		float ray_angle = atan(dot(direction, ray_up), dot(direction, ray_right));
		float ray_bands = 0.72 + 0.28 * pow(0.5 + 0.5 * cos(ray_angle * 9.0), 2.0);
		float ray_falloff = smoothstep(cos(0.48), cos(0.055), sun_dot);
		float horizon_fade = smoothstep(-0.08, 0.18, sun_dir.y);
		float rays = ray_bands * ray_falloff * horizon_fade * daylight
			* (1.0 - weather_cover * 0.62);
		color += mix(vec3(1.0, 0.65, 0.43), vec3(1.0, 0.91, 0.76), daylight) * rays * 0.028;
	}
	float masser_radius = 0.011 * clamp(masser_size / 94.0, 0.35, 1.4);
	float secunda_radius = 0.011 * clamp(secunda_size / 94.0, 0.25, 1.0);
	float masser_dot = dot(direction, normalize(masser_direction));
	float secunda_dot = dot(direction, normalize(secunda_direction));
	float masser_disc = (1.0 - smoothstep(cos(masser_radius * 0.78),
		cos(masser_radius), masser_dot)) * night * masser_visible;
	float secunda_disc = (1.0 - smoothstep(cos(secunda_radius * 0.78),
		cos(secunda_radius), secunda_dot)) * night * secunda_visible;
	if (use_moon_texture) {
		vec3 masser_right = normalize(cross(masser_direction, vec3(0.0, 1.0, 0.0)) + vec3(0.0001, 0.0, 0.0));
		vec3 masser_up = normalize(cross(masser_right, masser_direction));
		vec2 masser_uv = vec2(dot(direction, masser_right), dot(direction, masser_up))
			/ max(sin(masser_radius), 0.0001) * 0.5 + 0.5;
		vec4 masser = texture(moon_texture, masser_uv);
		color += masser.rgb * masser_disc * max(masser.a, 0.55) * 0.9;
		vec3 secunda_right = normalize(cross(secunda_direction, vec3(0.0, 1.0, 0.0)) + vec3(0.0001, 0.0, 0.0));
		vec3 secunda_up = normalize(cross(secunda_right, secunda_direction));
		vec2 secunda_uv = vec2(dot(direction, secunda_right), dot(direction, secunda_up))
			/ max(sin(secunda_radius), 0.0001) * 0.5 + 0.5;
		vec4 secunda = texture(moon_texture, secunda_uv);
		color += secunda.rgb * secunda_disc * max(secunda.a, 0.55) * 0.85;
	} else {
		color += vec3(0.62, 0.72, 0.94) * masser_disc * 0.82;
		color += vec3(0.70, 0.77, 0.91) * secunda_disc * 0.72;
	}
	COLOR = color;
}
