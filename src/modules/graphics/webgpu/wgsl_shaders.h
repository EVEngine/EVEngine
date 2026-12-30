#pragma once
// WGSL shader sources for the WebGPU graphics backend.
// WebGPU has no push constants or combined image samplers, so every pipeline
// binds uniform buffers / textures / samplers explicitly through bind groups.
// The memory layouts match the Vulkan GLSL sources (std140) exactly so the
// existing C++ UBO structs (Mesh3DUBO, ShadowUBO, Lighting2DUBO) are reused.

namespace eve::graphics::webgpu {

// ---- 2D solid (color) -----------------------------------------------------
inline const char *kColorVertWgsl = R"wgsl(
/** @brief VSIn public API. */
struct VSIn {
    @location(0) pos: vec2f,
    @location(1) color: vec4f,
};
/** @brief VSOut public API. */
struct VSOut {
    @builtin(position) pos: vec4f,
    @location(0) color: vec4f,
};
@vertex
/** @brief Vs main. */
fn vs_main(in: VSIn) -> VSOut {
    var out: VSOut;
    out.pos = vec4f(in.pos, 0.0, 1.0);
    out.color = in.color;
    return out;
}
)wgsl";

inline const char *kColorFragWgsl = R"wgsl(
/** @brief FSIn public API. */
struct FSIn {
    @location(0) color: vec4f,
};
@fragment
/** @brief Fs main. */
fn fs_main(in: FSIn) -> @location(0) vec4f {
    return in.color;
}
)wgsl";

// ---- 2D textured ----------------------------------------------------------
inline const char *kTexturedVertWgsl = R"wgsl(
/** @brief VSIn public API. */
struct VSIn {
    @location(0) pos: vec2f,
    @location(1) color: vec4f,
    @location(2) uv: vec2f,
};
/** @brief VSOut public API. */
struct VSOut {
    @builtin(position) pos: vec4f,
    @location(0) color: vec4f,
    @location(1) uv: vec2f,
};
@vertex
/** @brief Vs main. */
fn vs_main(in: VSIn) -> VSOut {
    var out: VSOut;
    out.pos = vec4f(in.pos, 0.0, 1.0);
    out.color = in.color;
    out.uv = in.uv;
    return out;
}
)wgsl";

inline const char *kTexturedFragWgsl = R"wgsl(
/** @brief FSIn public API. */
struct FSIn {
    @location(0) color: vec4f,
    @location(1) uv: vec2f,
};
@group(0) @binding(0) var mainTex: texture_2d<f32>;
@group(0) @binding(2) var mainSamp: sampler;
@fragment
/** @brief Fs main. */
fn fs_main(in: FSIn) -> @location(0) vec4f {
    /** @brief Texture sample. */
    return textureSample(mainTex, mainSamp, in.uv) * in.color;
}
)wgsl";

// ---- 2D custom / post (Externals UBO: float data[32] == Shader push block) -
inline const char *kCustom2DFragWgsl = R"wgsl(
/** @brief FSIn public API. */
struct FSIn {
    @location(0) color: vec4f,
    @location(1) uv: vec2f,
};
/** @brief Externals public API. */
struct Externals {
    data: array<f32, 32>,
};
@group(0) @binding(0) var mainTex: texture_2d<f32>;
@group(0) @binding(2) var mainSamp: sampler;
@group(0) @binding(4) var<uniform> u: Externals;
@fragment
/** @brief Fs main. */
fn fs_main(in: FSIn) -> @location(0) vec4f {
    /** @brief Texture sample. */
    return textureSample(mainTex, mainSamp, in.uv) * in.color;
}
)wgsl";

// ---- 2D lit ---------------------------------------------------------------
inline const char *kLit2DVertWgsl = R"wgsl(
/** @brief VSIn public API. */
struct VSIn {
    @location(0) pos: vec2f,
    @location(1) color: vec4f,
    @location(2) uv: vec2f,
};
/** @brief VSOut public API. */
struct VSOut {
    @builtin(position) pos: vec4f,
    @location(0) color: vec4f,
    @location(1) uv: vec2f,
    @location(2) ndc: vec2f,
};
@vertex
/** @brief Vs main. */
fn vs_main(in: VSIn) -> VSOut {
    var out: VSOut;
    out.pos = vec4f(in.pos, 0.0, 1.0);
    out.color = in.color;
    out.uv = in.uv;
    out.ndc = in.pos;
    return out;
}
)wgsl";

inline const char *kLit2DFragWgsl = R"wgsl(
/** @brief FSIn public API. */
struct FSIn {
    @location(0) color: vec4f,
    @location(1) uv: vec2f,
    @location(2) ndc: vec2f,
};
/** @brief Light2D public API. */
struct Light2D {
    posRadius: vec4f,
    color: vec4f,
    spot: vec4f, // xy = beam dir; z/w = cos(outer/inner); z <= -1.5 => no cone
};
/** @brief Lighting2D public API. */
struct Lighting2D {
    ambient: vec4f,   // rgb ambient
    lightInfo: vec4f, // x = count, y = viewW, z = viewH
    lights: array<Light2D, 8>,
};
@group(0) @binding(0) var albedoTex: texture_2d<f32>;
@group(0) @binding(1) var normalTex: texture_2d<f32>;
@group(0) @binding(2) var mainSamp: sampler;
@group(0) @binding(4) var<uniform> u: Lighting2D;

/** @brief Applies normal map 2 d. */
fn applyNormalMap2D(mapSample: vec3f, logical: vec2f, uv: vec2f) -> vec3f {
    var mapN = mapSample * 2.0 - vec3f(1.0);
    mapN.z = max(mapN.z, 0.05);
    let N = vec3f(0.0, 0.0, 1.0);
    let dp1 = vec3f(dpdx(logical), 0.0);
    let dp2 = vec3f(dpdy(logical), 0.0);
    let duv1 = dpdx(uv);
    let duv2 = dpdy(uv);
    let det = duv1.x * duv2.y - duv2.x * duv1.y;
    // Scale-aware singularity: |det| / (|duv1||duv2|) ≈ |sin θ| of the UV basis.
    // Absolute 1e-6 rejects ordinary atlas regions (e.g. 32px in a 1024 atlas).
    let uvScale = length(duv1) * length(duv2);
    if (uvScale < 1e-20 || abs(det) < uvScale * 1e-3) {
        /** @brief Normalize. */
        return normalize(vec3f(mapN.xy, mapN.z));
    }
    let invDet = 1.0 / det;
    var T = (dp1 * duv2.y - dp2 * duv1.y) * invDet;
    var B = (dp2 * duv1.x - dp1 * duv2.x) * invDet;
    T = T - N * dot(N, T);
    let tLen = length(T);
    let bLen = length(B);
    if (tLen < 1e-4 || bLen < 1e-4) {
        /** @brief Normalize. */
        return normalize(vec3f(mapN.xy, mapN.z));
    }
    T = T / tLen;
    B = normalize(B - N * dot(N, B) - T * dot(T, B));
    if (abs(dot(T, B)) > 0.35) {
        /** @brief Normalize. */
        return normalize(vec3f(mapN.xy, mapN.z));
    }
    /** @brief Normalize. */
    return normalize(mat3x3f(T, B, N) * mapN);
}

@fragment
/** @brief Fs main. */
fn fs_main(in: FSIn) -> @location(0) vec4f {
    let base = textureSample(albedoTex, mainSamp, in.uv) * in.color;
    // WebGPU upload flips clip-space Y; undo it for the engine's Y-down logical coordinates.
    let logicalNdc = vec2f(in.ndc.x, -in.ndc.y);
    let logical = (logicalNdc * 0.5 + 0.5) * u.lightInfo.yz;
    let normalSample = textureSample(normalTex, mainSamp, in.uv).xyz;
    let normal = applyNormalMap2D(normalSample, logical, in.uv);
    var lit = u.ambient.rgb;
    let count = i32(u.lightInfo.x + 0.5);
    for (var i = 0; i < 8; i = i + 1) {
        if (i >= count) { break; }
        let l = u.lights[i];
        var contribution = 0.0;
        if (l.posRadius.w <= 0.0) {
            // Zero-range spots must not fall through as directional (position ≠ beam dir).
            if (l.spot.z > -1.5) {
                contribution = 0.0;
            } else {
                let lightDirection = normalize(vec3f(l.posRadius.xy, 0.35));
                contribution = max(dot(normal, lightDirection), 0.0);
            }
        } else {
            let toLight = l.posRadius.xy - logical;
            let distance = length(toLight);
            var attenuation = clamp(1.0 - distance / max(l.posRadius.w, 1.0), 0.0, 1.0);
            attenuation *= attenuation;
            if (l.spot.z > -1.5) {
                let fromLight = logical - l.posRadius.xy;
                let fl = length(fromLight);
                var spotAttenuation = 1.0;
                if (fl > 1e-4) {
                    let beamLen = length(l.spot.xy);
                    if (beamLen > 1e-6) {
                        let cosTheta = dot(fromLight / fl, l.spot.xy / beamLen);
                        spotAttenuation = smoothstep(l.spot.z, l.spot.w, cosTheta);
                    } else {
                        spotAttenuation = 0.0;
                    }
                }
                attenuation *= spotAttenuation;
            }
            let lightDirection = normalize(vec3f(toLight, l.posRadius.w * 0.35));
            contribution = max(dot(normal, lightDirection), 0.0) * attenuation;
        }
        lit += l.color.rgb * contribution;
    }
    /** @brief Vec 4 f. */
    return vec4f(base.rgb * lit, base.a);
}
)wgsl";

// ---- Mesh3D (full PBR, layout matches Mesh3DUBO / ShadowUBO) --------------
/** @brief Immutable shader source. @borrowed Static storage; valid for the process lifetime. */
inline const char *kMesh3DVertWgsl = R"wgsl(
@group(0) @binding(21) var<storage, read> skinBones: array<mat4x4f>;

/** @brief VSIn public API. */
struct VSIn {
    @location(0) pos: vec3f,
    @location(1) normal: vec3f,
    @location(2) uv: vec2f,
    @location(3) joints: vec4u,
    @location(4) weights: vec4f,
    @location(5) color: vec4f,
};
/** @brief Light3D public API. */
struct Light3D {
    posRadius: vec4f,
    color: vec4f,
    spot: vec4f,
};
/** @brief Frame public API. */
struct Frame {
    mvp: mat4x4f,
    model: mat4x4f,
    lightDir: vec4f,
    lightColor: vec4f,
    tint: vec4f,
    cameraPos: vec4f,
    ambient: vec4f,
    lights: array<Light3D, 8>,
    texBomb: vec4f,
    parallax: vec4f,
    surface: vec4f,
    view: mat4x4f,
    clipInfo: vec4f,
    cloud: vec4f,
    cloudWind: vec4f,
    virtualTexture: vec4f,
    virtualAtlas: vec4f,
    envProbeCenter: vec4f,
    envProbeExtent: vec4f,
    skinInfo: vec4f,
    reflectionProbeCenter: array<vec4f, 2>,
    reflectionProbeExtent: array<vec4f, 2>,
    diffuseProbeSh: array<vec4f, 9>,
    diffuseProbeInfo: vec4f,
    diffuseVolumePosition: array<vec4f, 8>,
    diffuseVolumeExtent: array<vec4f, 8>,
    diffuseVolumeSh: array<vec4f, 72>,
    diffuseVolumeInfo: vec4f,
    lodFade: vec4f,
};

/** @brief VSOut public API. */
struct VSOut {
    @builtin(position) pos: vec4f,
    @location(0) vNormal: vec3f,
    @location(1) vUV: vec2f,
    @location(2) vTint: vec4f,
    @location(3) vWorldPos: vec3f,
    @location(4) vCameraPos: vec3f,
    @location(5) vViewPos: vec3f,
};
@group(0) @binding(0) var<uniform> ubo: Frame;
// WGSL has no stdlib inverse(); implement 3x3 inverse for the normal matrix.
/** @brief Inverse 3 x 3. */
fn inverse3x3(m: mat3x3f) -> mat3x3f {
    let a = m[0].x; let b = m[1].x; let c = m[2].x;
    let d = m[0].y; let e = m[1].y; let f = m[2].y;
    let g = m[0].z; let h = m[1].z; let i = m[2].z;
    let det = a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g);
    /** @brief Mat 3 x 3 f. */
    return mat3x3f(
        /** @brief Vec 3 f. */
        vec3f((e * i - f * h) / det, (f * g - d * i) / det, (d * h - e * g) / det),
        /** @brief Vec 3 f. */
        vec3f((c * h - b * i) / det, (a * i - c * g) / det, (b * g - a * h) / det),
        /** @brief Vec 3 f. */
        vec3f((b * f - c * e) / det, (c * d - a * f) / det, (a * e - b * d) / det),
    );
}
@vertex
/** @brief Vs main. */
fn vs_main(in: VSIn, @builtin(instance_index) instance: u32) -> VSOut {
    var out: VSOut;
    var localPos = vec4f(in.pos, 1.0);
    var localNormal = in.normal;
    if (ubo.skinInfo.x > 0.5) {
        var weights = in.weights;
        if (ubo.skinInfo.y < 3.5) { weights.z = 0.0; weights.w = 0.0; }
        if (ubo.skinInfo.y < 1.5) { weights.y = 0.0; }
        let weightSum = dot(weights, vec4f(1.0));
        if (weightSum > 1e-8) { weights /= weightSum; }
        let skin = weights.x * skinBones[in.joints.x]
                 + weights.y * skinBones[in.joints.y]
                 + weights.z * skinBones[in.joints.z]
                 + weights.w * skinBones[in.joints.w];
        localPos = skin * localPos;
        localNormal = mat3x3f(skin[0].xyz, skin[1].xyz, skin[2].xyz) * localNormal;
    }
    var model = ubo.model;
    out.pos = ubo.mvp * localPos;
    if (ubo.skinInfo.z > 1.5) {
        let column = 13u * (u32(ubo.skinInfo.w) + instance);
        for (var k = 0u; k < 4u; k++) {
            model[k] = skinBones[(column+k)/4u][(column+k)%4u];
        }
        out.pos = ubo.mvp * (model * localPos);
    }
    // WebGPU NDC is Y-up; mirror the Vulkan-convention clip Y.
    out.pos.y = -out.pos.y;
    let world = model * localPos;
    out.vWorldPos = world.xyz;
    out.vViewPos = (ubo.view * world).xyz;
    let nrm = transpose(inverse3x3(mat3x3f(model[0].xyz, model[1].xyz, model[2].xyz))) * localNormal;
    out.vNormal = normalize(nrm);
    out.vUV = in.uv;
    out.vTint = ubo.tint * in.color;
    out.vCameraPos = ubo.cameraPos.xyz;
    return out;
}
)wgsl";

inline const char *kMesh3DFragWgsl = R"wgsl(
/** @brief Light3D public API. */
struct Light3D {
    posRadius: vec4f,
    color: vec4f,
    spot: vec4f,
};
/** @brief Frame public API. */
struct Frame {
    mvp: mat4x4f,
    model: mat4x4f,
    lightDir: vec4f,
    lightColor: vec4f,
    tint: vec4f,
    cameraPos: vec4f,
    ambient: vec4f,
    lights: array<Light3D, 8>,
    texBomb: vec4f,
    parallax: vec4f,
    surface: vec4f,
    view: mat4x4f,
    clipInfo: vec4f,
    cloud: vec4f,
    cloudWind: vec4f,
    virtualTexture: vec4f,
    virtualAtlas: vec4f,
    envProbeCenter: vec4f,
    envProbeExtent: vec4f,
    skinInfo: vec4f,
    reflectionProbeCenter: array<vec4f, 2>,
    reflectionProbeExtent: array<vec4f, 2>,
    diffuseProbeSh: array<vec4f, 9>,
    diffuseProbeInfo: vec4f,
    diffuseVolumePosition: array<vec4f, 8>,
    diffuseVolumeExtent: array<vec4f, 8>,
    diffuseVolumeSh: array<vec4f, 72>,
    diffuseVolumeInfo: vec4f,
    lodFade: vec4f,
};
/** @brief ShadowFrame public API. */
struct ShadowFrame {
    lightVP: array<mat4x4f, 3>,
    splits: vec4f,
    bias: vec4f,
    cascadeBias: vec4f,
    cascadeTexel: vec4f,
    cascadeUvScale: vec4f,
    localVP: array<mat4x4f, 4>,
    localSlot01: vec4f,
    localSlot23: vec4f,
    localBias: vec4f,
    localMeta: vec4f,
};
/** @brief FSIn public API. */
struct FSIn {
    @location(0) vNormal: vec3f,
    @location(1) vUV: vec2f,
    @location(2) vTint: vec4f,
    @location(3) vWorldPos: vec3f,
    @location(4) vCameraPos: vec3f,
    @location(5) vViewPos: vec3f,
    @builtin(position) fragCoord: vec4f,
};
@group(0) @binding(0) var<uniform> ubo: Frame;
@group(0) @binding(1) var albedoSampler: texture_2d<f32>;
@group(0) @binding(2) var normalSampler: texture_2d<f32>;
@group(0) @binding(3) var envSampler: texture_cube<f32>;
@group(0) @binding(4) var<uniform> shadow: ShadowFrame;
@group(0) @binding(5) var shadowMap: texture_depth_2d_array;
@group(0) @binding(6) var heightSampler: texture_2d<f32>;
@group(0) @binding(7) var mainSamp: sampler;
@group(0) @binding(8) var shadowSamp: sampler_comparison;
@group(0) @binding(10) var aoTex: texture_2d<f32>;
@group(0) @binding(11) var aoSamp: sampler;
@group(0) @binding(12) var decalAlbedoLayer: texture_2d<f32>;
@group(0) @binding(13) var decalNormalLayer: texture_2d<f32>;
@group(0) @binding(14) var decalParamsLayer: texture_2d<f32>;

/** @brief Pack UE-style VT feedback id: pageX (12) | pageY (12) | mip (8). */
fn packVirtualTextureFeedback(sourceUv: vec2f, mipLevel: f32) -> u32 {
    let pageCounts = max(ubo.virtualTexture.yz, vec2f(1.0));
    let virtualCoord = fract(sourceUv) * pageCounts;
    let page = clamp(vec2i(floor(virtualCoord)), vec2i(0), vec2i(pageCounts) - vec2i(1));
    let mip = u32(clamp(mipLevel, 0.0, 255.0));
    return u32(page.x) | (u32(page.y) << 12u) | (mip << 24u);
}

/** @brief Sample virtual texture. */
fn sampleVirtualTexture(atlas: texture_2d<f32>, sourceUv: vec2f,
                        uvDx: vec2f, uvDy: vec2f) -> vec4f {
    let uv = fract(sourceUv);
    let pageCounts = max(ubo.virtualTexture.yz, vec2f(1.0));
    let slots = max(ubo.virtualAtlas.xy, vec2f(1.0));
    let virtualCoord = uv * pageCounts;
    let pageLimit = vec2i(textureDimensions(heightSampler)) - vec2i(1);
    let page = clamp(vec2i(floor(virtualCoord)), vec2i(0), pageLimit);
    let entry = textureLoad(heightSampler, page, 0);
    var payloadUv = uv;
    var derivativePages = vec2f(1.0);
    if (entry.b > 0.5) {
        payloadUv = fract(virtualCoord);
        derivativePages = pageCounts;
    }
    let slot = floor(entry.rg * slots);
    let gutter = clamp(ubo.virtualTexture.w, 0.0, 0.499);
    let physicalUv = (slot + mix(vec2f(gutter), vec2f(1.0 - gutter), payloadUv)) / slots;
    let derivativeScale = derivativePages * (1.0 - 2.0 * gutter) / slots;
    /** @brief Texture sample grad. */
    return textureSampleGrad(atlas, mainSamp, physicalUv,
                             uvDx * derivativeScale, uvDy * derivativeScale);
}

const PI: f32 = 3.14159265359;

/** @brief Dist ggx. */
fn distGGX(n: vec3f, h: vec3f, rough: f32) -> f32 {
    let a = max(rough * rough, 0.002);
    let a2 = a * a;
    let ndh = max(dot(n, h), 0.0);
    let denom = (ndh * ndh * (a2 - 1.0) + 1.0);
    return a2 / max(PI * denom * denom, 1e-4);
}
/** @brief Geom schlick. */
fn geomSchlick(ndv: f32, rough: f32) -> f32 {
    let r = rough + 1.0;
    let k = (r * r) / 8.0;
    return ndv / max(ndv * (1.0 - k) + k, 1e-4);
}
/** @brief Geom smith. */
fn geomSmith(n: vec3f, v: vec3f, l: vec3f, rough: f32) -> f32 {
    /** @brief Geom schlick. */
    return geomSchlick(max(dot(n, v), 0.0), rough) * geomSchlick(max(dot(n, l), 0.0), rough);
}
/** @brief Fresnel schlick. */
fn fresnelSchlick(cosT: f32, f0: vec3f) -> vec3f {
    return f0 + (1.0 - f0) * pow(clamp(1.0 - cosT, 0.0, 1.0), 5.0);
}
/** @brief Tex bomb hash 22. */
fn texBombHash22(p: vec2f) -> vec2f {
    var p3 = fract(vec3f(p.x, p.y, p.x) * vec3f(0.1031, 0.1030, 0.0973));
    p3 += dot(p3, p3.yzx + 33.33);
    /** @brief Fract. */
    return fract((p3.xx + p3.yz) * p3.zy);
}
/** @brief Tex bomb rotate. */
fn texBombRotate(v: vec2f, angle: f32) -> vec2f {
    let s = sin(angle);
    let c = cos(angle);
    /** @brief Vec 2 f. */
    return vec2f(c * v.x - s * v.y, s * v.x + c * v.y);
}
/** @brief Texture cell bomb. */
fn textureCellBomb(tex: texture_2d<f32>, uv: vec2f, cellScale: f32, strength: f32,
                   rotAmount: f32, dx: vec2f, dy: vec2f) -> vec4f {
    if (strength < 1e-4) { return textureSample(tex, mainSamp, uv); }
    let scale = max(cellScale, 1e-3);
    let p = uv * scale;
    let cell = floor(p);
    let f = fract(p);
    let w = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
    var accumulated = vec4f(0.0);
    for (var j = 0; j <= 1; j = j + 1) {
        for (var i = 0; i <= 1; i = i + 1) {
            let ij = vec2f(f32(i), f32(j));
            let cellIJ = cell + ij;
            let random = texBombHash22(cellIJ);
            let randomB = texBombHash22(cellIJ + vec2f(19.0, 47.0));
            let offset = (random * 2.0 - 1.0) * (strength / scale);
            let angle = (randomB.x * 2.0 - 1.0) * PI * clamp(rotAmount, 0.0, 1.0) * strength;
            let center = (cellIJ + vec2f(0.5)) / scale;
            let sampleUV = center + texBombRotate(uv - center, angle) + offset;
            let weight = mix(1.0 - w.x, w.x, f32(i)) * mix(1.0 - w.y, w.y, f32(j));
            accumulated += textureSampleGrad(tex, mainSamp, sampleUV, dx, dy) * weight;
        }
    }
    return accumulated;
}
/** @brief Surface tbn. */
fn surfaceTBN(nInput: vec3f, dp1: vec3f, dp2: vec3f, duv1: vec2f,
              duv2: vec2f) -> mat3x3f {
    let n = normalize(nInput);
    let det = duv1.x * duv2.y - duv2.x * duv1.y;
    if (abs(det) < 1e-8) { return mat3x3f(vec3f(0.0), vec3f(0.0), n); }
    let tangent = normalize(cross(dp2, n) * duv1.x + cross(n, dp1) * duv2.x);
    let bitangent = normalize(cross(dp2, n) * duv1.y + cross(n, dp1) * duv2.y);
    if (length(tangent) < 1e-4 || length(bitangent) < 1e-4) {
        /** @brief Mat 3 x 3 f. */
        return mat3x3f(vec3f(0.0), vec3f(0.0), n);
    }
    /** @brief Mat 3 x 3 f. */
    return mat3x3f(tangent, bitangent, n);
}
/** @brief Applies normal map. */
fn applyNormalMap(nInput: vec3f, mapSample: vec3f, dp1: vec3f, dp2: vec3f,
                  duv1: vec2f, duv2: vec2f) -> vec3f {
    let mapN = mapSample * 2.0 - 1.0;
    if (length(mapN.xy) < 0.04 && mapN.z > 0.85) { return normalize(nInput); }
    let n = normalize(nInput);
    let det = duv1.x * duv2.y - duv2.x * duv1.y;
    if (abs(det) < 1e-6) { return n; }
    let invDet = 1.0 / det;
    var tangent = (dp1 * duv2.y - dp2 * duv1.y) * invDet;
    var bitangent = (dp2 * duv1.x - dp1 * duv2.x) * invDet;
    tangent -= n * dot(n, tangent);
    let tangentLength = length(tangent);
    let bitangentLength = length(bitangent);
    if (tangentLength < 1e-4 || bitangentLength < 1e-4) { return n; }
    tangent /= tangentLength;
    bitangent = normalize(bitangent - n * dot(n, bitangent) - tangent * dot(tangent, bitangent));
    if (abs(dot(tangent, bitangent)) > 0.35) { return n; }
    /** @brief Normalize. */
    return normalize(mat3x3f(tangent, bitangent, n) * mapN);
}
/** @brief Parallax mapped uv. */
fn parallaxMappedUV(uv: vec2f, n: vec3f, v: vec3f, scale: f32,
                    minLayers: f32, maxLayers: f32, worldDx: vec3f, worldDy: vec3f,
                    uvDx: vec2f, uvDy: vec2f) -> vec2f {
    if (scale < 1e-5) { return uv; }
    let tbn = surfaceTBN(n, worldDx, worldDy, uvDx, uvDy);
    if (length(tbn[0]) < 1e-4) { return uv; }
    let viewTS = normalize(transpose(tbn) * v);
    let layers = clamp(mix(max(maxLayers, 1.0), max(minLayers, 1.0),
                           /** @brief Clamp. */
                           clamp(abs(viewTS.z), 0.0, 1.0)), 1.0, 64.0);
    let layerDepth = 1.0 / layers;
    let deltaUV = ((viewTS.xy / max(abs(viewTS.z), 0.08)) * scale) / layers;
    var currentUV = uv;
    var currentDepth = 0.0;
    var mapDepth = 1.0 - textureSampleGrad(heightSampler, mainSamp, currentUV, uvDx, uvDy).r;
    for (var i = 0; i < 64; i = i + 1) {
        if (currentDepth >= mapDepth || f32(i) >= layers) { break; }
        currentUV -= deltaUV;
        mapDepth = 1.0 - textureSampleGrad(heightSampler, mainSamp, currentUV, uvDx, uvDy).r;
        currentDepth += layerDepth;
    }
    let previousUV = currentUV + deltaUV;
    let after = mapDepth - currentDepth;
    let before = (1.0 - textureSampleGrad(heightSampler, mainSamp, previousUV, uvDx, uvDy).r) -
                 (currentDepth - layerDepth);
    let denominator = after - before;
    var weight = 0.5;
    if (abs(denominator) >= 1e-5) { weight = clamp(after / denominator, 0.0, 1.0); }
    /** @brief Mix. */
    return mix(currentUV, previousUV, weight);
}
/** @brief Shade light. */
fn shadeLight(n: vec3f, v: vec3f, albedo: vec3f, metallic: f32, rough: f32, l: vec3f, rad: vec3f) -> vec3f {
    let ndl = max(dot(n, l), 0.0);
    let diffuse = mix(ndl, ndl * 0.5 + 0.5, 0.25);
    let h = normalize(v + l);
    let f0 = mix(vec3f(0.04), albedo, metallic);
    let ndf = distGGX(n, h, rough);
    let g = geomSmith(n, v, l, rough);
    let f = fresnelSchlick(max(dot(h, v), 0.0), f0);
    let spec = (ndf * g * f) / max(4.0 * max(dot(n, v), 0.0) * max(ndl, 0.001), 1e-3);
    let kd = (vec3f(1.0) - f) * (1.0 - metallic);
    return (kd * albedo * diffuse + spec * ndl) * rad;
}
/** @brief Cloud hash. */
fn cloudHash(p: vec2f) -> f32 {
    let ip = vec2i(floor(p % 64.0));
    var h = (u32(ip.x) * 374761393u) ^ (u32(ip.y) * 668265263u);
    h = (h ^ (h >> 13)) * 1274126177u;
    h = h ^ (h >> 16);
    /** @brief F 32. */
    return f32(h & 0x00FFFFFFu) / f32(0x00FFFFFFu);
}
/** @brief Cloud noise. */
fn cloudNoise(p: vec2f) -> f32 {
    let i = floor(p);
    var f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    let a = cloudHash(i);
    let b = cloudHash(i + vec2f(1.0, 0.0));
    let c = cloudHash(i + vec2f(0.0, 1.0));
    let d = cloudHash(i + vec2f(1.0, 1.0));
    /** @brief Mix. */
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}
/** @brief Cloud fbm. */
fn cloudFbm(p: vec2f) -> f32 {
    var sum = 0.0;
    var amp = 0.5;
    var freq = 1.0;
    for (var i = 0; i < 4; i = i + 1) {
        sum += amp * cloudNoise(p * freq);
        amp *= 0.5;
        freq *= 2.0;
    }
    return sum * 2.0;
}
/** @brief Cloud shadow factor. */
fn cloudShadowFactor(worldPos: vec3f) -> f32 {
    if (ubo.cloud.x < 1e-4) { return 1.0; }
    let cell = 1.0 / max(ubo.cloud.y, 1e-4);
    let drift = (ubo.cloudWind.xy * cell) * ubo.cloud.z;
    let p = worldPos.xz * cell - drift;
    let f = cloudFbm(p);
    let c = smoothstep(ubo.cloudWind.z - 0.1, ubo.cloudWind.z + 0.1, f);
    let d = cloudNoise(p * 3.0 + vec2f(11.7, 5.3));
    let covered = mix(c, c * d, ubo.cloudWind.w);
    return 1.0 - clamp(covered, 0.0, 1.0) * clamp(ubo.cloud.x, 0.0, 1.0);
}
/** @brief Sample shadow cascade. */
fn sampleShadowCascade(worldPos: vec3f, cascade: i32, bias: f32) -> f32 {
    let lightClip = shadow.lightVP[cascade] * vec4f(worldPos, 1.0);
    let ndc = lightClip.xyz / max(lightClip.w, 1e-6);
    // Texture UV has a top-left origin, compensating the raster vertex Y flip.
    // Sampling therefore uses the shared Vulkan-convention light coordinates.
    let uv = ndc.xy * 0.5 + 0.5;
    let depth = ndc.z;
    if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0 || depth < 0.0 || depth > 1.0) {
        return 1.0;
    }
    var uvScale = shadow.cascadeUvScale.z;
    if (cascade == 0) { uvScale = shadow.cascadeUvScale.x; }
    else if (cascade == 1) { uvScale = shadow.cascadeUvScale.y; }
    uvScale = max(uvScale, 1e-4);
    let mapSize = max(shadow.cascadeUvScale.w, 1.0) * uvScale;
    let texel = vec2f(1.0 / mapSize);
    var sum: f32 = 0.0;
    let zref = depth - bias;
    for (var i = 0; i < 9; i = i + 1) {
        var s: vec2f;
        if (i == 0) { s = uv + vec2f(-0.5, -0.5) * texel; }
        else if (i == 1) { s = uv + vec2f(0.0, -0.6) * texel; }
        else if (i == 2) { s = uv + vec2f(0.5, -0.5) * texel; }
        else if (i == 3) { s = uv + vec2f(-0.6, 0.0) * texel; }
        else if (i == 4) { s = uv; }
        else if (i == 5) { s = uv + vec2f(0.6, 0.0) * texel; }
        else if (i == 6) { s = uv + vec2f(-0.5, 0.5) * texel; }
        else if (i == 7) { s = uv + vec2f(0.0, 0.6) * texel; }
        else { s = uv + vec2f(0.5, 0.5) * texel; }
        if (s.x >= 0.0 && s.x <= 1.0 && s.y >= 0.0 && s.y <= 1.0) {
            sum += textureSampleCompareLevel(shadowMap, shadowSamp, s * uvScale, cascade, zref);
        }
    }
    return sum / 9.0;
}
/** @brief Cascade ndc bias. */
fn cascadeNdcBias(cascade: i32) -> f32 {
    var bias: f32;
    if (cascade == 0) { bias = shadow.cascadeBias.x; }
    else if (cascade == 1) { bias = shadow.cascadeBias.y; }
    else { bias = shadow.cascadeBias.z; }
    /** @brief Select. */
    return select(bias, shadow.bias.x, bias < 1e-8);
}
/** @brief Slope scaled bias. */
fn slopeScaledBias(cascade: i32, ndl: f32) -> f32 {
    /** @brief Cascade ndc bias. */
    return cascadeNdcBias(cascade) * mix(0.75, 1.0, clamp(ndl, 0.0, 1.0));
}
/** @brief Sample shadow pcf. */
fn sampleShadowPCF(worldPos: vec3f, n: vec3f, viewDepth: f32, ndl: f32) -> f32 {
    if (shadow.bias.y < 0.5 || shadow.bias.z < 0.5 || shadow.splits.w < 1e-4) {
        return 1.0;
    }
    var cascade: i32 = 2;
    if (viewDepth < shadow.splits.x) { cascade = 0; }
    else if (viewDepth < shadow.splits.y) { cascade = 1; }
    var tw: f32;
    if (cascade == 0) { tw = shadow.cascadeTexel.x; }
    else if (cascade == 1) { tw = shadow.cascadeTexel.y; }
    else { tw = shadow.cascadeTexel.z; }
    let p = worldPos + n * ((2.0 * max(tw, 1e-6)) / max(ndl, 0.2));
    var vis = sampleShadowCascade(p, cascade, slopeScaledBias(cascade, ndl));

    var hi: f32;
    var lo: f32;
    if (cascade == 0) {
        hi = shadow.splits.x;
        lo = 0.0;
    } else if (cascade == 1) {
        hi = shadow.splits.y;
        lo = shadow.splits.x;
    } else {
        hi = shadow.splits.z;
        lo = shadow.splits.y;
    }
    let band = max(0.5, (hi - lo) * 0.1);
    let toPrev = 1.0 - clamp((viewDepth - lo) / band, 0.0, 1.0);
    let toNext = 1.0 - clamp((hi - viewDepth) / band, 0.0, 1.0);
    if (toPrev > 0.0 && cascade > 0) {
        let previous = sampleShadowCascade(p, cascade - 1, slopeScaledBias(cascade - 1, ndl));
        vis = mix(vis, previous, toPrev);
    }
    if (toNext > 0.0 && cascade < 2) {
        let next = sampleShadowCascade(p, cascade + 1, slopeScaledBias(cascade + 1, ndl));
        vis = mix(vis, next, toNext);
    }
    vis = mix(1.0, vis, clamp(shadow.splits.w, 0.0, 1.0));
    /** @brief Mix. */
    return mix(0.04, 1.0, vis);
}
fn shadeMesh(in: FSIn) -> vec4f {
    // Evaluate derivatives before any per-fragment branch; WGSL requires uniform control flow.
    let uvDx = dpdx(in.vUV);
    let uvDy = dpdy(in.vUV);
    let worldDx = dpdx(in.vWorldPos);
    let worldDy = dpdy(in.vWorldPos);
    if (ubo.lodFade.z > 0.5) {
        let lodHash = fract(dot(floor(in.fragCoord.xy), vec2f(0.06711056, 0.00583715)));
        let rejected = select((lodHash < 1.0 - ubo.lodFade.x),
                              (lodHash >= ubo.lodFade.x), ubo.lodFade.y < 0.5);
        if (rejected) { discard; }
    }
    var nGeom = normalize(in.vNormal);
    let v = normalize(in.vCameraPos - in.vWorldPos);
    if (dot(nGeom, v) < 0.0) { nGeom = -nGeom; }
    var uv = in.vUV;
    if (ubo.virtualTexture.x < 0.5) {
        uv = parallaxMappedUV(in.vUV, nGeom, v, ubo.parallax.x,
                              ubo.parallax.y, ubo.parallax.z, worldDx, worldDy, uvDx, uvDy);
    }
    var base: vec4f;
    if (ubo.virtualTexture.x > 0.5) {
        base = sampleVirtualTexture(albedoSampler, uv, uvDx, uvDy) * in.vTint;
    } else {
        base = textureCellBomb(albedoSampler, uv, ubo.texBomb.x, ubo.texBomb.y,
                               ubo.texBomb.z, uvDx, uvDy) * in.vTint;
    }
    if (ubo.surface.x > 0.5 && ubo.surface.x < 1.5 && base.a < ubo.surface.y) {
        discard;
    }
    // Screen-space primary; UV secondary so coverage still varies if fragment
    // position is degenerate (Dawn Metal CI once kept every pixel with fragCoord-only).
    let alphaHash = fract(dot(floor(in.fragCoord.xy), vec2f(0.06711056, 0.00583715)) +
                          /** @brief Dot. */
                          dot(uv * 64.0, vec2f(0.7548777, 0.5698403)));
    if (ubo.surface.x > 2.5 && base.a < alphaHash) { discard; }
    var albedo = base.rgb;
    var metallic = clamp(ubo.ambient.w, 0.0, 1.0);
    var rough = clamp(ubo.cameraPos.w, 0.04, 1.0);
    let count = i32(ubo.lightDir.w + 0.5);
    var packedNormal: vec4f;
    if (ubo.virtualTexture.x > 0.5) {
        packedNormal = sampleVirtualTexture(normalSampler, uv, uvDx, uvDy);
    } else {
        packedNormal = textureCellBomb(normalSampler, uv, ubo.texBomb.x, ubo.texBomb.y,
                                       ubo.texBomb.z, uvDx, uvDy);
    }
    var nSmp = packedNormal.xyz;
    var terrainAo = 1.0;
    if (ubo.virtualAtlas.z > 0.5) {
        let normalXY = packedNormal.rg * 2.0 - 1.0;
        nSmp = vec3f(packedNormal.rg, sqrt(1.0 - clamp(dot(normalXY, normalXY), 0.0, 1.0)) * 0.5 + 0.5);
        terrainAo = clamp(packedNormal.b, 0.0, 1.0);
        rough = clamp(1.0 - packedNormal.a, 0.04, 1.0);
    }
    var n = nGeom;
    if (length(nSmp - vec3f(0.5, 0.5, 1.0)) > 0.04) {
        n = applyNormalMap(n, nSmp, worldDx, worldDy, uvDx, uvDy);
    }
    var emissive = vec3f(0.0);
    let decalPos = clamp(vec2<i32>(in.fragCoord.xy), vec2<i32>(0),
                         vec2<i32>(textureDimensions(decalAlbedoLayer)) - vec2<i32>(1));
    let decalA = textureLoad(decalAlbedoLayer, decalPos, 0);
    let decalCoverage = clamp(decalA.a, 0.0, 1.0);
    if (decalCoverage > 0.001 && !(ubo.surface.x > 1.5 && ubo.surface.x < 2.5)) {
        // DecalLayer alpha-over blending already weights RGB by coverage.
        albedo = albedo * (1.0 - decalCoverage) + decalA.rgb;
        let decalN = textureLoad(decalNormalLayer, decalPos, 0);
        let normalWeight = clamp(decalN.a, 0.0, 1.0);
        if (normalWeight > 0.001) {
            // Decode the accumulated, coverage-weighted world normal.
            let decalNormal = 2.0 * decalN.rgb - vec3f(normalWeight);
            let combinedNormal = n * (1.0 - normalWeight) + decalNormal;
            if (dot(combinedNormal, combinedNormal) > 1e-6) {
                n = normalize(combinedNormal);
            }
        }
        let decalP = textureLoad(decalParamsLayer, decalPos, 0);
        let paramsWeight = clamp(decalP.a, 0.0, 1.0);
        if (paramsWeight > 0.001) {
            rough = mix(rough, decalP.r, paramsWeight);
            metallic = mix(metallic, decalP.g, paramsWeight);
            emissive += decalA.rgb * decalP.b;
        }
    }
    var lo = vec3f(0.0);
    let viewDepth = max(-in.vViewPos.z, 0.0);
    let primaryL = normalize(ubo.lightDir.xyz);
    let shadowVis = sampleShadowPCF(in.vWorldPos, n, viewDepth, max(dot(n, primaryL), 0.0));
    if (length(ubo.lightColor.rgb) > 1e-6) {
        lo += shadeLight(n, v, albedo, metallic, rough, primaryL, ubo.lightColor.rgb) * shadowVis *
              /** @brief Cloud shadow factor. */
              cloudShadowFactor(in.vWorldPos);
    }
    for (var i = 0; i < 8; i = i + 1) {
        if (i >= count) { break; }
        let lgt = ubo.lights[i];
        var rad = lgt.color.rgb;
        var l: vec3f;
        if (lgt.posRadius.w <= 0.0) {
            l = normalize(lgt.posRadius.xyz);
            if (length(l - primaryL) < 1e-3) { continue; }
        } else {
            let toL = lgt.posRadius.xyz - in.vWorldPos;
            let dist = length(toL);
            l = toL / max(dist, 1e-4);
            var atten = clamp(1.0 - dist / max(lgt.posRadius.w, 1e-3), 0.0, 1.0);
            atten = atten * atten;
            if (lgt.spot.w > 0.0) {
                let beamLen = length(lgt.spot.xyz);
                if (beamLen > 1e-6) {
                    let cosTheta = dot(normalize(-l), lgt.spot.xyz / beamLen);
                    atten = atten * clamp(cosTheta * lgt.spot.w + lgt.color.a, 0.0, 1.0);
                    // Local spot shadow slot encoded as |beam| = 1 + (slot+1)/100.
                    if (beamLen > 1.005 && shadow.bias.z > 0.5) {
                        let si = i32(round((beamLen - 1.0) * 100.0)) - 1;
                        if (si >= 0 && si <= 3) {
                            let lc = shadow.localVP[si] * vec4f(in.vWorldPos, 1.0);
                            let ndc = lc.xyz / max(lc.w, 1e-4);
                            let uv = ndc.xy * 0.5 + 0.5;
                            let zref = ndc.z - shadow.localBias[si];
                            var vis = 1.0;
                            if (uv.x >= 0.0 && uv.x <= 1.0 && uv.y >= 0.0 && uv.y <= 1.0 && lc.w > 0.0) {
                                vis = textureSampleCompareLevel(shadowMap, shadowSamp, uv, 3 + si, zref);
                            }
                            atten = atten * mix(1.0 - shadow.splits.w, 1.0, vis);
                        }
                    }
                } else {
                    atten = 0.0;
                }
            }
            rad *= atten;
        }
        lo += shadeLight(n, v, albedo, metallic, rough, l, rad);
    }
    let hemi = clamp(n.y * 0.5 + 0.5, 0.0, 1.0);
    let skyIrr = ubo.ambient.rgb * 1.1 + ubo.lightColor.rgb * 0.12;
    let gndIrr = ubo.ambient.rgb * vec3f(0.72, 0.62, 0.52);
    var irr = mix(gndIrr, skyIrr, hemi);
    let shBasis = array<f32, 9>(0.2820947918, 0.4886025119 * n.y, 0.4886025119 * n.z,
        0.4886025119 * n.x, 1.0925484306 * n.x * n.y, 1.0925484306 * n.y * n.z,
        0.3153915653 * (3.0 * n.z * n.z - 1.0), 1.0925484306 * n.x * n.z,
        0.5462742153 * (n.x * n.x - n.y * n.y));
    if (ubo.diffuseVolumeInfo.x > 0.5) {
        var volumeIrradiance = vec3f(0.0);
        var volumeWeight = 0.0;
        var cellMin = ubo.diffuseVolumePosition[0].xyz;
        var cellMax = cellMin;
        if (ubo.diffuseVolumeInfo.y > 0.5) {
            for (var probe = 1; probe < 8; probe += 1) {
                if (probe >= i32(ubo.diffuseVolumeInfo.x + 0.5)) { break; }
                cellMin = min(cellMin, ubo.diffuseVolumePosition[probe].xyz);
                cellMax = max(cellMax, ubo.diffuseVolumePosition[probe].xyz);
            }
        }
        let cellT = clamp((in.vWorldPos - cellMin) / max(cellMax - cellMin, vec3f(0.0001)),
                          /** @brief Vec 3 f. */
                          vec3f(0.0), vec3f(1.0));
        for (var probe = 0; probe < 8; probe += 1) {
            if (probe >= i32(ubo.diffuseVolumeInfo.x + 0.5)) { break; }
            let extent = max(ubo.diffuseVolumeExtent[probe].xyz, vec3f(0.0001));
            let delta = abs(in.vWorldPos - ubo.diffuseVolumePosition[probe].xyz);
            if (ubo.diffuseVolumeInfo.y > 0.5 || all(delta <= extent)) {
                var weight: f32;
                if (ubo.diffuseVolumeInfo.y > 0.5) {
                    let activeAxis = (cellMax - cellMin) > vec3f(0.0001);
                    let lowerCorner = abs(ubo.diffuseVolumePosition[probe].xyz - cellMax) > vec3f(0.0001);
                    var axisWeight = select(cellT, vec3f(1.0) - cellT, lowerCorner);
                    axisWeight = select(vec3f(1.0), axisWeight, activeAxis);
                    weight = axisWeight.x * axisWeight.y * axisWeight.z;
                } else {
                    weight = 1.0 / max(length(delta / extent), 0.05);
                }
                var probeIrradiance = vec3f(0.0);
                for (var coefficient = 0; coefficient < 9; coefficient += 1) {
                    probeIrradiance += ubo.diffuseVolumeSh[probe * 9 + coefficient].rgb *
                                       shBasis[coefficient];
                }
                volumeIrradiance += max(probeIrradiance, vec3f(0.0)) * weight;
                volumeWeight += weight;
            }
        }
        if (volumeWeight > 0.0) { irr = volumeIrradiance / volumeWeight; }
    } else if (ubo.diffuseProbeInfo.x > 0.5) {
        irr = vec3f(0.0);
        for (var coefficient = 0; coefficient < 9; coefficient += 1) {
            irr += ubo.diffuseProbeSh[coefficient].rgb * shBasis[coefficient];
        }
        irr = max(irr, vec3f(0.0));
    }
    var color = albedo * irr * (1.0 - metallic) * terrainAo + lo;
    let wrap = max(dot(n, primaryL) * 0.5 + 0.5, 0.0);
    color += albedo * ubo.lightColor.rgb * (wrap * wrap) * 0.06 * (1.0 - metallic) * terrainAo;
    let envIntensity = ubo.lightColor.w;
    if (envIntensity > 1e-4) {
        let r = reflect(-v, n);
        let envSpec = textureSampleLevel(envSampler, mainSamp, r, rough * 5.0).rgb * envIntensity;
        let f0 = mix(vec3f(0.04), albedo, metallic);
        let f = fresnelSchlick(max(dot(n, v), 0.0), f0);
        color += envSpec * f;
        let irr2 = textureSampleLevel(envSampler, mainSamp, n, 5.0).rgb * envIntensity;
        color += albedo * irr2 * (1.0 - metallic) * (1.0 - f) * 0.45 * terrainAo;
    }
    // Screen-space ambient occlusion (G-buffer SSAO pass output; strength in
    // texBomb.w is 0 when AO is disabled via RenderControl, which also keeps
    // the binding white in that case).
    // AO is rendered at half the scene resolution; map the full-res fragment
    // coordinate into AO texel space before normalizing, otherwise the UV
    // overruns into [0,2] and clamps to the AO edge (misaligned occlusion).
    let aoUV = (in.fragCoord.xy * 0.5) / vec2f(textureDimensions(aoTex));
    let ao = textureSampleLevel(aoTex, aoSamp, aoUV, 0.0).r;
    color *= mix(1.0, ao, clamp(ubo.surface.z, 0.0, 1.0));
    color += emissive;
    let outputAlpha = select(1.0, base.a, ubo.surface.x > 1.5 && ubo.surface.x < 2.5);
    /** @brief Vec 4 f. */
    return vec4f(color, outputAlpha);
}

@fragment
fn fs_main(in: FSIn) -> @location(0) vec4f {
    return shadeMesh(in);
}
)wgsl";

// ---- Mesh3D clustered forward (matches Mesh3DClusteredUBO) -----------------
inline const char *kMesh3DClusteredVertWgsl = R"wgsl(
/** @brief VSIn public API. */
struct VSIn {
    @location(0) pos: vec3f,
    @location(1) normal: vec3f,
    @location(2) uv: vec2f,
    @location(5) color: vec4f,
};
/** @brief Frame public API. */
struct Frame {
    mvp: mat4x4f,
    model: mat4x4f,
    view: mat4x4f,
    lightDir: vec4f,
    lightColor: vec4f,
    tint: vec4f,
    cameraPos: vec4f,
    ambient: vec4f,
    gridInfo: vec4f,
    clipInfo: vec4f,
    texBomb: vec4f,
    parallax: vec4f,
    surface: vec4f,
    virtualTexture: vec4f,
    virtualAtlas: vec4f,
    envProbeCenter: vec4f,
    envProbeExtent: vec4f,
    reflectionProbeCenter: array<vec4f, 2>,
    reflectionProbeExtent: array<vec4f, 2>,
};
/** @brief VSOut public API. */
struct VSOut {
    @builtin(position) pos: vec4f,
    @location(0) vNormal: vec3f,
    @location(1) vUV: vec2f,
    @location(2) vTint: vec4f,
    @location(3) vWorldPos: vec3f,
    @location(4) vCameraPos: vec3f,
    @location(5) vViewPos: vec3f,
};
@group(0) @binding(0) var<uniform> ubo: Frame;
/** @brief Inverse 3 x 3. */
fn inverse3x3(m: mat3x3f) -> mat3x3f {
    let a = m[0].x; let b = m[1].x; let c = m[2].x;
    let d = m[0].y; let e = m[1].y; let f = m[2].y;
    let g = m[0].z; let h = m[1].z; let i = m[2].z;
    let det = a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g);
    /** @brief Mat 3 x 3 f. */
    return mat3x3f(
        /** @brief Vec 3 f. */
        vec3f((e * i - f * h) / det, (f * g - d * i) / det, (d * h - e * g) / det),
        /** @brief Vec 3 f. */
        vec3f((c * h - b * i) / det, (a * i - c * g) / det, (b * g - a * h) / det),
        /** @brief Vec 3 f. */
        vec3f((b * f - c * e) / det, (c * d - a * f) / det, (a * e - b * d) / det),
    );
}
@vertex
/** @brief Vs main. */
fn vs_main(in: VSIn) -> VSOut {
    var out: VSOut;
    out.pos = ubo.mvp * vec4f(in.pos, 1.0);
    // WebGPU NDC is Y-up; mirror the Vulkan-convention clip Y.
    out.pos.y = -out.pos.y;
    let world = ubo.model * vec4f(in.pos, 1.0);
    out.vWorldPos = world.xyz;
    out.vViewPos = (ubo.view * world).xyz;
    let nrm = transpose(inverse3x3(mat3x3f(ubo.model[0].xyz, ubo.model[1].xyz, ubo.model[2].xyz))) * in.normal;
    out.vNormal = normalize(nrm);
    out.vUV = in.uv;
    out.vTint = ubo.tint * in.color;
    out.vCameraPos = ubo.cameraPos.xyz;
    return out;
}
)wgsl";

inline const char *kMesh3DClusteredFragWgsl = R"wgsl(
/** @brief Light3D public API. */
struct Light3D {
    posRadius: vec4f,
    color: vec4f,
    spot: vec4f,
};
/** @brief Frame public API. */
struct Frame {
    mvp: mat4x4f,
    model: mat4x4f,
    view: mat4x4f,
    lightDir: vec4f,
    lightColor: vec4f,
    tint: vec4f,
    cameraPos: vec4f,
    ambient: vec4f,
    gridInfo: vec4f,
    clipInfo: vec4f,
    texBomb: vec4f,
    parallax: vec4f,
    surface: vec4f,
    virtualTexture: vec4f,
    virtualAtlas: vec4f,
};
/** @brief ShadowFrame public API. */
struct ShadowFrame {
    lightVP: array<mat4x4f, 3>,
    splits: vec4f,
    bias: vec4f,
    cascadeBias: vec4f,
    cascadeTexel: vec4f,
    cascadeUvScale: vec4f,
    localVP: array<mat4x4f, 4>,
    localSlot01: vec4f,
    localSlot23: vec4f,
    localBias: vec4f,
    localMeta: vec4f,
};
/** @brief FSIn public API. */
struct FSIn {
    @location(0) vNormal: vec3f,
    @location(1) vUV: vec2f,
    @location(2) vTint: vec4f,
    @location(3) vWorldPos: vec3f,
    @location(4) vCameraPos: vec3f,
    @location(5) vViewPos: vec3f,
    @builtin(position) fragCoord: vec4f,
};
@group(0) @binding(0) var<uniform> ubo: Frame;
@group(0) @binding(1) var albedoSampler: texture_2d<f32>;
@group(0) @binding(2) var normalSampler: texture_2d<f32>;
@group(0) @binding(3) var envSampler: texture_cube<f32>;
@group(0) @binding(4) var<uniform> shadow: ShadowFrame;
@group(0) @binding(5) var shadowMap: texture_depth_2d_array;
@group(0) @binding(6) var heightSampler: texture_2d<f32>;
@group(0) @binding(7) var mainSamp: sampler;
@group(0) @binding(8) var shadowSamp: sampler_comparison;
@group(0) @binding(9) var sceneDepth: texture_depth_2d;
@group(0) @binding(10) var<storage, read> lights: array<Light3D>;
@group(0) @binding(11) var<storage, read> clusterTable: array<vec2u>;
@group(0) @binding(12) var<storage, read> lightIndices: array<u32>;
@group(0) @binding(13) var aoTex: texture_2d<f32>;
@group(0) @binding(14) var aoSamp: sampler;
@group(0) @binding(15) var decalAlbedoLayer: texture_2d<f32>;
@group(0) @binding(16) var decalNormalLayer: texture_2d<f32>;
@group(0) @binding(17) var decalParamsLayer: texture_2d<f32>;

/** @brief Sample clustered virtual texture. */
fn sampleClusteredVirtualTexture(atlas: texture_2d<f32>, sourceUv: vec2f,
                                 uvDx: vec2f, uvDy: vec2f) -> vec4f {
    let uv = fract(sourceUv);
    let pageCounts = max(ubo.virtualTexture.yz, vec2f(1.0));
    let slots = max(ubo.virtualAtlas.xy, vec2f(1.0));
    let virtualCoord = uv * pageCounts;
    let pageLimit = vec2i(textureDimensions(heightSampler)) - vec2i(1);
    let page = clamp(vec2i(floor(virtualCoord)), vec2i(0), pageLimit);
    let entry = textureLoad(heightSampler, page, 0);
    var payloadUv = uv;
    var derivativePages = vec2f(1.0);
    if (entry.b > 0.5) {
        payloadUv = fract(virtualCoord);
        derivativePages = pageCounts;
    }
    let slot = floor(entry.rg * slots);
    let gutter = clamp(ubo.virtualTexture.w, 0.0, 0.499);
    let physicalUv = (slot + mix(vec2f(gutter), vec2f(1.0 - gutter), payloadUv)) / slots;
    let derivativeScale = derivativePages * (1.0 - 2.0 * gutter) / slots;
    /** @brief Texture sample grad. */
    return textureSampleGrad(atlas, mainSamp, physicalUv,
                             uvDx * derivativeScale, uvDy * derivativeScale);
}

const PI: f32 = 3.14159265359;

/** @brief Dist ggx. */
fn distGGX(n: vec3f, h: vec3f, rough: f32) -> f32 {
    let a = max(rough * rough, 0.002);
    let a2 = a * a;
    let ndh = max(dot(n, h), 0.0);
    let denom = (ndh * ndh * (a2 - 1.0) + 1.0);
    return a2 / max(PI * denom * denom, 1e-4);
}
/** @brief Geom schlick. */
fn geomSchlick(ndv: f32, rough: f32) -> f32 {
    let r = rough + 1.0;
    let k = (r * r) / 8.0;
    return ndv / max(ndv * (1.0 - k) + k, 1e-4);
}
/** @brief Geom smith. */
fn geomSmith(n: vec3f, v: vec3f, l: vec3f, rough: f32) -> f32 {
    /** @brief Geom schlick. */
    return geomSchlick(max(dot(n, v), 0.0), rough) * geomSchlick(max(dot(n, l), 0.0), rough);
}
/** @brief Fresnel schlick. */
fn fresnelSchlick(cosT: f32, f0: vec3f) -> vec3f {
    return f0 + (1.0 - f0) * pow(clamp(1.0 - cosT, 0.0, 1.0), 5.0);
}
/** @brief Shade light. */
fn shadeLight(n: vec3f, v: vec3f, albedo: vec3f, metallic: f32, rough: f32, l: vec3f, rad: vec3f) -> vec3f {
    let ndl = max(dot(n, l), 0.0);
    let diffuse = mix(ndl, ndl * 0.5 + 0.5, 0.25);
    let h = normalize(v + l);
    let f0 = mix(vec3f(0.04), albedo, metallic);
    let ndf = distGGX(n, h, rough);
    let g = geomSmith(n, v, l, rough);
    let f = fresnelSchlick(max(dot(h, v), 0.0), f0);
    let spec = (ndf * g * f) / max(4.0 * max(dot(n, v), 0.0) * max(ndl, 0.001), 1e-3);
    let kd = (vec3f(1.0) - f) * (1.0 - metallic);
    return (kd * albedo * diffuse + spec * ndl) * rad;
}
/** @brief Sample shadow cascade. */
fn sampleShadowCascade(worldPos: vec3f, cascade: i32, bias: f32) -> f32 {
    let lightClip = shadow.lightVP[cascade] * vec4f(worldPos, 1.0);
    let ndc = lightClip.xyz / max(lightClip.w, 1e-6);
    // Texture UV has a top-left origin, compensating the raster vertex Y flip.
    // Sampling therefore uses the shared Vulkan-convention light coordinates.
    let uv = ndc.xy * 0.5 + 0.5;
    let depth = ndc.z;
    if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0 || depth < 0.0 || depth > 1.0) {
        return 1.0;
    }
    var uvScale = shadow.cascadeUvScale.z;
    if (cascade == 0) { uvScale = shadow.cascadeUvScale.x; }
    else if (cascade == 1) { uvScale = shadow.cascadeUvScale.y; }
    uvScale = max(uvScale, 1e-4);
    let mapSize = max(shadow.cascadeUvScale.w, 1.0) * uvScale;
    let texel = vec2f(1.0 / mapSize);
    var sum: f32 = 0.0;
    let zref = depth - bias;
    for (var i = 0; i < 9; i = i + 1) {
        var s: vec2f;
        if (i == 0) { s = uv + vec2f(-0.5, -0.5) * texel; }
        else if (i == 1) { s = uv + vec2f(0.0, -0.6) * texel; }
        else if (i == 2) { s = uv + vec2f(0.5, -0.5) * texel; }
        else if (i == 3) { s = uv + vec2f(-0.6, 0.0) * texel; }
        else if (i == 4) { s = uv; }
        else if (i == 5) { s = uv + vec2f(0.6, 0.0) * texel; }
        else if (i == 6) { s = uv + vec2f(-0.5, 0.5) * texel; }
        else if (i == 7) { s = uv + vec2f(0.0, 0.6) * texel; }
        else { s = uv + vec2f(0.5, 0.5) * texel; }
        if (s.x >= 0.0 && s.x <= 1.0 && s.y >= 0.0 && s.y <= 1.0) {
            sum += textureSampleCompareLevel(shadowMap, shadowSamp, s * uvScale, cascade, zref);
        }
    }
    return sum / 9.0;
}
/** @brief Cascade ndc bias. */
fn cascadeNdcBias(cascade: i32) -> f32 {
    var bias: f32;
    if (cascade == 0) { bias = shadow.cascadeBias.x; }
    else if (cascade == 1) { bias = shadow.cascadeBias.y; }
    else { bias = shadow.cascadeBias.z; }
    /** @brief Select. */
    return select(bias, shadow.bias.x, bias < 1e-8);
}
/** @brief Slope scaled bias. */
fn slopeScaledBias(cascade: i32, ndl: f32) -> f32 {
    /** @brief Cascade ndc bias. */
    return cascadeNdcBias(cascade) * mix(0.75, 1.0, clamp(ndl, 0.0, 1.0));
}
/** @brief Sample shadow pcf. */
fn sampleShadowPCF(worldPos: vec3f, n: vec3f, viewDepth: f32, ndl: f32) -> f32 {
    if (shadow.bias.y < 0.5 || shadow.bias.z < 0.5 || shadow.splits.w < 1e-4) {
        return 1.0;
    }
    var cascade: i32 = 2;
    if (viewDepth < shadow.splits.x) { cascade = 0; }
    else if (viewDepth < shadow.splits.y) { cascade = 1; }
    var tw: f32;
    if (cascade == 0) { tw = shadow.cascadeTexel.x; }
    else if (cascade == 1) { tw = shadow.cascadeTexel.y; }
    else { tw = shadow.cascadeTexel.z; }
    let p = worldPos + n * ((2.0 * max(tw, 1e-6)) / max(ndl, 0.2));
    var vis = sampleShadowCascade(p, cascade, slopeScaledBias(cascade, ndl));

    var hi: f32;
    var lo: f32;
    if (cascade == 0) {
        hi = shadow.splits.x;
        lo = 0.0;
    } else if (cascade == 1) {
        hi = shadow.splits.y;
        lo = shadow.splits.x;
    } else {
        hi = shadow.splits.z;
        lo = shadow.splits.y;
    }
    let band = max(0.5, (hi - lo) * 0.1);
    let toPrev = 1.0 - clamp((viewDepth - lo) / band, 0.0, 1.0);
    let toNext = 1.0 - clamp((hi - viewDepth) / band, 0.0, 1.0);
    if (toPrev > 0.0 && cascade > 0) {
        let previous = sampleShadowCascade(p, cascade - 1, slopeScaledBias(cascade - 1, ndl));
        vis = mix(vis, previous, toPrev);
    }
    if (toNext > 0.0 && cascade < 2) {
        let next = sampleShadowCascade(p, cascade + 1, slopeScaledBias(cascade + 1, ndl));
        vis = mix(vis, next, toNext);
    }
    vis = mix(1.0, vis, clamp(shadow.splits.w, 0.0, 1.0));
    /** @brief Mix. */
    return mix(0.04, 1.0, vis);
}
/** @brief Cluster index. */
fn clusterIndex(frag: vec2f, viewDepth: f32) -> u32 {
    let tilesX = i32(ubo.gridInfo.x + 0.5);
    let tilesY = i32(ubo.gridInfo.y + 0.5);
    let slices = i32(ubo.gridInfo.z + 0.5);
    let nearZ = max(ubo.clipInfo.x, 1e-3);
    let farZ = max(ubo.clipInfo.y, nearZ + 1e-3);
    let screenW = max(ubo.clipInfo.z, 1.0);
    let screenH = max(ubo.clipInfo.w, 1.0);
    let tx = clamp(i32(floor(frag.x / screenW * f32(tilesX))), 0, tilesX - 1);
    let ty = clamp(i32(floor(frag.y / screenH * f32(tilesY))), 0, tilesY - 1);
    let depth = max(viewDepth, nearZ);
    let sz = clamp(i32(floor((depth - nearZ) / (farZ - nearZ) * f32(slices))), 0, slices - 1);
    /** @brief U 32. */
    return u32((sz * tilesY + ty) * tilesX + tx);
}
/** @brief Applies clustered normal map. */
fn applyClusteredNormalMap(nInput: vec3f, mapSample: vec3f, dp1: vec3f, dp2: vec3f,
                           duv1: vec2f, duv2: vec2f) -> vec3f {
    let mapN = mapSample * 2.0 - 1.0;
    let n = normalize(nInput);
    let det = duv1.x * duv2.y - duv2.x * duv1.y;
    if (abs(det) < 1e-6) { return n; }
    let invDet = 1.0 / det;
    var tangent = (dp1 * duv2.y - dp2 * duv1.y) * invDet;
    var bitangent = (dp2 * duv1.x - dp1 * duv2.x) * invDet;
    tangent -= n * dot(n, tangent);
    if (length(tangent) < 1e-4 || length(bitangent) < 1e-4) { return n; }
    tangent = normalize(tangent);
    bitangent = normalize(bitangent - n * dot(n, bitangent) - tangent * dot(tangent, bitangent));
    /** @brief Normalize. */
    return normalize(mat3x3f(tangent, bitangent, n) * mapN);
}
@fragment
/** @brief Fs main. */
fn fs_main(in: FSIn) -> @location(0) vec4f {
    let uvDx = dpdx(in.vUV);
    let uvDy = dpdy(in.vUV);
    let worldDx = dpdx(in.vWorldPos);
    let worldDy = dpdy(in.vWorldPos);
    var nGeom = normalize(in.vNormal);
    let v = normalize(in.vCameraPos - in.vWorldPos);
    if (dot(nGeom, v) < 0.0) { nGeom = -nGeom; }
    var base = textureSample(albedoSampler, mainSamp, in.vUV) * in.vTint;
    if (ubo.virtualTexture.x > 0.5) {
        base = sampleClusteredVirtualTexture(albedoSampler, in.vUV, uvDx, uvDy) * in.vTint;
    }
    if (ubo.surface.x > 0.5 && ubo.surface.x < 1.5 && base.a < ubo.surface.y) {
        discard;
    }
    // Screen-space primary; UV secondary so coverage still varies if fragment
    // position is degenerate (Dawn Metal CI once kept every pixel with fragCoord-only).
    let alphaHash = fract(dot(floor(in.fragCoord.xy), vec2f(0.06711056, 0.00583715)) +
                          /** @brief Dot. */
                          dot(in.vUV * 64.0, vec2f(0.7548777, 0.5698403)));
    if (ubo.surface.x > 2.5 && base.a < alphaHash) { discard; }
    var albedo = base.rgb;
    var metallic = clamp(ubo.ambient.w, 0.0, 1.0);
    var rough = clamp(ubo.cameraPos.w, 0.04, 1.0);
    var packedNormal = textureSample(normalSampler, mainSamp, in.vUV);
    if (ubo.virtualTexture.x > 0.5) {
        packedNormal = sampleClusteredVirtualTexture(normalSampler, in.vUV, uvDx, uvDy);
    }
    var nSmp = packedNormal.xyz;
    var terrainAo = 1.0;
    if (ubo.virtualAtlas.z > 0.5) {
        let normalXY = packedNormal.rg * 2.0 - 1.0;
        nSmp = vec3f(packedNormal.rg, sqrt(1.0 - clamp(dot(normalXY, normalXY), 0.0, 1.0)) * 0.5 + 0.5);
        terrainAo = clamp(packedNormal.b, 0.0, 1.0);
        rough = clamp(1.0 - packedNormal.a, 0.04, 1.0);
    }
    var n = nGeom;
    if (length(nSmp - vec3f(0.5, 0.5, 1.0)) > 0.04) {
        n = applyClusteredNormalMap(n, nSmp, worldDx, worldDy, uvDx, uvDy);
    }
    var emissive = vec3f(0.0);
    let decalPos = clamp(vec2<i32>(in.fragCoord.xy), vec2<i32>(0),
                         vec2<i32>(textureDimensions(decalAlbedoLayer)) - vec2<i32>(1));
    let decalA = textureLoad(decalAlbedoLayer, decalPos, 0);
    let decalCoverage = clamp(decalA.a, 0.0, 1.0);
    if (decalCoverage > 0.001 && !(ubo.surface.x > 1.5 && ubo.surface.x < 2.5)) {
        // DecalLayer alpha-over blending already weights RGB by coverage.
        albedo = albedo * (1.0 - decalCoverage) + decalA.rgb;
        let decalN = textureLoad(decalNormalLayer, decalPos, 0);
        let normalWeight = clamp(decalN.a, 0.0, 1.0);
        if (normalWeight > 0.001) {
            // Decode the accumulated, coverage-weighted world normal.
            let decalNormal = 2.0 * decalN.rgb - vec3f(normalWeight);
            let combinedNormal = n * (1.0 - normalWeight) + decalNormal;
            if (dot(combinedNormal, combinedNormal) > 1e-6) {
                n = normalize(combinedNormal);
            }
        }
        let decalP = textureLoad(decalParamsLayer, decalPos, 0);
        let paramsWeight = clamp(decalP.a, 0.0, 1.0);
        if (paramsWeight > 0.001) {
            rough = mix(rough, decalP.r, paramsWeight);
            metallic = mix(metallic, decalP.g, paramsWeight);
            emissive += decalA.rgb * decalP.b;
        }
    }
    var lo = vec3f(0.0);
    let viewDepth = max(-in.vViewPos.z, 0.0);
    let primaryL = normalize(ubo.lightDir.xyz);
    let shadowVis = sampleShadowPCF(in.vWorldPos, n, viewDepth, max(dot(n, primaryL), 0.0));
    if (ubo.lightDir.w > 0.5 && length(ubo.lightColor.rgb) > 1e-6) {
        lo += shadeLight(n, v, albedo, metallic, rough, primaryL, ubo.lightColor.rgb) * shadowVis;
    }
    let cid = clusterIndex(in.fragCoord.xy, viewDepth);
    let entry = clusterTable[cid];
    let count = min(entry.y, 32u);
    for (var i = 0u; i < count; i = i + 1u) {
        let li = lightIndices[entry.x + i];
        let lgt = lights[li];
        let toL = lgt.posRadius.xyz - in.vWorldPos;
        let dist = length(toL);
        let l = toL / max(dist, 1e-4);
        var atten = clamp(1.0 - dist / max(lgt.posRadius.w, 1e-3), 0.0, 1.0);
        atten = atten * atten;
        if (lgt.spot.w > 0.0) {
            let beamLen = length(lgt.spot.xyz);
            if (beamLen > 1e-6) {
                let cosTheta = dot(normalize(-l), lgt.spot.xyz / beamLen);
                atten = atten * clamp(cosTheta * lgt.spot.w + lgt.color.a, 0.0, 1.0);
                if (beamLen > 1.005 && shadow.bias.z > 0.5) {
                    let si = i32(round((beamLen - 1.0) * 100.0)) - 1;
                    if (si >= 0 && si <= 3) {
                        let lc = shadow.localVP[si] * vec4f(in.vWorldPos, 1.0);
                        let ndc = lc.xyz / max(lc.w, 1e-4);
                        let uv = ndc.xy * 0.5 + 0.5;
                        let zref = ndc.z - shadow.localBias[si];
                        var vis = 1.0;
                        if (uv.x >= 0.0 && uv.x <= 1.0 && uv.y >= 0.0 && uv.y <= 1.0 && lc.w > 0.0) {
                            vis = textureSampleCompareLevel(shadowMap, shadowSamp, uv, 3 + si, zref);
                        }
                        atten = atten * mix(1.0 - shadow.splits.w, 1.0, vis);
                    }
                }
            } else {
                atten = 0.0;
            }
        }
        lo += shadeLight(n, v, albedo, metallic, rough, l, lgt.color.rgb * atten);
    }
    let hemi = clamp(n.y * 0.5 + 0.5, 0.0, 1.0);
    let skyIrr = ubo.ambient.rgb * 1.1 + ubo.lightColor.rgb * 0.12;
    let gndIrr = ubo.ambient.rgb * vec3f(0.72, 0.62, 0.52);
    let irr = mix(gndIrr, skyIrr, hemi);
    var color = albedo * irr * (1.0 - metallic) * terrainAo + lo + emissive;
    let envIntensity = ubo.lightColor.w;
    if (envIntensity > 1e-4) {
        let r = reflect(-v, n);
        let envSpec = textureSampleLevel(envSampler, mainSamp, r, rough * 5.0).rgb * envIntensity;
        let f0 = mix(vec3f(0.04), albedo, metallic);
        let f = fresnelSchlick(max(dot(n, v), 0.0), f0);
        color += envSpec * f;
        let irr2 = textureSampleLevel(envSampler, mainSamp, n, 5.0).rgb * envIntensity;
        color += albedo * irr2 * (1.0 - metallic) * (1.0 - f) * 0.45 * terrainAo;
    }
    let aoUV = (in.fragCoord.xy * 0.5) / vec2f(textureDimensions(aoTex));
    let ao = textureSampleLevel(aoTex, aoSamp, aoUV, 0.0).r;
    color *= mix(1.0, ao, clamp(ubo.surface.z, 0.0, 1.0));
    let white = 0.85;
    let over = max(color - vec3f(white), vec3f(0.0));
    color = min(color, vec3f(white)) + vec3f(1.0 - white) * (over / (over + vec3f(1.0)));
    let nearZ = max(ubo.clipInfo.x, 1e-4);
    let farZ = max(ubo.clipInfo.y, nearZ + 1e-3);
    let viewZ = max(-in.vViewPos.z, 0.0);
    let linearDepth = clamp((viewZ - nearZ) / (farZ - nearZ), 0.0, 1.0);
    /** @brief Vec 4 f. */
    return vec4f(color, linearDepth);
}
)wgsl";

// ---- Mesh3D depth-only shadow --------------------------------------------------
/** @brief Immutable shader source. @borrowed Static storage; valid for the process lifetime. */
inline const char* kMesh3DShadowVertWgsl = R"wgsl(
@group(0) @binding(3) var<storage, read> skinBones: array<mat4x4f>;

/** @brief VSIn public API. */
struct VSIn {
    @location(0) pos: vec3f,
    @location(1) normal: vec3f,
    @location(2) uv: vec2f,
    @location(3) joints: vec4u,
    @location(4) weights: vec4f,
};
/** @brief Push public API. */
struct Push {
    mvp: mat4x4f,
    model: mat4x4f,
    clip: vec4f,
    skinInfo: vec4f,
};
@group(0) @binding(0) var<uniform> pc: Push;
@vertex
/** @brief Vs main. */
fn vs_main(in: VSIn) -> @builtin(position) vec4f {
    var localPos = vec4f(in.pos, 1.0);
    if (pc.skinInfo.x > 0.5) {
        var weights = in.weights;
        if (pc.skinInfo.y < 3.5) { weights.z = 0.0; weights.w = 0.0; }
        if (pc.skinInfo.y < 1.5) { weights.y = 0.0; }
        let weightSum = dot(weights, vec4f(1.0));
        if (weightSum > 1e-8) { weights /= weightSum; }
        let skin = weights.x * skinBones[in.joints.x]
                 + weights.y * skinBones[in.joints.y]
                 + weights.z * skinBones[in.joints.z]
                 + weights.w * skinBones[in.joints.w];
        localPos = skin * localPos;
    }
    let clipPos = pc.mvp * localPos;
    // WebGPU NDC is Y-up; mirror the Vulkan-convention clip Y.
    /** @brief Vec 4 f. */
    return vec4f(clipPos.x, -clipPos.y, clipPos.z, clipPos.w);
}
)wgsl";

/** @brief Immutable shader source. @borrowed Static storage; valid for the process lifetime. */
inline const char* kMesh3DShadowAlphaVertWgsl = R"wgsl(
@group(0) @binding(3) var<storage, read> skinBones: array<mat4x4f>;

/** @brief VSIn public API. */
struct VSIn {
    @location(0) pos: vec3f,
    @location(1) normal: vec3f,
    @location(2) uv: vec2f,
    @location(3) joints: vec4u,
    @location(4) weights: vec4f,
};
/** @brief Push public API. */
struct Push {
    mvp: mat4x4f,
    model: mat4x4f,
    clip: vec4f,
    skinInfo: vec4f,
};
/** @brief VSOut public API. */
struct VSOut {
    @builtin(position) pos: vec4f,
    @location(0) uv: vec2f,
};
@group(0) @binding(0) var<uniform> pc: Push;
@vertex
/** @brief Vs main. */
fn vs_main(in: VSIn) -> VSOut {
    var out: VSOut;
    var localPos = vec4f(in.pos, 1.0);
    if (pc.skinInfo.x > 0.5) {
        var weights = in.weights;
        if (pc.skinInfo.y < 3.5) { weights.z = 0.0; weights.w = 0.0; }
        if (pc.skinInfo.y < 1.5) { weights.y = 0.0; }
        let weightSum = dot(weights, vec4f(1.0));
        if (weightSum > 1e-8) { weights /= weightSum; }
        let skin = weights.x * skinBones[in.joints.x]
                 + weights.y * skinBones[in.joints.y]
                 + weights.z * skinBones[in.joints.z]
                 + weights.w * skinBones[in.joints.w];
        localPos = skin * localPos;
    }
    let clipPos = pc.mvp * localPos;
    out.pos = vec4f(clipPos.x, -clipPos.y, clipPos.z, clipPos.w);
    out.uv = in.uv;
    return out;
}
)wgsl";

inline const char *kMesh3DShadowAlphaFragWgsl = R"wgsl(
/** @brief Push public API. */
struct Push {
    mvp: mat4x4f,
    model: mat4x4f,
    lodFade: vec4f,
    skinInfo: vec4f,
};
@group(0) @binding(0) var<uniform> pc: Push;
@group(0) @binding(1) var albedoTexture: texture_2d<f32>;
@group(0) @binding(2) var albedoSampler: sampler;
@fragment
/** @brief Fs main. */
fn fs_main(@location(0) uv: vec2f, @builtin(position) fragCoord: vec4f) {
    if (textureSample(albedoTexture, albedoSampler, uv).a < 0.05) { discard; }
    if (pc.lodFade.z > 0.5) {
        let h = fract(dot(floor(fragCoord.xy), vec2f(0.06711056, 0.00583715)));
        let rejected = select((h < 1.0 - pc.lodFade.x), (h >= pc.lodFade.x),
                              pc.lodFade.y < 0.5);
        if (rejected) { discard; }
    }
}
)wgsl";

// ---- GBuffer pass (normal / linear-depth / albedo) -------------------------
/** @brief Immutable shader source. @borrowed Static storage; valid for the process lifetime. */
inline const char *kMesh3DGbufferVertWgsl = R"wgsl(
struct TemporalSurface { previousMvp: mat4x4f, staticPreviousMvp: mat4x4f, info: vec4f, };
@group(1) @binding(0) var<storage, read> temporalSurfaces: array<TemporalSurface>;
@group(1) @binding(1) var<storage, read> previousBones: array<mat4x4f>;
@group(0) @binding(3) var<storage, read> skinBones: array<mat4x4f>;

/** @brief VSIn public API. */
struct VSIn {
    @location(0) pos: vec3f,
    @location(1) normal: vec3f,
    @location(2) uv: vec2f,
    @location(3) joints: vec4u,
    @location(4) weights: vec4f,
};
/** @brief Push public API. */
struct Push {
    mvp: mat4x4f,
    model: mat4x4f,
    clip: vec4f,
    skinInfo: vec4f,
};
/** @brief VSOut public API. */
struct VSOut {
    @builtin(position) pos: vec4f,
    @location(0) vNormal: vec3f,
    @location(1) vNdcZ: f32,
    @location(2) vUV: vec2f,
    @location(5) previousClip: vec4f,
    @location(6) staticClip: vec4f,
};
@group(0) @binding(0) var<uniform> pc: Push;
/** @brief Inverse gbuffer model. */
fn inverseGbufferModel(m: mat3x3f) -> mat3x3f {
    let a = m[0].x; let b = m[1].x; let c = m[2].x;
    let d = m[0].y; let e = m[1].y; let f = m[2].y;
    let g = m[0].z; let h = m[1].z; let i = m[2].z;
    let det = a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g);
    /** @brief Mat 3 x 3 f. */
    return mat3x3f(
        /** @brief Vec 3 f. */
        vec3f((e * i - f * h) / det, (f * g - d * i) / det, (d * h - e * g) / det),
        /** @brief Vec 3 f. */
        vec3f((c * h - b * i) / det, (a * i - c * g) / det, (b * g - a * h) / det),
        /** @brief Vec 3 f. */
        vec3f((b * f - c * e) / det, (c * d - a * f) / det, (a * e - b * d) / det));
}
@vertex
/** @brief Vs main. */
fn vs_main(in: VSIn) -> VSOut {
    var out: VSOut;
    var localPos = vec4f(in.pos, 1.0);
    var localNormal = in.normal;
    var previousPosition = localPos;
    let temporal = temporalSurfaces[u32(pc.skinInfo.z)];
    if (pc.skinInfo.x > 0.5) {
        var weights = in.weights;
        if (pc.skinInfo.y < 3.5) { weights.z = 0.0; weights.w = 0.0; }
        if (pc.skinInfo.y < 1.5) { weights.y = 0.0; }
        let weightSum = dot(weights, vec4f(1.0));
        if (weightSum > 1e-8) { weights /= weightSum; }
        let skin = weights.x * skinBones[in.joints.x]
                 + weights.y * skinBones[in.joints.y]
                 + weights.z * skinBones[in.joints.z]
                 + weights.w * skinBones[in.joints.w];
        if (temporal.info.z > 0.5) {
            var previousPose = mat4x4f();
            var total = 0.0;
            for(var i = 0u; i < 4u; i++) {
                if(weights[i] > 0.0 && in.joints[i] < u32(pc.skinInfo.x)) {
                    previousPose += weights[i] * previousBones[u32(temporal.info.w) + in.joints[i]];
                    total += weights[i];
                }
            }
            if(total > 0.0) { previousPosition = (previousPose * (1.0 / total)) * previousPosition; }
        }
        localPos = skin * localPos;
        localNormal = mat3x3f(skin[0].xyz, skin[1].xyz, skin[2].xyz) * localNormal;
    }
    out.previousClip = vec4f(temporal.info.xy * 2.0, temporal.info.z, 1.0);
    out.staticClip = vec4f(0.0, 0.0, 0.0, 1.0);
    if(temporal.info.z > 0.5) {
        out.previousClip = temporal.previousMvp * previousPosition;
        out.staticClip = temporal.staticPreviousMvp * localPos;
        out.previousClip.z = 1.0;
    }
    out.pos = pc.mvp * localPos;
    // WebGPU NDC is Y-up; mirror the Vulkan-convention clip Y.
    out.pos.y = -out.pos.y;
    let model3 = mat3x3f(pc.model[0].xyz, pc.model[1].xyz, pc.model[2].xyz);
    out.vNormal = normalize(transpose(inverseGbufferModel(model3)) * localNormal);
    out.vNdcZ = out.pos.z / max(out.pos.w, 1e-6);
    out.vUV = in.uv;
    return out;
}
)wgsl";

/** @brief Immutable GBuffer fill WGSL. @borrowed Static storage; valid for the process lifetime. */
inline const char *kMesh3DGbufferFragWgsl = R"wgsl(
/** @brief FSIn public API. */
struct FSIn {
    @builtin(position) position: vec4f,
    @location(0) vNormal: vec3f,
    @location(1) vNdcZ: f32,
    @location(2) vUV: vec2f,
    @location(5) previousClip: vec4f,
    @location(6) staticClip: vec4f,
};
/** @brief Push public API. */
struct Push {
    mvp: mat4x4f,
    model: mat4x4f,
    clip: vec4f,
    skinInfo: vec4f,
};
/** @brief GBufOut public API. */
struct GBufOut {
    @location(0) normal: vec4f,
    @location(1) depthColor: vec4f,
    @location(2) albedo: vec4f,
    @location(3) pbrParams: vec4f,
    @location(4) emissive: vec4f,
};
@group(0) @binding(0) var<uniform> pc: Push;
@group(0) @binding(1) var albedoSampler: texture_2d<f32>;
@group(0) @binding(2) var mainSamp: sampler;
@fragment
/** @brief Fs main. */
fn fs_main(in: FSIn) -> GBufOut {
    var out: GBufOut;
    let nearZ = max(pc.clip.x, 1e-4);
    let farZ = max(pc.clip.y, nearZ + 1e-3);
    // NDC z -> linear [0,1] over the clip range (matches scene color A).
    let ndc = clamp(in.position.z, 0.0, 1.0);
    let eyeZ = nearZ * farZ / max(farZ - ndc * (farZ - nearZ), 1e-6);
    let linear = clamp((eyeZ - nearZ) / (farZ - nearZ), 0.0, 1.0);
    var motion = vec3f(0.0);
    if(in.previousClip.z >= 0.0 && in.previousClip.w > 1e-6 && in.staticClip.w > 1e-6) {
        let velocity = (in.previousClip.xy / in.previousClip.w - in.staticClip.xy / in.staticClip.w) * 0.5;
        if(all(abs(velocity) <= vec2f(1.0))) { motion = vec3f(velocity, 1.0); }
    }
    let packedTint = bitcast<u32>(pc.clip.z);
    // Phase B packing: tint RGB6 | rough7 | metal7 (matches Vulkan drawMeshGBuffer).
    let roughness = f32((packedTint >> 18u) & 127u) / 127.0;
    let metallic = f32((packedTint >> 25u) & 127u) / 127.0;
    let pbrLegacy = (u32(roughness * 7.0 + 0.5) & 7u) | ((u32(metallic * 7.0 + 0.5) & 7u) << 3u);
    out.normal = vec4f(in.vNormal * 0.5 + 0.5, f32(pbrLegacy) / 255.0);
    out.depthColor = vec4f(linear, motion);
    let tint = vec3f(f32(packedTint & 63u), f32((packedTint >> 6u) & 63u),
                     /** @brief F 32. */
                     f32((packedTint >> 12u) & 63u)) / 63.0;
    out.albedo = vec4f(textureSample(albedoSampler, mainSamp, in.vUV).rgb * tint, linear);
    out.pbrParams = vec4f(metallic, roughness, 1.0, 1.0);
    out.emissive = vec4f(0.0, 0.0, 0.0, pc.skinInfo.w);
    return out;
}
)wgsl";

/** @brief Immutable GBuffer alpha-cutout WGSL. @borrowed Static storage; valid for the process lifetime. */
inline const char *kMesh3DGbufferAlphaFragWgsl = R"wgsl(
/** @brief FSIn public API. */
struct FSIn {
    @builtin(position) position: vec4f,
    @location(0) vNormal: vec3f,
    @location(1) vNdcZ: f32,
    @location(2) vUV: vec2f,
    @location(5) previousClip: vec4f,
    @location(6) staticClip: vec4f,
};
/** @brief Push public API. */
struct Push {
    mvp: mat4x4f,
    model: mat4x4f,
    clip: vec4f,
    skinInfo: vec4f,
};
/** @brief GBufOut public API. */
struct GBufOut {
    @location(0) normal: vec4f,
    @location(1) depthColor: vec4f,
    @location(2) albedo: vec4f,
    @location(3) pbrParams: vec4f,
    @location(4) emissive: vec4f,
};
@group(0) @binding(0) var<uniform> pc: Push;
@group(0) @binding(1) var albedoTexture: texture_2d<f32>;
@group(0) @binding(2) var albedoSampler: sampler;
@fragment
/** @brief Fs main. */
fn fs_main(in: FSIn) -> GBufOut {
    let sampled = textureSample(albedoTexture, albedoSampler, in.vUV);
    if (sampled.a < 0.05) { discard; }
    var out: GBufOut;
    let nearZ = max(pc.clip.x, 1e-4);
    let farZ = max(pc.clip.y, nearZ + 1e-3);
    let ndc = clamp(in.position.z, 0.0, 1.0);
    let eyeZ = nearZ * farZ / max(farZ - ndc * (farZ - nearZ), 1e-6);
    let linear = clamp((eyeZ - nearZ) / (farZ - nearZ), 0.0, 1.0);
    var motion = vec3f(0.0);
    if(in.previousClip.z >= 0.0 && in.previousClip.w > 1e-6 && in.staticClip.w > 1e-6) {
        let velocity = (in.previousClip.xy / in.previousClip.w - in.staticClip.xy / in.staticClip.w) * 0.5;
        if(all(abs(velocity) <= vec2f(1.0))) { motion = vec3f(velocity, 1.0); }
    }
    let packedTint = bitcast<u32>(pc.clip.z);
    let roughness = f32((packedTint >> 18u) & 127u) / 127.0;
    let metallic = f32((packedTint >> 25u) & 127u) / 127.0;
    let pbrLegacy = (u32(roughness * 7.0 + 0.5) & 7u) | ((u32(metallic * 7.0 + 0.5) & 7u) << 3u);
    out.normal = vec4f(in.vNormal * 0.5 + 0.5, f32(pbrLegacy) / 255.0);
    out.depthColor = vec4f(linear, motion);
    let tint = vec3f(f32(packedTint & 63u), f32((packedTint >> 6u) & 63u),
                     /** @brief F 32. */
                     f32((packedTint >> 12u) & 63u)) / 63.0;
    out.albedo = vec4f(sampled.rgb * tint, linear);
    out.pbrParams = vec4f(metallic, roughness, 1.0, 1.0);
    out.emissive = vec4f(0.0, 0.0, 0.0, pc.skinInfo.w);
    return out;
}
)wgsl";

// ---- Screen-space decal layer ---------------------------------------------
inline const char *kDecalVertWgsl = R"wgsl(
@vertex
/** @brief Vs main. */
fn vs_main(@builtin(vertex_index) vertexIndex: u32) -> @builtin(position) vec4f {
    let positions = array<vec2f, 3>(
        /** @brief Vec 2 f. */
        vec2f(-1.0, -1.0), vec2f(3.0, -1.0), vec2f(-1.0, 3.0));
    /** @brief Vec 4 f. */
    return vec4f(positions[vertexIndex], 0.0, 1.0);
}
)wgsl";

inline constexpr char kMeshDecalVertWgsl[] = R"wgsl(
struct PatchUniforms {
    viewProj: mat4x4f,
    model: mat4x4f,
    modelR0: vec4f,
    modelR1: vec4f,
    modelR2: vec4f,
    uvRect: vec4f,
    fadeParams: vec4f,
    extraParams: vec4f,
    surfaceParams: vec4f,
    texel: vec4f,
};
@group(0) @binding(0) var<uniform> patchFrame: PatchUniforms;
@group(0) @binding(8) var<storage, read> bones: array<mat4x4f>;

struct PatchVertex {
    @builtin(position) pos: vec4f,
    @location(0) uv: vec2f,
    @location(1) worldPos: vec3f,
};

@vertex
fn vs_main(@location(0) position: vec3f, @location(2) uv: vec2f,
           @location(3) joints: vec4u, @location(4) weights: vec4f) -> PatchVertex {
    var local = vec4f(position, 1.0);
    var posed = vec4f(0.0);
    var total = 0.0;
    let count = u32(patchFrame.surfaceParams.y);
    for (var i = 0u; i < 4u; i++) {
        if (weights[i] <= 0.0 || joints[i] >= count) { continue; }
        posed += weights[i] * (bones[joints[i]] * local);
        total += weights[i];
    }
    if (total > 1e-8) { local = posed / total; }
    let world = patchFrame.model * local;
    var result: PatchVertex;
    result.pos = patchFrame.viewProj * world;
    result.pos.y = -result.pos.y;
    result.uv = uv;
    result.worldPos = world.xyz;
    return result;
}
)wgsl";

inline const char *kDecalFragWgsl = R"wgsl(
/** @brief DecalUniforms public API. */
struct DecalUniforms {
    invViewProj: mat4x4f,
    invModel: mat4x4f,
    modelR0: vec4f,
    modelR1: vec4f,
    modelR2: vec4f,
    uvRect: vec4f,
    fadeParams: vec4f,
    extraParams: vec4f,
    surfaceParams: vec4f,
    texel: vec4f,
};
/** @brief DecalOut public API. */
struct DecalOut {
    @location(0) albedo: vec4f,
    @location(1) normal: vec4f,
    @location(2) params: vec4f,
};
@group(0) @binding(0) var<uniform> u: DecalUniforms;
@group(0) @binding(1) var decalAlbedo: texture_2d<f32>;
@group(0) @binding(2) var decalNormal: texture_2d<f32>;
@group(0) @binding(3) var decalParams: texture_2d<f32>;
@group(0) @binding(4) var hwDepth: texture_depth_2d;
@group(0) @binding(5) var gbNormal: texture_2d<f32>;
@group(0) @binding(6) var mainSamp: sampler;
@group(0) @binding(7) var gbEmissive: texture_2d<f32>;

/** @brief Sample atlas. */
fn sampleAtlas(tex: texture_2d<f32>, localUV: vec2f) -> vec4f {
    let atl = u.uvRect.xy + clamp(localUV, vec2f(0.0), vec2f(1.0)) * u.uvRect.zw;
    /** @brief Texture sample. */
    return textureSample(tex, mainSamp, atl);
}

fn projectionUV(localUV: vec2f, wrapMode: i32) -> vec2f {
    if (wrapMode == 2) { return fract(localUV); }
    if (wrapMode == 1) { return vec2f(fract(localUV.x), clamp(localUV.y, 0.0, 1.0)); }
    return clamp(localUV, vec2f(0.0), vec2f(1.0));
}

fn sampleHeight(localUV: vec2f, wrapMode: i32) -> f32 {
    let atl = u.uvRect.xy + projectionUV(localUV, wrapMode) * u.uvRect.zw;
    return textureSampleLevel(decalParams, mainSamp, atl, 0.0).a;
}

fn parallaxUV(baseUV: vec2f, viewTS: vec3f, wrapMode: i32) -> vec2f {
    let scale = u.surfaceParams.x;
    if (scale <= 0.0) { return baseUV; }
    let minLayers = clamp(u.surfaceParams.y, 1.0, 64.0);
    let maxLayers = clamp(u.surfaceParams.z, minLayers, 64.0);
    let layers = mix(maxLayers, minLayers, clamp(abs(viewTS.z), 0.0, 1.0));
    let layerDepth = 1.0 / layers;
    let delta = (viewTS.xy / max(abs(viewTS.z), 0.08)) * scale / layers;
    var currentUV = baseUV;
    var currentDepth = 0.0;
    for (var index = 0; index < 64; index = index + 1) {
        let surfaceDepth = 1.0 - sampleHeight(currentUV, wrapMode);
        if (currentDepth >= surfaceDepth || f32(index) >= layers) { break; }
        currentUV = currentUV - delta;
        currentDepth = currentDepth + layerDepth;
    }
    return currentUV;
}

fn worldNormalFromLocalBasis(normalToWorld: mat3x3f, packed: vec4f, tangentLocal: vec3f,
                             bitangentLocal: vec3f, normalLocal: vec3f) -> vec3f {
    let model3 = mat3x3f(u.modelR0.xyz, u.modelR1.xyz, u.modelR2.xyz);
    let normalWorld = normalize(normalToWorld * normalLocal);
    var tangentWorld = normalize(model3 * tangentLocal);
    tangentWorld = normalize(tangentWorld - normalWorld * dot(normalWorld, tangentWorld));
    var bitangentWorld = model3 * bitangentLocal;
    bitangentWorld = normalize(bitangentWorld - tangentWorld * dot(tangentWorld, bitangentWorld));
    if (dot(cross(tangentLocal, bitangentLocal), normalLocal) < 0.0) {
        bitangentWorld = -bitangentWorld;
    }
    let tangentNormal = packed.xyz * 2.0 - 1.0;
    return normalize(tangentWorld * tangentNormal.x + bitangentWorld * tangentNormal.y +
                     normalWorld * tangentNormal.z);
}

fn worldNormalFromWorldBasis(packed: vec4f, tangentWorld: vec3f, bitangentWorld: vec3f,
                             normalWorld: vec3f) -> vec3f {
    let tangentNormal = packed.xyz * 2.0 - 1.0;
    return normalize(tangentWorld * tangentNormal.x + bitangentWorld * tangentNormal.y +
                     normalWorld * tangentNormal.z);
}

fn edgeMask2(coordinates: vec2f) -> f32 {
    let width = clamp(u.surfaceParams.w, 0.0, 0.49);
    if (width <= 0.0) { return 1.0; }
    let edge = smoothstep(vec2f(0.0), vec2f(width), coordinates) *
               smoothstep(vec2f(1.0), vec2f(1.0 - width), coordinates);
    return edge.x * edge.y;
}

fn edgeMask3(coordinates: vec3f) -> f32 {
    let width = clamp(u.surfaceParams.w, 0.0, 0.49);
    if (width <= 0.0) { return 1.0; }
    let edge = smoothstep(vec3f(0.0), vec3f(width), coordinates) *
               smoothstep(vec3f(1.0), vec3f(1.0 - width), coordinates);
    return edge.x * edge.y * edge.z;
}

fn matchesDecalReceiver(pixel: vec2i) -> bool {
    let selection = u32(u.extraParams.y);
    let receiver = (selection >> 1u) & 0xfffu;
    let layerMask = selection >> 13u;
    let encoded = pack2x16float(vec2f(textureLoad(gbEmissive, pixel, 0).a, 0.0));
    let metadata = max(encoded, 0x400u) - 0x400u;
    let layer = metadata % 9u;
    return layer < 8u && (layerMask & (1u << layer)) != 0u &&
           (receiver == 0u || metadata / 9u == receiver);
}

@fragment
/** @brief Fs main. */
fn fs_main(@builtin(position) pos: vec4f) -> DecalOut {
    let uv = pos.xy * u.texel.xy;
    let texelPos = vec2<i32>(pos.xy);
    let ndcZ = textureLoad(hwDepth, texelPos, 0);
    if (ndcZ <= 0.0 || ndcZ >= 1.0) { discard; }
    if (!matchesDecalReceiver(texelPos)) { discard; }

    let clip = vec4f(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0, ndcZ, 1.0);
    let wp = u.invViewProj * clip;
    let worldPos = wp.xyz / max(abs(wp.w), 1e-6);
    let lp = u.invModel * vec4f(worldPos, 1.0);
    let local = lp.xyz / max(abs(lp.w), 1e-6);
    if (any(abs(local) > vec3f(0.5))) { discard; }

    let surfaceN = textureLoad(gbNormal, texelPos, 0).xyz * 2.0 - 1.0;
    let invR = mat3x3f(u.invModel[0].xyz, u.invModel[1].xyz, u.invModel[2].xyz);
    let normalToWorld = transpose(invR);
    let decalFwd = normalize(normalToWorld[2]);
    let projectionMode = i32(u.extraParams.z + 0.5);
    let useTriplanar = projectionMode == 1;
    let useSpherical = projectionMode == 2;
    let useWorld = projectionMode == 3;
    let facing = dot(surfaceN, decalFwd);
    if (useSpherical || useTriplanar || useWorld) {
        if (facing < -0.05) { discard; }
    } else if (facing < 0.1) {
        discard;
    }

    var alb: vec4f;
    var nrm: vec4f;
    var prm: vec4f;
    var edgeFade: f32;
    let nearClip = vec4f(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0, 0.0, 1.0);
    let nearWorld = u.invViewProj * nearClip;
    let nearPos = nearWorld.xyz / max(abs(nearWorld.w), 1e-6);
    let viewWorld = normalize(nearPos - worldPos);
    let viewLocal = normalize(invR * viewWorld);

    if (!useTriplanar && !useSpherical && !useWorld) {
        let decalUV = parallaxUV(local.xy + 0.5, viewLocal, 0);
        if (any(decalUV < vec2f(0.0)) || any(decalUV > vec2f(1.0))) { discard; }
        alb = sampleAtlas(decalAlbedo, decalUV);
        let sampledNormal = sampleAtlas(decalNormal, decalUV);
        let normalWorld = worldNormalFromLocalBasis(normalToWorld, sampledNormal, vec3f(1.0, 0.0, 0.0),
                                                    vec3f(0.0, 1.0, 0.0), vec3f(0.0, 0.0, 1.0));
        nrm = vec4f(normalWorld * 0.5 + 0.5, sampledNormal.a);
        prm = sampleAtlas(decalParams, decalUV);
        edgeFade = edgeMask2(decalUV);
    } else if (useTriplanar) {
        let model3 = mat3x3f(u.modelR0.xyz, u.modelR1.xyz, u.modelR2.xyz);
        let nLocal = normalize(transpose(model3) * surfaceN);
        let sharpness = max(u.extraParams.w, 1.0);
        var w = pow(abs(nLocal), vec3f(sharpness));
        w = w / max(w.x + w.y + w.z, 1e-5);

        let uvYZ = parallaxUV(local.yz + 0.5, vec3f(viewLocal.yz, viewLocal.x), 0);
        let uvXZ = parallaxUV(local.xz + 0.5, vec3f(viewLocal.xz, viewLocal.y), 0);
        let uvXY = parallaxUV(local.xy + 0.5, viewLocal, 0);
        alb = sampleAtlas(decalAlbedo, uvYZ) * w.x +
              /** @brief Sample atlas. */
              sampleAtlas(decalAlbedo, uvXZ) * w.y +
              /** @brief Sample atlas. */
              sampleAtlas(decalAlbedo, uvXY) * w.z;
        let nrmX = sampleAtlas(decalNormal, uvYZ);
        let nrmY = sampleAtlas(decalNormal, uvXZ);
        let nrmZ = sampleAtlas(decalNormal, uvXY);
        let sx = select(1.0, -1.0, nLocal.x < 0.0);
        let sy = select(1.0, -1.0, nLocal.y < 0.0);
        let sz = select(1.0, -1.0, nLocal.z < 0.0);
        let blendedNormal =
            worldNormalFromLocalBasis(normalToWorld, nrmX, vec3f(0.0, 1.0, 0.0), vec3f(0.0, 0.0, sx), vec3f(sx, 0.0, 0.0)) * w.x +
            worldNormalFromLocalBasis(normalToWorld, nrmY, vec3f(1.0, 0.0, 0.0), vec3f(0.0, 0.0, -sy), vec3f(0.0, sy, 0.0)) * w.y +
            worldNormalFromLocalBasis(normalToWorld, nrmZ, vec3f(1.0, 0.0, 0.0), vec3f(0.0, sz, 0.0), vec3f(0.0, 0.0, sz)) * w.z;
        nrm = vec4f(normalize(blendedNormal) * 0.5 + 0.5,
                    nrmX.a * w.x + nrmY.a * w.y + nrmZ.a * w.z);
        prm = sampleAtlas(decalParams, uvYZ) * w.x +
              /** @brief Sample atlas. */
              sampleAtlas(decalParams, uvXZ) * w.y +
              /** @brief Sample atlas. */
              sampleAtlas(decalParams, uvXY) * w.z;

        let t = local + 0.5;
        edgeFade = edgeMask3(t);
    } else if (useWorld) {
        let sharpness = max(u.extraParams.w, 1.0);
        var w = pow(abs(normalize(surfaceN)), vec3f(sharpness));
        w = w / max(w.x + w.y + w.z, 1e-5);
        let worldScale = 1.0;
        let uvYZ = fract(parallaxUV(fract(worldPos.yz * worldScale), vec3f(viewWorld.yz, viewWorld.x), 2));
        let uvXZ = fract(parallaxUV(fract(worldPos.xz * worldScale), vec3f(viewWorld.xz, viewWorld.y), 2));
        let uvXY = fract(parallaxUV(fract(worldPos.xy * worldScale), viewWorld, 2));
        alb = sampleAtlas(decalAlbedo, uvYZ) * w.x +
              sampleAtlas(decalAlbedo, uvXZ) * w.y +
              sampleAtlas(decalAlbedo, uvXY) * w.z;
        let nrmX = sampleAtlas(decalNormal, uvYZ);
        let nrmY = sampleAtlas(decalNormal, uvXZ);
        let nrmZ = sampleAtlas(decalNormal, uvXY);
        let sx = select(1.0, -1.0, surfaceN.x < 0.0);
        let sy = select(1.0, -1.0, surfaceN.y < 0.0);
        let sz = select(1.0, -1.0, surfaceN.z < 0.0);
        let blendedNormal =
            worldNormalFromWorldBasis(nrmX, vec3f(0.0, 1.0, 0.0), vec3f(0.0, 0.0, sx), vec3f(sx, 0.0, 0.0)) * w.x +
            worldNormalFromWorldBasis(nrmY, vec3f(1.0, 0.0, 0.0), vec3f(0.0, 0.0, -sy), vec3f(0.0, sy, 0.0)) * w.y +
            worldNormalFromWorldBasis(nrmZ, vec3f(1.0, 0.0, 0.0), vec3f(0.0, sz, 0.0), vec3f(0.0, 0.0, sz)) * w.z;
        nrm = vec4f(normalize(blendedNormal) * 0.5 + 0.5,
                    nrmX.a * w.x + nrmY.a * w.y + nrmZ.a * w.z);
        prm = sampleAtlas(decalParams, uvYZ) * w.x +
              sampleAtlas(decalParams, uvXZ) * w.y +
              sampleAtlas(decalParams, uvXY) * w.z;
        let t = local + 0.5;
        edgeFade = edgeMask3(t);
    } else {
        let direction = normalize(local + vec3f(1e-7));
        let invPi = 0.31830988618;
        var decalUV = vec2f(atan2(direction.x, direction.z) * (0.5 * invPi) + 0.5,
                            asin(clamp(direction.y, -1.0, 1.0)) * invPi + 0.5);
        let tangent = normalize(vec3f(direction.z, 0.0, -direction.x) + vec3f(1e-7));
        let bitangent = normalize(cross(direction, tangent));
        let sphericalView = vec3f(dot(viewLocal, tangent), dot(viewLocal, bitangent),
                                  dot(viewLocal, direction));
        decalUV = parallaxUV(decalUV, sphericalView, 1);
        decalUV.x = fract(decalUV.x);
        if (decalUV.y < 0.0 || decalUV.y > 1.0) { discard; }
        alb = sampleAtlas(decalAlbedo, decalUV);
        let sampledNormal = sampleAtlas(decalNormal, decalUV);
        let normalWorld = worldNormalFromLocalBasis(normalToWorld, sampledNormal, tangent, bitangent, direction);
        nrm = vec4f(normalWorld * 0.5 + 0.5, sampledNormal.a);
        prm = sampleAtlas(decalParams, decalUV);
        let t = local + 0.5;
        edgeFade = edgeMask3(t);
    }

    var coverage = alb.a * clamp(u.fadeParams.x, 0.0, 1.0) * edgeFade;
    if (coverage <= 0.001) { discard; }

    var out: DecalOut;
    out.albedo = vec4f(alb.rgb, coverage);
    out.normal = vec4f(nrm.rgb * step(0.001, u.fadeParams.y),
                       /** @brief Clamp. */
                       coverage * clamp(u.fadeParams.y, 0.0, 1.0));
    out.params = vec4f(prm.r * clamp(u.fadeParams.z, 0.0, 1.0),
                       prm.g * clamp(u.fadeParams.w, 0.0, 1.0),
                       prm.b * clamp(u.extraParams.x, 0.0, 1.0), coverage);
    return out;
}
@fragment
fn fs_mesh(@builtin(position) pos: vec4f, @location(0) patchUv: vec2f,
           @location(1) worldPos: vec3f) -> DecalOut {
    let uv = u.uvRect.xy + clamp(patchUv, vec2f(0.0), vec2f(1.0)) * u.uvRect.zw;
    let dx = dpdx(uv);
    let dy = dpdy(uv);
    let worldDx = dpdx(worldPos);
    let worldDy = dpdy(worldPos);
    let pixel = vec2i(pos.xy);
    let depth = textureLoad(hwDepth, pixel, 0);
    if (depth <= 0.0 || depth >= 1.0 || abs(pos.z - depth) > u.surfaceParams.x ||
        !matchesDecalReceiver(pixel)) { discard; }

    let alb = textureSampleGrad(decalAlbedo, mainSamp, uv, dx, dy);
    let coverage = alb.a * clamp(u.fadeParams.x, 0.0, 1.0);
    if (coverage <= 0.001) { discard; }
    let mapped = textureSampleGrad(decalNormal, mainSamp, uv, dx, dy).rgb * 2.0 - 1.0;
    var n = normalize(textureLoad(gbNormal, pixel, 0).rgb * 2.0 - 1.0);
    let determinant = dx.x * dy.y - dx.y * dy.x;
    if (abs(determinant) > 1e-9) {
        var tangent = (worldDx * dy.y - worldDy * dx.y) / determinant;
        tangent -= n * dot(n, tangent);
        if (dot(tangent, tangent) > 1e-9) {
            tangent = normalize(tangent);
            let across = cross(n, tangent);
            let bitangent = (worldDy * dx.x - worldDx * dy.x) / determinant;
            let signY = select(1.0, -1.0, dot(bitangent, across) < 0.0);
            n = normalize(tangent * mapped.x + across * mapped.y * signY + n * mapped.z);
        }
    }
    let params = textureSampleGrad(decalParams, mainSamp, uv, dx, dy);
    var out: DecalOut;
    out.albedo = vec4f(alb.rgb, coverage);
    out.normal = vec4f(n * 0.5 + 0.5, coverage * clamp(u.fadeParams.y, 0.0, 1.0));
    out.params = vec4f(params.rgb * clamp(vec3f(u.fadeParams.zw, u.extraParams.x), vec3f(0.0), vec3f(1.0)),
                       coverage);
    return out;
}
)wgsl";

// ---- SSAO (G-buffer depth based, cheap screen-space) -----------------------
inline const char *kSSAOFragWgsl = R"wgsl(
/** @brief VSOut public API. */
struct VSOut {
    @builtin(position) pos: vec4f,
    @location(1) uv: vec2f,
};
/** @brief AOUniforms public API. */
struct AOUniforms {
    params: vec4f,    // x = radius (UV offset scale), y = power, z = nearZ (hw), w = farZ (hw)
    intensity: f32,   // 0 = off
    invScale: f32,    // AO target size / depth size (0.5 = half-res AO)
    _pad: f32,
};
@group(0) @binding(0) var<uniform> ubo: AOUniforms;
@group(0) @binding(1) var depthTex: texture_depth_2d;
@group(0) @binding(2) var samp: sampler;

/** @brief Hash 12. */
fn hash12(p: vec2f) -> f32 {
    /** @brief Fract. */
    return fract(sin(dot(p, vec2f(127.1, 311.7))) * 43758.5453);
}

/** @brief Linearize depth. */
fn linearizeDepth(z: f32) -> f32 {
    let nearZ = ubo.params.z;
    let farZ = ubo.params.w;
    return nearZ * farZ / max(farZ - z * (farZ - nearZ), 1e-6);
}

@fragment
/** @brief Fs main. */
fn fs_main(in: VSOut) -> @location(0) vec4f {
    let dims = vec2f(textureDimensions(depthTex));
    // AO runs at half resolution; the upsampled bilinear fetch in the mesh
    // pass acts as a cheap 2x2 blur, which removes the per-pixel grain.
    let uv = (in.pos.xy + vec2f(0.5)) / (dims * ubo.invScale);
    // Hardware depth (Depth32Float, NDC z in [0,1], 0 = near, 1 = far) —
    // linearized to world units so the occlusion delta is not crushed by
    // perspective (hw depth deltas near the far plane are ~1e-4).
    let rawZ = textureLoad(depthTex, vec2<i32>(uv * dims), 0);
    let centerDepth = linearizeDepth(rawZ);
    let nearZ = ubo.params.z;
    let farZ = ubo.params.w;
    if (centerDepth >= farZ * 0.99 || centerDepth <= nearZ * 1.02) {
        /** @brief Vec 4 f. */
        return vec4f(1.0, 1.0, 1.0, 1.0);
    }
    // Screen radius scales with the compressed depth: near surfaces span more
    // pixels for the same world-space radius.
    let rad = ubo.params.x / (rawZ + 0.05);
    var occ = 0.0;
    for (var i = 0; i < 12; i = i + 1) {
        let f = (f32(i) + 0.5) / 12.0;
        let ang = 6.2831853 * f + hash12(uv * 311.7 + vec2f(f32(i), 0.0)) * 0.9;
        let r = rad * (0.25 + 0.75 * f);
        let sampleUV = clamp(uv + vec2f(cos(ang), sin(ang)) * r, vec2f(0.001), vec2f(0.999));
        let sampleDepth = linearizeDepth(textureLoad(depthTex, vec2<i32>(sampleUV * dims), 0));
        if (sampleDepth >= farZ * 0.99) { continue; }
        // The sample is occluded when it is closer than the center surface
        // (positive diff in world units); smoothstep softens the hard cutoff
        // that turned tiny depth deltas into per-pixel speckle.
        let diff = centerDepth - sampleDepth;
        let delta = diff / max(centerDepth, 1e-4);
        occ += smoothstep(0.0, 0.4, delta * 35.0);
    }
    let ao = pow(clamp(1.0 - occ / 12.0, 0.0, 1.0), ubo.params.y);
    /** @brief Vec 4 f. */
    return vec4f(vec3f(mix(1.0, ao, ubo.intensity)), 1.0);
}
)wgsl";

// ---- Voxel rect --------------------------------------------------------------
inline const char *kVoxelRectVertWgsl = R"wgsl(
/** @brief VSIn public API. */
struct VSIn {
    @location(0) corner: vec2f,
    @location(1) packed: u32,
    @location(2) aoWord: u32,
};
/** @brief PC public API. */
struct PC {
    viewProj: mat4x4f,
    chunkOrigin: vec4f,
    atlasInfo: vec4f,
    tint: vec4f,
};
/** @brief VSOut public API. */
struct VSOut {
    @builtin(position) pos: vec4f,
    @location(0) uv: vec2f,
    @location(1) tint: vec4f,
    @location(2) vAO: f32,
    @location(3) @interpolate(flat) atlasBase: vec2f,
    @location(4) @interpolate(flat) tileScale: f32,
};
@group(0) @binding(0) var<uniform> pc: PC;
@vertex
/** @brief Vs main. */
fn vs_main(in: VSIn) -> VSOut {
    var out: VSOut;
    // packed: x(5) y(5) z(5) w(5) h(5) tex(7)
    let px = f32(in.packed & 31u);
    let py = f32((in.packed >> 5u) & 31u);
    let pz = f32((in.packed >> 10u) & 31u);
    let w = f32((in.packed >> 15u) & 31u) + 1.0;
    let h = f32((in.packed >> 20u) & 31u) + 1.0;
    let tex = f32((in.packed >> 25u) & 127u);
    // Per-instance AO word: 2 bits per corner (0..3), Vulkan corner order.
    let ao0 = in.aoWord & 3u;
    let ao1 = (in.aoWord >> 2u) & 3u;
    let ao2 = (in.aoWord >> 4u) & 3u;
    let ao3 = (in.aoWord >> 6u) & 3u;
    let aoTop = select(ao1, ao0, in.corner.x < 0.5);
    let aoBot = select(ao2, ao3, in.corner.x < 0.5);
    let ao = select(aoBot, aoTop, in.corner.y < 0.5);
    var world: vec3f = pc.chunkOrigin.xyz + vec3f(px, py, pz);
    let face = i32(pc.chunkOrigin.w + 0.5);
    var u: f32 = in.corner.x;
    var v: f32 = in.corner.y;
    if (face == 0) { world += vec3f(1.0, v * h, u * w); }
    else if (face == 1) { world += vec3f(0.0, v * h, (1.0 - u) * w); }
    else if (face == 2) { world += vec3f(u * w, 1.0, v * h); }
    else if (face == 3) { world += vec3f(u * w, 0.0, (1.0 - v) * h); }
    else if (face == 4) { world += vec3f((1.0 - u) * w, v * h, 1.0); }
    else { world += vec3f(u * w, v * h, 0.0); }
    out.pos = pc.viewProj * vec4f(world, 1.0);
    // WebGPU NDC is Y-up; mirror the Vulkan-convention clip Y.
    out.pos.y = -out.pos.y;
    let tiles = max(pc.atlasInfo.x, 1.0);
    let tw = 1.0 / tiles;
    let col = tex - floor(tex / tiles) * tiles;
    let row = floor(tex / tiles);
    out.uv = in.corner * vec2f(w, h);
    out.atlasBase = vec2f(col, row);
    out.tileScale = tw;
    out.tint = pc.tint;
    out.vAO = f32(ao) / 3.0;
    return out;
}
)wgsl";

inline const char *kVoxelRectFragWgsl = R"wgsl(
/** @brief FSIn public API. */
struct FSIn {
    @location(0) uv: vec2f,
    @location(1) tint: vec4f,
    @location(2) vAO: f32,
    @location(3) @interpolate(flat) atlasBase: vec2f,
    @location(4) @interpolate(flat) tileScale: f32,
};
@group(0) @binding(1) var atlas: texture_2d<f32>;
@group(0) @binding(2) var atlasSamp: sampler;
@fragment
/** @brief Fs main. */
fn fs_main(in: FSIn) -> @location(0) vec4f {
    // Vertex ambient occlusion (0..1): darkens corners near other voxels.
    let aoShade = 0.35 + 0.65 * in.vAO;
    let atlasUV = (in.atlasBase + fract(in.uv)) * in.tileScale;
    let dx = dpdx(in.uv) * in.tileScale;
    let dy = dpdy(in.uv) * in.tileScale;
    /** @brief Texture sample grad. */
    return textureSampleGrad(atlas, atlasSamp, atlasUV, dx, dy) * in.tint * aoShade;
}
)wgsl";

// ---- Hybrid clustered deferred lighting (Phase D WebGPU parity) ------------
/** @brief Immutable deferred-lighting vertex WGSL. @borrowed Static storage; valid for the process lifetime. */
inline const char* kDeferredLightingVertWgsl = R"wgsl(
/** @brief VSOut public API. */
struct VSOut {
    @builtin(position) pos: vec4f,
};
@vertex
/** @brief Vs main. */
fn vs_main(@builtin(vertex_index) vid: u32) -> VSOut {
    // Fullscreen triangle in WebGPU NDC (Y-up).
    var p = vec2f(f32((vid << 1u) & 2u), f32(vid & 2u));
    var out: VSOut;
    out.pos = vec4f(p * 2.0 - 1.0, 0.0, 1.0);
    return out;
}
)wgsl";

/**
 * @brief Immutable clustered deferred lighting fragment WGSL (core metallic-roughness
 * PBR + CSM + clustered points; mirrors Vulkan deferred_lighting.frag).
 * @borrowed Static storage; valid for the process lifetime.
 */
inline const char *kDeferredLightingFragWgsl = R"wgsl(
/** @brief Light3D public API. */
struct Light3D {
    posRadius: vec4f,
    color: vec4f,
    spot: vec4f,
};
/** @brief DeferredFrame public API. */
struct DeferredFrame {
    invViewProj: mat4x4f,
    view: mat4x4f,
    lightDir: vec4f,
    lightColor: vec4f,
    cameraPos: vec4f,
    ambient: vec4f,
    gridInfo: vec4f,
    clipInfo: vec4f,
};
/** @brief ShadowFrame public API. */
struct ShadowFrame {
    lightVP: array<mat4x4f, 3>,
    splits: vec4f,
    bias: vec4f,
    cascadeBias: vec4f,
    cascadeTexel: vec4f,
    cascadeUvScale: vec4f,
    localVP: array<mat4x4f, 4>,
    localSlot01: vec4f,
    localSlot23: vec4f,
    localBias: vec4f,
    localMeta: vec4f,
};
/** @brief FSIn public API. */
struct FSIn {
    @builtin(position) fragCoord: vec4f,
};
/** @brief FSOut public API. */
struct FSOut {
    @location(0) color: vec4f,
    @builtin(frag_depth) depth: f32,
};

@group(0) @binding(0) var<uniform> ubo: DeferredFrame;
@group(0) @binding(1) var gbNormal: texture_2d<f32>;
@group(0) @binding(2) var gbDepthColor: texture_2d<f32>;
@group(0) @binding(3) var gbAlbedo: texture_2d<f32>;
@group(0) @binding(4) var gbPbrParams: texture_2d<f32>;
@group(0) @binding(5) var gbEmissive: texture_2d<f32>;
@group(0) @binding(6) var gbHwDepth: texture_depth_2d;
@group(0) @binding(7) var<storage, read> lights: array<Light3D>;
@group(0) @binding(8) var<storage, read> clusters: array<vec2u>;
@group(0) @binding(9) var<storage, read> lightIndices: array<u32>;
@group(0) @binding(10) var<uniform> shadow: ShadowFrame;
@group(0) @binding(11) var shadowMap: texture_depth_2d_array;
@group(0) @binding(12) var nearestSamp: sampler;
@group(0) @binding(13) var shadowSamp: sampler_comparison;
@group(0) @binding(14) var decalAlbedoLayer: texture_2d<f32>;
@group(0) @binding(15) var decalNormalLayer: texture_2d<f32>;
@group(0) @binding(16) var decalParamsLayer: texture_2d<f32>;

const PI: f32 = 3.14159265359;

/** @brief Dist ggx. */
fn distGGX(n: vec3f, h: vec3f, rough: f32) -> f32 {
    let a = max(rough * rough, 0.002);
    let a2 = a * a;
    let ndh = max(dot(n, h), 0.0);
    let denom = (ndh * ndh * (a2 - 1.0) + 1.0);
    return a2 / max(PI * denom * denom, 1e-4);
}
/** @brief Geom schlick. */
fn geomSchlick(ndv: f32, rough: f32) -> f32 {
    let r = rough + 1.0;
    let k = (r * r) / 8.0;
    return ndv / max(ndv * (1.0 - k) + k, 1e-4);
}
/** @brief Geom smith. */
fn geomSmith(n: vec3f, v: vec3f, l: vec3f, rough: f32) -> f32 {
    /** @brief Geom schlick. */
    return geomSchlick(max(dot(n, v), 0.0), rough) * geomSchlick(max(dot(n, l), 0.0), rough);
}
/** @brief Fresnel schlick. */
fn fresnelSchlick(cosT: f32, f0: vec3f) -> vec3f {
    return f0 + (1.0 - f0) * pow(clamp(1.0 - cosT, 0.0, 1.0), 5.0);
}
/** @brief Shade light. */
fn shadeLight(n: vec3f, v: vec3f, l: vec3f, rad: vec3f, albedo: vec3f, metallic: f32,
              rough: f32, specularFactor: f32) -> vec3f {
    let ndl = max(dot(n, l), 0.0);
    let diffuse = mix(ndl, ndl * 0.5 + 0.5, 0.25);
    let h = normalize(v + l);
    let f0 = mix(vec3f(0.04 * specularFactor), albedo, metallic);
    let ndf = distGGX(n, h, rough);
    let g = geomSmith(n, v, l, rough);
    let f = fresnelSchlick(max(dot(h, v), 0.0), f0);
    let spec = (ndf * g * f) / max(4.0 * max(dot(n, v), 0.0) * max(ndl, 0.001), 1e-3);
    let kd = (vec3f(1.0) - f) * (1.0 - metallic);
    return (kd * albedo * diffuse + spec * ndl) * rad;
}
/** @brief Sample shadow cascade. */
fn sampleShadowCascade(worldPos: vec3f, cascade: i32, biasAmt: f32) -> f32 {
    let lightClip = shadow.lightVP[cascade] * vec4f(worldPos, 1.0);
    let ndc = lightClip.xyz / max(lightClip.w, 1e-6);
    let uv = ndc.xy * 0.5 + 0.5;
    let depth = ndc.z;
    if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0 || depth < 0.0 || depth > 1.0) {
        return 1.0;
    }
    var uvScale = shadow.cascadeUvScale.z;
    if (cascade == 0) { uvScale = shadow.cascadeUvScale.x; }
    else if (cascade == 1) { uvScale = shadow.cascadeUvScale.y; }
    uvScale = max(uvScale, 1e-4);
    /** @brief Texture sample compare. */
    return textureSampleCompareLevel(shadowMap, shadowSamp, uv * uvScale, cascade, depth - biasAmt);
}
/** @brief Sample shadow pcf. */
fn sampleShadowPCF(worldPos: vec3f, n: vec3f, viewDepth: f32, nDotL: f32) -> f32 {
    if (shadow.bias.y < 0.5 || shadow.bias.z < 0.5 || shadow.splits.w < 1e-4) {
        return 1.0;
    }
    var cascade = 2;
    if (viewDepth < shadow.splits.x) { cascade = 0; }
    else if (viewDepth < shadow.splits.y) { cascade = 1; }
    var b = select(shadow.cascadeBias.z,
                   /** @brief Select. */
                   select(shadow.cascadeBias.y, shadow.cascadeBias.x, cascade == 0),
                   cascade == 1);
    if (b < 1e-8) { b = shadow.bias.x; }
    b = b * mix(0.75, 1.0, clamp(nDotL, 0.0, 1.0));
    let tw = select(shadow.cascadeTexel.z,
                    /** @brief Select. */
                    select(shadow.cascadeTexel.y, shadow.cascadeTexel.x, cascade == 0),
                    cascade == 1);
    let p = worldPos + n * ((2.0 * max(tw, 1e-6)) / max(nDotL, 0.2));
    let vis = sampleShadowCascade(p, cascade, b);
    /** @brief Mix. */
    return mix(0.04, 1.0, mix(1.0, vis, clamp(shadow.splits.w, 0.0, 1.0)));
}
/** @brief Cluster index. */
fn clusterIndex(viewDepth: f32, fragCoord: vec4f) -> u32 {
    let tilesX = i32(ubo.gridInfo.x + 0.5);
    let tilesY = i32(ubo.gridInfo.y + 0.5);
    let slices = i32(ubo.gridInfo.z + 0.5);
    let nearZ = ubo.clipInfo.x;
    let farZ = max(ubo.clipInfo.y, nearZ + 1e-3);
    let screenW = max(ubo.clipInfo.z, 1.0);
    let screenH = max(ubo.clipInfo.w, 1.0);
    let tx = clamp(i32(floor(fragCoord.x / screenW * f32(tilesX))), 0, tilesX - 1);
    let ty = clamp(i32(floor(fragCoord.y / screenH * f32(tilesY))), 0, tilesY - 1);
    let depth = max(viewDepth, nearZ);
    let sz = clamp(i32(floor((depth - nearZ) / (farZ - nearZ) * f32(slices))), 0, slices - 1);
    /** @brief U 32. */
    return u32((sz * tilesY + ty) * tilesX + tx);
}

@fragment
/** @brief Fs main. */
fn fs_main(in: FSIn) -> FSOut {
    var out: FSOut;
    let screenW = max(ubo.clipInfo.z, 1.0);
    let screenH = max(ubo.clipInfo.w, 1.0);
    let uv = in.fragCoord.xy / vec2f(screenW, screenH);
    let dims = vec2i(textureDimensions(gbHwDepth));
    let px = clamp(vec2i(in.fragCoord.xy), vec2i(0), dims - vec2i(1));
    let hwZ = textureLoad(gbHwDepth, px, 0);
    if (hwZ >= 0.9999) {
        discard;
    }
    // invViewProj is the shared Vulkan-convention matrix. Undo rasterization
    // using Y-down coordinates; the vertex shader's WebGPU Y flip is not in it.
    let clip = vec4f(uv * 2.0 - 1.0, hwZ, 1.0);
    let worldH = ubo.invViewProj * clip;
    let worldPos = worldH.xyz / max(worldH.w, 1e-6);

    var n = normalize(textureSample(gbNormal, nearestSamp, uv).xyz * 2.0 - 1.0);
    var albedo = textureSample(gbAlbedo, nearestSamp, uv).rgb;
    let pbr = textureSample(gbPbrParams, nearestSamp, uv);
    var metallic = clamp(pbr.r, 0.0, 1.0);
    var roughness = clamp(pbr.g, 0.04, 1.0);
    let occlusion = clamp(pbr.b, 0.0, 1.0);
    let specularFactor = clamp(pbr.a, 0.0, 1.0);
    var emissive = textureSample(gbEmissive, nearestSamp, uv).rgb;

    var v = normalize(ubo.cameraPos.xyz - worldPos);
    if (dot(n, v) < 0.0) { n = -n; }

    let decalA = textureSampleLevel(decalAlbedoLayer, nearestSamp, uv, 0.0);
    let decalCoverage = clamp(decalA.a, 0.0, 1.0);
    if (decalCoverage > 0.001) {
        // DecalLayer alpha-over blending already weights RGB by coverage.
        albedo = albedo * (1.0 - decalCoverage) + decalA.rgb;
        let decalN = textureSampleLevel(decalNormalLayer, nearestSamp, uv, 0.0);
        let normalWeight = clamp(decalN.a, 0.0, 1.0);
        if (normalWeight > 0.001) {
            // Decode the accumulated, coverage-weighted world normal.
            let decalNormal = 2.0 * decalN.rgb - vec3f(normalWeight);
            let combinedNormal = n * (1.0 - normalWeight) + decalNormal;
            if (dot(combinedNormal, combinedNormal) > 1e-6) {
                n = normalize(combinedNormal);
            }
        }
        let decalP = textureSampleLevel(decalParamsLayer, nearestSamp, uv, 0.0);
        let paramsWeight = clamp(decalP.a, 0.0, 1.0);
        if (paramsWeight > 0.001) {
            roughness = mix(roughness, decalP.r, paramsWeight);
            metallic = mix(metallic, decalP.g, paramsWeight);
            emissive += decalA.rgb * decalP.b;
        }
    }

    let viewPos = (ubo.view * vec4f(worldPos, 1.0)).xyz;
    let viewDepth = max(-viewPos.z, 0.0);

    var lo = vec3f(0.0);
    if (ubo.lightDir.w > 0.5) {
        let l = normalize(ubo.lightDir.xyz);
        let nDotL = max(dot(n, l), 0.0);
        let shadowVis = sampleShadowPCF(worldPos, n, viewDepth, nDotL);
        lo = lo + shadeLight(n, v, l, ubo.lightColor.rgb, albedo, metallic, roughness, specularFactor) * shadowVis;
    }

    let ci = clusterIndex(viewDepth, in.fragCoord);
    let entry = clusters[ci];
    let count = min(entry.y, 32u);
    for (var i = 0u; i < count; i = i + 1u) {
        let li = lightIndices[entry.x + i];
        let light = lights[li];
        let toLight = light.posRadius.xyz - worldPos;
        let dist = length(toLight);
        let radius = max(light.posRadius.w, 1e-3);
        if (dist >= radius) { continue; }
        let l = toLight / max(dist, 1e-4);
        var atten = clamp(1.0 - dist / radius, 0.0, 1.0);
        atten = atten * atten;
        if (light.spot.w > 0.0) {
            let beamLen = length(light.spot.xyz);
            if (beamLen > 1e-6) {
                let cosTheta = dot(normalize(-l), light.spot.xyz / beamLen);
                atten = atten * clamp(cosTheta * light.spot.w + light.color.a, 0.0, 1.0);
                if (beamLen > 1.005) {
                    let si = i32(round((beamLen - 1.0) * 100.0)) - 1;
                    if (si >= 0 && si <= 3) {
                        let lc = shadow.localVP[si] * vec4f(worldPos, 1.0);
                        let ndc = lc.xyz / max(lc.w, 1e-4);
                        let uv = ndc.xy * 0.5 + 0.5;
                        let zref = ndc.z - shadow.localBias[si];
                        var vis = 1.0;
                        if (uv.x >= 0.0 && uv.x <= 1.0 && uv.y >= 0.0 && uv.y <= 1.0 && lc.w > 0.0) {
                            vis = textureSampleCompareLevel(shadowMap, shadowSamp, uv, 3 + si, zref);
                        }
                        atten = atten * mix(1.0 - shadow.splits.w, 1.0, vis);
                    }
                }
            } else {
                atten = 0.0;
            }
        }
        lo = lo + shadeLight(n, v, l, light.color.rgb * atten, albedo, metallic, roughness, specularFactor);
    }

    let hemi = clamp(n.y * 0.5 + 0.5, 0.0, 1.0);
    let skyIrr = ubo.ambient.rgb * 1.1 + ubo.lightColor.rgb * 0.12;
    let gndIrr = ubo.ambient.rgb * vec3f(0.72, 0.62, 0.52);
    let irr = mix(gndIrr, skyIrr, hemi);
    var ambient = albedo * irr * (1.0 - metallic) * occlusion;
    let wrap = max(dot(n, normalize(ubo.lightDir.xyz)) * 0.5 + 0.5, 0.0);
    ambient = ambient + albedo * ubo.lightColor.rgb * (wrap * wrap) * 0.06 * (1.0 - metallic) * occlusion;
    out.color = vec4f(ambient + lo + emissive, 1.0);
    out.depth = hwZ;
    return out;
}
)wgsl";

}  // namespace eve::graphics::webgpu
