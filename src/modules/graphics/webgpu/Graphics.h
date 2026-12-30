#pragma once

#include "common/Export.h"
#include "graphics/Batcher.h"
#include "graphics/ClusteredLight.h"
#include "graphics/GpuDrivenTypes.h"
#include "graphics/Graphics.h"
#include "graphics/GraphicsRgb.h"
#include "graphics/GraphicsVisibility.h"
#include "graphics/Light.h"
#include "graphics/Mesh.h"
#include "graphics/PbrSurface.h"
#include "graphics/PrimitiveTypes.h"
#include "graphics/ReflectionProbeUpload.h"
#include "graphics/Shader.h"
#include "graphics/Shadow.h"
#include "graphics/ShadowScheme.h"
#include "graphics/Texture.h"

#if defined(__EMSCRIPTEN__) && __has_include(<webgpu/webgpu_cpp.h>)
#include <webgpu/webgpu_cpp.h>
#else
#include <dawn/webgpu_cpp.h>
#endif

#include "graphics/webgpu/Capabilities.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <map>
#include <memory>
#include <tuple>
#include <unordered_map>
#include <vector>

#include <glm/ext/vector_uint4_sized.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace eve::graphics::webgpu {

class OffscreenCanvas;
struct DeviceDone;
struct PbrVariantSources;

/**
 * @brief Frame UBO for the mesh3d pipeline. Mirrors the std140 layout of the WGSL
 * `Frame` block and the legacy Vulkan Mesh3DUBO (so custom shader prefixes stay
 * compatible). See wgsl_shaders.h.
 */
struct Mesh3DUBO {
    glm::mat4 mvp{1.f};
    glm::mat4 model{1.f};
    glm::vec4 lightDir{0.4f, 1.f, 0.3f, 0.f};   // xyz = primary dir; w = lightCount
    glm::vec4 lightColor{1.f, 1.f, 1.f, 0.f};    // rgb = primary color; w = envIntensity
    glm::vec4 tint{1.f, 1.f, 1.f, 1.f};
    glm::vec4 cameraPos{0.f, 0.f, 3.f, 0.45f};   // xyz = eye; w = roughness
    glm::vec4 ambient{0.12f, 0.12f, 0.14f, 0.f}; // rgb = ambient; w = metallic
    Light3DGpu lights[Lighting3DPack::kMaxLights]{};
    glm::vec4 texBomb{4.f, 0.f, 1.f, 0.f};       // x=cellScale, y=strength, z=rotAmount
    glm::vec4 parallax{0.f, 8.f, 32.f, 0.f};     // x=scale, y=minLayers, z=maxLayers
    glm::vec4 surface{0.f, 0.5f, 0.f, 0.f};       // mode, alphaCutoff, ssao, reserved
    glm::mat4 view{1.f};
    glm::vec4 clipInfo{0.1f, 100.f, 0.f, 0.f};   // x=near, y=far
    glm::vec4 cloud{0.f, 1.5f, 0.f, 0.f};        // x=strength(0=off), y=worldCell, z=time
    glm::vec4 cloudWind{4.f, 0.f, 0.55f, 0.5f};  // xy=wind vel, z=coverage, w=detail
    glm::vec4 virtualTexture{0.f}; // enabled, pageCountX, pageCountY, border/extent
    glm::vec4 virtualAtlas{0.f};   // slotsX, slotsY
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
static_assert(sizeof(Mesh3DUBO) == 2496, "Mesh3DUBO layout must match the WGSL Frame block");

/** @brief MeshVertex public API. */
struct MeshVertex {
    glm::vec3 pos;
    glm::vec3 normal;
    glm::vec2 uv;
    glm::u16vec4 joints{0};
    glm::vec4 weights{0.f};
    glm::vec4 color{1.f};
};
static_assert(sizeof(MeshVertex) == 72);

/** @brief SkinPassUBO public API. */
struct SkinPassUBO {
    glm::mat4 mvp{1.f};
    glm::mat4 model{1.f};
    glm::vec4 clip{0.f};
    glm::vec4 skinInfo{0.f};
};
static_assert(sizeof(SkinPassUBO) == 160);

/**
 * @brief Clustered-forward mesh UBO (matches the Vulkan Mesh3DClusteredUBO and
 * the WGSL clustered Frame block).
 */
struct Mesh3DClusteredUBO {
    glm::mat4 mvp{1.f};
    glm::mat4 model{1.f};
    glm::mat4 view{1.f};
    glm::vec4 lightDir{0.4f, 1.f, 0.3f, 0.f};   // xyz = primary dir; w = 1 if valid
    glm::vec4 lightColor{1.f, 1.f, 1.f, 0.f};    // rgb = primary; w = envIntensity
    glm::vec4 tint{1.f, 1.f, 1.f, 1.f};
    glm::vec4 cameraPos{0.f, 0.f, 3.f, 0.45f};   // xyz = eye; w = roughness
    glm::vec4 ambient{0.12f, 0.12f, 0.14f, 0.f}; // rgb = ambient; w = metallic
    glm::vec4 gridInfo{16.f, 9.f, 24.f, 0.f};    // tilesX, tilesY, slices, pointCount
    glm::vec4 clipInfo{0.1f, 100.f, 1.f, 1.f};   // near, far, screenW, screenH
    glm::vec4 texBomb{4.f, 0.f, 1.f, 0.f};       // x=cellScale, y=strength, z=rotAmount, w=AO
    glm::vec4 parallax{0.f, 8.f, 32.f, 0.f};     // x=scale, y=minLayers, z=maxLayers
    glm::vec4 surface{0.f, 0.5f, 0.f, 0.f};       // mode, alphaCutoff, ssao, reserved
    glm::vec4 virtualTexture{0.f};
    glm::vec4 virtualAtlas{0.f};
    glm::vec4 envProbeCenter{0.f};
    glm::vec4 envProbeExtent{0.f};
    glm::vec4 reflectionProbeCenter[ReflectionProbeUpload::kMaxProbes]{};
    glm::vec4 reflectionProbeExtent[ReflectionProbeUpload::kMaxProbes]{};
};
static_assert(sizeof(Mesh3DClusteredUBO) == 480, "Mesh3DClusteredUBO layout must match the WGSL clustered Frame block");

/**
 * @brief Texture resources backed by a wgpu texture + view + sampler + bind groups.
 */
struct GpuTexture {
    wgpu::Texture texture;
    wgpu::TextureView view;
    wgpu::Sampler sampler;
    // Bind group for the unified 2D layout (color at 0, depth at 1).
    wgpu::BindGroup tex2DGroup;
    // Bind group for the mesh3d layout (albedo at 1, normal at 2, env at 3,
    // height at 6). Rebuilt when the mesh3d pipeline re-creates its layout.
    wgpu::BindGroup meshGroup;
    bool isCube = false;
    bool isArray = false;
    bool isVolume = false;
    bool isHDR = false;
    int width = 0;
    int height = 0;
    uint32_t mipLevels = 1;
    TextureSampler samplerState{};
};

/**
 * @brief Vertex/index buffers for one mesh.
 */
struct GpuMesh {
    wgpu::Buffer vertexBuffer;
    wgpu::Buffer indexBuffer;
    uint64_t vertexCapacity = 0;
    uint64_t indexCapacity = 0;
    uint32_t indexCount = 0;
    uint32_t vertexCount = 0;
    uint32_t vertexStride = 0;
    wgpu::IndexFormat indexFormat = wgpu::IndexFormat::Uint32;
    std::vector<MeshVertex> cpuVertices;
    std::vector<uint16_t>   updateIndices16;
};

/**
 * @brief A compiled shader: one WebGPU pipeline + layout. Also holds the WGSL
 * sources so custom shaders can be re-pipelined for offscreen targets.
 */
struct GpuShader {
    wgpu::RenderPipeline swapchainPipeline;   // 2D/offscreen color format
    wgpu::RenderPipeline offscreenPipeline;   // RGBA8Unorm canvas format
    wgpu::RenderPipeline swapchainOpaquePipeline;
    wgpu::RenderPipeline offscreenOpaquePipeline;
    wgpu::RenderPipeline hdrOffscreenPipeline;
    wgpu::RenderPipeline hdrOffscreenOpaquePipeline;
    wgpu::RenderPipeline mesh3dPipeline;      // scene color format
    wgpu::RenderPipeline mesh3dXrayPipeline;  // depth test/write off + alpha blend
    wgpu::RenderPipeline shadowPipeline;      // depth-only
    wgpu::RenderPipeline gbufferPipeline;     // MRT gbuffer
    wgpu::PipelineLayout pipelineLayout;
    wgpu::BindGroupLayout setLayout;
    bool isMesh3D = false;
    bool isHair3D = false;
    bool isShadow = false;
    bool isGbuffer = false;
    std::string wgslVert;
    std::string wgslFrag;
};

/** @brief EVENGINE_API_BACKENDS public API. */
class EVENGINE_API_BACKENDS Graphics final : public eve::graphics::Graphics {
public:
    // Keep the base draw(Drawable*, mat4) overload visible alongside the
    // canvas composite overloads below.
    using eve::graphics::Graphics::draw;

    /** @brief Graphics. */
    Graphics();
    /** @brief Graphics. */
    ~Graphics() override;

    /** @brief Returns the backend name. */
    std::string getBackendName() const override { return "webgpu"; }
    /** @brief Supports g buffer post. */
    bool supportsGBufferPost() const override { return caps.supportsFiveTargetGBuffer(); }
    /** @brief Supports deferred lighting. */
    bool supportsDeferredLighting() const override { return caps.supportsFiveTargetGBuffer(); }
    /** @brief Draws deferred lighting. */
    void                    drawDeferredLighting() override;
    /** @brief Supports gpu driven 3 d. */
    bool supportsGpuDriven3D() const override { return caps.supportsFiveTargetGBuffer(); }
    /** @brief Gpu driven enabled. */
    bool gpuDrivenEnabled() const override { return gpuDrivenEnabled_; }
    /** @brief Gpu driven set enabled. */
    void gpuDrivenSetEnabled(bool enabled) override { gpuDrivenEnabled_ = enabled; }
    /** @brief Gpu driven mesh record. */
    uint32_t gpuDrivenMeshRecord(Mesh *mesh) override;
    /** @brief Gpu driven material record. */
    uint32_t gpuDrivenMaterialRecord(Material *material) override;
    /** @brief Gpu driven material usable. */
    bool gpuDrivenMaterialUsable(Material *material) override;
    /** @brief Gpu driven submit opaque. */
    bool gpuDrivenSubmitOpaque(const GpuInstance *instances, uint32_t instanceCount) override;
    /** @brief Gpu driven submit resident. */
    GpuResidentSubmitStatus gpuDrivenSubmitResident(const GpuResidentInstanceBatch &batch) override;
    /** @brief Gpu driven cull enabled. */
    /** @brief Number of material-bound indirect commands recorded in this frame (render thread). */
    uint32_t                   debugBoundForwardDrawCount() const { return boundForwardDrawCount_; }
    bool                       supportsGpuDrivenBoundForward() const override { return true; }
    [[nodiscard]] Result<void> drawGpuDrivenBoundForward(uint32_t ordinal, Mesh &mesh, const glm::mat4 &model,
                                                         Texture *texture, const Color &tint, Shader *shader) override;
    bool gpuDrivenCullEnabled() const override { return gpuDrivenEnabled_; }
    /** @brief Gpu driven cull begin. */
    bool gpuDrivenCullBegin(const GpuInstance *instances, uint32_t instanceCount) override;
    /** @brief Gpu driven cull emit. */
    void     gpuDrivenCullEmit(const glm::mat4& viewProj, const glm::vec3& eye, float fovYDeg, float nearZ,
                               float farZ) override;
    /** @brief Gpu driven draw opaque. */
    void gpuDrivenDrawOpaque() override;
    /** @brief Gpu driven resolve wanted. */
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
    /** @compatibility Implements the Graphics legacy boolean submission facade. */
    /** @brief Gpu driven vg set instance. */
    bool     gpuDrivenVgSetInstance(uint32_t vgAssetId, const glm::mat4& model, uint32_t materialId) override;
    /** @brief Gpu driven vg compute section. */
    void     gpuDrivenVgComputeSection(const glm::mat4& viewProj, const glm::vec3& eye, float fovYDeg, float nearZ,
                                       float farZ) override;
    /** @brief Return the last CPU compatibility-cull result for backend parity tests. */
    uint32_t debugGpuDrivenVisibleCount() const { return gpuDrivenVisibleCount_; }
    /** @brief Return instances dispatched by the last WebGPU compute cull. */
    uint32_t debugGpuDrivenDispatchCount() const { return gpuDrivenDispatchCount_; }
    /** @brief Return indexed-indirect commands recorded by the last scene pass. */
    uint32_t debugGpuDrivenIndirectDrawCount() const { return gpuDrivenLastIndirectDrawCount_; }
    /** @brief Return indirect visibility draws recorded this frame on the render thread. */
    uint32_t debugGpuDrivenVisibilityDrawCount() const { return visibilityDrawCount_; }
    /** @brief Read back the last GPU-written indirect instance total (native tests). */
    uint32_t debugGpuDrivenGpuVisibleCount();
    /** @brief Return the active hierarchical-depth mip count for conformance tests. */
    uint32_t debugGpuDrivenHzbMipCount() const { return static_cast<uint32_t>(gpuDrivenHzbOffsets_.size()); }
    /** @brief Return VG clusters dispatched by the last WebGPU compute section. */
    uint32_t debugGpuDrivenVgDispatchCount() const { return gpuDrivenVgVisibleDiagnostic_; }
    /** @brief Return per-cluster indirect commands recorded by the VG visibility pass. */
    uint32_t debugGpuDrivenVgIndirectDrawCount() const { return gpuDrivenVgLastIndirectDrawCount_; }
    /** @brief Read back the last VG indirect instance total (native tests). */
    uint32_t debugGpuDrivenVgGpuVisibleCount();
    /** @brief Gpu driven release material record. */
    [[nodiscard]] Result<void> gpuDrivenReleaseMaterialRecord(Material *material) override;
    /** @brief Compile the generated full PBR WGSL stages under a validation scope. */
    [[nodiscard]] Result<void> debugValidatePbrVariantBaseSources();
    /** @brief Compile caller-provided PBR WGSL stages under a validation scope. */
    [[nodiscard]] Result<void> debugValidatePbrVariantSources(const PbrVariantSources &sources);
    /** @brief Compile and link a specialized PBR pair through a real Dawn render pipeline. */
    [[nodiscard]] Result<void> debugValidatePbrVariantPipeline(const PbrVariantSources &sources);

    void initHeadless(int width, int height) override;

    /** @brief Finish headless initialization with a consumed device stage.
     * @param width Logical and pixel width.
     * @param height Logical and pixel height.
     * @param dev Device stage, whose instance, adapter, device and queue become owned here.
     * @lifetime Graphics retains the moved device resources until destruction.
     * @cost Creates the default graphics resources once per renderer initialization.
     * @thread Graphics initialization thread; no caller callback is invoked.
     * @throws Exception for invalid dimensions, incomplete device stage, or repeated initialization.
     */
    void initHeadlessFromDevice(int width, int height, DeviceDone&& dev);
    /** @brief Initializes with window. */
    void initWithWindow(void *nativeWindow) override;
    /** @brief Present. */
    void present() override;
    /** @brief Begin a new capture interval with the next presented surface. */
    void setScreenReadbackEnabled(bool enabled) override {
        if (enabled != screenReadbackEnabled) presentedReadback = nullptr;
        eve::graphics::Graphics::setScreenReadbackEnabled(enabled);
    }
    /** @brief Pushes validation scope. */
    void pushValidationScope() override;
    /** @brief Pops validation scope. */
    void popValidationScope() override;
    /** @brief Sets the msaa samples. */
    void setMsaaSamples(int samples) override;
    /** @brief Request surface recreate. */
    void requestSurfaceRecreate() override { surfaceNeedsRecreate = true; }
    /** @brief Sets the v sync. */
    void setVSync(bool enabled) override;
    /** @brief Returns the msaa samples. */
    int getMsaaSamples() const override { return msaaSamples; }
    /** @brief Sets the viewport size. */
    void setViewportSize(int width, int height, int pixelwidth, int pixelheight) override;
    /** @brief Draws solid rect. */
    void drawSolidRect(float x, float y, float w, float h, const Color &color,
                       BlendMode blend = BlendMode::Alpha) override;
    /** @brief Draws primitive canvas. */
    void drawPrimitiveCanvas(const PrimitiveCanvas2D &canvas) override;
    /** @brief Draws solid rect rotated. */
    void drawSolidRectRotated(float cx, float cy, float w, float h, float degrees,
                              const Color &color,
                              BlendMode blend = BlendMode::Alpha) override;

    /** @brief Creates a texture. @ownership Caller deletes unless documented otherwise. */
    Texture *newTexture(int width, int height, const uint8_t *rgba, bool repeatU = false,
                        bool repeatV = false) override;
    /** @brief Creates a texture. @ownership Caller deletes unless documented otherwise. */
    Texture *newTexture(int width, int height, const uint8_t *rgba,
                        const TextureCreateInfo &info) override;
    /** @copydoc IResourceFactory::newTextureMipChain */
    /** @brief Creates a texture mip chain. @ownership Caller deletes unless documented otherwise. */
    [[nodiscard]] Result<Texture *> newTextureMipChain(uint32_t width, uint32_t height,
                                                       uint32_t levels,
                                                       std::span<const uint8_t> rgba) override;
#if !defined(__EMSCRIPTEN__)
    /** @copydoc IResourceFactory::updateTextureArrayRgba16f */
    [[nodiscard]] Result<void> updateTextureArrayRgba16f(Texture &texture, uint32_t x, uint32_t y, uint32_t width,
                                                         uint32_t height, std::span<const uint16_t> rgbaHalf) override;
#endif
    /** @copydoc IResourceFactory::newTextureArrayRgba16f */
    /** @brief Creates a texture array rgba 16 f. @ownership Caller deletes unless documented otherwise. */
    [[nodiscard]] Result<Texture *> newTextureArrayRgba16f(
        uint32_t width, uint32_t height, uint32_t layers,
        std::span<const uint16_t> rgbaHalf) override;
    /** @copydoc IResourceFactory::newTexture3DRgba8 */
    /** @brief Creates a texture 3 d rgba 8. @ownership Caller deletes unless documented otherwise. */
    [[nodiscard]] Result<Texture *> newTexture3DRgba8(uint32_t width, uint32_t height,
                                                      uint32_t depth,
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
    /** @brief Updates texture region. */
    eve::Result<void> updateTextureRegion(Texture *texture, int x, int y, int width,
                                          int height, std::span<const std::uint8_t> rgba,
                                          std::size_t bytesPerRow = 0) override;
    /** @brief Updates texture regions. */
    eve::Result<void> updateTextureRegions(
        Texture *texture, std::span<const TextureRegionUpload> regions) override;

    /** @brief Draws textured rect. */
    void drawTexturedRect(Texture *texture, float x, float y, float w, float h,
                          const Color &color) override;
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
    /** @brief Creates a shader from wgsl. @ownership Caller deletes unless documented otherwise. */
    Shader *newShaderFromWgsl(const std::string &vertWgsl,
                              const std::string &fragWgsl) override;
    /** @brief Replace shader from spv. */
    [[nodiscard]] Result<void> replaceShaderFromSpv(
        Shader &shader, const std::vector<uint32_t> &vertSpv,
        const std::vector<uint32_t> &fragSpv) override;
    /** @brief Replace shader from wgsl. */
    [[nodiscard]] Result<void> replaceShaderFromWgsl(
        Shader &shader, const std::string &vertWgsl,
        const std::string &fragWgsl) override;
    /** @brief Replace shader from glsl. */
    [[nodiscard]] Result<void> replaceShaderFromGlsl(
        Shader &shader, const std::string &vertGlsl,
        const std::string &fragGlsl) override;
    /** @brief Creates a shader. @ownership Caller deletes unless documented otherwise. */
    Shader *newShader(const std::string &vertGlsl, const std::string &fragGlsl) override;
    /** @brief Creates a mesh shader from spv. @ownership Caller deletes unless documented otherwise. */
    Shader *newMeshShaderFromSpv(const std::vector<uint32_t> &vertSpv,
                                 const std::vector<uint32_t> &fragSpv) override;
    /** @brief Creates a mesh shader from wgsl. @ownership Caller deletes unless documented otherwise. */
    Shader *newMeshShaderFromWgsl(const std::string &vertWgsl,
                                   const std::string &fragWgsl) override;
    /** @brief Configure mesh shader surface. */
    eve::Result<void> configureMeshShaderSurface(Shader& shader, BlendMode blend,
                                                  bool depthWrite, bool doubleSided) override;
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
    /** @brief Return layout facts from the owned WebGPU mesh upload. */
    [[nodiscard]] eve::Result<eve::graphics::MeshBackendDescriptor> describeMesh(Mesh* mesh) const override;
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

    /** @brief Begins 3 d frame. */
    void begin3DFrame() override;
    /** @brief Begins 3 d frame to canvas. */
    void begin3DFrameToCanvas(Canvas *canvas) override;
    /** @brief Ends 3 d frame to canvas. */
    void end3DFrameToCanvas() override;
    void               abort3DFrameToCanvas() noexcept override;
    OffscreenWorkStats getOffscreenWorkStats() const override {
        auto stats      = offscreenWorkStats_;
        stats.completed = offscreenCompletion_->completed.load();
        stats.failed    = offscreenCompletion_->failed.load();
        return stats;
    }
    /** @brief Draws primitive scene. */
    void  drawPrimitiveScene(const PrimitiveSceneCanvas3D &canvas) override;
    /** @brief Returns the last offscreen 3 d gpu duration ms. */
    float getLastOffscreen3DGpuDurationMs() const override {
        return completedOffscreenTimestampMs.exchange(0.f);
    }
    /** @brief Sets the mesh 3 d view proj. */
    void setMesh3DViewProj(const glm::mat4 &viewProj) override;
    /** @brief Sets the mesh 3 d view. */
    void setMesh3DView(const glm::mat4 &view) override;
    /** @brief Sets the mesh 3 d clip. */
    void setMesh3DClip(float nearZ, float farZ) override;
    /** @brief Returns the scene color texture. */
    Texture *getSceneColorTexture() override;
    /**
     * @brief Return the active sampleable scene linear-depth texture when available.
     * @ownership Borrowed from the active render targets; the caller must not delete it.
     * @lifetime Valid until render-target recreation or Graphics destruction.
     */
    Texture *getSceneLinearDepthTexture() override;
    /** @brief Draws mesh. */
    void drawMesh(Mesh *mesh, const glm::mat4 &model, Texture *texture, const Color &tint) override;
    /** @brief Draws mesh shader. */
    void drawMeshShader(Mesh *mesh, const glm::mat4 &model, Texture *texture, const Color &tint,
                        Shader *shader) override;
    /** @brief Draws voxel face instances. */
    void drawVoxelFaceInstances(const uint32_t *packed, int count, float originX, float originY,
                                float originZ, const std::string &faceDir, Texture *atlas,
                                int tilesPerRow = 16, const uint32_t *ao = nullptr) override;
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
    void     setMesh3DSceneDepth(Texture *depth) override;
    /** @brief Sets the mesh 3 d scene color. */
    void     setMesh3DSceneColor(Texture *color) override;
    /** @brief Capture mesh 3 d scene color. */
    [[nodiscard]] Mesh3DSceneColorCaptureStatus captureMesh3DSceneColor() override;
    /** @brief Sets the mesh 3 d material. */
    void     setMesh3DMaterial(float metallic, float roughness) override;
    /** @brief Sets the mesh 3 d pbr surface. */
    [[nodiscard]] Result<void> setMesh3DPbrSurface(const PbrSurface *surface) override;
    /** @brief Sets the mesh 3 d surface. */
    void     setMesh3DSurface(SurfaceMode mode, BlendMode blend, bool depthWrite,
                              bool doubleSided, float alphaCutoff,
                              const std::string &alphaTechnique = "cutoff") override;
    /** @brief Sets the mesh 3 d tex cell bomb. */
    void     setMesh3DTexCellBomb(float cellScale, float strength, float rotAmount = 1.f) override;
    /** @brief Sets the mesh 3 d parallax. */
    void     setMesh3DParallax(float scale, float minLayers = 8.f, float maxLayers = 32.f) override;
    /** @brief Sets the mesh 3 d lod dither. */
    void     setMesh3DLodDither(float weight, bool reverse, bool enabled) override;
    /** @brief Sets the mesh 3 d lighting. */
    void     setMesh3DLighting(const Lighting3DPack &pack) override;
    /** @brief Sets the cloud shadows. */
    void setCloudShadows(float strength, float worldCell, float time, float windSpeed, float windAngle, float coverage,
                         float detail) override;
    /** @brief Sets the mesh 3 d clustered lighting. */
    void setMesh3DClusteredLighting(const ClusteredLightingUpload &upload) override;
    /** @brief Sets the mesh 3 d clustered active. */
    void setMesh3DClusteredActive(bool active) override;
    /** @brief Sets the mesh 3 dssao. */
    void setMesh3DSSAO(float intensity) override;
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
    void      setSceneTransitionFx(float vignette, float vignetteSmoothness, float lensDistortion,
                                   float lensScale) override {
        sceneTransitionVignette           = std::clamp(vignette, 0.0F, 1.0F);
        sceneTransitionVignetteSmoothness = std::clamp(vignetteSmoothness, 0.01F, 1.0F);
        sceneTransitionLensDistortion     = std::clamp(lensDistortion, 0.0F, 1.0F);
        sceneTransitionLensScale          = std::clamp(lensScale, 0.01F, 5.0F);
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
    /** @brief Reads g buffer to image data. */
    image::ImageData *readGBufferToImageData(const std::string &attachment) override;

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
    /** @brief Reads decal layer to image data. */
    image::ImageData *readDecalLayerToImageData(const std::string &attachment) override;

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
    /** @brief Begins frame readback. */
    bool beginFrameReadback(const std::string &path) override;
    /** @brief Frame readback status. */
    int frameReadbackStatus() const override;
    /** @brief Advances a pending frame readback; called every present(). */
    void pumpReadback();
    /** @brief Draws . */
    void draw(eve::graphics::Graphics* gfx, const glm::mat4& matrix) const override;
    /** @brief Draws . */
    void draw(Canvas* C, const glm::mat4& matrix) const override;
    /** @brief Clears . */
    void  clear(std::optional<Color> color, std::optional<int> stencil, std::optional<double> depth) override;
    /** @brief Returns the pixel. */
    Color getPixel(int x, int y) override;

    /** @brief Flush accumulated 2D batches into an offscreen canvas target. */
    void flush2DToCanvas(OffscreenCanvas *canvas);
    /** @brief Blocking CPU readback of an offscreen canvas or scene color target. */
    Color getPixelImpl(OffscreenCanvas *canvas, int x, int y);
    /** @brief Creates a image data impl. @ownership Caller deletes unless documented otherwise. */
    image::ImageData *newImageDataImpl(OffscreenCanvas *canvas);
    /** @brief Blocking linear RGBA16F readback of an HDR offscreen canvas.
     * @ownership The caller owns the returned image data. */
    image::ImageData *newHDRImageDataImpl(OffscreenCanvas *canvas);

    /** @brief Returns the instance. */
    wgpu::Instance &getInstance() { return instance; }
    /** @brief Returns the device. */
    wgpu::Device &getDevice() { return device; }
    /** @brief Returns the queue. */
    wgpu::Queue &getQueue() { return queue; }
    /** @brief Returns the surface. */
    wgpu::Surface &getSurface() { return surface; }
    /** @brief Returns the surface format. */
    WGPUTextureFormat getSurfaceFormat() const { return surfaceFormat; }
    /** @brief Returns the sdl window. */
    void *getSdlWindow() const { return sdlWindow; }
    /** @brief True when ready. */
    bool isReady() const { return initialized; }

    // The present overlay is rendered inside the swapchain render pass. The
    // void* payload is a WGPURenderPassEncoder* on the WebGPU backend.
    using PresentOverlayFn = eve::graphics::Graphics::PresentOverlayFn;

    friend class OffscreenCanvas;

    /** @brief SolidBatch public API. */
    struct SolidBatch {
        BlendMode blend = BlendMode::Alpha;
        Batcher batch;
    };
    struct TexturedBatch {
        Texture *texture = nullptr;
        Texture *depth = nullptr;
        Shader *shader = nullptr;
        BlendMode blend = BlendMode::Alpha;
        Batcher batch;
        Texture *motion = nullptr;
        Texture *extra = nullptr;
        Texture *specular = nullptr;
        bool      sceneResolve = false;
    };
    struct LitBatch {
        Texture *albedo = nullptr;
        Texture *normal = nullptr;
        BlendMode blend  = BlendMode::Alpha;
        Batcher batch;
    };

private:
    struct Mesh3dDraw {
        uint32_t                  compactedBase  = kInvalidGpuDrivenSlot;
        uint32_t                  indirectBucket = kInvalidGpuDrivenSlot;
        Mesh *mesh = nullptr;
        Texture *texture = nullptr;
        Texture *normalTexture = nullptr;
        Texture *heightTexture = nullptr;
        glm::vec4 virtualTexture{0.f};
        glm::vec4 virtualAtlas{0.f};
        glm::mat4 model{1.f};
        Color tint{1.f};
        Shader *shader = nullptr;
        SurfaceMode surfaceMode = SurfaceMode::Opaque;
        BlendMode surfaceBlend = BlendMode::Alpha;
        bool depthWrite = false;
        bool doubleSided = false;
        bool shadowReceive = true;
        float metallic = 0.f;
        float roughness = 1.f;
        glm::mat4 viewProj{1.f};
        glm::mat4 view{1.f};
        glm::vec3 cameraPos{};
        Lighting3DPack lighting{};
        ShadowUpload shadows{};
        Texture *environment = nullptr;
        float environmentIntensity = 0.f;
        int skinInfluenceLimit = 4;
        float alphaCutoff = 0.5f;
        std::string alphaTechnique = "cutoff";
        glm::vec4 lodFade{1.f, 0.f, 0.f, 0.f};
        std::optional<PbrSurface> pbrSurface;
        std::optional<glm::vec4>  gbufferClip;
        float                     gbufferDecalReceiver = 0.f;
        glm::mat4                 gbufferMvp{1.f};
        wgpu::Buffer skinBuffer;
        uint32_t frameUboOffset = 0;
        uint32_t pushUboOffset = 0;
        uint32_t shadowUboOffset = 0;
        uint32_t clusteredUboOffset = 0;
    };
    struct ShadowDraw {
        Mesh *mesh = nullptr;
        Texture *albedo = nullptr;
        glm::mat4 mvp{1.f};
        bool alphaTest = false;
        bool doubleSided = true;
        glm::vec4 lodFade{1.f, 0.f, 0.f, 0.f};
        int skinInfluenceLimit = 4;
    };
    struct GbufferDraw {
        TemporalSurfaceGpu        temporal{};
        float decalReceiver = 0.f;
        std::optional<Mesh3dDraw> pbrDraw;
        Mesh *mesh = nullptr;
        Texture *albedo = nullptr;
        glm::mat4 mvp{1.f};
        glm::mat4 model{1.f};
        float nearZ = 0.1f;
        float farZ = 100.f;
        glm::vec4                 tint{1.f};
        float roughness = 0.45f;
        float metallic = 0.f;
        bool alphaTest = false;
        int skinInfluenceLimit = 4;
        uint32_t pushUboOffset = 0;
    };
    struct VoxelDraw {
        uint32_t instanceBufferOffset = 0;
        uint32_t aoBufferOffset = 0;
        uint32_t count = 0;
        GpuTexture *atlas = nullptr;
        glm::mat4 viewProj{1.f};
        glm::vec4 chunkOrigin{0.f};
        glm::vec4 atlasInfo{16.f, 0.f, 0.f, 0.f};
        glm::vec4 tint{1.f};
        uint32_t pushUboOffset = 0;
    };
    struct DecalDraw {
        Mesh* patch = nullptr;
        Mesh* poseSource = nullptr;
        glm::mat4 model{1.f};
        Texture *albedo = nullptr;
        Texture *normal = nullptr;
        Texture *params = nullptr;
        glm::vec4 uvRect{0.f, 0.f, 1.f, 1.f};
        glm::vec4 fadeParams{1.f, 0.f, 0.f, 0.f};
        glm::vec4 extraParams{0.f};
        glm::vec4 surfaceParams{0.f, 8.f, 24.f, 0.06f};
    };

    void configureSurface(int width, int height);
    void createDefaultTextures();
    void createPipelineResources();
    void create2DPipelines();
    void createMesh3DPipelines();
    wgpu::RenderPipeline get2DColorPipeline(BlendMode blend, WGPUTextureFormat format);
    wgpu::RenderPipeline get2DTexturedPipeline(BlendMode blend, bool offscreen);
    wgpu::RenderPipeline get2DLitPipeline(BlendMode blend, WGPUTextureFormat format);
    wgpu::RenderPipeline getMesh3DPipeline(BlendMode blend, bool depthWrite, bool doubleSided, bool canvasTarget,
                                           WGPUTextureFormat format);
    void createMesh3DClusteredPipeline();
    void createShadowPipelines();
    void createGbufferPipelines();
    void createDecalPipeline();
    void createVoxelPipelines();
    void ensureGpuDrivenResources(uint32_t instanceCount, uint32_t bucketCount);
    void recordGpuDrivenCompute(wgpu::CommandEncoder encoder);
    void flushGpuDrivenDraws(wgpu::RenderPassEncoder pass, bool canvasTarget,
                             bool hdrCanvas = false);
    void ensureGpuDrivenVisibilityResources();
    void recordGpuDrivenVisibility(wgpu::CommandEncoder encoder);
    void flushGpuDrivenResolve(wgpu::RenderPassEncoder pass);
    void ensureGpuDrivenVgResources();
    void recordGpuDrivenVgCompute(wgpu::CommandEncoder encoder);
    void recordGpuDrivenVgVisibility(wgpu::CommandEncoder encoder);
    void flushGpuDrivenVgResolve(wgpu::RenderPassEncoder pass);
    void createSceneColorResources(int width, int height);
    void destroySceneColorResources();
    void createShadowResources();
    void destroyShadowResources();
    void createGbufferResources(int width, int height);
    void destroyGbufferResources();
    void createDecalResources(int width, int height);
    void destroyDecalResources();

    wgpu::RenderPipeline  createPipelineForShader(GpuShader* gs, wgpu::TextureFormat format, bool depth, bool mesh3d,
                                                  bool hair, bool shadow, bool gbuffer, wgpu::PipelineLayout layout);
    wgpu::BindGroupLayout make2DBindGroupLayout();
    wgpu::BindGroupLayout makeMesh3DBindGroupLayout();
    wgpu::BindGroupLayout makeMesh3DClusteredBindGroupLayout();
    wgpu::BindGroupLayout makeShadowBindGroupLayout();
    wgpu::BindGroupLayout makeGbufferBindGroupLayout();
    wgpu::BindGroupLayout makeDecalBindGroupLayout();
    wgpu::BindGroupLayout makeVoxelBindGroupLayout();
    wgpu::PipelineLayout make2DPipelineLayout();
    wgpu::PipelineLayout makeMesh3DPipelineLayout();
    wgpu::PipelineLayout makeMesh3DClusteredPipelineLayout();
    wgpu::PipelineLayout makeShadowPipelineLayout();
    wgpu::PipelineLayout makeGbufferPipelineLayout();
    wgpu::PipelineLayout makeDecalPipelineLayout();
    wgpu::PipelineLayout makeVoxelPipelineLayout();

    GpuTexture *gpuForTexture(Texture *t) const;
    GpuTexture *gpuForTextureOrWhite(Texture *t) const;
    wgpu::BindGroup makeTex2DBindGroup(GpuTexture *color, GpuTexture *depth,
                                       GpuTexture *motion = nullptr, GpuTexture *extra = nullptr,
                                       GpuTexture *specular = nullptr);
    wgpu::BindGroup makeMeshBindGroup(GpuTexture* albedo, GpuTexture* normal, GpuTexture* env, GpuTexture* height,
                                      GpuTexture* depth, GpuTexture* sceneColor, uint32_t frameUboOffset,
                                      uint32_t shadowUboOffset, uint32_t pushUboOffset, const wgpu::Buffer& skinBuffer);
    wgpu::BindGroup makeMesh3DClusteredBindGroup(GpuTexture *albedo, GpuTexture *normal,
                                                 GpuTexture *env, GpuTexture *height,
                                                 GpuTexture *depth, wgpu::TextureView aoView,
                                                 uint32_t frameUboOffset, uint32_t shadowUboOffset);
    void uploadClusteredLighting(const ClusteredLightingUpload &upload);
    void ensureMeshBindGroupsForDraw(Mesh3dDraw &d);
    void            applyPendingResourceChanges() override;
    [[nodiscard]] ResultRef<Texture> requestFileTexture(const std::string &filename) override;
    bool                             samplerChangesPending_ = false;
    struct CachedSampler {
        TextureSampler state;
        uint32_t       mipLevels;
        wgpu::Sampler  sampler;
    };
    std::vector<CachedSampler> cachedSamplers_;
    wgpu::Sampler makeSampler(const TextureSampler &sampler, uint32_t mipLevels) const;

    void uploadTexturePixels(GpuTexture *gt, const uint8_t *rgba, int w, int h,
                             const TextureCreateInfo &info);
    void uploadTexturePixelsMips(GpuTexture *gt, const uint8_t *rgba, int w, int h);
    void flush2D(wgpu::RenderPassEncoder pass, int viewW, int viewH, WGPUTextureFormat format);
    void drawTexturedBatch(wgpu::RenderPassEncoder pass, TexturedBatch &tb, int viewW, int viewH,
                           WGPUTextureFormat format, bool offscreen);
    void drawLitBatch(wgpu::RenderPassEncoder pass, LitBatch &lb, int viewW, int viewH,
                      WGPUTextureFormat format);
    void flushMesh3D(wgpu::RenderPassEncoder pass, WGPUTextureFormat format,
                     bool canvasTarget = false);
    bool drawPbrMesh(wgpu::RenderPassEncoder pass, WGPUTextureFormat format,
                     bool canvasTarget, Mesh3dDraw &draw, GpuMesh &mesh);
    void                 flushPrimitive3D(wgpu::RenderPassEncoder pass, WGPUTextureFormat format, uint32_t sampleCount);
    wgpu::RenderPipeline getPrimitive3DPipeline(PrimitiveDepthMode depth, BlendMode blend, PrimitiveCullMode cull,
                                                WGPUTextureFormat format, uint32_t sampleCount);
    void flushShadowPass(wgpu::RenderPassEncoder pass, int cascade);
    void                 recordDirectionalShadowPasses(wgpu::CommandEncoder encoder);
    void flushGbufferPass(wgpu::RenderPassEncoder pass);
    void recordDecalPass(wgpu::CommandEncoder encoder);
    void flushDecalPass(wgpu::RenderPassEncoder pass);
    void submitPendingDeferredPasses();
    void                 createDeferredLightingPipeline();
    void                 destroyDeferredLightingResources();
    void                 ensureDeferredLightingClusteredUpload();
    /** @brief Fullscreen deferred lighting into an open scene-color pass. */
    void flushDeferredLighting(wgpu::RenderPassEncoder pass);
    /**
     * @brief Record pending GBuffer (+ optional AO) into encoder before scene color.
     * Used when Hybrid deferred lighting must sample a freshly written GBuffer.
     * @return True when a GBuffer pass was recorded this call.
     */
    bool flushGBufferPassInto(wgpu::CommandEncoder& encoder, bool runAo);
    void flushVoxelDraws(wgpu::RenderPassEncoder pass, WGPUTextureFormat format);

    // UBO arena: one growable uniform buffer per in-flight frame slot.
    struct UboArena {
        wgpu::Buffer buffer;
        uint64_t capacity = 0;
        uint64_t used = 0;
        /** @brief Alloc. */
        uint32_t alloc(uint64_t size, uint64_t alignment);
        std::vector<wgpu::Buffer> palettes;
        size_t                    paletteIndex = 0;
        /** @brief Resets . */
        void                      reset() {
            used         = 0;
            paletteIndex = 0;
        }
    };
    wgpu::Buffer uploadSkinPalette(Mesh* mesh);
    UboArena &currentUboArena();
    void ensureUboArena(UboArena &arena, uint64_t bytes);

    // Vertex arena for batched 2D vertices (one per frame slot).
    struct VertexArena {
        wgpu::Buffer buffer;
        uint64_t capacity = 0;
        uint64_t used = 0;
        /** @brief Alloc. */
        uint64_t alloc(uint64_t bytes);
        /** @brief Resets . */
        void reset() { used = 0; }
    };
    VertexArena &currentVertexArena();
    void ensureVertexArena(VertexArena &arena, uint64_t bytes);

    uint32_t frameSlotCount() const { return kFramesInFlight; }
    uint32_t currentFrameSlot() const { return frameIndex % kFramesInFlight; }

    // Per-frame instance arena for voxel faces (packed rect words).
    VertexArena voxelInstanceArena;
    // Parallel per-frame arena for the AO word (2 bits per corner).
    VertexArena voxelAoArena;

    // ---- state ----
    bool initialized = false;
    bool deviceInitDone = false;
    bool headless_ = false;
    void *sdlWindow = nullptr;
    int logicalW = 0, logicalH = 0;
    int pixelW = 0, pixelH = 0;
    float maxSamplerAnisotropy = 1.f;

    wgpu::Instance instance;
    wgpu::Adapter adapter;
    wgpu::Device device;
    wgpu::Queue queue;
    wgpu::Surface surface;
    Capabilities caps;
    WGPUTextureFormat surfaceFormat = WGPUTextureFormat_BGRA8Unorm;
    std::atomic<bool> surfaceNeedsRecreate{false};
    bool swapchainConfigured = false;

    // Per-frame command state (single command buffer per frame).
    uint32_t frameIndex = 0;
    // Slot rendered by the most recent present (the readback source).
    uint32_t lastPresentSlot = 0;
    bool sceneColorHistoryValid = false;
    std::optional<size_t> mesh3dSceneColorCaptureIndex;
    static constexpr uint32_t kFramesInFlight = 2;
    std::vector<UboArena> uboArenas;
    std::vector<VertexArena> vertexArenas;
    wgpu::Buffer mesh3dFrameUboPool;
    uint32_t mesh3dFrameUboSlots[kFramesInFlight]{};
    wgpu::Buffer shadowUboPool;
    uint32_t shadowUboSlots[kFramesInFlight]{};
    wgpu::Buffer pushUboPool;
    uint32_t pushUboSlots[kFramesInFlight]{};

    // Default / placeholder resources.
    GpuTexture *whiteTexture = nullptr;
    GpuTexture *flatNormalTexture = nullptr;
    GpuTexture *flatNormalTexture3D = nullptr;
    GpuTexture *flatHeightTexture3D = nullptr;
    GpuTexture *flatDepthTexture3D = nullptr;
    GpuTexture *defaultEnvCubemap = nullptr;
    wgpu::BindGroupLayout reflectionProbeFilterSetLayout;
    wgpu::PipelineLayout reflectionProbeFilterPipelineLayout;
    wgpu::RenderPipeline reflectionProbeFilterPipeline;
    GpuTexture *shadowDepthArray = nullptr;
    // 1x1x3 depth-array + comparison sampler used for the mesh3d shadow
    // bindings (5/8) when no shadow map exists yet — the bind group layout
    // requires those bindings on every draw.
    GpuTexture *defaultShadowTex = nullptr;

    // Pipelines / layouts.
    wgpu::PipelineLayout tex2DPipelineLayout;
    wgpu::PipelineLayout mesh3dPipelineLayout;
    wgpu::RenderPipeline mesh3dCanvasPipeline;
    wgpu::BindGroupLayout mesh3dClusteredSetLayout;
    wgpu::PipelineLayout mesh3dClusteredPipelineLayout;
    wgpu::RenderPipeline mesh3dClusteredPipeline;
    // Double-buffered storage ring for the clustered-forward SSBOs (lights /
    // cluster table / light indices), one slot per frame in flight.
    struct ClusteredStorage {
        wgpu::Buffer lights;
        wgpu::Buffer table;
        wgpu::Buffer indices;
        uint64_t lightsCap = 0;
        uint64_t tableCap = 0;
        uint64_t indicesCap = 0;
    } clusteredStorage[kFramesInFlight];
    wgpu::PipelineLayout shadowPipelineLayout;
    wgpu::PipelineLayout gbufferPipelineLayout;
    wgpu::PipelineLayout decalPipelineLayout;
    wgpu::PipelineLayout voxelPipelineLayout;
    wgpu::BindGroupLayout tex2DSetLayout;
    wgpu::BindGroupLayout mesh3dSetLayout;
    wgpu::BindGroupLayout shadowSetLayout;
    wgpu::BindGroupLayout gbufferSetLayout;
    wgpu::BindGroupLayout decalSetLayout;
    wgpu::BindGroupLayout voxelSetLayout;
    // Phase D: Hybrid clustered deferred lighting (fullscreen into scene color).
    wgpu::BindGroupLayout deferredLightingSetLayout;
    wgpu::PipelineLayout  deferredLightingPipelineLayout;
    wgpu::RenderPipeline  deferredLightingPipeline;
    wgpu::Sampler         deferredLightingNearestSampler;
    bool                  deferredLightingPending_ = false;

    // SSAO (screen-space ambient occlusion) resources. The AO pass runs after
    // the G-buffer fill and writes aoTex[aoWriteIndex]; the forward mesh pass
    // samples the other slot (one frame of latency).
    wgpu::PipelineLayout aoPipelineLayout;
    wgpu::RenderPipeline aoPipeline;
    wgpu::BindGroupLayout aoSetLayout;
    wgpu::Texture aoTex[2];
    wgpu::TextureView aoView[2];
    uint32_t aoWriteIndex = 0;
    bool aoReady = false;
    wgpu::Buffer aoUbo;
    void ensureAOResources(int width, int height);
    wgpu::BindGroup makeAOBindGroup(wgpu::TextureView depthView);
    // Shared filtering sampler for bindings declared as `sampler` in WGSL
    // (e.g. mesh3d's @binding(7) mainSamp).
    wgpu::Sampler mainSampler;
    wgpu::RenderPipeline colorPipeline;      // 2D solid
    wgpu::RenderPipeline texturedPipeline;   // 2D textured
    wgpu::RenderPipeline colorAdditivePipeline;
    wgpu::RenderPipeline texturedAdditivePipeline;
    wgpu::RenderPipeline colorPremultipliedPipeline;
    wgpu::RenderPipeline texturedPremultipliedPipeline;
    wgpu::RenderPipeline colorMultiplyPipeline;
    wgpu::RenderPipeline texturedMultiplyPipeline;
    wgpu::RenderPipeline colorOpaquePipeline;
    wgpu::RenderPipeline texturedOpaquePipeline;
    wgpu::RenderPipeline sceneTonemapPipeline;
    float sceneExposure = 1.f;
    glm::vec3                                               sceneColorFilter{1.f};
    glm::vec3                                               sceneLift{0.f};
    glm::vec3                                               sceneInverseGamma{1.f};
    glm::vec3                                               sceneGain{1.f};
    float                                                   sceneTransitionVignette           = 0.0F;
    float                                                   sceneTransitionVignetteSmoothness = 0.2F;
    float                                                   sceneTransitionLensDistortion     = 0.0F;
    float                                                   sceneTransitionLensScale          = 1.0F;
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
    wgpu::RenderPipeline mesh3dPipeline;
    wgpu::RenderPipeline mesh3dTransparentPipeline;
    static constexpr size_t kMeshPipelineVariants = 20;
    std::array<wgpu::RenderPipeline, kMeshPipelineVariants> mesh3dPipelines;
    std::array<std::array<wgpu::RenderPipeline, kMeshPipelineVariants>, 2> mesh3dCanvasPipelines;
    wgpu::RenderPipeline mesh3dShadowPipeline;
    wgpu::RenderPipeline mesh3dShadowSingleSidedPipeline;
    wgpu::RenderPipeline mesh3dShadowAlphaPipeline;
    wgpu::RenderPipeline mesh3dShadowAlphaSingleSidedPipeline;
    wgpu::RenderPipeline mesh3dGbufferPipeline;
    wgpu::RenderPipeline mesh3dGbufferAlphaPipeline;
    wgpu::RenderPipeline decalPipeline;
    wgpu::RenderPipeline meshDecalPipeline;
    wgpu::RenderPipeline voxelRectPipeline;
    wgpu::RenderPipeline lit2dPipeline;
    wgpu::RenderPipeline                                    lit2dAdditivePipeline;
    wgpu::RenderPipeline                                    lit2dPremultipliedPipeline;
    wgpu::RenderPipeline                                    lit2dMultiplyPipeline;
    wgpu::RenderPipeline                                    lit2dOpaquePipeline;
    // RGBA8Unorm (offscreen canvas / scene) variants of the 2D pipelines.
    wgpu::RenderPipeline offscreenColorPipeline;
    wgpu::RenderPipeline offscreenTexturedPipeline;
    wgpu::RenderPipeline offscreenColorAdditivePipeline;
    wgpu::RenderPipeline offscreenTexturedAdditivePipeline;
    wgpu::RenderPipeline offscreenColorPremultipliedPipeline;
    wgpu::RenderPipeline offscreenTexturedPremultipliedPipeline;
    wgpu::RenderPipeline offscreenColorMultiplyPipeline;
    wgpu::RenderPipeline offscreenTexturedMultiplyPipeline;
    wgpu::RenderPipeline offscreenColorOpaquePipeline;
    wgpu::RenderPipeline offscreenTexturedOpaquePipeline;
    std::array<wgpu::RenderPipeline, 5> hdrColorPipelines;
    wgpu::RenderPipeline hdrOffscreenTexturedPipeline;
    wgpu::RenderPipeline hdrOffscreenTexturedOpaquePipeline;
    wgpu::RenderPipeline                hdrOffscreenTexturedAdditivePipeline;
    wgpu::RenderPipeline                hdrOffscreenTexturedPremultipliedPipeline;
    wgpu::RenderPipeline                hdrOffscreenTexturedMultiplyPipeline;
    wgpu::RenderPipeline offscreenLitPipeline;
    wgpu::RenderPipeline offscreenLitAdditivePipeline;
    wgpu::RenderPipeline offscreenLitPremultipliedPipeline;
    wgpu::RenderPipeline offscreenLitMultiplyPipeline;
    wgpu::RenderPipeline offscreenLitOpaquePipeline;
    wgpu::RenderPipeline hdrOffscreenLitPipeline;
    wgpu::RenderPipeline hdrOffscreenLitAdditivePipeline;
    wgpu::RenderPipeline hdrOffscreenLitPremultipliedPipeline;
    wgpu::RenderPipeline hdrOffscreenLitMultiplyPipeline;
    wgpu::RenderPipeline hdrOffscreenLitOpaquePipeline;
    // Fullscreen quad used to composite the scene color into the swapchain.
    wgpu::Buffer fullscreenQuadVb;
    wgpu::Buffer toneMapQuadVb;
    wgpu::Buffer fullscreenQuadIb;
    bool fullscreenQuadReady = false;

    // 2D batch state.
    std::vector<SolidBatch> solidBatches;
    std::vector<TexturedBatch> texturedBatches;
    std::vector<LitBatch> litBatches;
    Lighting2DUBO lighting2dFrame{};
    enum class OverlayKind : uint8_t { Solid, Textured, Lit };
    struct OverlaySpan {
        OverlayKind kind = OverlayKind::Solid;
        uint32_t index = 0;
        uint32_t vertBegin = 0;
        uint32_t vertCount = 0;
    };
    std::vector<OverlaySpan> overlaySpans;
    bool sceneColorComposited = false;
    void noteSolidOverlay(uint32_t batchIndex);
    void noteTexturedOverlay(Texture *tex, uint32_t batchIndex);
    void noteLitOverlay(uint32_t batchIndex);
    void clear2DBatches();

    // 3D frame state.
    bool frame3DStarted = false;
    bool sceneColorPassOpen = false;
    // Non-null between begin3DFrameToCanvas and the frame's present: the 3D
    // scene pass renders into this canvas instead of the scene color target.
    struct OffscreenCompletionState {
        std::atomic<uint64_t> completed{0}, failed{0};
    };
    // Queue callbacks own this state independently of Graphics destruction.
    std::shared_ptr<OffscreenCompletionState> offscreenCompletion_ = std::make_shared<OffscreenCompletionState>();
    OffscreenCanvas *active3DCanvas = nullptr;
    bool offscreenTimestampSupported = false;
    wgpu::QuerySet offscreenTimestampQuerySet;
    wgpu::Buffer offscreenTimestampResolveBuffer;
    struct OffscreenTimestampReadback {
        Graphics *owner = nullptr;
        wgpu::Buffer buffer;
        bool pending = false;
    };
    std::array<OffscreenTimestampReadback, 3> offscreenTimestampReadbacks{};
    size_t offscreenTimestampReadbackCursor = 0;
    mutable std::atomic<float> completedOffscreenTimestampMs{0.f};
    // Most recent 3D render target (scene color or canvas), used by the async
    // frame readback.
    // Owned copy of the last composed surface, captured only when requested.
    wgpu::Texture     presentedReadback;
    int               presentedReadbackW = 0, presentedReadbackH = 0;
    WGPUTextureFormat presentedReadbackFormat = WGPUTextureFormat_Undefined;
    bool              surfaceCanCopySrc       = false;
    void              recordPresentedReadback(wgpu::CommandEncoder &encoder, const wgpu::Texture &surfaceTexture);
    wgpu::Texture lastReadbackTex;
    int lastReadbackW = 0;
    int lastReadbackH = 0;
    glm::mat4 mesh3dViewProj{1.f};
    glm::mat4 mesh3dView{1.f};
    float mesh3dNear = 0.1f, mesh3dFar = 100.f;
    struct Primitive3DVertex {
        glm::vec4 clipPosition{0.f};
        glm::vec4 color{1.f};
    };
    struct Primitive3DDraw {
        ScenePrimitivePaint            paint;
        float                          averageDepth = 0.f;
        std::size_t                    sequence     = 0;
        std::vector<Primitive3DVertex> vertices;
    };
    std::vector<Primitive3DDraw>                            primitive3DDraws;
    std::unordered_map<std::uint64_t, wgpu::RenderPipeline> primitive3DPipelines;
    Texture *mesh3dNormalTexture = nullptr;
    Texture *mesh3dHeightTexture = nullptr;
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
    float mesh3dTexBombScale = 4.f, mesh3dTexBombStrength = 0.f, mesh3dTexBombRot = 1.f;
    float mesh3dParallaxScale = 0.f, mesh3dParallaxMin = 8.f, mesh3dParallaxMax = 32.f;
    glm::vec4 mesh3dVirtualTexture{0.f};
    glm::vec4 mesh3dVirtualAtlas{0.f};
    float mesh3dSsaoIntensity = 1.f;
    glm::vec4 mesh3dCloud{0.f, 1.5f, 0.f, 0.f};
    glm::vec4 mesh3dCloudWind{4.f, 0.f, 0.55f, 0.5f};
    Lighting3DPack mesh3dLighting{};
    ShadowUpload mesh3dShadows{};
    bool mesh3dShadowReceive = true;
    int mesh3dSkinInfluenceLimit = 4;
    bool mesh3dClusteredActive = false;
    ClusteredLightingUpload mesh3dClustered{};
    glm::vec3 mesh3dCameraPos{0.f, 0.f, 3.f};
    bool frameHad3DThisFrame = false;
    std::vector<Mesh3dDraw> mesh3dDraws;
    std::optional<PbrSurface> mesh3dPbrSurface;
    struct PbrResources;
    static void deletePbrResources(PbrResources *resources);
    std::unique_ptr<PbrResources, void (*)(PbrResources *)> pbrResources_{
        nullptr, &deletePbrResources};
    Color clearColor{0.1f, 0.1f, 0.12f, 1.f};
    bool hasPendingClear = true;

    // Shadow pass state.
    int shadowPassCascade = -1;
    std::vector<ShadowDraw> shadowPassDraws;
    std::vector<ShadowDraw> shadowCascadeDraws[ShadowConfig::kTotalLayers];

    // GBuffer pass state.
    bool gbufferPassActive = false;
    bool gbufferPassPending = false;
    std::vector<GbufferDraw> gbufferPassDraws;
    std::vector<float>       gbufferTemporalPalettes;
    wgpu::BindGroupLayout    temporalSurfaceSetLayout;
    void                     ensureTemporalSurfaceLayout();

    // Voxel state.
    std::vector<VoxelDraw> voxelDraws;
    wgpu::Buffer voxelUnitQuadVerts;
    wgpu::Buffer voxelUnitQuadIndices;
    // Scene color (offscreen 3D) target.
    struct SceneColorSlot {
        wgpu::Texture msaaColor;
        wgpu::TextureView msaaView;
        wgpu::Texture color;
        wgpu::TextureView colorView;
        wgpu::Texture depth;
        wgpu::TextureView depthView;
        GpuTexture colorGpu;
        Texture colorTex;
        uint32_t sampleCount = 1;
    };
    int sceneColorWidth = 0, sceneColorHeight = 0;
    // Internal 3D lighting target. Script-created Canvas textures remain
    // RGBA8Unorm and are composited after the scene resolve.
    WGPUTextureFormat sceneColorFormat = WGPUTextureFormat_RGBA8Unorm;
    uint32_t sceneColorSamples = 1;
    std::vector<SceneColorSlot> sceneColorSlots;

    // Shadow map state (CSM, 3 cascade layers).
    struct ShadowMapSlot {
        wgpu::Texture texture;
        wgpu::TextureView view;
    };
    std::vector<ShadowMapSlot> shadowMaps;
    int shadowMapSize = ShadowConfig::kMapSize;

    // GBuffer targets (Phase B: 5 color + depth).
    struct GbufferSlot {
        wgpu::BindGroup                 gpuDrivenHzbGroup;
        std::vector<TemporalSurfaceGpu> temporalRecords;
        wgpu::Buffer                    temporalBuffer, temporalPaletteBuffer;
        wgpu::BindGroup                 temporalBindGroup;
        wgpu::Texture normal;
        wgpu::TextureView normalView;
        wgpu::Texture depthColor;
        wgpu::TextureView depthColorView;
        wgpu::Texture albedo;
        wgpu::TextureView albedoView;
        wgpu::Texture     pbrParams;
        wgpu::TextureView pbrParamsView;
        wgpu::Texture     emissive;
        wgpu::TextureView emissiveView;
        wgpu::Texture depth;
        wgpu::TextureView depthView;
        wgpu::Texture visID;
        wgpu::TextureView visIDView;
        wgpu::Texture visBary;
        wgpu::TextureView visBaryView;
        GpuTexture normalGpu;
        GpuTexture depthColorGpu;
        GpuTexture albedoGpu;
        GpuTexture        pbrParamsGpu;
        GpuTexture        emissiveGpu;
        GpuTexture depthGpu;
        Texture normalTex;
        Texture depthColorTex;
        Texture albedoTex;
        Texture           pbrParamsTex;
        Texture           emissiveTex;
        Texture depthTex;
    };
    int gbufferWidth = 0, gbufferHeight = 0;
    std::vector<GbufferSlot> gbufferSlots;
    uint32_t lastGbufferSlot = 0;
    bool gbufferDepthValid_ = false;

    struct DecalSlot {
        wgpu::Texture albedo;
        wgpu::TextureView albedoView;
        wgpu::Texture normal;
        wgpu::TextureView normalView;
        wgpu::Texture params;
        wgpu::TextureView paramsView;
    };
    int decalWidth = 0, decalHeight = 0;
    std::vector<DecalSlot> decalSlots;
    std::vector<DecalDraw> decalPassDraws;
    glm::mat4 decalViewProj{1.f};
    bool decalPassActive = false;
    bool decalPassPending = false;
    bool decalReady = false;
    uint32_t lastDecalSlot = 0;
    Texture *decalFlatAlbedo = nullptr;
    Texture *decalFlatNormal = nullptr;
    Texture *decalFlatParams = nullptr;

    // Canvas state.
    Canvas *activeCanvas = nullptr;
    std::vector<std::unique_ptr<eve::graphics::Canvas>> ownedCanvases;

    // Owned resources.
    std::vector<std::unique_ptr<Texture>> ownedTextures;
    std::vector<std::unique_ptr<GpuTexture>> ownedGpuTextures;
    std::unordered_map<std::string, Texture *> texturesByPath;
    std::unordered_map<std::string, Texture *> sharedTexturesByContent;
    std::vector<std::unique_ptr<Mesh>> ownedMeshes;
    std::vector<std::unique_ptr<GpuMesh>> ownedGpuMeshes;
    std::vector<std::unique_ptr<Shader>> ownedShaders;
    std::vector<std::unique_ptr<GpuShader>> ownedGpuShaders;

    // GPU-driven resource tables. WebGPU groups instances into conventional
    // mesh/material buckets (portable replacement for Vulkan descriptor indexing),
    // then compute-compacts visible transforms and emits indirect commands.
    bool gpuDrivenEnabled_ = false;
    std::vector<Mesh *> gpuDrivenMeshes_;
    std::vector<Material *> gpuDrivenMaterials_;
    std::vector<uint32_t> gpuDrivenMaterialFree_;
    std::unordered_map<Mesh *, uint32_t> gpuDrivenMeshIds_;
    std::unordered_map<Material *, uint32_t> gpuDrivenMaterialIds_;
    std::vector<GpuInstance> gpuDrivenPending_;
    // CPU mirror is diagnostic-only; rendering consumes the compute output.
    uint32_t gpuDrivenVisibleCount_ = 0;
    struct GpuDrivenBucket {
        Mesh *mesh = nullptr;
        Material *material = nullptr;
        uint32_t outputBase = 0;
        uint32_t inputCount = 0;
    };
    std::vector<GpuDrivenBucket> gpuDrivenBuckets_;
    wgpu::BindGroupLayout gpuDrivenComputeSetLayout_;
    wgpu::BindGroupLayout gpuDrivenRenderSetLayout_;
    wgpu::PipelineLayout gpuDrivenComputePipelineLayout_;
    wgpu::PipelineLayout gpuDrivenRenderPipelineLayout_;
    wgpu::ComputePipeline gpuDrivenCullPipeline_;
    wgpu::BindGroupLayout gpuDrivenHzbSetLayout_;
    wgpu::PipelineLayout gpuDrivenHzbPipelineLayout_;
    wgpu::ComputePipeline gpuDrivenHzbPipeline_;
    wgpu::Buffer gpuDrivenHzbBuffer_;
    wgpu::Buffer gpuDrivenHzbParamsBuffer_;
    wgpu::BindGroup gpuDrivenHzbBindGroup_;
    std::vector<uint32_t> gpuDrivenHzbOffsets_;
    uint32_t gpuDrivenHzbWidth_ = 0;
    uint32_t gpuDrivenHzbHeight_ = 0;
    uint64_t gpuDrivenHzbCapacity_ = 0;
    wgpu::RenderPipeline gpuDrivenRenderPipeline_;
    wgpu::RenderPipeline gpuDrivenCanvasPipeline_;
    wgpu::RenderPipeline gpuDrivenHdrCanvasPipeline_;
    wgpu::RenderPipeline         gpuDrivenResidentRenderPipeline_;
    wgpu::RenderPipeline         gpuDrivenResidentCanvasPipeline_;
    wgpu::RenderPipeline         gpuDrivenResidentHdrCanvasPipeline_;
    wgpu::Buffer gpuDrivenParamsBuffer_;
    wgpu::Buffer gpuDrivenInputBuffer_;
    wgpu::Buffer gpuDrivenVisibleBuffer_;
    wgpu::Buffer gpuDrivenIndirectBuffer_;
    wgpu::Buffer gpuDrivenVisIndirectBuffer_;
    wgpu::BindGroup gpuDrivenComputeBindGroup_;
    wgpu::BindGroup gpuDrivenRenderBindGroup_;
    uint64_t gpuDrivenInputCapacity_ = 0;
    uint64_t gpuDrivenVisibleCapacity_ = 0;
    uint64_t gpuDrivenIndirectCapacity_ = 0;
    uint64_t gpuDrivenVisIndirectCapacity_ = 0;
    uint32_t gpuDrivenDispatchCount_ = 0;
    uint32_t gpuDrivenLastIndirectDrawCount_ = 0;
    uint32_t                     visibilityDrawCount_            = 0;
    uint32_t                     boundForwardDrawCount_          = 0;
    std::vector<uint32_t>        gpuDrivenBoundStarts_;
    std::vector<uint32_t>        gpuDrivenBatchBases_;
    uint32_t gpuDrivenLastBucketCount_ = 0;
    void                         recordMeshIndexed(wgpu::RenderPassEncoder pass, uint32_t indexCount, uint32_t bucket);
    bool gpuDrivenComputePending_ = false;
    bool gpuDrivenDrawPending_ = false;
    bool                         gpuDrivenResidentDrawPending_   = false;
    WGPUBuffer                   gpuDrivenResidentBuffer_        = nullptr;
    uint64_t                     gpuDrivenResidentOffset_        = 0;
    uint64_t                     gpuDrivenResidentSize_          = 0;
    bool gpuDrivenVisPending_ = false;
    bool gpuDrivenResolvePending_ = false;
    wgpu::BindGroupLayout gpuDrivenVisSetLayout_;
    wgpu::BindGroupLayout gpuDrivenResolveSetLayout_;
    wgpu::PipelineLayout gpuDrivenVisPipelineLayout_;
    wgpu::PipelineLayout gpuDrivenResolvePipelineLayout_;
    wgpu::RenderPipeline gpuDrivenVisPipeline_;
    wgpu::RenderPipeline gpuDrivenResolvePipeline_;

    struct GpuDrivenVgAsset {
        wgpu::Buffer positions;
        wgpu::Buffer triangles;
        wgpu::Buffer clusters;
        wgpu::Buffer indirect;
        wgpu::Buffer params;
        uint32_t vertexCount = 0;
        uint32_t triangleCount = 0;
        uint32_t clusterCount = 0;
        wgpu::Buffer normals;
        wgpu::Buffer uvs;
        Mesh *mesh = nullptr;
        glm::mat4 model{1.f};
        uint32_t materialId = kInvalidGpuDrivenSlot;
        bool active = false;
    };
    struct GpuDrivenVgInstance {
        uint32_t     assetId = 0;
        glm::mat4    model{1.f};
        uint32_t     materialId = kInvalidGpuDrivenSlot;
        wgpu::Buffer indirect;
        wgpu::Buffer params;
    };
    std::vector<GpuDrivenVgAsset> gpuDrivenVgAssets_;
    std::vector<GpuDrivenVgInstance>     gpuDrivenVgInstances_;
    std::unordered_map<Mesh *, uint32_t> gpuDrivenVgMeshIds_;
    wgpu::BindGroupLayout gpuDrivenVgComputeSetLayout_;
    wgpu::BindGroupLayout gpuDrivenVgVisSetLayout_;
    wgpu::BindGroupLayout gpuDrivenVgResolveSetLayout_;
    wgpu::PipelineLayout gpuDrivenVgComputePipelineLayout_;
    wgpu::PipelineLayout gpuDrivenVgVisPipelineLayout_;
    wgpu::PipelineLayout gpuDrivenVgResolvePipelineLayout_;
    wgpu::ComputePipeline gpuDrivenVgCullPipeline_;
    wgpu::RenderPipeline gpuDrivenVgVisPipeline_;
    wgpu::RenderPipeline gpuDrivenVgResolvePipeline_;
    glm::mat4 gpuDrivenVgViewProj_{1.f};
    glm::vec3 gpuDrivenVgCameraPos_{0.f};
    float gpuDrivenVgFovYDeg_ = 60.f;
    float gpuDrivenVgNear_ = 0.1f;
    float gpuDrivenVgFar_ = 100.f;
    glm::vec4 gpuDrivenVgPlanes_[6]{};
    uint32_t gpuDrivenVgVisibleDiagnostic_ = 0;
    uint32_t gpuDrivenVgLastIndirectDrawCount_ = 0;
    bool gpuDrivenVgComputePending_ = false;
    bool gpuDrivenVgVisPending_ = false;
    bool gpuDrivenVgResolvePending_ = false;

    // Browser async frame readback (avoids ASYNCIFY sleep inside deep
    // JS->Squirrel->Graphics call chains).
    struct PendingReadback {
        std::string  path;
        int          width = 0, height = 0;
        uint64_t     bytesPerRow = 0;
        wgpu::Buffer dst;
        bool         mapped = false, done = false, ok = false;
        bool         hdr = false, bgra = false;
    };
    std::unique_ptr<PendingReadback> pendingReadback_;

    // Cached mesh3d bind groups keyed by the frame-slot UBO buffer, texture
    // views and shadow resources. Dynamic offsets reuse a group within one
    // frame slot; the buffer identity prevents a group from retaining another
    // in-flight slot's UBO arena.
    using MeshBindGroupKey =
        std::tuple<uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t,
                   uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t>;
    std::map<MeshBindGroupKey, wgpu::BindGroup> meshBindGroupCache_;
    static constexpr size_t kMaxMeshBindGroupCache = 128;
    void clearMeshBindGroupCache() { meshBindGroupCache_.clear(); }

    void markSwapchainDirty() override { swapchainConfigured = false; }
    void rebuildSwapchainIfNeeded();
    bool acquireSurfaceTexture(wgpu::TextureView &view, wgpu::Texture &texture);
};

}  // namespace eve::graphics::webgpu
