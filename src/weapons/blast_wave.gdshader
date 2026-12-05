shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled;

uniform vec4 tint : source_color = vec4(1.0, 0.5, 0.1, 1.0);
uniform float progress = 0.0;

void fragment() {
	float radius = length(UV * 2.0 - 1.0);
	float ring = exp(-pow((radius - 0.73) * 24.0, 2.0));
	ALBEDO = tint.rgb * 2.0;
	ALPHA = ring * pow(1.0 - progress, 2.0) * 0.75;
}
