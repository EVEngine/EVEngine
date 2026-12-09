#version 450
// Font atlas UVs differ per glyph. Screen coordinates keep the gradient and
// moving highlight continuous across the entire string, including its glow.
layout(location = 0) in vec4 fragColor;
layout(location = 1) in vec2 fragUV;
layout(binding = 0) uniform sampler2D glyphAtlas;
layout(location = 0) out vec4 outColor;
// declareFloat order in main.nut: time, textLeft, textWidth.
layout(push_constant) uniform Params { float p[32]; } u;

float hash(float value) {
    return fract(sin(value * 127.1) * 43758.5453);
}

void main() {
    float coverage = texture(glyphAtlas, fragUV).a;
    float time = u.p[0];
    float x = (gl_FragCoord.x - u.p[1]) / max(u.p[2], 1.0);
    vec3 cyan = vec3(0.025, 0.86, 1.0);
    vec3 pink = vec3(1.0, 0.065, 0.57);
    vec3 color = mix(cyan, pink, smoothstep(0.0, 1.0, x));

    // A slightly slanted light band crosses the whole word once every 4 seconds.
    float center = fract(time * 0.25) * 1.6 - 0.3;
    float distanceToBand = x + (gl_FragCoord.y - 280.0) * 0.0008 - center;
    float sweep = exp(-pow(distanceToBand / 0.075, 2.0));
    color = mix(color, vec3(0.94, 0.99, 1.0), sweep * 0.88);

    // Small electrical fluctuations: dimming only, never a full-screen flash.
    float tick = floor(time * 24.0);
    float row = floor(gl_FragCoord.y / 5.0);
    float flicker = 0.95 + 0.035 * sin(time * 47.0) + 0.015 * hash(tick);
    float interruption = step(0.98, hash(tick + row * 19.0));
    float current = 1.0 - 0.14 * interruption;
    float scanline = 0.985 + 0.015 * sin(gl_FragCoord.y * 2.1 + time * 11.0);
    outColor = vec4(color * flicker * current * scanline,
        coverage * fragColor.a);
}
