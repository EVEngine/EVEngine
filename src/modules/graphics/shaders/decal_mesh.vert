#version 450

layout(location = 0) in vec3 inPos;
layout(location = 2) in vec2 inUV;
layout(location = 3) in uvec4 inJoints;
layout(location = 4) in vec4 inWeights;

layout(set = 0, binding = 5, std140) uniform Camera {
    mat4 viewProj;
    mat4 invViewProj;
    vec4 nearFarTexel;
} cam;
layout(set = 0, binding = 7, std430) readonly buffer Palette { mat4 bones[]; } pose;

layout(push_constant) uniform DecalPush {
    mat4 model;
    vec4 uvRect;
    vec4 fadeParams;
    vec4 extraParams;
    vec4 surfaceParams;
} decal;

layout(location = 0) flat out vec4 vUV;
layout(location = 1) flat out vec4 vFade;
layout(location = 2) flat out vec4 vExtra;
layout(location = 3) out vec2 vPatchUv;
layout(location = 4) out vec3 vPatchWorld;

void main() {
    vec4 local = vec4(inPos, 1.0);
    if (decal.surfaceParams.y >= 1.0) {
        vec4 posed = vec4(0.0);
        float total = 0.0;
        for (int i = 0; i < 4; ++i) {
            if (inWeights[i] <= 0.0 || inJoints[i] >= uint(decal.surfaceParams.y)) continue;
            posed += inWeights[i] * (pose.bones[inJoints[i]] * local);
            total += inWeights[i];
        }
        if (total > 1e-8) local = posed / total;
    }
    vec4 world = decal.model * local;
    gl_Position = cam.viewProj * world;
    vPatchWorld = world.xyz;
    vPatchUv = inUV;
    vUV = decal.uvRect;
    vFade = decal.fadeParams;
    vExtra = decal.extraParams;
}
