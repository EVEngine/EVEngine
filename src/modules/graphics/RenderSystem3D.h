#pragma once
#include "common/Export.h"


#include "common/ECS.h"
#include "common/Result.h"
#include "graphics/DecalReceiver.h"
#include "graphics/GpuDrivenTypes.h"
#include "graphics/Material.h"
#include "graphics/MeshInstanceRange.h"
#include "graphics/TemporalHistory.h"

#include <array>
#include <cstdint>
#include <functional>
#include <glm/mat4x4.hpp>
#include <optional>
#include <string>
#include <vector>

namespace eve::graphics {

class Canvas;
class Graphics;
class Mesh;
class Shader;
class Texture;

/** @brief EVENGINE_API_BACKENDS public API. */
class EVENGINE_API_BACKENDS Camera3D : public ecs::Entity {
public:
    /** @brief Entity. */
    ENTITY(Camera3D, ecs::Entity)

    /** @brief Release. */
    void release() override {}

    /** @brief Data public API. */
    struct Data {
        static constexpr int kMaxReflectionProbes = 8;
        /** @brief ReflectionProbe public API. */
        struct ReflectionProbe {
            Texture*  cubemap = nullptr;
            glm::vec3 center{0.f};
            glm::vec3 extent{0.f};
            float     intensity     = 0.f;
            float     blendDistance = 0.f;
            int       priority      = 0;
            bool      enabled       = false;
        };
        float eyeX = 0.f, eyeY = 0.f, eyeZ = 3.f;
        float targetX = 0.f, targetY = 0.f, targetZ = 0.f;
        float upX = 0.f, upY = 1.f, upZ = 0.f;
        float fovYDeg = 60.f, nearZ = 0.1f, farZ = 100.f;
        float aperture = 19.f, focalLength = 50.f;
        float lodBias = 1.f;
        /** Zero means the normal camera far plane controls the layer. */
        std::array<float, 32> layerCullDistances{};
        /** Zero means the normal shadow cascade range controls the layer. */
        std::array<float, 32>                             shadowLayerCullDistances{};
        bool                                              orthographic = false;
        float                                             orthoHeight  = 20.f;
        /** @brief Screen pixels per world unit at scale 1 for perfect-pixel ortho. 0 = unset. */
        float pixelsPerUnit = 0.f;
        /** @brief Virtual reference width in pixels; 0 disables integer fitting. */
        int pixelRefWidth = 0;
        /** @brief Virtual reference height in pixels; 0 disables integer fitting. */
        int pixelRefHeight = 0;
        /** @brief Last integer upscale chosen by applyPixelPerfect. */
        int pixelScale = 1;
        /** @brief Snap eye onto the view-plane pixel grid when applying perfect-pixel ortho. */
        bool                                              pixelSnap = true;
        float                                             ambientR = 0.12f, ambientG = 0.12f, ambientB = 0.14f;
        Texture*                                          envMap       = nullptr;  // cubemap; nullptr → no IBL
        float                                             envIntensity = 1.f;
        glm::vec3                                         envProbeCenter{0.f};
        glm::vec3                                         envProbeExtent{0.f};  // any zero axis disables box projection
        std::array<ReflectionProbe, kMaxReflectionProbes> reflectionProbes{};
        float exposureEV = 0.f;  // exposure compensation in stops; 0 preserves legacy brightness
        bool autoExposure = false;
        float autoExposureMinEV = -8.f;
        float autoExposureMaxEV = 8.f;
        float bloomIntensity = 0.f;
        float bloomThreshold = 1.f;
        float dofFocusDistance = 0.f;
        float dofMaxBlurPx = 0.f;    // <= 0 disables DOF
        float dofFocusRange = 8.f;
        bool active = false;
        Camera3D *entity = nullptr;
        // Last screenToRay() result (origin = eye, dir normalized).
        float screenRayOx = 0.f, screenRayOy = 0.f, screenRayOz = 0.f;
        float screenRayDx = 0.f, screenRayDy = 0.f, screenRayDz = -1.f;
    };

    COMPONENT(Data, data)
    COMPONENT(TemporalCameraHistory, temporalHistory)

    /**
     * @brief Create an active camera in the current ECS table.
     * @param table ECS table owning the result; defaults to the calling thread's current table.
     * @return ECS-owned camera with its self reference initialized.
     * @ownership ECS owns the result. @lifetime Valid until ECS destroys the entity.
     * @note Call on the current ECS table owner thread; no external callbacks are invoked.
     * @cost Allocates entity/component storage per camera creation.
     */
    static Camera3D* createCamera(ecs::Table& table = *ecs::current());

    void setEye(float x, float y, float z);
    /** @brief Camera eye position (world space). */
    float getEyeX();
    float getEyeY();
    float getEyeZ();
    void  setTarget(float x, float y, float z);
    /** @brief Look-at target (world space). */
    float getTargetX();
    float getTargetY();
    float getTargetZ();
    void  setUp(float x, float y, float z);
    void  setFov(float fovYDeg);
    /** @brief Vertical field of view in degrees. */
    float getFov();
    /** @brief Enable a pure orthographic projection with the given vertical world-space span. */
    void setOrthographic(float height);
    /** @brief Return to perspective projection, retaining the configured field of view. */
    void setPerspective();
    /** @brief Return whether the camera currently uses orthographic projection. */
    bool isOrthographic();
    /** @brief Return the vertical world-space span used by orthographic projection. */
    float getOrthoHeight();

    /**
     * @brief Store perfect-pixel sizing for pure orthographic projection.
     * @param pixelsPerUnit Screen pixels per world unit at scale 1; must be finite and > 0.
     * @param refWidth Virtual width in pixels; 0 skips integer fitting.
     * @param refHeight Virtual height in pixels; 0 skips integer fitting.
     * @return InvalidArgument when pixelsPerUnit or a positive reference size is invalid.
     */
    [[nodiscard]] Result<void> setPixelConfig(float pixelsPerUnit, int refWidth = 0, int refHeight = 0);
    /** @brief Clear pixel sizing so applyPixelPerfect / setPixelOrthographic require a fresh config. */
    void clearPixelConfig();
    /** @brief Return whether a pixels-per-unit config is stored. */
    bool hasPixelConfig();
    /** @brief Enable or disable snapping the eye onto the view-plane pixel grid. */
    void setPixelSnap(bool enabled);
    /** @brief Return whether pixel-grid snapping is enabled. */
    bool getPixelSnap();
    /** @brief Return configured pixels per world unit, or 0 when unset. */
    float getPixelsPerUnit();
    /** @brief Return reference width, or 0 when unset. */
    int getPixelRefWidth();
    /** @brief Return reference height, or 0 when unset. */
    int getPixelRefHeight();
    /** @brief Return the last integer upscale from applyPixelPerfect. */
    int getPixelScale();
    /**
     * @brief Enable pure orthographic projection sized for crisp pixels from the stored config.
     * @param viewWidth Drawable width in pixels; must be > 0.
     * @param viewHeight Drawable height in pixels; must be > 0.
     * @return InvalidArgument when config/viewport is invalid.
     * @cost O(1).
     */
    [[nodiscard]] Result<void> applyPixelPerfect(int viewWidth, int viewHeight);
    /**
     * @brief One-shot perfect-pixel orthographic setup: store config then apply for this viewport.
     * @param pixelsPerUnit Screen pixels per world unit at scale 1.
     * @param viewWidth Drawable width in pixels.
     * @param viewHeight Drawable height in pixels.
     * @param refWidth Optional virtual width; 0 uses the live viewport without integer fitting.
     * @param refHeight Optional virtual height; 0 uses the live viewport without integer fitting.
     */
    [[nodiscard]] Result<void> setPixelOrthographic(float pixelsPerUnit, int viewWidth, int viewHeight,
                                                    int refWidth = 0, int refHeight = 0);
    /**
     * @brief Snap the eye onto the view-plane pixel grid for the current ortho / pixel sizing.
     * @param viewWidth Drawable width used when pixel config needs a live fallback.
     * @param viewHeight Drawable height used when pixel config needs a live fallback.
     */
    void snapToPixelGrid(int viewWidth, int viewHeight);

    /** @brief Set positive near/far clipping distances; far is kept beyond near. */
    void setClipPlanes(float nearZ, float farZ);
    /** @brief Return the positive near clipping distance. */ float getNearClip();
    /** @brief Return the far clipping distance. */ float getFarClip();
    /** @brief Set positive physical-camera aperture and focal length metadata. */ void setPhysicalLens(float aperture,float focalLength);
    /** @brief Return physical-camera aperture. */ float getAperture();
    /** @brief Return physical-camera focal length in millimetres. */ float getFocalLength();
    /** @brief Set the camera cull distance for one render layer; zero disables the override. */
    void setLayerCullDistance(int layer, float distance);
    /** @brief Return the camera cull-distance override for one render layer. */
    float getLayerCullDistance(int layer);
    /** @brief Set the shadow-caster cull distance for one render layer; zero disables it. */
    void setShadowLayerCullDistance(int layer, float distance);
    /** @brief Return the shadow-caster cull-distance override for one render layer. */
    float getShadowLayerCullDistance(int layer);
    void  setActive(bool active);
    void  setAmbient(float r, float g, float b);
    /** @brief Specular IBL cubemap (Graphics::newCubemap). nullptr disables IBL. */
    void setEnvMap(Texture* cube);
    void setEnvIntensity(float intensity);
    /** @brief Set exposure compensation in photographic stops. Positive values brighten. */
    void setExposure(float ev);
    /** @brief Return exposure compensation in photographic stops. */
    float getExposure();
    /** @brief Enable log-average automatic exposure and set its EV clamp range. */
    void setAutoExposure(bool enabled, float minEV = -8.f, float maxEV = 8.f);
    /** @brief Return whether automatic exposure is enabled. */
    bool isAutoExposure();
    /** @brief Configure HDR bloom. Zero intensity disables it. */
    void setBloom(float intensity, float threshold = 1.f);
    /** @brief Return bloom intensity. */
    float getBloomIntensity();
    /** @brief Return bloom threshold in linear HDR units. */
    float getBloomThreshold();
    /**
     * @brief Configure Gaussian depth-of-field on the final HDR resolve.
     * @param focusDistance View-space distance of the sharp plane.
     * @param maxBlurPx Maximum blur radius in texels; <= 0 disables DOF.
     * @param focusRange Distance from focus at which blur reaches maxBlurPx.
     */
    void setDepthOfField(float focusDistance, float maxBlurPx, float focusRange = 8.f);
    /** @brief Disable depth-of-field while retaining the current focus settings. */
    void clearDepthOfField();
    /** @brief Return DOF focus distance. */
    float getDofFocusDistance();
    /** @brief Return DOF max blur in texels (0 when disabled). */
    float getDofMaxBlur();
    /** @brief Return DOF focus range. */
    float getDofFocusRange();
    /** @brief Enable box-projected IBL for the camera environment cubemap. */
    void setEnvProbe(float centerX, float centerY, float centerZ, float extentX, float extentY, float extentZ);
    /** @brief Disable box projection and return to an infinite-distance environment. */
    void clearEnvProbe();
    /** @brief True when all three box-probe extents are positive. */
    bool  hasEnvProbe();
    float getEnvProbeCenterX();
    float getEnvProbeCenterY();
    float getEnvProbeCenterZ();
    float getEnvProbeExtentX();
    float getEnvProbeExtentY();
    float getEnvProbeExtentZ();
    /**
     * @brief Configure one local reflection probe slot.
     * @param slot Slot in [0,7].
     * @param cubemap Prefiltered cubemap; nullptr disables the slot.
     * @param blendDistance Inward edge fade distance in world units.
     * @param priority Higher values win when more than two probes are relevant.
     */
    void setReflectionProbe(int slot, Texture* cubemap, float centerX, float centerY, float centerZ, float extentX,
                            float extentY, float extentZ, float intensity = 1.f, float blendDistance = 1.f,
                            int priority = 0);
    /** @brief Disable one local reflection probe slot. */
    void clearReflectionProbe(int slot);
    /** @brief Return the number of enabled local reflection probes. */
    int getReflectionProbeCount();

    /**
     * @brief Build a world-space picking ray from a screen pixel.
     * Stores origin (camera eye) and normalized direction; read via getScreenRay*.
     * viewW/viewH must match the drawable used for rendering.
     */
    void  screenToRay(float screenX, float screenY, float viewW, float viewH);
    float getScreenRayOriginX();
    float getScreenRayOriginY();
    float getScreenRayOriginZ();
    float getScreenRayDirX();
    float getScreenRayDirY();
    float getScreenRayDirZ();
};

/** @brief EVENGINE_API_BACKENDS public API. */
class EVENGINE_API_BACKENDS Renderable3D : public ecs::Entity {
public:
    /** @brief Entity. */
    ENTITY(Renderable3D, ecs::Entity)

    /** @brief Release. */
    void release() override {}

    /** @brief Transform3D public API. */
    struct Transform3D {
        float x = 0, y = 0, z = 0;
        float yaw = 0, pitch = 0, roll = 0;  // radians
        float sx = 1, sy = 1, sz = 1;
        /** @brief Derived scene-link projection, preserving reflection and parent shear.
         * @ownership Value owned; SceneHost supplies it on its owner thread.
         * @remarks Direct TRS setters return this component to local TRS mode.
         */
        glm::mat4 linkedWorld{1.f};
        bool      hasLinkedWorld = false;
    };

    struct MeshRenderer {
        static constexpr int kMaxLodLevels = 4;
        static constexpr int kMaxParts     = Material::kMaxPartsHint;

        Mesh*    mesh             = nullptr;
        Texture* texture          = nullptr;
        Texture* normalTexture    = nullptr;  // nullptr → flat normal in default PBR path
        bool     packedNormalMask = false;    // RG normal XY, B AO, A smoothness
        /** @ownership Borrowed Graphics texture. @lifetime Must not outlive Graphics. */
        Texture *heightTexture = nullptr;  // nullptr → no parallax height (R = height)
        Shader *shader = nullptr;          // nullptr → default mesh3d PBR pipeline
        /** @brief Optional value-owned instance range; forward custom shader path only. */
        std::optional<MeshInstanceRange> instances;
        /** @brief Optional packed material; when set, overrides texture/shader/PBR fields below. */
        Material* material = nullptr;
        /**
         * @brief Optional X-ray shader used to paint this entity's occluded silhouette
         * (see Shader::setXray). When xrayHighlight is set, the entity is skipped
         * from the G-buffer (so its pixels record occluder depth) and drawn a
         * second time over the scene with the X-ray shader. Only the part hidden
         * behind buildings shows the highlight; visible parts render normally.
         */
        Shader*  xrayShader    = nullptr;
        bool     xrayHighlight = false;
        float    r = 1, g = 1, b = 1, a = 1;
        float    metallic              = 0.f;
        float    roughness             = 0.45f;
        float    texBombScale          = 4.f;  // cells per UV unit
        float    texBombStrength       = 0.f;  // 0 = off (default, preserves tiling)
        float    texBombRot            = 1.f;  // 0..1 per-cell rotation amount
        float    parallaxScale         = 0.f;  // 0 = off (default)
        float    parallaxMinLayers     = 8.f;
        float    parallaxMaxLayers     = 32.f;
        bool     visible               = true;
        int      layer                 = 0;
        uint8_t  decalLayer            = 0;
        bool     receivesDecals        = true;
        uint32_t reflectionCaptureMask = 1u;
        bool     receiveLight          = true;
        bool     castShadow            = true;
        bool     receiveShadow         = true;
        bool     castOcclusion         = true;  // volumetric occlusion (screen-space shafts)
        bool     customLightProbe      = false;
        std::array<glm::vec4, 9> customLightProbeSh{};
        /** @brief Alpha-blended hair/fur card pass (drawn after opaque meshes, back-to-front). */
        bool      isHair = false;
        Camera3D* camera = nullptr;

        /**
         * @brief Multi-part model slots (one mesh + material per Assimp mesh / body region).
         * When partCount > 0, each part is drawn; otherwise `mesh` + material/fields.
         */
        int       partCount        = 0;
        ModelPart parts[kMaxParts] = {};

        /**
         * @brief Optional geometric LOD. When lodCount > 0, lodMeshes[0..lodCount) are used
         * instead of `mesh` based on camera distance. lodDistances[i] is the distance
         * at which rendering switches from lodMeshes[i] to lodMeshes[i+1].
         */
        int   lodCount                        = 0;
        Mesh* lodMeshes[kMaxLodLevels]        = {};
        float lodDistances[kMaxLodLevels - 1] = {25.f, 60.f, 120.f};
        /** @brief Distance beyond which the complete LOD chain is culled; zero disables. */
        float lodCullDistance = 0.f;
        /** @brief LodRendererState public API. */
        struct LodRendererState {
            bool configured = false;
            int  skinQuality = 0;
            int  shadowCastingMode = 1;
            bool receiveShadows = true;
            int  motionVectorMode = 1;
            bool skinnedMotionVectors = true;
            int  lightProbeUsage = 1;
            int  reflectionProbeUsage = 1;
        };
        LodRendererState lodRendererStates[kMaxLodLevels] = {};
        float lodFadeWidths[kMaxLodLevels] = {};
        int   lodFadeMode = 0;
        bool  lodAnimateCrossFading = false;
        float lodCrossFadeDuration = 0.5f;
        int   lodAnimatedCurrent = -2;
        int   lodAnimatedPrevious = -2;
        float lodAnimatedProgress = 1.f;

        /** @brief Pick LOD mesh for a camera distance; falls back to `mesh` when LOD disabled. */
        /** @ownership Returns a borrowed mesh. @lifetime Same as the selected Graphics resource. */
        /** @brief Mesh for distance. */
        Mesh *meshForDistance(float distance) const {
            if (lodCullDistance > 0.f && distance >= lodCullDistance) return nullptr;
            if (lodCount <= 0) return mesh;
            int level = 0;
            while (level + 1 < lodCount && distance >= lodDistances[level]) ++level;
            Mesh* picked = lodMeshes[level];
            return picked ? picked : mesh;
        }

        /** @brief Lod level for distance. */
        int lodLevelForDistance(float distance) const {
            if (lodCullDistance > 0.f && distance >= lodCullDistance) return -1;
            if (lodCount <= 0) return 0;
            int level = 0;
            while (level + 1 < lodCount && distance >= lodDistances[level]) ++level;
            return level;
        }

        /** @brief Select primary/secondary levels and secondary weight for the active fade policy. */
        void lodBlendForDistance(float distance, int& primary, int& secondary, float& secondaryWeight) const;

        /** @brief Uses parts. */
        bool usesParts() const { return partCount > 0; }

        /** @brief Effective hair. */
        bool effectiveHair() const {
            if (material) return material->isTransparentHair();
            return isHair;
        }

        /** @brief Effective cast shadow. */
        bool effectiveCastShadow() const {
            if (material) return material->getCastShadow();
            return castShadow;
        }
    };

    COMPONENT(Transform3D, transform)
    COMPONENT(MeshRenderer, meshRenderer)
    COMPONENT(TemporalObjectHistory, temporalHistory)

    void setPosition(float x, float y, float z);
    /** @brief Return the table-local entity id used with getEntityGeneration(). */
    uint32_t getEntityId() const { return id; }
    /** @brief Return the generation required to reject stale entity ids. */
    uint32_t getEntityGeneration() const { return generation; }
    void setRotation(float yaw, float pitch, float roll);
    void setYaw(float yaw);
    float getYaw();
    void setScale(float sx, float sy, float sz);
    void setMesh(Mesh *mesh);
    /** @brief Atomically set static instance range and bounds; render/update thread only.
     * @ownership Metadata is
     * copied into MeshRenderer; no caller references are retained.
     * @details Requires one custom-shader mesh
     * without skinning, LOD, hair, shadow or
     * occlusion casting. Mutate outside render traversal; no callbacks
     * are invoked.
     * @return Validation failure leaves the previous range unchanged. Actual GPU buffer
     *
     * length is checked at submission, including after shader resource replacement.
     */
    [[nodiscard]] Result<void> setInstanceRange(const MeshInstanceRange &range);
    /** @brief Remove runtime instance metadata on the update thread; no callbacks. */
    void clearInstanceRange();
    /** @brief Main (non-part) mesh attached via setMesh; nullptr when unset. */
    /** @ownership Returns a borrowed mesh. @lifetime Valid while its Graphics resource is live. */
    Mesh *getMesh();
    void  setTexture(Texture* texture);
    void  setNormalTexture(Texture* texture);
    /** @brief Enable RG normal XY, B AO and A smoothness interpretation for the normal texture. */
    void setPackedNormalMask(bool enabled);
    /** @brief Height map for parallax (R channel; white = raised). nullptr disables sampling. */
    void setHeightTexture(Texture* texture);
    void setShader(Shader* shader);
    /** @brief Attach a Material that packages shading method + surface params. */
    void      setMaterial(Material* material);
    /** @ownership Returns a borrowed material. @lifetime Valid while its Graphics resource is live. */
    Material *getMaterial();
    /** @brief Attach an X-ray mesh shader (see Shader::setXray) for occluded silhouettes. */
    void    setXRayShader(Shader* shader);
    /** @ownership Returns a borrowed shader. @lifetime Valid while its Graphics resource is live. */
    Shader *getXRayShader();
    /**
     * @brief When true, this entity is an X-ray target: its G-buffer pixels are replaced
     * by occluders and it is redrawn with xrayShader so the part hidden behind
     * buildings shows as a highlight silhouette (visible parts stay normal).
     */
    void setXRayHighlight(bool on);
    bool getXRayHighlight();
    /**
     * @brief Bind a named mesh+material part (e.g. Assimp submesh / body region).
     * index 0..kMaxParts-1. Passing nullptr mesh clears that slot and trims partCount.
     */
    void setPart(int index, const std::string& name, Mesh* mesh, Material* material);
    /** @brief Override transparent sorting for one part without mutating its shared Material. */
    void setPartSortPriority(int index, int priority);
    /** @brief Clear a part's per-instance sort override and use its Material priority. */
    void clearPartSortPriority(int index);
    /** @brief Return the effective per-part or Material transparent sort priority. */
    int         getPartSortPriority(int index);
    void        clearParts();
    int         getPartCount();
    std::string getPartName(int index);
    Mesh*       getPartMesh(int index);
    Material*   getPartMaterial(int index);
    void        setHair(bool hair);
    bool        getHair();
    void        setTint(float r, float g, float b, float a = 1.f);
    /** @brief Return the field-backed material tint red channel. */
    float getTintR() { return meshRenderer()->r; }
    /** @brief Return the field-backed material tint green channel. */
    float getTintG() { return meshRenderer()->g; }
    /** @brief Return the field-backed material tint blue channel. */
    float getTintB() { return meshRenderer()->b; }
    /** @brief Return the field-backed material roughness. */
    float getRoughness() { return meshRenderer()->roughness; }
    void  setMetallic(float metallic);
    /** @brief Read the current material metallic scalar on the render thread. */
    float getMetallic() { return meshRenderer()->metallic; }
    void  setRoughness(float roughness);
    /**
     * @brief Texture cell bombing — random per-cell UV offset/rotation blended across a 2×2
     * neighborhood to hide tiling. strength 0 disables (default).
     */
    void  setTexCellBomb(float cellScale, float strength, float rotAmount = 1.f);
    float getTexCellBombScale();
    float getTexCellBombStrength();
    float getTexCellBombRotation();
    /**
     * @brief Parallax occlusion mapping. scale 0 disables (default). Typical scale 0.02..0.08.
     * Requires a height texture via setHeightTexture.
     */
    void  setParallax(float scale, float minLayers = 8.f, float maxLayers = 32.f);
    float getParallaxScale();
    float getParallaxMinLayers();
    float getParallaxMaxLayers();
    void  setVisible(bool visible);
    /** @brief Return whether this renderable participates in scene rendering. */
    bool getVisible() { return meshRenderer()->visible; }
    /** @brief Assign this renderable to a camera-culling layer in [0,31]. */
    void setLayer(int layer);
    /** @brief Return this renderable's camera-culling layer. */
    int getLayer();

    /** @brief Enable or disable world and model-attached projected decals on this model. */
    void setReceivesDecals(bool receive);
    /** @brief Whether this model receives projected decals. */
    [[nodiscard]] bool getReceivesDecals();
    /** @brief Set decal receiver layer 0 through 7 independently of the camera layer. */
    [[nodiscard]] Result<void> setDecalLayer(int layer);
    /** @brief Get the decal receiver layer. */
    [[nodiscard]] int getDecalLayer();
    /** @brief Set the bit mask used to include this object in reflection-probe captures. */
    void setReflectionCaptureMask(int mask);
    /** @brief Return the reflection-probe capture bit mask. */
    int  getReflectionCaptureMask();
    void setReceiveLight(bool receive);
    /** @brief Supply baked diffuse irradiance for LOD levels using CustomProvided light probes. */
    [[nodiscard]] Result<void> setCustomLightProbe(float r, float g, float b);
    /** @brief Set one L0..L2 RGB spherical-harmonic coefficient for CustomProvided mode. */
    [[nodiscard]] Result<void> setCustomLightProbeCoefficient(int coefficient, float r, float g, float b);
    /** @brief Clear the custom diffuse probe and restore the camera ambient value. */
    void clearCustomLightProbe();
    void setCastShadow(bool cast);
    void setReceiveShadow(bool receive);
    void setCastOcclusion(bool cast);
    bool getCastOcclusion();
    void setCamera(Camera3D* camera);

    /**
     * @brief Configure geometric LOD. index 0 = highest detail.
     * For index > 0, switchDistance is the camera distance that selects this level
     * (stored in lodDistances[index-1]). Passing nullptr mesh clears that slot.
     */
    void setMeshLod(int index, Mesh* mesh, float switchDistance = 0.f);
    /** @brief Set one LOD's Pcg-compatible renderer policy using Unity enum numeric values. */
    [[nodiscard]] Result<void> setMeshLodRendererState(int index, int skinQuality, int shadowCastingMode,
                                                       bool receiveShadows, int motionVectorMode,
                                                       bool skinnedMotionVectors, int lightProbeUsage,
                                                       int reflectionProbeUsage);
    /** @brief Return one LOD renderer policy field, or -1 for an invalid level/field. */
    int getMeshLodRendererState(int index, int field);
    /** @brief Configure per-level distance fade width. */
    [[nodiscard]] Result<void> setMeshLodFadeWidth(int index, float width);
    /** @brief Configure Unity LODFadeMode and deterministic time-driven transitions. */
    [[nodiscard]] Result<void> setMeshLodFadePolicy(int mode, bool animate, float duration);
    /** @brief Advance an animated transition using caller-injected distance and dt. */
    [[nodiscard]] Result<void> advanceMeshLodTransition(float distance, float dt);
    /** @brief Return secondary LOD selected for a fade, or -1 for cull/no secondary. */
    int getMeshLodSecondaryLevelAtDistance(float distance);
    /** @brief Return secondary LOD weight in [0,1]. */
    float getMeshLodSecondaryWeightAtDistance(float distance);
    /** @brief Set the distance that culls the whole mesh LOD chain; zero disables culling. */
    void setMeshLodCullDistance(float distance);
    /** @brief Return the mesh LOD culling distance; zero means disabled. */
    float getMeshLodCullDistance();
    void clearMeshLod();
    int  getMeshLodCount();
    int  getMeshLodLevelAtDistance(float distance);
};

/** @brief EVENGINE_API_BACKENDS public API. */
class EVENGINE_API_BACKENDS RenderSystem3D {
public:
    /** @brief Renders . */
    static void render(Graphics& gfx);

    /**
     * @brief Forward 3D pass into an offscreen canvas using multipart materials, LOD,
     * masked surfaces and sorted transparency. Shadow/G-buffer/AO remain disabled
     * for incremental probe and editor-preview budgets.
     * @param gfx Graphics backend receiving draw submissions.
     * @param target Destination Canvas.
     * @param camera Camera used for view, lighting and environment state.
     * @param reflectionCaptureMask Object-layer inclusion mask.
     * @param lodDistanceScale Multiplier applied before selecting mesh LOD.
     * @param includeTransparent Whether transparent and hair surfaces are submitted.
     * @param useClusteredLighting Whether lights beyond the legacy pack use clustered shading.
     * @param includePrimitives Draw persistent scene primitives for interactive viewports;
     * false for probe/material captures so editor handles never enter baked lighting.
     */
    static void renderToCanvas(Graphics& gfx, Canvas* target, Camera3D* camera,
                               uint32_t reflectionCaptureMask = 0xffffffffu, float lodDistanceScale = 1.f,
                               bool includeTransparent = true, bool useClusteredLighting = true,
                               Texture* skyFaceTexture = nullptr, Mesh* skyQuad = nullptr,
                               float skyFaceTextureScale = 1.f, bool includePrimitives = false);

    /**
     * @brief Render an editor preview with directional cascaded shadows before forward shading.
     * @ownership Target and camera are borrowed for this synchronous call only.
     * @thread Graphics thread; does not retain arguments or invoke shadow contributor callbacks.
     * @cost Adds three shadow-map submissions per preview frame relative to renderToCanvas.
     */
    static void renderWithShadowsToCanvas(Graphics& gfx, Canvas& target, Camera3D& camera);

    /**
     * @brief Draw custom forward geometry into reflection-probe and preview captures.
     * @param gfx Graphics backend receiving draw submissions.
     * @param cam Capture camera and its independent environment-lighting snapshot.
     * @param viewProj Capture view-projection matrix.
     * @param aspect Destination aspect ratio.
     * @param reflectionCaptureMask Active capture-layer mask.
     */
    using CaptureExtraDrawer = std::function<void(Graphics& gfx, const Camera3D::Data& cam, const glm::mat4& viewProj,
                                                  float aspect, uint32_t reflectionCaptureMask)>;

    /**
     * @brief Register custom forward geometry for offscreen captures.
     * @param reflectionCaptureMask Layers in which the contributor is visible.
     * @param drawer Callback invoked before the offscreen forward pass ends.
     * @return Non-zero token accepted by removeCaptureExtraDrawer.
     */
    static uint64_t addCaptureExtraDrawer(uint32_t reflectionCaptureMask, CaptureExtraDrawer drawer);

    /**
     * @brief Unregister an offscreen capture contributor.
     * @param token Token returned by addCaptureExtraDrawer. Zero is ignored.
     */
    static void removeCaptureExtraDrawer(uint64_t token);

    /**
     * @brief Draw custom opaque geometry after the main scene pass is open.
     * @thread Register, unregister and invoke on the graphics thread.
     * @reentrancy The callback must not mutate this contributor registry.
     */
    using ForwardExtraDrawer =
        /** @brief Void. */
        std::function<void(Graphics& gfx, const Camera3D::Data& cam, const glm::mat4& viewProj, float aspect)>;

    /** @brief Register a main forward-pass contributor. @return Non-zero removal token, or zero when empty. */
    [[nodiscard]] static uint64_t addForwardExtraDrawer(ForwardExtraDrawer drawer);

    /** @brief Unregister a main forward-pass contributor. @param token Token returned by addForwardExtraDrawer. */
    static void removeForwardExtraDrawer(uint64_t token);

    /**
     * @brief Collect non-ECS geometry for the normal GPU-driven opaque submission.
     * @param gfx Graphics backend receiving the eventual instance batch.
     * @param cam Active default camera; borrowed for this callback only.
     * @param viewProj Active camera view-projection matrix.
     * @param aspect Active render-target aspect ratio.
     * @param instances Frame-local destination; appended records are copied by the backend.
     * @thread Register, unregister and invoke on the graphics thread.
     * @reentrancy The callback must not mutate this contributor registry.
     */
    using GpuOpaqueCollector =
        /** @brief Void. */
        std::function<void(Graphics& gfx, const Camera3D::Data& cam, const glm::mat4& viewProj, float aspect,
                           std::vector<GpuInstance>& instances)>;

    /** @brief Register a GPU-driven opaque contributor. @return Non-zero removal token, or zero for an empty callback. */
    [[nodiscard]] static uint64_t addGpuOpaqueCollector(GpuOpaqueCollector collector);

    /** @brief Unregister a GPU-driven opaque contributor. @param token Token returned by addGpuOpaqueCollector. */
    static void removeGpuOpaqueCollector(uint64_t token);

    /**
     * @brief Register a callback that fills the G-buffer (depth/normal/albedo) for
     * geometry outside the Renderable3D ECS (e.g. sprite-stack slices). Called
     * inside the GBuffer pass after opaque meshes, before endGBufferPass.
     * The camera data and view-projection match the pass camera.
     */
    using GBufferExtraDrawer =
        /** @brief Void. */
        std::function<void(Graphics& gfx, const Camera3D::Data& cam, const glm::mat4& viewProj, float aspect)>;
    /** @brief Adds g buffer extra drawer. */
    static void addGBufferExtraDrawer(GBufferExtraDrawer drawer);

    /**
     * @brief Register a callback that draws screen-space decals (box-projected
     * volumes writing the DecalLayer) after the G-buffer fill and before the
     * forward pass. Invoked between gfx.beginDecalPass / endDecalPass; call
     * gfx.drawDecal(...) there (optionally gfx.setDecalCamera first).
     */
    using DecalExtraDrawer =
        /** @brief Void. */
        std::function<void(Graphics& gfx, const Camera3D::Data& cam, const glm::mat4& viewProj, float aspect)>;
    /** @brief Adds decal extra drawer. */
    static void addDecalExtraDrawer(DecalExtraDrawer drawer);

    /** @brief Resolves a model to its receiver index in the current G-buffer, or zero when unavailable. */
    using DecalReceiverLookup = std::function<DecalReceiverView(Renderable3D&)>;
    /** @brief Decal drawer with access to G-buffer receiver indices for this view. */
    using TargetedDecalDrawer = std::function<void(Graphics&, const Camera3D::Data&, const glm::mat4&, float,
                                                 const DecalReceiverLookup&)>;
    /**
     * @brief Register a drawer for targeted projections.
     * @param drawer Callback owned by RenderSystem3D; the receiver lookup is borrowed only during the call.
     * @thread Register and invoke on the render/world owner thread.
     */
    static void addTargetedDecalDrawer(TargetedDecalDrawer drawer);

    /**
     * @brief Register a callback that casts shadows for geometry outside the
     * Renderable3D ECS (e.g.
     * sprite-stack slices). Invoked inside each CSM
     * cascade pass with that cascade's light-view-projection;
     * call
     * gfx.drawMeshShadowAlpha(...) / drawMeshShadow(...) there. When no Light3D
     * casts shadows but
     * drawers are registered, the legacy directional light is
     * used as the shadow source.
     * @param drawer
     * Render-thread callback retained until its token is removed.
     * @return Non-zero owner token, or zero when
     * drawer is empty.
     * @details Render-thread affine. The callback must not add/remove shadow drawers
     * or
     * reenter RenderSystem3D. Keep the token and remove it before destroying any
     * state captured by the callback.
     * Registration performs no per-frame allocation.
     */
    using ShadowExtraDrawer =
        /** @brief Void. */
        std::function<void(Graphics &gfx, const glm::mat4 &lightVP,
                           const Camera3D::Data &cam)>;
    /** @brief Adds shadow extra drawer. */
    [[nodiscard]] static uint64_t addShadowExtraDrawer(ShadowExtraDrawer drawer);

    /**
     * @brief Remove one shadow callback before destroying its captured state.
     * @param token Token
     * returned by addShadowExtraDrawer; zero/missing tokens are ignored.
     * @details Render-thread affine and must
     * not be called from a shadow callback.
     */
    static void removeShadowExtraDrawer(uint64_t token);

    /** @brief Legacy single directional light used when no enabled Light3D exists. */
    static void setDirectionalLight(float dx, float dy, float dz, float r, float g, float b);

private:
    enum class CanvasShadows { Disabled, Directional };
    static void renderToCanvasImpl(Graphics& gfx, Canvas* target, Camera3D* camera, uint32_t reflectionCaptureMask,
                                   float lodDistanceScale, bool includeTransparent, bool useClusteredLighting,
                                   Texture* skyFaceTexture, Mesh* skyQuad, float skyFaceTextureScale,
                                   CanvasShadows shadows, bool includePrimitives);
};

}  // namespace eve::graphics
