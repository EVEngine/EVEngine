#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <glm/ext/vector_uint4_sized.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>
#include <map>
#include <memory>
#include <optional>
#include <unordered_map>
#include <vector>
#include "common/Capability.h"
#include "common/Export.h"
#include "common/FrameCapture.h"
#include "common/GpuTimer.h"
#include "graphics/Batcher.h"
#include "graphics/ClusteredLight.h"
#include "graphics/GpuParticles.h"
#include "graphics/Graphics.h"
#include "graphics/GraphicsRgb.h"
#include "graphics/GraphicsVisibility.h"
#include "graphics/Light.h"
#include "graphics/Mesh.h"
#include "graphics/PbrSurface.h"
#include "graphics/PrimitiveTypes.h"
#include "graphics/RayTracingCaps.h"
#include "graphics/ReflectionProbeUpload.h"
#include "graphics/Shader.h"
#include "graphics/Shadow.h"
#include "graphics/ShadowScheme.h"
#include "graphics/Texture.h"
#include "graphics/vulkan/ComputePass.h"
#include "graphics/vulkan/FrameArena.h"
#include "graphics/vulkan/FrameGraphJobs.h"
#include "graphics/vulkan/GpuDriven.h"
#include "vkbuilder.hpp"
#include "vkbuilder/framegraph.hpp"

namespace eve::graphics::vulkan {

class OffscreenCanvas;

#if defined(VKB_ENABLE_VMA)
/** @brief Owns the backend VMA allocator; destroyed after all Graphics resources. */
class VmaAllocatorOwner {
public:
    /** @brief Constructs a VmaAllocatorOwner. */
    VmaAllocatorOwner() = default;
    /** @brief Releases VmaAllocatorOwner resources. */
    ~VmaAllocatorOwner();
    VmaAllocatorOwner(const VmaAllocatorOwner &) = delete;
    VmaAllocatorOwner &operator=(const VmaAllocatorOwner &) = delete;

    /** @brief Create the allocator for an already-created Vulkan device. */
    void create(const vkb::Instance &instance, const vkb::PhysicalDevice &physicalDevice,
                vkb::Device &device);

private:
    VmaAllocator allocator_ = VK_NULL_HANDLE;
};
#endif

/** @brief ColorVertex public API. */
struct ColorVertex {
    glm::vec2 pos;
    glm::vec4 color;

    /** @brief Returns the binding description. */
    static vk::VertexInputBindingDescription getBindingDescription(uint32_t binding) {
        vk::VertexInputBindingDescription b{};
        b.binding = binding;
        b.stride = sizeof(ColorVertex);
        b.inputRate = vk::VertexInputRate::eVertex;
        return b;
    }
    /** @brief Returns the attribute description. */
    static std::vector<vk::VertexInputAttributeDescription> getAttributeDescription(uint32_t binding) {
        return {
            {0, binding, vk::Format::eR32G32Sfloat, offsetof(ColorVertex, pos)},
            {1, binding, vk::Format::eR32G32B32A32Sfloat, offsetof(ColorVertex, color)},
        };
    }
};

/** @brief Clip-space vertex emitted by the backend-neutral primitive tessellator. */
struct Primitive3DVertex {
    glm::vec4 clipPosition;
    glm::vec4 color;

    /** @brief Returns the binding description. */
    static vk::VertexInputBindingDescription getBindingDescription(uint32_t binding) {
        return {binding, sizeof(Primitive3DVertex), vk::VertexInputRate::eVertex};
    }
    /** @brief Returns the attribute description. */
    static std::vector<vk::VertexInputAttributeDescription> getAttributeDescription(uint32_t binding) {
        return {{0, binding, vk::Format::eR32G32B32A32Sfloat, offsetof(Primitive3DVertex, clipPosition)},
                {1, binding, vk::Format::eR32G32B32A32Sfloat, offsetof(Primitive3DVertex, color)}};
    }
};

/** @brief TexturedVertex public API. */
struct TexturedVertex {
    glm::vec2 pos;
    glm::vec4 color;
    glm::vec2 uv;

    /** @brief Returns the binding description. */
    static vk::VertexInputBindingDescription getBindingDescription(uint32_t binding) {
        vk::VertexInputBindingDescription b{};
        b.binding = binding;
        b.stride = sizeof(TexturedVertex);
        b.inputRate = vk::VertexInputRate::eVertex;
        return b;
    }
    /** @brief Returns the attribute description. */
    static std::vector<vk::VertexInputAttributeDescription> getAttributeDescription(uint32_t binding) {
        return {
            {0, binding, vk::Format::eR32G32Sfloat, offsetof(TexturedVertex, pos)},
            {1, binding, vk::Format::eR32G32B32A32Sfloat, offsetof(TexturedVertex, color)},
            {2, binding, vk::Format::eR32G32Sfloat, offsetof(TexturedVertex, uv)},
        };
    }
};

/** @brief Backend-internal textured rectangle queued by a UI presenter. */
struct UiTextureDraw {
    Texture *texture = nullptr;
    float x = 0.f;
    float y = 0.f;
    float w = 0.f;
    float h = 0.f;
    float u0 = 0.f;
    float v0 = 0.f;
    float u1 = 1.f;
    float v1 = 1.f;
    Color tint{1.f, 1.f, 1.f, 1.f};
    float clipX = 0.f;
    float clipY = 0.f;
    float clipW = 0.f;
    float clipH = 0.f;
    bool opaque = false;
};

/** @brief MeshVertex public API. */
struct MeshVertex {
    glm::vec3 pos;
    glm::vec3 normal;
    glm::vec2 uv;
    glm::u16vec4 joints{0};
    glm::vec4 weights{0.f};
    glm::vec4 color{1.f};
    // Optional imported tangent basis; w=0 explicitly denotes an absent stream.
    glm::vec4 tangent{0.f};

    /** @brief Returns the binding description. */
    static vk::VertexInputBindingDescription getBindingDescription(uint32_t binding) {
        vk::VertexInputBindingDescription b{};
        b.binding = binding;
        b.stride = sizeof(MeshVertex);
        b.inputRate = vk::VertexInputRate::eVertex;
        return b;
    }
    /** @brief Returns the attribute description. */
    static std::vector<vk::VertexInputAttributeDescription> getAttributeDescription(uint32_t binding) {
        return {
            {0, binding, vk::Format::eR32G32B32Sfloat, offsetof(MeshVertex, pos)},
            {1, binding, vk::Format::eR32G32B32Sfloat, offsetof(MeshVertex, normal)},
            {2, binding, vk::Format::eR32G32Sfloat, offsetof(MeshVertex, uv)},
            {3, binding, vk::Format::eR16G16B16A16Uint, offsetof(MeshVertex, joints)},
            {4, binding, vk::Format::eR32G32B32A32Sfloat, offsetof(MeshVertex, weights)},
            {5, binding, vk::Format::eR32G32B32A32Sfloat, offsetof(MeshVertex, color)},
            {6, binding, vk::Format::eR32G32B32A32Sfloat, offsetof(MeshVertex, tangent)},
        };
    }
};

/** @brief Mesh3DUBO public API. */
struct Mesh3DUBO {
    // Layout prefix matches legacy custom Mesh3D shaders (toon etc.).
    glm::mat4 mvp{1.f};
    glm::mat4 model{1.f};
    glm::vec4 lightDir{0.4f, 1.f, 0.3f, 0.f};   // xyz = primary dir; w = lightCount
    glm::vec4 lightColor{1.f, 1.f, 1.f, 0.f};    // rgb = primary color; w = envIntensity (IBL)
    glm::vec4 tint{1.f, 1.f, 1.f, 1.f};
    glm::vec4 cameraPos{0.f, 0.f, 3.f, 0.45f};    // xyz = eye; w = roughness
    glm::vec4 ambient{0.12f, 0.12f, 0.14f, 0.f}; // rgb = ambient; w = metallic
    Light3DGpu lights[Lighting3DPack::kMaxLights]{};
    // Appended: custom shaders that only read the prefix stay valid (buffer may be larger).
    glm::vec4 texBomb{4.f, 0.f, 1.f, 0.f}; // x=cellScale, y=strength (0=off), z=rotAmount
    glm::vec4 parallax{0.f, 8.f, 32.f, 0.f}; // x=scale (0=off), y=minLayers, z=maxLayers
    glm::mat4 view{1.f};                     // camera view (CSM / view-space depth)
    glm::vec4 clipInfo{0.1f, 100.f, 0.f, 0.f}; // x=near, y=far (linear depth in scene color A)
    // Dynamic cloud shadows on ground. cloud.x=strength (0=off), y=world cell size,
    // z=time, w=unused; cloudWind.xy=wind velocity (world/s), z=coverage, w=detail.
    glm::vec4 cloud{0.f, 1.5f, 0.f, 0.f};
    glm::vec4 cloudWind{4.f, 0.f, 0.55f, 0.5f};
    glm::vec4 virtualTexture{0.f}; // enabled, pageCountX, pageCountY, border/extent
    glm::vec4 virtualAtlas{0.f};   // slotsX, slotsY
    // GPU-driven only: x = bindless env cubemap slot, y = envIntensity.
    // Appended after the legacy prefix so legacy shaders are unaffected.
    glm::vec4 bindlessEnv{0.f, 0.f, 0.f, 0.f};
    glm::vec4 envProbeCenter{0.f};
    glm::vec4 envProbeExtent{0.f};
    glm::vec4 skinInfo{0.f};
    glm::vec4 reflectionProbeCenter[ReflectionProbeUpload::kMaxProbes]{};
    glm::vec4 reflectionProbeExtent[ReflectionProbeUpload::kMaxProbes]{};
    glm::vec4 diffuseProbeSh[9]{};
    glm::vec4 diffuseProbeInfo{0.f};  // x = enabled
    glm::vec4 diffuseVolumePosition[Lighting3DPack::kMaxDiffuseVolumeProbes]{};
    glm::vec4 diffuseVolumeExtent[Lighting3DPack::kMaxDiffuseVolumeProbes]{};
    glm::vec4 diffuseVolumeSh[Lighting3DPack::kMaxDiffuseVolumeProbes * 9]{};
    glm::vec4 diffuseVolumeInfo{0.f};  // x = probe count
    glm::vec4 lodFade{1.f, 0.f, 0.f, 0.f}; // coverage, complementary pattern, enabled
};

/** @brief SkinPassUBO public API. */
struct SkinPassUBO {
    glm::mat4 mvp{1.f};
    glm::mat4 model{1.f};
    glm::vec4 clip{0.f};
    glm::vec4 skinInfo{0.f};
};
static_assert(sizeof(SkinPassUBO) == 160, "SkinPassUBO must match std140 shaders");

/** @brief DeferredLightingUBO public API. */
struct DeferredLightingUBO {
    glm::mat4 invViewProj{1.f};
    glm::mat4 view{1.f};
    glm::vec4 lightDir{0.4f, 1.f, 0.3f, 0.f};
    glm::vec4 lightColor{1.f, 1.f, 1.f, 0.f};
    glm::vec4 cameraPos{0.f, 0.f, 3.f, 0.f};
    glm::vec4 ambient{0.12f, 0.12f, 0.14f, 0.f};
    glm::vec4 gridInfo{16.f, 9.f, 24.f, 0.f};
    glm::vec4 clipInfo{0.1f, 100.f, 1.f, 1.f};
};
static_assert(sizeof(DeferredLightingUBO) == 224, "DeferredLightingUBO must match std140 shader");

/** @brief Mesh3DClusteredUBO public API. */
struct Mesh3DClusteredUBO {
    glm::mat4 mvp{1.f};
    glm::mat4 model{1.f};
    glm::mat4 view{1.f};
    glm::vec4 lightDir{0.4f, 1.f, 0.3f, 0.f};
    glm::vec4 lightColor{1.f, 1.f, 1.f, 0.f};  // rgb = primary; w = envIntensity
    glm::vec4 tint{1.f, 1.f, 1.f, 1.f};
    glm::vec4 cameraPos{0.f, 0.f, 3.f, 0.45f};
    glm::vec4 ambient{0.12f, 0.12f, 0.14f, 0.f};
    glm::vec4 gridInfo{16.f, 9.f, 24.f, 0.f};
    glm::vec4 clipInfo{0.1f, 100.f, 1.f, 1.f};
    glm::vec4 texBomb{4.f, 0.f, 1.f, 0.f}; // x=cellScale, y=strength (0=off), z=rotAmount
    glm::vec4 parallax{0.f, 8.f, 32.f, 0.f}; // x=scale (0=off), y=minLayers, z=maxLayers
    glm::vec4 virtualTexture{0.f};
    glm::vec4 virtualAtlas{0.f};
    glm::vec4 envProbeCenter{0.f};
    glm::vec4 envProbeExtent{0.f};
    glm::vec4 reflectionProbeCenter[ReflectionProbeUpload::kMaxProbes]{};
    glm::vec4 reflectionProbeExtent[ReflectionProbeUpload::kMaxProbes]{};
};

/** @brief GpuTexture public API. */
struct GpuTexture {
    vkb::TextureImage2D image;
    vkb::GenericImage arrayImage;
    vkb::GenericImage   cubeImage;
    /** @brief HDR probe cube (attachment + storage + transfer); empty when unused. */
    vkb::CubemapRenderTarget hdrCube;
    bool isCube = false;
    bool isArray = false;
    bool isVolume = false;
    bool                     isHDR    = false;
    vk::Sampler sampler;
    bool                   sharedSampler = false;
    vkb::BoundSet descriptorSet;
    vk::ImageView viewOverride{};
    int width = 0;
    int height = 0;
    uint32_t mipLevels = 1;
    TextureSampler samplerState{};
    /** @brief Globally unique identity of the last completed owned RGBA8 upload; zero is unavailable. */
    uint64_t contentIdentity = 0;
    /** @brief Bindless texture-array slot (stage 0 GPU-driven path). */
    uint32_t bindlessIndex2D = kInvalidBindlessSlot;
    uint32_t bindlessIndexCube = kInvalidBindlessSlot;

    /** @brief Image view. */
    vk::ImageView imageView() const {
        if (viewOverride) return viewOverride;
        if (isHDR && hdrCube.valid()) return hdrCube.cubeView();
        if (isArray || isVolume) return arrayImage.imageView();
        return isCube ? cubeImage.imageView() : image.imageView();
    }
};

/** @brief GpuMesh public API. */
struct GpuMesh {
    /** @brief Ring copies for per-frame updated meshes (skin/morph/sprite
     *  stack). Writing the next copy never races with in-flight frames, so
     *  dynamic updates need no device-wide wait. Only allocated once a mesh
     *  is actually updated (static meshes keep a single copy). */
    static constexpr size_t                                 kDynamicVertexCopies = 3;
    vkb::HostVertexBuffer                                   vertices;
    vkb::GenericBuffer                                      indices;
    std::array<vkb::HostVertexBuffer, kDynamicVertexCopies> dynVertices;
    std::array<vkb::GenericBuffer, kDynamicVertexCopies>    dynIndices;
    /** @brief CPU index copy for dynamic meshes (also normalizes 16-bit
     *  static indices to 32-bit ring buffers). */
    std::vector<uint32_t> cpuIndices;
    std::vector<MeshVertex> updateVertices;
    /** @brief Number of dynamic updates; ring slot = count % kDynamicVertexCopies. */
    uint64_t      dynamicWriteCount = 0;
    bool          dynamic           = false;
    // Borrowed only while drawMeshResidentVertices records one draw.
    vk::Buffer     residentVertexOverride{};
    vk::DeviceSize residentVertexOffset = 0;
    uint32_t      vertexCount       = 0;
    uint32_t      indexCount        = 0;
    vk::IndexType indexType         = vk::IndexType::eUint32;
    /** @brief Index into the GPU mesh table (GpuMeshRecord). */
    uint32_t gpuRecordIndex = kInvalidBindlessSlot;
    /** @brief CPU-side record for this mesh (bounds/ranges); uploaded by registerMeshRecord. */
    GpuMeshRecord record;
};

struct MeshShaderResources;
/** @brief MeshShaderResourcesDeleter public API. */
struct MeshShaderResourcesDeleter {
    /** @brief Operator . */
    void operator()(MeshShaderResources *resources) const noexcept;
};

/** @brief GpuShader public API. */
struct GpuShader {
    vk::Pipeline       swapchainPipeline;
    vk::Pipeline       offscreenPipeline;
    vk::Pipeline       swapchainOpaquePipeline;
    vk::Pipeline       offscreenOpaquePipeline;
    vk::Pipeline       hdrOffscreenPipeline;
    vk::Pipeline       hdrOffscreenOpaquePipeline;
    vk::Pipeline       mesh3dPipeline;
    vk::Pipeline       mesh3dXrayPipeline;
    vk::Pipeline       mesh3dOffscreenPipeline;
    vk::Pipeline       mesh3dHdrOffscreenPipeline;
    vk::PipelineLayout pipelineLayout;
    vk::DescriptorSet                                                resourceSet;
    // Borrowed from resources; identical compact frame ABI for all resource programs.
    vk::DescriptorSetLayout                                          resourceFrameLayout;
    std::unique_ptr<MeshShaderResources, MeshShaderResourcesDeleter> resources;
    bool isMesh3D = false;
    bool isHair3D = false;
    Shader *owner = nullptr;
};

/** @brief EVENGINE_API_BACKENDS public API. */
class EVENGINE_API_BACKENDS Graphics final : public eve::graphics::Graphics,
                                             public eve::graphics::IGpuParticles,
                                             public eve::graphics::IVisibilityCapture,
                                             public eve::service::IGpuTimer {
public:
    // Keep the base draw(Drawable*, mat4) overload visible alongside the
    // canvas composite overloads below.
    using eve::graphics::Graphics::draw;

    /** @brief Starts asynchronous VkInstance creation (overlaps later window init). */
    Graphics();
    /** @brief Graphics. */
    ~Graphics() override;

    // ---- GPU frame timing (eve::service::IGpuTimer) ----------------------
    /** @brief Creates the GPU timestamp query pool; call after device init. */
    void initGpuTiming();
    /** @brief Records a slot-owned prefix timestamp; submitted before deferred or present GPU work. */
    void writeGpuTimestampBegin();
    /** @brief Writes an end timestamp into the current present command buffer. */
    void writeGpuTimestampEnd();
    /** @brief Reads a completed reusable slot without blocking; call after acquire and before recording. */
    void readGpuFrameTiming();

    /** @brief Gpu timing available. */
    bool gpuTimingAvailable() const override;
    /** @brief Gpu frame ms. */
    float gpuFrameMs() const override;

    /** @brief Returns the backend name. */
    std::string getBackendName() const override;
    /** @brief Graphics-thread snapshot; heap budgets are allocator estimates. */
    GraphicsMemoryStats getMemoryStats() const override;
    /** @brief Supports runtime glsl compilation. */
    bool        supportsRuntimeGlslCompilation() const override;

    /** @brief Initializes with window. */
    void initWithWindow(void *nativeWindow) override;
    /** @brief Initializes headless. */
    void initHeadless(int width, int height) override;
    /** @brief True when headless. */
    bool isHeadless() const override { return headless_; }
    /** @brief Present. */
    void present() override;
    /** @brief Request surface recreate. */
    void requestSurfaceRecreate() override { surfaceNeedsRecreate = true; }
    /** @brief On native window destroyed. */
    void onNativeWindowDestroyed() override;
    /** @brief Sets the screen readback enabled. */
    void setScreenReadbackEnabled(bool enabled) override {
        if (enabled != screenReadbackEnabled) {
            hasPresentedFrame = false;
            readbackReady     = false;
            readbackCpuSynced = false;
        }
        eve::graphics::Graphics::setScreenReadbackEnabled(enabled);
        /** @brief Ensure present capture hook. */
        ensurePresentCaptureHook();
    }
    /** @brief Sets the v sync. */
    void setVSync(bool enabled) override {
        if (vsyncEnabled == enabled) return;
        /** @brief Sets the v sync. */
        eve::graphics::Graphics::setVSync(enabled);
        /** @brief Mark swapchain dirty. */
        markSwapchainDirty();
    }
    /** @brief Sets the msaa samples. */
    void setMsaaSamples(int samples) override {
        const int raw = samples > 1 ? samples : 0;
        if (raw == msaaSamples) return;
        /** @brief Sets the msaa samples. */
        eve::graphics::Graphics::setMsaaSamples(raw);
    }
    /** @brief Returns the msaa samples. */
    int getMsaaSamples() const override { return msaaSamples; }
    /** @brief Sets the viewport size. */
    void setViewportSize(int width, int height, int pixelwidth, int pixelheight) override;

    // ---- GPU-driven rendering (stage 0: bindless + resource tables) ----

    /** @brief Capabilities probed at device creation; empty when unavailable. */
    const GpuDrivenCaps &gpuDrivenCaps() const { return gpuDrivenCaps_; }

    /** @brief Hardware ray-tracing capabilities probed at device creation. */
    const RayTracingCaps& rayTracingCapsRef() const { return rayTracingCaps_; }
    /** @brief Ray tracing caps. */
    RayTracingCaps        rayTracingCaps() const override { return rayTracingCaps_; }
    /** @brief Supports ray tracing. */
    bool                  supportsRayTracing() const override { return rayTracingCaps_.rayTracingAvailable(); }

    /** @brief Per-frame arena for the current swapchain frame slot. */
    FrameArena &currentFrameArena();

    /** @brief Get (or lazily create) the GPU material-table slot for a material. */
    uint32_t materialTableGetOrCreate(eve::graphics::Material *material);

    /** @brief Upload all registered material records to the GPU table. */
    void syncMaterialTable();

    /** @brief Bindless slot 2 d. */
    uint32_t bindlessSlot2D(const GpuTexture *tex) const {
        return tex ? tex->bindlessIndex2D : kInvalidBindlessSlot;
    }
    /** @brief Bindless slot cube. */
    uint32_t bindlessSlotCube(const GpuTexture *tex) const {
        return tex ? tex->bindlessIndexCube : kInvalidBindlessSlot;
    }
    /** @brief Supports gpu driven 3 d. */
    bool supportsGpuDriven3D() const override {
        return gpuDrivenCaps_.gpuDrivenAvailable();
    }
    /** @brief Supports deferred lighting. */
    bool supportsDeferredLighting() const override { return true; }
    /** @brief Draws deferred lighting. */
    void drawDeferredLighting() override;
    /** @brief Gpu driven enabled. */
    bool gpuDrivenEnabled() const override {
        return gpuDrivenEnabled_ && gpuDrivenCaps_.gpuDrivenAvailable();
    }
    /** @brief Gpu driven set enabled. */
    void gpuDrivenSetEnabled(bool enabled) override { gpuDrivenEnabled_ = enabled; }
    /** @brief Gpu driven mesh record. */
    uint32_t gpuDrivenMeshRecord(Mesh *mesh) override;
    /** @brief Gpu driven material record. */
    uint32_t gpuDrivenMaterialRecord(Material *material) override {
        /** @brief Material table get or create. */
        return materialTableGetOrCreate(material);
    }
    /** @brief Gpu driven material usable. */
    bool gpuDrivenMaterialUsable(Material *material) override;
    /** @brief Gpu driven release material record. */
    [[nodiscard]] Result<void> gpuDrivenReleaseMaterialRecord(Material *material) override;
    /** @brief Gpu driven reflection probe slot. */
    uint32_t gpuDrivenReflectionProbeSlot(Texture *cubemap) override;
    /** @compatibility Implements the established GPU-driven boolean submission facade. */
    /** @brief Gpu driven submit opaque. */
    bool gpuDrivenSubmitOpaque(const GpuInstance *instances, uint32_t instanceCount) override;
    /** @brief Gpu driven submit resident. */
    GpuResidentSubmitStatus gpuDrivenSubmitResident(const GpuResidentInstanceBatch &batch) override;
    /** @lifetime Returned texture is borrowed from the active scene targets. */
    /** @brief Returns the scene linear depth texture. */
    Texture *getSceneLinearDepthTexture() override;

    /** @brief Supports gpu particles. */
    [[nodiscard]] IGpuParticles*      gpuParticles() noexcept override { return this; }
    [[nodiscard]] IVisibilityCapture* visibilityCapture() noexcept override { return this; }
    /** @brief Supports gpu particles. */
    bool supportsGpuParticles() const override { return initialized && !headless_; }
    /** @brief Can submit gpu particles. */
    bool canSubmitGpuParticles() const override;
    /** @brief Creates gpu particle emitter. */
    GpuParticleHandle createGpuParticleEmitter(std::uint32_t capacity) override;
    /** @brief Release gpu particle emitter. */
    void releaseGpuParticleEmitter(GpuParticleHandle handle) override;
    /** @brief Resets gpu particle emitter. */
    void resetGpuParticleEmitter(GpuParticleHandle handle) override;
    /** @compatibility Implements the established GPU-particle boolean submission facade. */
    /** @brief Updates gpu particle emitter. */
    bool updateGpuParticleEmitter(GpuParticleHandle handle, const GpuParticleUpdate &update,
                                  const GpuParticleSpawn *spawns,
                                  std::uint32_t spawnCount) override;
    /** @compatibility Implements the established GPU-particle boolean submission facade. */
    /** @brief Draws gpu particle emitter. */
    bool drawGpuParticleEmitter(GpuParticleHandle handle,
                                const GpuParticleDraw &draw) override;
    /** @brief Returns the gpu particle stats. */
    GpuParticleStats getGpuParticleStats(GpuParticleHandle handle) const override;
    /** @brief Test/debug helpers (valid when the GPU-driven path is live). */
    uint32_t debugBindlessIndex(Texture *tex) const;
    /** @brief Debug mesh record index. */
    uint32_t debugMeshRecordIndex(Mesh *mesh) const;
    /** @brief Indirect draws emitted by the last successful GPU-driven submit. */
    uint32_t debugLastGpuDrivenDrawCount() const { return lastGpuDrivenDrawCount_; }
    /** @brief Block until all in-flight GPU work (all frames) has completed. */
    void waitForSharedGpuResources();
    /** @brief Stage 2 cull is live for this frame (GPU-written commands). */
    bool gpuDrivenCullEnabled() const {
        return gpuDrivenEnabled_ && gpuDrivenCaps_.gpuDrivenCullAvailable();
    }
    /** @brief Scene color pass is deferred until after the compute cull section. */
    bool gpuDrivenScenePassPending() const { return gpuDrivenScenePassPending_; }
    /** @brief Gpu driven cull begin. */
    bool gpuDrivenCullBegin(const GpuInstance *instances, uint32_t instanceCount);
    /** @brief Gpu driven cull emit. */
    void gpuDrivenCullEmit(const glm::mat4 &viewProj, const glm::vec3 &eye, float fovYDeg,
                           float nearZ, float farZ);
    /** @brief Gpu driven open scene pass. */
    void gpuDrivenOpenScenePass();
    /** @brief Gpu driven draw opaque. */
    void gpuDrivenDrawOpaque();
    /** @brief Number of material-bound indirect commands recorded in this frame (render thread). */
    uint32_t                   debugBoundForwardDrawCount() const { return boundForwardDrawCount_; }
    bool                       supportsGpuDrivenBoundForward() const override { return true; }
    [[nodiscard]] Result<void> drawGpuDrivenBoundForward(uint32_t ordinal, Mesh &mesh, const glm::mat4 &model,
                                                         Texture *texture, const Color &tint, Shader *shader) override;
    /** @brief Stage 3: vis+resolve live for this frame (opt-in, 1x scene pass). */
    bool gpuDrivenResolveWanted() const override;
    /** @brief Gpu driven record vis pass. */
    void gpuDrivenRecordVisPass() override;
    /** @brief Gpu driven resolve. */
    void gpuDrivenResolve() override;
    /** @brief Gpu driven vg upload. */
    uint32_t gpuDrivenVgUpload(const GpuVgAssetUpload &asset) override;
    /** @brief Gpu driven vg asset id. */
    uint32_t gpuDrivenVgAssetId(Mesh *mesh) const override;
    /** @brief Gpu driven vg attach to mesh. */
    bool gpuDrivenVgAttachToMesh(Mesh *mesh, uint32_t vgAssetId) override;
    /** @brief Gpu driven vg set instance. */
    bool gpuDrivenVgSetInstance(uint32_t vgAssetId, const glm::mat4 &model,
                                uint32_t materialId) override;
    /** @brief Gpu driven vg compute section. */
    void gpuDrivenVgComputeSection(const glm::mat4 &viewProj, const glm::vec3 &eye,
                                   float fovYDeg, float nearZ, float farZ) override;
    /** @brief Debug readback: visible VG clusters from the last cull. */
    uint32_t debugGpuDrivenVgVisibleCount() const;
    /** @brief Debug readback: visible instances / non-empty buckets from the last cull. */
    uint32_t debugGpuDrivenVisibleCount() const;
    /** @brief Debug gpu driven culled draw count. */
    uint32_t debugGpuDrivenCulledDrawCount() const;

    /** @brief Draws solid rect. */
    void drawSolidRect(float x, float y, float w, float h, const Color &color,
                       BlendMode blend = BlendMode::Alpha) override;
    /** @brief Draws primitive canvas. */
    void     drawPrimitiveCanvas(const PrimitiveCanvas2D &canvas) override;
    /** @brief Draws solid rect rotated. */
    void drawSolidRectRotated(float cx, float cy, float w, float h, float degrees,
                              const Color &color,
                              BlendMode blend = BlendMode::Alpha) override;
    /** @brief Pushes validation scope. */
    void pushValidationScope() override {}
    /** @brief Pops validation scope. */
    void popValidationScope() override {}
    /** @brief Creates a texture. @ownership Caller deletes unless documented otherwise. */
    Texture *newTexture(int width, int height, const uint8_t *rgba, bool repeatU = false,
                        bool repeatV = false) override;
    /** @brief Creates a texture. @ownership Caller deletes unless documented otherwise. */
    Texture *newTexture(int width, int height, const uint8_t *rgba,
                        const TextureCreateInfo &info) override;
    /** @brief Creates a texture mip chain. @ownership Caller deletes unless documented otherwise. */
    [[nodiscard]] Result<Texture *> newTextureMipChain(uint32_t width, uint32_t height, uint32_t levels,
                                                        std::span<const uint8_t> rgba) override;
    /** @copydoc IResourceFactory::updateTextureArrayRgba16f */
    [[nodiscard]] Result<void> updateTextureArrayRgba16f(Texture &texture, uint32_t x, uint32_t y, uint32_t width,
                                                         uint32_t height, std::span<const uint16_t> rgbaHalf) override;
    /** @brief Creates a texture array rgba 16 f. @ownership Caller deletes unless documented otherwise. */
    [[nodiscard]] Result<Texture *> newTextureArrayRgba16f(uint32_t width, uint32_t height, uint32_t layers,
                                                            std::span<const uint16_t> rgbaHalf) override;
    /** @brief Creates a texture 3 d rgba 8. @ownership Caller deletes unless documented otherwise. */
    [[nodiscard]] Result<Texture *> newTexture3DRgba8(uint32_t width, uint32_t height, uint32_t depth,
                                                       std::span<const uint8_t> rgba) override;
    /** @brief Creates a cubemap. @ownership Caller deletes unless documented otherwise. */
    Texture *newCubemap(int faceSize, const uint8_t *rgbaFaces) override;
    /** @brief Creates a cubemap. @ownership Caller deletes unless documented otherwise. */
    Texture *newCubemap(int faceSize, const uint8_t *rgbaFaces,
                        const TextureCreateInfo &info) override;
    /** @lifetime Returned texture is Graphics-owned until explicitly released. */
    /** @brief Creates a hdr cubemap. @ownership Caller deletes unless documented otherwise. */
    Texture *newHDRCubemap(int faceSize) override;
    /** @compatibility Implements the Graphics boolean submission facade. */
    /** @brief Copies hdr canvas to cubemap face. */
    bool copyHDRCanvasToCubemapFace(Canvas *source, Texture *cubemap, int face) override;
    /** @brief Copies hdr canvases to cubemap. */
    bool copyHDRCanvasesToCubemap(Canvas *const *sources, int faceCount,
                                  Texture *cubemap) override;
    /** @compatibility Implements the Graphics boolean submission facade. */
    /** @brief Filter hdr reflection cubemap. */
    bool filterHDRReflectionCubemap(Texture *cubemap, int sampleCount = 64) override;
    /** @brief Creates a texture. @ownership Caller deletes unless documented otherwise. */
    Texture *newTexture(image::ImageData *data) override;
    /** @brief Creates a texture. @ownership Caller deletes unless documented otherwise. */
    Texture *newTexture(image::ImageData *data, const TextureCreateInfo &info) override;
    /** @brief Reuse immutable imported pixels. Graphics owns the returned texture until release or shutdown. */
    [[nodiscard]] ResultRef<Texture> newSharedTexture(image::ImageData *data, const std::string &contentKey) override;
    /** @brief Sets the texture sampler. */
    void setTextureSampler(Texture *texture, const TextureSampler &sampler) override;
    /** @brief Returns the max anisotropy. */
    float getMaxAnisotropy() const override;
    /** @brief Creates a texture from file. @ownership Caller deletes unless documented otherwise. */
    /** @brief Reloads texture from file. */
    bool reloadTextureFromFile(const std::string &filename) override;
    /** @brief Uploads deferred file texture. */
    bool uploadDeferredFileTexture(Texture *texture, image::ImageData *data) override;
    /** @brief Release texture. */
    bool releaseTexture(Texture *texture) override;
    /** @brief Updates texture. */
    bool updateTexture(Texture *texture, int width, int height,
                       const uint8_t *rgba) override;
    /** @brief Updates texture from resident rgba 8. */
    eve::Result<void> updateTextureFromResidentRgba8(Texture* texture, const GpuResidentBufferView& source, int width,
                                                     int height) override;
    /** @brief Updates texture region. */
    eve::Result<void> updateTextureRegion(Texture *texture, int x, int y, int width,
                                          int height, std::span<const std::uint8_t> rgba,
                                          std::size_t bytesPerRow = 0) override;
    /** @brief Updates texture regions. */
    eve::Result<void> updateTextureRegions(
        Texture *texture, std::span<const TextureRegionUpload> regions) override;
    /** @brief Replace texture pixels. */
    bool replaceTexturePixels(Texture *tex, image::ImageData *data);
    /** @brief Replace texture pixels rgba. */
    bool replaceTexturePixelsRGBA(Texture *tex, int w, int h, const uint8_t *rgba);
    /** @brief Draws textured rect. */
    void drawTexturedRect(Texture *texture, float x, float y, float w, float h, const Color &color) override;
    /** @brief Draws textured rect shader. */
    void drawTexturedRectShader(Texture *texture, Shader *shader, float x, float y, float w, float h,
                                const Color &color) override;
    /** @brief Draws textured rect uv. */
    void drawTexturedRectUV(Texture *texture, float x, float y, float w, float h, float u0, float v0,
                            float u1, float v1, const Color &color) override;
    /** @brief Draws textured rect shader uv. */
    void drawTexturedRectShaderUV(Texture *texture, Shader *shader, float x, float y, float w,
                                  float h, float u0, float v0, float u1, float v1,
                                  const Color &color, bool rotatedUV = false,
                                  BlendMode blend = BlendMode::Alpha) override;
    /** @brief Draws textured rect shader uv rotated. */
    void drawTexturedRectShaderUVRotated(Texture *texture, Shader *shader, float cx, float cy,
                                         float w, float h, float degrees, float u0, float v0,
                                         float u1, float v1, const Color &color,
                                         bool rotatedUV = false,
                                         BlendMode blend = BlendMode::Alpha) override;
    /** @brief Draws textured rect shader depth. */
    void drawTexturedRectShaderDepth(Texture *color, Texture *depth, Shader *shader, float x, float y,
                                     float w, float h, const Color &tint) override;
    /** @brief Draws textured rect shader depth motion. */
    void drawTexturedRectShaderDepthMotion(Texture *color, Texture *depth, Texture *motion,
                                           Shader *shader, float x, float y, float w, float h,
                                           const Color &tint) override;
    /** @brief Draws textured rect shader 4. */
    void drawTexturedRectShader4(Texture *color, Texture *depth, Texture *motion, Texture *extra,
                                 Shader *shader, float x, float y, float w, float h,
                                 const Color &tint) override;
    /** @brief Draws textured rect shader 5. */
    void drawTexturedRectShader5(Texture *color, Texture *depth, Texture *motion, Texture *extra,
                                 Texture *specular, Shader *shader, float x, float y, float w,
                                 float h, const Color &tint) override;
    /** @brief Draws scene color distortion uv rotated. */
    SceneColorDistortionStatus drawSceneColorDistortionUVRotated(
        Texture *displacement, float cx, float cy, float w, float h, float degrees, float u0,
        float v0, float u1, float v1, float strengthPixels, float opacity,
        bool rotatedUV = false) override;
    /** @brief Draws textured rect lit uv. */
    void drawTexturedRectLitUV(Texture *albedo, Texture *normal, float x, float y, float w, float h, float u0, float v0,
                               float u1, float v1, const Color &color, BlendMode blend = BlendMode::Alpha) override;
    /** @brief Draws textured rect lit uv rotated. */
    void drawTexturedRectLitUVRotated(Texture *albedo, Texture *normal, float cx, float cy, float w, float h,
                                      float degrees, float u0, float v0, float u1, float v1, const Color &color,
                                      BlendMode blend = BlendMode::Alpha) override;
    /** @brief Sets the lighting 2 d. */
    void setLighting2D(const Lighting2DUBO &ubo) override;
    /** @brief Creates a shader from spv. @ownership Caller deletes unless documented otherwise. */
    Shader *newShaderFromSpv(const std::vector<uint32_t> &vertSpv,
                             const std::vector<uint32_t> &fragSpv) override;
    /** @brief Creates a shader from spv file. @ownership Caller deletes unless documented otherwise. */
    Shader *newShaderFromSpvFile(const std::string &vertPath, const std::string &fragPath) override;
    /** @brief Creates a shader. @ownership Caller deletes unless documented otherwise. */
    Shader *newShader(const std::string &vertGlsl, const std::string &fragGlsl) override;
    /** @brief Creates a mesh shader from spv. @ownership Caller deletes unless documented otherwise. */
    Shader *newMeshShaderFromSpv(const std::vector<uint32_t> &vertSpv,
                                 const std::vector<uint32_t> &fragSpv) override;
    /** @brief Creates a mesh shader from wgsl. @ownership Caller deletes unless documented otherwise. */
    Shader *newMeshShaderFromWgsl(const std::string &vertWgsl,
                                  const std::string &fragWgsl) override;
    /** @brief Creates a shader from wgsl. @ownership Caller deletes unless documented otherwise. */
    Shader *newShaderFromWgsl(const std::string &vertWgsl,
                              const std::string &fragWgsl) override;
    /** @brief Replace shader from spv. */
    [[nodiscard]] Result<void> replaceShaderFromSpv(
        Shader &shader, const std::vector<uint32_t> &vertSpv,
        const std::vector<uint32_t> &fragSpv) override;
    /** @brief Replace mesh shader resources. */
    [[nodiscard]] Result<void> replaceMeshShaderResources(Shader &shader, const std::vector<uint32_t> &vertSpv,
                                                          const std::vector<uint32_t> &fragSpv,
                                                          const ShaderResourceInputs  &resources) override;
    /** @brief Replace shader from wgsl. */
    [[nodiscard]] Result<void> replaceShaderFromWgsl(
        Shader &shader, const std::string &vertWgsl,
        const std::string &fragWgsl) override;
    /** @brief Replace shader from glsl. */
    [[nodiscard]] Result<void> replaceShaderFromGlsl(
        Shader &shader, const std::string &vertGlsl,
        const std::string &fragGlsl) override;
    /** @brief Creates a mesh shader. @ownership Caller deletes unless documented otherwise. */
    Shader *newMeshShader(const std::string &vertGlsl, const std::string &fragGlsl) override;
    /** @brief Creates a hair shader from spv. @ownership Caller deletes unless documented otherwise. */
    Shader *newHairShaderFromSpv(const std::vector<uint32_t> &vertSpv,
                                 const std::vector<uint32_t> &fragSpv) override;
    /** @brief Creates a hair shader from wgsl. @ownership Caller deletes unless documented otherwise. */
    Shader *newHairShaderFromWgsl(const std::string &vertWgsl,
                                  const std::string &fragWgsl) override;
    /** @brief Release shader. */
    bool releaseShader(Shader *shader) override;
    /** @brief Configure mesh shader surface. */
    eve::Result<void> configureMeshShaderSurface(Shader &shader, BlendMode blend, bool depthWrite,
                                                 bool doubleSided) override;
    /** @brief Configure mesh shader raster. */
    eve::Result<void> configureMeshShaderRaster(Shader &shader, const MeshShaderRasterState &state) override;
    /** @brief Creates a mesh from assimp. @ownership Caller deletes unless documented otherwise. */
    Mesh *newMeshFromAssimp(const ::aiMesh &mesh) override;
    /** @brief Creates a mesh from assimp. @ownership Caller deletes unless documented otherwise. */
    Mesh* newMeshFromAssimp(const ::aiMesh& mesh, const glm::mat4& worldTransform) override;
    /** @brief Creates a mesh from arrays. @ownership Caller deletes unless documented otherwise. */
    Mesh *newMeshFromArrays(const float *posXYZ, const float *nrmXYZ, const float *uvST,
                            int vertexCount, const uint32_t *indices, int indexCount) override;
    /**
     * @brief Create a mesh with a packed linear RGBA vertex-color stream.
     * @return Factory-owned mesh, or nullptr when validation or backend allocation fails.
     * @ownership The resource factory owns the returned mesh; release it through releaseMesh.
     * @lifetime Valid until releaseMesh, graphics shutdown, or device loss.
     * @thread Graphics thread; all input arrays are borrowed and consumed synchronously.
     */
    Mesh *newMeshFromArraysColored(const float *posXYZ, const float *nrmXYZ, const float *uvST,
                                   const float *colorRGBA, int vertexCount,
                                   const uint32_t *indices, int indexCount) override;
    /** @brief Return layout facts from the owned Vulkan mesh upload. */
    [[nodiscard]] eve::Result<eve::graphics::MeshBackendDescriptor> describeMesh(Mesh* mesh) const override;
    /** @brief Return the current content identity of an owned, realized RGBA8 2D texture.
     * @param texture Borrowed live facade; ownership is checked before inspecting its GPU handle.
     * @return Globally unique value stable until a successful pixel write, or a structured error.
     * @ownership No pointer is retained; releasing/replacing a texture never reuses its identity.
     * @thread Render thread only; no callbacks or reentrancy. Does not realize deferred uploads.
     * @cost Linear scan of owned texture registries; no GPU synchronization or pixel transfer.
     */
    [[nodiscard]] eve::Result<uint64_t> textureContentIdentity(const Texture *texture) const;
    bool bakeMeshMorph(Mesh *mesh) override;
    /** @brief Updates mesh vertices. */
    bool updateMeshVertices(Mesh *mesh, const float *posXYZ, const float *nrmXYZ, const float *uvST,
                            int vertexCount, const uint32_t *indices, int indexCount) override;
    /** @brief Sets the mesh skinning data. */
    bool setMeshSkinningData(Mesh *mesh, const uint16_t *joints4, const float *weights4,
                             int vertexCount) override;
    /** @brief Creates a mesh sphere. @ownership Caller deletes unless documented otherwise. */
    Mesh *newMeshSphere(int slices = 32, int stacks = 16) override;
    /** @brief Creates a mesh cylinder. @ownership Caller deletes unless documented otherwise. */
    Mesh *newMeshCylinder(int slices = 32, int stacks = 1, bool caps = true) override;
    /** @brief Release mesh. */
    bool releaseMesh(Mesh *mesh) override;
    /** @brief Record a same-device producer-owned vertex stream; inherits Graphics lifetime contract. */
    [[nodiscard]] Result<void> drawMeshResidentVertices(Mesh &mesh, const GpuResidentBufferView &source) override;
    /** @brief Begins 3 d frame. */
    void begin3DFrame() override;
    /** @brief Begins 3 d frame to canvas. */
    void begin3DFrameToCanvas(Canvas *canvas) override;
    /** @brief Ends 3 d frame to canvas. */
    void end3DFrameToCanvas() override;
    void abort3DFrameToCanvas() noexcept override;
    /** @brief Draws primitive scene. */
    void  drawPrimitiveScene(const PrimitiveSceneCanvas3D &canvas) override;
    /** @brief Returns the last offscreen 3 d gpu duration ms. */
    float getLastOffscreen3DGpuDurationMs() const override;
    /** @brief Sets the mesh 3 d view proj. */
    void setMesh3DViewProj(const glm::mat4 &viewProj) override;
    /** @brief Sets the mesh 3 d view. */
    void setMesh3DView(const glm::mat4 &view) override;
    /** @brief Sets the mesh 3 d clip. */
    void setMesh3DClip(float nearZ, float farZ) override;
    /** @brief Returns the scene color texture. */
    Texture *getSceneColorTexture() override;
    /**
     * @brief Renders entity id mask.
     * @ownership Result transfers to caller. Draw inputs are borrowed only for this call.
     * @lifetime Returned ImageData is owned by the caller; draws are valid only for the call.
     */
    image::ImageData* renderEntityIdMask(const std::vector<EntityIdDraw>& draws, const glm::mat4& viewProj, int width,
                                         int height) override;
    /** @brief Private-target synchronous opaque ID and float depth readback. */
    [[nodiscard]] Result<VisibilityPixels> captureVisibilityPixels(const std::vector<EntityIdDraw> &draws,
                                                                   const glm::mat4 &viewProj, int width,
                                                                   int height) override;
    /** @brief Reads g buffer to image data. */
    image::ImageData *readGBufferToImageData(const std::string &name) override;
    /** @brief Reads decal layer to image data. */
    image::ImageData *readDecalLayerToImageData(const std::string &attachment) override;
    /** @brief Draws mesh. */
    void drawMesh(Mesh *mesh, const glm::mat4 &model, Texture *texture, const Color &tint) override;
    /** @brief Draws mesh shader. */
    void drawMeshShader(Mesh *mesh, const glm::mat4 &model, Texture *texture, const Color &tint,
                        Shader *shader) override;
    /** @brief Native ordinary-material batching; see Graphics ownership and frame-fence contract. */
    [[nodiscard]] bool supportsMeshInstancing() const override { return initialized; }
    /** @brief Copy borrowed transforms into frame-owned storage and record one ordinary-material draw. */
    [[nodiscard]] Result<void> drawMeshInstances(Mesh &mesh, std::span<const glm::mat4> models,
                                                 OptionalRef<Texture> texture, const Color &tint) override;

    /** @brief Draws mesh shader instances. */
    [[nodiscard]] Result<void> drawMeshShaderInstances(Mesh &mesh, Shader &shader, const glm::mat4 &model,
                                                       const Color &tint, std::uint32_t first,
                                                       std::uint32_t count) override;
    /** @brief Draws voxel face instances. */
    void drawVoxelFaceInstances(const uint32_t *packed, int count, float originX, float originY, float originZ,
                                const std::string &faceDir, Texture *atlas, int tilesPerRow = 16,
                                const uint32_t *ao = nullptr) override;
    /** @brief Sets the mesh 3 d normal texture. */
    void setMesh3DNormalTexture(Texture *normal) override;
    /** @brief Sets the mesh 3 d packed normal mask. */
    void setMesh3DPackedNormalMask(bool enabled) override;
    /** @brief Sets the mesh 3 d height texture. */
    void setMesh3DHeightTexture(Texture *height) override;
    /** @brief Sets the mesh 3 d virtual texture. */
    void setMesh3DVirtualTexture(bool enabled, int pageCountX, int pageCountY,
                                 int atlasSlotsX, int atlasSlotsY,
                                 float borderFraction) override;
    /** @brief Sets the mesh 3 d scene depth. */
    void              setMesh3DSceneDepth(Texture *depth) override;
    /** @brief Sets the mesh 3 d scene color. */
    void              setMesh3DSceneColor(Texture *color) override;
    /** @brief Capture mesh 3 d scene color. */
    [[nodiscard]] Mesh3DSceneColorCaptureStatus captureMesh3DSceneColor() override;
    /** @brief Sets the mesh 3 d material. */
    void              setMesh3DMaterial(float metallic, float roughness) override;
    /** @brief Sets the mesh 3 d pbr surface. */
    [[nodiscard]] Result<void>                  setMesh3DPbrSurface(const PbrSurface* surface) override;
    /** @brief Sets the mesh 3 d surface. */
    void              setMesh3DSurface(SurfaceMode mode, BlendMode blend, bool depthWrite,
                                       bool doubleSided, float alphaCutoff,
                                       const std::string &alphaTechnique = "cutoff") override;
    /** @brief Sets the mesh 3 d tex cell bomb. */
    void              setMesh3DTexCellBomb(float cellScale, float strength, float rotAmount = 1.f) override;
    /** @brief Sets the mesh 3 d parallax. */
    void              setMesh3DParallax(float scale, float minLayers = 8.f, float maxLayers = 32.f) override;
    /** @brief Sets the mesh 3 d lod dither. */
    void              setMesh3DLodDither(float weight, bool reverse, bool enabled) override;
    /** @brief Sets the mesh 3 d lighting. */
    void              setMesh3DLighting(const Lighting3DPack &pack) override;
    /** @brief Sets the cloud shadows. */
    void setCloudShadows(float strength, float worldCell, float time, float windSpeed, float windAngle, float coverage,
                         float detail) override;
    /** @brief Sets the mesh 3 d clustered lighting. */
    void setMesh3DClusteredLighting(const ClusteredLightingUpload &upload) override;
    /** @brief Sets the mesh 3 d clustered active. */
    void setMesh3DClusteredActive(bool active) override;
    /** @brief Sets the mesh 3 dssao. */
    void setMesh3DSSAO(float intensity) override { (void)intensity; }
    /** @brief Sets the mesh 3 d light. */
    void setMesh3DLight(const glm::vec3 &dir, const glm::vec3 &color) override;
    /** @brief Sets the mesh 3 d camera pos. */
    void setMesh3DCameraPos(const glm::vec3 &eye) override;
    /** @brief Sets the mesh 3 d env. */
    void setMesh3DEnv(Texture *cube, float intensity) override;
    /** @brief Sets the mesh 3 d env probe. */
    void setMesh3DEnvProbe(const glm::vec3 &center, const glm::vec3 &extent) override;
    /** @brief Sets the mesh 3 d reflection probes. */
    void setMesh3DReflectionProbes(const ReflectionProbeUpload &upload) override;
    /** @brief Sets the scene tone mapping. */
    [[nodiscard]] Result<void> setSceneToneMapping(SceneToneMapping mode) override;
    /** @brief Returns the scene tone mapping. */
    SceneToneMapping           getSceneToneMapping() const override { return sceneToneMapping_; }
    /** @brief Sets the display output mode. */
    [[nodiscard]] Result<void> setDisplayOutputMode(DisplayOutputMode mode) override;
    /** @brief Sets the display hdr calibration. */
    [[nodiscard]] Result<void> setDisplayHdrCalibration(float paperWhiteNits, float peakNits) override;
    /** @brief Queries display output support. */
    [[nodiscard]] Result<DisplayOutputSupport> queryDisplayOutputSupport() const override;
    /** @brief Set the render-thread photographic vignette; inherited validation and ownership contract. */
    [[nodiscard]] Result<void> setScenePhotographicVignette(float intensity) override;
    /** @brief Read the current render-thread photographic vignette. */
    float getScenePhotographicVignette() const override { return scenePhotographicVignette_; }
    /** @brief Sets the scene exposure. */
    void setSceneExposure(float exposure) override { sceneExposure = std::max(exposure, 0.f); }
    /** @brief Returns the scene exposure. */
    float getSceneExposure() const override { return sceneExposure; }
    /** @brief Sets the scene color filter. */
    void setSceneColorFilter(const RgbF& color) override {
        sceneColorFilter = glm::max(glm::vec3(color.r, color.g, color.b), glm::vec3(0.f));
    }
    /** @brief Returns the scene color filter. */
    RgbF getSceneColorFilter() const override { return {sceneColorFilter.r, sceneColorFilter.g, sceneColorFilter.b}; }
    /** @brief Sets the scene lift gamma gain. */
    void setSceneLiftGammaGain(const RgbF& lift, const RgbF& inverseGamma, const RgbF& gain) override {
        sceneLift         = glm::vec3(lift.r, lift.g, lift.b);
        sceneInverseGamma = glm::max(glm::vec3(inverseGamma.r, inverseGamma.g, inverseGamma.b), glm::vec3(0.001F));
        sceneGain         = glm::vec3(gain.r, gain.g, gain.b);
    }
    /** @brief Returns the scene lift. */
    RgbF getSceneLift() const override { return {sceneLift.r, sceneLift.g, sceneLift.b}; }
    /** @brief Returns the scene inverse gamma. */
    RgbF getSceneInverseGamma() const override {
        return {sceneInverseGamma.r, sceneInverseGamma.g, sceneInverseGamma.b};
    }
    /** @brief Returns the scene gain. */
    RgbF getSceneGain() const override { return {sceneGain.r, sceneGain.g, sceneGain.b}; }
    /** @brief Sets the scene transition fx. */
    void setSceneTransitionFx(float vignette, float vignetteSmoothness,
                              float lensDistortion, float lensScale) override {
        sceneTransitionVignette = std::clamp(vignette, 0.0F, 1.0F);
        sceneTransitionVignetteSmoothness = std::clamp(vignetteSmoothness, 0.01F, 1.0F);
        sceneTransitionLensDistortion = std::clamp(lensDistortion, 0.0F, 1.0F);
        sceneTransitionLensScale = std::clamp(lensScale, 0.01F, 5.0F);
    }
    /** @brief Returns the scene transition vignette. */
    float getSceneTransitionVignette() const override { return sceneTransitionVignette; }
    /** @brief Returns the scene transition vignette smoothness. */
    float getSceneTransitionVignetteSmoothness() const override { return sceneTransitionVignetteSmoothness; }
    /** @brief Returns the scene transition lens distortion. */
    float getSceneTransitionLensDistortion() const override { return sceneTransitionLensDistortion; }
    /** @brief Returns the scene transition lens scale. */
    float getSceneTransitionLensScale() const override { return sceneTransitionLensScale; }
    /** @brief Sets the scene auto exposure. */
    void setSceneAutoExposure(bool enabled, float minEV, float maxEV) override {
        sceneAutoExposure = enabled;
        sceneAutoExposureMinEV = minEV;
        sceneAutoExposureMaxEV = maxEV;
    }
    /** @brief Returns the scene auto exposure. */
    bool getSceneAutoExposure() const override { return sceneAutoExposure; }
    /** @brief Returns the scene auto exposure min ev. */
    float getSceneAutoExposureMinEV() const override { return sceneAutoExposureMinEV; }
    /** @brief Returns the scene auto exposure max ev. */
    float getSceneAutoExposureMaxEV() const override { return sceneAutoExposureMaxEV; }
    /** @brief Sets the scene bloom. */
    void setSceneBloom(float intensity, float threshold) override {
        sceneBloomIntensity = intensity;
        sceneBloomThreshold = threshold;
    }
    /** @brief Returns the scene bloom intensity. */
    float getSceneBloomIntensity() const override { return sceneBloomIntensity; }
    /** @brief Returns the scene bloom threshold. */
    float getSceneBloomThreshold() const override { return sceneBloomThreshold; }
    /** @brief Sets the scene depth of field. */
    void setSceneDepthOfField(float focusDistance, float maxBlurPx, float focusRange, float nearZ,
                              float farZ) override {
        sceneDofFocusDistance = focusDistance;
        sceneDofMaxBlurPx = maxBlurPx;
        sceneDofFocusRange = focusRange;
        sceneDofNearZ = nearZ;
        sceneDofFarZ = farZ;
    }
    /** @brief Returns the scene dof focus distance. */
    float getSceneDofFocusDistance() const override { return sceneDofFocusDistance; }
    /** @brief Returns the scene dof max blur. */
    float getSceneDofMaxBlur() const override { return sceneDofMaxBlurPx; }
    /** @brief Returns the scene dof focus range. */
    float getSceneDofFocusRange() const override { return sceneDofFocusRange; }
    /** @brief Returns the scene dof near z. */
    float getSceneDofNearZ() const override { return sceneDofNearZ; }
    /** @brief Returns the scene dof far z. */
    float getSceneDofFarZ() const override { return sceneDofFarZ; }
    /** @brief Sets the mesh 3 d shadows. */
    void setMesh3DShadows(const ShadowUpload &upload) override;
    /** @brief Sets the mesh 3 d shadow receive. */
    void setMesh3DShadowReceive(bool receive) override;
    /** @brief Sets the mesh 3 d skin influence limit. */
    void setMesh3DSkinInfluenceLimit(SkinInfluenceLimit count) override;
    /** @brief Begins shadow pass. */
    void beginShadowPass(int cascadeIndex) override;
    /** @brief Draws mesh shadow. */
    void drawMeshShadow(Mesh *mesh, const glm::mat4 &lightMVP, bool doubleSided = true) override;
    /** @brief Draws mesh shadow alpha. */
    void drawMeshShadowAlpha(Mesh *mesh, const glm::mat4 &lightMVP, Texture *albedo = nullptr,
                             bool doubleSided = true, float lodWeight = 1.f,
                             bool lodFadeReverse = false, bool lodDither = false) override;
    /** @brief Ends shadow pass. */
    void endShadowPass() override;

    /** @brief Begins g buffer pass. */
    void beginGBufferPass(int width, int height) override;
    /** @brief Draws mesh g buffer. */
    void drawMeshGBuffer(Mesh *mesh, const glm::mat4 &mvp, const glm::mat4 &model, float nearZ, float farZ,
                         Texture *albedo = nullptr, float tintR = 1.f, float tintG = 1.f, float tintB = 1.f,
                         float motionX = 0.f, float motionY = 0.f, float roughness = 0.45f, float metallic = 0.f,
                         float tintA = 1.f, const TemporalSurfaceMotion &temporal = {}, uint16_t decalReceiver = 0,
                                 uint8_t decalLayer = 0) override;
    /** @brief Draws mesh g buffer alpha. */
    void drawMeshGBufferAlpha(Mesh *mesh, const glm::mat4 &mvp, const glm::mat4 &model, float nearZ, float farZ,
                              Texture *albedo = nullptr, float tintR = 1.f, float tintG = 1.f, float tintB = 1.f,
                              float motionX = 0.f, float motionY = 0.f, float roughness = 0.45f, float metallic = 0.f,
                              float tintA = 1.f, const TemporalSurfaceMotion &temporal = {}, uint16_t decalReceiver = 0,
                                 uint8_t decalLayer = 0) override;
    /** @brief Ends g buffer pass. */
    void endGBufferPass() override;

    /** @brief Supports decal. */
    bool supportsDecal() const override { return true; }
    /** @brief Begins decal pass. */
    void beginDecalPass(int width, int height) override;
    /** @brief Sets the decal camera. */
    void setDecalCamera(const glm::mat4 &viewProj, float nearZ, float farZ) override;
    /** @brief Draws decal. */
    void drawDecal(const glm::mat4 &model, Texture *albedo, Texture *normal, Texture *params,
                   const float uvRect[4], float fade, float normalStrength, float roughnessStrength,
                   float metalStrength, float emissiveStrength, int blendMode = 0,
                   int projectionMode = 0, float blendSharpness = 4.f,
                   float parallaxScale = 0.f, float parallaxMinLayers = 8.f,
                   float parallaxMaxLayers = 24.f, float edgeFadeWidth = 0.06f, uint16_t decalReceiver = 0,
                           uint8_t decalLayerMask = kAllDecalReceiverLayers, Mesh* patch = nullptr,
                           Mesh* poseSource = nullptr) override;
    /** @brief Ends decal pass. */
    void endDecalPass() override;

    /** @brief Creates a canvas. @ownership Caller deletes unless documented otherwise. */
    Canvas *newCanvas(int width, int height) override;
    /** @lifetime Returned canvas is Graphics-owned until explicitly released. */
    /** @brief Creates a hdr canvas. @ownership Caller deletes unless documented otherwise. */
    Canvas *newHDRCanvas(int width, int height) override;
    /** @brief Sets the canvas. */
    void setCanvas(Canvas *canvas) override;
    /** @brief True when canvas active. */
    bool isCanvasActive() const override;
    /** @brief Returns the canvas. */
    Canvas *getCanvas() const override;

    /** @brief Returns the texture. */
    Texture *getTexture() override;
    /** @brief Creates a image data. @ownership Caller deletes unless documented otherwise. */
    image::ImageData *newImageData() override;

    /** @brief Draws . */
    void draw(eve::graphics::Graphics* gfx, const glm::mat4& matrix) const override;
    /** @brief Draws . */
    void draw(Canvas* C, const glm::mat4& matrix) const override;
    /** @brief Clears . */
    void clear(std::optional<Color> color, std::optional<int> stencil, std::optional<double> depth) override;
    /** @brief Returns the pixel. */
    Color getPixel(int x, int y) override;

    /** @brief Returns the device. */
    vkb::Device &getDevice() { return device; }
    /**
     * @brief Subgroup size for the enabled 16x16x16 FP16-to-FP32 cooperative-matrix mode.
     * @return Device subgroup size, or 0 when that mode was not enabled.
     * @details Fixed at logical-device creation. Safe to read from any thread afterward.
     */
    uint32_t cooperativeMatrixSubgroupSize() const { return matrixSubgroupSize_; }
    /** @brief Returns the upload pool. */
    vk::CommandPool getUploadPool() const { return uploadPool; }
    /**
     * @brief True when the present command buffer is open and the scene-color
     * pass has ended, so post-scene GPU work (e.g. ray tracing) can record into
     * the same frame stream.
     */
    bool canRecordPostSceneGpuWork() const { return bool(presentRecording) && !sceneColorPassOpen; }
    /** @brief True while the present frame command buffer is being recorded, including its render passes. */
    bool hasOpenPresentFrame() const { return bool(presentRecording); }
    /** @brief Actual swapchain present mode; render-thread query, valid after window initialization. */
    vk::PresentModeKHR currentPresentMode() const { return swapchain.present_mode; }
    /** @brief End the scene render pass before path commands; render thread, no submission or wait. */
    void beginPathSceneOutput();
    /** @brief Use borrowed path output for this frame's HDR resolve; valid through frame submission. */
    void resolvePathSceneOutput(Texture *texture);
    /** @brief Invalidate cached bindings before retiring completed path output; render thread only. */
    void retirePathSceneOutput();
    /** @brief Current recording identity, or zero outside a present recording.
     * @lifetime Identities are monotonic for this Graphics lifetime; frame slots are not identities.
     * @thread Render thread only; does not wait or submit work.
     */
    uint64_t recordingPresentSequence() const { return presentRecording ? presentSequence_ : 0; }
    /** @brief Most recent successfully submitted present identity; zero before the first submission.
     * @details Submission is not GPU completion. An abandoned recording never advances this value.
     * @thread Render thread only; does not wait for the GPU.
     */
    uint64_t submittedPresentSequence() const { return submittedPresentSequence_; }
    /**
     * @brief Borrow the open present command buffer for post-scene recording.
     * @pre canRecordPostSceneGpuWork() is true.
     */
    vk::CommandBuffer&          postSceneCommandBuffer() { return currentPresentCb(); }
    /** @brief Returns the tex set layout. */
    vk::DescriptorSetLayout getTexSetLayout() const { return texSetLayout; }
    /** @brief Returns the descriptor pool. */
    vk::DescriptorPool getDescriptorPool() const { return descriptorPool; }
    /** @brief Returns the offscreen render pass. */
    const vkb::BuiltRenderPass &getOffscreenRenderPass(bool hdr = false) const {
        return hdr ? hdrOffscreenRenderPass : offscreenRenderPass;
    }
    /** @brief Returns the offscreen 3 d render pass. */
    const vkb::BuiltRenderPass &getOffscreen3DRenderPass(bool hdr = false) {
        return hdr ? hdrOffscreen3DRenderPass : offscreen3DRenderPass;
    }
    /** @brief Returns the depth format. */
    vk::Format getDepthFormat() const { return depthFormat; }
    /** @brief Returns the swapchain render pass. */
    vk::RenderPass getSwapchainRenderPass() const { return renderpass; }
    /** @brief Returns the ui msaa render pass. */
    vk::RenderPass getUiMsaaRenderPass() const { return uiRenderPass; }
    /** @brief Sample count the UI MSAA pass runs with (matches getUiMsaaRenderPass). */
    vk::SampleCountFlagBits getUiMsaaSamples() const { return uiColorSamples; }
    /** @brief Create the UI MSAA render pass (once) and its color targets for ImGui init. */
    void ensureUiColorResources() {
        /** @brief Creates ui color resources. */
        createUiColorResources(int(swapchain.extent.width), int(swapchain.extent.height));
    }
    /**
     * @brief Composite queued engine textures into the currently open UI render pass.
     * @param commandBuffer Native Vulkan command buffer owned by the active UI pass.
     * @param draws Ordered textured rectangles in framebuffer coordinates.
     * @param bufferOffset First transient
     * vertex-buffer slot; disjoint calls in the
     * same frame must reserve non-overlapping ranges of draws.size()
     * slots.
     * @ownership Inputs are borrowed for this synchronous render-thread call only.
     * @reentrancy
     * Must not be called concurrently; invokes no user callbacks.
     */
    void drawUiTextureRects(void* commandBuffer, const std::vector<UiTextureDraw>& draws, std::size_t bufferOffset = 0);
    /** @brief Returns the instance. */
    vkb::Instance &getInstance() { return inst; }
    /** @brief Returns the swapchain. */
    vkb::Swapchain &getSwapchain() { return swapchain; }
    /** @brief Returns the sdl window. */
    void *getSdlWindow() const { return sdlWindow; }
    /** @brief Returns the swapchain image count. */
    uint32_t getSwapchainImageCount() const { return swapchain.image_count; }

    friend class OffscreenCanvas;

    /** @brief LitBatch public API. */
    struct LitBatch {
        Texture *albedo = nullptr;
        Texture *normal = nullptr;
        BlendMode blend  = BlendMode::Alpha;
        Batcher batch;
    };

private:
    void recordBoundIndirect(GpuMesh &mesh, uint32_t bucket);
    void drawMeshShaderRange(Mesh *mesh, const glm::mat4 &model, Texture *texture, const Color &tint, Shader *shader,
                             std::uint32_t first, std::uint32_t count, std::span<const glm::mat4> models,
                             uint32_t indirectBucket = kInvalidGpuDrivenSlot);
    struct GpuParticleDrawRequest;
    struct GpuParticleResource;

    struct Mesh3dFrameSlots;
    struct Mesh3dClusteredFrameSlots;
    struct DecalSlot;
    struct DecalSetKey;
    struct DecalSetKeyHash;
    struct GBufferSlot;
    void createSwapchainAndPipeline();
    void applyPreferredSwapchainFormats(vkb::SwapchainBuilder &builder);
    void                             applyPendingResourceChanges() override;
    [[nodiscard]] ResultRef<Texture> requestFileTexture(const std::string &filename) override;
    bool                             samplerChangesPending_ = false;
    struct CachedSampler {
        TextureSampler    state;
        uint32_t          mipLevels;
        vk::UniqueSampler sampler;
    };
    std::vector<CachedSampler> cachedSamplers_;
    void createTexturedPipeline();
    void createLit2DPipeline();
    void          createGpuParticlePipelines();
    void          destroyGpuParticleResources();
    void          recordGpuParticleCompute(vk::CommandBuffer cb);
    void          drawGpuParticleRequest(vk::CommandBuffer cb, const GpuParticleDrawRequest& request);
    struct PbrResources;
    static void                                            deletePbrResources(PbrResources* resources);
    std::unique_ptr<PbrResources, void (*)(PbrResources*)> pbrResources_{nullptr, &deletePbrResources};
    std::optional<PbrSurface>                              pbrSurface_;
    void                                                   destroyPbrResources();
    void                                                   destroyPbrGBufferResources();
    struct GBufferDraw;
    void drawPbrMesh(Mesh *mesh, const glm::mat4 &model, const Color &tint, GBufferDraw *gbuffer = nullptr,
                     uint32_t indirectBucket = kInvalidGpuDrivenSlot);
    void createMesh3DPipeline();
    void createMesh3DClusteredPipeline();
    void                                                   createDeferredLightingPipeline();
    void                                                   destroyDeferredLightingResources();
    void createVoxelRectPipeline();
    vk::Pipeline buildVoxelRectPipeline(const vkb::BuiltRenderPass &rp,
                                        vk::SampleCountFlagBits samples);
    void destroyVoxelRectResources();
    void ensureVoxelUnitQuad();
    vkb::BoundSet voxelRectSetFor(GpuTexture *gpuTex);
    void createShadowResources();
    void destroyShadowResources();
    void createGBufferResources(int width, int height);
    void destroyGBufferResources();
    void createDecalResources(int width, int height);
    void destroyDecalResources();
    void recordDecalPass();
    void recordDecalPassInto(vk::CommandBuffer cb, DecalSlot &slot, GBufferSlot &gslot);
    void ensureDecalUnitBox();
    void ensureDecalPlaceholders();
    vkb::BoundSet decalSetFor(DecalSlot &slot, GpuTexture *albedo, GpuTexture *normal,
                              GpuTexture *params, GpuTexture *depth, GpuTexture *gbNormal, GpuTexture *gbEmissive,
                              const vkb::GenericBuffer* palette);
    DecalSlot *currentDecalSlot();
    void createSceneColorResources(int width, int height);
    void destroySceneColorResources();
    void createUiColorResources(int width, int height);
    void destroyUiColorTargets();
    void destroyUiColorResources();
    void queueUiResolve();
    /** @brief Render the present overlay (ImGui) into the UI MSAA pass and queue resolve. */
    bool renderUiOverlayPass();
    /** @brief Record + submit this frame slot's deferred FrameGraph (shadow + G-buffer). */
    void recordDeferredFrameGraph();
    void dropPendingOffscreenPasses();
    /** @brief acquire + record deferred shadow/gbuffer + begin swapchain RP. */
    bool beginSwapchainRenderPass();
    /** @brief Begin the swapchain color+depth RP on an already-acquired present CB. */
    void          beginSwapchainColorPass();
    bool          beginSceneColorRenderPass();
    void          endSceneColorRenderPass();
    void          ensureOffscreen3DResources();
    void          destroyOffscreen3DResources();
    void          queueSceneColorResolve();
    void          materializeSceneColorResolve();
    void          ensureClusteredBuffers(size_t lightsBytes, size_t tableBytes, size_t indicesBytes);
    void          uploadClusteredLighting(const ClusteredLightingUpload &upload);
    void          ensureMesh3dStrides();
    void          ensureMesh3dRing(Mesh3dFrameSlots &fslots);
    size_t                  uploadSkinPalette(Mesh* mesh, Mesh3dFrameSlots& fslots);
    vk::DescriptorSet skinPassSetFor(GpuTexture *albedo, Mesh3dFrameSlots &fslots);
    bool                    prepareSkinPass(Mesh *mesh, Texture *albedo, const glm::mat4 &mvp, const glm::mat4 &model,
                                            const glm::vec4 &clip, vk::DescriptorSet &set, uint32_t &uboOffset,
                                            uint32_t temporalIndex = 0, float decalReceiver = 0.f);
    void          ensureMesh3dClusteredRing(Mesh3dClusteredFrameSlots &fslots);
    vkb::BoundSet mesh3dClusteredSetFor(GpuTexture *gpuTex, GpuTexture *normalTex,
                                        GpuTexture *envTex, GpuTexture *heightTex,
                                        GpuTexture *decalAlbedo, GpuTexture *decalNormal,
                                        GpuTexture *decalParams,
                                        Mesh3dClusteredFrameSlots &fslots);
    void          ensureOffscreenPipelines();
    void          ensureHdrOffscreenPipelines();
    void          ensureShaderOffscreenPipeline(Shader *shader);
    void          ensureShaderHdrOffscreenPipeline(Shader *shader);
    /** @brief Destroy present render-pass pipelines so a new swapchain format can rebuild them. */
    void          destroyPresentGraphicsPipelines();
    /** @brief Rebuild particle draw pipelines against the given present/compose render pass. */
    void          rebuildGpuParticleDrawPipelines(const vkb::BuiltRenderPass &target);
    /** @brief Lazily build particle draw pipelines for the HDR compose render pass. */
    void          ensureHdrGpuParticleDrawPipelines();
    /** @brief Ensure the linear HDR compose target used before the final display encode. */
    void          ensurePresentComposeResources(int width, int height);
    void          destroyPresentComposeResources();
    struct PresentComposeSlot;
    /**
     * @brief Active-frame HDR compose slot (color target + sample texture).
     * @ownership Returned pointer is owned by Graphics; do not delete.
     * @lifetime Borrowed until the next present-compose recreate, swapchain tear-down,
     *           or Graphics shutdown. Invalid after destroyPresentComposeResources().
     * @return Null when compose resources are not allocated.
     */
    PresentComposeSlot *currentPresentComposeSlot();
    /** @brief Begin/end the HDR compose pass on the present command buffer. */
    bool          beginPresentComposePass();
    void          endPresentComposePass();
    /** @brief Fullscreen encode of the compose target into the HDR swapchain. */
    void          encodePresentComposeToSwapchain(vk::CommandBuffer cb);
    vk::Pipeline  createTexturedStylePipeline(const std::vector<uint32_t> &vert, const std::vector<uint32_t> &frag,
                                              const vkb::BuiltRenderPass &rp, vk::PipelineLayout layout,
                                              BlendMode mode = BlendMode::Alpha,
                                              vk::SampleCountFlagBits samples = vk::SampleCountFlagBits::e1);
    vk::Pipeline      createMesh3DStylePipeline(const std::vector<uint32_t> &vert, const std::vector<uint32_t> &frag,
                                                vk::PipelineLayout layout, const vkb::BuiltRenderPass &rp,
                                                vk::SampleCountFlagBits samples, BlendMode blend = BlendMode::Opaque,
                                                bool depthWrite = true, bool doubleSided = true,
                                                const MeshShaderRasterState &raster = {});
    eve::Result<void> rebuildMeshShaderSurface(Shader &shader, BlendMode blend, bool depthWrite, bool doubleSided,
                                               const MeshShaderRasterState &raster);
    static constexpr size_t kMesh3DPipelineVariants = 20;
    static size_t mesh3dPipelineIndex(BlendMode blend, bool depthWrite, bool doubleSided);
    static constexpr size_t kPrimitive3DPipelineVariants = 45;
    static size_t           primitive3DPipelineIndex(PrimitiveDepthMode depth, BlendMode blend, PrimitiveCullMode cull);
    /** @brief X-ray overlay variant: depth test/write off + alpha blend (occluded silhouettes). */
    vk::Pipeline createMesh3DXrayPipeline(const std::vector<uint32_t> &vert,
                                          const std::vector<uint32_t> &frag,
                                          vk::PipelineLayout layout,
                                          const vkb::BuiltRenderPass &rp,
                                          vk::SampleCountFlagBits samples);
    vk::Pipeline createMesh3DHairPipeline(const std::vector<uint32_t> &vert,
                                          const std::vector<uint32_t> &frag,
                                          vk::PipelineLayout layout,
                                          const vkb::BuiltRenderPass &rp,
                                          vk::SampleCountFlagBits samples);
    /** @brief Rebuild scene-pass pipelines against the given render pass / sample count. */
    void ensureScenePassPipelines(const vkb::BuiltRenderPass &target,
                                  vk::SampleCountFlagBits samples);
    void rebuildPrimitive3DPipelines(const vkb::BuiltRenderPass &target, vk::SampleCountFlagBits samples);
    void buildPrimitive3DPipelines(const vkb::BuiltRenderPass &target, vk::SampleCountFlagBits samples,
                                   std::array<vk::Pipeline, kPrimitive3DPipelineVariants> &pipelines);
    /** @brief Clamp a requested sample count to the device-supported set (0/1/2/4/8). */
    int clampMsaaSamples(int requested) const;
    /** @brief Render pass a scene-pass pipeline should be built against right now. */
    const vkb::BuiltRenderPass &activeScenePass() const {
        return sceneColorRenderPass ? sceneColorRenderPass : renderpass;
    }
    /** @brief Sample count the scene pass is currently running with (e1 when no MSAA). */
    vk::SampleCountFlagBits activeSceneSamples() const {
        return sceneColorRenderPass ? sceneColorSamples : vk::SampleCountFlagBits::e1;
    }
    void destroySwapchainResources();
    void flushBatch();
    void flushToSwapchain();
    void flushToOffscreen(OffscreenCanvas *canvas);
    vk::Pipeline  offscreenSolidPipelineFor(BlendMode mode, bool hdr) const;
    void abortOpen3DFrame();
    void noteSolidOverlay(uint32_t batchIndex);
    void noteTexturedOverlay(Texture *tex, uint32_t batchIndex);
    void noteLitOverlay(uint32_t batchIndex);
    void clear2DBatches();
    void          drawLitBatches(vk::CommandBuffer cb, int viewW, int viewH, std::vector<LitBatch> &batches,
                                 std::vector<vkb::HostVertexBuffer> &texBufs, size_t &texBufIndex, bool offscreen,
                                 bool hdr = false);
    vkb::BoundSet lit2dSetFor(GpuTexture *albedo, GpuTexture *normal, bool offscreen);
    vkb::BoundSet post2SetFor(GpuTexture *color, GpuTexture *depth,
                              GpuTexture *motion = nullptr, GpuTexture *extra = nullptr,
                              GpuTexture *specular = nullptr);
    void          ensureFlatNormalTexture();
    /** @brief Create/recreate the persistent swapchain-readback staging ring. */
    void          ensureReadbackSlots();
    /** @brief Record the swapchain->staging copy into the present command buffer. */
    bool          recordSwapchainReadback(vk::CommandBuffer cb);
    /** @brief Wait for the newest captured frame and convert it to RGBA (once). */
    void          syncReadbackCpu();
    /** @brief Release the readback staging ring (callers hold waitIdle). */
    void          destroyReadbackResources();
    void          ensurePresentCaptureHook();
    vkb::BoundSet mesh3dSetFor(GpuTexture *gpuTex, GpuTexture *normalTex, GpuTexture *envTex, GpuTexture *heightTex,
                               GpuTexture *depthTex, GpuTexture *sceneColorTex, GpuTexture *decalAlbedo,
                               GpuTexture *decalNormal, GpuTexture *decalParams, Mesh3dFrameSlots &fslots,
                               vk::DescriptorSetLayout resourceLayout);
    void          ensureDefaultEnvCubemap();
    void          ensureFlatNormalTexture3D();
    void          ensureFlatHeightTexture3D();
    vk::Sampler   createVkSampler(const TextureSampler &sampler, uint32_t mipLevels) const;
    void          writeCombinedImageDescriptor(GpuTexture *gpu);
    /**
     * @brief Create instance + physical device + logical device.
     * When nativeWindow is non-null, also creates the SDL Vulkan surface and
     * stores it in *surfaceOut (surface member). Headless init passes null and
     * skips all surface/WSI work.
     */
    void createInstanceAndDevice(const std::vector<const char *> &instanceExtensions,
                                 void *nativeWindow, vk::SurfaceKHR *surfaceOut);
    /** @brief Rebuild surface/swapchain when dirty. Returns false if surface not ready. */
    bool rebuildSwapchainIfNeeded();
    /** @brief acquire + begin command buffer; recreates swapchain and retries on failure. */
    bool beginPresentCommandBuffer();

    bool initialized = false;
    bool headless_ = false;
    bool hasPresentedFrame = false;
    float maxSamplerAnisotropy = 1.f;
    std::vector<uint8_t> lastFrameRgba;
    struct CaptureCopy {
        eve::FrameCaptureBuffer metadata;
        vkb::GenericBuffer      staging;
        vk::Image               source;
        vk::ImageLayout         layout{};
        vk::ImageAspectFlags    aspect{};
        uint32_t                layer        = 0;
        size_t                  storageIndex = 0;
    };
    std::vector<CaptureCopy>  captureCopies_;
    eve::FrameCaptureSnapshot captureSnapshot_;
    std::string               captureToken_;
    vk::Fence                 captureFence_;
    uint64_t                  captureFrameId_          = 0;
    uint64_t                  captureTargetGeneration_ = 1;
    bool                      captureSubmitted_        = false;
    void                      recordFrameCapture(vk::CommandBuffer cb);
    void                      markFrameCaptureSubmitted();
    void                      pollFrameCapture();
    void                      destroyFrameCapture();
    // Persistent host-visible staging buffers for swapchain readback. The copy
    // is recorded into the present command buffer (no extra submit / no
    // per-frame GPU wait), and each present frame slot owns one slot so a
    // staging buffer is only reused after that slot's fence has signaled.
    struct ScreenReadbackSlot {
        vkb::GenericBuffer staging;
        void *mapped = nullptr;
    };
    std::vector<ScreenReadbackSlot> screenReadbackSlots;
    size_t screenReadbackBytes = 0;
    size_t readbackWriteSlot = 0;
    bool readbackReady = false;     // at least one copy submitted
    bool readbackCpuSynced = false; // newest copy already converted to lastFrameRgba
    bool readbackBgra = false;      // swapchain format of the newest captured frame
    Canvas *activeCanvas = nullptr;
    bool swapchainDirty = false;
    void markSwapchainDirty() override { swapchainDirty = true; }
    // Set from the SDL event-watch thread on Android foreground; consumed on
    // the render thread inside flushToSwapchain().
    std::atomic<bool> surfaceNeedsRecreate{false};
    void recreateSurfaceForResume();
    // False while the native window is mid-(re)creation / rotation (Android),
    // when touching the swapchain or presenting would crash the GPU driver.
    bool isRenderSurfaceReady() const;
    // Returns true only once the drawable size has been non-zero and identical
    // across consecutive frames, i.e. the surface has settled after a
    // rotation/resume and is safe to (re)build a swapchain against.
    bool isRenderSurfaceStable();
    int pendingSurfaceW = 0;
    int pendingSurfaceH = 0;
    int surfaceStableFrames = 0;
    void *sdlWindow = nullptr;
    vk::SurfaceKHR surface;

    vkb::Instance inst;
#if defined(VKB_ENABLE_VMA)
    // Declared before Device and all GPU resources so reverse member
    // destruction keeps the allocator alive until every buffer is gone.
    VmaAllocatorOwner vmaAllocatorOwner_;
#endif
    vkb::Device device;
    vkb::Swapchain swapchain;
    vkb::BuiltRenderPass renderpass;

    vk::Pipeline pipeline;
    vk::PipelineLayout pipelineLayout;
    vk::Pipeline solidAlphaPipeline;       // alpha-blended solid (BlendMode::Alpha)
    vk::Pipeline additiveSolidPipeline;    // additive solid (BlendMode::Additive)
    vk::Pipeline premultipliedSolidPipeline;
    vk::Pipeline multiplySolidPipeline;

    vk::DescriptorSetLayout texSetLayout;
    vk::UniqueDescriptorSetLayout texSetLayoutUnique;
    vk::DescriptorPool descriptorPool;
    vk::Pipeline texPipeline;
    vk::Pipeline additiveTexPipeline;
    vk::Pipeline premultipliedTexPipeline;
    vk::Pipeline multiplyTexPipeline;
    vk::Pipeline opaqueTexPipeline;
    vk::Pipeline particleDistortionPipeline;
    vk::Pipeline sceneTonemapPipeline;
    /** @brief Attachment format the present render pass / pipelines were built for. */
    vk::Format presentAttachmentFormat_ = vk::Format::eUndefined;
    SceneToneMapping              sceneToneMapping_      = SceneToneMapping::Aces;
    vk::SurfaceFormatKHR          selectedSurfaceFormat_{vk::Format::eB8G8R8A8Unorm,
                                                vk::ColorSpaceKHR::eSrgbNonlinear};
    float sceneExposure = 1.f;
    glm::vec3 sceneColorFilter{1.f};
    glm::vec3 sceneLift{0.f};
    glm::vec3 sceneInverseGamma{1.f};
    glm::vec3 sceneGain{1.f};
    float                         scenePhotographicVignette_        = 0.0F;
    float sceneTransitionVignette = 0.0F;
    float sceneTransitionVignetteSmoothness = 0.2F;
    float sceneTransitionLensDistortion = 0.0F;
    float sceneTransitionLensScale = 1.0F;
    bool sceneAutoExposure = false;
    float sceneAutoExposureMinEV = -8.f;
    float sceneAutoExposureMaxEV = 8.f;
    float sceneBloomIntensity = 0.f;
    float sceneBloomThreshold = 1.f;
    float sceneDofFocusDistance = 0.f;
    float sceneDofMaxBlurPx = 0.f;
    float sceneDofFocusRange = 8.f;
    float sceneDofNearZ = 0.1f;
    float sceneDofFarZ = 100.f;
    vk::PipelineLayout texPipelineLayout;
    vk::PipelineLayout shaderPipelineLayout;  // tex set + push constants
    vk::CommandPool uploadPool;

    vkb::BuiltRenderPass offscreenRenderPass;
    vkb::BuiltRenderPass hdrOffscreenRenderPass;
    vk::Pipeline offscreenSolidPipeline;
    vk::Pipeline offscreenSolidAlphaPipeline;
    vk::Pipeline offscreenAdditiveSolidPipeline;
    vk::Pipeline offscreenPremultipliedSolidPipeline;
    vk::Pipeline offscreenMultiplySolidPipeline;
    vk::Pipeline offscreenTexPipeline;
    vk::Pipeline offscreenAdditiveTexPipeline;
    vk::Pipeline offscreenPremultipliedTexPipeline;
    vk::Pipeline offscreenMultiplyTexPipeline;
    vk::Pipeline offscreenOpaqueTexPipeline;
    vk::Pipeline hdrOffscreenTexPipeline;
    vk::Pipeline hdrOffscreenOpaqueTexPipeline;
    vk::Pipeline hdrOffscreenAdditiveTexPipeline;
    vk::Pipeline hdrOffscreenPremultipliedTexPipeline;
    vk::Pipeline hdrOffscreenMultiplyTexPipeline;
    vk::Pipeline hdrOffscreenSolidPipeline;
    vk::Pipeline hdrOffscreenSolidAlphaPipeline;
    vk::Pipeline hdrOffscreenAdditiveSolidPipeline;
    vk::Pipeline hdrOffscreenPremultipliedSolidPipeline;
    vk::Pipeline hdrOffscreenMultiplySolidPipeline;
    vk::Pipeline hdrOffscreenLitPipeline;
    vk::Pipeline         hdrOffscreenLitAdditivePipeline;
    vk::Pipeline         hdrOffscreenLitPremultipliedPipeline;
    vk::Pipeline         hdrOffscreenLitMultiplyPipeline;
    vk::Pipeline         hdrOffscreenLitOpaquePipeline;
    vk::Pipeline hdrOffscreenTonemapPipeline;
    vk::Pipeline hdrOffscreenParticleDistortionPipeline;
    vk::Pipeline hdrGpuParticleAlphaPipeline_{};
    vk::Pipeline hdrGpuParticleAdditivePipeline_{};
    vk::Pipeline hdrGpuParticlePremultipliedPipeline_{};
    vk::Pipeline hdrGpuParticleMultiplyPipeline_{};
    vk::Pipeline hdrGpuParticleOpaquePipeline_{};
    bool presentComposeActive_ = false;

    vk::DescriptorSetLayout mesh3dSetLayout;
    vk::UniqueDescriptorSetLayout mesh3dSetLayoutUnique;
    vk::PipelineLayout mesh3dPipelineLayout;
    vk::PipelineLayout mesh3dShaderPipelineLayout;  // + push constants for custom mesh shaders
    vk::Pipeline mesh3dPipeline;
    vk::Pipeline mesh3dTransparentPipeline;
    std::array<vk::Pipeline, kMesh3DPipelineVariants> mesh3dSurfacePipelines{};
    std::array<vk::Pipeline, kPrimitive3DPipelineVariants> primitive3DPipelines{};
    std::array<vk::Pipeline, kPrimitive3DPipelineVariants> offscreenPrimitive3DPipelines{};
    std::array<vk::Pipeline, kPrimitive3DPipelineVariants> hdrOffscreenPrimitive3DPipelines{};
    // One UBO (+ per-texture descriptor sets) per draw in the current 3D frame.
    // Avoids vkUpdateDescriptorSets on a set already bound in a recording /
    // executable command buffer (which invalidates the CB).
    struct Mesh3dSetKey {
        GpuTexture *albedo = nullptr;
        GpuTexture *normal = nullptr;
        GpuTexture *env = nullptr;
        GpuTexture *reflectionProbe0 = nullptr;
        GpuTexture *reflectionProbe1 = nullptr;
        GpuTexture *height = nullptr;
        GpuTexture *depth = nullptr;
        GpuTexture *sceneColor = nullptr;
        GpuTexture *decalAlbedo = nullptr;
        GpuTexture *decalNormal = nullptr;
        GpuTexture *decalParams = nullptr;
        size_t      paletteSlot      = 0;
        bool        resourceProgram  = false;
        /** @brief Operator ==. */
        bool operator==(const Mesh3dSetKey &o) const {
            return albedo == o.albedo && normal == o.normal && env == o.env && reflectionProbe0 == o.reflectionProbe0 &&
                   reflectionProbe1 == o.reflectionProbe1 && height == o.height && depth == o.depth &&
                   sceneColor == o.sceneColor && decalAlbedo == o.decalAlbedo && decalNormal == o.decalNormal &&
                   decalParams == o.decalParams && paletteSlot == o.paletteSlot && resourceProgram == o.resourceProgram;
        }
    };
    struct Mesh3dSetKeyHash {
        /** @brief Operator . */
        size_t operator()(const Mesh3dSetKey &k) const {
            return std::hash<GpuTexture *>()(k.albedo) ^ (std::hash<GpuTexture *>()(k.normal) << 1) ^
                   (std::hash<GpuTexture *>()(k.env) << 2) ^ (std::hash<GpuTexture *>()(k.height) << 3) ^
                   (std::hash<GpuTexture *>()(k.reflectionProbe0) << 8) ^
                   (std::hash<GpuTexture *>()(k.reflectionProbe1) << 9) ^ (std::hash<GpuTexture *>()(k.depth) << 4) ^
                   (std::hash<GpuTexture *>()(k.sceneColor) << 10) ^ (std::hash<GpuTexture *>()(k.decalAlbedo) << 5) ^
                   (std::hash<GpuTexture *>()(k.decalNormal) << 6) ^ (std::hash<GpuTexture *>()(k.decalParams) << 7) ^
                   k.paletteSlot ^ (size_t(k.resourceProgram) << 11);
        }
    };
    // Per-frame-slot UBO rings, keyed by Present::frames_in_flight so a frame
    // never overwrites a UBO that an in-flight frame is still reading.
    // Per-draw data is written at dynamic offsets into the ring and the same
    // descriptor set (cached per texture combination) is re-bound with a new
    // offset, so descriptor-pool usage is bounded by texture count instead of
    // growing with draw count.
    struct Mesh3dFrameSlots {
        vkb::GenericBuffer uboRing;            // capacity * mesh3dUboStride bytes
        vkb::GenericBuffer shadowRing;         // capacity * shadowUboStride bytes
        size_t             capacity      = 0;  // per-draw slot count the rings hold
        size_t             drawIndex     = 0;
        size_t             lastDrawCount = 0;
        std::unordered_map<Mesh3dSetKey, vkb::BoundSet, Mesh3dSetKeyHash> sets;
        std::map<std::pair<size_t, GpuTexture*>, vkb::BoundSet>           skinSets;
        std::vector<vkb::GenericBuffer>                                   palettes;
        size_t                                                            activePalette = 0;
    };
    std::vector<Mesh3dFrameSlots> mesh3dFrameSlots;
    Texture                      *whiteTexture            = nullptr;
    Texture                      *defaultExtrasArray = nullptr;
    Texture                      *defaultColorsArray = nullptr;
    Texture                      *defaultVertexArray = nullptr;
    Texture                      *defaultMotionArray = nullptr;
    Texture                      *defaultVegetationFadeNoise = nullptr;
    /** @brief 1x1 white cubemap used as the bindless cubemap-array placeholder. */
    Texture                      *defaultBindlessCube     = nullptr;
    Texture                      *flatNormalTexture3D     = nullptr;
    Texture                      *flatHeightTexture3D     = nullptr;
    Texture                      *defaultEnvCubemap       = nullptr;
    Texture                      *mesh3dNormalTexture     = nullptr;
    Texture                      *mesh3dHeightTexture     = nullptr;
    Texture *mesh3dEnvTexture = nullptr;
    Texture *mesh3dSceneDepthTexture = nullptr;
    Texture *mesh3dSceneColorTexture = nullptr;
    float mesh3dEnvIntensity = 0.f;
    glm::vec3 mesh3dEnvProbeCenter{0.f};
    glm::vec3 mesh3dEnvProbeExtent{0.f};
    ReflectionProbeUpload mesh3dReflectionProbes{};
    float mesh3dMetallic = 0.f;
    float mesh3dRoughness = 0.45f;
    SurfaceMode mesh3dSurfaceMode = SurfaceMode::Opaque;
    BlendMode mesh3dSurfaceBlend = BlendMode::Alpha;
    bool mesh3dSurfaceDepthWrite = false;
    bool mesh3dSurfaceDoubleSided = false;
    float mesh3dAlphaCutoff = 0.5f;
    std::string mesh3dAlphaTechnique = "cutoff";
    glm::vec4 mesh3dLodFade{1.f, 0.f, 0.f, 0.f};
    float mesh3dTexBombScale = 4.f;
    float mesh3dTexBombStrength = 0.f;
    float mesh3dTexBombRot = 1.f;
    float mesh3dParallaxScale = 0.f;
    float mesh3dParallaxMinLayers = 8.f;
    float mesh3dParallaxMaxLayers = 32.f;
    glm::vec4 mesh3dVirtualTexture{0.f};
    glm::vec4 mesh3dVirtualAtlas{0.f};
    Lighting3DPack mesh3dLighting{};
    ShadowUpload mesh3dShadows{};
    bool mesh3dShadowReceive = true;
    int mesh3dSkinInfluenceLimit = 4;

    // Clustered forward (separate set layout / pipeline; default PBR only).
    bool mesh3dClusteredActive = false;
    ClusteredLightingUpload mesh3dClustered{};
    vk::DescriptorSetLayout mesh3dClusteredSetLayout;
    vk::UniqueDescriptorSetLayout mesh3dClusteredSetLayoutUnique;
    vk::PipelineLayout mesh3dClusteredPipelineLayout;
    vk::Pipeline mesh3dClusteredPipeline;
    // Per-frame clustered storage (lights / cluster table / light indices),
    // multi-buffered so an in-flight frame's forward pass never reads storage
    // that the next frame is overwriting.
    struct ClusteredStorage {
        vkb::GenericBuffer lightsBuf;
        vkb::GenericBuffer tableBuf;
        vkb::GenericBuffer indicesBuf;
        size_t             lightsCap  = 0;
        size_t             tableCap   = 0;
        size_t             indicesCap = 0;
    };
    std::vector<ClusteredStorage> clusteredStorages;  // per swapchain frame slot
    struct Mesh3dClusteredFrameSlots {
        vkb::GenericBuffer uboRing;     // capacity * mesh3dClusteredUboStride bytes
        vkb::GenericBuffer shadowRing;  // capacity * shadowUboStride bytes
        size_t             capacity      = 0;
        size_t             drawIndex     = 0;
        size_t             lastDrawCount = 0;
        std::unordered_map<Mesh3dSetKey, vkb::BoundSet, Mesh3dSetKeyHash> sets;
    };
    std::vector<Mesh3dClusteredFrameSlots> mesh3dClusteredFrameSlots;

    /** @brief Dynamic-offset strides aligned to minUniformBufferOffsetAlignment. */
    uint32_t mesh3dUboStride          = 0;
    uint32_t shadowUboStride          = 0;
    uint32_t mesh3dClusteredUboStride = 0;
    /** @brief Last pipeline bound in drawMeshShader, so identical binds are skipped. */
    vk::Pipeline lastMesh3dPipeline          = nullptr;
    vk::Pipeline lastMesh3dClusteredPipeline = nullptr;

    // Ping-pong copies so frame N+1 can write while frame N still samples.
    static constexpr uint32_t kAsyncResourceCopies = 2;

    // ---- GPU-driven (stage 0): bindless set + per-frame arena + tables ----
    GpuDrivenCaps  gpuDrivenCaps_{};
    RayTracingCaps rayTracingCaps_{};
    // Nonzero only after device creation enabled the 16x16x16 FP16-to-FP32 mode.
    uint32_t                matrixSubgroupSize_ = 0;
    std::vector<FrameArena> frameArenas_;

    vk::UniqueDescriptorSetLayout bindlessSetLayoutUnique_{};
    vk::DescriptorSetLayout bindlessSetLayout_ = nullptr;
    vk::DescriptorPool bindlessPool_ = nullptr;
    // One bindless set per frame-in-flight slot. A frame rewrites only the set
    // belonging to its own slot, and only AFTER acquireForFrame() has waited
    // that slot's fence; pending command buffers therefore never observe a
    // descriptor set being rewritten (VUID-vkUpdateDescriptorSets-None-03047).
    // The texture arrays (bindings 0/1) are mirrored into every set at
    // registration time so any slot can sample any registered texture.
    std::vector<vk::DescriptorSet> bindlessSets_;
    std::vector<GpuTexture *> bindlessTextures2D_;
    std::vector<uint32_t> bindlessFree2D_;
    std::vector<GpuTexture *> bindlessCubemaps_;
    std::vector<uint32_t> bindlessFreeCube_;

    vkb::GenericBuffer meshTableBuffer_;
    std::vector<GpuMeshRecord> meshTableRecords_;
    /** @brief Parallel to meshTableRecords_: the GpuMesh owning each record (for binding). */
    std::vector<GpuMesh *> meshRecordOwners_;
    uint32_t meshTableCapacity_ = 0;

    vkb::GenericBuffer materialTableBuffer_;
    std::vector<GpuMaterialRecord> materialTableRecords_;
    std::vector<uint32_t> materialTableFree_;
    std::unordered_map<const Material *, uint32_t> materialTableIndex_;
    uint32_t materialTableCapacity_ = 0;

    uint32_t registerBindlessTexture2D(GpuTexture *tex);
    uint32_t registerBindlessTextureCube(GpuTexture *tex);
    void unregisterBindlessTexture(GpuTexture *tex);
    uint32_t          registerMeshRecord(GpuMesh *gpu, const std::vector<MeshVertex> *vertices = nullptr,
                                         const std::vector<uint32_t> *indices = nullptr);
    void syncMeshTable();
    GpuMaterialRecord buildMaterialRecord(Material *material);
    void createBindlessSet();
    /** @brief Bindless set owned by the current frame slot (safe to rewrite this frame). */
    vk::DescriptorSet bindlessSetForFrame() const;

    // ---- GPU-driven (stage 3): pooled vertices + visibility buffer ----
    /** @brief Interleaved pools (SoA) for the resolve to fetch attributes by index. */
    struct GpuVertexPool {
        vkb::GenericBuffer positions;  // vec4 per vertex (16B; w unused)
        vkb::GenericBuffer normals;    // vec4 per vertex
        vkb::GenericBuffer uvs;        // vec2 per vertex (8B)
        vkb::GenericBuffer indices;    // uint32 (u16 meshes converted)
        uint32_t vertexCount = 0;
        uint32_t indexCount = 0;
    };
    GpuVertexPool gpuVertexPool_;
    void ensureGpuVertexPool();
    void growGpuVertexPool(uint32_t needVertices, uint32_t needIndices);
    /** @brief Rewrite bindless bindings 18-21 (pool buffers) in every slot set. */
    void bindGpuVertexPoolBindless();
    void appendGpuMeshToPool(GpuMesh &gpu, const std::vector<MeshVertex> *vertices = nullptr,
                             const std::vector<uint32_t> *indices = nullptr);

    // ---- GPU-driven (stage 3): virtual geometry ----
    static constexpr uint32_t kMaxVgAssets = 64;
    static constexpr uint32_t kMaxVgClusters = 65536;
    static constexpr uint32_t kMaxVgInstances = 256;
    struct VgGpuInstance {
        glm::mat4 model{1.f};
        uint32_t  materialId   = 0;
        uint32_t  assetId      = 0;
        uint32_t  clusterBase  = 0;
        uint32_t  clusterCount = 0;
    };
    struct VgAssetRange {
        uint32_t clusterBase  = 0;
        uint32_t clusterCount = 0;
    };
    struct VgGpuBuffers {
        vkb::GenericBuffer positions;      // float xyz stream (growable)
        vkb::GenericBuffer normals;        // float xyz stream
        vkb::GenericBuffer uvs;            // float st stream
        vkb::GenericBuffer triangles;      // u32 global triangle stream
        vkb::GenericBuffer clusters;       // GpuVgCluster (4 x uvec4)
        vkb::GenericBuffer clusterAssets;  // u32 per cluster -> asset id
        vkb::GenericBuffer visible;        // kAsyncResourceCopies x (counter + ids)
        vkb::GenericBuffer indirect;       // kAsyncResourceCopies x VkDrawIndirectCommand
        vkb::GenericBuffer instances;      // kAsyncResourceCopies x VgGpuInstance
    };
    VgGpuBuffers vgGpu_;
    std::vector<VgAssetRange> vgAssetRanges_;
    uint32_t vgClusterCount_ = 0;   // total clusters across uploaded assets
    uint32_t vgAssetCount_ = 0;
    uint32_t vgVertexCount_ = 0;    // global position-stream vertices
    uint32_t vgTriangleCount_ = 0;  // global triangle-stream indices
    uint32_t                  vgFrameInstanceCount_ = 0;
    uint32_t                  vgFrameWorkCount_     = 0;
    uint32_t vgLastVisible_ = 0;
    bool vgAnyThisFrame_ = false;
    ComputePass vgCullPass_;
    vk::Pipeline gbufferVgVisPipeline = nullptr;
    void ensureVgBuffers();
    void growVgBuffers(uint32_t needClusters, uint32_t needVertices, uint32_t needTriangles);
    /** @brief Rewrite bindless 22-25/28 (static pool ranges) in every slot set. */
    void bindVgPoolBindless();
    /** @brief Point bindings 26-29 at the current slot's per-frame ranges. */
    void bindVgFrameBindless(vk::DescriptorSet bindless, size_t slot);
    /** @brief Record the VG cluster cull dispatch + barriers (compute section). */
    void recordVgCull();
    /** @brief Record VG cluster draws (vis pass) via drawIndirectCount. */
    void drawVgClusters(vk::CommandBuffer cb);

    // ---- GPU-driven (stage 1): opaque forward path ----
    bool gpuDrivenEnabled_ = false;
    uint32_t lastGpuDrivenDrawCount_ = 0;
    vk::PipelineLayout mesh3dGpuDrivenPipelineLayout = nullptr;
    vk::Pipeline mesh3dGpuDrivenPipeline = nullptr;
    vk::Pipeline resolveVisPipeline = nullptr;
    // Phase C: Hybrid clustered deferred lighting (fullscreen into scene color).
    vk::DescriptorSetLayout       deferredLightingSetLayout{};
    vk::UniqueDescriptorSetLayout deferredLightingSetLayoutUnique;
    vk::PipelineLayout            deferredLightingPipelineLayout{};
    vk::Pipeline                  deferredLightingPipeline{};
    // Reused only after the present model has waited for this frame slot.
    // Graphics owns buffers; descriptor sets belong to descriptorPool.
    struct DeferredLightingFrame {
        vkb::GenericBuffer ubo;
        vk::DescriptorSet  set{};
    };
    std::vector<DeferredLightingFrame> deferredLightingFrames;
    vk::Sampler                   deferredLightingSampler{};
    void createMesh3DGpuDrivenPipeline();
    /** @brief Per-frame set0 (dynamic Frame UBO + shadow ring offsets). */
    struct GpuDrivenFrameSet0 {
        vk::DescriptorSet set;
        uint32_t uboOffset = 0;
        uint32_t shadowOffset = 0;
    };
    GpuDrivenFrameSet0 gpuDrivenFrameSet0();
    void createResolveVisPipeline(const vkb::BuiltRenderPass &rp,
                                  vk::SampleCountFlagBits samples);
    /** @brief Create bindless set + frame arenas + GPU-driven mesh pipeline. */
    void initGpuDrivenResources();
    /** @brief GBuffer vis render pass + vis pipelines (called by createGBufferResources). */
    void createGpuDrivenVisResources(int width, int height);
    void destroyGpuDrivenVisResources();

    // ---- GPU-driven (stage 2): HZB + GPU cull ----
    struct GpuDrivenCullSlot {
        vkb::GenericBuffer visibleFlags;    // uint32 per instance (GPU-written)
        vkb::GenericBuffer compacted;       // GpuInstance per instance (GPU-written)
        vkb::GenericBuffer indirect;        // GpuIndirectCommand per bucket (GPU-written)
        vkb::GenericBuffer indirectNI;      // VkDrawIndirectCommand per bucket (non-indexed)
        vkb::GenericBuffer bucketCounters;  // uint32 per bucket (GPU atomic, CPU-reset)
        vkb::GenericBuffer hzb;             // header + R32F mip chain (GPU-written)
        vkb::GenericBuffer cullParams;      // GpuCullParams UBO (CPU-written)
    };
    std::vector<GpuDrivenCullSlot> gpuDrivenCullSlots_;
    vkb::GenericBuffer gpuDrivenCullParamsPlaceholder_;  // valid UBO target at set creation
    int gpuDrivenCullWidth = 0;
    int gpuDrivenCullHeight = 0;
    uint32_t gpuDrivenCullMaxMip = 0;
    vk::PipelineLayout gpuDrivenComputeLayout = nullptr;
    vk::DescriptorSetLayout gpuDrivenComputeEmptyLayout_ = nullptr;
    ComputePass hzbBuildPass_;
    ComputePass cullPass_;
    ComputePass emitPass_;
    bool gpuDrivenCullReady_ = false;
    bool gpuDrivenScenePassPending_ = false;
    // Per-frame CPU metadata for the cull chain (uploaded to the frame arena).
    std::vector<uint32_t> gpuDrivenBucketIds_;
    std::vector<uint32_t> gpuDrivenBucketOffsets_;
    std::vector<uint32_t> gpuDrivenBatchBases_;
    std::vector<uint32_t> gpuDrivenBucketMeshIds_;
    uint32_t gpuDrivenBucketCount_ = 0;
    uint32_t              boundForwardDrawCount_      = 0;
    uint32_t              gpuDrivenTableBucketCount_  = 0;
    uint32_t gpuDrivenCullInstanceCount_ = 0;
    uint32_t gpuDrivenLastCullSlot_ = 0;
    FrameArena::Alloc gpuDrivenInstAlloc_{};
    FrameArena::Alloc gpuDrivenBucketIdAlloc_{};
    FrameArena::Alloc gpuDrivenBucketOffAlloc_{};
    void ensureGpuDrivenCullResources(int width, int height);
    void recordGpuDrivenHzbBuild();
    void gpuDrivenRecordComputeSection(const glm::mat4 &viewProj, const glm::vec3 &eye,
                                       float fovYDeg, float nearZ, float farZ);
    void destroyGpuDrivenCullResources();
    GpuDrivenCullSlot &currentGpuDrivenCullSlot();
    GpuDrivenCullSlot &gpuDrivenCullSlot(uint32_t frameSlot);

    // CSM shadow map (3 cascade layers), one array per in-flight slot.
    struct ShadowMapSlot {
        vkb::DepthArrayImage image;
        vk::Framebuffer      framebuffers[ShadowConfig::kTotalLayers]{};
    };
    std::vector<ShadowMapSlot> shadowMaps;
    /** @brief Edge length of the currently allocated shadow depth array (0 = none). */
    int                           allocatedShadowMapSize = 0;
    vkb::DepthSampler shadowSampler{};
    vk::Sampler shadowRawSampler{};
    vkb::BuiltRenderPass shadowRenderPass{};
    vk::PipelineLayout shadowPipelineLayout{};
    vk::Pipeline shadowPipeline{};
    vk::Pipeline shadowSingleSidedPipeline{};
    vk::PipelineLayout shadowAlphaPipelineLayout{};
    vk::Pipeline shadowAlphaPipeline{};
    vk::Pipeline shadowAlphaSingleSidedPipeline{};
    vk::PipelineLayout skinPassPipelineLayout{};
    vk::DescriptorSetLayout skinPassSetLayout{};
    vk::UniqueDescriptorSetLayout skinPassSetLayoutUnique;
    vk::Pipeline shadowSkinPipeline{};
    vk::Pipeline shadowSkinSingleSidedPipeline{};
    vk::Pipeline shadowSkinAlphaPipeline{};
    vk::Pipeline shadowSkinAlphaSingleSidedPipeline{};
    int shadowPassCascade = -1;
    struct ShadowDraw {
        Mesh *mesh = nullptr;
        glm::mat4 mvp{1.f};
        Texture *albedo = nullptr;
        bool alphaTest = false;  // use the alpha-cutout shadow pipeline
        bool doubleSided = true;
        glm::vec4 lodFade{1.f, 0.f, 0.f, 0.f};
        vk::DescriptorSet skinSet{};
        uint32_t skinUboOffset = 0;
    };
    struct ShadowAlphaPush {
        glm::mat4 mvp{1.f};
        glm::vec4 lodFade{1.f, 0.f, 0.f, 0.f};
    };
    std::vector<ShadowDraw> shadowPassDraws;
    std::vector<ShadowDraw> shadowCascadeDraws[ShadowConfig::kTotalLayers];
    uint32_t shadowPendingMask = 0;
    ShadowMapSlot &currentShadowMap();
    vk::ImageView currentShadowArrayView();

    // Screen-space G-buffer (normal / linear-depth / albedo + HW depth).
    struct GBufferPush {
        glm::mat4 mvp{1.f};
        // The three rows hold the precomputed inverse-transpose normal matrix.
        glm::vec4 modelR0{1.f, 0.f, 0.f, 0.f};
        glm::vec4 modelR1{0.f, 1.f, 0.f, 0.f};
        glm::vec4 modelR2{0.f, 0.f, 1.f, 0.f};
        glm::vec4 clip{0.1f, 100.f, 0.f, 0.f};
        /** @brief Describes the per-instance vertex binding. @param binding Binding index. @return Vulkan binding
         * description. */
        static vk::VertexInputBindingDescription getBindingDescription(uint32_t binding) {
            return {binding, sizeof(GBufferPush), vk::VertexInputRate::eInstance};
        }
        /** @brief Describes the eight instance attributes. @param binding Binding index. @return Attribute
         * descriptions.
         *  @cost Allocates eight descriptions once when the G-buffer pipeline is created. */
        static std::vector<vk::VertexInputAttributeDescription> getAttributeDescription(uint32_t binding) {
            std::vector<vk::VertexInputAttributeDescription> attributes;
            attributes.reserve(8);
            for (uint32_t i = 0; i < 8; ++i)
                attributes.push_back({7u + i, binding, vk::Format::eR32G32B32A32Sfloat, i * 16u});
            return attributes;
        }
    };
    static_assert(sizeof(GBufferPush) == 128, "GBuffer push constants must be 128 bytes");
    struct GBufferDraw {
        Mesh *mesh = nullptr;
        Texture *albedo = nullptr;
        GBufferPush push{};
        TemporalSurfaceGpu temporal{};
        // Immutable frame-slot resources prepared on the render thread; workers only bind them.
        vk::Pipeline                   pbrPipeline{};
        vk::PipelineLayout             pbrLayout{};
        vk::DescriptorSet              pbrSet{};
        vk::Buffer                     pbrUv{};
        std::array<vk::DeviceSize, 11> pbrUvOffsets{};
        glm::vec4                      pbrClip{};
        glm::vec2                      pbrFactors{};
        bool alphaTest = false;  // use the alpha-cutout gbuffer pipeline
        vk::DescriptorSet skinSet{};
        uint32_t skinUboOffset = 0;
    };
    struct GBufferSlot {
        std::vector<TemporalSurfaceGpu> temporalRecords;
        vkb::GenericBuffer              temporalBuffer, temporalPaletteBuffer;
        vk::DescriptorPool              temporalPool{};
        vk::DescriptorSet               temporalSet{};
        vkb::GenericBuffer instanceBuffer;
        size_t             instanceCapacity = 0;
        vkb::ColorTarget normal;
        vkb::ColorTarget depthColor;
        vkb::ColorTarget albedo;
        vkb::ColorTarget pbrParams;  // RGBA8: metallic, roughness, occlusion, specularFactor
        vkb::ColorTarget emissive;   // RGB emissive, A = packed decal receiver and layer
        vkb::ColorTarget visID;    // R32G32UI: x = instance, y = pooled index offset
        vkb::ColorTarget visBary;  // R16G16F: barycentric (u, v)
        vkb::DepthTarget depth;
        vk::Framebuffer framebuffer{};
        vk::Framebuffer visFramebuffer{};
        GpuTexture normalGpu{};
        GpuTexture depthColorGpu{};
        GpuTexture albedoGpu{};
        GpuTexture       pbrParamsGpu{};
        GpuTexture       emissiveGpu{};
        GpuTexture visIDGpu{};
        GpuTexture visBaryGpu{};
        GpuTexture depthGpu{};
        Texture normalTex{};
        Texture depthColorTex{};
        Texture albedoTex{};
        Texture          pbrParamsTex{};
        Texture          emissiveTex{};
        Texture visIDTex{};
        Texture visBaryTex{};
        Texture depthTex{};
    };
    int gbufferWidth = 0;
    int gbufferHeight = 0;
    std::vector<GBufferSlot> gbufferSlots;
    vkb::BuiltRenderPass gbufferRenderPass{};
    vkb::BuiltRenderPass gbufferVisRenderPass{};
    vk::PipelineLayout gbufferPipelineLayout{};
    vk::Pipeline gbufferPipeline{};
    vk::Pipeline             gbufferInstancedPipeline{};
    vk::Pipeline gbufferAlphaPipeline{};
    vk::Pipeline gbufferSkinPipeline{};
    vk::Pipeline gbufferSkinAlphaPipeline{};
    vk::Pipeline gbufferVisPipeline = nullptr;
    bool gbufferPassActive = false;
    bool gbufferPending = false;
    std::vector<GBufferDraw> gbufferPassDraws;
    std::vector<float>       gbufferTemporalPalettes;
    vk::DescriptorSetLayout  temporalSurfaceSetLayout{};
    void                     ensureTemporalSurfaceLayout();
    void                     uploadTemporalSurfaces(GBufferSlot &slot, std::span<const TemporalSurfaceGpu> surfaces,
                                                    std::span<const float> palettes);
    struct GBufferInstancedBatch {
        size_t         first = 0;
        uint32_t       count = 0;
        vk::Buffer     buffer{};
        vk::DeviceSize offset = 0;
    };
    std::vector<GBufferInstancedBatch> gbufferInstancedBatches;
    void                               prepareGBufferInstanceBatches();
    GBufferSlot *currentGBufferSlot();

    // Screen-space decal layer: box-projected decals write albedo/normal/params
    // targets after the G-buffer; mesh3d.frag samples them before lighting.
    /** @brief Per-instance GPU data (std140, matches decal_box.vert). */
    struct DecalInstanceData {
        glm::mat4 model{1.f};
        glm::vec4 uvRect{0.f, 0.f, 1.f, 1.f};
        glm::vec4 fadeParams{1.f, 0.f, 0.f, 0.f};   // fade, normalStrength, roughStrength, metalStrength
        glm::vec4 extraParams{0.f, 0.f, 0.f, 0.f};  // emissive, receiverSelection, projectionMode, sharpness
        glm::vec4 surfaceParams{0.f, 8.f, 24.f, 0.06f};  // POM scale/min/max, edge fade width
    };
    static_assert(sizeof(DecalInstanceData) == 128, "DecalInstanceData must be 128 bytes");
    struct DecalCameraUBO {
        glm::mat4 viewProj{1.f};
        glm::mat4 invViewProj{1.f};
        glm::vec4 nearFarTexel{0.1f, 100.f, 0.f, 0.f};  // x=near, y=far, z=1/w, w=1/h
    };
    /** @brief Hard cap on decal instances per frame (SSBO capacity). */
    static constexpr size_t kMaxDecalInstances = 512;
    struct DecalDraw {
        Mesh* patch = nullptr;
        Mesh* poseSource = nullptr;
        glm::mat4 model{1.f};
        Texture *albedo = nullptr;
        Texture *normal = nullptr;
        Texture *params = nullptr;
        float uvRect[4] = {0.f, 0.f, 1.f, 1.f};
        float fade = 1.f;
        float normalStrength = 0.f;
        float roughnessStrength = 0.f;
        float metalStrength = 0.f;
        float emissiveStrength = 0.f;
        uint32_t receiverSelection = 0;  // blend, exact target and layer mask
        int projectionMode = 0;  // 0 = planar, 1 = local triplanar, 2 = spherical, 3 = world-aligned
        float blendSharpness = 4.f;
        float parallaxScale = 0.f;
        float parallaxMinLayers = 8.f;
        float parallaxMaxLayers = 24.f;
        float edgeFadeWidth = 0.06f;
    };
    struct DecalSetKey {
        GpuTexture *albedo = nullptr;
        GpuTexture *normal = nullptr;
        GpuTexture *params = nullptr;
        GpuTexture *depth = nullptr;
        GpuTexture *gbNormal = nullptr;
        GpuTexture *gbEmissive = nullptr;
        vk::Buffer palette{};
        /** @brief Operator ==. */
        bool operator==(const DecalSetKey &o) const {
            return albedo == o.albedo && normal == o.normal && params == o.params &&
                   depth == o.depth && gbNormal == o.gbNormal && gbEmissive == o.gbEmissive && palette == o.palette;
        }
    };
    struct DecalSetKeyHash {
        /** @brief Operator . */
        size_t operator()(const DecalSetKey &k) const {
            return std::hash<GpuTexture *>()(k.albedo) ^
                   (std::hash<GpuTexture *>()(k.normal) << 1) ^
                   (std::hash<GpuTexture *>()(k.params) << 2) ^
                   (std::hash<GpuTexture *>()(k.depth) << 3) ^
                   (std::hash<GpuTexture *>()(k.gbNormal) << 4) ^
                   (std::hash<GpuTexture *>()(k.gbEmissive) << 5) ^ std::hash<VkBuffer>()(VkBuffer(k.palette));
        }
    };
    struct DecalSlot {
        vkb::ColorTarget albedo;
        vkb::ColorTarget normal;
        vkb::ColorTarget params;
        vk::Framebuffer framebuffer{};
        GpuTexture albedoGpu{};
        GpuTexture normalGpu{};
        GpuTexture paramsGpu{};
        Texture albedoTex{};
        Texture normalTex{};
        Texture paramsTex{};
        vkb::GenericBuffer cameraUbo;  // capacity 1 per frame slot
        std::vector<vkb::GenericBuffer> patchPalettes;
        std::unordered_map<DecalSetKey, vkb::BoundSet, DecalSetKeyHash> sets;
    };
    int decalWidth = 0;
    int decalHeight = 0;
    std::vector<DecalSlot> decalSlots;
    vkb::BuiltRenderPass decalRenderPass{};
    vk::DescriptorSetLayout decalSetLayout;
    vk::UniqueDescriptorSetLayout decalSetLayoutUnique;
    vk::PipelineLayout decalPipelineLayout{};
    vk::Pipeline decalPipeline{};
    vk::Pipeline meshDecalPipeline{};
    bool decalPassActive = false;
    bool decalPending = false;
    /** @brief True once the decal layer was recorded this frame (else mesh3d
     *  samples placeholders so stale layer data never leaks in). */
    bool decalLayerFresh = false;
    std::vector<DecalDraw> decalPassDraws;
    vk::Pipeline lastDecalPipeline = nullptr;
    Mesh *decalUnitBox = nullptr;
    /** @brief 1x1 placeholders for decal atlas slots / layer when feature is off. */
    Texture *decalFlatAlbedo = nullptr;
    Texture *decalFlatNormal = nullptr;
    Texture *decalFlatParams = nullptr;
    glm::mat4 decalViewProj{1.f};
    float decalNear = 0.1f;
    float decalFar = 100.f;
    // Two lazily-created FrameGraphs per in-flight slot: G-buffer-only (0),
    // or all shadow layers plus G-buffer (1), with passes in one layer,
    // recorded concurrently on JobSystem workers. Each graph's command buffer
    // is only reused two frames later — by then the present slot fence (waited
    // in Present::begin) guarantees the previous graph submit has completed
    // (same queue, submitted before the present command buffer). The graphs
    // import the engine-owned shadow array + ColorTarget images; the engine
    // keeps ownership so readback / entity-ID rendering / postFX wrappers keep
    // working unchanged.
    std::array<std::array<std::unique_ptr<vkb::FrameGraph>, 2>, kAsyncResourceCopies> deferredFrameGraphs_;
    FrameGraphRecordingState                                           deferredRecordingState_;
    // Only fully overwritten pipeline intermediates are frame-local. User canvases
    // and temporal histories retain their persistent-image semantics.
    std::array<std::vector<Canvas *>, 2> framePostTargets_;
    Canvas                              &prepareFramePostTarget(FramePostTarget target, int width, int height) override;
    void                                 releaseFramePostTargets();
    vkb::FrameGraph *currentDeferredFrameGraph();
    /** @brief True once this frame slot's deferred graph was recorded+submitted. */
    bool deferredGraphRecorded_ = false;
    size_t deferredGraphRecordedSlot_ = 0;
    /** @brief Build the selected deferred plan per slot from current targets. */
    void buildDeferredFrameGraphs();
    /** @brief On the render thread, wait for submitted work and release graph
     * borrowers before replacing their
     * engine-owned shadow/G-buffer targets.
     */
    void resetDeferredFrameGraphs();
    /** @brief Draws one CSM cascade's pending casters into a FrameGraph pass CB. */
    void recordShadowCascadePass(vkb::FrameGraphPassContext &ctx, int cascade);
    void recordShadowCascadeDraws(vk::CommandBuffer cb, int cascade, uint32_t size);
    /** @brief Draws the pending G-buffer list into a FrameGraph pass CB. */
    void recordGBufferPassDraws(vkb::FrameGraphPassContext &ctx);

    struct SceneColorSlot {
        vkb::ColorTarget msaaColor;
        vkb::ColorTarget color;
        vkb::DepthTarget depth;
        vk::Framebuffer framebuffer{};
        GpuTexture colorGpu{};
        Texture colorTex{};
    };
    int sceneColorWidth = 0;
    int sceneColorHeight = 0;
    vk::Format sceneColorFormat = vk::Format::eUndefined;
    vk::SampleCountFlagBits sceneColorSamples = vk::SampleCountFlagBits::e1;
    std::vector<SceneColorSlot> sceneColorSlots;
    size_t completedSceneColorSlot = 0;
    bool sceneColorHistoryValid = false;
    vkb::BuiltRenderPass sceneColorRenderPass{};
    vk::RenderPass sceneColorResumeRenderPass{};
    bool sceneColorPassOpen = false;
    vk::RenderPass scenePassPipelineTarget = vk::RenderPass{};
    vk::SampleCountFlagBits scenePassPipelineSamples = vk::SampleCountFlagBits::e1;
    int appliedMsaa = -1;
    SceneColorSlot *currentSceneColorSlot();

    // Offscreen 3D render-to-canvas (color + D32 depth) used for planar
    // reflection / render targets. Rendered on a dedicated command buffer and
    // submitted directly to the graphics queue (no swapchain / present).
    vkb::BuiltRenderPass offscreen3DRenderPass{};
    vkb::BuiltRenderPass hdrOffscreen3DRenderPass{};
    vk::Pipeline offscreen3DMeshPipeline = nullptr;
    vk::Pipeline hdrOffscreen3DMeshPipeline = nullptr;
    std::array<vk::Pipeline, kMesh3DPipelineVariants> offscreen3DSurfacePipelines{};
    std::array<vk::Pipeline, kMesh3DPipelineVariants> hdrOffscreen3DSurfacePipelines{};
    vk::UniqueDescriptorSetLayout reflectionProbeFilterSetLayout;
    vk::UniquePipelineLayout reflectionProbeFilterPipelineLayout;
    ComputePass reflectionProbeFilterPass;
    vk::CommandPool offscreen3DPool = nullptr;
    // Each slot owns every mutable upload read by its pending queue submission.
    // Images stay Canvas-owned; destruction/readback waits for submitted work.
    struct Offscreen3DSlot {
        vk::CommandBuffer                  command;
        vk::Fence                          fence;
        vk::QueryPool                      timestamps;
        mutable bool                       pending = false;
        Mesh3dFrameSlots                   meshes;
        Mesh3dClusteredFrameSlots          clusteredMeshes;
        ClusteredStorage                   clusteredStorage;
        std::vector<vkb::HostVertexBuffer> primitives;
        size_t                             primitiveIndex = 0;
        vk::ImageLayout                    priorColor     = vk::ImageLayout::eUndefined;
        vk::ImageLayout                    priorDepth     = vk::ImageLayout::eUndefined;
        vk::ImageLayout                    priorShadow    = vk::ImageLayout::eUndefined;
        uint32_t                           shadowMask     = 0;
        size_t                             shadowSlot     = 0;
    };
    static constexpr size_t                        kOffscreen3DSlots = 3;
    std::array<Offscreen3DSlot, kOffscreen3DSlots> offscreen3DSlots_;
    size_t                                         offscreen3DSlot_     = 0;
    size_t                                         nextOffscreen3DSlot_ = 0;
    vk::CommandBuffer &offscreen3DCommand() { return offscreen3DSlots_[offscreen3DSlot_].command; }
    void               retireOffscreen3DSlot(const Offscreen3DSlot &slot, bool wait) const;
    void               waitForOffscreen3DWork();
    vk::QueryPool offscreen3DTimestampQueryPool = nullptr;
    float offscreen3DTimestampPeriodNs = 0.f;
    mutable float      lastOffscreen3DGpuDurationMs  = 0.f;
    bool offscreen3DPassOpen = false;
    bool offscreen3DHDRActive = false;
    OffscreenCanvas *offscreen3DCanvas = nullptr;

    // Dedicated 4x-MSAA color target for the UI overlay (ImGui), resolved to a
    // single-sample texture that is composited as the top-most fullscreen quad.
    struct UiColorSlot {
        vkb::ColorTarget msaaColor;
        vkb::ColorTarget color;
        vk::Framebuffer framebuffer{};
        GpuTexture colorGpu{};
        Texture colorTex{};
    };
    int uiColorWidth = 0;
    int uiColorHeight = 0;
    vk::Format uiColorFormat = vk::Format::eUndefined;
    vk::SampleCountFlagBits uiColorSamples = vk::SampleCountFlagBits::e1;
    std::vector<UiColorSlot> uiColorSlots;
    vkb::BuiltRenderPass uiRenderPass{};
    vk::Pipeline uiTexturePipeline{};
    vk::Pipeline uiTextureOpaquePipeline{};
    UiColorSlot *currentUiColorSlot();

    // Linear HDR compose target: scene + overlays blend in paper-white-relative
    // display-linear space, then a single fullscreen tonemap encodes to the
    // HDR10/scRGB swapchain.
    struct PresentComposeSlot {
        vkb::ColorTarget color;
        vk::Framebuffer framebuffer{};
        GpuTexture colorGpu{};
        Texture colorTex{};
    };
    int presentComposeWidth = 0;
    int presentComposeHeight = 0;
    std::vector<PresentComposeSlot> presentComposeSlots;

    vkb::Present presentModel;
    vkb::RecordingCmd presentRecording;
    uint64_t               presentSequence_          = 0;
    uint64_t               submittedPresentSequence_ = 0;
    vkb::InRenderPass swapchainPass;
    vkb::DepthStencilImage depthImage;
    vk::Format depthFormat = vk::Format::eD32Sfloat;

    // One timestamp pair and prefix command buffer per reusable frame slot.
    void                                                submitGpuTimingPrefix();
    std::array<vk::CommandBuffer, kAsyncResourceCopies> gpuTimingPrefix_{};
    std::array<bool, kAsyncResourceCopies>              gpuTimingPrefixSubmitted_{};
    vk::QueryPool gpuQueryPool_{};
    float         timestampPeriod_ = 1.f;
    bool          gpuTimingReady_  = false;
    float         gpuFrameMs_      = 0.f;

    struct SolidBatch {
        BlendMode blend = BlendMode::Alpha;
        Batcher batch;
    };
    std::vector<SolidBatch> solidBatches;
    struct TexturedBatch {
        /** @brief Effect public API. */
        enum class Effect { Default, SceneColorDistortion, DisplayEncode };
        Texture *texture = nullptr;
        Texture *depth = nullptr;
        Shader *shader = nullptr;
        BlendMode blend = BlendMode::Alpha;
        Batcher batch;
        Effect effect = Effect::Default;
        Texture *motion = nullptr;
        Texture *extra = nullptr;
        Texture *specular = nullptr;
    };
    std::vector<TexturedBatch> texturedBatches;

    std::vector<LitBatch> litBatches;

    enum class OverlayKind : uint8_t { Solid, Textured, Lit, GpuParticles };
    struct OverlaySpan {
        OverlayKind kind = OverlayKind::Solid;
        uint32_t index = 0;
        uint32_t vertBegin = 0;
        uint32_t vertCount = 0;
    };
    std::vector<OverlaySpan> overlaySpans;
    std::vector<OverlaySpan> engine3DSpans;
    std::optional<TexturedBatch> pendingSceneResolve;
    Texture *pendingSceneResolveSource = nullptr;
    std::optional<TexturedBatch> pendingUiResolve;
    bool sceneColorComposited = false;

    struct GpuParticleDrawRequest {
        GpuParticleHandle handle = kInvalidGpuParticleHandle;
        GpuParticleDraw   draw;
    };
    std::unordered_map<GpuParticleHandle, GpuParticleResource*> gpuParticles_;
    std::vector<GpuParticleDrawRequest>                         gpuParticleDraws_;
    GpuParticleHandle                                           nextGpuParticleHandle_ = 1;
    vk::DescriptorSetLayout                                     gpuParticleComputeSetLayout_{};
    vk::DescriptorSetLayout                                     gpuParticleDrawSetLayout_{};
    vk::DescriptorSetLayout                                     gpuParticleSortSetLayout_{};
    vk::PipelineLayout                                          gpuParticleComputeLayout_{};
    vk::PipelineLayout                                          gpuParticleDrawLayout_{};
    vk::PipelineLayout                                          gpuParticleSortLayout_{};
    vk::Pipeline                                                gpuParticleComputePipeline_{};
    vk::Pipeline                                                gpuParticleSortPipeline_{};
    vk::Pipeline                                                gpuParticleAlphaPipeline_{};
    vk::Pipeline                                                gpuParticleAdditivePipeline_{};
    vk::Pipeline                                                gpuParticlePremultipliedPipeline_{};
    vk::Pipeline                                                gpuParticleMultiplyPipeline_{};
    vk::Pipeline                                                gpuParticleOpaquePipeline_{};

    // Persistent host-visible vertex buffers for 2D batching, reused across
    // frames. GenericBuffer now owns the Vulkan handles.
    struct Frame2DBuffers {
        std::vector<vkb::HostVertexBuffer> solidBufs;
        std::vector<vkb::HostVertexBuffer> texBufs;
        std::vector<vkb::HostVertexBuffer> uiTexBufs;
        std::vector<vkb::HostVertexBuffer> primitive3DBufs;
        std::size_t                        primitive3DDrawIndex = 0;
    };
    std::vector<Frame2DBuffers> frame2dBuffers;  // per swapchain frame slot
    Frame2DBuffers offscreenBuffers;             // synchronous offscreen path

    vk::DescriptorSetLayout lit2dSetLayout;
    vk::UniqueDescriptorSetLayout lit2dSetLayoutUnique;
    vk::PipelineLayout lit2dPipelineLayout;
    vk::Pipeline lit2dPipeline;
    vk::Pipeline                  lit2dAdditivePipeline;
    vk::Pipeline                  lit2dPremultipliedPipeline;
    vk::Pipeline                  lit2dMultiplyPipeline;
    vk::Pipeline                  lit2dOpaquePipeline;
    vk::Pipeline offscreenLitPipeline;
    vk::Pipeline                  offscreenLitAdditivePipeline;
    vk::Pipeline                  offscreenLitPremultipliedPipeline;
    vk::Pipeline                  offscreenLitMultiplyPipeline;
    vk::Pipeline                  offscreenLitOpaquePipeline;
    /** @brief Select lit2d pipeline for swapchain / offscreen / HDR canvas / HDR compose. */
    vk::Pipeline                    selectLit2DPipeline(BlendMode blend, bool offscreen, bool hdr = false) const;
    std::vector<vkb::GenericBuffer> lighting2dUboSlots;  // per swapchain frame slot
    vkb::GenericBuffer offscreenLighting2dUbo;           // synchronous offscreen path
    Lighting2DUBO lighting2dFrame{};
    struct LitSetKey {
        GpuTexture *albedo = nullptr;
        GpuTexture *normal = nullptr;
        /** @brief Operator ==. */
        bool operator==(const LitSetKey &o) const {
            return albedo == o.albedo && normal == o.normal;
        }
    };
    struct LitSetKeyHash {
        /** @brief Operator . */
        size_t operator()(const LitSetKey &k) const {
            return std::hash<void *>()(k.albedo) ^ (std::hash<void *>()(k.normal) << 1);
        }
    };
    struct PostSetKey {
        GpuTexture *color = nullptr;
        GpuTexture *depth = nullptr;
        GpuTexture *motion = nullptr;
        GpuTexture *extra = nullptr;
        GpuTexture *specular = nullptr;
        /** @brief Operator ==. */
        bool operator==(const PostSetKey &o) const {
            return color == o.color && depth == o.depth && motion == o.motion && extra == o.extra &&
                   specular == o.specular;
        }
    };
    struct PostSetKeyHash {
        /** @brief Operator . */
        size_t operator()(const PostSetKey &k) const {
            return std::hash<void *>()(k.color) ^ (std::hash<void *>()(k.depth) << 1) ^
                   (std::hash<void *>()(k.motion) << 2) ^
                   (std::hash<void *>()(k.extra) << 3) ^
                   (std::hash<void *>()(k.specular) << 4);
        }
    };
    std::vector<std::unordered_map<LitSetKey, vkb::BoundSet, LitSetKeyHash>> lit2dSets;
    std::unordered_map<LitSetKey, vkb::BoundSet, LitSetKeyHash> offscreenLit2dSets;
    std::unordered_map<PostSetKey, vkb::BoundSet, PostSetKeyHash> post2Sets;
    Texture *flatNormalTexture = nullptr;

    Color clearColor{0.1f, 0.1f, 0.12f, 1.0f};
    bool hasPendingClear = true;

    std::vector<std::unique_ptr<Texture>> ownedTextures;
    std::vector<std::unique_ptr<GpuTexture>> ownedGpuTextures;
    /** Path-normalized → Texture* for hot reload (stable pointers). */
    std::unordered_map<std::string, Texture *> texturesByPath;
    std::unordered_map<std::string, Texture *>          sharedTexturesByContent;
    std::vector<std::unique_ptr<Mesh>> ownedMeshes;
    std::vector<std::unique_ptr<GpuMesh>> ownedGpuMeshes;
    std::vector<std::unique_ptr<Shader>> ownedShaders;
    std::vector<std::unique_ptr<GpuShader>> ownedGpuShaders;
    std::vector<std::unique_ptr<eve::graphics::Canvas>> ownedCanvases;

    bool swapchainPassOpen = false;
    bool flushingSwapchain_ = false;
    Mesh3DUBO mesh3dFrameUbo{};

    // Instanced voxel face rectangles (packed uint32 instances).
    struct VoxelRectPC {
        glm::mat4 viewProj{1.f};
        glm::vec4 chunkOrigin{0.f};  // xyz = origin, w = faceDir
        glm::vec4 atlasInfo{16.f, 0.f, 0.f, 0.f};
        glm::vec4 tint{1.f};
    };
    vk::DescriptorSetLayout voxelRectSetLayout{};
    vk::UniqueDescriptorSetLayout voxelRectSetLayoutUnique;
    vk::PipelineLayout voxelRectPipelineLayout{};
    vk::Pipeline voxelRectPipeline{};
    vkb::GenericBuffer voxelUnitQuadVerts;
    vkb::GenericBuffer voxelUnitQuadIndices;
    bool voxelUnitQuadReady = false;
    std::unordered_map<GpuTexture *, vkb::BoundSet> voxelRectSets;
    // Grow-only instance buffer pool (reset index each begin3DFrame), per
    // swapchain frame slot for async safety.
    struct VoxelInstanceSlot {
        vkb::GenericBuffer buffer;
        size_t capacityBytes = 0;
        vkb::GenericBuffer aoBuffer;
        size_t aoCapacityBytes = 0;
    };
    struct VoxelInstanceFrame {
        std::vector<VoxelInstanceSlot> slots;
        size_t drawIndex = 0;
    };
    std::vector<VoxelInstanceFrame> voxelInstanceFrames;  // per swapchain frame slot

    Frame2DBuffers &currentFrame2DBuffers();
    Mesh3dFrameSlots &currentMesh3dFrameSlots();
    Mesh3dClusteredFrameSlots &currentMesh3dClusteredFrameSlots();
    vkb::GenericBuffer &currentLighting2dUbo();
    std::unordered_map<LitSetKey, vkb::BoundSet, LitSetKeyHash> &currentLit2dSets();
    ClusteredStorage &currentClusteredStorage();
    VoxelInstanceFrame &currentVoxelInstanceFrame();
    uint32_t frameSlotCount() const;
    size_t currentFrameSlot() const;
    vk::CommandBuffer &currentPresentCb();
    vkb::FrameSlot frameToken() const;
    void invalidateTextureBindings();
    // Inspection service owns private GPU resources; destroyed only after device retirement.
    struct InspectionService;
    std::shared_ptr<InspectionService> inspectionService_;
    void                               pollEntityInspection();
    void                               destroyEntityInspection();
    // Guide-capture service: offscreen silhouette/depth(/bone) AOVs from GuidePack cameras.
    struct GuideCaptureService;
    std::shared_ptr<GuideCaptureService> guideCaptureService_;
    void                                 pollGuideCapture();
    void                                 destroyGuideCapture();
};

}  // namespace eve::graphics::vulkan
