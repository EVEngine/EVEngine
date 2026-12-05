#pragma once
#include "common/Export.h"


#include "action/ActionCameraBlock.h"
#include "common/Module.h"
#include "common/Result.h"
#include "common/PcgPhotoModeApply.h"

#include <glm/glm.hpp>

#include <array>
#include <cstdint>
#include <deque>
#include <string>
#include <string_view>
#include <vector>

namespace eve::graphics {
class Camera3D;
class Canvas;
class Graphics;
}
namespace eve::platform_event {
class PlatformEvent;
}
namespace eve::scene {
class SceneNodeRef;
}

namespace eve::camera_editing {
class CameraDocumentRuntime;
}

namespace eve::camera {

/**
 * @brief Serializable gameplay camera framing for story push/pop restore.
 * @remarks Captures mode, active rig, follow/orbit parameters and the live smoothed pose.
 */
struct CameraFramingSnapshot {
    std::string mode = "follow";
    std::string activeRig;
    float       targetX = 0.f;
    float       targetY = 0.f;
    float       targetZ = 0.f;
    float       offsetX = 0.f;
    float       offsetY = 2.f;
    float       offsetZ = 6.f;
    float       lookAheadX = 0.f;
    float       lookAheadY = 0.f;
    float       lookAheadZ = 0.f;
    float       radius = 10.f;
    float       azimuth = 45.f;
    float       elevation = 30.f;
    float       yaw = 0.f;
    float       pitch = 0.f;
    float       fov = 60.f;
    float       smooth = 6.f;
    float       positionSmooth = 6.f;
    float       targetSmooth = 6.f;
    float       maxSpeed = 0.f;
    float       eyeX = 0.f;
    float       eyeY = 0.f;
    float       eyeZ = 0.f;
    float       lookX = 0.f;
    float       lookY = 0.f;
    float       lookZ = 0.f;
    bool        directorEnabled = false;
    bool        timelinePlaying = false;
};

/** @brief Last evaluated camera state for runtime diagnostics and scene overlays. */
struct CameraDebugState {
    std::string activeRig;
    glm::vec3   eye{0.f};
    glm::vec3   look{0.f};
    glm::vec2   composition{0.f};
    glm::vec3   probeStart{0.f};
    glm::vec3   probeEnd{0.f};
    glm::vec3   probeLimit{0.f};
    float       blendWeight = 1.f;
    float       fov         = 60.f;
    float       probeRadius = 0.f;
    int         bodyId      = -1;
    /** @brief The alternate sight line, from zero for right, one for left, and two for above. */
    int  occlusionCandidate = -1;
    bool probeValid         = false;
    bool obstructed         = false;
};

/** @brief Reusable world-space camera shake settings. */
struct CameraShakeProfile {
    float        position      = 0.f;
    float        rotation      = 0.f;
    float        fov           = 0.f;
    float        duration      = 0.3f;
    float        frequency     = 37.f;
    float        attack        = 0.f;
    float        decayExponent = 1.f;
    float        innerRadius   = 0.f;
    float        outerRadius   = 10.f;
    unsigned int channels      = 1;
};

/** @brief Complete Pcg photo-mode post-processing state retained across render-pipeline projections. */
struct PcgPhotoModePostFxState {
    float postFxExposure = 13.5f;
    int64_t postFxExposureMode = 0;
    bool depthOfFieldActive = true;
    bool autoDepthOfFieldFocus = true;
    float focusDistance = 100.f;
    float aperture = 16.f;
    float focalLength = 50.f;
    int64_t kernelSize = 1;
    int64_t savedFocusMode = 0;
    int64_t focusModeHdrp = 0;
    int64_t focusModeUrp = 0;
    int64_t qualityHdrp = 1;
    float nearBlurStart = 0.f;
    float nearBlurEnd = 0.1f;
    float farBlurStart = 200.f;
    float farBlurEnd = 2000.f;
    float blurStartUrp = 2.f;
    float blurEndUrp = 1000.f;
    float maximumBlurRadius = 1.f;
    bool highQualityUrp = false;
};

/**
 * @brief 3D 摄像机控制器（eve.Camera / eve.CameraController）。
 *
 * 驱动一个 graphics::Camera3D，内置多种方便玩家使用的视角行为：
 *   - follow      自动追踪目标（第三人称跟随，镜头挂在 target + offset）
 *   - orbit       自动盘旋（绕 target 公转，azimuth 按 orbitSpeed 自动旋转）
 *   - topdown     俯视（从 target 正上方往下拍，仍用透视）
 *   - ortho       纯正交俯视（同 topdown 站位，投影切到 Camera3D 正交）
 *   - firstperson 第一人称（eye 位于 target，用 yaw/pitch 控制朝向）
 *   - cinematic   过场/自动切换视角（在一组命名 View 之间平滑插值）
 *   - lockon      锁定：看向 target 与 secondaryTarget 中点，站在玩家身后
 *
 * 所有行为都经过统一的指数阻尼平滑（setSmooth，对应"平滑移动"），
 * 也支持 maxSpeed 限速避免抖动，snap() 可立即到位不做平滑。
 */
class EVENGINE_API_WORLD CameraController : public action::IActionCameraCueSink, public IPhotoModeFieldSink {
public:
    /** @brief Camera controller. */
    CameraController();
    /** @brief Camera controller. */
    ~CameraController() override;

    /** @brief Opt this controller into or out of action camera-cue dispatch. */
    void setActionCuesEnabled(bool enabled);
    /** @brief Return whether this controller is currently registered for action cues. */
    [[nodiscard]] bool getActionCuesEnabled() const;
    /** @brief Accept every project-defined camera cue while explicitly enabled. */
    [[nodiscard]] bool supports(const LogicalId& cue) const noexcept override;
    /** @brief Convert one action cue into deterministic positional, rotational and FOV impulses. */
    [[nodiscard]] Result<void> trigger(const action::ActionCameraCueBinding& binding,
                                       const action::ActionNotifyContext& context) override;

    // --- 绑定要驱动的摄像机 ---
    /** @brief Sets the camera. */
    void                setCamera(graphics::Camera3D* cam);
    /** @brief Returns the camera. */
    graphics::Camera3D* getCamera() const;

    // --- 目标 / 观察锚点 ---
    /** @brief Sets the target. */
    void setTarget(float x, float y, float z);
    /** @brief Follow a stable scene-node handle. nullptr restores explicit coordinates. */
    void  setTargetNode(scene::SceneNodeRef* node);
    /** @brief Returns the target x. */
    float getTargetX() const;
    /** @brief Returns the target y. */
    float getTargetY() const;
    /** @brief Returns the target z. */
    float getTargetZ() const;
    /** @brief follow：摄像机相对 target 的偏移（默认 (0, 2, 6)）。 */
    void setOffset(float x, float y, float z);
    /** @brief follow：额外的视线前移点（可让镜头看向玩家前方）。 */
    void setLookAhead(float x, float y, float z);
    /**
     * @brief Store a world-space lock-on look target for mode "lockon".
     * @remarks Combat uniquely owns lock identity; this controller only retains coordinates for one apply.
     */
    void setSecondaryTarget(float x, float y, float z);
    /** @brief Forget the lock-on look target; lockon then falls back to offset/yaw follow. */
    void clearSecondaryTarget();

    /**
     * @brief Widen the vertical FOV to frame both lock-on targets in the output viewport.
     * @param aspect Viewport width divided by height. Zero disables automatic framing.
     * @param margin Fraction of each half-screen reserved as padding, from zero to less than one.
     * @param maxFov Maximum automatic vertical FOV in degrees. The base FOV is always preserved.
     * @return Success or a diagnostic describing the invalid settings.
     */
    Result<void> setLockOnFraming(float aspect, float margin, float maxFov);
    /** @brief Return whether a lock-on look target is currently stored. */
    [[nodiscard]] bool hasSecondaryTarget() const noexcept { return hasSecondaryTarget_; }
    float              getSecondaryTargetX() const;
    /** @brief Returns the secondary target y. */
    float              getSecondaryTargetY() const;
    /** @brief Returns the secondary target z. */
    float              getSecondaryTargetZ() const;

    // --- 视角模式 ---
    /** @brief Sets the mode. */
    void        setMode(const std::string& mode);
    /** @brief Returns the mode. */
    std::string getMode() const;

    // --- orbit / topdown / ortho 参数 ---
    /** @brief Sets the radius. */
    void                                                 setRadius(float r);  // orbit 半径 / topdown·ortho 高度
    /** @brief Return the current orbit radius. */ float getRadius() const { return radius_; }
    /** @brief Set inclusive orbit zoom limits atomically. */
    [[nodiscard]] Result<void> setRadiusLimits(float minimum, float maximum);
    /** @brief Return the minimum orbit radius. */ float getMinimumRadius() const { return minimumRadius_; }
    /** @brief Return the maximum orbit radius. */ float getMaximumRadius() const { return maximumRadius_; }
    /** @brief Sets the azimuth. */
    void setAzimuth(float deg);           // orbit 方位角
    /** @brief Sets the elevation. */
    void setElevation(float deg);         // orbit 仰角
    /** @brief Sets the orbit speed. */
    void setOrbitSpeed(float degPerSec);  // 自动盘旋转速
    /**
     * @brief Vertical world span for mode "ortho" (Camera3D::setOrthographic).
     * @param height Full orthographic height; must be finite and > 0.
     */
    void setOrthoHeight(float height);
    /** @brief Return the orthographic height used by mode "ortho". */
    float getOrthoHeight() const { return orthoHeight_; }

    // --- firstperson 参数 ---
    /** @brief Sets the yaw. */
    void setYaw(float deg);
    /** @brief Sets the pitch. */
    void setPitch(float deg);
    /** @brief Applies device-independent yaw, pitch and zoom deltas. */
    void addInput(float yawDeltaDeg, float pitchDeltaDeg, float zoomDelta);

    /** @brief Register or revoke this controller as the sole photo-mode camera authority. */
    void setPhotoModeAuthority(bool enabled);
    /** @brief Return whether this controller currently publishes photo-mode camera fields. */
    bool getPhotoModeAuthority() const noexcept{return photoModeAuthority_;}
    /** @brief Return whether this controller owns a photo-mode camera assignment. */
    PhotoModeFieldAcceptance acceptsPhotoModeField(const PhotoModeAssignment& assignment) const noexcept override;
    /** @brief Apply one camera assignment atomically to this controller and its bound Camera3D. */
    [[nodiscard]] Result<void> applyPhotoModeField(const PhotoModeAssignment& assignment) override;
    /** @brief Set finite camera roll in degrees. */
    [[nodiscard]] Result<void> setCameraRoll(float degrees);
    /** @brief Return current camera roll in degrees. */
    float getCameraRoll() const noexcept{return cameraRollDeg_;}
    /** @brief Return Pcg's signed culling-distance adjustment. */
    float getPcgCullingDistance() const noexcept{return pcgCullingDistance_;}
    /** @brief Return the complete retained Pcg post-processing state. */
    const PcgPhotoModePostFxState& getPcgPostFxState() const noexcept{return pcgPostFxState_;}
    // --- framing / lens ---
    /** @brief Screen-space composition offset, expressed as normalized view fractions. */
    void setComposition(float screenX, float screenY);
    /** @brief Dead-zone radius in world units around the tracked target. */
    void  setDeadZone(float radius);
    /** @brief Sets the fov. */
    void  setFov(float degrees);
    /** @brief Returns the fov. */
    float getFov() const;

    // --- 平滑 ---
    /** @brief Sets the smooth. */
    void setSmooth(float damping);  // 每秒指数阻尼，越大越跟手
    /** @brief Sets the position smooth. */
    void setPositionSmooth(float damping);
    /** @brief Sets the target smooth. */
    void setTargetSmooth(float damping);
    /** @brief Sets the max speed. */
    void setMaxSpeed(float unitsPerSec);  // 0 = 不限速
    /** @brief Snap. */
    void snap();                          // 立即应用当前目标视角

    /** @brief Reset tracked target, damping, blend and obstruction history after a teleport, then snap. */
    void resetMotion();
    /** @brief Get the last camera pose, composition, collision probe and blend weight. */
    [[nodiscard]] CameraDebugState captureDebugState() const;

    // --- obstruction / collision ---
    /** @brief Enables swept-sphere obstruction against boxes registered below. */
    void setCollisionEnabled(bool enabled);
    /** @brief Sets the collision radius. */
    void setCollisionRadius(float radius);
    /** @brief Configure alternate sight lines in world units. Zero disables the respective offset. */
    Result<void> setOcclusionOffsets(float lateral, float vertical);
    /** @brief Sets the collision recovery. */
    void setCollisionRecovery(float damping);
    /** @brief Sets the Box3D category mask used by dynamic obstruction queries. */
    void setCollisionMask(uint64_t maskBits);
    /** @brief Excludes one Box3D body id, normally the followed player body. */
    void setCollisionIgnoredBody(int bodyId);
    /** @brief Clears collision boxes. */
    void clearCollisionBoxes();
    /** @brief Adds collision box. */
    void addCollisionBox(float minX, float minY, float minZ, float maxX, float maxY, float maxZ);
    /** @brief True when obstructed. */
    bool isObstructed() const;
    /** @brief Returns the collision body id. */
    int  getCollisionBodyId() const;

    // --- camera rigs / director ---
    /** @brief Adds rig. */
    bool addRig(const std::string& name, const std::string& mode, int priority);
    /** @brief Removes rig. */
    bool removeRig(const std::string& name);
    /** @brief Sets the rig priority. */
    bool setRigPriority(const std::string& name, int priority);
    /** @brief Sets the rig enabled. */
    bool setRigEnabled(const std::string& name, bool enabled);
    /** @brief Stores the controller's current framing/lens parameters in a rig preset. */
    bool        saveRigState(const std::string& name);
    /** @brief Activate rig. */
    bool        activateRig(const std::string& name, float blendTime);
    /** @brief Configure a transition. Empty source or destination matches any rig. */
    Result<void> setRigTransition(const std::string& source, const std::string& destination, float duration,
                                  const std::string& curve);
    /** @brief Select a rig using authored transition rules. */
    Result<void> transitionToRig(const std::string& name);
    /** @brief Assign a rig to an inclusive world-space box. Higher priority zones win. */
    Result<void> setRigZone(const std::string& id, const std::string& rig, int priority, float minX, float minY,
                            float minZ, float maxX, float maxY, float maxZ);
    /** @brief Remove a camera zone. */
    Result<void> removeRigZone(const std::string& id);
    /** @brief Set the zone query position independently of the framing target. */
    Result<void> setZoneAnchor(float x, float y, float z);
    /** @brief Resume querying zones at the tracked scene node or manual follow target. */
    void clearZoneAnchor();
    /** @brief Extra world-space distance before handing off out of the current zone. */
    Result<void> setZoneExitMargin(float distance);
    /** @brief Return the zone selected by the automatic director. */
    std::string getActiveZone() const;
    /** @brief Returns the active rig. */
    std::string getActiveRig() const;

    // --- additive modifiers ---
    /** @brief Adds a damped positional/rotational camera impulse. */
    void addImpulse(float positionAmplitude, float rotationAmplitude, float duration, unsigned int seed = 0);
    /** @brief Adds fov impulse. */
    void addFovImpulse(float degrees, float duration);
    /** @brief Clears impulses. */
    void clearImpulses();

    /** @brief Set the mask of spatial shake channels this camera receives. */
    void setShakeChannels(unsigned int channels);
    /** @brief Start a reusable shake with linear radial falloff. Invalid profiles are rejected. */
    Result<void> addSpatialShake(const CameraShakeProfile& profile, float x, float y, float z, unsigned int seed);

    // --- cinematic / 自动切换视角 ---
    /** @brief Adds view. */
    void addView(const std::string& name, float ex, float ey, float ez, float tx, float ty, float tz);
    /**
     * @brief Insert or replace a named cinematic view including FOV.
     * @cost Constant; amortised over the next blend or story move.
     */
    [[nodiscard]] Result<void> setView(const std::string& name, float ex, float ey, float ez, float tx, float ty,
                                       float tz, float fov);
    /** @brief Switch to. */
    bool switchTo(const std::string& name, float blendTime);
    /** @brief Play sequence. */
    void playSequence(float stepTime);  // 每隔 stepTime 秒切换到下一个 View
    /** @brief Stops sequence. */
    void stopSequence();
    /** @brief True when playing. */
    bool isPlaying() const;

    /**
     * @brief Snapshot gameplay framing so a story director can restore it later.
     * @cost Constant copy of scalar framing state.
     */
    [[nodiscard]] CameraFramingSnapshot captureFraming() const;
    /**
     * @brief Restore a previously captured framing, optionally blending from the live pose.
     * @cost One pose evaluation plus an optional blend setup.
     */
    [[nodiscard]] Result<void> restoreFraming(const CameraFramingSnapshot& snapshot, float blendTime);
    /** @brief Pause or resume priority-rig director selection (story cameras need this off). */
    void setDirectorEnabled(bool enabled);
    /** @brief Apply the current priority rule outside of a gameplay update. */
    void selectPriorityRig();
    /** @brief Return whether the priority-rig director is selecting rigs. */
    [[nodiscard]] bool getDirectorEnabled() const noexcept { return directorEnabled_; }

    // --- timeline / events ---
    /** @brief Clears timeline. */
    void        clearTimeline();
    /** @brief Adds timeline cut. */
    bool        addTimelineCut(float time, const std::string& rigName, float blendTime);
    /** @brief Add a timeline cut with an explicit blend curve. */
    Result<void> addTimelineCutWithCurve(float time, const std::string& rigName, float blendTime,
                                         const std::string& curve);
    /** @brief Edit an existing cut's curve without moving the playhead. */
    Result<void> editTimelineCut(float currentTime, float time, const std::string& rigName, float blendTime,
                                 const std::string& curve);
    /** @brief Insert or update one automation key, resampling the current playhead. */
    Result<void> setTimelineFloat(float time, const std::string& property, float value);
    /** @brief Select look-at or tangent orientation and optionally use path-length timing. */
    Result<void> setTimelineRail(const std::string& orientation, bool constantSpeed);
    /** @brief Whether a transition curve name is supported. */
    static bool isBlendCurve(const std::string& curve);
    /** @brief Adds timeline event. */
    bool        addTimelineEvent(float time, const std::string& name, const std::string& data);
    /** @brief Adds a linearly interpolated camera property key. */
    bool        addTimelineFloat(float time, const std::string& property, float value);
    /** @brief Check whether a camera scalar track is supported by the runtime. */
    static bool isTimelineFloatProperty(const std::string& property);
    /** @brief Insert or replace a cinematic spline pose at a time in seconds. */
    Result<void> setTimelinePose(float time, float ex, float ey, float ez, float tx, float ty, float tz);
    /** @brief Sets the event sink. */
    void        setEventSink(platform_event::PlatformEvent* sink);
    /** @brief Play timeline. */
    void        playTimeline(bool loop);
    /** @brief Pause timeline. */
    void        pauseTimeline();
    /** @brief Stops timeline. */
    void        stopTimeline();
    /** @brief Seeks timeline. */
    void        seekTimeline(float time, bool fireEvents = false);
    /** @brief True when timeline playing. */
    bool        isTimelinePlaying() const;
    /** @brief Whether timeline playback loops at the end. */
    bool getTimelineLoop() const { return timelineLoop_; }
    /** @brief Return the camera rig captured before the first timeline cut. */
    std::string getTimelineStartRig() const { return timelineStartRig_; }
    /** @brief Returns the timeline time. */
    float       getTimelineTime() const;
    /** @brief Consume timeline event. */
    std::string consumeTimelineEvent();
    /** @brief Returns the timeline event data. */
    std::string getTimelineEventData() const;
    /** @brief Returns the pending timeline event count. */
    int         getPendingTimelineEventCount() const;
    /** @brief Returns the timeline duration. */
    float       getTimelineDuration() const;
    /** @brief Returns the rig count. */
    int         getRigCount() const;
    /** @brief Serializes rigs and timeline data as a versioned JSON asset. */
    std::string serializeAsset() const;
    /** @brief Replaces rigs and timeline data from a versioned JSON asset. */
    bool        deserializeAsset(const std::string& json);

    // --- 每帧驱动 ---
    /** @brief Updates . */
    void update(float dt);

private:
    friend class eve::camera_editing::CameraDocumentRuntime;
    void replaceAuthoredState(CameraController&& candidate);

    struct View {
        std::string name;
        glm::vec3   eye{0.f};
        glm::vec3   target{0.f};
        float       fov = 60.f;
        bool        rail = false;
    };

    struct Rig {
        std::string name;
        std::string mode;
        int         priority = 0;
        bool        enabled  = true;
        glm::vec3   target{0.f};
        glm::vec3   offset{0.f, 2.f, 6.f};
        glm::vec3   lookAhead{0.f};
        glm::vec2   composition{0.f};
        float       radius    = 10.f;
        float       azimuth   = 45.f;
        float       elevation = 30.f;
        float       yaw       = 0.f;
        float       pitch     = 0.f;
        float       fov       = 60.f;
        float       smooth    = 6.f;
        float       maxSpeed  = 0.f;
    };

    enum class BlendCurve { Smoothstep, Linear, EaseIn, EaseOut };
    struct RigTransition {
        std::string source;
        std::string destination;
        float       duration = 0.25f;
        BlendCurve  curve    = BlendCurve::Smoothstep;
    };

    struct RigZone {
        std::string id;
        std::string rig;
        int         priority;
        glm::vec3   min;
        glm::vec3   max;
    };

    struct CollisionBox {
        glm::vec3 min{0.f};
        glm::vec3 max{0.f};
    };
    struct Impulse {
        float        positionAmplitude = 0.f;
        float        rotationAmplitude = 0.f;
        float        duration          = 0.f;
        float        age               = 0.f;
        unsigned int seed              = 0;
        float        fovAmplitude      = 0.f;
        CameraShakeProfile spatial;
        glm::vec3          source{0.f};
        bool               spatialized = false;
    };
    struct TimelineCut {
        float       time = 0.f;
        std::string rig;
        float       blend = 0.f;
        BlendCurve  curve = BlendCurve::Smoothstep;
    };
    struct TimelineEvent {
        float       time = 0.f;
        std::string name;
        std::string data;
        bool        fired = false;
    };
    struct TimelineFloat {
        float       time = 0.f;
        std::string property;
        float       value = 0.f;
    };

    struct RailSample {
        float  time;
        double distance;
    };
    struct RailCache {
        std::array<std::vector<TimelineFloat>, 6> tracks;
        std::vector<RailSample>                   lengths;
        bool                                      dirty = true;
    };

    View        desired() const;
    View        transitionSource() const;
    void        applyView(View v);
    void        easeToward(const View& v, float dt);
    void        updateTrackedTarget();
    void        updateDirector();
    /** @brief Find the highest-priority enabled rig.
     * @ownership Borrowed from this controller.
     * @lifetime Valid until the rig collection changes or the controller is destroyed.
     */
    const Rig* priorityRig() const;
    /** @brief Find the highest-priority eligible zone.
     * @ownership Borrowed from this controller.
     * @lifetime Valid until the zone collection changes or the controller is destroyed.
     */
    const RigZone*             selectZone() const;
    void                       resampleAuthoredEdit();
    bool                       startRig(const std::string& name, float duration, BlendCurve curve);
    void                       evaluateTimelineAt(float time);
    void                       resetTimelineEvaluation();
    void                       emitTimelineEventsThrough(float time, bool emit);
    void                       sampleTimelineSegment(float time);
    static std::string_view    blendCurveName(BlendCurve curve);
    static bool                parseBlendCurve(const std::string& name, BlendCurve& curve);
    void        applyCollision(View& v, float dt);
    float                      probeDistance(const View& v, int& bodyId) const;
    void                       clampFinalEye(View& v);
    bool                       findClearView(View& view);
    void                       frameLockOnTargets(View& v) const;
    glm::vec3                  cameraUp(const glm::vec3& forward) const;
    void        applyModifiers(View& v, float dt);
    void        updateTimeline(float dt);
    void        evaluateTimelineFloats();
    bool                       sampleTimelineFloat(const std::string& property, float& value) const;
    bool                       sampleTimelinePose(View& view) const;
    void                       prepareRail() const;
    float                      railTime(float time) const;
    static bool                sampleRailTrack(const std::vector<TimelineFloat>& track, float time, float& value);
    glm::vec3                  sampleRailEye(float time, glm::vec3 fallback) const;
    float                      blendWeight() const;
    void                       storeProbe(const View& view, float distance, float nearest);
    void        emitTimelineEvent(const TimelineEvent& marker);
    static bool validMode(const std::string& mode);
    [[nodiscard]] Result<void> applyPcgPostFx(const PhotoModeAssignment& assignment);
    void projectPcgPostFx();

    graphics::Camera3D* cam_ = nullptr;
    bool                    appliedOrthographic_ = false;
    bool photoModeAuthority_ = false;
    float cameraRollDeg_ = 0.f;
    float pcgCullingDistance_ = 0.f;
    PcgPhotoModePostFxState pcgPostFxState_{};

    std::string mode_ = "follow";

    glm::vec3   target_{0.f, 0.f, 0.f};
    std::string targetNodeHost_;
    std::string targetNodeId_;
    glm::vec3   offset_{0.f, 2.f, 6.f};
    glm::vec3   lookAhead_{0.f, 0.f, 0.f};
    glm::vec3   secondaryTarget_{0.f};
    bool        hasSecondaryTarget_ = false;
    float       lockOnAspect_       = 0.f;
    float       lockOnMargin_       = 0.f;
    float       lockOnMaxFov_       = 90.f;

    float radius_        = 10.f;
    float minimumRadius_ = 0.01f;
    float maximumRadius_ = 100000.f;
    float orthoHeight_   = 20.f;
    float azimuthDeg_    = 45.f;
    float elevationDeg_  = 30.f;
    float orbitSpeedDeg_ = 20.f;

    float     yawDeg_   = 0.f;
    float     pitchDeg_ = 0.f;
    glm::vec2 composition_{0.f};
    float     deadZone_ = 0.f;
    glm::vec3 deadZoneTarget_{0.f};
    bool      deadZoneInitialized_ = false;
    float     fovDeg_              = 60.f;

    float smooth_         = 6.f;
    float positionSmooth_ = 6.f;
    float targetSmooth_   = 6.f;
    float maxSpeed_       = 0.f;
    bool  initialized_    = false;
    View  cur_{};

    bool                      collisionEnabled_  = false;
    float                     collisionRadius_   = 0.25f;
    float                     collisionRecovery_ = 4.f;
    float                     collisionDistance_ = -1.f;
    bool                      obstructed_        = false;
    uint64_t                  collisionMask_     = UINT64_MAX;
    int                       collisionIgnoredBody_ = -1;
    int                       collisionBodyId_      = -1;
    std::vector<CollisionBox> collisionBoxes_;
    glm::vec2                 occlusionOffsets_{0.f};
    int                       occlusionCandidate_ = -1;

    std::vector<Rig>     rigs_;
    std::vector<RigTransition> rigTransitions_;
    std::vector<RigZone>       rigZones_;
    std::string                activeZone_;
    std::string                zoneFallbackRig_;
    glm::vec3                  manualZoneAnchor_{0.f};
    glm::vec3                  trackedZoneAnchor_{0.f};
    glm::vec3                  explicitZoneAnchor_{0.f};
    float                      zoneExitMargin_        = 0.f;
    bool                       hasExplicitZoneAnchor_ = false;
    bool                       hasTrackedZoneAnchor_  = false;
    std::string          activeRig_;
    bool                 directorEnabled_ = false;
    std::vector<Impulse> impulses_;
    unsigned int               shakeChannels_ = ~0u;
    CameraDebugState           debug_{};
    bool                       timelineSampled_ = false;

    // cinematic
    std::vector<View> views_;
    int               viewIndex_ = -1;
    bool              playing_   = false;
    float             stepTime_  = 3.f;
    float             timer_     = 0.f;
    bool              blending_  = false;
    bool              liveBlend_     = false;
    bool              rigCutPending_ = false;
    BlendCurve        blendCurve_    = BlendCurve::Smoothstep;
    View              blendFrom_{};
    View              blendTo_{};
    float             blendT_   = 0.f;
    float             blendDur_ = 1.f;

    std::vector<TimelineCut>   timelineCuts_;
    std::vector<TimelineEvent> timelineEvents_;
    std::vector<TimelineFloat> timelineFloats_;
    mutable RailCache                               railCache_;
    bool                                            railTangent_       = false;
    bool                                            railConstantSpeed_ = false;
    platform_event::PlatformEvent*                  eventSink_        = nullptr;
    float                      timelineTime_     = 0.f;
    float                                           timelineRigTime_   = 0.f;
    std::size_t                                     nextTimelineCut_   = 0;
    std::string                                     timelineStartRig_;
    float                      timelineDuration_ = 0.f;
    bool                       timelinePlaying_  = false;
    bool                       timelineLoop_     = false;
    std::deque<std::pair<std::string, std::string>> pendingTimelineEvents_;
    std::string                consumedTimelineEventData_;
};

/**
 * @brief 摄像机模块命名空间（eve.Camera）。主要职责是把 CameraController 绑定进脚本。
 */
class Camera : public Module {
public:
    Module_REG(Camera);
    /** @brief Constructs a Camera. */
    Camera()           = default;
    /** @brief Releases Camera resources. */
    ~Camera() override = default;
    /** @brief Render two independently selected 3D cameras into separate viewports.
     * @ownership Graphics, controllers and canvases are borrowed.
     * @lifetime All inputs must remain valid for the duration of this call.
     */
    Result<void> renderSplit(graphics::Graphics* gfx, CameraController* first, graphics::Canvas* firstCanvas,
                             CameraController* second, graphics::Canvas* secondCanvas, bool sideBySide, float ratio);
};

}  // namespace eve::camera
