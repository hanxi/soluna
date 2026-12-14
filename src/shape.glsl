@vs vs
layout(binding=0) uniform vs_params {
	vec4 framesize;
	float expand;
};

layout(binding=1) uniform item_params {
	vec4 origin_sr;
	vec4 xform;
	vec4 color;
};

in vec2 position;
in vec2 normal;
in float coverage;

out vec4 v_color;

void main() {
	vec2 p = vec2(position.x * xform.x + position.y * xform.y,
	              position.x * xform.z + position.y * xform.w) + origin_sr.xy;
	vec2 n = normal;
	if (dot(n, n) > 0.0) {
		n = normalize(vec2(n.x * xform.x + n.y * xform.y,
		                   n.x * xform.z + n.y * xform.w));
	}
	// expand is one physical pixel in the pixel space of position/origin_sr
	p += n * expand * (1.0 - coverage);
	gl_Position = vec4(p * framesize.xy + framesize.zw, 0, 1);
	v_color = vec4(color.rgb, color.a * coverage);
}
@end

@fs fs
in vec4 v_color;
out vec4 frag_color;

void main() {
	frag_color = v_color;
}
@end

@program shape vs fs
