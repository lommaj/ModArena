shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled;

uniform vec4 tint : source_color = vec4(0.2, 0.85, 1.0, 1.0);
uniform float fade = 1.0;
uniform float age = 0.0;
uniform float beam_length = 1.0;
uniform float turns_per_meter = 0.65;
uniform bool spiral = false;
uniform bool halo = false;

void fragment() {
	float mask = 1.0;
	if (spiral) {
		float phase = (UV.x + UV.y * beam_length * turns_per_meter) * 6.283185 + age * 5.0;
		mask = pow(max(0.0, cos(phase)), 20.0);
		mask *= smoothstep(0.0, 0.035, UV.y) * (1.0 - smoothstep(0.97, 1.0, UV.y));
	}
	if (halo) {
		mask = pow(abs(dot(normalize(NORMAL), normalize(VIEW))), 3.0) * 0.22;
	}
	ALBEDO = tint.rgb * (spiral ? 2.0 : 3.0);
	ALPHA = mask * fade * tint.a;
}
