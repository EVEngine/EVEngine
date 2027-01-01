#include "common/Exception.h"
#include "graphics/ReflectionProbeUpload.h"
#include "graphics/webgpu/Graphics.h"

#include "graphics/Material.h"
#include "graphics/RenderControl.h"
#include "graphics/webgpu/wgsl_shaders.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <numeric>
#include <string>
#include <utility>

#include <glm/gtc/matrix_access.hpp>

namespace eve::graphics::webgpu {
namespace {

WGPUStringView label(const char* s) {
    WGPUStringView out{};
    out.data   = s;
    out.length = WGPU_STRLEN;
    return out;
}

wgpu::ShaderModule shaderModule(wgpu::Device device, const char* source) {
    WGPUShaderSourceWGSL wgsl{};
    wgsl.chain.sType = WGPUSType_ShaderSourceWGSL;
    wgsl.code        = label(source);
    WGPUShaderModuleDescriptor desc{};
    desc.nextInChain = &wgsl.chain;
    return device.CreateShaderModule(reinterpret_cast<const wgpu::ShaderModuleDescriptor*>(&desc));
}

wgpu::ShaderModule shaderModule(wgpu::Device device, const std::string& source) {
    WGPUShaderSourceWGSL wgsl{};
    wgsl.chain.sType = WGPUSType_ShaderSourceWGSL;
    wgsl.code.data   = source.data();
    wgsl.code.length = source.size();
    WGPUShaderModuleDescriptor desc{};
    desc.nextInChain = &wgsl.chain;
    return device.CreateShaderModule(reinterpret_cast<const wgpu::ShaderModuleDescriptor*>(&desc));
}

struct CullInput {
    glm::mat4 model{1.f};
    glm::vec4 bounds{0.f};
    glm::vec4 color{1.f};
    glm::vec4 terrainWave{};
    glm::vec4 terrainWaveTint{1.f};
    uint32_t  bucket     = 0;
    uint32_t  outputBase = 0;
    uint32_t  grouped    = 0;
    uint32_t  pad        = 0;
};
static_assert(sizeof(CullInput) == 144);

using VisibleInstance = GpuInstance;
static_assert(sizeof(VisibleInstance) == 208);

struct CullParams {
    glm::mat4  viewProj{1.f};
    glm::vec4  planes[6]{};
    glm::vec4  cameraPos{};
    glm::vec4  screen{};
    glm::vec4  clipNearFar{};
    glm::vec4  hzbInfo{};
    glm::uvec4 counts{};
};
static_assert(sizeof(CullParams) == 240);

struct VisIndirectCommand {
    uint32_t vertexCount   = 0;
    uint32_t instanceCount = 0;
    uint32_t firstVertex   = 0;
    uint32_t firstInstance = 0;
};
static_assert(sizeof(VisIndirectCommand) == 16);

struct HzbBuildParams {
    glm::uvec4 info{};    // mip, width, height, previous-mip word offset
    glm::uvec4 source{};  // previous width, previous height
};
static_assert(sizeof(HzbBuildParams) == 32);

constexpr uint32_t kMaxHzbMips     = 16;
constexpr uint32_t kHzbHeaderWords = 16;

constexpr const char* kHzbBuildWgsl = R"wgsl(
struct BuildParams { info: vec4u, source: vec4u };
@group(0) @binding(0) var<uniform> params: BuildParams;
@group(0) @binding(1) var sourceDepth: texture_depth_2d;
@group(0) @binding(2) var<storage, read_write> hzb: array<u32>;

fn readHzb(base: u32, width: u32, height: u32, p: vec2i) -> f32 {
    let q = clamp(p, vec2i(0), vec2i(i32(width) - 1, i32(height) - 1));
    return bitcast<f32>(hzb[base + u32(q.y) * width + u32(q.x)]);
}

@compute @workgroup_size(8, 8)
fn cs_main(@builtin(global_invocation_id) gid: vec3u) {
    let mip = params.info.x;
    let width = params.info.y;
    let height = params.info.z;
    if (gid.x >= width || gid.y >= height) { return; }
    var depth: f32;
    if (mip == 0u) {
        depth = textureLoad(sourceDepth, vec2i(gid.xy), 0);
    } else {
        let previousWidth = params.source.x;
        let previousHeight = params.source.y;
        let previousBase = 16u + params.info.w;
        let p = vec2i(gid.xy * 2u);
        depth = max(readHzb(previousBase, previousWidth, previousHeight, p),
                max(readHzb(previousBase, previousWidth, previousHeight, p + vec2i(1, 0)),
                max(readHzb(previousBase, previousWidth, previousHeight, p + vec2i(0, 1)),
                    readHzb(previousBase, previousWidth, previousHeight, p + vec2i(1, 1)))));
    }
    let outputBase = 16u + hzb[mip];
    hzb[outputBase + gid.y * width + gid.x] = bitcast<u32>(depth);
}
)wgsl";

constexpr const char* kCullWgsl = R"wgsl(
struct CullInput {
    model: mat4x4f,
    bounds: vec4f,
    color: vec4f,
    terrainWave: vec4f,
    terrainWaveTint: vec4f,
    bucket: u32,
    outputBase: u32,
    grouped: u32,
    pad2: u32,
};
struct VisibleInstance {
    model: mat4x4f,
    meshId: u32,
    materialId: u32,
    flags: u32,
    lodGroupId: u32,
    reflectionProbeSlots: vec4u,
    reflectionProbeCenter: array<vec4f, 2>,
    reflectionProbeExtent: array<vec4f, 2>,
    color: vec4f,
    terrainWave: vec4f,
    terrainWaveTint: vec4f,
};
struct CullParams {
    viewProj: mat4x4f,
    planes: array<vec4f, 6>,
    cameraPos: vec4f,
    screen: vec4f,
    clipNearFar: vec4f,
    hzbInfo: vec4f,
    counts: vec4u,
};
struct IndirectCommand {
    indexCount: u32,
    instanceCount: atomic<u32>,
    firstIndex: u32,
    baseVertex: u32,
    firstInstance: u32,
};
struct VisIndirectCommand {
    vertexCount: u32,
    instanceCount: atomic<u32>,
    firstVertex: u32,
    firstInstance: u32,
};
@group(0) @binding(0) var<uniform> params: CullParams;
@group(0) @binding(1) var<storage, read> inputs: array<CullInput>;
@group(0) @binding(2) var<storage, read_write> visibleInstances: array<VisibleInstance>;
@group(0) @binding(3) var<storage, read_write> commands: array<IndirectCommand>;
@group(0) @binding(4) var<storage, read_write> visCommands: array<VisIndirectCommand>;
@group(0) @binding(5) var<storage, read> hzb: array<u32>;

fn remainsVisibleAgainstDepth(center: vec3f, radius: f32) -> bool {
    if (params.clipNearFar.w < 0.5) { return true; }
    let clip = params.viewProj * vec4f(center, 1.0);
    if (clip.w <= params.clipNearFar.x) { return true; }
    let ndc = clip.xyz / clip.w;
    if (abs(ndc.x) > 1.0 || abs(ndc.y) > 1.0 || ndc.z > 1.0) { return true; }

    let toEye = normalize(params.cameraPos.xyz - center);
    let frontClip = params.viewProj * vec4f(center + toEye * radius, 1.0);
    let frontZ = frontClip.z / max(frontClip.w, 1e-6);
    let viewDepth = max(length(center - params.cameraPos.xyz), 1e-4);
    let radiusPx = radius * params.clipNearFar.z / viewDepth;
    let diameterPx = max(radiusPx * 2.0, 1.0);
    let mip = min(u32(ceil(log2(diameterPx))), u32(params.hzbInfo.x));
    let width = max(u32(params.hzbInfo.z) >> mip, 1u);
    let height = max(u32(params.hzbInfo.w) >> mip, 1u);
    // The projection already flips Y; the vertex shader reverses that flip for WebGPU rasterization.
    let uv = ndc.xy * 0.5 + vec2f(0.5);
    let extent = vec2f(radiusPx) * params.screen.zw;
    let dimensions = vec2f(f32(width), f32(height));
    let limit = vec2i(i32(width) - 1, i32(height) - 1);
    let p0 = clamp(vec2i((uv - extent) * dimensions), vec2i(0), limit);
    let p1 = clamp(vec2i((uv + extent) * dimensions), vec2i(0), limit);
    let base = 16u + hzb[mip];
    let a = bitcast<f32>(hzb[base + u32(p0.y) * width + u32(p0.x)]);
    let b = bitcast<f32>(hzb[base + u32(p0.y) * width + u32(p1.x)]);
    let c = bitcast<f32>(hzb[base + u32(p1.y) * width + u32(p0.x)]);
    let d = bitcast<f32>(hzb[base + u32(p1.y) * width + u32(p1.x)]);
    let blocker = max(max(a, b), max(c, d));
    // All conservative samples must contain geometry closer than the sphere.
    // The epsilon prevents the object's own previous-frame depth from culling it.
    return blocker >= 0.9999 || frontZ <= blocker + 0.002;
}

@compute @workgroup_size(64)
fn cs_main(@builtin(global_invocation_id) gid: vec3u) {
    let index = gid.x;
    if (index >= params.counts.x) { return; }
    let input = inputs[index];
    let center = select((input.model * vec4f(input.bounds.xyz, 1.0)).xyz, input.bounds.xyz, input.grouped != 0u);
    let scale = max(length(input.model[0].xyz),
                    max(length(input.model[1].xyz), length(input.model[2].xyz)));
    let radius = select(input.bounds.w * scale, input.bounds.w, input.grouped != 0u);
    if (radius > 0.0) {
        for (var p = 0u; p < 6u; p = p + 1u) {
            let plane = params.planes[p];
            if (dot(plane.xyz, center) + plane.w < -radius) { return; }
        }
        if (!remainsVisibleAgainstDepth(center, radius)) { return; }
    }
    if (input.bucket >= params.counts.y && input.grouped == 0u) {
        atomicStore(&commands[input.bucket].instanceCount, 1u);
        return;
    }
    let local = atomicAdd(&commands[input.bucket].instanceCount, 1u);
    if (input.grouped != 0u) {
        visibleInstances[input.outputBase + local].model = input.model;
        return;
    }
    atomicAdd(&visCommands[input.bucket].instanceCount, 1u);
    var visible: VisibleInstance;
    visible.model = input.model;
    visible.meshId = 0u;
    visible.materialId = 0u;
    visible.flags = 0u;
    visible.lodGroupId = 0u;
    visible.reflectionProbeSlots = vec4u(0u);
    visible.reflectionProbeCenter[0] = vec4f(0.0);
    visible.reflectionProbeCenter[1] = vec4f(0.0);
    visible.reflectionProbeExtent[0] = vec4f(0.0);
    visible.reflectionProbeExtent[1] = vec4f(0.0);
    visible.color = input.color;
    visible.terrainWave = input.terrainWave;
    visible.terrainWaveTint = input.terrainWaveTint;
    visibleInstances[input.outputBase + local] = visible;
}
)wgsl";

constexpr const char* kGpuDrivenVertWgsl = R"wgsl(
struct Light3D { posRadius: vec4f, color: vec4f, spot: vec4f };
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
};
struct VSIn {
    @location(0) pos: vec3f,
    @location(1) normal: vec3f,
    @location(2) uv: vec2f,
};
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
struct VisibleInstance {
    model: mat4x4f,
    meshId: u32,
    materialId: u32,
    flags: u32,
    lodGroupId: u32,
    reflectionProbeSlots: vec4u,
    reflectionProbeCenter: array<vec4f, 2>,
    reflectionProbeExtent: array<vec4f, 2>,
    color: vec4f,
    terrainWave: vec4f,
    terrainWaveTint: vec4f,
};
@group(1) @binding(0) var<storage, read> visibleInstances: array<VisibleInstance>;

fn inverse3x3(m: mat3x3f) -> mat3x3f {
    let a = m[0].x; let b = m[1].x; let c = m[2].x;
    let d = m[0].y; let e = m[1].y; let f = m[2].y;
    let g = m[0].z; let h = m[1].z; let i = m[2].z;
    let det = a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g);
    return mat3x3f(
        vec3f((e * i - f * h) / det, (f * g - d * i) / det, (d * h - e * g) / det),
        vec3f((c * h - b * i) / det, (a * i - c * g) / det, (b * g - a * h) / det),
        vec3f((b * f - c * e) / det, (c * d - a * f) / det, (a * e - b * d) / det));
}

fn terrainFastSinCos(value: vec4f) -> vec4f {
    var x = fract(value * 0.15915494309189535);
    x = x * 2.0 - 1.0;
    let x2 = x * x;
    let sine = x * (7.61 - 35.2 * x2) / (1.0 + x2 * (11.2 + 3.6 * x2));
    return sine * sine;
}

fn terrainDetailWave(worldPosition: ptr<function, vec3f>, heightMask: f32,
                     terrainWave: vec4f, terrainWaveTint: vec4f) -> vec3f {
    if (terrainWave.w < 0.5) { return vec3f(1.0); }
    let waveXSize = vec4f(0.012, 0.02, 0.06, 0.024) * terrainWave.y;
    let waveZSize = vec4f(0.006, 0.02, 0.02, 0.05) * terrainWave.y;
    var waves = (*worldPosition).x * waveXSize + (*worldPosition).z * waveZSize;
    waves += terrainWave.x * vec4f(0.3, 0.5, 0.4, 1.2) * 4.0;
    waves = terrainFastSinCos(waves);
    let lighting = dot(waves, vec4f(0.6742, 0.6742, 0.2697, 0.1349)) * 0.7;
    let displacement = vec2f(dot(waves, vec4f(0.024, 0.04, -0.12, 0.096)),
                             dot(waves, vec4f(0.006, 0.02, -0.02, 0.1))) * heightMask;
    let offset = displacement * terrainWave.z;
    *worldPosition = vec3f((*worldPosition).x - offset.x, (*worldPosition).y,
                           (*worldPosition).z - offset.y);
    return 2.0 * mix(vec3f(0.5), terrainWaveTint.rgb, vec3f(lighting));
}

@vertex
fn vs_main(in: VSIn, @builtin(instance_index) instanceIndex: u32) -> VSOut {
    let sourceModel = visibleInstances[instanceIndex].model;
    let instanceColor = visibleInstances[instanceIndex].color;
    let terrainWave = visibleInstances[instanceIndex].terrainWave;
    let terrainWaveTint = visibleInstances[instanceIndex].terrainWaveTint;
    var model = sourceModel;
    if (ubo.surface.w > 0.5) {
        let origin = sourceModel[3].xyz;
        var forward = vec3f(ubo.cameraPos.x - origin.x, 0.0, ubo.cameraPos.z - origin.z);
        forward = select(vec3f(0, 0, 1), normalize(forward), length(forward) > 1e-6);
        let right = vec3f(forward.z, 0, -forward.x);
        model = mat4x4f(vec4f(right * length(sourceModel[0].xyz), 0),
                        vec4f(0, length(sourceModel[1].xyz), 0, 0),
                        vec4f(forward * length(sourceModel[2].xyz), 0), sourceModel[3]);
    }
    var worldPosition = (model * vec4f(in.pos, 1.0)).xyz;
    let waveTint = terrainDetailWave(&worldPosition, in.uv.y, terrainWave, terrainWaveTint);
    let world = vec4f(worldPosition, 1.0);
    var out: VSOut;
    out.pos = ubo.mvp * world;
    out.pos.y = -out.pos.y;
    out.vWorldPos = world.xyz;
    out.vViewPos = (ubo.view * world).xyz;
    let normalMatrix = transpose(inverse3x3(mat3x3f(model[0].xyz, model[1].xyz,
                                                    model[2].xyz)));
    out.vNormal = normalize(normalMatrix * in.normal);
    out.vUV = in.uv;
    out.vTint = ubo.tint * instanceColor * vec4f(waveTint, 1.0);
    out.vCameraPos = ubo.cameraPos.xyz;
    return out;
}
)wgsl";

uint64_t grownCapacity(uint64_t current, uint64_t required) {
    uint64_t value = std::max<uint64_t>(current, 256);
    while (value < required) value *= 2;
    return value;
}

}  // namespace

uint32_t Graphics::gpuDrivenMeshRecord(Mesh* mesh) {
    if (!mesh || !mesh->gpuHandle) return kInvalidGpuDrivenSlot;
    auto found = gpuDrivenMeshIds_.find(mesh);
    if (found != gpuDrivenMeshIds_.end()) return found->second;
    const uint32_t id = static_cast<uint32_t>(gpuDrivenMeshes_.size());
    gpuDrivenMeshes_.push_back(mesh);
    gpuDrivenMeshIds_.emplace(mesh, id);
    return id;
}

uint32_t Graphics::gpuDrivenMaterialRecord(Material* material) {
    if (!gpuDrivenMaterialUsable(material)) return kInvalidGpuDrivenSlot;
    auto found = gpuDrivenMaterialIds_.find(material);
    if (found != gpuDrivenMaterialIds_.end()) return found->second;
    uint32_t id = 0;
    if (!gpuDrivenMaterialFree_.empty()) {
        id = gpuDrivenMaterialFree_.back();
        gpuDrivenMaterialFree_.pop_back();
        gpuDrivenMaterials_[id] = material;
    } else {
        id = static_cast<uint32_t>(gpuDrivenMaterials_.size());
        gpuDrivenMaterials_.push_back(material);
    }
    gpuDrivenMaterialIds_.emplace(material, id);
    return id;
}

bool Graphics::gpuDrivenMaterialUsable(Material* material) {
    if (!material || material->virtualTextureMode() == MaterialVirtualTextureMode::AtlasPageTable) return false;
    if (material->surfaceMode() == SurfaceMode::Transparent || material->hasPbrSurface() ||
        material->effectiveShader() != nullptr || material->isTransparentHair())
        return false;
    return material->getShadingModel() == "pbr" && material->getReceiveLight();
}

Result<void> Graphics::gpuDrivenReleaseMaterialRecord(Material* material) {
    if (!material)
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                       "cannot release a null GPU-driven material"));
    const auto found = gpuDrivenMaterialIds_.find(material);
    if (found == gpuDrivenMaterialIds_.end()) return Result<void>::success();
    const uint32_t slot = found->second;
    gpuDrivenMaterialIds_.erase(found);
    gpuDrivenMaterials_[slot] = nullptr;
    gpuDrivenMaterialFree_.push_back(slot);
    return Result<void>::success();
}

bool Graphics::gpuDrivenSubmitOpaque(const GpuInstance* instances, uint32_t instanceCount) {
    if (!gpuDrivenEnabled_ || !device || gpuDrivenComputePending_ || gpuDrivenDrawPending_ || !instances ||
        instanceCount == 0)
        return false;
    using BucketKey = std::pair<uint32_t, uint32_t>;
    std::map<BucketKey, std::vector<const GpuInstance*>> grouped;
    for (uint32_t i = 0; i < instanceCount; ++i) {
        const GpuInstance& instance = instances[i];
        if (instance.meshId >= gpuDrivenMeshes_.size() || instance.materialId >= gpuDrivenMaterials_.size())
            return false;
        Mesh*     mesh     = gpuDrivenMeshes_[instance.meshId];
        Material* material = gpuDrivenMaterials_[instance.materialId];
        if (!mesh || !mesh->gpuHandle || !material || !gpuDrivenMaterialUsable(material)) return false;
        grouped[{instance.meshId, instance.materialId}].push_back(&instance);
    }

    const uint32_t paddedCount = std::accumulate(
        grouped.begin(), grouped.end(), 0u, [](uint32_t count, const auto& entry) {
            return count + ((static_cast<uint32_t>(entry.second.size()) + 15u) & ~uint32_t(15u));
        });
    ensureGpuDrivenResources(paddedCount, static_cast<uint32_t>(grouped.size()));
    if (!gpuDrivenRenderPipeline_ || !gpuDrivenVisibleBuffer_ || !gpuDrivenIndirectBuffer_) return false;

    std::vector<VisibleInstance>    visible(paddedCount);
    std::vector<GpuIndirectCommand> commands;
    commands.reserve(grouped.size());
    gpuDrivenBuckets_.clear();
    uint32_t outputBase = 0;
    for (const auto& [key, bucketInstances] : grouped) {
        Mesh*     mesh     = gpuDrivenMeshes_[key.first];
        Material* material = gpuDrivenMaterials_[key.second];
        auto*     gpu      = static_cast<GpuMesh*>(mesh->gpuHandle);
        auto      bound    = material->bind(*this);
        if (!bound) throw Exception("%s", bound.error()->message().c_str());
        GpuIndirectCommand command{};
        command.indexCount    = gpu->indexCount;
        command.instanceCount = static_cast<uint32_t>(bucketInstances.size());
        commands.push_back(command);
        gpuDrivenBuckets_.push_back(
            {mesh, material, outputBase, static_cast<uint32_t>(bucketInstances.size())});
        for (uint32_t i = 0; i < bucketInstances.size(); ++i) {
            const GpuInstance& source           = *bucketInstances[i];
            visible[outputBase + i] = source;
        }
        outputBase += (static_cast<uint32_t>(bucketInstances.size()) + 15u) & ~uint32_t(15u);
    }
    queue.WriteBuffer(gpuDrivenVisibleBuffer_, 0, visible.data(), visible.size() * sizeof(VisibleInstance));
    queue.WriteBuffer(gpuDrivenIndirectBuffer_, 0, commands.data(), commands.size() * sizeof(GpuIndirectCommand));
    gpuDrivenDrawPending_   = true;
    frameHad3DThisFrame     = true;
    frameHad3D              = true;
    return true;
}

GpuResidentSubmitStatus Graphics::gpuDrivenSubmitResident(const GpuResidentInstanceBatch& batch) {
    if (!gpuDrivenEnabled_ || !device || gpuDrivenComputePending_ || gpuDrivenDrawPending_)
        return GpuResidentSubmitStatus::ResourceUnavailable;
    if (batch.buffer.backend != GpuResidentBackend::WebGpu) return GpuResidentSubmitStatus::BackendMismatch;
    if (batch.buffer.nativeHandle == 0 || batch.buffer.offsetBytes % kGpuResidentStorageOffsetAlignment != 0 ||
        batch.buffer.strideBytes != sizeof(GpuInstance) || !batch.buckets || batch.bucketCount == 0 ||
        batch.instanceCount == 0)
        return GpuResidentSubmitStatus::InvalidArgument;
    const uint64_t required = batch.buffer.offsetBytes + uint64_t(batch.instanceCount) * sizeof(GpuInstance);
    if (required < batch.buffer.offsetBytes || required > batch.buffer.sizeBytes)
        return GpuResidentSubmitStatus::InvalidArgument;

    std::vector<GpuIndirectCommand> commands(batch.bucketCount);
    std::vector<GpuDrivenBucket>    buckets(batch.bucketCount);
    uint64_t                        coveredInstances = 0;
    for (uint32_t i = 0; i < batch.bucketCount; ++i) {
        const GpuResidentInstanceBucket& bucket = batch.buckets[i];
        const uint64_t                   end    = uint64_t(bucket.firstInstance) + bucket.instanceCount;
        if (bucket.instanceCount == 0 || bucket.firstInstance != coveredInstances || end > batch.instanceCount ||
            bucket.meshId >= gpuDrivenMeshes_.size() || bucket.materialId >= gpuDrivenMaterials_.size())
            return GpuResidentSubmitStatus::InvalidArgument;
        Mesh*     mesh     = gpuDrivenMeshes_[bucket.meshId];
        Material* material = gpuDrivenMaterials_[bucket.materialId];
        if (!mesh || !mesh->gpuHandle || !gpuDrivenMaterialUsable(material))
            return GpuResidentSubmitStatus::InvalidArgument;
        auto* gpu        = static_cast<GpuMesh*>(mesh->gpuHandle);
        commands[i]      = {gpu->indexCount, bucket.instanceCount, 0, 0, bucket.firstInstance};
        buckets[i]       = {mesh, material, bucket.firstInstance, bucket.instanceCount};
        coveredInstances = end;
    }
    if (coveredInstances != batch.instanceCount) return GpuResidentSubmitStatus::InvalidArgument;

    ensureGpuDrivenResources(batch.instanceCount, batch.bucketCount);
    if (!gpuDrivenResidentRenderPipeline_ || !gpuDrivenIndirectBuffer_)
        return GpuResidentSubmitStatus::ResourceUnavailable;
    queue.WriteBuffer(gpuDrivenIndirectBuffer_, 0, commands.data(), commands.size() * sizeof(GpuIndirectCommand));
    WGPUBuffer rawBuffer{};
    static_assert(sizeof(rawBuffer) <= sizeof(batch.buffer.nativeHandle));
    std::memcpy(&rawBuffer, &batch.buffer.nativeHandle, sizeof(rawBuffer));
    if (!rawBuffer) return GpuResidentSubmitStatus::ResourceUnavailable;
    gpuDrivenBuckets_             = std::move(buckets);
    gpuDrivenResidentBuffer_      = rawBuffer;
    gpuDrivenResidentOffset_      = batch.buffer.offsetBytes;
    gpuDrivenResidentSize_        = uint64_t(batch.instanceCount) * sizeof(GpuInstance);
    gpuDrivenResidentDrawPending_ = true;
    gpuDrivenDrawPending_         = true;
    frameHad3DThisFrame           = true;
    frameHad3D                    = true;
    return GpuResidentSubmitStatus::Submitted;
}

void Graphics::ensureGpuDrivenResources(uint32_t instanceCount, uint32_t bucketCount) {
    if (!gpuDrivenCullPipeline_) {
        WGPUBindGroupLayoutEntry computeEntries[6]{};
        computeEntries[0].binding               = 0;
        computeEntries[0].visibility            = WGPUShaderStage_Compute;
        computeEntries[0].buffer.type           = WGPUBufferBindingType_Uniform;
        computeEntries[0].buffer.minBindingSize = sizeof(CullParams);
        for (uint32_t i = 1; i < 5; ++i) {
            computeEntries[i].binding    = i;
            computeEntries[i].visibility = WGPUShaderStage_Compute;
            computeEntries[i].buffer.type =
                i == 1 ? WGPUBufferBindingType_ReadOnlyStorage : WGPUBufferBindingType_Storage;
        }
        computeEntries[1].buffer.minBindingSize = sizeof(CullInput);
        computeEntries[2].buffer.minBindingSize = sizeof(VisibleInstance);
        computeEntries[3].buffer.minBindingSize = sizeof(uint32_t) * 5;
        computeEntries[4].buffer.minBindingSize = sizeof(VisIndirectCommand);
        WGPUBindGroupLayoutDescriptor cbgl{};
        cbgl.label                    = label("eve_gpu_driven_compute_bgl");
        computeEntries[5].binding     = 5;
        computeEntries[5].visibility  = WGPUShaderStage_Compute;
        computeEntries[5].buffer.type = WGPUBufferBindingType_ReadOnlyStorage;
        cbgl.entryCount               = 6;
        cbgl.entries                  = computeEntries;
        gpuDrivenComputeSetLayout_ =
            device.CreateBindGroupLayout(reinterpret_cast<const wgpu::BindGroupLayoutDescriptor*>(&cbgl));

        WGPUBindGroupLayoutEntry renderEntry{};
        renderEntry.binding               = 0;
        renderEntry.visibility            = WGPUShaderStage_Vertex;
        renderEntry.buffer.type           = WGPUBufferBindingType_ReadOnlyStorage;
        renderEntry.buffer.minBindingSize = sizeof(VisibleInstance);
        WGPUBindGroupLayoutDescriptor rbgl{};
        rbgl.label      = label("eve_gpu_driven_render_bgl");
        rbgl.entryCount = 1;
        rbgl.entries    = &renderEntry;
        gpuDrivenRenderSetLayout_ =
            device.CreateBindGroupLayout(reinterpret_cast<const wgpu::BindGroupLayoutDescriptor*>(&rbgl));

        WGPUBindGroupLayout          computeLayout = gpuDrivenComputeSetLayout_.Get();
        WGPUPipelineLayoutDescriptor cpl{};
        cpl.label                = label("eve_gpu_driven_compute_layout");
        cpl.bindGroupLayoutCount = 1;
        cpl.bindGroupLayouts     = &computeLayout;
        gpuDrivenComputePipelineLayout_ =
            device.CreatePipelineLayout(reinterpret_cast<const wgpu::PipelineLayoutDescriptor*>(&cpl));

        WGPUBindGroupLayout          renderLayouts[2] = {mesh3dSetLayout.Get(), gpuDrivenRenderSetLayout_.Get()};
        WGPUPipelineLayoutDescriptor rpl{};
        rpl.label                = label("eve_gpu_driven_render_layout");
        rpl.bindGroupLayoutCount = 2;
        rpl.bindGroupLayouts     = renderLayouts;
        gpuDrivenRenderPipelineLayout_ =
            device.CreatePipelineLayout(reinterpret_cast<const wgpu::PipelineLayoutDescriptor*>(&rpl));

        wgpu::ShaderModule            cullModule = shaderModule(device, kCullWgsl);
        WGPUComputePipelineDescriptor cpd{};
        cpd.label              = label("eve_gpu_driven_cull");
        cpd.layout             = gpuDrivenComputePipelineLayout_.Get();
        cpd.compute.module     = cullModule.Get();
        cpd.compute.entryPoint = label("cs_main");
        gpuDrivenCullPipeline_ =
            device.CreateComputePipeline(reinterpret_cast<const wgpu::ComputePipelineDescriptor*>(&cpd));

        WGPUBindGroupLayoutEntry hzbEntries[3]{};
        hzbEntries[0].binding                 = 0;
        hzbEntries[0].visibility              = WGPUShaderStage_Compute;
        hzbEntries[0].buffer.type             = WGPUBufferBindingType_Uniform;
        hzbEntries[0].buffer.hasDynamicOffset = true;
        hzbEntries[0].buffer.minBindingSize   = sizeof(HzbBuildParams);
        hzbEntries[1].binding                 = 1;
        hzbEntries[1].visibility              = WGPUShaderStage_Compute;
        hzbEntries[1].texture.sampleType      = WGPUTextureSampleType_Depth;
        hzbEntries[1].texture.viewDimension   = WGPUTextureViewDimension_2D;
        hzbEntries[2].binding                 = 2;
        hzbEntries[2].visibility              = WGPUShaderStage_Compute;
        hzbEntries[2].buffer.type             = WGPUBufferBindingType_Storage;
        WGPUBindGroupLayoutDescriptor hzbBgl{};
        hzbBgl.label      = label("eve_gpu_driven_hzb_bgl");
        hzbBgl.entryCount = 3;
        hzbBgl.entries    = hzbEntries;
        gpuDrivenHzbSetLayout_ =
            device.CreateBindGroupLayout(reinterpret_cast<const wgpu::BindGroupLayoutDescriptor*>(&hzbBgl));
        WGPUBindGroupLayout          hzbLayout = gpuDrivenHzbSetLayout_.Get();
        WGPUPipelineLayoutDescriptor hzbPl{};
        hzbPl.bindGroupLayoutCount = 1;
        hzbPl.bindGroupLayouts     = &hzbLayout;
        gpuDrivenHzbPipelineLayout_ =
            device.CreatePipelineLayout(reinterpret_cast<const wgpu::PipelineLayoutDescriptor*>(&hzbPl));
        wgpu::ShaderModule            hzbModule = shaderModule(device, kHzbBuildWgsl);
        WGPUComputePipelineDescriptor hzbPd{};
        hzbPd.label              = label("eve_gpu_driven_hzb_build");
        hzbPd.layout             = gpuDrivenHzbPipelineLayout_.Get();
        hzbPd.compute.module     = hzbModule.Get();
        hzbPd.compute.entryPoint = label("cs_main");
        gpuDrivenHzbPipeline_ =
            device.CreateComputePipeline(reinterpret_cast<const wgpu::ComputePipelineDescriptor*>(&hzbPd));

        WGPUVertexAttribute attrs[3]{};
        attrs[0].format         = WGPUVertexFormat_Float32x3;
        attrs[0].offset         = 0;
        attrs[0].shaderLocation = 0;
        attrs[1].format         = WGPUVertexFormat_Float32x3;
        attrs[1].offset         = 12;
        attrs[1].shaderLocation = 1;
        attrs[2].format         = WGPUVertexFormat_Float32x2;
        attrs[2].offset         = 24;
        attrs[2].shaderLocation = 2;
        WGPUVertexBufferLayout vb{};
        vb.arrayStride    = sizeof(MeshVertex);
        vb.stepMode       = WGPUVertexStepMode_Vertex;
        vb.attributeCount = 3;
        vb.attributes     = attrs;
        WGPUDepthStencilState depth{};
        depth.format            = WGPUTextureFormat_Depth32Float;
        depth.depthWriteEnabled = WGPUOptionalBool_True;
        depth.depthCompare      = WGPUCompareFunction_Less;
        WGPUColorTargetState target{};
        target.format                         = sceneColorFormat;
        target.writeMask                      = WGPUColorWriteMask_All;
        wgpu::ShaderModule vertModule         = shaderModule(device, kGpuDrivenVertWgsl);
        std::string        residentVertSource = kGpuDrivenVertWgsl;
        const std::string  modelsDecl =
            "struct VisibleInstance {\n"
            "    model: mat4x4f,\n"
            "    meshId: u32,\n"
            "    materialId: u32,\n"
            "    flags: u32,\n"
            "    lodGroupId: u32,\n"
            "    reflectionProbeSlots: vec4u,\n"
            "    reflectionProbeCenter: array<vec4f, 2>,\n"
            "    reflectionProbeExtent: array<vec4f, 2>,\n"
            "    color: vec4f,\n"
            "    terrainWave: vec4f,\n"
            "    terrainWaveTint: vec4f,\n"
            "};\n"
            "@group(1) @binding(0) var<storage, read> visibleInstances: array<VisibleInstance>;";
        const std::string  residentDecl =
            "struct ResidentInstance { model: mat4x4f, meshId: u32, materialId: u32, "
            "flags: u32, lodGroupId: u32, reflectionProbeSlots: vec4u, "
            "reflectionProbeCenter: array<vec4f, 2>, reflectionProbeExtent: array<vec4f, 2>, color: vec4f, "
            "terrainWave: vec4f, terrainWaveTint: vec4f };\n"
            "@group(1) @binding(0) var<storage, read> residentInstances: "
            "array<ResidentInstance>;";
        residentVertSource.replace(residentVertSource.find(modelsDecl), modelsDecl.size(), residentDecl);
        const std::string modelRead =
            "let sourceModel = visibleInstances[instanceIndex].model;\n"
            "    let instanceColor = visibleInstances[instanceIndex].color;\n"
            "    let terrainWave = visibleInstances[instanceIndex].terrainWave;\n"
            "    let terrainWaveTint = visibleInstances[instanceIndex].terrainWaveTint;";
        residentVertSource.replace(residentVertSource.find(modelRead), modelRead.size(),
                                   "let sourceModel = residentInstances[instanceIndex].model;\n"
                                   "    let instanceColor = residentInstances[instanceIndex].color;\n"
                                   "    let terrainWave = residentInstances[instanceIndex].terrainWave;\n"
                                   "    let terrainWaveTint = residentInstances[instanceIndex].terrainWaveTint;");
        wgpu::ShaderModule residentVertModule = shaderModule(device, residentVertSource);
        wgpu::ShaderModule fragModule         = shaderModule(device, kMesh3DFragWgsl);
        WGPUFragmentState  fs{};
        fs.module      = fragModule.Get();
        fs.entryPoint  = label("fs_main");
        fs.targetCount = 1;
        fs.targets     = &target;
        WGPURenderPipelineDescriptor rpd{};
        rpd.label               = label("eve_gpu_driven_render");
        rpd.layout              = gpuDrivenRenderPipelineLayout_.Get();
        rpd.vertex.module       = vertModule.Get();
        rpd.vertex.entryPoint   = label("vs_main");
        rpd.vertex.bufferCount  = 1;
        rpd.vertex.buffers      = &vb;
        rpd.fragment            = &fs;
        rpd.primitive.topology  = WGPUPrimitiveTopology_TriangleList;
        rpd.primitive.frontFace = WGPUFrontFace_CW;
        rpd.primitive.cullMode  = WGPUCullMode_None;
        rpd.depthStencil        = &depth;
        rpd.multisample.count   = sceneColorSamples;
        rpd.multisample.mask    = 0xFFFFFFFFu;
        gpuDrivenRenderPipeline_ =
            device.CreateRenderPipeline(reinterpret_cast<const wgpu::RenderPipelineDescriptor*>(&rpd));
        rpd.label         = label("eve_gpu_driven_resident_render");
        rpd.vertex.module = residentVertModule.Get();
        gpuDrivenResidentRenderPipeline_ =
            device.CreateRenderPipeline(reinterpret_cast<const wgpu::RenderPipelineDescriptor*>(&rpd));
        rpd.label         = label("eve_gpu_driven_canvas");
        rpd.vertex.module = vertModule.Get();
        target.format     = WGPUTextureFormat_RGBA8Unorm;
        rpd.multisample.count = 1;
        gpuDrivenCanvasPipeline_ =
            device.CreateRenderPipeline(reinterpret_cast<const wgpu::RenderPipelineDescriptor*>(&rpd));
        rpd.label         = label("eve_gpu_driven_resident_canvas");
        rpd.vertex.module = residentVertModule.Get();
        gpuDrivenResidentCanvasPipeline_ =
            device.CreateRenderPipeline(reinterpret_cast<const wgpu::RenderPipelineDescriptor*>(&rpd));
        rpd.label         = label("eve_gpu_driven_hdr_canvas");
        rpd.vertex.module = vertModule.Get();
        target.format     = WGPUTextureFormat_RGBA16Float;
        gpuDrivenHdrCanvasPipeline_ =
            device.CreateRenderPipeline(reinterpret_cast<const wgpu::RenderPipelineDescriptor*>(&rpd));
        rpd.label         = label("eve_gpu_driven_resident_hdr_canvas");
        rpd.vertex.module = residentVertModule.Get();
        gpuDrivenResidentHdrCanvasPipeline_ =
            device.CreateRenderPipeline(reinterpret_cast<const wgpu::RenderPipelineDescriptor*>(&rpd));

        WGPUBufferDescriptor pbd{};
        pbd.label                 = label("eve_gpu_driven_params");
        pbd.size                  = sizeof(CullParams);
        pbd.usage                 = WGPUBufferUsage_CopyDst | WGPUBufferUsage_Uniform;
        gpuDrivenParamsBuffer_    = device.CreateBuffer(reinterpret_cast<const wgpu::BufferDescriptor*>(&pbd));
    }

    bool           recreateGroups = false;
    const uint32_t hzbWidth       = std::max(gbufferWidth, 1);
    const uint32_t hzbHeight      = std::max(gbufferHeight, 1);
    if (!gpuDrivenHzbBuffer_ || gpuDrivenHzbWidth_ != hzbWidth || gpuDrivenHzbHeight_ != hzbHeight) {
        gpuDrivenHzbWidth_  = hzbWidth;
        gpuDrivenHzbHeight_ = hzbHeight;
        gpuDrivenHzbOffsets_.clear();
        struct alignas(256) MipParams {
            HzbBuildParams build;
        };
        static_assert(sizeof(MipParams) == 256);
        std::array<MipParams, kMaxHzbMips> params{};
        uint32_t                           previousWidth  = hzbWidth;
        uint32_t                           previousHeight = hzbHeight;
        uint32_t words = kHzbHeaderWords;
        for (uint32_t w = hzbWidth, h = hzbHeight; gpuDrivenHzbOffsets_.size() < kMaxHzbMips;
             w = std::max(w >> 1u, 1u), h = std::max(h >> 1u, 1u)) {
            const auto mip           = static_cast<uint32_t>(gpuDrivenHzbOffsets_.size());
            params[mip].build.info   = glm::uvec4(mip, w, h, mip ? gpuDrivenHzbOffsets_.back() : 0u);
            params[mip].build.source = glm::uvec4(previousWidth, previousHeight, 0u, 0u);
            previousWidth            = w;
            previousHeight           = h;
            gpuDrivenHzbOffsets_.push_back(words - kHzbHeaderWords);
            words += w * h;
            if (w == 1 && h == 1) break;
        }
        if (!gpuDrivenHzbParamsBuffer_) {
            WGPUBufferDescriptor bd{};
            bd.label                  = label("eve_gpu_driven_hzb_params");
            bd.size                   = sizeof(params);
            bd.usage                  = WGPUBufferUsage_CopyDst | WGPUBufferUsage_Uniform;
            gpuDrivenHzbParamsBuffer_ = device.CreateBuffer(reinterpret_cast<const wgpu::BufferDescriptor*>(&bd));
        }
        queue.WriteBuffer(gpuDrivenHzbParamsBuffer_, 0, params.data(), gpuDrivenHzbOffsets_.size() * sizeof(MipParams));
        WGPUBufferDescriptor hzbBd{};
        hzbBd.label           = label("eve_gpu_driven_hzb");
        hzbBd.size            = uint64_t(words) * sizeof(uint32_t);
        gpuDrivenHzbCapacity_ = hzbBd.size;
        hzbBd.usage           = WGPUBufferUsage_CopyDst | WGPUBufferUsage_Storage;
        gpuDrivenHzbBuffer_   = device.CreateBuffer(reinterpret_cast<const wgpu::BufferDescriptor*>(&hzbBd));
        queue.WriteBuffer(gpuDrivenHzbBuffer_, 0, gpuDrivenHzbOffsets_.data(),
                          gpuDrivenHzbOffsets_.size() * sizeof(uint32_t));
        recreateGroups = true;
    }

    const uint64_t inputBytes = uint64_t(instanceCount) * sizeof(CullInput);
    if (!gpuDrivenInputBuffer_ || gpuDrivenInputCapacity_ < inputBytes) {
        gpuDrivenInputCapacity_ = grownCapacity(gpuDrivenInputCapacity_, inputBytes);
        WGPUBufferDescriptor bd{};
        bd.label              = label("eve_gpu_driven_inputs");
        bd.size               = gpuDrivenInputCapacity_;
        bd.usage              = WGPUBufferUsage_CopyDst | WGPUBufferUsage_Storage;
        gpuDrivenInputBuffer_ = device.CreateBuffer(reinterpret_cast<const wgpu::BufferDescriptor*>(&bd));
        recreateGroups        = true;
    }
    const uint64_t visibleBytes = uint64_t(instanceCount) * sizeof(VisibleInstance);
    if (!gpuDrivenVisibleBuffer_ || gpuDrivenVisibleCapacity_ < visibleBytes) {
        gpuDrivenVisibleCapacity_ = grownCapacity(gpuDrivenVisibleCapacity_, visibleBytes);
        WGPUBufferDescriptor bd{};
        bd.label                = label("eve_gpu_driven_visible");
        bd.size                 = gpuDrivenVisibleCapacity_;
        bd.usage                = WGPUBufferUsage_CopyDst | WGPUBufferUsage_Storage;
        gpuDrivenVisibleBuffer_ = device.CreateBuffer(reinterpret_cast<const wgpu::BufferDescriptor*>(&bd));
        recreateGroups          = true;
    }
    const uint64_t indirectBytes = uint64_t(bucketCount) * sizeof(GpuIndirectCommand);
    if (!gpuDrivenIndirectBuffer_ || gpuDrivenIndirectCapacity_ < indirectBytes) {
        gpuDrivenIndirectCapacity_ = grownCapacity(gpuDrivenIndirectCapacity_, indirectBytes);
        WGPUBufferDescriptor bd{};
        bd.label = label("eve_gpu_driven_indirect");
        bd.size  = gpuDrivenIndirectCapacity_;
        bd.usage =
            WGPUBufferUsage_CopyDst | WGPUBufferUsage_CopySrc | WGPUBufferUsage_Storage | WGPUBufferUsage_Indirect;
        gpuDrivenIndirectBuffer_ = device.CreateBuffer(reinterpret_cast<const wgpu::BufferDescriptor*>(&bd));
        recreateGroups           = true;
    }
    const uint64_t visIndirectBytes = uint64_t(bucketCount) * sizeof(VisIndirectCommand);
    if (!gpuDrivenVisIndirectBuffer_ || gpuDrivenVisIndirectCapacity_ < visIndirectBytes) {
        gpuDrivenVisIndirectCapacity_ = grownCapacity(gpuDrivenVisIndirectCapacity_, visIndirectBytes);
        WGPUBufferDescriptor bd{};
        bd.label                    = label("eve_gpu_driven_vis_indirect");
        bd.size                     = gpuDrivenVisIndirectCapacity_;
        bd.usage                    = WGPUBufferUsage_CopyDst | WGPUBufferUsage_Storage | WGPUBufferUsage_Indirect;
        gpuDrivenVisIndirectBuffer_ = device.CreateBuffer(reinterpret_cast<const wgpu::BufferDescriptor*>(&bd));
        recreateGroups              = true;
    }

    if (recreateGroups || !gpuDrivenComputeBindGroup_) {
        WGPUBindGroupEntry entries[6]{};
        entries[0].binding       = 0;
        entries[0].buffer        = gpuDrivenParamsBuffer_.Get();
        entries[0].size          = sizeof(CullParams);
        entries[1].binding       = 1;
        entries[1].buffer        = gpuDrivenInputBuffer_.Get();
        entries[1].size          = gpuDrivenInputCapacity_;
        entries[2].binding       = 2;
        entries[2].buffer        = gpuDrivenVisibleBuffer_.Get();
        entries[2].size          = gpuDrivenVisibleCapacity_;
        entries[3].binding       = 3;
        entries[3].buffer        = gpuDrivenIndirectBuffer_.Get();
        entries[3].size          = gpuDrivenIndirectCapacity_;
        entries[4].binding       = 4;
        entries[4].buffer        = gpuDrivenVisIndirectBuffer_.Get();
        entries[4].size          = gpuDrivenVisIndirectCapacity_;
        entries[5].binding       = 5;
        entries[5].buffer        = gpuDrivenHzbBuffer_.Get();
        entries[5].size          = gpuDrivenHzbCapacity_;
        WGPUBindGroupDescriptor bgd{};
        bgd.label                  = label("eve_gpu_driven_compute_bg");
        bgd.layout                 = gpuDrivenComputeSetLayout_.Get();
        bgd.entryCount             = 6;
        bgd.entries                = entries;
        gpuDrivenComputeBindGroup_ = device.CreateBindGroup(reinterpret_cast<const wgpu::BindGroupDescriptor*>(&bgd));

        WGPUBindGroupEntry renderEntry{};
        renderEntry.binding = 0;
        renderEntry.buffer  = gpuDrivenVisibleBuffer_.Get();
        renderEntry.size    = gpuDrivenVisibleCapacity_;
        WGPUBindGroupDescriptor rbgd{};
        rbgd.label                = label("eve_gpu_driven_render_bg");
        rbgd.layout               = gpuDrivenRenderSetLayout_.Get();
        rbgd.entryCount           = 1;
        rbgd.entries              = &renderEntry;
        gpuDrivenRenderBindGroup_ = device.CreateBindGroup(reinterpret_cast<const wgpu::BindGroupDescriptor*>(&rbgd));

        for (auto& slot : gbufferSlots) slot.gpuDrivenHzbGroup = nullptr;
    }
    if (gbufferSlots.empty()) {
        gpuDrivenHzbBindGroup_ = nullptr;
        return;
    }
    const uint32_t depthSlot = gbufferDepthValid_ ? lastGbufferSlot : currentFrameSlot();
    auto&          hzbGroup  = gbufferSlots[depthSlot].gpuDrivenHzbGroup;
    if (!hzbGroup) {
        WGPUBindGroupEntry hzbEntries[3]{};
        hzbEntries[0].binding     = 0;
        hzbEntries[0].buffer      = gpuDrivenHzbParamsBuffer_.Get();
        hzbEntries[0].size        = sizeof(HzbBuildParams);
        hzbEntries[1].binding     = 1;
        hzbEntries[1].textureView = gbufferSlots[depthSlot].depthView.Get();
        hzbEntries[2].binding     = 2;
        hzbEntries[2].buffer      = gpuDrivenHzbBuffer_.Get();
        hzbEntries[2].size        = gpuDrivenHzbCapacity_;
        WGPUBindGroupDescriptor hzbBg{};
        hzbBg.label            = label("eve_gpu_driven_hzb_bg");
        hzbBg.layout           = gpuDrivenHzbSetLayout_.Get();
        hzbBg.entryCount       = 3;
        hzbBg.entries          = hzbEntries;
        hzbGroup               = device.CreateBindGroup(reinterpret_cast<const wgpu::BindGroupDescriptor*>(&hzbBg));
    }
    gpuDrivenHzbBindGroup_ = hzbGroup;
}

bool Graphics::gpuDrivenCullBegin(const GpuInstance* instances, uint32_t instanceCount) {
    if (!gpuDrivenEnabled_ || !instances || instanceCount == 0) return false;
    bool reachedBoundSuffix = false;
    for (uint32_t i = 0; i < instanceCount; ++i) {
        const auto& instance = instances[i];
        if (instance.meshId >= gpuDrivenMeshes_.size() || !gpuDrivenMeshes_[instance.meshId]) return false;
        auto* gpu = static_cast<GpuMesh*>(gpuDrivenMeshes_[instance.meshId]->gpuHandle);
        if (!gpu || !gpu->indexBuffer) return false;
        if (instance.flags & kGpuInstanceBoundForward) {
            reachedBoundSuffix = true;
        } else if (reachedBoundSuffix || instance.materialId >= gpuDrivenMaterials_.size() ||
                   !gpuDrivenMaterialUsable(gpuDrivenMaterials_[instance.materialId])) {
            return false;
        }
    }
    gpuDrivenPending_.assign(instances, instances + instanceCount);
    gpuDrivenVisibleCount_ = 0;
    gpuDrivenBuckets_.clear();
    gpuDrivenComputePending_ = false;
    gpuDrivenDrawPending_    = false;
    return true;
}

void Graphics::gpuDrivenCullEmit(const glm::mat4& viewProj, const glm::vec3& eye, float fovYDeg, float nearZ,
                                 float farZ) {
    if (sceneColorWidth > 0 && sceneColorHeight > 0) createSceneColorResources(sceneColorWidth, sceneColorHeight);
    if (gbufferSlots.empty() && sceneColorWidth > 0 && sceneColorHeight > 0)
        createGbufferResources(sceneColorWidth, sceneColorHeight);
    CullParams params{};
    params.viewProj  = viewProj;
    params.planes[0] = glm::row(viewProj, 3) + glm::row(viewProj, 0);
    params.planes[1] = glm::row(viewProj, 3) - glm::row(viewProj, 0);
    params.planes[2] = glm::row(viewProj, 3) + glm::row(viewProj, 1);
    params.planes[3] = glm::row(viewProj, 3) - glm::row(viewProj, 1);
    params.planes[4] = glm::row(viewProj, 2);
    params.planes[5] = glm::row(viewProj, 3) - glm::row(viewProj, 2);
    for (glm::vec4& plane : params.planes) {
        const float length = glm::length(glm::vec3(plane));
        if (length > 1e-6f) plane /= length;
    }
    params.cameraPos = glm::vec4(eye, 1.f);
    params.screen =
        glm::vec4(float(gbufferWidth), float(gbufferHeight), gbufferWidth > 0 ? 1.f / float(gbufferWidth) : 0.f,
                  gbufferHeight > 0 ? 1.f / float(gbufferHeight) : 0.f);
    const float projScaleY = float(gbufferHeight) / (2.f * std::tan(glm::radians(fovYDeg) * 0.5f));
    params.clipNearFar     = glm::vec4(nearZ, farZ, projScaleY, gbufferDepthValid_ ? 1.f : 0.f);
    using BucketKey = std::pair<uint32_t, uint32_t>;
    std::map<BucketKey, std::vector<const GpuInstance*>> grouped;
    for (const GpuInstance& instance : gpuDrivenPending_) {
        if (!(instance.flags & kGpuInstanceBoundForward))
            grouped[{instance.meshId, instance.materialId}].push_back(&instance);
    }

    std::vector<CullInput>          inputs;
    std::vector<GpuIndirectCommand> commands;
    std::vector<VisIndirectCommand> visCommands;
    inputs.reserve(gpuDrivenPending_.size());
    commands.reserve(grouped.size());
    visCommands.reserve(grouped.size());
    uint32_t outputBase = 0;
    for (const auto& [key, bucketInstances] : grouped) {
        Mesh*          mesh        = gpuDrivenMeshes_[key.first];
        Material*      material    = gpuDrivenMaterials_[key.second];
        auto*          gpu         = static_cast<GpuMesh*>(mesh->gpuHandle);
        const uint32_t bucketIndex = static_cast<uint32_t>(gpuDrivenBuckets_.size());
        gpuDrivenBuckets_.push_back({mesh, material, outputBase, static_cast<uint32_t>(bucketInstances.size())});
        GpuIndirectCommand command{};
        command.indexCount = gpu->indexCount;
        // Keep firstInstance zero: it is optional in WebGPU and requires the
        // IndirectFirstInstance feature on adapters that expose it. The
        // bucket's compacted model range is selected through the storage
        // binding offset when drawing.
        command.firstInstance = 0;
        commands.push_back(command);
        VisIndirectCommand visCommand{};
        visCommand.vertexCount   = gpu->indexCount;
        visCommand.firstInstance = 0;
        visCommands.push_back(visCommand);
        for (const GpuInstance* instance : bucketInstances) {
            CullInput input{};
            input.model           = instance->model;
            input.color           = instance->color;
            input.terrainWave     = instance->terrainWave;
            input.terrainWaveTint = instance->terrainWaveTint;
            input.bounds          = mesh->hasBounds()
                                        ? glm::vec4(mesh->boundsCx, mesh->boundsCy, mesh->boundsCz, mesh->boundsRadius)
                                        : glm::vec4(0.f, 0.f, 0.f, 1e20f);
            input.bucket          = bucketIndex;
            input.outputBase      = outputBase;
            inputs.push_back(input);

            const glm::vec3 center = glm::vec3(input.model * glm::vec4(glm::vec3(input.bounds), 1.f));
            const float     scale =
                std::max({glm::length(glm::vec3(input.model[0])), glm::length(glm::vec3(input.model[1])),
                          glm::length(glm::vec3(input.model[2]))});
            bool visible = true;
            for (const glm::vec4& plane : params.planes) {
                if (glm::dot(glm::vec3(plane), center) + plane.w < -input.bounds.w * scale) {
                    visible = false;
                    break;
                }
            }
            if (visible) ++gpuDrivenVisibleCount_;
        }
        // Storage-buffer binding offsets are aligned to WebGPU's common
        // 256-byte limit. Sixteen 208-byte records advance by 3328 bytes,
        // keeping every bucket offset aligned.
        outputBase += (static_cast<uint32_t>(bucketInstances.size()) + 15u) & ~uint32_t(15u);
    }

    params.counts.y = static_cast<uint32_t>(commands.size());
    gpuDrivenBoundStarts_.clear();
    gpuDrivenBatchBases_.clear();
    const GpuInstance* previous = nullptr;
    for (const GpuInstance& instance : gpuDrivenPending_) {
        if (!(instance.flags & kGpuInstanceBoundForward)) continue;
        const auto sphere = instance.reflectionProbeCenter[0];
        if (sphere.w <= 0.f ||
            std::all_of(std::begin(params.planes), std::end(params.planes), [&](const glm::vec4& plane) {
                return glm::dot(glm::vec3(plane), glm::vec3(sphere)) + plane.w >= -sphere.w;
            }))
            ++gpuDrivenVisibleCount_;
        const auto* gpu = static_cast<GpuMesh*>(gpuDrivenMeshes_[instance.meshId]->gpuHandle);
        CullInput   input{};
        // These bounds already include the object's transform. The compacted instance
        // is unused because the forward vertex shader consumes its own draw resources.
        input.bounds     = instance.reflectionProbeCenter[0];
        const bool groupedDraw  = instance.flags & kGpuInstanceBoundBatch;
        const bool continuation = groupedDraw && previous && (previous->flags & kGpuInstanceBoundBatch) &&
                                  previous->materialId == instance.materialId && previous->meshId == instance.meshId;
        if (!continuation) {
            gpuDrivenBoundStarts_.push_back(static_cast<uint32_t>(&instance - gpuDrivenPending_.data()));
            gpuDrivenBatchBases_.push_back(groupedDraw ? outputBase : kInvalidGpuDrivenSlot);
            commands.push_back({gpu->indexCount, 0, 0, 0, 0});
        }
        if (groupedDraw) {
            input.grouped    = 1;
            input.model      = instance.model;
            input.outputBase = gpuDrivenBatchBases_.back();
            ++outputBase;
        }
        previous     = &instance;
        input.bucket = static_cast<uint32_t>(commands.size() - 1);
        inputs.push_back(input);
    }
    ensureGpuDrivenResources(std::max(outputBase, static_cast<uint32_t>(inputs.size())),
                             static_cast<uint32_t>(commands.size()));
    params.hzbInfo =
        glm::vec4(float(gpuDrivenHzbOffsets_.size() - 1u), 0.f, float(gpuDrivenHzbWidth_), float(gpuDrivenHzbHeight_));
    params.counts.x = static_cast<uint32_t>(inputs.size());
    queue.WriteBuffer(gpuDrivenParamsBuffer_, 0, &params, sizeof(params));
    queue.WriteBuffer(gpuDrivenInputBuffer_, 0, inputs.data(), inputs.size() * sizeof(CullInput));
    queue.WriteBuffer(gpuDrivenIndirectBuffer_, 0, commands.data(), commands.size() * sizeof(GpuIndirectCommand));
    if (!visCommands.empty())
        queue.WriteBuffer(gpuDrivenVisIndirectBuffer_, 0, visCommands.data(),
                          visCommands.size() * sizeof(VisIndirectCommand));
    gpuDrivenDispatchCount_   = static_cast<uint32_t>(inputs.size());
    gpuDrivenLastBucketCount_ = static_cast<uint32_t>(commands.size());
    gpuDrivenComputePending_  = !inputs.empty() && !commands.empty();
}

uint32_t Graphics::debugGpuDrivenGpuVisibleCount() {
#if defined(__EMSCRIPTEN__)
    return gpuDrivenVisibleCount_;
#else
    if (!gpuDrivenIndirectBuffer_ || gpuDrivenLastBucketCount_ == 0) return 0;
    const uint64_t       size = uint64_t(gpuDrivenLastBucketCount_) * sizeof(GpuIndirectCommand);
    WGPUBufferDescriptor bd{};
    bd.label                     = label("eve_gpu_driven_debug_readback");
    bd.size                      = size;
    bd.usage                     = WGPUBufferUsage_CopyDst | WGPUBufferUsage_MapRead;
    wgpu::Buffer         dst     = device.CreateBuffer(reinterpret_cast<const wgpu::BufferDescriptor*>(&bd));
    wgpu::CommandEncoder encoder = device.CreateCommandEncoder();
    encoder.CopyBufferToBuffer(gpuDrivenIndirectBuffer_, 0, dst, 0, size);
    wgpu::CommandBuffer command = encoder.Finish();
    queue.Submit(1, &command);

    struct MapState {
        bool ok = false;
    } state;
    WGPUBufferMapCallbackInfo callback{};
    callback.mode     = WGPUCallbackMode_WaitAnyOnly;
    callback.callback = [](WGPUMapAsyncStatus status, WGPUStringView, void* userdata1, void*) {
        static_cast<MapState*>(userdata1)->ok = status == WGPUMapAsyncStatus_Success;
    };
    callback.userdata1        = &state;
    WGPUFuture         future = wgpuBufferMapAsync(dst.Get(), WGPUMapMode_Read, 0, size, callback);
    WGPUFutureWaitInfo wait{};
    wait.future = future;
    (void)wgpuInstanceWaitAny(instance.Get(), 1, &wait, UINT64_MAX);
    if (!state.ok) return 0;
    const auto* commands = static_cast<const GpuIndirectCommand*>(dst.GetConstMappedRange(0, size));
    uint32_t    visible  = 0;
    if (commands) {
        for (uint32_t i = 0; i < gpuDrivenLastBucketCount_; ++i) visible += commands[i].instanceCount;
    }
    dst.Unmap();
    return visible;
#endif
}

Result<void> Graphics::drawGpuDrivenBoundForward(uint32_t ordinal, Mesh& mesh, const glm::mat4& model, Texture* texture,
                                                 const Color& tint, Shader* shader) {
    const size_t boundCount = gpuDrivenLastBucketCount_ >= gpuDrivenBuckets_.size()
                                  ? gpuDrivenLastBucketCount_ - gpuDrivenBuckets_.size()
                                  : 0;
    if (!mesh.gpuHandle || !gpuDrivenComputePending_ || ordinal >= boundCount || boundCount > gpuDrivenPending_.size())
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "Forward draw outside submitted range"));
    const auto& source = gpuDrivenPending_[gpuDrivenBoundStarts_[ordinal]];
    if (gpuDrivenMeshes_[source.meshId] != &mesh)
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "Forward draw mesh differs from submitted mesh"));
    const auto base = gpuDrivenBatchBases_[ordinal];
    drawMeshShader(&mesh, base == kInvalidGpuDrivenSlot ? model : glm::mat4(1.f), texture, tint, shader);
    mesh3dDraws.back().compactedBase  = base;
    mesh3dDraws.back().indirectBucket = static_cast<uint32_t>(gpuDrivenBuckets_.size()) + ordinal;
    return Result<void>::success();
}

void Graphics::recordMeshIndexed(wgpu::RenderPassEncoder pass, uint32_t indexCount, uint32_t bucket) {
    if (bucket == kInvalidGpuDrivenSlot) {
        pass.DrawIndexed(indexCount, 1, 0, 0, 0);
        return;
    }
    pass.DrawIndexedIndirect(gpuDrivenIndirectBuffer_, uint64_t(bucket) * sizeof(GpuIndirectCommand));
    ++boundForwardDrawCount_;
}

void Graphics::gpuDrivenDrawOpaque() {
    if (!gpuDrivenComputePending_ || gpuDrivenBuckets_.empty()) return;
    frameHad3DThisFrame   = true;
    frameHad3D            = true;
    gpuDrivenDrawPending_ = true;
}

void Graphics::recordGpuDrivenCompute(wgpu::CommandEncoder encoder) {
    if ((gpuDrivenComputePending_ || gpuDrivenVgComputePending_) && gbufferDepthValid_ && gpuDrivenHzbPipeline_ &&
        gpuDrivenHzbBindGroup_) {
        uint32_t width  = gpuDrivenHzbWidth_;
        uint32_t height = gpuDrivenHzbHeight_;
        for (uint32_t mip = 0; mip < gpuDrivenHzbOffsets_.size(); ++mip) {
            wgpu::ComputePassEncoder hzbPass = encoder.BeginComputePass();
            hzbPass.SetPipeline(gpuDrivenHzbPipeline_);
            const uint32_t dynamicOffset = mip * 256u;
            hzbPass.SetBindGroup(0, gpuDrivenHzbBindGroup_, 1, &dynamicOffset);
            hzbPass.DispatchWorkgroups((width + 7u) / 8u, (height + 7u) / 8u, 1);
            hzbPass.End();
            width  = std::max(width >> 1u, 1u);
            height = std::max(height >> 1u, 1u);
        }
    }
    if (gpuDrivenComputePending_ && gpuDrivenCullPipeline_ && gpuDrivenComputeBindGroup_) {
        wgpu::ComputePassEncoder pass = encoder.BeginComputePass();
        pass.SetPipeline(gpuDrivenCullPipeline_);
        pass.SetBindGroup(0, gpuDrivenComputeBindGroup_, 0, nullptr);
        pass.DispatchWorkgroups((gpuDrivenDispatchCount_ + 63u) / 64u, 1, 1);
        pass.End();
        gpuDrivenComputePending_ = false;
        gpuDrivenPending_.clear();
    }
    recordGpuDrivenVgCompute(encoder);
}

void Graphics::flushGpuDrivenDraws(wgpu::RenderPassEncoder pass, bool canvasTarget, bool hdrCanvas) {
    if (!gpuDrivenDrawPending_ ||
        (gpuDrivenResidentDrawPending_ ? !gpuDrivenResidentBuffer_ : !gpuDrivenVisibleBuffer_))
        return;
    auto& arena = currentUboArena();
    ensureUboArena(arena, arena.used + gpuDrivenBuckets_.size() * 2048);
    const wgpu::RenderPipeline& pipeline =
        gpuDrivenResidentDrawPending_
            ? (canvasTarget ? (hdrCanvas ? gpuDrivenResidentHdrCanvasPipeline_
                                         : gpuDrivenResidentCanvasPipeline_)
                            : gpuDrivenResidentRenderPipeline_)
            : (canvasTarget ? (hdrCanvas ? gpuDrivenHdrCanvasPipeline_ : gpuDrivenCanvasPipeline_)
                            : gpuDrivenRenderPipeline_);
    if (!pipeline) return;
    pass.SetPipeline(pipeline);
    gpuDrivenLastIndirectDrawCount_ = 0;

    for (uint32_t i = 0; i < gpuDrivenBuckets_.size(); ++i) {
        const GpuDrivenBucket& bucket   = gpuDrivenBuckets_[i];
        auto*                  gpu      = static_cast<GpuMesh*>(bucket.mesh->gpuHandle);
        Material*              material = bucket.material;
        if (!gpu || !gpu->vertexBuffer || !gpu->indexBuffer || !material) continue;

        Mesh3DUBO ubo{};
        ubo.mvp          = mesh3dViewProj;
        ubo.model        = glm::mat4(1.f);
        ubo.lightDir     = glm::vec4(glm::vec3(mesh3dLighting.lights[0].posRadius), float(mesh3dLighting.count));
        ubo.lightColor   = mesh3dLighting.lights[0].color;
        ubo.lightColor.w = mesh3dEnvIntensity;
        ubo.tint = glm::vec4(material->getTintR(), material->getTintG(), material->getTintB(), material->getTintA());
        ubo.cameraPos = glm::vec4(mesh3dCameraPos, material->getRoughness());
        ubo.ambient   = glm::vec4(glm::vec3(mesh3dLighting.ambient), material->getMetallic());
        for (int light = 0; light < Lighting3DPack::kMaxLights; ++light)
            ubo.lights[light] = mesh3dLighting.lights[light];
        ubo.texBomb        = glm::vec4(material->getTexCellBombScale(), material->getTexCellBombStrength(),
                                       material->getTexCellBombRotation(), 0.f);
        ubo.parallax       = glm::vec4(material->getParallaxScale(), material->getParallaxMinLayers(),
                                       material->getParallaxMaxLayers(), 0.f);
        const float ao     = renderControl_ && renderControl_->isEnabled("ao") ? mesh3dSsaoIntensity : 0.f;
        const float surfaceCode = material->surfaceMode() == SurfaceMode::Masked ? 1.f : 0.f;
        ubo.surface = glm::vec4(surfaceCode, material->getAlphaCutoff(), ao,
                                material->getCameraFacing() ? 1.f : 0.f);
        ubo.view           = mesh3dView;
        ubo.clipInfo       = glm::vec4(mesh3dNear, mesh3dFar, 0.f, 0.f);
        ubo.cloud          = mesh3dCloud;
        ubo.cloudWind      = mesh3dCloudWind;
        ubo.envProbeCenter = glm::vec4(mesh3dEnvProbeCenter, 1.f);
        ubo.envProbeExtent = glm::vec4(mesh3dEnvProbeExtent, 0.f);
        for (int probeIndex = 0; probeIndex < ReflectionProbeUpload::kMaxProbes; ++probeIndex) {
            if (probeIndex >= mesh3dReflectionProbes.count) continue;
            const auto& probe    = mesh3dReflectionProbes.probes[probeIndex];
            GpuTexture* gpuProbe = gpuForTexture(probe.cubemap);
            if (!gpuProbe || !gpuProbe->isCube) continue;
            ubo.reflectionProbeCenter[probeIndex] = glm::vec4(probe.center, probe.intensity);
            ubo.reflectionProbeExtent[probeIndex] = glm::vec4(probe.extent, probe.blendDistance);
        }

        const uint32_t frameOffset  = arena.alloc(sizeof(Mesh3DUBO), 256);
        const uint32_t shadowOffset = arena.alloc(sizeof(ShadowUBO), 256);
        queue.WriteBuffer(arena.buffer, frameOffset, &ubo, sizeof(ubo));
        ShadowUBO shadow = mesh3dShadows.ubo;
        if (!mesh3dShadows.active || !material->getReceiveShadow()) shadow.bias.y = 0.f;
        queue.WriteBuffer(arena.buffer, shadowOffset, &shadow, sizeof(shadow));

        GpuTexture*     depth = mesh3dSceneDepthTexture ? gpuForTexture(mesh3dSceneDepthTexture) : flatDepthTexture3D;
        wgpu::BindGroup bindGroup =
            makeMeshBindGroup(gpuForTexture(material->getAlbedoTexture()), gpuForTexture(material->getNormalTexture()),
                              gpuForTexture(mesh3dEnvTexture), gpuForTexture(material->getHeightTexture()), depth,
                              nullptr, frameOffset, shadowOffset, 0, uploadSkinPalette(nullptr));
        const uint32_t offsets[3] = {frameOffset, shadowOffset, 0};
        pass.SetBindGroup(0, bindGroup, 3, offsets);
        WGPUBindGroupEntry modelEntry{};
        modelEntry.binding = 0;
        modelEntry.buffer  = gpuDrivenResidentDrawPending_ ? gpuDrivenResidentBuffer_ : gpuDrivenVisibleBuffer_.Get();
        modelEntry.offset =
            gpuDrivenResidentDrawPending_ ? gpuDrivenResidentOffset_ :
                                            uint64_t(bucket.outputBase) * sizeof(VisibleInstance);
        modelEntry.size =
            gpuDrivenResidentDrawPending_ ? gpuDrivenResidentSize_ :
                                            uint64_t(bucket.inputCount) * sizeof(VisibleInstance);
        WGPUBindGroupDescriptor modelDesc{};
        modelDesc.layout     = gpuDrivenRenderSetLayout_.Get();
        modelDesc.entryCount = 1;
        modelDesc.entries    = &modelEntry;
        wgpu::BindGroup modelGroup =
            device.CreateBindGroup(reinterpret_cast<const wgpu::BindGroupDescriptor*>(&modelDesc));
        pass.SetBindGroup(1, modelGroup, 0, nullptr);
        pass.SetVertexBuffer(0, gpu->vertexBuffer, 0, uint64_t(gpu->vertexCount) * gpu->vertexStride);
        const uint64_t indexBytes = gpu->indexFormat == wgpu::IndexFormat::Uint16 ? 2u : 4u;
        pass.SetIndexBuffer(gpu->indexBuffer, gpu->indexFormat, 0, uint64_t(gpu->indexCount) * indexBytes);
        pass.DrawIndexedIndirect(gpuDrivenIndirectBuffer_, uint64_t(i) * sizeof(GpuIndirectCommand));
        ++gpuDrivenLastIndirectDrawCount_;
    }
    gpuDrivenDrawPending_         = false;
    gpuDrivenResidentDrawPending_ = false;
    gpuDrivenResidentBuffer_      = nullptr;
    gpuDrivenResidentOffset_      = 0;
    gpuDrivenResidentSize_        = 0;
    gpuDrivenBuckets_.clear();
}

}  // namespace eve::graphics::webgpu
