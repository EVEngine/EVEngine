#pragma once
#include "common/BorrowedRef.h"
#include "common/Export.h"
#include "graphics/TemporalHistory.h"


#include <cstdint>
// Incomplete glm types cover const-ref / pointer / reference-return APIs.
// Particle spawn layouts, entity-ID draws and complete vec3 color-grade records
// live in GpuParticles.h / GraphicsVisibility.h / GraphicsRgb.h.
#include <glm/fwd.hpp>
#include <memory>
#include <span>
#include <string>
#include <vector>
#include "common/Capability.h"
#include "common/FramePresentation.h"
#include "common/Module.h"
#include "common/Result.h"
#include "common/WindowSurfaceHost.h"
#include "graphics/BlendMode.h"
#include "graphics/Canvas.h"
#include "graphics/Color.h"
#include "graphics/GpuDrivenApi.h"
#include "graphics/GraphicsMemory.h"
#include "graphics/GraphicsRgb.h"
#include "graphics/ICanvasFactory.h"
#include "graphics/ICanvasTarget.h"
#include "graphics/IGraphics2D.h"
#include "graphics/IGraphics3D.h"
#include "graphics/IPostFX.h"
#include "graphics/IResourceFactory.h"
#include "graphics/ISolidRectRenderer.h"
#include "graphics/RayTracingCaps.h"
#include "graphics/SurfaceMode.h"

struct aiMesh;

namespace eve {
class Subscription;
class FrameCaptureStore;
}

namespace eve::font {
class FontData;
}

namespace eve::graphics {
struct PbrSurface;
struct ShaderResourceInputs;


class AmbientOcclusion;
class IRayTracing;
class AntiAliasing;
class Bloom;
class ContactShadow;
class DepthOfField;
class Exposure;
class DepthPyramid;
class Camera3D;
class Drawable;
class GBuffer;
class GlobalIllumination;
class GrassField;
namespace hair {
class GroomInstance;
}
class Material;
class Mesh;
class PrimitiveScene;

/**
 * @brief One borrowed RGBA8 source rectangle for a batched texture update.
 * @ownership `rgba` remains owned by the caller and is never retained.
 * @lifetime The byte span must remain valid through updateTextureRegions().
 */
struct TextureRegionUpload {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
    std::span<const std::uint8_t> rgba;
    std::size_t bytesPerRow = 0;
};

/**
 * @brief Backend-owned layout facts for a mesh uploaded through Graphics.
 *
 * Implementations return this only for a live mesh owned by that backend. The
 * descriptor is deliberately small so consumers can verify upload parity
 * without depending on Vulkan or WebGPU headers.
 */
struct MeshBackendDescriptor {
    std::uint32_t vertexCount      = 0;
    std::uint32_t indexCount       = 0;
    std::uint32_t vertexStride     = 0;
    std::uint32_t indexElementSize = 0;
};
class Font;
class Outline;
class Quad;
class RenderControl;
class Renderable2D;
class AlphaMask;
class DepthOfField;
class MapFog;
class ScreenSpaceReflection;
class Shader;
struct MeshShaderRasterState;
class Texture;
class Volumetric;
class Water;
class Waterfall;
class ReflectionProbeCapture;
class ReflectionProbeRegistry;
struct ClusteredLightingUpload;
struct Lighting2DUBO;
struct Lighting3DPack;
struct ShadowUpload;
struct TextureCreateInfo;
struct TextureSampler;
class IGpuParticles;
class IVisibilityCapture;

class EVENGINE_API_BACKENDS Graphics : public Module,
                                       public Canvas,
                                       public IWindowSurfaceHost,
                                       public IGraphics2D,
                                       public IGraphics3D,
                                       public ICanvasFactory,
                                       public ICanvasTarget,
                                       public IResourceFactory,
                                       public ISolidRectRenderer,
                                       public IPostFX,
                                       public IFramePresentation {
public:
    Module_REG(Graphics);
    /** @brief Graphics. */
    Graphics();
    /**
     * @brief Borrow the optional ray-tracing service resolved at graphics construction.
     * @ownership Provider-owned; the statically registered service outlives Graphics.
     * @lifetime Immediate render-thread borrow; no lookup or lazy construction occurs.
     * @thread Render thread only. @reentrancy Does not invoke callbacks.
     * @return Empty when the build supplies no ray-tracing provider; use SSR instead.
     */
    [[nodiscard]] eve::OptionalRef<IRayTracing> rayTracingService() const noexcept;

    /** @brief Graphics. */
    ~Graphics() override;

    /** @brief Graphics-owned frame capture authority. @thread Engine main thread only. @lifetime Borrowed until
     * Graphics destruction. */
    FrameCaptureStore &frameCaptures();

    /**
	 * @brief Resets the current color, background color, line style, and so forth.
	 **/
    virtual void reset();

    /** @brief Script-friendly wrappers (r,g,b[,a] floats — no Color type in Squirrel). */
    virtual void clearScreen();
    /** @brief Sets the background color rgba. */
    virtual void setBackgroundColorRGBA(float r, float g, float b, float a = 1.f);
    /** @brief Draws solid rect rgba. */
    virtual void drawSolidRectRGBA(float x, float y, float w, float h, float r, float g, float b, float a = 1.f);
    /** @brief Draws textured rect rgba. */
    virtual void drawTexturedRectRGBA(Texture *texture, float x, float y, float w, float h, float r, float g, float b,
                                      float a = 1.f);
    /** @brief 绕矩形中心旋转 `degrees` 度（顺时针，屏幕 Y 向下）的贴图绘制。 */
    virtual void drawTexturedRectRotatedRGBA(Texture* texture, float cx, float cy, float w, float h, float degrees,
                                             float r, float g, float b, float a = 1.f);
    /** @brief RGBA-float overload matching the script-facing drawSolidRect name. */
    virtual void drawSolidRect(float x, float y, float w, float h, float r, float g, float b, float a = 1.f);
    /** @brief RGBA-float overload matching the script-facing drawTexturedRect name. */
    virtual void drawTexturedRect(Texture *texture, float x, float y, float w, float h, float r, float g, float b,
                                  float a = 1.f);
    /** @brief Draw all live Sprite2D entities into the current frame without presenting. */
    void renderSprites();
    /** @brief Create a script-facing Sprite2D ECS entity. Call destroy() when done. */
    Renderable2D *newSprite2D();
    /** Upload RGBA8 ImageData; optional seamless repeat on U/V.
     *  Borrowed handle: Graphics owns the texture (freed at shutdown or via
     *  releaseTexture); callers must not delete it. */
    /** @ownership Input remains caller-owned; result is Graphics-owned.
     * @lifetime Input is call-only; result lives until released. */
    /** @brief Creates a texture from image data. @ownership Caller deletes unless documented otherwise. */
    Texture *newTextureFromImageData(image::ImageData *data, bool repeatU = false,
                                     bool repeatV = false);
    /** @brief Upload RGBA8 ImageData with mipmaps / filter / anisotropy options. */
    Texture *newTextureFromImageData(image::ImageData *data, const TextureCreateInfo &info);

    /**
     * @brief Upload the current RGBA8 pixels of ImageData into an existing texture in place.
     * @param texture Borrowed backend-owned texture; its pointer remains stable on success.
     * @param data Borrowed CPU image; dimensions must match the texture.
     * @return Success or a structured failure without changing ownership.
     * @thread Render-thread affine.
     * @reentrancy Does not invoke user callbacks.
     */
    [[nodiscard]] eve::Result<void> updateTextureFromImageData(Texture* texture, image::ImageData* data);

    /**
     * @brief Script-friendly texture create: filter = "linear"|"nearest", mipmap = "none"|"linear"|"nearest".
     * generateMipmaps builds a full mip chain; maxAnisotropy > 1 enables anisotropic filtering.
     */
    Texture* newTextureWithSampler(image::ImageData* data, bool repeatU, bool repeatV, bool generateMipmaps,
                                   float maxAnisotropy, const std::string& filter, const std::string& mipmap,
                                   float lodBias = 0.f);

    /**
     * @brief Update sampler state without re-uploading pixels (filter / mip / aniso / LOD bias).
     * Script-facing name is `setTextureSampler` (see Graphics::expose); this string
     * overload keeps the C++ name identical to the script API.
     * @param filter "nearest" or "linear" (case-insensitive).
     * @param mipmap "none", "nearest" or "linear" (case-insensitive).
     * @throws eve::Exception on an unknown filter/mipmap string.
     */
    virtual void setTextureSampler(Texture *texture, const std::string &filter, const std::string &mipmap,
                                   float maxAnisotropy, float lodBias);

    /** @brief Present. */
    virtual void present() = 0;

    /** @brief Renderer backend id used by sibling modules (e.g. Gpgpu). */
    virtual std::string getBackendName() const = 0;
    /** @brief Snapshot bounded graphics counters, with unavailable heap data explicitly absent.
     * @ownership Returns owning values. @thread Graphics thread only; no callbacks.
     * @cost Constant-size counters plus at most 16 allocator heaps; no resource scan or GPU wait.
     */
    virtual GraphicsMemoryStats getMemoryStats() const;
    /** @brief Serialize the memory snapshot as eve.memory-snapshot version 1 JSON, in bytes.
     * @thread Graphics thread only; no callbacks. @ownership Returns an owning string.
     * @cost Serializes at most 16 heaps per requested diagnostic capture; does not enable ongoing capture.
     */
    [[nodiscard]] Result<std::string> getMemoryStatsJson() const;


    /**
     * @brief Whether this backend and build can compile GLSL to SPIR-V at runtime.
     *
     * Vulkan builds answer yes when a compiler is available: the shaderc archive
     * linked on Windows, or an external `glslc` elsewhere. Backends that only accept
     * prebuilt bytecode (WebGPU) answer no. Callers that can ship prebuilt SPIR-V
     * should gate on this instead of probing the platform.
     * @return True when newShader() may be given GLSL source in this build.
     */
    virtual bool supportsRuntimeGlslCompilation() const { return false; }
    /**
     * @brief Observe this provider's resource lifetime without extending it.
     * @return Weak token; expiry
     * invalidates all borrowed resources from this provider.
     * @ownership Graphics alone owns the token. Consumers
     * must never retain a strong lock.
     * @thread Main/render thread only; no concurrent provider destruction or
     * callbacks.
     */
    [[nodiscard]] std::weak_ptr<const void> resourceLifetime() const;
    /** @brief Register cleanup before this provider destroys its GPU device/resources.
     * @return Owning subscription, or Conflict if retirement has started.
     * @lifetime Retain the subscription until cleanup is no longer needed. Either destruction order is safe.
     * @thread Render thread only. Callback must not throw, recreate or destroy Graphics, or start GPU work.
     * @note Callbacks run without locks; disposing subscriptions during notification is supported. */
    [[nodiscard]] Result<eve::Subscription> onResourcesRetiring(std::function<void()> callback) const;


    /**
     * @brief Whether gbuffer-based post-process shaders (AO, GI) can be created on this
     * backend. Backends may use different shader source languages while
     * preserving the same render-control contract.
     */
    virtual bool supportsGBufferPost() const { return true; }

    // ---- GPU-driven rendering (stage 1): capability-gated seam ----
    // Backends without the GPU-driven path (WebGPU, software) return false and
    // RenderSystem3D falls back to the legacy per-draw path.

    /** @brief True when the backend can run Hybrid clustered deferred lighting. */
    virtual bool supportsDeferredLighting() const { return false; }

    /**
     * @brief Fullscreen deferred lighting into the open scene-color pass.
     * Samples GBuffer + clustered lights + CSM. No-op when unsupported or no GBuffer.
     * Call after begin3DFrame with view/lighting/shadows/clustered state already set.
     */
    virtual void drawDeferredLighting() {}

    /** @brief True when the backend can run GPU-driven opaque draws. */
    virtual bool supportsGpuDriven3D() const { return false; }

    /**
     * @brief True when the Vulkan device enabled the KHR ray-tracing path.
     * WebGPU and software devices return false; screen-space reflections remain
     * the portable path.
     */
    virtual bool supportsRayTracing() const { return false; }

    /** @brief Probed ray-tracing capabilities (empty when unsupported). */
    virtual RayTracingCaps rayTracingCaps() const { return {}; }

    /** @brief Whether the GPU-driven opaque path is currently enabled. */
    virtual bool gpuDrivenEnabled() const { return false; }

    /** @brief Enable/disable the GPU-driven opaque path (no-op when unsupported). */
    virtual void gpuDrivenSetEnabled(bool enabled) { (void)enabled; }

    /** @brief GPU mesh-table slot for a mesh (kInvalidGpuDrivenSlot when not uploaded). */
    virtual uint32_t gpuDrivenMeshRecord(Mesh* mesh) {
        (void)mesh;
        return kInvalidGpuDrivenSlot;
    }

    /** @brief GPU material-table slot for a material (lazily created). */
    virtual uint32_t gpuDrivenMaterialRecord(Material *material) {
        (void)material;
        return kInvalidGpuDrivenSlot;
    }

    /**
     * @brief Release a lazily-created GPU material-table record.
     * @param material Material previously passed to gpuDrivenMaterialRecord; null is invalid.
     * @return Success when removed or already absent; Unsupported when the backend owns no table.
     * @thread Graphics thread only, outside an open frame submission.
     * @lifetime The caller may destroy the material after this call succeeds.
     */
    [[nodiscard]] virtual Result<void> gpuDrivenReleaseMaterialRecord(Material *material) {
        (void)material;
        /** @brief Failure. */
        return Result<void>::failure(Diagnostic::error(
            DiagnosticCode::Unsupported, "GPU-driven material records are unavailable on this backend"));
    }

    /**
     * @brief Whether the shared GPU material table can shade this material.
     * The scene renderer can also submit opaque meshes through individually bound forward shaders.
     */
    virtual bool gpuDrivenMaterialUsable(Material *material) {
        (void)material;
        return false;
    }

    /** @brief Return/register a bindless cubemap slot for a GPU-driven local probe. */
    virtual uint32_t gpuDrivenReflectionProbeSlot(Texture *cubemap) {
        (void)cubemap;
        return kInvalidGpuDrivenSlot;
    }

    // ---- GPU-resident 2D particles (see GpuParticles.h / IGpuParticles) ----

    /**
     * @brief Borrow the backend particle compute surface when present.
     * @return Null when the backend has no resident GPU particle path.
     * @ownership Borrowed; Graphics retains ownership for its lifetime.
     */
    [[nodiscard]] virtual IGpuParticles* gpuParticles() noexcept { return nullptr; }

    /**
     * @brief Upload + record GPU-driven opaque draws (call inside the open 3D frame).
     * The backend sorts instances by (material, mesh), merges buckets and emits
     * indirect draws itself; the caller only supplies the raw instance list.
     * @return false when the backend cannot service the request (caller falls back).
     */
    virtual bool gpuDrivenSubmitOpaque(const GpuInstance *instances, uint32_t instanceCount) {
        (void)instances;
        (void)instanceCount;
        return false;
    }

    /**
     * @brief Submit a GPU-authored, bucket-sorted GpuInstance buffer without CPU readback.
     * @param batch Borrowed buffer view and O(bucket) draw metadata. The producer retains
     * the native buffer until the current frame fence completes.
     * @return Structured status; unsupported backends never perform a hidden CPU fallback.
     * @thread Render/submission thread, while the 3D frame accepts opaque draws.
     */
    virtual GpuResidentSubmitStatus gpuDrivenSubmitResident(const GpuResidentInstanceBatch &batch) {
        (void)batch;
        return GpuResidentSubmitStatus::Unsupported;
    }

    // ---- GPU-driven rendering (stage 2): GPU cull seam ----
    // Backends without the compute cull chain return false / no-op; the
    // renderer then falls back to gpuDrivenSubmitOpaque (stage 1) or legacy.

    /** @brief True when the stage-2 GPU cull chain will run this frame. */
    virtual bool gpuDrivenCullEnabled() const { return false; }

    /** @brief Scene pass opening deferred until after the compute cull section. */
    virtual bool gpuDrivenScenePassPending() const { return false; }

    /** @brief Upload sorted instances + bucket metadata for the cull chain. */
    virtual bool gpuDrivenCullBegin(const GpuInstance *instances, uint32_t instanceCount) {
        (void)instances;
        (void)instanceCount;
        return false;
    }

    /** @brief Whether this backend consumes individually bound forward draws from the cull command buffer. */
    virtual bool supportsGpuDrivenBoundForward() const { return false; }

    /** @brief Queue an individually bound forward draw after this frame's cull dispatch.
     * @param ordinal Position in the submitted bound-forward suffix, in submission order.
     * @param mesh Borrowed mesh matching the submitted record.
     * @param model Model transform of the submitted instance.
     * @param texture Borrowed albedo texture, or null for the backend default.
     * @param tint Linear RGBA multiplier.
     * @param shader Borrowed custom shader, or null for the active material pipeline.
     * @return Success when queued, or a diagnostic if the command cannot be submitted.
     * @lifetime The renderer owns mesh, texture and shader through frame completion.
     * @thread Render thread only, inside the scene pass. No callbacks.
     */
    [[nodiscard]] virtual Result<void> drawGpuDrivenBoundForward(uint32_t ordinal, Mesh &mesh, const glm::mat4 &model,
                                                                 Texture *texture, const Color &tint, Shader *shader);

    /** @brief Record the cull + emit compute dispatches for the current frame. */
    virtual void gpuDrivenCullEmit(const glm::mat4& viewProj, const glm::vec3& eye, float fovYDeg, float nearZ,
                                   float farZ) {
        (void)viewProj;
        (void)eye;
        (void)fovYDeg;
        (void)nearZ;
        (void)farZ;
    }

    /** @brief Open the scene color pass that begin3DFrame deferred (cull path). */
    virtual void gpuDrivenOpenScenePass() {}

    /** @brief Draw the opaque geometry with GPU-written indirect commands. */
    virtual void gpuDrivenDrawOpaque() {}

    // ---- GPU-driven rendering (stage 3): visibility buffer + resolve seam ----
    // Backends without the resolve path return false / no-op; the renderer
    // keeps using gpuDrivenDrawOpaque (forward shading).

    /** @brief True when the stage-3 vis+resolve path should run this frame. */
    virtual bool gpuDrivenResolveWanted() const { return false; }

    /** @brief Record the GBuffer vis pass (opaque indirect draws write visID/visBary). */
    virtual void gpuDrivenRecordVisPass() {}

    /** @brief Record the fullscreen vis resolve inside the open scene color pass. */
    virtual void gpuDrivenResolve() {}

    // ---- GPU-driven rendering (stage 3): virtual-geometry seam ----
    // Backends without VG support return kInvalidGpuDrivenSlot / false; the
    // renderer then draws the mesh through the normal GPU-driven path.

    /** @brief Upload a virtual-geometry asset into the shared cluster pool. */
    virtual std::uint32_t gpuDrivenVgUpload(const GpuVgAssetUpload &asset) {
        (void)asset;
        return kInvalidGpuDrivenSlot;
    }

    /** @brief VG asset id attached to a mesh (kInvalidGpuDrivenSlot when none). */
    virtual std::uint32_t gpuDrivenVgAssetId(Mesh *mesh) const {
        (void)mesh;
        return kInvalidGpuDrivenSlot;
    }

    /** @brief Attach an uploaded VG asset to a mesh (routes it to the VG path). */
    virtual bool gpuDrivenVgAttachToMesh(Mesh *mesh, std::uint32_t vgAssetId) {
        (void)mesh;
        (void)vgAssetId;
        return false;
    }

    /**
     * @brief Register one instance of a VG asset this frame (model + material).
     * Appends one instance for this frame. Returns false when the asset is
     * unknown or the per-frame instance budget is exhausted.
     */
    /** @compatibility Legacy boolean facade over backend submission status. */
    /** @brief Gpu driven vg set instance. */
    virtual bool gpuDrivenVgSetInstance(std::uint32_t vgAssetId, const glm::mat4 &model,
                                        std::uint32_t materialId) {
        (void)vgAssetId;
        (void)model;
        (void)materialId;
        return false;
    }

    /** @brief Record the HZB build + cull-params section (VG-only frames). */
    virtual void gpuDrivenVgComputeSection(const glm::mat4& viewProj, const glm::vec3& eye, float fovYDeg, float nearZ,
                                           float farZ) {
        (void)viewProj;
        (void)eye;
        (void)fovYDeg;
        (void)nearZ;
        (void)farZ;
    }

    /**
     * @brief Bind to an existing native window (SDL_Window*) and create Vulkan device/swapchain.
     * Must be called after the window exists (SDL_WINDOW_VULKAN).
     **/
    virtual void initWithWindow(void *nativeWindow) = 0;

    /**
     * @brief Initialize the renderer without a window or swapchain (headless mode).
     * Creates a GPU device and offscreen render targets; present() becomes a no-op.
     * Rendering goes through Canvas + readback (newImageData / readPixels).
     * @param width Logical viewport width in pixels (must be > 0).
     * @param height Logical viewport height in pixels (must be > 0).
     * @throws eve::Exception when the backend does not support headless init,
     *         or when graphics is already initialized.
     */
    virtual void initHeadless(int width, int height);

    /** @brief True when the renderer was initialized via initHeadless(). */
    virtual bool isHeadless() const { return false; }

    /**
     * @brief Sets the current graphics display viewport dimensions.
     **/
    virtual void setViewportSize(int width, int height, int pixelwidth, int pixelheight) = 0;

    /** @brief Returns the width. */
    int getWidth() const { return width; }
    /** @brief Returns the height. */
    int getHeight() const { return height; }
    /** @brief Returns the pixel width. */
    int getPixelWidth() const { return pixelWidth; }
    /** @brief Returns the pixel height. */
    int getPixelHeight() const { return pixelHeight; }

    /** @brief Returns the current dpi scale. */
    double getCurrentDPIScale() const { return (width > 0) ? double(pixelWidth) / double(width) : 1.0; }
    /** @brief Returns the screen dpi scale. */
    double getScreenDPIScale() const { return getCurrentDPIScale(); }

    /**
     * @brief Returns the authoritative persistent spatial-primitive scene.
     * @return Shared owner used by long-lived script proxies and the renderer.
     * @ownership The Graphics module and returned shared pointer co-own the scene.
     * @thread Mutation is restricted to the graphics owner thread.
     */
    [[nodiscard]] std::shared_ptr<PrimitiveScene> getPrimitiveScene() const noexcept { return primitiveScene_; }

    /** @brief Internal immediate-mode helper used by RenderSystem / Batcher. */
    virtual void drawSolidRect(float x, float y, float w, float h, const Color &color,
                               BlendMode blend = BlendMode::Alpha) = 0;

    /** @brief Rotated solid quad `degrees` clockwise (screen Y-down) around (cx, cy). */
    virtual void drawSolidRectRotated(float cx, float cy, float w, float h, float degrees, const Color& color,
                                      BlendMode blend = BlendMode::Alpha) = 0;

    /** Create RGBA8 texture from CPU pixels (size = width*height*4).
     *  Borrowed handle: Graphics owns the texture (freed at shutdown or via
     *  releaseTexture); callers must not delete it. */
    /** @brief Creates a texture. @ownership Caller deletes unless documented otherwise. */
    virtual Texture *newTexture(int width, int height, const uint8_t *rgba, bool repeatU = false,
                                bool repeatV = false) = 0;

    /** Create RGBA8 texture with explicit sampler / mipmap options.
     *  Borrowed handle: Graphics owns the texture (freed at shutdown or via
     *  releaseTexture); callers must not delete it. */
    /** @brief Creates a texture. @ownership Caller deletes unless documented otherwise. */
    virtual Texture* newTexture(int width, int height, const uint8_t* rgba, const TextureCreateInfo& info) = 0;

    /**
     * @brief Create an RGBA8 cubemap from 6 faces packed as +X,-X,+Y,-Y,+Z,-Z
     * (each faceSize×faceSize, total bytes = faceSize²×4×6). Owned by Graphics.
     */
    virtual Texture *newCubemap(int faceSize, const uint8_t *rgbaFaces) = 0;

    /** @brief Cubemap with GGX specular mips and final diffuse-irradiance mip. */
    /** @ownership Pixels remain caller-owned; result is Graphics-owned.
     * @lifetime Pixels are call-only; result lives until released. */
    /** @brief Creates a cubemap. @ownership Caller deletes unless documented otherwise. */
    virtual Texture *newCubemap(int faceSize, const uint8_t *rgbaFaces,
                                const TextureCreateInfo &info) = 0;

    /**
     * @brief Allocate a linear RGBA16F six-layer staging cubemap for runtime capture.
     * @return Graphics-owned texture, or nullptr when unsupported by the backend.
     * @lifetime The returned texture remains valid until released by Graphics.
     */
    virtual Texture *newHDRCubemap(int faceSize) {
        (void)faceSize;
        return nullptr;
    }

    /**
     * @brief Copy one RGBA16F Canvas into a staging cubemap base-level face.
     * @return True when the GPU copy was submitted.
     * @compatibility Preserves the established backend boolean submission contract.
     */
    virtual bool copyHDRCanvasToCubemapFace(Canvas *source, Texture *cubemap, int face) {
        (void)source;
        (void)cubemap;
        (void)face;
        return false;
    }

    /**
     * @brief Copy consecutive RGBA16F canvases into cubemap base-level faces.
     *
     * Backends may override this to encode all copies in one submission. The
     * default preserves compatibility by dispatching the single-face API.
     * @param sources Array of source canvases, one per destination face.
     * @param faceCount Number of entries in sources; must be between 1 and 6.
     * @param cubemap Destination HDR cubemap.
     * @return True when every requested face copy was submitted.
     * @compatibility Preserves the established backend boolean submission contract.
     */
    virtual bool copyHDRCanvasesToCubemap(Canvas* const* sources, int faceCount, Texture* cubemap) {
        if (!sources || faceCount < 1 || faceCount > 6) return false;
        for (int face = 0; face < faceCount; ++face)
            if (!copyHDRCanvasToCubemapFace(sources[face], cubemap, face)) return false;
        return true;
    }

    /**
     * @brief Generate GGX specular mips and final diffuse irradiance for an HDR cubemap.
     * @compatibility Preserves the established backend boolean submission contract.
     */
    virtual bool filterHDRReflectionCubemap(Texture *cubemap, int sampleCount = 64) {
        (void)cubemap;
        (void)sampleCount;
        return false;
    }

    /** @brief Create texture from ImageData (RGBA8 required for now). */
    virtual Texture *newTexture(image::ImageData *data) = 0;

    /** @brief Create texture from ImageData with sampler / mipmap options. */
    virtual Texture *newTexture(image::ImageData *data, const TextureCreateInfo &info) = 0;

    /**
     * @brief Replace an existing texture's pixels in place (pointer stays stable).
     *
     * The new size must match the texture's current dimensions (mip chain and
     * sampler are kept); callers that need a different size should create a new
     * texture instead. Returns false when the texture is not owned by this
     * backend or the backend does not support in-place updates.
     */
    /** @compatibility Legacy boolean facade; updateTextureRegion is the canonical Result API. */
    /** @brief Updates texture. */
    virtual bool updateTexture(Texture *texture, int width, int height, const uint8_t *rgba) = 0;

    /**
     * @brief Copy a same-device resident RGBA8 buffer into an existing texture.
     * @param texture Borrowed
     * single-mip texture owned by this Graphics backend.
     * @param source Borrowed tightly packed RGBA8 buffer
     * slice; its producer must be complete.
     * @param width Source width, which must match the texture.
     *
     * @param height Source height, which must match the texture.
     * @return Success after the copy is visible to
     * subsequent draws, or Unsupported when the backend cannot import it.
     * @ownership Neither the texture nor
     * native buffer handle is retained.
     * @lifetime The source buffer must remain alive through this synchronous
     * render-thread call.
     * @thread Render-thread affine; the caller must complete writes to source before
     * calling.
     */
    [[nodiscard]] virtual eve::Result<void> updateTextureFromResidentRgba8(Texture*                     texture,
                                                                           const GpuResidentBufferView& source,
                                                                           int width, int height) {
        (void)texture;
        (void)source;
        (void)width;
        (void)height;
        /** @brief Failure. */
        return eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::Unsupported,
                                                                 "Resident texture upload is unavailable",
                                                                 "graphics.updateTextureFromResidentRgba8"));
    }

    /**
     * @brief Upload one tightly packed or row-strided RGBA8 rectangle into mip level zero.
     * @param texture Borrowed texture owned by this Graphics backend.
     * @param x Destination pixel offset from the left edge.
     * @param y Destination pixel offset from the top edge.
     * @param width Rectangle width in pixels.
     * @param height Rectangle height in pixels.
     * @param rgba Owning-external bytes borrowed only for this synchronous call.
     * @param bytesPerRow Source row stride; zero means `width * 4`.
     * @return Success after the upload is visible to subsequent draws, or a diagnostic.
     * @ownership Graphics retains neither `texture` nor `rgba`; it already owns texture storage.
     * @lifetime `texture` and `rgba` must remain valid only for this render-thread call.
     * @remarks Textures with mip chains are rejected because partial mip regeneration is undefined.
     */
    [[nodiscard]] virtual eve::Result<void> updateTextureRegion(Texture* texture, int x, int y, int width, int height,
                                                                std::span<const std::uint8_t> rgba,
                                                                std::size_t                   bytesPerRow = 0) = 0;

    /**
     * @brief Validate then upload multiple independent mip-zero RGBA8 regions as one batch.
     * @param texture Borrowed single-mip texture owned by this Graphics backend.
     * @param regions Borrowed descriptors and source spans, consumed synchronously.
     * @return Success after upload; invalid input causes no mutation. GPU failure may leave a partially updated
     * texture.
     * @ownership Graphics retains neither the texture nor region/source spans.
     * @lifetime All arguments need remain valid only through this render-thread call.
     * @remarks Vulkan reuses one staging allocation of at most 4 MiB with synchronous queue submissions.
     * @cost Proportional to source pixels; large uploads wait once per bounded staging chunk.
     */
    [[nodiscard]] virtual eve::Result<void> updateTextureRegions(Texture*                             texture,
                                                                 std::span<const TextureRegionUpload> regions) = 0;

    /** @brief Set desired sampler state; equal state is a no-op and repeated edits coalesce.
     * @thread Graphics thread, non-reentrant; inputs copied, no callbacks.
     * @details Published before the next consuming draw. Releasing a texture drops pending state.
     * @cost Equal setter is constant-time; changed state checks factory ownership; publication may create a cached
     * sampler and drain in-flight descriptor use once per batch on Vulkan. Keep continuously varying sampler state out
     * of hot loops. */
    virtual void setTextureSampler(Texture *texture, const TextureSampler &sampler) = 0;

    /** @brief Device max supported anisotropy (1 if unsupported). Valid after initWithWindow. */
    virtual float getMaxAnisotropy() const = 0;

    /** @brief Load a path-cached file texture; cache hits return the same resource without I/O or upload.
     * @ownership Graphics owns the returned facade; releaseTexture transfers it to the caller.
     * @lifetime Until explicit release or graphics shutdown. Store the resource instead of loading per frame.
     * @thread Graphics thread, no callbacks. Legacy pointer/exception projection of the resource provider.
     * @cost Cache miss queues a path and may submit one decode; first consumption joins and uploads sequentially.
     * Cache hit performs path lookup only. Reload is explicit through reloadTextureFromFile. */
    Texture *newTextureFromFile(const std::string &filename) override;
    /** @brief Load a ready cached texture through the same file-resource owner as the legacy facade.
     * @param filename Synchronously consumed path.
     * @return Structured failure, or a borrow of the Graphics-owned resident texture.
     * @ownership Graphics owns the result; releaseTexture transfers its facade to the caller.
     * @lifetime Until release or graphics shutdown; reload preserves facade identity.
     * @thread Graphics owner thread; no callbacks.
     * @cost Named load: misses finish decode/upload before returning; resident hits only query the cache.
     * Store the texture for frame loops; successful result size getters never prepare resources. */
    [[nodiscard]] ResultRef<Texture> loadTexture(const std::string &filename) override;
    /** Load a texture from disk with wrap/repeat sampling (for tiling structures).
     *  Non-virtual helper (same pattern as newTextureFromImageData); reads + decodes
     *  via Filesystem/Image then uploads with the requested repeat modes. */
    /** @brief Creates a texture from file repeated. @ownership Caller deletes unless documented otherwise. */
    Texture *newTextureFromFileRepeated(const std::string &filename, bool repeatU, bool repeatV);

    /**
     * @brief Finish CPU decode and GPU upload for outstanding `newTextureFromFile` results.
     * @thread Game/render thread that owns the device.
     * @remarks Called automatically from size queries, 2D flush, and present.
     */
    void ensureFileTexturesReady();

    /** @brief Reload a path-cached texture from disk in place (pointer stable). False if unbound. */
    virtual bool reloadTextureFromFile(const std::string &filename) = 0;

    /**
     * @brief Eagerly releases a texture created by this Graphics.
     *
     * All newTexture* / newCubemap results are borrowed handles: the Graphics
     * backend owns both the CPU facade and the GPU resource, and the handle
     * must not be deleted directly. A successful release frees the GPU
     * resource (after in-flight frames drain), detaches the handle
     * (gpuHandle becomes null) and transfers the CPU facade to the caller,
     * who may then delete it. Renderer-owned fallback textures (white /
     * flat-normal / environment) and resources created by another Graphics
     * are never released here.
     *
     * @param texture Handle returned by a previous create call (may be null).
     * @return true when released; false for null, foreign, internal or
     *         already-released handles.
     */
    virtual bool releaseTexture(Texture *texture) {
        (void)texture;
        return false;
    }

    /** Draw a textured quad (full UV 0..1). texture may be null → solid.
     *  Uses currentShader when set (or per-call override via drawTexturedRectShader). */
    /** @brief Draws textured rect. */
    virtual void drawTexturedRect(Texture* texture, float x, float y, float w, float h, const Color& color) = 0;

    /** @brief Draw with an explicit Shader (nullptr = default textured pipeline). */
    virtual void drawTexturedRectShader(Texture* texture, Shader* shader, float x, float y, float w, float h,
                                        const Color& color) = 0;

    /** @brief Draw a textured sub-rect (atlas / tile UVs). texture may be null → solid. */
    virtual void drawTexturedRectUV(Texture* texture, float x, float y, float w, float h, float u0, float v0, float u1,
                                    float v1, const Color& color) = 0;

    /** @brief UV draw with an explicit Shader (nullptr = default textured pipeline). */
    virtual void drawTexturedRectShaderUV(Texture* texture, Shader* shader, float x, float y, float w, float h,
                                          float u0, float v0, float u1, float v1, const Color& color,
                                          bool rotatedUV = false, BlendMode blend = BlendMode::Alpha) = 0;

    /**
     * @brief UV draw rotated `degrees` clockwise (screen Y-down) around the rect center.
     * texture may be null → solid. Shader nullptr = default textured pipeline.
     */
    virtual void drawTexturedRectShaderUVRotated(Texture* texture, Shader* shader, float cx, float cy, float w, float h,
                                                 float degrees, float u0, float v0, float u1, float v1,
                                                 const Color &color, bool rotatedUV = false,
                                                 BlendMode blend = BlendMode::Alpha) = 0;

    /**
     * @brief Fullscreen/post draw sampling `color` at binding 0 and `depth` at binding 1
     * (hardware D32, .r = Vulkan NDC z). depth may be null → color is bound twice.
     */
    virtual void drawTexturedRectShaderDepth(Texture* color, Texture* depth, Shader* shader, float x, float y, float w,
                                             float h, const Color& tint) = 0;

    /** @brief Post draw with color, depth/history and motion/reactive textures. */
    virtual void drawTexturedRectShaderDepthMotion(Texture* color, Texture* depth, Texture* motion, Shader* shader,
                                                   float x, float y, float w, float h, const Color& tint) = 0;

    /** @brief Post draw with four sampled textures at bindings 0, 1, 2 and 3. */
    virtual void drawTexturedRectShader4(Texture* color, Texture* depth, Texture* motion, Texture* extra,
                                         Shader* shader, float x, float y, float w, float h, const Color& tint) = 0;

    /** @brief Post draw with five sampled textures at bindings 0 through 4. */
    virtual void drawTexturedRectShader5(Texture* color, Texture* depth, Texture* motion, Texture* extra,
                                         Texture* specular, Shader* shader, float x, float y, float w, float h,
                                         const Color &tint) = 0;

    /**
     * @brief Refract the resolved 3D scene color through a displacement texture.
     *
     * The displacement
     * texture stores a signed screen-space offset in red/green and coverage
     * in alpha. Returns false when no
     * resolved scene color is available for the current frame.
     */
    enum class SceneColorDistortionStatus { Queued, Unavailable };

    /** @brief Draws scene color distortion uv rotated. */
    virtual SceneColorDistortionStatus drawSceneColorDistortionUVRotated(Texture* displacement, float cx, float cy,
                                                                         float w, float h, float degrees, float u0,
                                                                         float v0, float u1, float v1,
                                                                         float strengthPixels, float opacity,
        bool rotatedUV = false) {
        return SceneColorDistortionStatus::Unavailable;
    }

    /**
     * @brief Lit 2D draw (albedo + normal map). Uses Lighting2DUBO from setLighting2D.
     * normal may be null → treated as flat (0.5,0.5,1) only if a default normal tex exists.
     */
    virtual void drawTexturedRectLitUV(Texture *albedo, Texture *normal, float x, float y, float w, float h, float u0,
                                       float v0, float u1, float v1, const Color &color,
                                       BlendMode blend = BlendMode::Alpha) = 0;

    /**
     * @brief Lit 2D draw rotated `degrees` clockwise (screen Y-down) around (cx, cy).
     * Fragment tangent frame is rebuilt from screen/UV derivatives so normal maps
     * stay aligned with the rotated albedo.
     */
    virtual void drawTexturedRectLitUVRotated(Texture *albedo, Texture *normal, float cx, float cy, float w, float h,
                                              float degrees, float u0, float v0, float u1, float v1, const Color &color,
                                              BlendMode blend = BlendMode::Alpha) = 0;

    /** @brief Upload per-frame / per-canvas 2D lighting constants for subsequent lit draws. */
    virtual void setLighting2D(const Lighting2DUBO &ubo) = 0;

    /** @brief Pixel-space atlas rect. Caller owns Quad* (not tracked by Graphics). */
    Quad *newQuad(int x, int y, int w, int h);

    /** Upload triangulated mesh from Assimp (pos/normal/uv + indices). Owned by Graphics.
     *  Also captures Assimp morph targets (aiAnimMesh) into Mesh CPU morph data when present. */
    /** @brief Creates a mesh from assimp. @ownership Caller deletes unless documented otherwise. */
    virtual Mesh *newMeshFromAssimp(const ::aiMesh &mesh) = 0;

    /**
     * @brief Like newMeshFromAssimp, but bakes a column-major world transform into positions
     * and transforms normals by the inverse-transpose of the upper 3x3.
     * Required for hierarchical glTF/FBX scenes — raw aiMesh verts are in local space.
     * Callers holding Assimp row-major matrices must convert before calling.
     */
    virtual Mesh* newMeshFromAssimp(const ::aiMesh& mesh, const glm::mat4& worldTransform) = 0;

    /**
     * @brief Upload a triangle mesh from packed CPU arrays. Owned by Graphics.
     * posXYZ required (vertexCount*3). nrmXYZ/uvST may be null (flat normal / zero UV).
     * indices required (indexCount, triangles).
     */
    /** @ownership Arrays remain caller-owned; result is Graphics-owned.
     * @lifetime Arrays are call-only; result lives until released. */
    /** @brief Creates a mesh from arrays. @ownership Caller deletes unless documented otherwise. */
    virtual Mesh *newMeshFromArrays(const float *posXYZ, const float *nrmXYZ, const float *uvST,
                                    int vertexCount, const uint32_t *indices, int indexCount) = 0;
    /** @brief Upload a triangle mesh with an optional packed RGBA color per vertex. */
    virtual Mesh *newMeshFromArraysColored(const float *posXYZ, const float *nrmXYZ, const float *uvST,
                                           const float *colorRGBA, int vertexCount,
                                           const uint32_t *indices, int indexCount) = 0;

    /**
     * @brief Describe a live mesh created by this Graphics backend.
     * @param mesh Borrowed mesh handle returned by this backend.
     * @return Backend layout facts, or empty for an unknown/foreign handle.
     */
    /**
     * @brief Describe a backend mesh without exposing Vulkan/WebGPU headers.
     * @return Descriptor on success, or Unsupported when the backend has no mesh table entry.
     */
    [[nodiscard]] virtual eve::Result<MeshBackendDescriptor> describeMesh(Mesh* mesh) const {
        (void)mesh;
        return eve::Result<MeshBackendDescriptor>::failure(
            eve::Diagnostic::error(eve::DiagnosticCode::Unsupported, "mesh backend descriptor is unavailable", {}, {},
                                   "graphics.mesh.describe"));
    }

    /**
     * @brief In-place update of a mesh's vertex/index data (CPU -> host-visible VBO).
     * Only call when content changes: conversion and upload remain linear in vertex count.
     * Vulkan uses frame-safe ring buffers; WebGPU queues writes into retained buffers. The mesh's
     * buffer is reused while it fits (stable GPU handle) and reallocated when
     * the new size grows. Returns false when unsupported by a backend.
     * posXYZ/nrmXYZ follow newMeshFromArrays layout (uvST may be null);
     * indices/indexCount may be null/0 to keep the mesh's existing indices.
     */
    /** @compatibility Legacy boolean mesh update facade. */
    /** @brief Updates mesh vertices.
     * @cost Linear conversion/upload per changed vertex/index stream; CPU scratch and fitting GPU buffers are reused.
     */
    virtual bool updateMeshVertices(Mesh *mesh, const float *posXYZ, const float *nrmXYZ,
                                    const float *uvST, int vertexCount, const uint32_t *indices,
                                    int indexCount) = 0;

    /** @brief Upload four joint indices and weights per vertex for built-in GPU skinning. */
    /** @compatibility Legacy boolean skinning upload facade. */
    /** @brief Sets the mesh skinning data. */
    virtual bool setMeshSkinningData(Mesh *mesh, const uint16_t *joints4, const float *weights4,
                                     int vertexCount) {
        (void)mesh;
        (void)joints4;
        (void)weights4;
        (void)vertexCount;
        return false;
    }

    /**
     * @brief If mesh morph weights are dirty, bake blended positions and upload to the GPU VBO.
     * Returns true when an upload happened. No-op when no morph data / not dirty / null.
     */
    virtual bool bakeMeshMorph(Mesh *mesh) = 0;

    /**
     * @brief Procedural UV sphere (radius 1, Y-up). Owned by Graphics.
     * slices = longitude divisions, stacks = latitude divisions.
     */
    virtual Mesh *newMeshSphere(int slices = 32, int stacks = 16) = 0;

    /**
     * @brief Procedural Y-up cylinder (radius 1, height 2 centered at origin).
     * slices = longitude divisions; stacks = height bands; caps = include end discs.
     * Owned by Graphics.
     */
    virtual Mesh *newMeshCylinder(int slices = 32, int stacks = 1, bool caps = true) = 0;

    /**
     * @brief Procedural cube (edge length `size`, centered at origin, outward CCW for RH
     * Y-up), with per-face normals and a full 0..1 UV per face. Owned by Graphics.
     */
    Mesh *newMeshCube(float size = 1.f);

    /**
     * @brief Eagerly releases a mesh created by this Graphics.
     *
     * Mirrors releaseTexture: the returned handle is borrowed, a successful
     * release frees the GPU buffers, detaches the handle (gpuHandle becomes
     * null) and transfers the CPU facade to the caller for deletion.
     *
     * @param mesh Handle returned by a previous create call (may be null).
     * @return true when released; false for null, foreign or already-released
     *         handles.
     */
    virtual bool releaseMesh(Mesh *mesh) {
        (void)mesh;
        return false;
    }

    /** @brief Run RenderSystem3D (begin3DFrame + draw visible Renderable3D). */
    virtual void render3D();

    /**
     * @brief Monotonic epoch advanced at the start of each render3D() submission.
     * Materials use this to run virtual-texture streaming at most once per draw wave.
     */
    [[nodiscard]] std::uint64_t mesh3dDrawEpoch() const noexcept { return mesh3dDrawEpoch_; }
    /**
     * @brief Preview-quality 3D pass into an offscreen Canvas (editor viewport):
     * renders visible Renderable3D with `camera` into `canvas`, whose texture
     * can then be shown inside a UI Viewport widget. See RenderSystem3D::renderToCanvas.
     */
    virtual void renderScene3DToCanvas(Canvas *canvas, Camera3D *camera);
    /**
     * @brief Render an offscreen editor preview with directional CSM and per-material shadow flags.
     * @ownership Canvas and camera are borrowed for this call; null arguments draw nothing.
     * @thread Graphics thread only; synchronous, without shadow contributor callbacks.
     * @cost Three extra shadow-map submissions per frame compared with renderScene3DToCanvas.
     * @details Reflective captures keep their separate unshadowed render path. No G-buffer or AO is run.
     */
    void renderScene3DWithShadowsToCanvas(Canvas *canvas, Camera3D *camera);
    /** @brief Sets the directional light. */
    virtual void setDirectionalLight(float dx, float dy, float dz, float r = 1.f, float g = 1.f, float b = 1.f);

    /**
     * @brief Composite this frame's 3D scene color into a rect (screen or active Canvas).
     * Call after render3D(); order vs drawSolidRect / drawTexturedRect is preserved.
     * If never called, present() still blits the 3D scene fullscreen under 2D.
     * RGB is blitted opaque (scene A is linear depth, not transparency).
     */
    virtual void drawScene3DRGBA(float x, float y, float w, float h, float r = 1.f, float g = 1.f, float b = 1.f,
                                 float a = 1.f);
    /** @brief Script-friendly 4-arg form (simplesquirrel does not apply C++ defaults). */
    void drawScene3D(float x, float y, float w, float h) { drawScene3DRGBA(x, y, w, h, 1.f, 1.f, 1.f, 1.f); }

    /** @brief Draw a Canvas color buffer as a textured rect (same batch order as other 2D). */
    virtual void drawCanvasRGBA(Canvas *canvas, float x, float y, float w, float h, float r = 1.f, float g = 1.f,
                                float b = 1.f, float a = 1.f);
    /** @brief Draws a Canvas with opaque white tint (script-friendly defaults). */
    void drawCanvas(Canvas *canvas, float x, float y, float w, float h) {
        drawCanvasRGBA(canvas, x, y, w, h, 1.f, 1.f, 1.f, 1.f);
    }

    /**
     * @brief Backend hooks so the platform-independent render3D() can wrap its work in
     * a GPU validation error scope (used on WebGPU to catch early device errors).
     */
    virtual void pushValidationScope() = 0;
    /** @brief Pops validation scope. */
    virtual void popValidationScope() = 0;

    /**
     * @brief Create a Material asset (shading model + textures + PBR knobs).
     * Caller owns Material*; not tracked by Graphics.
     */
    Material *newMaterial();

    /**
     * @brief Shared compilable 3D render control (features → pass list + GBuffer).
     * Owned by Graphics; valid for the module lifetime.
     */
    RenderControl *getRenderControl();

    /**
     * @brief Depth/normal(/albedo) fill pass for mid/post effects.
     * One-shot submit (like shadow); call before begin3DFrame when enabled.
     * After endGBufferPass, textures are available via getRenderControl()->getGBuffer().
     */
    virtual void beginGBufferPass(int width, int height) = 0;
    /** @brief Queue a GBuffer surface using the currently bound PBR material when present.
     * @param tintA Base-color alpha multiplier for bound PBR materials; legacy RGB packing is unchanged.
     * @param temporal Motion matrices and previous palette copied before returning.
     * @ownership Mesh and texture are borrowed and must outlive queued GPU work.
     * @thread Render-thread only; material parameters are copied at submission, no callbacks.
     */
    virtual void drawMeshGBuffer(Mesh *mesh, const glm::mat4 &mvp, const glm::mat4 &model, float nearZ, float farZ,
                                 Texture *albedo = nullptr, float tintR = 1.f, float tintG = 1.f, float tintB = 1.f,
                                 float motionX = 0.f, float motionY = 0.f, float roughness = 0.45f,
                                 float metallic = 0.f, float tintA = 1.f,
                                 const TemporalSurfaceMotion &temporal = {}, uint16_t decalReceiver = 0,
                                 uint8_t decalLayer = 0) = 0;
    /**
     * @brief GBuffer fill with alpha-cutout discard (card/billboard geometry such as
     * sprite-stack slices): same outputs as drawMeshGBuffer, but transparent
     * texels are discarded so depth/normal follow the silhouette. Bound PBR
     * uses the material cutoff and tintA on Vulkan and WebGPU.
     * @param temporal Motion matrices and previous palette copied before returning.
     * @ownership Mesh and texture are borrowed through GPU completion.
     * @thread Render-thread only; no callbacks.
     */
    virtual void drawMeshGBufferAlpha(Mesh *mesh, const glm::mat4 &mvp, const glm::mat4 &model, float nearZ, float farZ,
                                      Texture *albedo = nullptr, float tintR = 1.f, float tintG = 1.f,
                                      float tintB = 1.f, float motionX = 0.f, float motionY = 0.f,
                                      float roughness = 0.45f, float metallic = 0.f, float tintA = 1.f,
                                      const TemporalSurfaceMotion &temporal = {}, uint16_t decalReceiver = 0,
                                 uint8_t decalLayer = 0) = 0;
    /** @brief Ends g buffer pass. */
    virtual void endGBufferPass() = 0;

    /**
     * @brief Begin a 3D frame: shadow/gbuffer (if pending) then a sampleable scene color
     * pass (color+depth). Leaves the pass open for drawMesh and a following
     * RenderSystem::render (2D). Does not present. flushToSwapchain resolves the
     * scene color (FXAA when "aa" is on) into the swapchain, then draws 2D overlays.
     * Soft-fails (no throw) when the swapchain cannot be acquired yet — check had3DThisFrame().
     */
    virtual void begin3DFrame() = 0;

    /**
     * @brief Open a 3D render pass targeting an offscreen Canvas (color + depth) at
     * the canvas size. Uses setMesh3DViewProj/View/CameraPos/Env as the camera.
     * Draw meshes with drawMeshShader, then call end3DFrameToCanvas(). The
     * canvas texture then holds the rendered scene (e.g. a planar reflection).
     * Unsupported if `canvas` is not an offscreen canvas (screen).
     */
    virtual void begin3DFrameToCanvas(Canvas *canvas) = 0;
    /** @brief Cumulative render-thread diagnostics for offscreen submissions. */
    struct OffscreenWorkStats {
        uint64_t submitted = 0;
        uint64_t completed = 0;
        uint64_t cpuWaits  = 0;
        uint64_t cancelled = 0;
        uint64_t failed    = 0;
    };
    /** @brief Return the last observed completion counters without waiting or polling.
     * @thread Render thread only; values are snapshots, never serialized.
     */
    virtual OffscreenWorkStats getOffscreenWorkStats() const { return offscreenWorkStats_; }
    /** @brief Ends 3 d frame to canvas. */
    virtual void end3DFrameToCanvas() = 0;
    /** @brief Discard an unsubmitted offscreen frame after cancellation or an exception.
     * @thread Render thread only; no callbacks, GPU waits or resource destruction.
     * @ownership Drops recording borrows; previously submitted work is unaffected.
     */
    virtual void abort3DFrameToCanvas() noexcept = 0;

    /**
     * @brief Consume the accumulated GPU duration of newly completed offscreen
     * passes in milliseconds, without waiting. Zero means none available.
     * @thread Render thread only; reading consumes this diagnostics interval.
     */
    virtual float getLastOffscreen3DGpuDurationMs() const { return 0.f; }

    /** viewProj used by subsequent drawMesh (mvp = viewProj * model).
     *  Expect RH + ZO with Vulkan NDC Y (see perspectiveVulkanRH_ZO). */
    /** @brief Sets the mesh 3 d view proj. */
    virtual void setMesh3DViewProj(const glm::mat4 &viewProj) = 0;

    /** @brief Camera view matrix for subsequent drawMesh (view-space depth / CSM select). */
    virtual void setMesh3DView(const glm::mat4 &view) = 0;

    /** @brief Near/far used to pack linear depth into scene color A (SSGI). */
    virtual void setMesh3DClip(float nearZ, float farZ) = 0;

    /**
     * @brief Sampleable 3D color target for the current frame (RGB = lit, A = linear depth).
     * Valid after begin3DFrame until present; nullptr when 3D did not run offscreen.
     */
    virtual Texture *getSceneColorTexture() { return nullptr; }
    /** @brief Sampleable scene linear depth in [0,1], or nullptr when unavailable. */
    virtual Texture* getSceneLinearDepthTexture() { return nullptr; }

    /**
     * @brief Borrow the entity-ID / isolated visibility capture surface when present.
     * @return Null when the backend has no offscreen ID capture path.
     * @ownership Borrowed; Graphics retains ownership for its lifetime.
     * @remarks Layout types live in `GraphicsVisibility.h`.
     */
    [[nodiscard]] virtual IVisibilityCapture* visibilityCapture() noexcept { return nullptr; }

    /**
     * @brief Read a G-buffer attachment back to CPU as RGBA8. name is one of
     * "depth" (RGBA8 linear depth), "normal" (world normal*0.5+0.5), "albedo",
     * "pbrParams", or "emissive" (linear HDR clamped to 0..1 for this RGBA8 preview).
     * Valid only after a G-buffer or entity-ID offscreen pass filled it.
     * Caller owns the returned ImageData*. Returns nullptr when unsupported.
     */
    virtual image::ImageData *readGBufferToImageData(const std::string &attachment) {
        (void)attachment;
        return nullptr;
    }
    /**
     * @brief Read back a DecalLayer attachment ("albedo" | "normal" | "params")
     * to CPU. Renders the pending G-buffer + decal passes in one immediate
     * submit first, so it also works headless (no swapchain). Nullptr when
     * unsupported or no resources.
     */
    virtual image::ImageData *readDecalLayerToImageData(const std::string &attachment) {
        (void)attachment;
        return nullptr;
    }

    /** @brief Draw a mesh using a producer-owned packed resident vertex stream.
     * Stream ABI: 22 float words per vertex: XYZ, normal XYZ, UV, two packed
     * joint words, weights4, color4, tangent4. No skinning is supported here.
     * @ownership Mesh is Graphics-owned; source is borrowed and never retained by this API.
     * @lifetime Producer keeps the native buffer alive until the submitted frame completes.
     * Producer and Graphics must share a device and the graphics submission queue;
     * source must have vertex-buffer usage and sizeBytes denotes total buffer capacity.
     * @thread Render thread, inside an open 3D pass; no callbacks/reentrancy.
     * @return Unsupported on other backends, InvalidArgument on layout/owner errors.
     */
    [[nodiscard]] virtual Result<void> drawMeshResidentVertices(Mesh &mesh, const GpuResidentBufferView &source) {
        (void)mesh;
        (void)source;
        return Result<void>::failure(Diagnostic::error(
            DiagnosticCode::Unsupported, "Resident mesh vertices require Vulkan", "graphics.residentMesh"));
    }

    /** @brief Draw one mesh with model matrix. Requires begin3DFrame() (or an open swapchain pass). */
    virtual void drawMesh(Mesh *mesh, const glm::mat4 &model, Texture *texture, const Color &tint) = 0;

    /** @brief Draw mesh with an explicit Mesh3D Shader (nullptr = default PBR pipeline). */
    virtual void drawMeshShader(Mesh *mesh, const glm::mat4 &model, Texture *texture, const Color &tint,
                                Shader *shader) = 0;

    /** @brief Whether the initialized backend can instance ordinary opaque meshes without bindless textures.
     * @thread Render thread; query only, no callbacks or resource preparation.
     */
    [[nodiscard]] virtual bool supportsMeshInstancing() const { return false; }

    /** @brief Draw a batch of static meshes using the current ordinary material and lighting bindings.
     * @param mesh Graphics-owned mesh, borrowed for this call; skinning is unsupported.
     * @param models Borrowed world matrices, copied synchronously; an empty batch is a validated no-op.
     * @param texture Optional Graphics-owned albedo texture, borrowed for this call; absent selects white.
     * @param tint Shared material tint.
     * @ownership Graphics owns the uploaded snapshot; inputs are never retained.
     * @lifetime Each snapshot survives until its frame-slot fence completes, including subsequent draws/resizes.
     * @thread Render thread, in an open 3D pass; no callbacks or reentrancy.
     * @cost One linear matrix upload and one draw per batch, amortizing material binding over all instances.
     * Storage grows on first use of each frame slot and is reused after its fence.
     * @return Unsupported on other backends or nonordinary material state; InvalidArgument before recording
     * for invalid resources/matrices/range. Recording failures return Failed; fail the frame rather than retry.
     */
    [[nodiscard]] virtual Result<void> drawMeshInstances(Mesh &mesh, std::span<const glm::mat4> models,
                                                         OptionalRef<Texture> texture, const Color &tint) {
        (void)mesh;
        (void)models;
        (void)texture;
        (void)tint;
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::Unsupported,
                                                       "Ordinary mesh instancing is unavailable on this backend",
                                                       "graphics.meshInstances"));
    }

    /** @brief Draw a checked range from a resource shader's immutable instance matrix buffer.
     * @ownership Mesh
     * and Shader remain Graphics-owned; references are borrowed only for this call.
     * @lifetime GPU copies remain
     * alive through submission under Graphics resource ownership.
     * @thread Render thread, inside an open 3D pass;
     * no script callbacks or reentrancy.
     * @param first First matrix record; visible to the vertex shader as
     * gl_InstanceIndex.
     * @param count Number of records; zero is a validated no-op.
     * @return Failure before
     * recording when unsupported, stale, or out of range.
     */
    [[nodiscard]] virtual Result<void> drawMeshShaderInstances(Mesh &mesh, Shader &shader, const glm::mat4 &model,
                                                               const Color &tint, std::uint32_t first,
                                                               std::uint32_t count) {
        (void)mesh;
        (void)shader;
        (void)model;
        (void)tint;
        (void)first;
        (void)count;
        /** @brief Failure. */
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::Unsupported,
                                                       "Custom mesh instancing is unavailable on this backend",
                                                       "graphics.instances"));
    }

    /** @brief Optional normal map for the next drawMesh / drawMeshShader (nullptr = flat). */
    virtual void setMesh3DNormalTexture(Texture *normal) = 0;

    /** @brief Interpret normal texture RG as tangent XY, B as AO and A as smoothness for terrain surfaces. */
    virtual void setMesh3DPackedNormalMask(bool enabled) = 0;

    /** @brief Optional height map for parallax (R channel; nullptr = flat / off). */
    virtual void setMesh3DHeightTexture(Texture *height) = 0;

    /**
     * @brief Configure page-table sampling for the next mesh draw.
     *
     * When enabled, albedo/normal are physical atlases and height is the RGBA8 page table.
     * Disabled preserves ordinary material sampling. Values are copied immediately.
     */
    virtual void setMesh3DVirtualTexture(bool enabled, int pageCountX, int pageCountY, int atlasSlotsX, int atlasSlotsY,
                                         float borderFraction) = 0;

    /**
     * @brief Optional scene hardware depth (G-buffer hwDepth, Vulkan NDC z) bound to
     * mesh3d shader binding 7. X-ray mesh shaders sample it to discard visible
     * (non-occluded) fragments. nullptr falls back to a placeholder.
     */
    virtual void setMesh3DSceneDepth(Texture *depth) = 0;

    /**
     * @brief Optional completed scene-color snapshot for custom mesh shaders.
     *
     * Bound at mesh3d shader binding 18 (WebGPU sampler binding 19). The
     * texture is borrowed and must not be the color attachment currently being
     * written by the active render pass. nullptr automatically samples the
     * most recently completed scene-color slot, or a neutral placeholder when
     * no scene history exists yet.
     */
    virtual void setMesh3DSceneColor(Texture *color) = 0;

    /** @brief Observable result of requesting a same-frame mesh SceneColor snapshot. */
    enum class Mesh3DSceneColorCaptureStatus { ExplicitOverride, Scheduled, Captured, HistoryReuse, Unavailable };

    /**
     * @brief Make opaque scene color available to subsequent refractive mesh draws.
     *
     * Backends may capture immediately or defer the split until command encoding.
     * An explicit texture installed by setMesh3DSceneColor takes precedence. A
     * HistoryReuse is observable quality degradation because it is not same-frame data.
     *
     * @return Capture disposition for the current render frame.
     * @cost One full-resolution GPU color copy per request; amortize over all consumers
     * in a frame by capturing once after opaque rendering, before their draws.
     * @thread Render-thread affine; call immediately before the first refractive draw.
     * @reentrancy Does not invoke scripts or caller callbacks.
     */
    [[nodiscard]] virtual Mesh3DSceneColorCaptureStatus captureMesh3DSceneColor() {
        return Mesh3DSceneColorCaptureStatus::HistoryReuse;
    }

    /** @brief Metallic (0..1) and roughness (0..1) for the next default mesh draw. */
    virtual void setMesh3DMaterial(float metallic, float roughness) = 0;
    /** @brief Copy a validated extended surface for subsequent draws; null resets to legacy shading.
     * @param surface Borrowed snapshot, consumed synchronously on the graphics thread.
     * @return Unsupported when a backend has no extended renderer; reset always succeeds.
     * No pointer to the snapshot is retained; its borrowed textures must outlive queued draws.
     */
    [[nodiscard]] virtual Result<void> setMesh3DPbrSurface(const PbrSurface* surface) {
        if (!surface) return Result<void>::success();
        /** @brief Failure. */
        return Result<void>::failure(Diagnostic::error(
            DiagnosticCode::Unsupported, "extended PBR material rendering is unavailable on this backend"));
    }

    /** @brief Select pipeline state for subsequent mesh draws. */
    virtual void setMesh3DSurface(SurfaceMode mode, BlendMode blend, bool depthWrite, bool doubleSided,
                                  float alphaCutoff, const std::string& alphaTechnique = "cutoff") = 0;

    /**
     * @brief Texture cell bombing for the next default mesh draw (breaks tiling).
     * cellScale: cells per UV unit (typical 2..16). strength: 0=off, 1=full.
     * rotAmount: 0..1 per-cell rotation scale (default 1).
     */
    virtual void setMesh3DTexCellBomb(float cellScale, float strength, float rotAmount = 1.f) = 0;

    /**
     * @brief Parallax occlusion mapping for the next default mesh draw.
     * scale: UV displacement strength (0=off). Typical 0.02..0.08.
     * minLayers / maxLayers: adaptive POM ray-march steps (more when glancing).
     */
    virtual void setMesh3DParallax(float scale, float minLayers = 8.f, float maxLayers = 32.f) = 0;

    /** @brief Set opaque LOD dither coverage for the next default mesh draw. Render-thread only. */
    virtual void setMesh3DLodDither(float weight, bool reverse, bool enabled) = 0;

    /** @brief Per-frame ambient + up to 8 lights packed into Mesh3DUBO. */
    virtual void setMesh3DLighting(const Lighting3DPack &pack) = 0;

    /**
     * @brief Dynamic cloud shadows cast on the ground by the default PBR mesh path.
     * strength 0 disables (no change to rendering). time advances wind drift.
     * Packed into Mesh3DUBO.cloud / cloudWind and consumed by mesh3d shaders.
     */
    virtual void setCloudShadows(float strength, float worldCell, float time, float windSpeed, float windAngle,
                                 float coverage, float detail) = 0;

    /**
     * @brief Enable clustered forward path for subsequent default mesh draws (SSBO light lists).
     * Pass upload.active=false (or empty) to disable and return to the ≤8 UBO path.
     */
    virtual void setMesh3DClusteredLighting(const ClusteredLightingUpload &upload) = 0;

    /**
     * @brief Cheap per-draw toggle for the already-uploaded clustered light
     * table. Unlike setMesh3DClusteredLighting it never re-uploads SSBO data,
     * so the per-frame clustered build happens exactly once per camera.
     */
    virtual void setMesh3DClusteredActive(bool active) = 0;

    /**
     * @brief Sets the screen-space ambient-occlusion strength applied in the
     * forward mesh pass. 0 disables SSAO (default).
     */
    virtual void setMesh3DSSAO(float intensity) = 0;

    /** @brief Directional light for subsequent drawMesh calls (world-space direction toward surface). */
    virtual void setMesh3DLight(const glm::vec3 &dir, const glm::vec3 &color) = 0;

    /** @brief Camera eye used by mesh shaders that need view/rim (stored in Mesh3DUBO). */
    virtual void setMesh3DCameraPos(const glm::vec3 &eye) = 0;

    /**
     * @brief Instanced voxel face rectangles (32-bit packed instances).
     * ao: optional per-instance ambient-occlusion words (2 bits per corner,
     * 0..3, shader corner order); null → full bright.
     * faceDir: "posX"|"negX"|"posY"|"negY"|"posZ"|"negZ" (also "+x"/"-x"/…).
     * Requires begin3DFrame(); uses viewProj from setMesh3DViewProj.
     * atlas may be null → white; tilesPerRow subdivides atlas for texture indices.
     */
    virtual void drawVoxelFaceInstances(const uint32_t* packed, int count, float originX, float originY, float originZ,
                                        const std::string& faceDir, Texture* atlas, int tilesPerRow = 16,
                                        const uint32_t *ao = nullptr) = 0;

    /**
     * @brief True when the backend can render the screen-space decal layer
     * (box-projected decals writing albedo/normal/params targets that
     * mesh3d.frag samples before lighting). Vulkan uses SPIR-V and WebGPU uses
     * the native WGSL decal pipeline.
     */
    virtual bool supportsDecal() const { return true; }

    /**
     * @brief Open the decal pass (reads G-buffer hwDepth + normal, writes the
     * screen-space DecalLayer targets). Call after endGBufferPass and before
     * begin3DFrame; draws are queued by drawDecal and recorded into the frame's
     * command buffer together with the swapchain pass.
     */
    virtual void beginDecalPass(int width, int height) = 0;

    /** @brief Per-frame camera constants for the decal pass (world-space
     * reconstruction from the G-buffer depth). Call once per pass. */
    virtual void setDecalCamera(const glm::mat4 &viewProj, float nearZ, float farZ) = 0;

    /**
     * @brief Queue one box-projected decal draw. `model` maps the unit decal
     * box ([-0.5, 0.5]^3, +Z = decal forward) into world space; `uvRect`
     * selects the atlas region [x, y, w, h]; `fade` scales the coverage
     * (lifetime fade in/out); `normalStrength` / `roughnessStrength` /
     * `metalStrength` / `emissiveStrength` gate the per-channel blend in
     * mesh3d.frag.
     * @param blendMode 0 = premultiplied over, 1 = additive (emissive).
     * @param projectionMode 0 = planar, 1 = local triplanar, 2 = spherical, 3 = world-aligned triplanar.
     * @param blendSharpness Triplanar normal-weight exponent (ignored when planar).
     * @param parallaxScale POM depth in normalized decal UV units; zero disables POM.
     * @param parallaxMinLayers Minimum POM samples at a perpendicular view.
     * @param parallaxMaxLayers Maximum POM samples at a grazing view.
     * @param edgeFadeWidth Normalized projection-volume edge feather in [0, 0.49].
     */
    virtual void drawDecal(const glm::mat4 &model, Texture *albedo, Texture *normal,
                           Texture *params, const float uvRect[4], float fade,
                           float normalStrength, float roughnessStrength, float metalStrength,
                           float emissiveStrength, int blendMode = 0, int projectionMode = 0,
                           float blendSharpness = 4.f, float parallaxScale = 0.f,
                           float parallaxMinLayers = 8.f, float parallaxMaxLayers = 24.f,
                           float edgeFadeWidth = 0.06f, uint16_t decalReceiver = 0,
                           uint8_t decalLayerMask = kAllDecalReceiverLayers, Mesh* patch = nullptr,
                           Mesh* poseSource = nullptr) = 0;
    /** @brief Ends decal pass. */
    virtual void endDecalPass() = 0;

    /**
     * @brief Specular IBL environment for subsequent default mesh draws.
     * cube must be from newCubemap (or nullptr → black / intensity 0).
     * intensity is packed into Mesh3DUBO lightColor.w.
     */
    virtual void setMesh3DEnv(Texture *cube, float intensity) = 0;
    /** @brief Box projection bounds for the active environment; zero extent disables it. */
    virtual void setMesh3DEnvProbe(const glm::vec3 &center, const glm::vec3 &extent) = 0;
    /** @brief Upload the two dominant local reflection probes for subsequent mesh draws. */
    virtual void setMesh3DReflectionProbes(const ReflectionProbeUpload &upload) = 0;
    /** @brief Final display mapping; None preserves linear color, Aces uses the fitted curve, and Filmic uses
     * Rec.709/AP1. */
    enum class SceneToneMapping { None, Aces, Filmic };
    /** @brief Requested swapchain present preference. */
    enum class DisplayOutputMode { Sdr, Auto, Hdr10, ScRgb };
    /** @brief Color space actually selected for the live swapchain. */
    enum class DisplayColorSpace { Sdr, ScRgb, Hdr10 };
    /** @brief Surface present formats the current device/window can offer. */
    struct DisplayOutputSupport {
        bool sdr = true;
        bool hdr10 = false;
        bool scRgb = false;
    };
    /** @brief Set final scene display mapping on the graphics/render thread.
     * @details Graphics owns the value
     * until destruction. No input references or callbacks
     * are retained. This affects scene presentation, not
     * linear HDR offscreen textures.
     * Unsupported backends reject the change and retain their previous mode.
     * @return Success, InvalidArgument,
     * or Unsupported without partial mutation.
     */
    [[nodiscard]] virtual Result<void> setSceneToneMapping(SceneToneMapping mode);
    /** @brief Return the current final display mapping; graphics/render thread only. */
    virtual SceneToneMapping getSceneToneMapping() const { return SceneToneMapping::Aces; }
    /**
     * @brief Request a present color space on the graphics/render thread.
     * @details Stores the preference and dirties the swapchain. Auto selects
     * HDR10, then scRGB, then SDR. Strict Hdr10/ScRgb still soft-fall back to
     * SDR when the surface cannot offer that pair; inspect
     * `getActiveDisplayColorSpace()` / `isDisplayHdrActive()` after present
     * rebuild. WebGPU currently accepts only Sdr/Auto (always SDR).
     * @return Success, InvalidArgument, or Unsupported without partial mutation.
     */
    [[nodiscard]] virtual Result<void> setDisplayOutputMode(DisplayOutputMode mode);
    /** @brief Return the requested present preference. */
    virtual DisplayOutputMode getDisplayOutputMode() const;
    /**
     * @brief Set paper-white and peak luminance used by HDR present encoding.
     * @param paperWhiteNits Display-referred luminance of UI/SDR white (80-400).
     * @param peakNits Maximum highlight luminance (max(paperWhite,200)-10000).
     * @return Success or InvalidArgument; values are clamped into range.
     */
    [[nodiscard]] virtual Result<void> setDisplayHdrCalibration(float paperWhiteNits, float peakNits);
    /** @brief Paper-white luminance in nits for HDR present encoding. */
    virtual float getDisplayPaperWhiteNits() const;
    /** @brief Peak luminance in nits for HDR present encoding. */
    virtual float getDisplayPeakNits() const;
    /** @brief Color space of the live swapchain after the last rebuild. */
    virtual DisplayColorSpace getActiveDisplayColorSpace() const;
    /** @brief True when the live swapchain is scRGB or HDR10. */
    virtual bool isDisplayHdrActive() const;
    /**
     * @brief Query which present formats the current surface can offer.
     * @details Requires an initialized windowed backend with a live surface.
     * Headless and unsupported backends return only `sdr=true`.
     */
    [[nodiscard]] virtual Result<DisplayOutputSupport> queryDisplayOutputSupport() const;
    /** @brief Set cosine-fourth photographic vignette intensity in [0,1].
     * @details Render-thread setting owned by Graphics until destruction; no references or callbacks retained.
     * Applies to final HDR scene presentation before tone mapping, not linear captures. Zero disables it.
     * @return Success, InvalidArgument or Unsupported without changing the previous value. */
    [[nodiscard]] virtual Result<void> setScenePhotographicVignette(float intensity);
    /** @brief Return photographic vignette intensity; render thread only. */
    virtual float getScenePhotographicVignette() const { return 0; }
    /** @brief Set linear exposure multiplier used by the final scene tone-map resolve. */
    virtual void setSceneExposure(float exposure) = 0;
    /** @brief Current linear manual exposure multiplier. */
    virtual float getSceneExposure() const = 0;
    /** @brief Set a non-negative linear RGB multiplier applied during final HDR exposure. */
    virtual void setSceneColorFilter(const RgbF& color) = 0;
    /** @brief Current linear RGB multiplier applied during final HDR exposure. */
    [[nodiscard]] virtual RgbF getSceneColorFilter() const = 0;
    /** @brief Set pre-tonemap HDR lift, inverse-gamma and gain coefficients. */
    virtual void setSceneLiftGammaGain(const RgbF& lift, const RgbF& inverseGamma, const RgbF& gain) = 0;
    /** @brief Current pre-tonemap lift coefficients. */
    [[nodiscard]] virtual RgbF getSceneLift() const = 0;
    /** @brief Current pre-tonemap inverse-gamma coefficients. */
    [[nodiscard]] virtual RgbF getSceneInverseGamma() const = 0;
    /** @brief Current pre-tonemap gain coefficients. */
    [[nodiscard]] virtual RgbF getSceneGain() const = 0;
    /** @brief Set final-composite vignette and radial lens distortion strengths in [0,1]. */
    virtual void setSceneTransitionFx(float vignette, float vignetteSmoothness, float lensDistortion,
                                      float lensScale) = 0;
    /** @brief Return the final-composite vignette strength. */
    virtual float getSceneTransitionVignette() const = 0;
    /** @brief Return the final-composite vignette smoothness. */
    virtual float getSceneTransitionVignetteSmoothness() const = 0;
    /** @brief Return the final-composite radial lens-distortion strength. */
    virtual float getSceneTransitionLensDistortion() const = 0;
    /** @brief Return the final-composite lens scaling factor. */
    virtual float getSceneTransitionLensScale() const = 0;
    /** @brief Configure log-average scene auto exposure and its EV clamp range. */
    virtual void setSceneAutoExposure(bool enabled, float minEV, float maxEV) = 0;
    /** @brief Whether automatic exposure is active. */
    virtual bool getSceneAutoExposure() const = 0;
    /** @brief Minimum automatic exposure EV. */
    virtual float getSceneAutoExposureMinEV() const = 0;
    /** @brief Maximum automatic exposure EV. */
    virtual float getSceneAutoExposureMaxEV() const = 0;
    /** @brief Configure final HDR bloom intensity and linear threshold. */
    virtual void setSceneBloom(float intensity, float threshold) = 0;
    /** @brief Current final-scene bloom intensity. */
    virtual float getSceneBloomIntensity() const = 0;
    /** @brief Current linear HDR bloom threshold. */
    virtual float getSceneBloomThreshold() const = 0;
    /**
     * @brief Configure final-scene Gaussian depth-of-field.
     * @param focusDistance View-space focus plane.
     * @param maxBlurPx Max blur radius in texels; <= 0 disables.
     * @param focusRange Distance from focus where blur reaches the max.
     * @param nearZ Camera near clip used to linearize hardware depth.
     * @param farZ Camera far clip used to linearize hardware depth.
     */
    virtual void setSceneDepthOfField(float focusDistance, float maxBlurPx, float focusRange,
                                      float nearZ, float farZ) = 0;
    /** @brief Returns the scene dof focus distance. */
    virtual float getSceneDofFocusDistance() const = 0;
    /** @brief Returns the scene dof max blur. */
    virtual float getSceneDofMaxBlur() const = 0;
    /** @brief Returns the scene dof focus range. */
    virtual float getSceneDofFocusRange() const = 0;
    /** @brief Returns the scene dof near z. */
    virtual float getSceneDofNearZ() const = 0;
    /** @brief Returns the scene dof far z. */
    virtual float getSceneDofFarZ() const = 0;

    /** @brief Upload CSM constants for subsequent default mesh draws (active=false disables). */
    virtual void setMesh3DShadows(const ShadowUpload &upload) = 0;

    /** @brief Per-draw: when false, shadow sampling is forced off for the next mesh draw. */
    virtual void setMesh3DShadowReceive(bool receive) = 0;

    /**
     * @brief Limit GPU skinning to the strongest one, two or four vertex influences.
     * @param count Influence count; Auto and Bone4 resolve to Four before this call.
     * @thread Render-thread state consumed by subsequent mesh draws.
     */
    virtual void setMesh3DSkinInfluenceLimit(SkinInfluenceLimit count) = 0;

    /**
     * @brief Depth-only shadow pass for one cascade layer (0..2). Draws are recorded
     * into the next begin3DFrame command buffer (ping-pong map per frame slot).
     * Call before begin3DFrame.
     */
    virtual void beginShadowPass(int cascadeIndex) = 0;
    /** @brief Queue an opaque shadow caster. @param mesh Borrowed for this frame. @param lightMVP Light transform.
     * @param doubleSided True disables face culling; false culls back faces. */
    virtual void drawMeshShadow(Mesh *mesh, const glm::mat4 &lightMVP, bool doubleSided = true) = 0;
    /**
     * @brief Shadow pass draw with alpha-cutout discard (card/billboard geometry such
     * as sprite-stack slices): transparent texels of `albedo` are discarded so
     * the slice casts a silhouette shadow instead of a solid quad. Requires an
     * active shadow pass (beginShadowPass).
     * @param doubleSided True disables face culling; false culls back faces.
     */
    virtual void drawMeshShadowAlpha(Mesh* mesh, const glm::mat4& lightMVP, Texture* albedo = nullptr,
                                     bool doubleSided = true, float lodWeight = 1.f,
                                     bool lodFadeReverse = false, bool lodDither = false) = 0;
    /** @brief Ends shadow pass. */
    virtual void endShadowPass() = 0;

    /** @brief True after begin3DFrame until present completes. */
    bool consumeFrameHad3D() {
        bool v = frameHad3D;
        return v;
    }
    /** @brief Had 3 d this frame. */
    bool had3DThisFrame() const { return frameHad3D; }

    /** @brief Returns the background color. */
    Color getBackgroundColor() const { return backgroundColor; }
    /** @brief Sets the background color. */
    void setBackgroundColor(const Color &c) { backgroundColor = c; }

    /**
     * @brief When true, each present copies the swapchain to a CPU buffer for getPixel/newImageData.
     * Default false — full-frame readback is expensive; enable only for tests / tools.
     */
    virtual void setScreenReadbackEnabled(bool enabled) { screenReadbackEnabled = enabled; }
    /** @brief True when screen readback enabled. */
    bool isScreenReadbackEnabled() const { return screenReadbackEnabled; }

    /**
     * @brief Save the last presented frame to a PNG at @p path. Enables screen readback
     * if needed. Returns false if no presented frame is available or encoding fails.
     */
    bool saveFramePng(const std::string &path);

    /**
     * @brief Queue an asynchronous readback of the current frame to a PNG file.
     * @return True when the readback was queued (WebGPU browser backend); poll
     *         frameReadbackStatus() for completion. Default false elsewhere.
     */
    virtual bool beginFrameReadback(const std::string &path) {
        (void)path;
        return false;
    }
    /** @brief Async readback state: 0=idle, 1=pending, 2=done, 3=failed. */
    virtual int frameReadbackStatus() const { return 0; }

    /**
     * @brief Prefer uncapped present (IMMEDIATE/MAILBOX) when false, vsync (MAILBOX/FIFO)
     * when true. Takes effect on the next swapchain recreate.
     */
    virtual void setVSync(bool enabled) { vsyncEnabled = enabled; }
    /** @brief True when v sync. */
    bool isVSync() const { return vsyncEnabled; }
    /** @brief Sets the v sync count. */
    void setVSyncCount(int count) override { presentationVSyncCount_=count;setVSync(count!=0); }
    /** @brief Returns the v sync count. */
    int getVSyncCount() const noexcept override{return presentationVSyncCount_;}

    /**
     * @brief Hardware MSAA sample count for the 3D scene color pass (0 disables, then
     * 2/4/8 are used when the device supports them). 0 or 1 mean no MSAA.
     * Takes effect on the next begin3DFrame.
     */
    virtual void setMsaaSamples(int samples) { msaaSamples = samples > 0 ? samples : 0; }
    /** @brief Returns the msaa samples. */
    virtual int getMsaaSamples() const { return msaaSamples; }

    /** @brief Pause/resume presenting (mobile background/foreground, desktop minimize/restore). */
    void setActive(bool active) override {
        // Only dirty on inactive→active. Cocoa can re-post SHOWN/RESTORED during
        // resize event pumps; marking dirty every time recreates the swapchain
        // every frame (MoltenVK Suboptimal thrash) and leaves SpatialAA on its
        // first-frame clear forever.
        if (active && !graphicsActive) markSwapchainDirty();
        graphicsActive = active;
    }
    /** @brief True when active. */
    bool isActive() const { return graphicsActive; }

    /** @brief Request swapchain recreation on next present/begin3DFrame. */
    virtual void markSwapchainDirty() {}

    /**
     * @brief Request recreation of the platform render surface on the next frame
     * (Android background/foreground destroys the native window). Safe to call
     * from a non-render thread; the actual work happens on the render thread.
     */
    void requestSurfaceRecreate() override {}

    /**
     * @brief Called by the Window module when the native window backing the render
     * surface is destroyed (window close / recreation). Backends that keep a
     * platform surface tied to the native window must drop it here so the next
     * initWithWindow() rebuilds it against a fresh window — even when SDL hands
     * back the same pointer for the recreated window.
     *
     * The present overlay is bound to the destroyed window, so it is also
     * dropped here: a stale ImGui callback would otherwise keep drawing into
     * later presents of unrelated windows. Registered window-destroyed
     * callbacks (e.g. the UI backend's ImGui teardown) fire first so they can
     * release their ImGui context while the surface is still valid.
     */
    virtual void onNativeWindowDestroyed() {
        for (auto &cb : windowDestroyedCallbacks_) cb.first(cb.second);
        windowDestroyedCallbacks_.clear();
        /** @brief Clears present overlay. */
        clearPresentOverlay();
    }

    /** @brief Drop the present overlay callback (window gone; re-register on UI init). */
    void clearPresentOverlay() {
        presentOverlayFn_ = nullptr;
        presentOverlayUser_ = nullptr;
    }

    /**
     * @brief Register a callback invoked when the native window is destroyed.
     * Used by the UI backend to tear down its ImGui context; callbacks are
     * cleared (and invoked) on onNativeWindowDestroyed().
     */
    using WindowDestroyedCallback = void (*)(void *userdata);
    /** @brief Adds window destroyed callback. */
    void addWindowDestroyedCallback(WindowDestroyedCallback cb, void *userdata) {
        windowDestroyedCallbacks_.emplace_back(cb, userdata);
    }

    /**
     * @brief Optional overlay drawn inside the swapchain render pass (before end).
     * Used by declarative UI (ImGui). `commandBuffer` is a VkCommandBuffer as void*.
     * Called with `commandBuffer == nullptr` as a probe: return true only when
     * this frame has overlay draw data, so the backend can skip an empty UI pass.
     */
    using PresentOverlayFn = bool (*)(void *userdata, void *commandBuffer);
    /** @brief Sets the present overlay. */
    void setPresentOverlay(PresentOverlayFn fn, void *userdata) {
        presentOverlayFn_ = fn;
        presentOverlayUser_ = userdata;
    }
    /** @brief Returns the present overlay. */
    PresentOverlayFn getPresentOverlay() const { return presentOverlayFn_; }
    /** @brief Returns the present overlay user. */
    void *getPresentOverlayUser() const { return presentOverlayUser_; }

    /**
     * @brief Build a GPU font (glyph atlas texture) from decoded font data.
     * Rasterizes `charset` (UTF-8, default: printable ASCII) up front;
     * Codepoints outside it still advance in drawText() but aren't drawn.
     * Caller owns Font* (not tracked by Graphics — unlike newTexture /
     * newMesh / newShader handles, which Graphics owns).
     */
    /** @brief Creates a font with Font::defaultCharset(). @ownership Caller deletes. */
    Font* newFont(font::FontData* data);
    /** @brief Creates a font with an explicit charset. @ownership Caller deletes. */
    Font* newFont(font::FontData* data, std::string charset) override;

    /** @brief Optional shared font used by legacy consumers; nullptr = none set. */
    virtual void setFont(Font *font) { currentFont = font; }
    /** @brief Returns the font. */
    Font *getFont() const { return currentFont; }

    /**
     * @brief Draw UTF-8 text with the font selected by setFont().
     * @param text Borrowed UTF-8 text, retained only for this call.
     * @param x Left edge in the current canvas coordinate space.
     * @param y Top edge in the current canvas coordinate space.
     * @param color Glyph tint and opacity.
     * @param scale Uniform text scale; `1` uses the decoded font pixel size.
     * @throws eve::Exception if no current font has been selected.
     * @note Render-thread only. The call is synchronous and invokes no callbacks.
     */
    virtual void print(const std::string& text, float x, float y, const Color& color = Color(1.f, 1.f, 1.f, 1.f),
                       float scale = 1.f);

    /**
     * @brief Draw UTF-8 text with an explicitly supplied GPU font.
     * @param font Borrowed non-null font created by this Graphics instance; it is
     * retained only for this call and must remain valid until the call returns.
     * @param text Borrowed UTF-8 text, retained only for this call.
     * @param x Left edge in the current canvas coordinate space.
     * @param y Top edge in the current canvas coordinate space.
     * @param color Glyph tint and opacity.
     * @param scale Uniform text scale; `1` uses the decoded font pixel size.
     * @throws eve::Exception if `font` is nullptr.
     * @note Render-thread only. The call is synchronous and does not invoke callbacks.
     */
    virtual void drawText(Font *font, const std::string &text, float x, float y,
                          const Color &color = Color(1.f, 1.f, 1.f, 1.f), float scale = 1.f);

    /**
     * @brief Script-friendly UTF-8 text drawing overload using RGBA components.
     * @param font Borrowed non-null font created by this Graphics instance; valid
     * for the duration of the call.
     * @param text UTF-8 text to draw.
     * @param x Left edge in the current canvas coordinate space.
     * @param y Top edge in the current canvas coordinate space.
     * @param r Red color component.
     * @param g Green color component.
     * @param b Blue color component.
     * @param a Alpha color component.
     * @param scale Uniform text scale.
     * @throws eve::Exception if `font` is nullptr.
     * @note Render-thread only. The call retains no arguments and invokes no callbacks.
     */
    void drawTextRGBA(Font* font, const std::string& text, float x, float y, float r, float g, float b, float a,
                      float scale = 1.f) {
        /** @brief Draws text. */
        drawText(font, text, x, y, Color(r, g, b, a), scale);
    }

    /**
     * @brief Script-friendly stateful print overload using RGBA components.
     * @param text UTF-8 text to draw.
     * @param x Left edge in the current canvas coordinate space.
     * @param y Top edge in the current canvas coordinate space.
     * @param r Red color component.
     * @param g Green color component.
     * @param b Blue color component.
     * @param a Alpha color component.
     * @param scale Uniform text scale.
     * @throws eve::Exception if no current font has been selected.
     * @note Render-thread only. The call retains no arguments and invokes no callbacks.
     */
    void printRGBA(const std::string& text, float x, float y, float r, float g, float b, float a, float scale = 1.f) {
        /** @brief Print. */
        print(text, x, y, Color(r, g, b, a), scale);
    }

    /** @brief Sets the shader. */
    virtual void setShader(Shader *shader);
    /** @brief Sets the shader. */
    virtual void setShader();

    /** @brief Returns the shader. */
    Shader *getShader() const { return currentShader; }

    /**
     * @brief Create a custom 2D shader from SPIR-V words (vert + frag).
     * Owned by Graphics. Vertex stage may be empty → uses the default textured vertex shader.
     */
    virtual Shader *newShaderFromSpv(const std::vector<uint32_t> &vertSpv,
                                    const std::vector<uint32_t> &fragSpv) = 0;

    /** @brief Load SPIR-V from files via Filesystem (empty vertPath → default textured vert). */
    virtual Shader *newShaderFromSpvFile(const std::string &vertPath, const std::string &fragPath) = 0;
    /** @brief Creates a shader from spv file. @ownership Caller deletes unless documented otherwise. */
    Shader *newShaderFromSpvFile(const std::string &fragPath) {
        /** @brief Creates a shader from spv file. @ownership Caller deletes unless documented otherwise. */
        return newShaderFromSpvFile(std::string(), fragPath);
    }

    /**
     * @brief Compile GLSL source with the engine's build-time GLSL compiler. Empty vertGlsl → default textured
     * vert. Windows builds link the Vulkan SDK's shaderc archive; hosts without it fall back to an external
     * `glslc` on PATH. Throws if compilation fails.
     */
    virtual Shader *newShader(const std::string &vertGlsl, const std::string &fragGlsl) = 0;
    /** @brief Creates a shader. @ownership Caller deletes unless documented otherwise. */
    Shader *newShader(const std::string &fragGlsl) { return newShader(std::string(), fragGlsl); }

    /**
     * @brief Create a 2D custom shader from WGSL source (WebGPU backend).
     * Empty vert → default textured vertex shader. The fragment WGSL declares
     * the shared 2D bindings (color texture 0, depth texture 1, sampler 2,
     * depth sampler 3, Externals UBO 4) and vs_main/fs_main entry points.
     * Vulkan throws (uses SPIR-V via newShaderFromSpv).
     */
    /** @ownership Result is Graphics-owned.
     * @lifetime Sources are call-only; result lives until released. */
    /** @brief Creates a shader from wgsl. @ownership Caller deletes unless documented otherwise. */
    virtual Shader *newShaderFromWgsl(const std::string &vertWgsl,
                                      const std::string &fragWgsl) = 0;

    /**
     * @brief Transactionally replace an existing shader with SPIR-V stages.
     * @param shader Stable graphics-owned shader facade to update.
     * @param vertSpv Vertex stage words; empty selects the backend default for the shader kind.
     * @param fragSpv Fragment stage words; must contain valid SPIR-V.
     * @return Success only after every replacement pipeline has been created and published.
     * @throws Nothing. Backend and validation failures are returned as structured diagnostics.
     * @note Main/render-thread only and not reentrant. On failure the shader, its uniforms, and all
     *       renderable/material references remain bound to the last successfully published pipeline.
     * @lifetime `shader` remains owned by this Graphics instance and keeps the same address.
     */
    [[nodiscard]] virtual Result<void> replaceShaderFromSpv(Shader& shader, const std::vector<uint32_t>& vertSpv,
        const std::vector<uint32_t> &fragSpv) = 0;

    /**
     * @brief Replace a mesh program and its immutable set-1 resources atomically.
     * @param shader Existing
     * shader owned by this Graphics; borrowed for this call.
     * @param vertSpv Vertex words; empty retains the
     * built-in mesh vertex ABI.
     * @param fragSpv Fragment words using set 0 Frame/albedo and declared set 1
     * inputs.
     * @param resources Borrowed image/constant bytes, copied before returning.
     * @return Success
     * after publication; failures preserve the old program/resources.
     * @ownership Graphics owns the shader and
     * its resources; releaseShader or Graphics
     * destruction drains in-flight use before releasing them. Inputs
     * are never retained.
     * @note Render-thread only, outside submission, not reentrant; invokes no callbacks.

     * * Unsupported backends or missing validation providers return Unsupported unchanged.
     */
    [[nodiscard]] virtual Result<void> replaceMeshShaderResources(Shader &shader, const std::vector<uint32_t> &vertSpv,
                                                                  const std::vector<uint32_t> &fragSpv,
                                                                  const ShaderResourceInputs  &resources);

    /**
     * @brief Transactionally replace an existing shader with WGSL stages.
     * @param shader Stable graphics-owned shader facade to update.
     * @param vertWgsl Vertex source; empty selects the backend default for the shader kind.
     * @param fragWgsl Fragment source; must not be empty.
     * @return Success only after every replacement pipeline has been created and published.
     * @throws Nothing. Backend and validation failures are returned as structured diagnostics.
     * @note Main/render-thread only and not reentrant. Vulkan reports Unsupported without mutation.
     * @lifetime `shader` remains owned by this Graphics instance and keeps the same address.
     */
    [[nodiscard]] virtual Result<void> replaceShaderFromWgsl(Shader& shader, const std::string& vertWgsl,
                                                             const std::string& fragWgsl) = 0;

    /**
     * @brief Compile GLSL and transactionally replace an existing shader.
     * @param shader Stable graphics-owned shader facade to update.
     * @param vertGlsl Vertex source; empty selects the backend default for the shader kind.
     * @param fragGlsl Fragment source; must not be empty.
     * @return Structured compile/pipeline result; failure preserves the last-good pipeline.
     * @throws Nothing. Compiler output is carried by the returned diagnostic.
     * @note Main/render-thread only and not reentrant. Runtime GLSL compilation is a Vulkan
     *       development capability and may report Unsupported on a platform/backend.
     * @lifetime `shader` remains owned by this Graphics instance and keeps the same address.
     */
    [[nodiscard]] virtual Result<void> replaceShaderFromGlsl(
        Shader &shader, const std::string &vertGlsl, const std::string &fragGlsl) = 0;

    /**
     * @brief Create a Mesh3D custom shader (MeshVertex + Frame UBO + albedo).
     * Empty vert → default mesh3d.vert. Owned by Graphics.
     */
    virtual Shader *newMeshShaderFromSpv(const std::vector<uint32_t> &vertSpv,
                                         const std::vector<uint32_t> &fragSpv) = 0;
    /**
     * @brief Create a Mesh3D custom shader from WGSL source (WebGPU backend).
     * The WGSL must declare the engine's Frame UBO (group 0 binding 0) and the
     * shared mesh3d bindings (albedo 1, normal 2, env 3, shadow UBO 4,
     * shadow depth 5, height 6, main sampler 7, shadow compare sampler 8,
     * scene depth 9). Vulkan throws (uses SPIR-V via newMeshShaderFromSpv).
     */
    virtual Shader *newMeshShaderFromWgsl(const std::string &vertWgsl,
                                          const std::string &fragWgsl) = 0;
    /** @brief Creates a mesh shader. @ownership Caller deletes unless documented otherwise. */
    virtual Shader *newMeshShader(const std::string &vertGlsl, const std::string &fragGlsl) = 0;
    /**
     * @brief Prepare a custom mesh shader's blend, depth and culling state.
     * @return Success, Unsupported, or a structured validation failure.
     * @note Render thread only, before submission. Shader ownership is unchanged.
     * Failure preserves existing pipelines. Does not invoke callbacks.
     */
    [[nodiscard]] virtual eve::Result<void> configureMeshShaderSurface(Shader &, BlendMode, bool, bool) {
        return eve::Result<void>::failure(
            /** @brief Error. */
            eve::Diagnostic::error(eve::DiagnosticCode::Unsupported, "Custom mesh surface state is unavailable"));
    }
    /**
     * @brief Transactionally configure an owned ordinary mesh shader's raster state.
     * @param shader
     * Graphics-owned shader; borrowed synchronously, ownership unchanged.
     * @param state Value snapshot copied on
     * success; never retained by reference.
     * @return Success, Unsupported, or a validation/build failure leaving
     * prior state intact.
     * @details Render thread only, outside submission. Does not invoke callbacks. State

     * * survives program/resource replacement and render-target recreation until shader release.
     */
    [[nodiscard]] virtual eve::Result<void> configureMeshShaderRaster(Shader                      &shader,
                                                                      const MeshShaderRasterState &state) {
        /** @brief Failure. */
        return eve::Result<void>::failure(
            /** @brief Error. */
            eve::Diagnostic::error(eve::DiagnosticCode::Unsupported, "Custom mesh raster state is unavailable"));
    }
    /**
     * @brief Creates a Mesh3D shader from separate vertex and fragment GLSL sources.
     * @param vertGlsl Vertex shader source.
     * @param fragGlsl Fragment shader source.
     * @return A graphics-owned shader, or nullptr when compilation fails.
     */
    Shader *newMeshShaderVF(const std::string &vertGlsl, const std::string &fragGlsl) {
        /** @brief Creates a mesh shader. @ownership Caller deletes unless documented otherwise. */
        return newMeshShader(vertGlsl, fragGlsl);
    }
    /** @ownership Result is Graphics-owned. @lifetime Source is call-only; result lives until released. */
    /** @brief Creates a mesh shader. @ownership Caller deletes unless documented otherwise. */
    Shader *newMeshShader(const std::string &fragGlsl) {
        /** @brief Creates a mesh shader. @ownership Caller deletes unless documented otherwise. */
        return newMeshShader(std::string(), fragGlsl);
    }

    /**
     * @brief Hair/fur card shader (alpha blend + Kajiya-Kay). Empty vert → mesh3d_hair.vert.
     * Owned by Graphics.
     */
    virtual Shader *newHairShaderFromSpv(const std::vector<uint32_t> &vertSpv,
                                         const std::vector<uint32_t> &fragSpv) = 0;
    /** @brief Create an alpha-blended hair/card shader from WGSL on WebGPU. */
    virtual Shader* newHairShaderFromWgsl(const std::string& vertWgsl, const std::string& fragWgsl) = 0;
    /** @brief Built-in hair shader with default anisotropic parameters. */
    Shader *newHairShader();

    /**
     * @brief Procedural upright hair/fur card mesh (root at origin, height +Y, face +Z).
     * @ownership Owned by Graphics.
     */
    Mesh *newHairCardMesh(float width = 0.12f, float height = 0.45f);

    /**
     * @brief Material preconfigured for hair cards (transparent, double-sided, hair shader).
     * @ownership Caller owns the Material*; shader is owned by Graphics.
     */
    Material *newHairCardMaterial(Texture *albedo = nullptr);

    /**
     * @brief Eagerly releases a shader created by this Graphics.
     *
     * Mirrors releaseTexture: the returned handle is borrowed, a successful
     * release destroys the GPU pipelines, detaches the handle (gpuHandle
     * becomes null) and transfers the CPU facade to the caller for deletion.
     * Only call this on shaders you created yourself; shaders owned by
     * Graphics pipeline objects (AA / AO / GI / grass / ...) are still reachable
     * through their owning objects and must not be released.
     *
     * @param shader Handle returned by a previous create call (may be null).
     * @return true when released; false for null, foreign or already-released
     *         handles.
     */
    virtual bool releaseShader(Shader *shader) {
        (void)shader;
        return false;
    }

    /**
     * @brief t3ssel8r-style grass billboard shader (alpha test + shadow two-tone).
     * Owned by Graphics. See grass:: / GrassField.
     */
    Shader *newGrassShader();

    /**
     * @brief Create a backend-native tree wind shader using the default Mesh3D PBR fragment stage.
     *
     * @ownership Graphics owns the returned shader; callers borrow it.
     * @lifetime Valid until releaseShader() or
     * Graphics destruction.
     * @thread Render thread only.
     * @return Borrowed shader pointer.
     */
    Shader* newTreeWindShader();

    /**
     * @brief Dense + sparse stylized grass field. Caller owns GrassField*;
     * its Mesh / Shader / Texture are owned by Graphics.
     */
    GrassField *newGrassField();

    /**
     * @brief High-quality groom/hair instance (UE GroomComponent analogue).
     * See graphics/hair/ and docs/dev/毛发Groom子系统设计.md.
     * @ownership Caller owns the returned GroomInstance*; its Mesh / Shader /
     * Texture remain owned by Graphics.
     * @lifetime Returned instance is valid until the caller deletes it; Graphics
     * must outlive draws that use its GPU resources.
     */
    hair::GroomInstance *newGroomInstance();

    /**
     * @brief Flowing waterfall (falling water sheet) with sky reflection, downward
     * velocity streaks and animated foam at the top lip and bottom splash pool.
     * Caller owns Waterfall*; its Mesh / Shader are owned by Graphics.
     */
    Waterfall *newWaterfall();

    /**
     * @brief Dynamic water surface (sky reflection + animated edge waves + middle
     * drop ripples). Caller owns Water*; its Mesh / Shader are owned by Graphics.
     */
    Water *newWater();
    /** @brief Apply a source-derived foliage wind profile using graphics-owned shared field textures.
     * The first successful call uploads one 1x1x9 neutral motion array and one deterministic 4x4 noise texture;
     * subsequent calls reuse them. Existing PBR textures and translucency remain unchanged.
     * @return Failure before material publication, or a validated object-motion snapshot.
     * @ownership Material is borrowed; Graphics owns both shared textures until shutdown.
     * @thread Render thread only; synchronous and callback-free.
     * @cost First call performs two tiny GPU uploads; later calls copy one material snapshot.
     */
    [[nodiscard]] Result<void> configureFoliageWind(Material *material, float directionX, float directionZ,
                                                    float strength, float bending, float bendingSpeed, float branch,
                                                    float branchSpeed, float flutter, float flutterSpeed,
                                                    float fadeDistance, float bendFactor);
    /** @brief Create an incremental six-face HDR reflection-probe capture.
     * @ownership The caller owns the returned capture object. */
    ReflectionProbeCapture *newReflectionProbeCapture();
    /** @brief Create a scene-level automatic reflection-probe selector.
     * @ownership The caller owns the returned registry. */
    ReflectionProbeRegistry *newReflectionProbeRegistry();

    /** @brief Create an offscreen render target (sampleable). Owned by Graphics. */
    virtual Canvas *newCanvas(int width, int height) = 0;

    /**
     * @brief Create an engine-internal linear RGBA16F post-process target.
     * @param width Pixel width.
     * @param height Pixel height.
     * @return Graphics-owned sampleable Canvas. Pixel readback is unsupported.
     * @lifetime The returned canvas remains valid until released by Graphics.
     */
    virtual Canvas *newHDRCanvas(int width, int height) = 0;

    /** @brief nullptr or this → screen. Switching flushes pending draws to the previous target. */
    virtual void setCanvas(Canvas *canvas) = 0;
    /** @brief Sets the canvas. */
    void setCanvas() { setCanvas(nullptr); }

    /** @brief True when canvas active. */
    virtual bool isCanvasActive() const = 0;
    /** @brief Returns the canvas. */
    virtual Canvas *getCanvas() const = 0;

    /**
     * @brief Volumetric light + fog (screenspace / raymarch / fog). Caller owns Volumetric*;
     * its Shaders are owned by Graphics.
     */
    Volumetric *newVolumetric();
    /** @brief Create a caller-owned depth-aware depth-of-field compositor. */
    DepthOfField* newDepthOfField();

    /**
     * @brief Screen-space ambient occlusion (ssao / hbao / gtao). Caller owns AmbientOcclusion*;
     * its Shaders are owned by Graphics.
     */
    AmbientOcclusion *newAmbientOcclusion();

    /**
     * @brief Screen-space contact shadows along the primary light. Caller owns ContactShadow*;
     * its Shader is owned by Graphics.
     * @lifetime Caller owns the ContactShadow*; its Shader is owned by Graphics.
     */
    ContactShadow* newContactShadow();

    /**
     * @brief Screen-space model outline (t3ssel8r-style) from GBuffer depth + normal.
     * Caller owns Outline*; its Shader is owned by Graphics.
     */
    Outline *newOutline();
    /** @brief Create a script-owned reusable two-texture alpha-mask compositor. */
    AlphaMask *newAlphaMask();
    /**
     * @brief Create a script-owned SLG / large-map war-fog overlay (dual cloud + mask).
     * @lifetime Caller owns the MapFog*; its Shader is owned by Graphics.
     */
    MapFog *newMapFog();

    /**
     * @brief Screen-space single-bounce GI. Caller owns GlobalIllumination*;
     * its Shaders are owned by Graphics.
     */
    GlobalIllumination *newGlobalIllumination();

    /**
     * @brief Screen-space reflections (ray-marched over scene color + hw depth).
     * Caller owns ScreenSpaceReflection*; its Shader is owned by Graphics.
     */
    ScreenSpaceReflection *newScreenSpaceReflection();

    /**
     * @brief Pipeline-owned AO / GI / AA used by RenderSystem3D when features
     * "ao" / "gi" / "aa" are enabled. Created on first use; Graphics owns them.
     */
    /** @lifetime Pipeline effect getters return Graphics-owned objects valid until shutdown. */
    /** @brief Pipeline ambient occlusion. */
    AmbientOcclusion *pipelineAmbientOcclusion();
    /** @brief Pipeline contact shadow. */
    ContactShadow* pipelineContactShadow();
    /** @brief Pipeline global illumination. */
    GlobalIllumination *pipelineGlobalIllumination();
    /** @brief Pipeline screen space reflection. */
    ScreenSpaceReflection *pipelineScreenSpaceReflection();
    /** @brief Pipeline anti aliasing. */
    AntiAliasing *pipelineAntiAliasing();
    /** @brief Pipeline-owned linear-HDR bloom pyramid, created on first use.
     * @lifetime Returned effect remains valid until Graphics shutdown. */
    Bloom *pipelineBloom();
    /** @brief Pipeline-owned Gaussian depth-of-field, created on first use.
     * @lifetime Returned effect remains valid until Graphics shutdown. */
    DepthOfField *pipelineDepthOfField();
    /** @brief Pipeline-owned GPU exposure metering and eye adaptation.
     * @lifetime Returned effect remains valid until Graphics shutdown. */
    Exposure *pipelineExposure();
    /** @brief Pipeline-owned shared min/max depth hierarchy for screen-space effects.
     * @lifetime Returned effect remains valid until Graphics shutdown. */
    DepthPyramid *pipelineDepthPyramid();
    /** @brief Build the shared linear-HDR AA, DOF, bloom, and exposure result for final ACES.
     * @lifetime Returned texture is Graphics-owned and valid for the current target allocation. */
    Texture *prepareFinalSceneTexture(Texture *scene, Texture *motion = nullptr);
    /** @brief Return a reusable HDR target for composing screen-space lighting.
     * @lifetime Returned canvas is Graphics-owned and valid for the current target allocation. */
    Canvas *pipelineReflectionComposite(int width, int height);
    /** @brief Override the HDR source consumed by the next backend scene resolve. */
    void setFinalSceneTexture(Texture *texture) { finalSceneTexture_ = texture; }
    /** @brief Consume and clear the per-frame HDR scene resolve override.
     * @lifetime Returned texture is borrowed and retains its original owner's lifetime. */
    Texture *takeFinalSceneTexture() {
        Texture *texture = finalSceneTexture_;
        finalSceneTexture_ = nullptr;
        return texture;
    }
    /** @brief Pipeline-owned Outline used by RenderSystem3D when the "outline" feature is on. */
    Outline *pipelineOutline();

    /**
     * @brief Classic image-space AA (FXAA / SMAA / SSAA / NFAA). Caller owns AntiAliasing*;
     * its Shaders are owned by Graphics.
     */
    AntiAliasing *newAntiAliasing();

    /** @brief Draws . */
    virtual void draw(Drawable *drawable, const glm::mat4 &m);

    /**
     * @brief Volumetric occlusion helpers (shadow-pass analogue for light shafts).
     * drawOcclusion skips drawables with castOcclusion=false.
     */
    virtual void drawOcclusion(Drawable *drawable, const glm::mat4 &m);
    /** @brief Draws occlusion solid. */
    virtual void drawOcclusionSolid(float x, float y, float w, float h);
    /** @brief Draws occlusion texture. */
    virtual void drawOcclusionTexture(Texture *texture, float x, float y, float w, float h);
    // void draw(Texture *texture, Quad *quad, const glm::mat4 &m);
    // void drawLayer(Texture *texture, int layer, const glm::mat4 &m);
    // void drawLayer(Texture *texture, int layer, Quad *quad, const glm::mat4 &m);
    // void drawInstanced(Mesh *mesh, const glm::mat4 &m, int instancecount);


    /**
     * @brief Draws a series of lines connecting the given vertices.
     * @param coords Vertex positions (v1, ..., vn). If v1 == vn the line will be drawn closed.
     * @param count Number of vertices.
     **/
    void polyline(const glm::mat4 *vertices, size_t count);

    /**
     * @brief Draws a rectangle.
     * @param x Position along x-axis for top-left corner.
     * @param y Position along y-axis for top-left corner.
     * @param w The width of the rectangle.
     * @param h The height of the rectangle.
     **/
    void rectangle(std::string mode, float x, float y, float w, float h);

    /**
     * @brief Variant of rectangle that draws a rounded rectangle.
     * @param mode The mode of drawing (line/filled).
     * @param x X-coordinate of top-left corner
     * @param y Y-coordinate of top-left corner
     * @param w The width of the rectangle.
     * @param h The height of the rectangle.
     * @param rx The radius of the corners on the x axis
     * @param ry The radius of the corners on the y axis
     * @param points The number of points to use per corner
     **/
    void rectangle(std::string mode, float x, float y, float w, float h, float rx, float ry, int points);
    /** @brief Rectangle. */
    void rectangle(std::string mode, float x, float y, float w, float h, float rx, float ry);

    /**
     * @brief Draws a circle using the specified arguments.
     * @param mode The mode of drawing (line/filled).
     * @param x X-coordinate.
     * @param y Y-coordinate.
     * @param radius Radius of the circle.
     * @param points Number of points to use to draw the circle.
     **/
    void circle(std::string mode, float x, float y, float radius, int points);
    /** @brief Circle. */
    void circle(std::string mode, float x, float y, float radius);

    /**
     * @brief Draws an ellipse using the specified arguments.
     * @param mode The mode of drawing (line/filled).
     * @param x X-coordinate of center
     * @param y Y-coordinate of center
     * @param a Radius in x-direction
     * @param b Radius in y-direction
     * @param points Number of points to use to draw the circle.
     **/
    void ellipse(std::string mode, float x, float y, float a, float b, int points);
    /** @brief Ellipse. */
    void ellipse(std::string mode, float x, float y, float a, float b);

    /**
     * @brief Draws an arc using the specified arguments.
     * @param drawmode The mode of drawing (line/filled).
     * @param arcmode The type of arc.
     * @param x X-coordinate.
     * @param y Y-coordinate.
     * @param radius Radius of the arc.
     * @param angle1 The angle at which the arc begins.
     * @param angle2 The angle at which the arc terminates.
     * @param points Number of points to use to draw the arc.
     **/
    void arc(std::string mode, std::string arcmode, float x, float y, float radius, float angle1, float angle2,
             int points);
    /** @brief Arc. */
    void arc(std::string mode, std::string arcmode, float x, float y, float radius, float angle1, float angle2);

    /** @brief Pushes . */
    void push(bool all);
	/** @brief Pops . */
	void pop();

	/** @brief Returns the transform. */
	const glm::mat4 &getTransform() const;
	/** @brief Returns the projection. */
	const glm::mat4 &getProjection() const;

	/** @brief Rotate. */
	void rotate(float r);
	/** @brief Scale. */
	void scale(float x, float y = 1.0f);
	/** @brief Translate. */
	void translate(float x, float y);
	/** @brief Origin. */
	void origin();

	// virtual void draw(const DrawCommand &cmd) = 0;
	// virtual void draw(const DrawIndexedCommand &cmd) = 0;
    // virtual void drawQuads(int start, int count, const vertex::Attributes &attributes, const vertex::BufferBindings
    // &buffers, Texture *texture) = 0;

protected:
    mutable OffscreenWorkStats offscreenWorkStats_;
    friend class Exposure;
    /** @brief Internal fully overwritten outputs; temporal histories are excluded. */
    enum class FramePostTarget { SpatialAA, Exposure };
    /** @brief Prepare a pipeline output for this acquired frame.
     * @ownership Borrows backend-owned Canvas; render thread only, no callbacks.
     * @lifetime Contents last until this output is rewritten; resize or graphics teardown invalidates it.
     * @cost Allocates an HDR target per size/frame slot on first use; steady-state selection is constant time.
     * Backends with synchronous offscreen work use the default shared target. Allocation failures throw. */
    virtual Canvas                    &prepareFramePostTarget(FramePostTarget target, int width, int height);
    Canvas                            *sharedFramePostTargets_[2]{};
    eve::cap::ProviderRef<IRayTracing> rayTracing_;
    std::unique_ptr<FrameCaptureStore> frameCaptures_;
    /** @brief DeferredFileTexture public API. */
    struct DeferredFileTexture {
        std::string key;
        Texture *texture = nullptr;
    };

    /** @brief Decode one upload-only file without entering the shared CPU image cache.
     * @ownership Returns unique pixels; the caller releases them after upload.
     * @thread Graphics thread; no callbacks. Throws on read/decode failure.
     * @cost Joins an admitted decode, copies ready cached pixels, or reads/decodes one full image per miss/reload.
     */
    std::unique_ptr<image::ImageData> decodeFileTexture(const std::string& key);
    /** @brief Start at most one owning decode job; no cache insertion or borrowed payload.
     * @thread Graphics thread; submitted work captures only the path, never this Graphics.
     */
    void requestFileImageDecode(const std::string& key);
    /** @brief File texture source exists. */
    bool fileTextureSourceExists(const std::string &filename) const;
    /** @brief Drop deferred file texture. */
    void dropDeferredFileTexture(Texture *texture);
    /** @brief Uploads deferred file texture. */
    virtual bool uploadDeferredFileTexture(Texture *texture, image::ImageData *data);
    /** @brief Publish queued resource state before its next consuming draw.
     * @thread Graphics thread; no callbacks. Backend failures propagate through the draw boundary.
     * @cost No work without pending changes; changed descriptors may require one batch GPU drain. */
    virtual void applyPendingResourceChanges() {}
    /** @brief Canonical checked cache request; pixel realization is performed by loadTexture or legacy consumers.
     * @ownership Result borrows the graphics cache; owner thread only, no callbacks. */
    [[nodiscard]] virtual ResultRef<Texture> requestFileTexture(const std::string &filename) = 0;

    std::vector<DeferredFileTexture> deferredFileTextures_;
    bool realizingFileTextures_ = false;
    struct FileTextureDecodeJob;
    std::shared_ptr<FileTextureDecodeJob> fileTextureDecodeJob_;
    GraphicsMemoryStats                   memoryStats_{};

    int width = 0;
    int height = 0;
    int pixelWidth = 0;
    int pixelHeight = 0;
    Color backgroundColor{0.1f, 0.1f, 0.12f, 1.0f};
    bool frameHad3D = false;
    /** @brief Advanced once per render3D(); virtual-texture materials tick at most once per value. */
    std::uint64_t mesh3dDrawEpoch_ = 0;
    /** @brief True while RenderSystem3D is submitting (AO / engine overlays). */
    bool recordingEngine3D_ = false;
    bool screenReadbackEnabled = false;
    bool vsyncEnabled = true;
    int presentationVSyncCount_=1;
    DisplayOutputMode displayOutputMode_ = DisplayOutputMode::Sdr;
    DisplayColorSpace activeDisplayColorSpace_ = DisplayColorSpace::Sdr;
    float displayPaperWhiteNits_ = 200.f;
    float displayPeakNits_ = 1000.f;
    bool graphicsActive = true;
    int msaaSamples = 4;
    PresentOverlayFn presentOverlayFn_ = nullptr;
    void *presentOverlayUser_ = nullptr;
    std::vector<std::pair<WindowDestroyedCallback, void *>> windowDestroyedCallbacks_;
    Shader *currentShader = nullptr;
    Font *currentFont = nullptr;
    friend class RenderSystem3D;
    // Render-thread-only reusable clustered outputs, retained to peak concurrent view count.
    // No cameras/entities are retained; every build resets the complete logical contents.
    std::vector<std::unique_ptr<ClusteredLightingUpload>>   clusteredViewUploads_;
    std::unique_ptr<ClusteredLightingUpload>                clusteredCanvasUpload_;
    std::unique_ptr<RenderControl> renderControl_;
    std::shared_ptr<PrimitiveScene>                         primitiveScene_;
    std::unique_ptr<AmbientOcclusion> pipelineAO_;
    std::unique_ptr<ContactShadow>                          pipelineContactShadow_;
    std::unique_ptr<GlobalIllumination> pipelineGI_;
    std::unique_ptr<ScreenSpaceReflection> pipelineSSR_;
    std::unique_ptr<AntiAliasing> pipelineAA_;
    std::unique_ptr<Bloom> pipelineBloom_;
    std::unique_ptr<DepthOfField> pipelineDof_;
    std::unique_ptr<Exposure> pipelineExposure_;
    bool                                                   sceneDepthOfFieldEnabled_           = false;
    float                                                  sceneDepthOfFieldFocusDistance_     = 10.f;
    float                                                  sceneDepthOfFieldFocusRange_        = 5.f;
    float                                                  sceneDepthOfFieldMaximumBlurPixels_ = 8.f;
    float                                                  sceneDepthOfFieldNearPlane_         = 0.1f;
    float                                                  sceneDepthOfFieldFarPlane_          = 100.f;
    std::unique_ptr<DepthPyramid> pipelineDepthPyramid_;
    Canvas *spatialAAResolve_ = nullptr;
    int spatialAAResolveWidth_ = 0;
    int spatialAAResolveHeight_ = 0;
    Canvas *reflectionComposite_ = nullptr;
    int reflectionCompositeWidth_ = 0;
    int reflectionCompositeHeight_ = 0;
    Texture *finalSceneTexture_ = nullptr;
    Texture                                                *foliageWindMotionTexture_  = nullptr;
    Texture                                                *foliageWindNoiseTexture_   = nullptr;
    std::unique_ptr<Outline> pipelineOutline_;

    /** @brief FXAA resolve shader that writes opaque RGB (ignores scene-color depth alpha). */
    Shader *prepareSceneColorResolveShader(Texture *scene);
    /** @brief Retire resource lifetime. */
    void    retireResourceLifetime() const;
    friend class VirtualTextureStreaming;
    struct StreamTextureRetirement {
        std::weak_ptr<const void> owner;
        Texture*                  texture = nullptr;
    };
    std::vector<StreamTextureRetirement> streamTextureRetirements_;

protected:
    /** @brief Retire expired stream leases after submitting this frame; backend release waits for GPU readers. */
    void retireStreamTextures();
};

}  // namespace eve::graphics
