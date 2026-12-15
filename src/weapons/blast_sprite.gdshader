shader_type spatial;
render_mode unshaded, cull_disabled, depth_draw_never, shadows_disabled;

uniform vec4 tint : source_color = vec4(1.0, 0.3, 0.06, 1.0);
uniform float progress = 0.0;
uniform float seed_offset = 0.0;
uniform bool smoke = false;
uniform sampler2D depth_texture : hint_depth_texture, repeat_disable, filter_nearest;

void vertex() {
	float size_x = length(MODEL_MATRIX[0].xyz);
	float size_y = length(MODEL_MATRIX[1].xyz);
	MODELVIEW_MATRIX = VIEW_MATRIX * mat4(INV_VIEW_MATRIX[0] * size_x,
		INV_VIEW_MATRIX[1] * size_y, INV_VIEW_MATRIX[2], MODEL_MATRIX[3]);
}

float hash(vec2 p) {
	return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

float noise(vec2 p) {
	vec2 cell = floor(p);
	vec2 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash(cell), hash(cell + vec2(1.0, 0.0)), f.x),
		mix(hash(cell + vec2(0.0, 1.0)), hash(cell + vec2(1.0, 1.0)), f.x), f.y);
}

void fragment() {
	vec2 p = UV * 2.0 - 1.0;
	vec2 drift = vec2(seed_offset, progress * 1.8);
	float turbulence = noise(p * 4.5 + drift) * 0.6 + noise(p * 10.0 - drift) * 0.25;
	float radius = length(p);
	float edge = radius + turbulence * 0.3;
	float mask = 1.0 - smoothstep(0.53, 0.97, edge);
	float fade = pow(1.0 - progress, 1.4);
	if (smoke) {
		ALBEDO = mix(vec3(0.055, 0.065, 0.08), vec3(0.23, 0.25, 0.28), turbulence);
		ALPHA = mask * fade * smoothstep(0.0, 0.14, progress) * 0.6;
	} else {
		float heat = clamp((1.0 - radius) * 1.2 - turbulence * 0.5 - progress * 0.65, 0.0, 1.0);
		vec3 hot = mix(tint.rgb * 0.6, tint.rgb * 3.0, smoothstep(0.0, 0.5, heat));
		ALBEDO = mix(hot, vec3(4.0, 3.6, 2.5), smoothstep(0.55, 0.9, heat));
		ALPHA = mask * fade;
	}
	float depth = texture(depth_texture, SCREEN_UV).r;
	vec3 ndc = vec3(SCREEN_UV * 2.0 - 1.0, depth);
	#if CURRENT_RENDERER == RENDERER_COMPATIBILITY
		ndc.z = depth * 2.0 - 1.0;
	#endif
	vec4 scene = INV_PROJECTION_MATRIX * vec4(ndc, 1.0);
	scene.xyz /= scene.w;
	ALPHA *= clamp((-scene.z + VERTEX.z) * 3.0, 0.0, 1.0);
}
