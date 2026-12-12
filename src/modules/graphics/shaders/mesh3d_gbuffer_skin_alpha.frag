#version 450
#extension GL_GOOGLE_include_directive : require
#include "temporal_surface_fragment.glsl"

layout(location = 0) in vec3 vWorldNormal;
layout(location = 1) in float vNdcZ;
layout(location = 2) in vec2 vUV;

layout(std140, set = 0, binding = 0) uniform SkinPass {
    mat4 mvp;
    mat4 model;
    vec4 clip;
    vec4 skinInfo;
} skinPass;
layout(set = 0, binding = 1) uniform sampler2D MainTex;

layout(location = 0) out vec4 outNormal;
layout(location = 1) out vec4 outDepth;
layout(location = 2) out vec4 outAlbedo;
layout(location = 3) out vec4 outPbrParams;
layout(location = 4) out vec4 outEmissive;

void main() {
    vec4 sampled = texture(MainTex, vUV);
    if (sampled.a < 0.05) discard;
    vec3 n = normalize(vWorldNormal);
    // Post-divide depth must not undergo perspective interpolation again.
    float z = clamp(gl_FragCoord.z, 0.0, 1.0);
    float nearZ = max(skinPass.clip.x, 1e-4);
    float farZ = max(skinPass.clip.y, nearZ + 1e-4);
    float zEye = (nearZ * farZ) / max(farZ - z * (farZ - nearZ), 1e-6);
    float linear01 = clamp((zEye - nearZ) / (farZ - nearZ), 0.0, 1.0);
    vec3 motion = temporalSurfaceVelocity();
    uint packedTint = floatBitsToUint(skinPass.clip.z);
    float roughness = float((packedTint >> 18) & 127u) / 127.0;
    float metallic = float((packedTint >> 25) & 127u) / 127.0;
    uint pbrLegacy = (uint(roughness * 7.0 + 0.5) & 7u) | ((uint(metallic * 7.0 + 0.5) & 7u) << 3);
    outNormal = vec4(n * 0.5 + 0.5, float(pbrLegacy) / 255.0);
    outDepth = vec4(linear01, motion);
    vec3 tint = vec3(float(packedTint & 63u), float((packedTint >> 6) & 63u),
                     float((packedTint >> 12) & 63u)) / 63.0;
    outAlbedo = vec4(sampled.rgb * tint, linear01);
    outPbrParams = vec4(metallic, roughness, 1.0, 1.0);
    outEmissive = vec4(0.0, 0.0, 0.0, skinPass.skinInfo.w);
}
