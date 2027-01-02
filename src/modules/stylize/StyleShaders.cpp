#include "stylize/StyleShaders.h"

#include "stylize/EffectShaders.h"

#include "common/Exception.h"
#include "graphics/Graphics.h"
#include "graphics/Shader.h"
#include "graphics/shaders/mesh3d_toon_frag_spv.inc"
#include "graphics/shaders/mesh3d_toon_vert_spv.inc"
#include "stylize/shaders/StylizeWgsl.h"
#include "stylize/shaders/anime_mesh_frag_spv.inc"
#include "stylize/shaders/anime_mesh_wgsl.inc"
#include "stylize/shaders/cartoon_post_frag_spv.inc"
#include "stylize/shaders/impasto_mesh_frag_spv.inc"
#include "stylize/shaders/impasto_mesh_vert_spv.inc"
#include "stylize/shaders/impasto_mesh_wgsl.inc"
#include "stylize/shaders/ink_mesh_frag_spv.inc"
#include "stylize/shaders/ink_post_frag_spv.inc"
#include "stylize/shaders/pixel_post_frag_spv.inc"
#include "stylize/shaders/stylize_mesh_vert_spv.inc"
#include "stylize/shaders/watercolor_post_frag_spv.inc"
#include "stylize/shaders/xray_mesh_frag_spv.inc"
#include "stylize/shaders/ysa_mesh_frag_spv.inc"
#include "stylize/shaders/ysa_mesh_wgsl.inc"

#include <algorithm>
#include <array>
#include <cstddef>
#include <vector>

namespace eve::stylize {
namespace {

const std::array<StyleDefinition, 8> kStyles = {{
    {"cartoon", true, true, true, false, false, graphics::PostEffectStage::BeforeTonemap, 100},
    {"watercolor", true, false, true, false, false, graphics::PostEffectStage::AfterTonemap, 200},
    {"ink", true, true, true, false, false, graphics::PostEffectStage::BeforeTonemap, 110},
    {"pixel", true, false, true, false, false, graphics::PostEffectStage::AfterTonemap, 300},
    {"xray", false, true, false, true, false, graphics::PostEffectStage::AfterOpaque, 50},
    {"anime", false, true, false, false, false, graphics::PostEffectStage::AfterOpaque, 40},
    {"ysa", false, true, false, false, false, graphics::PostEffectStage::AfterOpaque, 40},
    {"impasto", false, true, false, false, false, graphics::PostEffectStage::AfterOpaque, 40},
}};

std::vector<uint32_t> copySpv(const uint32_t *data, size_t count) {
    return std::vector<uint32_t>(data, data + count);
}

// WebGPU (WGSL) X-ray mesh shaders. Must match the engine's mesh3d Frame UBO
// (group 0 binding 0, std140 = Mesh3DUBO) and shared bindings (main sampler 7,
// scene depth 9). X-ray params are packed into texBomb/parallax/clipInfo by the
// backend flush (see bindMeshUniforms("xray") ordering below).
const char *kXrayMeshVertWgsl = R"wgsl(
struct VSIn {
    @location(0) pos: vec3f,
    @location(1) normal: vec3f,
    @location(2) uv: vec2f,
};
struct Light3D {
    posRadius: vec4f,
    color: vec4f,
};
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
    view: mat4x4f,
    clipInfo: vec4f,
};
struct VSOut {
    @builtin(position) pos: vec4f,
    @location(0) vNormal: vec3f,
    @location(1) vUV: vec2f,
    @location(2) vTint: vec4f,
    @location(3) vWorldPos: vec3f,
    @location(4) vCameraPos: vec3f,
};
@group(0) @binding(0) var<uniform> ubo: Frame;
fn inverse3x3(m: mat3x3f) -> mat3x3f {
    let a = m[0].x; let b = m[1].x; let c = m[2].x;
    let d = m[0].y; let e = m[1].y; let f = m[2].y;
    let g = m[0].z; let h = m[1].z; let i = m[2].z;
    let det = a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g);
    return mat3x3f(
        vec3f((e * i - f * h) / det, (f * g - d * i) / det, (d * h - e * g) / det),
        vec3f((c * h - b * i) / det, (a * i - c * g) / det, (b * g - a * h) / det),
        vec3f((b * f - c * e) / det, (c * d - a * f) / det, (a * e - b * d) / det),
    );
}
@vertex
fn vs_main(in: VSIn) -> VSOut {
    var out: VSOut;
    out.pos = ubo.mvp * vec4f(in.pos, 1.0);
    let world = ubo.model * vec4f(in.pos, 1.0);
    out.vWorldPos = world.xyz;
    let nrm = transpose(inverse3x3(mat3x3f(ubo.model[0].xyz, ubo.model[1].xyz, ubo.model[2].xyz))) * in.normal;
    out.vNormal = normalize(nrm);
    out.vUV = in.uv;
    out.vTint = ubo.tint;
    out.vCameraPos = ubo.cameraPos.xyz;
    return out;
}
)wgsl";

const char *kXrayMeshFragWgsl = R"wgsl(
struct Light3D {
    posRadius: vec4f,
    color: vec4f,
};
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
    view: mat4x4f,
    clipInfo: vec4f,
};
struct FSIn {
    @location(0) vNormal: vec3f,
    @location(1) vUV: vec2f,
    @location(2) vTint: vec4f,
    @location(3) vWorldPos: vec3f,
    @location(4) vCameraPos: vec3f,
};
@group(0) @binding(0) var<uniform> ubo: Frame;
@group(0) @binding(7) var mainSamp: sampler;
@group(0) @binding(9) var sceneDepth: texture_depth_2d;

struct FSOut {
    @location(0) color: vec4f,
};

@fragment
fn fs_main(in: FSIn, @builtin(position) fragPos: vec4f) -> FSOut {
    let color = ubo.texBomb.xyz;
    let alpha = clamp(ubo.texBomb.w, 0.0, 1.0);
    let bias = max(ubo.parallax.x, 0.0);
    let screenW = max(ubo.parallax.y, 1.0);
    let screenH = max(ubo.parallax.z, 1.0);
    let rimStrength = clamp(ubo.parallax.w, 0.0, 1.0);
    let rimPower = max(ubo.clipInfo.z, 0.1);

    let uv = fragPos.xy / vec2f(screenW, screenH);
    let sceneZ = textureSampleLevel(sceneDepth, mainSamp, uv, 0.0);
    let charZ = fragPos.z;
    let occ = smoothstep(sceneZ, sceneZ + bias, charZ);
    if (occ < 0.5) {
        discard;
    }
    let N = normalize(in.vNormal);
    let V = normalize(in.vCameraPos - in.vWorldPos);
    let rim = pow(clamp(1.0 - max(dot(N, V), 0.0), 0.0, 1.0), rimPower);
    let edge = mix(1.0, rim, rimStrength);
    var out: FSOut;
    out.color = vec4f(color, alpha * edge * occ);
    return out;
}
)wgsl";

}  // namespace

const StyleDefinition *findStyleDefinition(const std::string &style) {
    const auto it = std::find_if(kStyles.begin(), kStyles.end(), [&](const StyleDefinition &def) {
        return style == def.id;
    });
    if (it != kStyles.end()) return &*it;
    return findEffectDefinition(style);
}

bool isKnownStyle(const std::string &style) { return findStyleDefinition(style) != nullptr; }

int styleCount() { return int(kStyles.size()) + effectStyleCount(); }

std::string styleIdAt(int index) {
    if (index < 0) return {};
    if (index < int(kStyles.size())) return kStyles[size_t(index)].id;
    return effectStyleIdAt(index - int(kStyles.size()));
}

bool styleSupports(const std::string &style, const std::string &feature) {
    const StyleDefinition *def = findStyleDefinition(style);
    if (!def) return false;
    if (feature == "post") return def->post;
    if (feature == "mesh") return def->mesh;
    if (feature == "cpu") return def->cpu;
    if (feature == "depth") return def->depth;
    if (feature == "normal") return def->normal;
    if (feature == "gbuffer") return def->depth || def->normal;
    return false;
}

namespace {
// Order is the shared GLSL/WGSL parameter ABI. Seed shader uniforms from this table.
const StyleParameterDesc kImpastoParams[] = {
    {"strokeScale", 0.65f, 0.1f, 32.0f},
    {"normalStrength", 0.88f, 0.0f, 3.0f},
    {"colorVariation", 0.32f, 0.0f, 0.8f},
    {"parallax", 0.06f, 0.0f, 0.15f},
    {"reflectionStrength", 0.78f, 0.0f, 2.0f},
    {"sdfShadowStrength", 0.0f, 0.0f, 1.0f},
    {"shadowR", 0.24f, 0.0f, 1.0f},
    {"shadowG", 0.18f, 0.0f, 1.0f},
    {"shadowB", 0.48f, 0.0f, 1.0f},
    {"rimStrength", 0.7f, 0.0f, 3.0f},
    {"rimErosion", 0.8f, 0.0f, 1.0f},
    {"packedBrush", 0.0f, 0.0f, 1.0f},
    {"layer", 0.0f, 0.0f, 3.0f},
    {"shellWidth", 0.045f, 0.0f, 0.2f},
    {"shellOffset", 0.0f, -0.2f, 0.2f},
    {"smoothNormalMode", 0.0f, 0.0f, 2.0f},
    {"occlusionStrength", 0.0f, 0.0f, 1.0f},
    {"occlusionRadius", 0.8f, 0.01f, 4.0f},
    {"sdfFloorY", 0.0f, -1000.0f, 1000.0f},
    {"sdfOwner", 0.0f, 0.0f, 4.0f},
    {"sdfSphereAX", 0.0f, -1000.0f, 1000.0f},
    {"sdfSphereAY", 0.0f, -1000.0f, 1000.0f},
    {"sdfSphereAZ", 0.0f, -1000.0f, 1000.0f},
    {"sdfSphereASize", 0.0f, 0.0f, 1000.0f},
    {"sdfSphereBX", 0.0f, -1000.0f, 1000.0f},
    {"sdfSphereBY", 0.0f, -1000.0f, 1000.0f},
    {"sdfSphereBZ", 0.0f, -1000.0f, 1000.0f},
    {"sdfSphereBSize", 0.0f, 0.0f, 1000.0f},
    {"sdfBoxX", 0.0f, -1000.0f, 1000.0f},
    {"sdfBoxY", 0.0f, -1000.0f, 1000.0f},
    {"sdfBoxZ", 0.0f, -1000.0f, 1000.0f},
    {"sdfBoxSize", 0.0f, 0.0f, 1000.0f},
};
const StyleParameterDesc kYsaParams[] = {
    {"lightMidpoint", 0.f, -1.f, 1.f},
    {"lightSmoothness", 0.1f, 0.00001f, 1.f},
    {"ambientR", 0.254717f, 0.f, 1.f},
    {"ambientG", 0.254717f, 0.f, 1.f},
    {"ambientB", 0.254717f, 0.f, 1.f},
    {"shadowPower", 0.5f, 0.f, 1.f},
    {"shadowSmoothness", 1.f, 0.00001f, 1.f},
    {"specularStrength", 0.f, 0.f, 4.f},
    {"specularMidpoint", 0.9f, -1.f, 1.f},
    {"specularSmoothness", 0.1f, 0.00001f, 1.f},
    {"specularR", 1.f, 0.f, 4.f},
    {"specularG", 1.f, 0.f, 4.f},
    {"specularB", 1.f, 0.f, 4.f},
    {"rimStrength", 0.f, 0.f, 4.f},
    {"rimMidpoint", 0.6f, 0.f, 1.f},
    {"rimSmoothness", 0.1f, 0.00001f, 1.f},
    {"rimDynamic", 0.5f, 0.f, 1.f},
    {"rimR", 1.f, 0.f, 4.f},
    {"rimG", 0.f, 0.f, 4.f},
    {"rimB", 0.f, 0.f, 4.f},
    {"alphaClip", 0.f, 0.f, 1.f},
    {"rimHideOnShadow", 1.f, 0.f, 1.f},
    {"linearLighting", 0.f, 0.f, 1.f},
};
const StyleParameterDesc kAnimeParams[] = {
    {"shadowThreshold", -0.08f, -1.f, 1.f},
    {"shadowSoftness", 0.035f, 0.001f, 0.5f},
    {"shadowStrength", 1.f, 0.f, 1.f},
    {"rimStrength", 0.19f, 0.f, 1.f},
    {"skin", 0.f, 0.f, 1.f},
    {"hair", 0.f, 0.f, 1.f},
    {"skinDetail", 1.f, 0.f, 1.f},
    {"specularStrength", 0.22f, 0.f, 1.f},
    {"specularPower", 32.f, 1.f, 128.f},
    {"shadowR", 0.64f, 0.f, 1.f},
    {"shadowG", 0.66f, 0.f, 1.f},
    {"shadowB", 0.79f, 0.f, 1.f},
    {"fillGradient", 0.08f, 0.f, 1.f},
    {"unlit", 0.f, 0.f, 1.f},
    {"surfaceSpecular", 0.f, 0.f, 1.f},
    {"castShadowStrength", 1.f, 0.f, 1.f},
};
const StyleParameterDesc kCartoonParams[] = {
    {"bands", 3.f, 1.f, 16.f},              {"outlineStrength", 1.15f, 0.f, 4.f},
    {"outlineThreshold", 0.12f, 0.f, 1.f},  {"posterize", 5.f, 1.f, 32.f},
    {"softEdge", 0.08f, 0.f, 1.f},          {"outlineWidth", 1.5f, 0.5f, 8.f},
    {"shadowLift", 0.12f, 0.f, 1.f},        {"rimPower", 2.8f, 0.1f, 16.f},
    {"rimStrength", 0.55f, 0.f, 2.f},
};
const StyleParameterDesc kWatercolorParams[] = {
    {"blurAmount", 2.4f, 0.f, 12.f},      {"edgeDarken", 2.f, 0.f, 5.f},
    {"paperStrength", 0.65f, 0.f, 1.f},   {"distortion", 0.85f, 0.f, 3.f},
    {"bleed", 0.62f, 0.f, 1.f},           {"saturation", 0.9f, 0.f, 2.f},
    {"granulation", 0.65f, 0.f, 1.f},
};
const StyleParameterDesc kInkParams[] = {
    {"inkContrast", 1.35f, 0.f, 4.f},    {"washLevels", 5.f, 1.f, 16.f},
    {"edgeThreshold", 0.18f, 0.f, 1.f}, {"diffusion", 3.5f, 0.f, 12.f},
    {"paperR", 0.96f, 0.f, 1.f},         {"paperG", 0.93f, 0.f, 1.f},
    {"paperB", 0.86f, 0.f, 1.f},         {"inkDensity", 0.75f, 0.f, 2.f},
    {"edgeStrength", 1.1f, 0.f, 4.f},    {"contrast", 1.25f, 0.f, 4.f},
    {"rimBoost", 0.65f, 0.f, 2.f},
};
const StyleParameterDesc kPixelParams[] = {
    {"pixelSize", 5.f, 1.f, 64.f},         {"paletteSteps", 6.f, 2.f, 32.f},
    {"ditherStrength", 0.18f, 0.f, 1.f},  {"toonBands", 3.f, 1.f, 16.f},
    {"sharpness", 1.f, 0.f, 2.f},          {"outline", 0.9f, 0.f, 4.f},
};
const StyleParameterDesc kXrayParams[] = {
    {"colorR", 1.f, 0.f, 1.f},          {"colorG", 0.62f, 0.f, 1.f},
    {"colorB", 0.12f, 0.f, 1.f},       {"bias", 0.0002f, 0.f, 0.02f},
    {"rimPower", 2.2f, 0.1f, 16.f},    {"rimStrength", 0.7f, 0.f, 2.f},
    {"alpha", 0.82f, 0.f, 1.f},
};

template <size_t N>
const StyleParameterDesc *paramAt(const StyleParameterDesc (&params)[N], int index) {
    return index < 0 || index >= int(N) ? nullptr : &params[size_t(index)];
}
}  // namespace

int styleParamCount(const std::string &style) {
    if (style == "impasto") return int(std::size(kImpastoParams));
    if (style == "ysa") return int(std::size(kYsaParams));
    if (style == "anime") return int(std::size(kAnimeParams));
    if (style == "cartoon") return int(sizeof(kCartoonParams) / sizeof(kCartoonParams[0]));
    if (style == "watercolor") return int(sizeof(kWatercolorParams) / sizeof(kWatercolorParams[0]));
    if (style == "ink") return int(sizeof(kInkParams) / sizeof(kInkParams[0]));
    if (style == "pixel") return int(sizeof(kPixelParams) / sizeof(kPixelParams[0]));
    if (style == "xray") return int(sizeof(kXrayParams) / sizeof(kXrayParams[0]));
    return effectParamCount(style);
}

std::string styleParamName(const std::string &style, int index) {
    const StyleParameterDesc *desc = styleParameterAt(style, index);
    return desc ? desc->id : std::string{};
}

const StyleParameterDesc *styleParameterAt(const std::string &style, int index) {
    if (style == "impasto") return paramAt(kImpastoParams, index);
    if (style == "ysa") return paramAt(kYsaParams, index);
    if (style == "anime") return paramAt(kAnimeParams, index);
    if (style == "cartoon") return paramAt(kCartoonParams, index);
    if (style == "watercolor") return paramAt(kWatercolorParams, index);
    if (style == "ink") return paramAt(kInkParams, index);
    if (style == "pixel") return paramAt(kPixelParams, index);
    if (style == "xray") return paramAt(kXrayParams, index);
    return effectParameterAt(style, index);
}

const StyleParameterDesc *findStyleParameter(const std::string &style, const std::string &name) {
    const int count = styleParamCount(style);
    for (int i = 0; i < count; ++i) {
        const StyleParameterDesc *desc = styleParameterAt(style, i);
        if (desc && name == desc->id) return desc;
    }
    return nullptr;
}

void bindPostUniforms(graphics::Shader *shader, const std::string &style) {
    if (!shader) throw eve::Exception("bindPostUniforms: null shader");

    if (isEffectStyle(style)) {
        bindEffectPostUniforms(shader, style);
        return;
    }

    if (style == "cartoon") {
        shader->declareFloat("bands");
        shader->declareFloat("outlineStrength");
        shader->declareFloat("outlineThreshold");
        shader->declareFloat("posterize");
        shader->declareFloat("texelW");
        shader->declareFloat("texelH");
        shader->declareFloat("time");
        shader->declareFloat("softEdge");
        shader->declareFloat("outlineWidth");
        shader->declareFloat("shadowLift");
        shader->sendFloat("bands", 3.f);
        shader->sendFloat("outlineStrength", 1.15f);
        shader->sendFloat("outlineThreshold", 0.12f);
        shader->sendFloat("posterize", 5.f);
        shader->sendFloat("texelW", 1.f / 256.f);
        shader->sendFloat("texelH", 1.f / 256.f);
        shader->sendFloat("time", 0.f);
        shader->sendFloat("softEdge", 0.08f);
        shader->sendFloat("outlineWidth", 1.5f);
        shader->sendFloat("shadowLift", 0.12f);
        return;
    }
    if (style == "watercolor") {
        shader->declareFloat("blurAmount");
        shader->declareFloat("edgeDarken");
        shader->declareFloat("paperStrength");
        shader->declareFloat("distortion");
        shader->declareFloat("bleed");
        shader->declareFloat("saturation");
        shader->declareFloat("texelW");
        shader->declareFloat("texelH");
        shader->declareFloat("time");
        shader->declareFloat("granulation");
        shader->sendFloat("blurAmount", 2.4f);
        shader->sendFloat("edgeDarken", 2.0f);
        shader->sendFloat("paperStrength", 0.65f);
        shader->sendFloat("distortion", 0.85f);
        shader->sendFloat("bleed", 0.62f);
        shader->sendFloat("saturation", 0.9f);
        shader->sendFloat("texelW", 1.f / 256.f);
        shader->sendFloat("texelH", 1.f / 256.f);
        shader->sendFloat("time", 0.f);
        shader->sendFloat("granulation", 0.65f);
        return;
    }
    if (style == "ink") {
        shader->declareFloat("inkContrast");
        shader->declareFloat("washLevels");
        shader->declareFloat("edgeThreshold");
        shader->declareFloat("diffusion");
        shader->declareFloat("paperR");
        shader->declareFloat("paperG");
        shader->declareFloat("paperB");
        shader->declareFloat("inkDensity");
        shader->declareFloat("texelW");
        shader->declareFloat("texelH");
        shader->declareFloat("time");
        shader->declareFloat("edgeStrength");
        shader->sendFloat("inkContrast", 1.35f);
        shader->sendFloat("washLevels", 5.f);
        shader->sendFloat("edgeThreshold", 0.18f);
        shader->sendFloat("diffusion", 3.5f);
        shader->sendFloat("paperR", 0.96f);
        shader->sendFloat("paperG", 0.93f);
        shader->sendFloat("paperB", 0.86f);
        shader->sendFloat("inkDensity", 0.75f);
        shader->sendFloat("texelW", 1.f / 256.f);
        shader->sendFloat("texelH", 1.f / 256.f);
        shader->sendFloat("time", 0.f);
        shader->sendFloat("edgeStrength", 1.1f);
        return;
    }
    if (style == "pixel") {
        shader->declareFloat("pixelSize");
        shader->declareFloat("paletteSteps");
        shader->declareFloat("ditherStrength");
        shader->declareFloat("toonBands");
        shader->declareFloat("sharpness");
        shader->declareFloat("texelW");
        shader->declareFloat("texelH");
        shader->declareFloat("time");
        shader->declareFloat("screenW");
        shader->declareFloat("screenH");
        shader->declareFloat("outline");
        shader->sendFloat("pixelSize", 5.f);
        shader->sendFloat("paletteSteps", 6.f);
        shader->sendFloat("ditherStrength", 0.18f);
        shader->sendFloat("toonBands", 3.f);
        shader->sendFloat("sharpness", 1.f);
        shader->sendFloat("texelW", 1.f / 256.f);
        shader->sendFloat("texelH", 1.f / 256.f);
        shader->sendFloat("time", 0.f);
        shader->sendFloat("screenW", 256.f);
        shader->sendFloat("screenH", 256.f);
        shader->sendFloat("outline", 0.9f);
        return;
    }
    throw eve::Exception("bindPostUniforms: unknown style '%s'", style.c_str());
}

void bindMeshUniforms(graphics::Shader *shader, const std::string &style) {
    if (!shader) throw eve::Exception("bindMeshUniforms: null shader");
    if (style == "cartoon" || style == "anime" || style == "ysa") {
        shader->setFragmentInstanceCompatible(true);
        auto declared = shader->setVertexDisplacementBound(0.f);
        if (!declared) throw eve::Exception("%s", declared.error()->message().c_str());
    }
    if (style == "impasto") {
        for (const auto &param : kImpastoParams) {
            shader->declareFloat(param.id);
            shader->sendFloat(param.id, param.defaultValue);
        }
        return;
    }
    if (style == "ysa") {
        for (const auto &param : kYsaParams) {
            shader->declareFloat(param.id);
            shader->sendFloat(param.id, param.defaultValue);
        }
        return;
    }
    if (style == "anime") {
        for (const auto &param : kAnimeParams) {
            shader->declareFloat(param.id);
            shader->sendFloat(param.id, param.defaultValue);
        }
        return;
    }

    if (isEffectStyle(style)) {
        bindEffectMeshUniforms(shader, style);
        return;
    }

    if (style == "cartoon") {
        shader->declareFloat("bands");
        shader->declareFloat("rimPower");
        shader->declareFloat("rimStrength");
        shader->declareFloat("posterize");
        shader->sendFloat("bands", 4.f);
        shader->sendFloat("rimPower", 2.8f);
        shader->sendFloat("rimStrength", 0.55f);
        shader->sendFloat("posterize", 6.f);
        return;
    }
    if (style == "ink") {
        shader->declareFloat("washLevels");
        shader->declareFloat("edgeThreshold");
        shader->declareFloat("inkDensity");
        shader->declareFloat("contrast");
        shader->declareFloat("paperR");
        shader->declareFloat("paperG");
        shader->declareFloat("paperB");
        shader->declareFloat("rimBoost");
        shader->sendFloat("washLevels", 5.f);
        shader->sendFloat("edgeThreshold", 0.35f);
        shader->sendFloat("inkDensity", 0.9f);
        shader->sendFloat("contrast", 1.25f);
        shader->sendFloat("paperR", 0.93f);
        shader->sendFloat("paperG", 0.90f);
        shader->sendFloat("paperB", 0.82f);
        shader->sendFloat("rimBoost", 0.65f);
        return;
    }
    if (style == "xray") {
        shader->declareFloat("colorR");
        shader->declareFloat("colorG");
        shader->declareFloat("colorB");
        shader->declareFloat("bias");
        shader->declareFloat("screenW");
        shader->declareFloat("screenH");
        shader->declareFloat("rimPower");
        shader->declareFloat("rimStrength");
        shader->declareFloat("alpha");
        shader->sendFloat("colorR", 1.f);
        shader->sendFloat("colorG", 0.62f);
        shader->sendFloat("colorB", 0.12f);
        shader->sendFloat("bias", 0.0002f);
        shader->sendFloat("screenW", 256.f);
        shader->sendFloat("screenH", 256.f);
        shader->sendFloat("rimPower", 2.2f);
        shader->sendFloat("rimStrength", 0.7f);
        shader->sendFloat("alpha", 0.82f);
        return;
    }
    throw eve::Exception("bindMeshUniforms: style '%s' has no mesh shader", style.c_str());
}

graphics::Shader *createPostShader(graphics::Graphics *gfx, const std::string &style) {
    if (!gfx) throw eve::Exception("createPostShader: null graphics");
    if (isEffectStyle(style)) return createEffectPostShader(gfx, style);
    const StyleDefinition *def = findStyleDefinition(style);
    if (!def) throw eve::Exception("createPostShader: unknown style '%s'", style.c_str());
    if (!def->post)
        throw eve::Exception("createPostShader: style '%s' has no post technique", style.c_str());

    if (gfx->getBackendName() == "webgpu") {
        const char *body = style == "cartoon"   ? shaders::kCartoon
                           : style == "watercolor" ? shaders::kWatercolor
                           : style == "ink"        ? shaders::kInk
                                                     : shaders::kPixel;
        graphics::Shader *sh = gfx->newShaderFromWgsl({}, std::string(shaders::kCommon) + body);
        if (!sh || !sh->gpuHandle)
            throw eve::Exception("createPostShader: failed to create '%s' WGSL", style.c_str());
        bindPostUniforms(sh, style);
        return sh;
    }

    std::vector<uint32_t> frag;
    if (style == "cartoon")
        frag = copySpv(cartoon_post_frag_spv, cartoon_post_frag_spv_count);
    else if (style == "watercolor")
        frag = copySpv(watercolor_post_frag_spv, watercolor_post_frag_spv_count);
    else if (style == "ink")
        frag = copySpv(ink_post_frag_spv, ink_post_frag_spv_count);
    else
        frag = copySpv(pixel_post_frag_spv, pixel_post_frag_spv_count);

    graphics::Shader *sh = gfx->newShaderFromSpv({}, frag);
    if (!sh || !sh->gpuHandle)
        throw eve::Exception("createPostShader: failed to create '%s'", style.c_str());
    bindPostUniforms(sh, style);
    return sh;
}

graphics::Shader *createMeshShader(graphics::Graphics *gfx, const std::string &style) {
    if (!gfx) throw eve::Exception("createMeshShader: null graphics");
    if (isEffectStyle(style)) return createEffectMeshShader(gfx, style);

    if (style == "impasto") {
        graphics::Shader *shader =
            gfx->getBackendName() == "webgpu"
                ? gfx->newMeshShaderFromWgsl(shaders::kImpastoVert, shaders::kImpastoMesh)
                : gfx->newMeshShaderFromSpv(copySpv(impasto_mesh_vert_spv, impasto_mesh_vert_spv_count),
                                            copySpv(impasto_mesh_frag_spv, impasto_mesh_frag_spv_count));
        if (!shader || !shader->gpuHandle)
            throw eve::Exception("createMeshShader: failed to create impasto mesh shader");
        bindMeshUniforms(shader, style);
        return shader;
    }

    if (style == "ysa") {
        // Vulkan stylize meshes share the skinning and vertex-color contract
        // of the backend's standard WebGPU mesh vertex shader.
        graphics::Shader *shader =
            gfx->getBackendName() == "webgpu"
                ? gfx->newMeshShaderFromWgsl({}, std::string(shaders::kMeshCommon) + shaders::kYsaMesh)
                : gfx->newMeshShaderFromSpv(copySpv(stylize_mesh_vert_spv, stylize_mesh_vert_spv_count),
                                            copySpv(ysa_mesh_frag_spv, ysa_mesh_frag_spv_count));
        if (!shader || !shader->gpuHandle) throw eve::Exception("createMeshShader: failed to create ysa mesh shader");
        bindMeshUniforms(shader, style);
        return shader;
    }

    if (style == "anime") {
        graphics::Shader *shader =
            gfx->getBackendName() == "webgpu"
                ? gfx->newMeshShaderFromWgsl({}, std::string(shaders::kMeshCommon) + shaders::kAnimeMesh)
                : gfx->newMeshShaderFromSpv(copySpv(stylize_mesh_vert_spv, stylize_mesh_vert_spv_count),
                                            copySpv(anime_mesh_frag_spv, anime_mesh_frag_spv_count));
        if (!shader || !shader->gpuHandle) throw eve::Exception("createMeshShader: failed to create anime mesh shader");
        bindMeshUniforms(shader, style);
        return shader;
    }

    if (style == "cartoon") {
        if (gfx->getBackendName() == "webgpu") {
            graphics::Shader *sh =
                gfx->newMeshShaderFromWgsl({}, std::string(shaders::kMeshCommon) + shaders::kCartoonMesh);
            if (!sh || !sh->gpuHandle) throw eve::Exception("createMeshShader: failed to create cartoon WGSL");
            bindMeshUniforms(sh, style);
            return sh;
        }
        auto              vert = copySpv(stylize_mesh_vert_spv, stylize_mesh_vert_spv_count);
        auto              frag = copySpv(mesh3d_toon_frag_spv, mesh3d_toon_frag_spv_count);
        graphics::Shader *sh   = gfx->newMeshShaderFromSpv(vert, frag);
        if (!sh || !sh->gpuHandle) throw eve::Exception("createMeshShader: failed to create cartoon mesh shader");
        bindMeshUniforms(sh, style);
        return sh;
    }
    if (style == "ink") {
        if (gfx->getBackendName() == "webgpu") {
            graphics::Shader *sh = gfx->newMeshShaderFromWgsl(
                {}, std::string(shaders::kMeshCommon) + shaders::kInkMesh);
            if (!sh || !sh->gpuHandle)
                throw eve::Exception("createMeshShader: failed to create ink WGSL");
            bindMeshUniforms(sh, style);
            return sh;
        }
        auto vert = copySpv(mesh3d_toon_vert_spv, mesh3d_toon_vert_spv_count);
        auto frag = copySpv(ink_mesh_frag_spv, ink_mesh_frag_spv_count);
        graphics::Shader *sh = gfx->newMeshShaderFromSpv(vert, frag);
        if (!sh || !sh->gpuHandle)
            throw eve::Exception("createMeshShader: failed to create ink mesh shader");
        bindMeshUniforms(sh, style);
        return sh;
    }
    if (style == "xray") {
        // WebGPU has no SPIR-V mesh shaders (WGSL only); Vulkan uses SPIR-V.
        if (gfx->getBackendName() == "webgpu") {
            graphics::Shader *sh = gfx->newMeshShaderFromWgsl(kXrayMeshVertWgsl, kXrayMeshFragWgsl);
            if (!sh || !sh->gpuHandle)
                throw eve::Exception("createMeshShader: failed to create xray mesh shader (wgsl)");
            sh->setXray(true);
            bindMeshUniforms(sh, style);
            return sh;
        }
        auto vert = copySpv(mesh3d_toon_vert_spv, mesh3d_toon_vert_spv_count);
        auto frag = copySpv(xray_mesh_frag_spv, xray_mesh_frag_spv_count);
        graphics::Shader *sh = gfx->newMeshShaderFromSpv(vert, frag);
        if (!sh || !sh->gpuHandle)
            throw eve::Exception("createMeshShader: failed to create xray mesh shader");
        sh->setXray(true);
        bindMeshUniforms(sh, style);
        return sh;
    }
    throw eve::Exception(
        "createMeshShader: style '%s' has no mesh variant (use watercolor/pixel as post)",
        style.c_str());
}

}  // namespace eve::stylize
