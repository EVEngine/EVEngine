#version 450
#extension GL_GOOGLE_include_directive : require
layout(location=0) in vec3 worldRay;
layout(location=0) out vec4 color;
layout(location=1) flat in vec3 fogAmbient;
layout(location=2) flat in vec3 fogSun;
layout(push_constant) uniform SkyFrame { float data[32]; } frame;
#include "sky_atmosphere_common.glsl"
#include "sky_height_fog.glsl"
#include "sky_view_radiance.glsl"
#ifdef SKY_CELESTIAL
#include "sky_celestial.glsl"
#endif
void main() {
    vec3 direction = normalize(worldRay);
#ifdef SKY_CELESTIAL
    vec3 radiance = skyViewRadiance(direction);
    vec3 light = vec3(frame.data[20],frame.data[21],frame.data[22]);
    radiance += celestialRadiance(direction, light);
    color = vec4(applyHeightFog(radiance,direction),1);
#else
    color = vec4(applyHeightFog(skyViewRadiance(direction),direction),1);
#endif
}
