#version 450
#extension GL_GOOGLE_include_directive : require
#include "temporal_surface_vertex.glsl"

layout(location = 0) in vec3 inPos;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec2 inUV;
layout(location = 3) in uvec4 inJoints;
layout(location = 4) in vec4 inWeights;

layout(std140, set = 0, binding = 0) uniform SkinPass {
    mat4 mvp;
    mat4 model;
    vec4 clip;
    vec4 skinInfo;
} skinPass;

layout(location = 0) out vec3 vWorldNormal;
layout(location = 1) out float vNdcZ;
layout(location = 2) out vec2 vUV;

layout(std430, set = 0, binding = 2) readonly buffer SkinPalette { mat4 bones[]; } skinPalette;

void main() {
    vec4 weights = inWeights;
    if (skinPass.skinInfo.y < 3.5) weights.zw = vec2(0.0);
    if (skinPass.skinInfo.y < 1.5) weights.y = 0.0;
    float weightSum = dot(weights, vec4(1.0));
    if (weightSum > 1e-8) weights /= weightSum;
    // Avoid palette reads and blends for inactive influences.
    mat4 skin = weights.x * skinPalette.bones[inJoints.x];
    if (weights.y != 0.0) skin += weights.y * skinPalette.bones[inJoints.y];
    if (weights.z != 0.0) skin += weights.z * skinPalette.bones[inJoints.z];
    if (weights.w != 0.0) skin += weights.w * skinPalette.bones[inJoints.w];
    vec4 hp = skinPass.mvp * skin * vec4(inPos, 1.0);
    gl_Position = hp;
    uint temporalIndex=uint(skinPass.skinInfo.z);
    vec4 previousPosition=temporalPreviousPosition(temporalIndex,vec4(inPos,1),inJoints,weights,uint(skinPass.skinInfo.x));
    writeTemporalSurface(temporalIndex,skin*vec4(inPos,1),previousPosition);
    mat3 skinNormal = mat3(skin);
    mat3 modelNormal = transpose(inverse(mat3(skinPass.model)));
    vWorldNormal = normalize(modelNormal * skinNormal * inNormal);
    vNdcZ = hp.z / max(hp.w, 1e-6);
    vUV = inUV;
}
