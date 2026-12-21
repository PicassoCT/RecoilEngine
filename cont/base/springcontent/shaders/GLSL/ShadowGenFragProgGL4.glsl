#version 430 core

#if (GL_ARB_conservative_depth == 1)
	layout(depth_unchanged) out float gl_FragDepth;
#endif

uniform vec4 alphaCtrl = vec4(0.5, 1.0, 0.0, 0.0); // < 0.5
layout(binding = 0) uniform sampler2D tex2;

in Data {
	vec4 uvCoord;
};

bool AlphaDiscard(float a) {
	float alphaTestGT = float(a > alphaCtrl.x) * alphaCtrl.y;
	float alphaTestLT = float(a < alphaCtrl.x) * alphaCtrl.z;

	return ((alphaTestGT + alphaTestLT + alphaCtrl.w) == 0.0);
}

flat in float pieceFade;

void main() {
	// Opaque depth coverage. Only transitional instances run the dither.
	if (pieceFade > 0.0) {
		float noise = fract(52.9829189 * fract(dot(floor(gl_FragCoord.xy), vec2(0.06711056, 0.00583715))));
		if (noise < pieceFade)
			discard;
	}

	if (AlphaDiscard(texture(tex2, uvCoord.xy).a))
		discard;
}
