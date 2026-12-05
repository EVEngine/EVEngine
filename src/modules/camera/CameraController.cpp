#include "camera/CameraController.h"
#include "camera/CinemaDirector.h"
#include "camera/PcgCarCameraSetup.h"
#include "camera/PcgFreeCamera.h"

#include "camera/CameraController2D.h"
#include "common/CameraObstruction.h"
#include "common/Capability.h"
#include "common/Json.h"
#include "common/SquirrelBinding.h"
#include "graphics/Canvas.h"
#include "graphics/Graphics.h"
#include "graphics/RenderSystem3D.h"
#include "platform_event/PlatformEvent.h"
#include "scene/SceneNodeRef.h"

#include <simplesquirrel/simplesquirrel.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <sstream>
#include <utility>

namespace eve::camera {

namespace {

constexpr float                  cameraCollisionClearance = 0.02f;
const std::array<std::string, 5> timelineProperties{"fov", "radius", "smooth", "compositionX", "compositionY"};
const std::array<std::string, 6> poseProperties{"eyeX", "eyeY", "eyeZ", "lookX", "lookY", "lookZ"};

std::string jsonString(std::string_view value) {
    std::ostringstream out;
    out << '"';
    for (const unsigned char c : value) {
        switch (c) {
            case '"': out << "\\\""; break;
            case '\\': out << "\\\\"; break;
            case '\b': out << "\\b"; break;
            case '\f': out << "\\f"; break;
            case '\n': out << "\\n"; break;
            case '\r': out << "\\r"; break;
            case '\t': out << "\\t"; break;
            default:
                if (c < 0x20)
                    out << "\\u00" << "0123456789abcdef"[c >> 4] << "0123456789abcdef"[c & 0xf];
                else
                    out << static_cast<char>(c);
        }
    }
    out << '"';
    return out.str();
}

glm::vec3 jsonVec3(eve::json::Value value, glm::vec3 fallback) {
    if (!value.isArray() || value.size() != 3) return fallback;
    return {value.at(0).asFloat(fallback.x), value.at(1).asFloat(fallback.y),
            value.at(2).asFloat(fallback.z)};
}

}  // namespace

Module_IMPL(Camera, new Camera());

CameraController::CameraController() = default;

CameraController::~CameraController() {
    cap::removeListener<action::IActionCameraCueSink>(this);
    if (photoModeAuthority_) cap::removeListener<IPhotoModeFieldSink>(this);
}

bool CameraController::getActionCuesEnabled() const {
    for (std::size_t index = 0; index < cap::listenerCount<action::IActionCameraCueSink>(); ++index)
        if (cap::listenerAt<action::IActionCameraCueSink>(index) == this) return true;
    return false;
}

void CameraController::setActionCuesEnabled(bool enabled) {
    const bool current = getActionCuesEnabled();
    if (enabled && !current)
        cap::addListener<action::IActionCameraCueSink>(this);
    else if (!enabled && current)
        cap::removeListener<action::IActionCameraCueSink>(this);
}

bool CameraController::supports(const LogicalId&) const noexcept { return getActionCuesEnabled(); }

Result<void> CameraController::trigger(const action::ActionCameraCueBinding& binding,
                                       const action::ActionNotifyContext&) {
    addImpulse(static_cast<float>(binding.positionAmplitude), static_cast<float>(binding.rotationAmplitude),
               static_cast<float>(binding.duration.seconds()), binding.seed);
    addFovImpulse(static_cast<float>(binding.fovAmplitude), static_cast<float>(binding.duration.seconds()));
    return Result<void>::success(Status::success(StatusCode::Applied));
}

void CameraController::setPhotoModeAuthority(bool enabled){
 if(enabled==photoModeAuthority_)return;
 if(enabled)cap::addListener<IPhotoModeFieldSink>(this);else cap::removeListener<IPhotoModeFieldSink>(this);
 photoModeAuthority_=enabled;
}
PhotoModeFieldAcceptance CameraController::acceptsPhotoModeField(const PhotoModeAssignment&a)const noexcept{
 return a.domain==PhotoModeDomain::Camera||a.domain==PhotoModeDomain::PostFx?PhotoModeFieldAcceptance::Accepted:PhotoModeFieldAcceptance::Rejected;
}
Result<void> CameraController::setCameraRoll(float degrees){
 if(!std::isfinite(degrees))return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
  "camera roll must be finite","camera.photoMode.roll"));
 cameraRollDeg_=degrees;
 if(cam_){
  glm::vec3 eye(cam_->getEyeX(),cam_->getEyeY(),cam_->getEyeZ());
  glm::vec3 target(cam_->getTargetX(),cam_->getTargetY(),cam_->getTargetZ());
  glm::vec3 forward=target-eye;const float length=glm::length(forward);
  if(length>1e-6f){forward/=length;glm::vec3 up(0,1,0);if(std::abs(glm::dot(forward,up))>0.999f)up={0,0,-1};
   glm::vec3 right=glm::normalize(glm::cross(forward,up));up=glm::normalize(glm::cross(right,forward));
   const float roll=glm::radians(cameraRollDeg_);up=up*std::cos(roll)+right*std::sin(roll);cam_->setUp(up.x,up.y,up.z);}
 }
 return Result<void>::success();
}
Result<void> CameraController::applyPhotoModeField(const PhotoModeAssignment&a){
 auto bad=[&](const std::string&m){return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,m,a.field,{},"camera.photoMode"));};
 if(!cam_)return bad("photo-mode camera authority requires a bound Camera3D");
 if(a.domain==PhotoModeDomain::PostFx)return applyPcgPostFx(a);
 if(a.domain!=PhotoModeDomain::Camera)return bad("unsupported photo-mode camera domain");
 auto number=std::get_if<float>(&a.value);if(!number||!std::isfinite(*number))return bad("camera field requires a finite float");
 if(a.field=="m_fieldOfView"){if(*number<=0||*number>=180)return bad("field of view must be in (0,180)");fovDeg_=*number;cam_->setFov(*number);}
 else if(a.field=="m_pcgCullinDistance"){pcgCullingDistance_=*number;const float distance=std::max(0.f,cam_->getFarClip()+*number);for(int layer=0;layer<32;++layer)cam_->setLayerCullDistance(layer,distance);}
 else if(a.field=="m_cameraAperture"){if(*number<=0)return bad("camera aperture must be positive");cam_->setPhysicalLens(*number,cam_->getFocalLength());}
 else if(a.field=="m_cameraFocalLength"){if(*number<=0)return bad("camera focal length must be positive");cam_->setPhysicalLens(cam_->getAperture(),*number);}
 else if(a.field=="m_cameraRoll")return setCameraRoll(*number);
 else if(a.field=="m_farClipPlane"){if(*number<=cam_->getNearClip())return bad("far clip must exceed near clip");cam_->setClipPlanes(cam_->getNearClip(),*number);const float distance=std::max(0.f,*number+pcgCullingDistance_);for(int layer=0;layer<32;++layer)cam_->setLayerCullDistance(layer,distance);}
 else return bad("unsupported photo-mode camera field");
 return Result<void>::success();
}

Result<void> CameraController::applyPcgPostFx(const PhotoModeAssignment&a){
 auto bad=[&](const std::string&m){return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,m,a.field,{},"camera.photoMode.postFx"));};
 PcgPhotoModePostFxState next=pcgPostFxState_;
 auto number=std::get_if<float>(&a.value);auto integer=std::get_if<int64_t>(&a.value);auto flag=std::get_if<bool>(&a.value);
 auto finitePositive=[&](float* target){if(!number||!std::isfinite(*number)||*number<=0.f)return false;*target=*number;return true;};
 auto finiteNonNegative=[&](float* target){if(!number||!std::isfinite(*number)||*number<0.f)return false;*target=*number;return true;};
 if(a.field=="m_postFXExposure"){if(!number||!std::isfinite(*number))return bad("exposure requires a finite float");next.postFxExposure=*number;}
 else if(a.field=="m_postFXExposureMode"){if(!integer||*integer<0)return bad("exposure mode requires a non-negative integer");next.postFxExposureMode=*integer;}
 else if(a.field=="m_dofActive"){if(!flag)return bad("depth-of-field active requires a bool");next.depthOfFieldActive=*flag;}
 else if(a.field=="m_autoDOFFocus"){if(!flag)return bad("automatic focus requires a bool");next.autoDepthOfFieldFocus=*flag;}
 else if(a.field=="m_dofFocusDistance"){if(!finitePositive(&next.focusDistance))return bad("focus distance must be positive and finite");}
 else if(a.field=="m_dofAperture"){if(!finitePositive(&next.aperture))return bad("aperture must be positive and finite");}
 else if(a.field=="m_dofFocalLength"){if(!finitePositive(&next.focalLength))return bad("focal length must be positive and finite");}
 else if(a.field=="m_dofKernelSize"){if(!integer||*integer<0||*integer>3)return bad("kernel size must be in [0,3]");next.kernelSize=*integer;}
 else if(a.field=="m_savedDofFocusMode"){if(!integer||*integer<0)return bad("saved focus mode requires a non-negative integer");next.savedFocusMode=*integer;}
 else if(a.field=="m_dofFocusModeHDRP"){if(!integer||*integer<0)return bad("HDRP focus mode requires a non-negative integer");next.focusModeHdrp=*integer;}
 else if(a.field=="m_dofFocusModeURP"){if(!integer||*integer<0)return bad("URP focus mode requires a non-negative integer");next.focusModeUrp=*integer;}
 else if(a.field=="m_dofQualityHDRP"){if(!integer||*integer<0)return bad("HDRP quality requires a non-negative integer");next.qualityHdrp=*integer;}
 else if(a.field=="m_dofNearBlurStart"){if(!finiteNonNegative(&next.nearBlurStart))return bad("near blur start must be finite and non-negative");}
 else if(a.field=="m_dofNearBlurEnd"){if(!finiteNonNegative(&next.nearBlurEnd))return bad("near blur end must be finite and non-negative");}
 else if(a.field=="m_dofFarBlurStart"){if(!finiteNonNegative(&next.farBlurStart))return bad("far blur start must be finite and non-negative");}
 else if(a.field=="m_dofFarBlurEnd"){if(!finiteNonNegative(&next.farBlurEnd))return bad("far blur end must be finite and non-negative");}
 else if(a.field=="m_dofStartBlurURP"){if(!finiteNonNegative(&next.blurStartUrp))return bad("URP blur start must be finite and non-negative");}
 else if(a.field=="m_dofEndBlurURP"){if(!finiteNonNegative(&next.blurEndUrp))return bad("URP blur end must be finite and non-negative");}
 else if(a.field=="m_dofMaxRadiusBlur"){if(!finiteNonNegative(&next.maximumBlurRadius))return bad("maximum blur radius must be finite and non-negative");}
 else if(a.field=="m_dofHighQualityURP"){if(!flag)return bad("URP high quality requires a bool");next.highQualityUrp=*flag;}
 else return bad("unsupported photo-mode post-processing field");
 pcgPostFxState_=next;projectPcgPostFx();return Result<void>::success();
}

void CameraController::projectPcgPostFx(){
 if(!cam_)return;
 const auto&s=pcgPostFxState_;
 cam_->setExposure(s.postFxExposure);
 cam_->setAutoExposure(s.postFxExposureMode!=0);
 cam_->setPhysicalLens(s.aperture,s.focalLength);
 if(!s.depthOfFieldActive){cam_->clearDepthOfField();return;}
 const float urpRange=std::max(0.01f,s.blurEndUrp-s.blurStartUrp);
 const float hdrpRange=std::max(0.01f,s.farBlurStart-s.nearBlurEnd);
 const float focusRange=s.focusModeUrp==0?urpRange:hdrpRange;
 const float qualityScale=(s.highQualityUrp?1.5f:1.f)*(1.f+0.25f*float(s.qualityHdrp));
 const float blurPixels=std::max(0.01f,s.maximumBlurRadius*qualityScale*float(s.kernelSize+1));
 cam_->setDepthOfField(s.focusDistance,blurPixels,focusRange);
}
void CameraController::setCamera(graphics::Camera3D* cam) {
    if (cam_ != cam) appliedOrthographic_ = false;
    cam_ = cam;
}

graphics::Camera3D* CameraController::getCamera() const { return cam_; }

void CameraController::setTarget(float x, float y, float z) {
    targetNodeHost_.clear();
    targetNodeId_.clear();
    target_ = glm::vec3(x, y, z);
    manualZoneAnchor_     = target_;
    hasTrackedZoneAnchor_ = false;
}

void CameraController::setTargetNode(scene::SceneNodeRef* node) {
    targetNodeHost_ = node ? node->getHostName() : std::string();
    targetNodeId_   = node ? node->getNodeId() : std::string();
    hasTrackedZoneAnchor_ = false;
}

float CameraController::getTargetX() const { return target_.x; }
float CameraController::getTargetY() const { return target_.y; }
float CameraController::getTargetZ() const { return target_.z; }

void CameraController::setOffset(float x, float y, float z) { offset_ = glm::vec3(x, y, z); }

void CameraController::setLookAhead(float x, float y, float z) { lookAhead_ = glm::vec3(x, y, z); }

void CameraController::setSecondaryTarget(float x, float y, float z) {
    secondaryTarget_    = glm::vec3(x, y, z);
    hasSecondaryTarget_ = true;
}

void CameraController::clearSecondaryTarget() {
    secondaryTarget_    = glm::vec3(0.f);
    hasSecondaryTarget_ = false;
}

Result<void> CameraController::setLockOnFraming(float aspect, float margin, float maxFov) {
    if (!std::isfinite(aspect) || aspect < 0.f || !std::isfinite(margin) || margin < 0.f || margin >= 1.f ||
        !std::isfinite(maxFov) || maxFov < 1.f || maxFov > 179.f)
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                       "Invalid lock-on framing settings", "camera.setLockOnFraming"));
    lockOnAspect_ = aspect;
    lockOnMargin_ = margin;
    lockOnMaxFov_ = maxFov;
    return Result<void>::success();
}

float CameraController::getSecondaryTargetX() const { return secondaryTarget_.x; }
float CameraController::getSecondaryTargetY() const { return secondaryTarget_.y; }
float CameraController::getSecondaryTargetZ() const { return secondaryTarget_.z; }

bool CameraController::validMode(const std::string& mode) {
    return mode == "follow" || mode == "orbit" || mode == "topdown" || mode == "ortho" || mode == "firstperson" ||
           mode == "cinematic" || mode == "lockon";
}

void CameraController::setMode(const std::string& mode) {
    if (!validMode(mode)) return;
    if (appliedOrthographic_ && mode != "ortho" && cam_) {
        cam_->setPerspective();
        appliedOrthographic_ = false;
    }
    mode_ = mode;
}

void CameraController::setOrthoHeight(float height) {
    if (!std::isfinite(height) || height <= 0.f) return;
    orthoHeight_ = height;
}

std::string CameraController::getMode() const { return mode_; }

void CameraController::setRadius(float r) { radius_ = glm::clamp(r, minimumRadius_, maximumRadius_); }
Result<void> CameraController::setRadiusLimits(float minimum, float maximum) {
    if (!std::isfinite(minimum) || !std::isfinite(maximum) || minimum <= 0.f || maximum < minimum)
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument, "camera radius limits are invalid", "camera.radiusLimits"));
    minimumRadius_ = minimum; maximumRadius_ = maximum; radius_ = glm::clamp(radius_, minimum, maximum);
    return Result<void>::success();
}
void CameraController::setAzimuth(float deg) { azimuthDeg_ = deg; }
void CameraController::setElevation(float deg) { elevationDeg_ = glm::clamp(deg, -89.f, 89.f); }
void CameraController::setOrbitSpeed(float degPerSec) { orbitSpeedDeg_ = degPerSec; }

void CameraController::setYaw(float deg) { yawDeg_ = deg; }
void CameraController::setPitch(float deg) { pitchDeg_ = glm::clamp(deg, -89.f, 89.f); }
void CameraController::addInput(float yawDeltaDeg, float pitchDeltaDeg, float zoomDelta) {
    yawDeg_ += yawDeltaDeg;
    azimuthDeg_ += yawDeltaDeg;
    setPitch(pitchDeg_ + pitchDeltaDeg);
    setElevation(elevationDeg_ + pitchDeltaDeg);
    setRadius(radius_ + zoomDelta);
}

void CameraController::setComposition(float screenX, float screenY) {
    composition_ = glm::clamp(glm::vec2(screenX, screenY), glm::vec2(-0.9f), glm::vec2(0.9f));
}

void  CameraController::setDeadZone(float radius) { deadZone_ = std::max(0.f, radius); }
void  CameraController::setFov(float degrees) { fovDeg_ = glm::clamp(degrees, 1.f, 179.f); }
float CameraController::getFov() const { return fovDeg_; }

void CameraController::setSmooth(float damping) {
    smooth_         = std::max(0.f, damping);
    positionSmooth_ = smooth_;
    targetSmooth_   = smooth_;
}
void CameraController::setPositionSmooth(float damping) { positionSmooth_ = std::max(0.f, damping); }
void CameraController::setTargetSmooth(float damping) { targetSmooth_ = std::max(0.f, damping); }

void CameraController::setMaxSpeed(float unitsPerSec) { maxSpeed_ = std::max(0.f, unitsPerSec); }

void CameraController::setCollisionEnabled(bool enabled) { collisionEnabled_ = enabled; }
void CameraController::setCollisionRadius(float radius) { collisionRadius_ = std::max(0.f, radius); }
Result<void> CameraController::setOcclusionOffsets(float lateral, float vertical) {
    if (!std::isfinite(lateral) || !std::isfinite(vertical) || lateral < 0.f || vertical < 0.f)
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                       "Occlusion offsets must be finite and nonnegative",
                                                       "camera.setOcclusionOffsets"));
    occlusionOffsets_   = {lateral, vertical};
    occlusionCandidate_ = -1;
    return Result<void>::success();
}

void CameraController::setCollisionRecovery(float damping) { collisionRecovery_ = std::max(0.f, damping); }
void CameraController::setCollisionMask(uint64_t maskBits) { collisionMask_ = maskBits; }
void CameraController::setCollisionIgnoredBody(int bodyId) { collisionIgnoredBody_ = bodyId; }
void CameraController::clearCollisionBoxes() { collisionBoxes_.clear(); }
void CameraController::addCollisionBox(float minX, float minY, float minZ, float maxX, float maxY, float maxZ) {
    CollisionBox b;
    b.min = glm::min(glm::vec3(minX, minY, minZ), glm::vec3(maxX, maxY, maxZ));
    b.max = glm::max(glm::vec3(minX, minY, minZ), glm::vec3(maxX, maxY, maxZ));
    collisionBoxes_.push_back(b);
}
bool CameraController::isObstructed() const { return obstructed_; }
int CameraController::getCollisionBodyId() const { return collisionBodyId_; }

bool CameraController::addRig(const std::string& name, const std::string& mode, int priority) {
    if (name.empty() || !validMode(mode)) return false;
    for (const auto& rig : rigs_)
        if (rig.name == name) return false;
    Rig rig;
    rig.name     = name;
    rig.mode     = mode;
    rig.priority = priority;
    rigs_.push_back(rig);
    saveRigState(name);
    directorEnabled_ = true;
    return true;
}

bool CameraController::removeRig(const std::string& name) {
    auto it = std::find_if(rigs_.begin(), rigs_.end(), [&](const Rig& r) { return r.name == name; });
    if (it == rigs_.end()) return false;
    rigs_.erase(it);
    std::erase_if(rigZones_, [&](const RigZone& zone) { return zone.rig == name; });
    std::erase_if(rigTransitions_,
                  [&](const RigTransition& rule) { return rule.source == name || rule.destination == name; });
    if (activeRig_ == name) activeRig_.clear();
    return true;
}

bool CameraController::setRigPriority(const std::string& name, int priority) {
    for (auto& rig : rigs_)
        if (rig.name == name) {
            rig.priority = priority;
            return true;
        }
    return false;
}

bool CameraController::setRigEnabled(const std::string& name, bool enabled) {
    for (auto& rig : rigs_)
        if (rig.name == name) {
            rig.enabled = enabled;
            return true;
        }
    return false;
}

bool CameraController::saveRigState(const std::string& name) {
    for (auto& rig : rigs_) {
        if (rig.name != name) continue;
        rig.target      = target_;
        rig.offset      = offset_;
        rig.lookAhead   = lookAhead_;
        rig.composition = composition_;
        rig.radius      = radius_;
        rig.azimuth     = azimuthDeg_;
        rig.elevation   = elevationDeg_;
        rig.yaw         = yawDeg_;
        rig.pitch       = pitchDeg_;
        rig.fov         = fovDeg_;
        rig.smooth      = smooth_;
        rig.maxSpeed    = maxSpeed_;
        return true;
    }
    return false;
}

bool CameraController::activateRig(const std::string& name, float blendTime) {
    if (!startRig(name, blendTime, BlendCurve::Smoothstep)) return false;
    timelineSampled_ = false;
    nextTimelineCut_ = 0;
    timelineStartRig_.clear();
    return true;
}

Result<void> CameraController::setRigTransition(const std::string& source, const std::string& destination,
                                                float duration, const std::string& curve) {
    const auto known = [&](const std::string& name) {
        return name.empty() ||
               std::any_of(rigs_.begin(), rigs_.end(), [&](const Rig& rig) { return rig.name == name; });
    };
    if (!std::isfinite(duration) || duration < 0.f || !known(source) || !known(destination))
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                       "Invalid rig transition settings", "camera.setRigTransition"));
    BlendCurve selected;
    if (!parseBlendCurve(curve, selected))
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                       "Invalid rig transition settings", "camera.setRigTransition"));
    const auto rule = std::find_if(rigTransitions_.begin(), rigTransitions_.end(), [&](const RigTransition& existing) {
        return existing.source == source && existing.destination == destination;
    });
    if (rule == rigTransitions_.end())
        rigTransitions_.push_back({source, destination, duration, selected});
    else
        *rule = {source, destination, duration, selected};
    return Result<void>::success();
}

Result<void> CameraController::transitionToRig(const std::string& name) {
    const RigTransition* best     = nullptr;
    int                  bestRank = -1;
    for (const auto& rule : rigTransitions_) {
        if ((!rule.source.empty() && rule.source != activeRig_) ||
            (!rule.destination.empty() && rule.destination != name))
            continue;
        const int rank = (!rule.source.empty() ? 1 : 0) + (!rule.destination.empty() ? 2 : 0);
        if (rank > bestRank) {
            best     = &rule;
            bestRank = rank;
        }
    }
    if (!startRig(name, initialized_ ? (best ? best->duration : .25f) : 0.f,
                  best ? best->curve : BlendCurve::Smoothstep))
        return Result<void>::failure(Diagnostic::error(
            DiagnosticCode::NotFound, "Destination rig does not exist or is disabled", "camera.transitionToRig"));
    timelineSampled_ = false;
    nextTimelineCut_ = 0;
    timelineStartRig_.clear();
    return Result<void>::success();
}

Result<void> CameraController::setRigZone(const std::string& id, const std::string& rig, int priority, float minX,
                                          float minY, float minZ, float maxX, float maxY, float maxZ) {
    const std::array coordinates{minX, minY, minZ, maxX, maxY, maxZ};
    if (id.empty() || minX >= maxX || minY >= maxY || minZ >= maxZ ||
        !std::all_of(coordinates.begin(), coordinates.end(), [](float value) { return std::isfinite(value); }) ||
        std::none_of(rigs_.begin(), rigs_.end(), [&](const Rig& value) { return value.name == rig; }))
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                       "Invalid rig zone identifier, bounds, or rig reference",
                                                       "camera.setRigZone"));
    RigZone    zone{id, rig, priority, {minX, minY, minZ}, {maxX, maxY, maxZ}};
    const auto existing =
        std::find_if(rigZones_.begin(), rigZones_.end(), [&](const RigZone& other) { return other.id == id; });
    if (existing == rigZones_.end())
        rigZones_.push_back(std::move(zone));
    else
        *existing = std::move(zone);
    return Result<void>::success();
}

Result<void> CameraController::removeRigZone(const std::string& id) {
    if (std::erase_if(rigZones_, [&](const RigZone& zone) { return zone.id == id; }) == 0)
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::NotFound, "Rig zone does not exist", "camera.removeRigZone"));
    return Result<void>::success();
}

Result<void> CameraController::setZoneAnchor(float x, float y, float z) {
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z))
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "Zone anchor must be finite", "camera.setZoneAnchor"));
    explicitZoneAnchor_    = {x, y, z};
    hasExplicitZoneAnchor_ = true;
    return Result<void>::success();
}

void CameraController::clearZoneAnchor() { hasExplicitZoneAnchor_ = false; }

Result<void> CameraController::setZoneExitMargin(float distance) {
    if (!std::isfinite(distance) || distance < 0.f)
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                       "Zone exit margin must be finite and nonnegative",
                                                       "camera.setZoneExitMargin"));
    zoneExitMargin_ = distance;
    return Result<void>::success();
}

std::string CameraController::getActiveZone() const { return activeZone_; }

bool CameraController::parseBlendCurve(const std::string& name, BlendCurve& curve) {
    for (const auto value : {BlendCurve::Smoothstep, BlendCurve::Linear, BlendCurve::EaseIn, BlendCurve::EaseOut}) {
        if (name == blendCurveName(value)) {
            curve = value;
            return true;
        }
    }
    return false;
}

bool CameraController::isBlendCurve(const std::string& name) {
    BlendCurve curve;
    return parseBlendCurve(name, curve);
}

std::string_view CameraController::blendCurveName(BlendCurve curve) {
    switch (curve) {
        case BlendCurve::Linear: return "linear";
        case BlendCurve::EaseIn: return "easeIn";
        case BlendCurve::EaseOut: return "easeOut";
        case BlendCurve::Smoothstep: return "smoothstep";
    }
    return "smoothstep";
}

bool CameraController::startRig(const std::string& name, float blendTime, BlendCurve curve) {
    if (!std::isfinite(blendTime) || blendTime < 0.f) return false;
    auto it = std::find_if(rigs_.begin(), rigs_.end(), [&](const Rig& r) { return r.name == name && r.enabled; });
    if (it == rigs_.end()) return false;
    const View from = transitionSource();
    activeRig_      = name;
    setMode(it->mode);
    target_         = it->target;
    offset_         = it->offset;
    lookAhead_      = it->lookAhead;
    composition_    = it->composition;
    radius_         = it->radius;
    azimuthDeg_     = it->azimuth;
    elevationDeg_   = it->elevation;
    yawDeg_         = it->yaw;
    pitchDeg_       = it->pitch;
    fovDeg_         = it->fov;
    setSmooth(it->smooth);
    maxSpeed_              = it->maxSpeed;
    blending_              = blendTime > 0.f;
    liveBlend_             = blending_;
    rigCutPending_         = !blending_;
    blendCurve_            = curve;
    blendFrom_             = from;
    blendDur_              = blendTime;
    blendT_                = 0.f;
    return true;
}

std::string CameraController::getActiveRig() const { return activeRig_; }

void CameraController::addImpulse(float positionAmplitude, float rotationAmplitude, float duration, unsigned int seed) {
    if (duration <= 0.f || (positionAmplitude <= 0.f && rotationAmplitude <= 0.f)) return;
    impulses_.push_back(
        {std::max(0.f, positionAmplitude), std::max(0.f, rotationAmplitude), duration, 0.f, seed, 0.f, {}, {}, false});
}
void CameraController::addFovImpulse(float degrees, float duration) {
    if (duration <= 0.f || degrees == 0.f) return;
    impulses_.push_back({0.f, 0.f, duration, 0.f, 0u, degrees, {}, {}, false});
}
void CameraController::setShakeChannels(unsigned int channels) { shakeChannels_ = channels; }

Result<void> CameraController::addSpatialShake(const CameraShakeProfile& profile, float x, float y, float z,
                                               unsigned int seed) {
    const std::array values{profile.position,
                            profile.rotation,
                            profile.fov,
                            profile.duration,
                            profile.frequency,
                            profile.attack,
                            profile.decayExponent,
                            profile.innerRadius,
                            profile.outerRadius,
                            x,
                            y,
                            z};
    if (!std::all_of(values.begin(), values.end(), [](float value) { return std::isfinite(value); }) ||
        profile.duration <= 0.f || profile.frequency < 0.f || profile.attack < 0.f ||
        profile.attack >= profile.duration || profile.decayExponent <= 0.f || profile.innerRadius < 0.f ||
        profile.outerRadius <= profile.innerRadius || profile.channels == 0u)
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                       "Invalid spatial shake profile or source position",
                                                       "camera.addSpatialShake"));

    Impulse impulse;
    impulse.positionAmplitude = profile.position;
    impulse.rotationAmplitude = profile.rotation;
    impulse.fovAmplitude      = profile.fov;
    impulse.duration          = profile.duration;
    impulse.seed              = seed;
    impulse.spatial           = profile;
    impulse.source            = {x, y, z};
    impulse.spatialized       = true;
    impulses_.push_back(impulse);
    return Result<void>::success();
}

void CameraController::clearImpulses() { impulses_.clear(); }

void CameraController::addView(const std::string& name, float ex, float ey, float ez, float tx, float ty, float tz) {
    View v;
    v.name   = name;
    v.eye    = glm::vec3(ex, ey, ez);
    v.target = glm::vec3(tx, ty, tz);
    v.fov    = fovDeg_;
    views_.push_back(v);
}

Result<void> CameraController::setView(const std::string& name, float ex, float ey, float ez, float tx, float ty,
                                       float tz, float fov) {
    if (name.empty())
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "view name is required", "camera.setView"));
    if (!std::isfinite(ex) || !std::isfinite(ey) || !std::isfinite(ez) || !std::isfinite(tx) || !std::isfinite(ty) ||
        !std::isfinite(tz) || !std::isfinite(fov))
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "view pose must be finite", "camera.setView"));
    if (fov <= 0.f || fov >= 180.f)
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "view fov must be in (0,180)", "camera.setView"));
    for (auto& view : views_) {
        if (view.name == name) {
            view.eye    = glm::vec3(ex, ey, ez);
            view.target = glm::vec3(tx, ty, tz);
            view.fov    = fov;
            return Result<void>::success();
        }
    }
    View v;
    v.name   = name;
    v.eye    = glm::vec3(ex, ey, ez);
    v.target = glm::vec3(tx, ty, tz);
    v.fov    = fov;
    views_.push_back(v);
    return Result<void>::success();
}

CameraFramingSnapshot CameraController::captureFraming() const {
    CameraFramingSnapshot snap;
    snap.mode             = mode_;
    snap.activeRig        = activeRig_;
    snap.targetX          = target_.x;
    snap.targetY          = target_.y;
    snap.targetZ          = target_.z;
    snap.offsetX          = offset_.x;
    snap.offsetY          = offset_.y;
    snap.offsetZ          = offset_.z;
    snap.lookAheadX       = lookAhead_.x;
    snap.lookAheadY       = lookAhead_.y;
    snap.lookAheadZ       = lookAhead_.z;
    snap.radius           = radius_;
    snap.azimuth          = azimuthDeg_;
    snap.elevation        = elevationDeg_;
    snap.yaw              = yawDeg_;
    snap.pitch            = pitchDeg_;
    snap.fov              = fovDeg_;
    snap.smooth           = smooth_;
    snap.positionSmooth   = positionSmooth_;
    snap.targetSmooth     = targetSmooth_;
    snap.maxSpeed         = maxSpeed_;
    snap.eyeX             = cur_.eye.x;
    snap.eyeY             = cur_.eye.y;
    snap.eyeZ             = cur_.eye.z;
    snap.lookX            = cur_.target.x;
    snap.lookY            = cur_.target.y;
    snap.lookZ            = cur_.target.z;
    snap.directorEnabled  = directorEnabled_;
    snap.timelinePlaying  = timelinePlaying_;
    return snap;
}

Result<void> CameraController::restoreFraming(const CameraFramingSnapshot& snapshot, float blendTime) {
    if (!validMode(snapshot.mode))
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "snapshot mode is unsupported", "camera.restoreFraming"));
    if (!std::isfinite(blendTime) || blendTime < 0.f)
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "blendTime must be finite and >= 0",
                              "camera.restoreFraming"));
    if (!std::isfinite(snapshot.targetX) || !std::isfinite(snapshot.targetY) || !std::isfinite(snapshot.targetZ) ||
        !std::isfinite(snapshot.offsetX) || !std::isfinite(snapshot.offsetY) || !std::isfinite(snapshot.offsetZ) ||
        !std::isfinite(snapshot.lookAheadX) || !std::isfinite(snapshot.lookAheadY) ||
        !std::isfinite(snapshot.lookAheadZ) || !std::isfinite(snapshot.radius) || !std::isfinite(snapshot.azimuth) ||
        !std::isfinite(snapshot.elevation) || !std::isfinite(snapshot.yaw) || !std::isfinite(snapshot.pitch) ||
        !std::isfinite(snapshot.fov) || !std::isfinite(snapshot.smooth) || !std::isfinite(snapshot.positionSmooth) ||
        !std::isfinite(snapshot.targetSmooth) || !std::isfinite(snapshot.maxSpeed) || !std::isfinite(snapshot.eyeX) ||
        !std::isfinite(snapshot.eyeY) || !std::isfinite(snapshot.eyeZ) || !std::isfinite(snapshot.lookX) ||
        !std::isfinite(snapshot.lookY) || !std::isfinite(snapshot.lookZ))
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "snapshot framing must be finite",
                              "camera.restoreFraming"));

    const View from = transitionSource();
    stopSequence();
    setMode(snapshot.mode);
    activeRig_      = snapshot.activeRig;
    target_         = glm::vec3(snapshot.targetX, snapshot.targetY, snapshot.targetZ);
    offset_         = glm::vec3(snapshot.offsetX, snapshot.offsetY, snapshot.offsetZ);
    lookAhead_      = glm::vec3(snapshot.lookAheadX, snapshot.lookAheadY, snapshot.lookAheadZ);
    radius_         = snapshot.radius;
    azimuthDeg_     = snapshot.azimuth;
    elevationDeg_   = snapshot.elevation;
    yawDeg_         = snapshot.yaw;
    pitchDeg_       = snapshot.pitch;
    setFov(snapshot.fov);
    setSmooth(snapshot.smooth);
    positionSmooth_ = std::max(0.f, snapshot.positionSmooth);
    targetSmooth_   = std::max(0.f, snapshot.targetSmooth);
    maxSpeed_        = std::max(0.f, snapshot.maxSpeed);
    directorEnabled_ = snapshot.directorEnabled;
    timelinePlaying_ = snapshot.timelinePlaying;

    if (blendTime > 0.f) {
        liveBlend_     = true;
        blendCurve_    = BlendCurve::Smoothstep;
        rigCutPending_ = false;
        blendFrom_     = initialized_ ? from
                                      : View{"", glm::vec3(snapshot.eyeX, snapshot.eyeY, snapshot.eyeZ),
                                         glm::vec3(snapshot.lookX, snapshot.lookY, snapshot.lookZ), snapshot.fov};
        blendDur_  = blendTime;
        blendT_    = 0.f;
        blending_  = true;
    } else {
        blending_ = false;
        snap();
    }
    return Result<void>::success();
}

void CameraController::setDirectorEnabled(bool enabled) { directorEnabled_ = enabled; }

bool CameraController::switchTo(const std::string& name, float blendTime) {
    int idx = -1;
    for (int i = 0; i < static_cast<int>(views_.size()); ++i) {
        if (views_[i].name == name) {
            idx = i;
            break;
        }
    }
    if (idx < 0) return false;

    timelineSampled_ = false;
    blendFrom_       = transitionSource();
    liveBlend_       = false;
    blendCurve_      = BlendCurve::Smoothstep;
    rigCutPending_   = false;
    blendTo_   = views_[idx];
    viewIndex_ = idx;

    if (blendTime > 0.f) {
        blending_ = true;
        blendDur_ = blendTime;
        blendT_   = 0.f;
    } else {
        blending_ = false;
        blendDur_ = 1.f;
        blendT_   = 0.f;
    }
    return true;
}

void CameraController::playSequence(float stepTime) {
    playing_  = true;
    stepTime_ = stepTime > 0.f ? stepTime : 1.f;
    timer_    = 0.f;
    if (!blending_ && views_.empty()) return;
    if (viewIndex_ < 0 || viewIndex_ >= static_cast<int>(views_.size())) {
        switchTo(views_.front().name, 0.f);
    }
}

void CameraController::stopSequence() { playing_ = false; }

bool CameraController::isPlaying() const { return playing_; }

void CameraController::clearTimeline() {
    stopTimeline();
    timelineCuts_.clear();
    timelineEvents_.clear();
    timelineFloats_.clear();
    railCache_.dirty = true;
    pendingTimelineEvents_.clear();
    timelineDuration_ = 0.f;
}

bool CameraController::isTimelineFloatProperty(const std::string& property) {
    return std::find(timelineProperties.begin(), timelineProperties.end(), property) != timelineProperties.end() ||
           std::find(poseProperties.begin(), poseProperties.end(), property) != poseProperties.end();
}

bool CameraController::addTimelineFloat(float time, const std::string& property, float value) {
    if (!std::isfinite(time) || time < 0.f || !std::isfinite(value) || !isTimelineFloatProperty(property)) return false;
    timelineFloats_.push_back({time, property, value});
    railCache_.dirty = true;
    std::stable_sort(timelineFloats_.begin(), timelineFloats_.end(), [](const auto& a, const auto& b) {
        return a.time < b.time;
    });
    timelineDuration_ = std::max(timelineDuration_, time);
    return true;
}

Result<void> CameraController::setTimelinePose(float time, float ex, float ey, float ez, float tx, float ty, float tz) {
    const std::array values{ex, ey, ez, tx, ty, tz};
    if (!std::isfinite(time) || time < 0.f ||
        !std::all_of(values.begin(), values.end(), [](float value) { return std::isfinite(value); }))
        return Result<void>::failure(Diagnostic::error(
            DiagnosticCode::InvalidArgument, "Timeline pose requires a finite nonnegative time and finite coordinates",
            "camera.setTimelinePose"));

    std::erase_if(timelineFloats_, [time](const TimelineFloat& key) {
        return key.time == time &&
               std::find(poseProperties.begin(), poseProperties.end(), key.property) != poseProperties.end();
    });
    for (std::size_t index = 0; index < values.size(); ++index)
        addTimelineFloat(time, poseProperties[index], values[index]);
    return Result<void>::success();
}

bool CameraController::addTimelineCut(float time, const std::string& rigName, float blendTime) {
    return addTimelineCutWithCurve(time, rigName, blendTime, "smoothstep").ok();
}

Result<void> CameraController::addTimelineCutWithCurve(float time, const std::string& rigName, float blendTime,
                                                       const std::string& curve) {
    BlendCurve selected;
    if (!std::isfinite(time) || !std::isfinite(blendTime) || !std::isfinite(time + blendTime) || time < 0.f ||
        blendTime < 0.f || !parseBlendCurve(curve, selected))
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                       "Invalid timeline cut time, rig, duration, or curve",
                                                       "camera.addTimelineCutWithCurve"));
    const bool known = std::any_of(rigs_.begin(), rigs_.end(), [&](const Rig& r) { return r.name == rigName; });
    if (!known)
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                       "Invalid timeline cut time, rig, duration, or curve",
                                                       "camera.addTimelineCutWithCurve"));
    const auto insertion = std::upper_bound(timelineCuts_.begin(), timelineCuts_.end(), time,
                                            [](float at, const TimelineCut& cut) { return at < cut.time; });
    timelineCuts_.insert(insertion, {time, rigName, blendTime, selected});
    timelineDuration_ = std::max(timelineDuration_, time + blendTime);
    timelineSampled_  = false;
    return Result<void>::success();
}

Result<void> CameraController::editTimelineCut(float currentTime, float time, const std::string& rigName,
                                               float blendTime, const std::string& curve) {
    BlendCurve selected;
    if (!std::isfinite(time) || !std::isfinite(blendTime) || !std::isfinite(time + blendTime) || time < 0.f ||
        blendTime < 0.f || !parseBlendCurve(curve, selected))
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                       "Invalid timeline cut time, duration, or curve",
                                                       "camera.editTimelineCut"));
    const auto cut = std::find_if(timelineCuts_.begin(), timelineCuts_.end(), [&](const TimelineCut& entry) {
        return entry.time == currentTime && entry.rig == rigName;
    });
    if (cut == timelineCuts_.end())
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::NotFound, "Timeline cut does not exist", "camera.editTimelineCut"));
    cut->time  = time;
    cut->blend = blendTime;
    cut->curve = selected;
    std::stable_sort(timelineCuts_.begin(), timelineCuts_.end(),
                     [](const TimelineCut& a, const TimelineCut& b) { return a.time < b.time; });
    timelineDuration_ = 0.f;
    for (const auto& key : timelineCuts_) timelineDuration_ = std::max(timelineDuration_, key.time + key.blend);
    for (const auto& key : timelineEvents_) timelineDuration_ = std::max(timelineDuration_, key.time);
    for (const auto& key : timelineFloats_) timelineDuration_ = std::max(timelineDuration_, key.time);
    resampleAuthoredEdit();
    return Result<void>::success();
}

Result<void> CameraController::setTimelineFloat(float time, const std::string& property, float value) {
    if (!addTimelineFloat(time, property, value))
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument, "Invalid camera automation key",
                                                       "camera.setTimelineFloat"));
    // addTimelineFloat inserts after older keys at the same time. Keep exactly the new value.
    const auto latest   = std::find_if(timelineFloats_.rbegin(), timelineFloats_.rend(), [&](const TimelineFloat& key) {
        return key.time == time && key.property == property;
    });
    const auto retained = latest.base() - 1;
    timelineFloats_.erase(
        std::remove_if(timelineFloats_.begin(), retained,
                       [&](const TimelineFloat& key) { return key.time == time && key.property == property; }),
        retained);
    resampleAuthoredEdit();
    return Result<void>::success();
}

void CameraController::resampleAuthoredEdit() {
    const bool wasPlaying = timelinePlaying_;
    seekTimeline(timelineTime_, false);
    if (wasPlaying) playTimeline(timelineLoop_);
    updateTrackedTarget();
    snap();
}

Result<void> CameraController::setTimelineRail(const std::string& orientation, bool constantSpeed) {
    if (orientation != "lookAt" && orientation != "tangent")
        return Result<void>::failure(Diagnostic::error(
            DiagnosticCode::InvalidArgument, "Rail orientation must be lookAt or tangent", "camera.setTimelineRail"));
    railTangent_       = orientation == "tangent";
    railConstantSpeed_ = constantSpeed;
    railCache_.dirty   = true;
    return Result<void>::success();
}

bool CameraController::addTimelineEvent(float time, const std::string& name, const std::string& data) {
    if (!std::isfinite(time) || time < 0.f || name.empty()) return false;
    timelineEvents_.push_back({time, name, data, false});
    std::stable_sort(timelineEvents_.begin(), timelineEvents_.end(),
                     [](const TimelineEvent& a, const TimelineEvent& b) { return a.time < b.time; });
    timelineDuration_ = std::max(timelineDuration_, time);
    return true;
}

void CameraController::setEventSink(platform_event::PlatformEvent* sink) { eventSink_ = sink; }

void CameraController::playTimeline(bool loop) {
    timelineLoop_    = loop;
    timelinePlaying_ = !timelineCuts_.empty() || !timelineEvents_.empty() || !timelineFloats_.empty();
}
void CameraController::pauseTimeline() { timelinePlaying_ = false; }
void CameraController::stopTimeline() {
    timelinePlaying_ = false;
    if (timelineSampled_ && !timelineCuts_.empty()) blending_ = false;
    timelineTime_    = 0.f;
    timelineSampled_ = false;
    timelineStartRig_.clear();
    nextTimelineCut_ = 0;
    for (auto& event : timelineEvents_) event.fired = false;
}

void CameraController::seekTimeline(float time, bool fireEvents) {
    if (!std::isfinite(time)) return;
    const float sampleTime = glm::clamp(time, 0.f, timelineDuration_);
    resetTimelineEvaluation();
    evaluateTimelineAt(sampleTime);
    for (auto& marker : timelineEvents_) marker.fired = false;
    emitTimelineEventsThrough(sampleTime, fireEvents);
}

bool        CameraController::isTimelinePlaying() const { return timelinePlaying_; }
float       CameraController::getTimelineTime() const { return timelineTime_; }
std::string CameraController::consumeTimelineEvent() {
    if (pendingTimelineEvents_.empty()) return {};
    auto [out, data] = std::move(pendingTimelineEvents_.front());
    pendingTimelineEvents_.pop_front();
    consumedTimelineEventData_ = std::move(data);
    return out;
}
std::string CameraController::getTimelineEventData() const { return consumedTimelineEventData_; }
int CameraController::getPendingTimelineEventCount() const { return static_cast<int>(pendingTimelineEvents_.size()); }
float CameraController::getTimelineDuration() const { return timelineDuration_; }
int CameraController::getRigCount() const { return static_cast<int>(rigs_.size()); }

std::string CameraController::serializeAsset() const {
    std::ostringstream out;
    out << "{\"version\":1,\"rigs\":[";
    bool first = true;
    for (const auto& rig : rigs_) {
        if (!first) out << ',';
        first = false;
        out << "{\"name\":" << jsonString(rig.name) << ",\"mode\":" << jsonString(rig.mode)
            << ",\"priority\":" << rig.priority << ",\"enabled\":" << (rig.enabled ? "true" : "false")
            << ",\"target\":[" << rig.target.x << ',' << rig.target.y << ',' << rig.target.z
            << "],\"offset\":[" << rig.offset.x << ',' << rig.offset.y << ',' << rig.offset.z
            << "],\"lookAhead\":[" << rig.lookAhead.x << ',' << rig.lookAhead.y << ',' << rig.lookAhead.z
            << "],\"composition\":[" << rig.composition.x << ',' << rig.composition.y << "]"
            << ",\"radius\":" << rig.radius << ",\"azimuth\":" << rig.azimuth
            << ",\"elevation\":" << rig.elevation << ",\"yaw\":" << rig.yaw << ",\"pitch\":" << rig.pitch
            << ",\"fov\":" << rig.fov << ",\"smooth\":" << rig.smooth << ",\"maxSpeed\":" << rig.maxSpeed << '}';
    }
    out << "],\"cuts\":[";
    first = true;
    for (const auto& cut : timelineCuts_) {
        if (!first) out << ',';
        first = false;
        out << "{\"time\":" << cut.time << ",\"rig\":" << jsonString(cut.rig) << ",\"blend\":" << cut.blend
            << ",\"curve\":" << jsonString(blendCurveName(cut.curve)) << '}';
    }
    out << "],\"events\":[";
    first = true;
    for (const auto& marker : timelineEvents_) {
        if (!first) out << ',';
        first = false;
        out << "{\"time\":" << marker.time << ",\"name\":" << jsonString(marker.name)
            << ",\"data\":" << jsonString(marker.data) << '}';
    }
    out << "],\"floats\":[";
    first = true;
    for (const auto& key : timelineFloats_) {
        if (!first) out << ',';
        first = false;
        out << "{\"time\":" << key.time << ",\"property\":" << jsonString(key.property)
            << ",\"value\":" << key.value << '}';
    }
    out << "],\"transitions\":[";
    first = true;
    for (const auto& rule : rigTransitions_) {
        if (!first) out << ',';
        first = false;
        out << "{\"source\":" << jsonString(rule.source) << ",\"destination\":" << jsonString(rule.destination)
            << ",\"duration\":" << rule.duration << ",\"curve\":" << jsonString(blendCurveName(rule.curve)) << '}';
    }
    out << "],\"zones\":[";
    first = true;
    for (const auto& zone : rigZones_) {
        if (!first) out << ',';
        first = false;
        out << "{\"id\":" << jsonString(zone.id) << ",\"rig\":" << jsonString(zone.rig)
            << ",\"priority\":" << zone.priority << ",\"min\":[" << zone.min.x << ',' << zone.min.y << ',' << zone.min.z
            << "],\"max\":[" << zone.max.x << ',' << zone.max.y << ',' << zone.max.z << "]}";
    }
    out << "],\"zoneExitMargin\":" << zoneExitMargin_
        << ",\"rail\":{\"orientation\":" << jsonString(railTangent_ ? "tangent" : "lookAt")
        << ",\"constantSpeed\":" << (railConstantSpeed_ ? "true" : "false") << "}}";
    return out.str();
}

bool CameraController::deserializeAsset(const std::string& text) {
    const auto document = eve::json::Document::parse(text);
    const auto root     = document.root();
    if (!root.isObject() || root.getInt("version", 0) != 1) return false;
    std::vector<Rig> newRigs;
    const auto rigs = root.get("rigs");
    if (rigs && !rigs.isArray()) return false;
    for (size_t i = 0; i < rigs.size(); ++i) {
        const auto item = rigs.at(i);
        if (!item.isObject()) return false;
        Rig rig;
        rig.name = item.getString("name");
        rig.mode = item.getString("mode");
        if (rig.name.empty() || !validMode(rig.mode)) return false;
        rig.priority   = item.getInt("priority");
        rig.enabled    = item.getBool("enabled", true);
        rig.target     = jsonVec3(item.get("target"), rig.target);
        rig.offset     = jsonVec3(item.get("offset"), rig.offset);
        rig.lookAhead  = jsonVec3(item.get("lookAhead"), rig.lookAhead);
        const auto composition = item.get("composition");
        if (composition.isArray() && composition.size() == 2)
            rig.composition = {composition.at(0).asFloat(), composition.at(1).asFloat()};
        rig.radius    = item.getFloat("radius", rig.radius);
        rig.azimuth   = item.getFloat("azimuth", rig.azimuth);
        rig.elevation = item.getFloat("elevation", rig.elevation);
        rig.yaw       = item.getFloat("yaw", rig.yaw);
        rig.pitch     = item.getFloat("pitch", rig.pitch);
        rig.fov       = item.getFloat("fov", rig.fov);
        rig.smooth    = item.getFloat("smooth", rig.smooth);
        rig.maxSpeed  = item.getFloat("maxSpeed", rig.maxSpeed);
        newRigs.push_back(std::move(rig));
    }
    CameraController candidate;
    candidate.rigs_ = std::move(newRigs);
    const auto cuts = root.get("cuts");
    if (cuts && !cuts.isArray()) return false;
    for (size_t i = 0; i < cuts.size(); ++i) {
        const auto item = cuts.at(i);
        if (!item.isObject() ||
            !candidate.addTimelineCutWithCurve(item.getFloat("time", -1.f), item.getString("rig"),
                                               item.getFloat("blend", 0.f), item.getString("curve", "smoothstep")))
            return false;
    }
    const auto events = root.get("events");
    if (events && !events.isArray()) return false;
    for (size_t i = 0; i < events.size(); ++i) {
        const auto item = events.at(i);
        if (!item.isObject() ||
            !candidate.addTimelineEvent(item.getFloat("time", -1.f), item.getString("name"), item.getString("data")))
            return false;
    }
    const auto floats = root.get("floats");
    if (floats && !floats.isArray()) return false;
    for (size_t i = 0; i < floats.size(); ++i) {
        const auto item = floats.at(i);
        if (!item.isObject() || !candidate.addTimelineFloat(item.getFloat("time", -1.f), item.getString("property"),
                                                            item.getFloat("value")))
            return false;
    }
    const auto transitions = root.get("transitions");
    if (transitions && !transitions.isArray()) return false;
    for (size_t index = 0; index < transitions.size(); ++index) {
        const auto item = transitions.at(index);
        if (!item.isObject() || !candidate.setRigTransition(item.getString("source"), item.getString("destination"),
                                                            item.getFloat("duration", -1.f), item.getString("curve")))
            return false;
    }
    const auto zones = root.get("zones");
    if (zones && !zones.isArray()) return false;
    for (size_t index = 0; index < zones.size(); ++index) {
        const auto item  = zones.at(index);
        const auto limit = std::numeric_limits<float>::quiet_NaN();
        const auto min   = jsonVec3(item.get("min"), glm::vec3(limit));
        const auto max   = jsonVec3(item.get("max"), glm::vec3(limit));
        if (!item.isObject() ||
            !candidate.setRigZone(item.getString("id"), item.getString("rig"), item.getInt("priority"), min.x, min.y,
                                  min.z, max.x, max.y, max.z))
            return false;
    }
    if (!candidate.setZoneExitMargin(root.getFloat("zoneExitMargin", 0.f))) return false;
    const auto rail = root.get("rail");
    if (rail && (!rail.isObject() ||
                 !candidate.setTimelineRail(rail.getString("orientation", "lookAt"), rail.getBool("constantSpeed"))))
        return false;
    clearTimeline();
    rigs_           = std::move(candidate.rigs_);
    rigTransitions_ = std::move(candidate.rigTransitions_);
    rigZones_       = std::move(candidate.rigZones_);
    zoneExitMargin_ = candidate.zoneExitMargin_;
    activeZone_.clear();
    zoneFallbackRig_.clear();
    railTangent_       = candidate.railTangent_;
    railConstantSpeed_ = candidate.railConstantSpeed_;
    timelineCuts_      = std::move(candidate.timelineCuts_);
    timelineEvents_    = std::move(candidate.timelineEvents_);
    timelineFloats_    = std::move(candidate.timelineFloats_);
    timelineDuration_  = candidate.timelineDuration_;
    activeRig_.clear();
    directorEnabled_ = !rigs_.empty();
    return true;
}

void CameraController::replaceAuthoredState(CameraController&& candidate) {
    const bool wasPlaying       = timelinePlaying_;
    const bool hadTimeline      = timelineSampled_ || wasPlaying;
    const auto previousRig      = activeRig_;
    const auto previousStart    = timelineStartRig_;
    const auto previousTime     = timelineTime_;
    const bool continueBlend    = !hadTimeline && blending_ && liveBlend_;
    const auto previousSource   = blendFrom_;
    const auto previousDuration = blendDur_;
    const auto previousProgress = blendT_;
    const auto previousCurve    = blendCurve_;

    rigs_              = std::move(candidate.rigs_);
    timelineCuts_      = std::move(candidate.timelineCuts_);
    timelineEvents_    = std::move(candidate.timelineEvents_);
    timelineFloats_    = std::move(candidate.timelineFloats_);
    timelineDuration_  = candidate.timelineDuration_;
    railCache_.dirty   = true;
    timelineSampled_   = false;
    nextTimelineCut_   = 0;
    const bool sameRig = startRig(previousRig, 0.f, BlendCurve::Smoothstep);
    if (!sameRig) {
        activeRig_.clear();
        if (const auto* best = priorityRig()) startRig(best->name, 0.f, BlendCurve::Smoothstep);
    }
    timelineStartRig_ = previousStart;
    if (hadTimeline) {
        seekTimeline(previousTime, false);
        if (wasPlaying) playTimeline(timelineLoop_);
    } else if (continueBlend && sameRig) {
        blending_   = true;
        liveBlend_  = true;
        blendFrom_  = previousSource;
        blendDur_   = previousDuration;
        blendT_     = previousProgress;
        blendCurve_ = previousCurve;
    }
    updateTrackedTarget();
    snap();
}

void CameraController::emitTimelineEvent(const TimelineEvent& marker) {
    pendingTimelineEvents_.emplace_back(marker.name, marker.data);
    if (eventSink_) eventSink_->pushData(marker.name, marker.data);
}

bool CameraController::sampleTimelineFloat(const std::string& property, float& value) const {
    const TimelineFloat* before = nullptr;
    const TimelineFloat* after  = nullptr;
    for (const auto& key : timelineFloats_) {
        if (key.property != property) continue;
        if (key.time <= timelineTime_)
            before = &key;
        else if (!after || key.time == after->time)
            after = &key;
        else
            break;
    }
    if (!before && !after) return false;
    if (!before || !after) {
        value = (before ? before : after)->value;
        return true;
    }
    value = glm::mix(before->value, after->value, (timelineTime_ - before->time) / (after->time - before->time));
    return true;
}

bool CameraController::sampleRailTrack(const std::vector<TimelineFloat>& track, float time, float& value) {
    if (track.empty()) return false;
    const auto after = std::upper_bound(track.begin(), track.end(), time,
                                        [](float at, const TimelineFloat& key) { return at < key.time; });
    if (after == track.begin() || after == track.end()) {
        value = after == track.begin() ? track.front().value : track.back().value;
        return true;
    }
    const auto  before     = after - 1;
    const float span       = after->time - before->time;
    const float t          = (time - before->time) / span;
    const float change     = after->value - before->value;
    const float startSlope = before != track.begin()
                                 ? (after->value - (before - 1)->value) * (span / (after->time - (before - 1)->time))
                                 : change;
    const float endSlope   = after + 1 != track.end()
                                 ? ((after + 1)->value - before->value) * (span / ((after + 1)->time - before->time))
                                 : change;
    value                  = glm::mix(before->value, after->value, t * t * (3.f - 2.f * t)) +
            t * (1.f - t) * ((1.f - t) * startSlope - t * endSlope);
    return true;
}

glm::vec3 CameraController::sampleRailEye(float time, glm::vec3 fallback) const {
    for (int axis = 0; axis < 3; ++axis) sampleRailTrack(railCache_.tracks[axis], time, fallback[axis]);
    return fallback;
}

void CameraController::prepareRail() const {
    auto& cache = railCache_;
    if (!cache.dirty) return;
    for (auto& track : cache.tracks) track.clear();
    cache.lengths.clear();
    std::vector<float> times;
    for (const auto& key : timelineFloats_) {
        const auto property = std::find(poseProperties.begin(), poseProperties.end(), key.property);
        if (property == poseProperties.end()) continue;
        const auto axis  = static_cast<std::size_t>(property - poseProperties.begin());
        auto&      track = cache.tracks[axis];
        if (!track.empty() && track.back().time == key.time)
            track.back() = key;
        else
            track.push_back(key);
        if (axis < 3 && (times.empty() || times.back() != key.time)) times.push_back(key.time);
    }
    if (!times.empty() && (railConstantSpeed_ || railTangent_)) {
        auto previous = glm::dvec3(sampleRailEye(times.front(), glm::vec3(0.f)));
        cache.lengths.push_back({times.front(), 0.0});
        constexpr int subdivisions = 24;
        double        distance     = 0.0;
        for (std::size_t index = 1; index < times.size(); ++index) {
            for (int step = 1; step <= subdivisions; ++step) {
                const float time = glm::mix(times[index - 1], times[index], static_cast<float>(step) / subdivisions);
                const auto  eye  = glm::dvec3(sampleRailEye(time, glm::vec3(0.f)));
                distance += glm::length(eye - previous);
                cache.lengths.push_back({time, distance});
                previous = eye;
            }
        }
    }
    cache.dirty = false;
}

float CameraController::railTime(float time) const {
    const auto& samples = railCache_.lengths;
    if (!railConstantSpeed_ || samples.size() < 2 || samples.back().distance <= 1e-6 || time <= samples.front().time ||
        time >= samples.back().time)
        return time;
    const double fraction = (static_cast<double>(time) - samples.front().time) /
                            (static_cast<double>(samples.back().time) - samples.front().time);
    const double distance = fraction * samples.back().distance;
    const auto   end      = std::upper_bound(samples.begin(), samples.end(), distance,
                                             [](double at, const RailSample& sample) { return at < sample.distance; });
    if (end == samples.end()) return samples.back().time;
    const auto  start  = end - 1;
    const float weight = static_cast<float>((distance - start->distance) / (end->distance - start->distance));
    return glm::mix(start->time, end->time, weight);
}

bool CameraController::sampleTimelinePose(View& view) const {
    if (!timelineSampled_) return false;
    prepareRail();
    const float time    = railTime(timelineTime_);
    bool        sampled = false;
    for (int axis = 0; axis < 3; ++axis) {
        sampled |= sampleRailTrack(railCache_.tracks[axis], time, view.eye[axis]);
        sampled |= sampleRailTrack(railCache_.tracks[axis + 3], time, view.target[axis]);
    }
    const auto& samples = railCache_.lengths;
    if (railTangent_ && samples.size() >= 2) {
        const float start = samples.front().time;
        const float end   = samples.back().time;
        const float at    = glm::clamp(time, start, end);
        const float delta = std::max((end - start) * .0001f, 1e-5f);
        const auto  tangent =
            sampleRailEye(std::min(end, at + delta), view.eye) - sampleRailEye(std::max(start, at - delta), view.eye);
        if (glm::length(tangent) > 1e-6f)
            view.target = view.eye + glm::normalize(tangent) * std::max(1.f, glm::length(view.target - view.eye));
    }
    return sampled;
}

void CameraController::evaluateTimelineFloats() {
    timelineSampled_ = true;
    for (const auto& property : timelineProperties) {
        float value;
        if (!sampleTimelineFloat(property, value)) continue;
        if (property == "fov") setFov(value);
        else if (property == "radius") setRadius(value);
        else if (property == "smooth") setSmooth(value);
        else if (property == "compositionX") setComposition(value, composition_.y);
        else setComposition(composition_.x, value);
    }
}

void CameraController::updateTrackedTarget() {
    if (targetNodeHost_.empty() || targetNodeId_.empty()) return;
    const scene::SceneNodeRef node(targetNodeHost_, targetNodeId_);
    if (!node.isValid()) {
        hasTrackedZoneAnchor_ = false;
        return;
    }
    const glm::vec3 observed(node.getWorldPositionX(), node.getWorldPositionY(), node.getWorldPositionZ());
    trackedZoneAnchor_    = observed;
    hasTrackedZoneAnchor_ = true;
    if (!deadZoneInitialized_ || deadZone_ <= 0.f) {
        deadZoneTarget_      = observed;
        deadZoneInitialized_ = true;
    } else {
        const glm::vec3 delta  = observed - deadZoneTarget_;
        const float     length = glm::length(delta);
        if (length > deadZone_ && length > 1e-6f) deadZoneTarget_ += delta * ((length - deadZone_) / length);
    }
    target_ = deadZoneTarget_;
}

void CameraController::selectPriorityRig() { updateDirector(); }

const CameraController::Rig* CameraController::priorityRig() const {
    const Rig* best   = nullptr;
    const Rig* active = nullptr;
    for (const auto& rig : rigs_) {
        if (rig.name == activeRig_ && rig.enabled) active = &rig;
        if (rig.enabled && (!best || rig.priority > best->priority)) best = &rig;
    }
    return active && best && active->priority >= best->priority ? active : best;
}

const CameraController::RigZone* CameraController::selectZone() const {
    const glm::vec3 anchor = hasExplicitZoneAnchor_  ? explicitZoneAnchor_
                             : hasTrackedZoneAnchor_ ? trackedZoneAnchor_
                                                     : manualZoneAnchor_;
    const RigZone*  best   = nullptr;
    for (const auto& zone : rigZones_) {
        const bool  active = zone.id == activeZone_;
        const float margin = active ? zoneExitMargin_ : 0.f;
        if (!glm::all(glm::greaterThanEqual(anchor, zone.min - margin)) ||
            !glm::all(glm::lessThanEqual(anchor, zone.max + margin)) ||
            std::none_of(rigs_.begin(), rigs_.end(),
                         [&](const Rig& rig) { return rig.enabled && rig.name == zone.rig; }))
            continue;
        if (!best || zone.priority > best->priority || (active && zone.priority == best->priority)) best = &zone;
    }
    return best;
}

void CameraController::updateDirector() {
    if (!directorEnabled_ || timelinePlaying_) return;
    if (const auto* zone = selectZone()) {
        if (activeZone_.empty()) zoneFallbackRig_ = activeRig_;
        activeZone_ = zone->id;
        if (zone->rig != activeRig_) (void)transitionToRig(zone->rig).ok();
        return;
    }
    if (!activeZone_.empty()) {
        activeZone_.clear();
        const auto fallback = std::exchange(zoneFallbackRig_, {});
        if (!fallback.empty() && fallback != activeRig_ && transitionToRig(fallback)) return;
    }
    if (const auto* best = priorityRig(); best && best->name != activeRig_) (void)transitionToRig(best->name).ok();
}

void CameraController::resetTimelineEvaluation() {
    nextTimelineCut_ = 0;
    timelineRigTime_ = 0.f;
    if (timelineCuts_.empty()) return;
    blending_ = false;
    if (timelineStartRig_.empty()) {
        const auto current = std::find_if(rigs_.begin(), rigs_.end(),
                                          [&](const Rig& rig) { return rig.enabled && rig.name == activeRig_; });
        if (current != rigs_.end())
            timelineStartRig_ = current->name;
        else if (const auto* best = priorityRig())
            timelineStartRig_ = best->name;
    }
    if (!startRig(timelineStartRig_, 0.f, BlendCurve::Smoothstep)) {
        if (const auto* best = priorityRig()) startRig(best->name, 0.f, BlendCurve::Smoothstep);
    }
}

void CameraController::sampleTimelineSegment(float time) {
    timelineTime_ = time;
    if (!timelineCuts_.empty() && blending_) {
        blendT_   = time - timelineRigTime_;
        blending_ = blendT_ < blendDur_;
    }
    evaluateTimelineFloats();
}

void CameraController::evaluateTimelineAt(float time) {
    while (nextTimelineCut_ < timelineCuts_.size() && timelineCuts_[nextTimelineCut_].time <= time) {
        const auto& cut = timelineCuts_[nextTimelineCut_++];
        sampleTimelineSegment(cut.time);
        const View source = desired();
        if (startRig(cut.rig, cut.blend, cut.curve)) {
            timelineRigTime_ = cut.time;
            blendFrom_       = source;
        }
    }
    sampleTimelineSegment(time);
}

void CameraController::emitTimelineEventsThrough(float time, bool emit) {
    for (auto& marker : timelineEvents_) {
        if (marker.fired || marker.time > time) continue;
        marker.fired = true;
        if (emit) emitTimelineEvent(marker);
    }
}

void CameraController::updateTimeline(float dt) {
    if (!timelinePlaying_) return;
    if (!timelineSampled_) resetTimelineEvaluation();
    const double next = static_cast<double>(timelineTime_) + dt;
    if (timelineLoop_ && timelineDuration_ > 0.f && next >= timelineDuration_) {
        emitTimelineEventsThrough(timelineDuration_, true);
        for (auto& marker : timelineEvents_) marker.fired = false;
        resetTimelineEvaluation();
        evaluateTimelineAt(static_cast<float>(std::fmod(next, timelineDuration_)));
    } else {
        evaluateTimelineAt(static_cast<float>(std::min(next, static_cast<double>(timelineDuration_))));
        if (timelineTime_ >= timelineDuration_) timelinePlaying_ = false;
    }
    emitTimelineEventsThrough(timelineTime_, true);
}

void CameraController::storeProbe(const View& view, float distance, float nearest) {
    debug_.probeValid = true;
    debug_.probeStart = view.target;
    debug_.probeEnd   = view.eye;
    debug_.probeLimit = glm::mix(view.target, view.eye, nearest / distance);
}

bool CameraController::findClearView(View& view) {
    if (mode_ == "firstperson" || (occlusionOffsets_.x == 0.f && occlusionOffsets_.y == 0.f)) return false;

    const glm::vec3 forward = glm::normalize(view.target - view.eye);
    glm::vec3       right   = glm::cross(forward, glm::vec3(0.f, 1.f, 0.f));
    const float     span    = glm::length(right);
    right                   = span > 1e-5f ? right / span : glm::vec3(1.f, 0.f, 0.f);
    const std::array offsets{right * occlusionOffsets_.x, -right * occlusionOffsets_.x,
                             glm::vec3(0.f, occlusionOffsets_.y, 0.f)};
    const auto       tryCandidate = [&](int index) {
        if (index < 0 || glm::dot(offsets[index], offsets[index]) == 0.f) return false;
        View candidate = view;
        candidate.eye += offsets[index];
        const float distance = glm::length(candidate.eye - candidate.target);
        int         bodyId   = -1;
        if (distance < 1e-5f || probeDistance(candidate, bodyId) < distance) return false;
        view                = candidate;
        collisionDistance_  = distance;
        occlusionCandidate_ = index;
        return true;
    };

    if (tryCandidate(occlusionCandidate_)) return true;
    for (int index = 0; index < static_cast<int>(offsets.size()); ++index) {
        if (index != occlusionCandidate_ && tryCandidate(index)) return true;
    }
    occlusionCandidate_ = -1;
    return false;
}

void CameraController::applyCollision(View& v, float dt) {
    debug_.probeValid           = false;
    obstructed_       = false;
    collisionBodyId_  = -1;
    const float desiredDistance = glm::length(v.eye - v.target);
    if (!collisionEnabled_ || desiredDistance < 1e-5f) {
        collisionDistance_ = -1.f;
        occlusionCandidate_ = -1;
        return;
    }
    const float nearest = probeDistance(v, collisionBodyId_);
    storeProbe(v, desiredDistance, nearest);
    obstructed_ = nearest < desiredDistance;
    if (obstructed_ && findClearView(v)) return;
    if (!obstructed_) occlusionCandidate_ = -1;
    const float safeDistance = obstructed_ ? std::max(0.f, nearest - cameraCollisionClearance) : desiredDistance;
    if (collisionDistance_ < 0.f || safeDistance < collisionDistance_)
        collisionDistance_ = safeDistance;
    else {
        const float k = 1.f - std::exp(-collisionRecovery_ * dt);
        collisionDistance_ += (safeDistance - collisionDistance_) * k;
    }
    collisionDistance_ = std::min(collisionDistance_, desiredDistance);
    v.eye              = v.target + (v.eye - v.target) * (collisionDistance_ / desiredDistance);
}

float CameraController::probeDistance(const View& v, int& bodyId) const {
    const glm::vec3 ray             = v.eye - v.target;
    const float     desiredDistance = glm::length(ray);
    const glm::vec3 dir             = ray / desiredDistance;
    float           nearest = desiredDistance;
    for (const auto& box : collisionBoxes_) {
        const glm::vec3 bmin = box.min - glm::vec3(collisionRadius_);
        const glm::vec3 bmax = box.max + glm::vec3(collisionRadius_);
        float           tmin = 0.f;
        float           tmax = desiredDistance;
        bool            hit  = true;
        for (int axis = 0; axis < 3; ++axis) {
            if (std::abs(dir[axis]) < 1e-6f) {
                if (v.target[axis] < bmin[axis] || v.target[axis] > bmax[axis]) {
                    hit = false;
                    break;
                }
            } else {
                float a = (bmin[axis] - v.target[axis]) / dir[axis];
                float b = (bmax[axis] - v.target[axis]) / dir[axis];
                if (a > b) std::swap(a, b);
                tmin = std::max(tmin, a);
                tmax = std::min(tmax, b);
                if (tmin > tmax) {
                    hit = false;
                    break;
                }
            }
        }
        if (hit && tmin >= 0.f && tmin < nearest) nearest = tmin;
    }
    if (auto* query = eve::cap::query<eve::ICameraObstructionQuery>()) {
        eve::CameraObstructionHit hit;
        if (query->sphereCast(v.target.x, v.target.y, v.target.z, v.eye.x, v.eye.y, v.eye.z,
                              collisionRadius_, collisionMask_, collisionIgnoredBody_, &hit) &&
            hit.hit) {
            const float distance = desiredDistance * glm::clamp(hit.fraction, 0.f, 1.f);
            if (distance < nearest) {
                nearest          = distance;
                bodyId           = hit.bodyId;
            }
        }
    }
    return nearest;
}

void CameraController::clampFinalEye(View& v) {
    const float distance = glm::length(v.eye - v.target);
    if (!collisionEnabled_ || distance < 1e-5f) return;
    int         bodyId  = -1;
    const float nearest = probeDistance(v, bodyId);
    if (nearest >= distance) return;
    storeProbe(v, distance, nearest);
    obstructed_      = true;
    collisionBodyId_ = bodyId;
    v.eye            = v.target + (v.eye - v.target) * (std::max(0.f, nearest - cameraCollisionClearance) / distance);
}

glm::vec3 CameraController::cameraUp(const glm::vec3& forward) const {
    const glm::vec3 worldUp = std::abs(forward.y) > .999f ? glm::vec3(0, 0, -1) : glm::vec3(0, 1, 0);
    const glm::vec3 right   = glm::normalize(glm::cross(forward, worldUp));
    const float     roll    = glm::radians(cameraRollDeg_);
    return glm::cross(right, forward) * std::cos(roll) + right * std::sin(roll);
}

void CameraController::frameLockOnTargets(View& v) const {
    if (mode_ != "lockon" || !hasSecondaryTarget_ || lockOnAspect_ <= 0.f) return;
    const glm::vec3 direction = v.target - v.eye;
    if (glm::length(direction) < 1e-5f) return;
    const glm::vec3 forward         = glm::normalize(direction);
    const glm::vec3 screenUp        = cameraUp(forward);
    const glm::vec3 screenRight     = glm::cross(forward, screenUp);
    float           requiredTangent = 0.f;
    for (const glm::vec3& point : {target_, secondaryTarget_}) {
        const glm::vec3 relative = point - v.eye;
        const float     depth    = glm::dot(relative, forward);
        if (depth <= 0.f) {
            v.fov = std::max(v.fov, lockOnMaxFov_);
            return;
        }
        const float vertical   = std::abs(glm::dot(relative, screenUp));
        const float horizontal = std::abs(glm::dot(relative, screenRight)) / lockOnAspect_;
        requiredTangent        = std::max(requiredTangent, std::max(vertical, horizontal) / depth);
    }
    const float requiredFov = glm::degrees(2.f * std::atan(requiredTangent / (1.f - lockOnMargin_)));
    v.fov                   = std::max(v.fov, std::min(requiredFov, lockOnMaxFov_));
}

void CameraController::applyModifiers(View& v, float dt) {
    const glm::vec3 listenerEye = v.eye;
    for (auto& impulse : impulses_) {
        impulse.age += std::max(0.f, dt);
        float life      = glm::clamp(1.f - impulse.age / impulse.duration, 0.f, 1.f);
        float frequency = 37.f;
        if (impulse.spatialized) {
            const auto& profile = impulse.spatial;
            if ((profile.channels & shakeChannels_) == 0u || life == 0.f) continue;
            const float distance = glm::length(listenerEye - impulse.source);
            const float reach =
                glm::clamp((profile.outerRadius - distance) / (profile.outerRadius - profile.innerRadius), 0.f, 1.f);
            if (reach == 0.f) continue;
            const float envelope =
                impulse.age < profile.attack
                    ? impulse.age / profile.attack
                    : std::pow((impulse.duration - impulse.age) / (impulse.duration - profile.attack),
                               profile.decayExponent);
            life      = reach * envelope;
            frequency = profile.frequency;
        }
        const float     phase = impulse.age * frequency + static_cast<float>(impulse.seed % 997u);
        const glm::vec3 noise(std::sin(phase * 1.13f), std::sin(phase * 1.71f + 2.f), std::sin(phase * 2.07f + 4.f));
        v.eye += noise * (impulse.positionAmplitude * life);
        const glm::vec3 delta   = v.target - v.eye;
        const glm::vec3 forward = glm::length(delta) > 1e-5f ? glm::normalize(delta) : glm::vec3(0, 0, -1);
        glm::vec3       right   = glm::cross(forward, glm::vec3(0.f, 1.f, 0.f));
        if (glm::length(right) > 1e-5f)
            right = glm::normalize(right);
        else
            right = glm::vec3(1.f, 0.f, 0.f);
        const glm::vec3 up      = glm::normalize(glm::cross(right, forward));
        const float     angular = std::tan(glm::radians(impulse.rotationAmplitude * life));
        v.target += (right * noise.x + up * noise.y) * angular * glm::length(v.target - v.eye);
        v.fov = glm::clamp(v.fov + impulse.fovAmplitude * life, 1.f, 179.f);
    }
    impulses_.erase(
        std::remove_if(impulses_.begin(), impulses_.end(), [](const Impulse& i) { return i.age >= i.duration; }),
        impulses_.end());
}

CameraController::View CameraController::transitionSource() const {
    if (!initialized_) return desired();
    View source = cur_;
    if (cam_ && !appliedOrthographic_) source.fov = cam_->getFov();
    return source;
}

float CameraController::blendWeight() const {
    if (!blending_) return 1.f;
    const float progress = glm::clamp(blendT_ / blendDur_, 0.f, 1.f);
    switch (blendCurve_) {
        case BlendCurve::Linear: return progress;
        case BlendCurve::EaseIn: return progress * progress;
        case BlendCurve::EaseOut: return progress * (2.f - progress);
        case BlendCurve::Smoothstep: return progress * progress * (3.f - 2.f * progress);
    }
    return progress;
}

CameraController::View CameraController::desired() const {
    View v;
    v.fov = fovDeg_;
    if (blending_ && !liveBlend_) {
        v = blendTo_;
    } else if (mode_ == "orbit") {
        const float elapsed = timelineSampled_ && !timelineCuts_.empty() ? timelineTime_ - timelineRigTime_ : 0.f;
        const float az      = glm::radians(azimuthDeg_ + orbitSpeedDeg_ * elapsed);
        const float el = glm::radians(elevationDeg_);
        glm::vec3   dir(std::cos(el) * std::sin(az), std::sin(el), std::cos(el) * std::cos(az));
        v.eye    = target_ + dir * radius_;
        v.target = target_;
    } else if (mode_ == "topdown" || mode_ == "ortho") {
        v.eye    = target_ + glm::vec3(0.f, radius_, 0.f);
        v.target = target_;
    } else if (mode_ == "firstperson") {
        v.eye             = target_;
        const float yaw   = glm::radians(yawDeg_);
        const float pitch = glm::radians(pitchDeg_);
        glm::vec3   dir(std::cos(pitch) * std::sin(yaw), std::sin(pitch), std::cos(pitch) * std::cos(yaw));
        v.target = v.eye + dir * 100.f;
    } else if (mode_ == "cinematic") {
        if (viewIndex_ >= 0 && viewIndex_ < static_cast<int>(views_.size())) {
            v = views_[viewIndex_];
        } else {
            v.target = target_ + lookAhead_;
            v.eye    = v.target + offset_;
        }
        v.rail = sampleTimelinePose(v);
    } else if (mode_ == "lockon") {
        glm::vec3 back(offset_.x, 0.f, offset_.z);
        float     distance = glm::length(glm::vec2(back.x, back.z));
        if (distance > 1e-5f)
            back /= distance;
        else
            distance = std::max(radius_, 0.01f);
        if (glm::length(glm::vec2(back.x, back.z)) < 1e-5f) {
            const float yaw = glm::radians(yawDeg_);
            back            = glm::vec3(-std::sin(yaw), 0.f, -std::cos(yaw));
        }
        glm::vec3 look = target_ + glm::vec3(0.f, lookAhead_.y, 0.f);
        if (hasSecondaryTarget_) {
            look               = 0.5f * (target_ + secondaryTarget_) + glm::vec3(0.f, lookAhead_.y, 0.f);
            glm::vec3 toTarget = secondaryTarget_ - target_;
            toTarget.y         = 0.f;
            const float length = glm::length(toTarget);
            if (length > 1e-5f) back = -toTarget / length;
        }
        v.target = look;
        v.eye    = target_ + glm::vec3(back.x * distance, offset_.y, back.z * distance);
    } else {  // follow (默认)
        v.target = target_ + lookAhead_;
        v.eye    = v.target + offset_;
    }
    const glm::vec3 delta   = v.target - v.eye;
    const glm::vec3 forward = glm::length(delta) > 1e-5f ? glm::normalize(delta) : glm::vec3(0, 0, -1);
    glm::vec3       right   = glm::cross(forward, glm::vec3(0.f, 1.f, 0.f));
    if (glm::length(right) < 1e-5f)
        right = glm::vec3(1.f, 0.f, 0.f);
    else
        right = glm::normalize(right);
    glm::vec3   up       = glm::normalize(glm::cross(right, forward));
    const float distance = glm::length(v.target - v.eye);
    v.target += (right * composition_.x + up * composition_.y) * distance;
    if (blending_) {
        const float t = blendWeight();
        v.eye         = glm::mix(blendFrom_.eye, v.eye, t);
        v.target      = glm::mix(blendFrom_.target, v.target, t);
        v.fov         = glm::mix(blendFrom_.fov, v.fov, t);
    }
    return v;
}

void CameraController::applyView(View v) {
    frameLockOnTargets(v);
    const glm::vec3 delta        = v.target - v.eye;
    const bool      hasDirection = glm::length(delta) > 1e-5f;
    const glm::vec3 forward      = hasDirection ? glm::normalize(delta) : glm::vec3(0, 0, -1);
    if (!hasDirection) v.target = v.eye + forward;
    debug_.eye  = v.eye;
    debug_.look = v.target;
    debug_.fov  = v.fov;
    if (!cam_) return;
    cam_->setEye(v.eye.x, v.eye.y, v.eye.z);
    cam_->setTarget(v.target.x, v.target.y, v.target.z);
    const glm::vec3 up = cameraUp(forward);
    cam_->setUp(up.x, up.y, up.z);
    if (mode_ == "ortho") {
        cam_->setOrthographic(orthoHeight_);
        appliedOrthographic_ = true;
    } else {
        cam_->setFov(v.fov);
    }
}

void CameraController::easeToward(const View& v, float dt) {
    const float eyeK    = 1.f - std::exp(-positionSmooth_ * dt);
    const float targetK = 1.f - std::exp(-targetSmooth_ * dt);
    glm::vec3   deye    = (v.eye - cur_.eye) * eyeK;
    glm::vec3   dtgt    = (v.target - cur_.target) * targetK;
    if (maxSpeed_ > 0.f && dt > 0.f) {
        const float maxStep = maxSpeed_ * dt;
        const float le      = glm::length(deye);
        if (le > maxStep && le > 1e-6f) deye *= maxStep / le;
        const float lt = glm::length(dtgt);
        if (lt > maxStep && lt > 1e-6f) dtgt *= maxStep / lt;
    }
    cur_.eye += deye;
    cur_.target += dtgt;
    cur_.fov += (v.fov - cur_.fov) * eyeK;
}

CameraDebugState CameraController::captureDebugState() const {
    auto state               = debug_;
    state.activeRig          = activeRig_;
    state.blendWeight        = blendWeight();
    state.composition        = composition_;
    state.probeRadius        = collisionRadius_;
    state.bodyId             = collisionBodyId_;
    state.obstructed         = obstructed_;
    state.occlusionCandidate = occlusionCandidate_;
    return state;
}

void CameraController::resetMotion() {
    if (!timelineSampled_ || timelineCuts_.empty()) blending_ = false;
    deadZoneInitialized_ = false;
    occlusionCandidate_  = -1;
    updateTrackedTarget();
    snap();
}

void CameraController::snap() {
    rigCutPending_     = false;
    cur_               = desired();
    collisionDistance_ = -1.f;
    applyCollision(cur_, 0.f);
    initialized_ = true;
    applyView(cur_);
}

void CameraController::update(float dt) {
    if (!cam_ || !std::isfinite(dt)) return;

    dt = std::max(0.f, dt);
    updateTimeline(dt);
    const bool authoredShot = timelineSampled_ && !timelineCuts_.empty();
    updateTrackedTarget();
    const auto oldRig = activeRig_;
    if (!authoredShot) updateDirector();
    // The newly selected rig supplied an authored target. Reapply a valid live binding.
    if (activeRig_ != oldRig && hasTrackedZoneAnchor_) target_ = deadZoneTarget_;

    if (!authoredShot && mode_ == "cinematic" && playing_ && !views_.empty()) {
        timer_ += dt;
        if (!blending_ && timer_ >= stepTime_) {
            const int next = (viewIndex_ + 1) % static_cast<int>(views_.size());
            switchTo(views_[next].name, blendDur_);
            timer_ = 0.f;
        }
    }

    const bool liveTransition = blending_ && liveBlend_;
    if (blending_ && !authoredShot) {
        blendT_ += dt;
        if (blendT_ >= blendDur_) {
            blending_ = false;
            blendT_   = blendDur_;
        }
    }

    // orbit 自动盘旋：不断累积方位角
    if (mode_ == "orbit" && !authoredShot) {
        azimuthDeg_ += orbitSpeedDeg_ * dt;
    }

    View d = desired();
    applyCollision(d, dt);
    const glm::vec3 safeEye    = d.eye;
    const glm::vec3 safeTarget = d.target;
    applyModifiers(d, dt);

    if (!initialized_ || liveTransition || d.rail || authoredShot || rigCutPending_) {
        cur_         = d;
        initialized_ = true;
    }
    rigCutPending_ = false;
    easeToward(d, dt);
    // Reuse the first probe when the output is exactly the already checked pose.
    if (cur_.eye != safeEye || cur_.target != safeTarget) {
        const glm::vec3 beforeClamp = cur_.eye;
        clampFinalEye(cur_);
        if (occlusionCandidate_ >= 0 && cur_.eye != beforeClamp) {
            cur_.eye    = safeEye;
            cur_.target = safeTarget;
        }
    }
    applyView(cur_);
}

Result<void> Camera::renderSplit(graphics::Graphics* gfx, CameraController* first, graphics::Canvas* firstCanvas,
                                 CameraController* second, graphics::Canvas* secondCanvas, bool sideBySide,
                                 float ratio) {
    if (!gfx || !first || !second || !firstCanvas || !secondCanvas || firstCanvas == secondCanvas ||
        firstCanvas == gfx->getCanvas() || secondCanvas == gfx->getCanvas() || !first->getCamera() ||
        !second->getCamera() || first->getCamera() == second->getCamera() || !firstCanvas->getTexture() ||
        !secondCanvas->getTexture() || !(ratio > 0.f && ratio < 1.f))
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                       "Invalid split view cameras, canvases, viewport or ratio",
                                                       "camera.renderSplit"));
    const float width  = static_cast<float>(gfx->getWidth());
    const float height = static_cast<float>(gfx->getHeight());
    if (width <= 0.f || height <= 0.f || firstCanvas->getWidth() <= 0 || firstCanvas->getHeight() <= 0 ||
        secondCanvas->getWidth() <= 0 || secondCanvas->getHeight() <= 0)
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                       "Invalid split view cameras, canvases, viewport or ratio",
                                                       "camera.renderSplit"));

    const float span     = sideBySide ? width : height;
    const float boundary = std::round(span * ratio);
    if (boundary <= 0.f || boundary >= span)
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                       "Invalid split view cameras, canvases, viewport or ratio",
                                                       "camera.renderSplit"));

    gfx->renderScene3DToCanvas(firstCanvas, first->getCamera());
    gfx->renderScene3DToCanvas(secondCanvas, second->getCamera());
    const auto composite = [gfx](graphics::Canvas* canvas, float x, float y, float w, float h) {
        const float sourceWidth  = static_cast<float>(canvas->getWidth());
        const float sourceHeight = static_cast<float>(canvas->getHeight());
        const float scale        = std::min(w / sourceWidth, h / sourceHeight);
        const float fittedWidth  = sourceWidth * scale;
        const float fittedHeight = sourceHeight * scale;
        gfx->drawCanvas(canvas, x + (w - fittedWidth) * .5f, y + (h - fittedHeight) * .5f, fittedWidth, fittedHeight);
    };
    if (sideBySide) {
        composite(firstCanvas, 0.f, 0.f, boundary, height);
        composite(secondCanvas, boundary, 0.f, width - boundary, height);
    } else {
        composite(firstCanvas, 0.f, 0.f, width, boundary);
        composite(secondCanvas, 0.f, boundary, width, height - boundary);
    }
    return Result<void>::success();
}

void Camera::expose(ssq::Class& cls) {
    cls.addFunc("renderSplit",
                [](Camera* self, graphics::Graphics* gfx, CameraController* first, graphics::Canvas* firstCanvas,
                   CameraController* second, graphics::Canvas* secondCanvas, bool sideBySide, float ratio) {
                    return self->renderSplit(gfx, first, firstCanvas, second, secondCanvas, sideBySide, ratio).ok();
                });
}

void Camera::expose(ssq::Table& table) {
    auto cls = table.addClass(name, Camera::create, false);
    expose(cls);

    CameraController2D::expose(table);
    auto profile = table.addClass("CameraShakeProfile", ssq::Class::Ctor<CameraShakeProfile()>());
    profile.addVar("position", &CameraShakeProfile::position);
    profile.addVar("rotation", &CameraShakeProfile::rotation);
    profile.addVar("fov", &CameraShakeProfile::fov);
    profile.addVar("duration", &CameraShakeProfile::duration);
    profile.addVar("frequency", &CameraShakeProfile::frequency);
    profile.addVar("attack", &CameraShakeProfile::attack);
    profile.addVar("decayExponent", &CameraShakeProfile::decayExponent);
    profile.addVar("innerRadius", &CameraShakeProfile::innerRadius);
    profile.addVar("outerRadius", &CameraShakeProfile::outerRadius);
    profile.addVar("channels", &CameraShakeProfile::channels);

    auto cc = table.addClass<CameraController>(
        "CameraController", std::function<CameraController*()>([]() { return new CameraController(); }), true);

    cc.addFunc("setCamera", &CameraController::setCamera);
    cc.addFunc("getCamera", &CameraController::getCamera);
    cc.addFunc("setActionCuesEnabled", &CameraController::setActionCuesEnabled);
    cc.addFunc("getActionCuesEnabled", &CameraController::getActionCuesEnabled);
    cc.addFunc("setPhotoModeAuthority", &CameraController::setPhotoModeAuthority);
    cc.addFunc("getPhotoModeAuthority", [](const CameraController* self){return self->getPhotoModeAuthority();});
    cc.addFunc("setCameraRoll", [vm=table.getHandle()](CameraController* self,float value){return eve::script::projectResult(vm,self->setCameraRoll(value));});
    cc.addFunc("getCameraRoll", [](const CameraController* self){return self->getCameraRoll();});
    cc.addFunc("getPcgCullingDistance", [](const CameraController* self){return self->getPcgCullingDistance();});

    cc.addFunc("setTarget", &CameraController::setTarget);
    cc.addFunc("setTargetNode", &CameraController::setTargetNode);
    cc.addFunc("getTargetX", &CameraController::getTargetX);
    cc.addFunc("getTargetY", &CameraController::getTargetY);
    cc.addFunc("getTargetZ", &CameraController::getTargetZ);
    cc.addFunc("setOffset", &CameraController::setOffset);
    cc.addFunc("setLookAhead", &CameraController::setLookAhead);
    cc.addFunc("setSecondaryTarget", &CameraController::setSecondaryTarget);
    cc.addFunc("clearSecondaryTarget", &CameraController::clearSecondaryTarget);
    cc.addFunc("setLockOnFraming", [](CameraController* self, float aspect, float margin, float maxFov) {
        return self->setLockOnFraming(aspect, margin, maxFov).ok();
    });
    cc.addFunc("hasSecondaryTarget", [](const CameraController* self) { return self->hasSecondaryTarget(); });
    cc.addFunc("getSecondaryTargetX", &CameraController::getSecondaryTargetX);
    cc.addFunc("getSecondaryTargetY", &CameraController::getSecondaryTargetY);
    cc.addFunc("getSecondaryTargetZ", &CameraController::getSecondaryTargetZ);

    cc.addFunc("setMode", &CameraController::setMode);
    cc.addFunc("getMode", &CameraController::getMode);

    cc.addFunc("setRadius", &CameraController::setRadius);
    cc.addFunc("getRadius", &CameraController::getRadius);
    cc.addFunc("setRadiusLimits", [vm=table.getHandle()](CameraController* self,float minimum,float maximum) { return eve::script::projectResult(vm,self->setRadiusLimits(minimum,maximum)); });
    cc.addFunc("getMinimumRadius", &CameraController::getMinimumRadius);
    cc.addFunc("getMaximumRadius", &CameraController::getMaximumRadius);
    cc.addFunc("setAzimuth", &CameraController::setAzimuth);
    cc.addFunc("setElevation", &CameraController::setElevation);
    cc.addFunc("setOrbitSpeed", &CameraController::setOrbitSpeed);
    cc.addFunc("setOrthoHeight", &CameraController::setOrthoHeight);
    cc.addFunc("getOrthoHeight", &CameraController::getOrthoHeight);

    cc.addFunc("setYaw", &CameraController::setYaw);
    cc.addFunc("setPitch", &CameraController::setPitch);
    cc.addFunc("addInput", &CameraController::addInput);
    cc.addFunc("setComposition", &CameraController::setComposition);
    cc.addFunc("setDeadZone", &CameraController::setDeadZone);
    cc.addFunc("setFov", &CameraController::setFov);
    cc.addFunc("getFov", &CameraController::getFov);

    cc.addFunc("setSmooth", &CameraController::setSmooth);
    cc.addFunc("setPositionSmooth", &CameraController::setPositionSmooth);
    cc.addFunc("setTargetSmooth", &CameraController::setTargetSmooth);
    cc.addFunc("setMaxSpeed", &CameraController::setMaxSpeed);
    cc.addFunc("snap", &CameraController::snap);
    cc.addFunc("resetMotion", &CameraController::resetMotion);
    cc.addFunc("debugState", [vm = table.getHandle()](const CameraController* self) {
        const auto state = self->captureDebugState();
        ssq::Table result(vm);
        const auto vector = [vm](glm::vec3 value) {
            ssq::Array array(vm);
            array.push(value.x);
            array.push(value.y);
            array.push(value.z);
            return array;
        };
        result.set("activeRig", state.activeRig);
        result.set("activeZone", self->getActiveZone());
        result.set("blendWeight", state.blendWeight);
        result.set("fov", state.fov);
        result.set("compositionX", state.composition.x);
        result.set("compositionY", state.composition.y);
        result.set("obstructed", state.obstructed);
        result.set("bodyId", state.bodyId);
        result.set("occlusionCandidate", state.occlusionCandidate);
        result.set("eye", vector(state.eye));
        result.set("look", vector(state.look));
        if (state.probeValid) {
            result.set("probeStart", vector(state.probeStart));
            result.set("probeEnd", vector(state.probeEnd));
            result.set("probeLimit", vector(state.probeLimit));
            result.set("probeRadius", state.probeRadius);
        }
        return result;
    });
    cc.addFunc("setCollisionEnabled", &CameraController::setCollisionEnabled);
    cc.addFunc("setOcclusionOffsets", [](CameraController* self, float lateral, float vertical) {
        return self->setOcclusionOffsets(lateral, vertical).ok();
    });
    cc.addFunc("setCollisionRadius", &CameraController::setCollisionRadius);
    cc.addFunc("setCollisionRecovery", &CameraController::setCollisionRecovery);
    cc.addFunc("setCollisionMask", &CameraController::setCollisionMask);
    cc.addFunc("setCollisionIgnoredBody", &CameraController::setCollisionIgnoredBody);
    cc.addFunc("clearCollisionBoxes", &CameraController::clearCollisionBoxes);
    cc.addFunc("addCollisionBox", &CameraController::addCollisionBox);
    cc.addFunc("getCollisionBodyId", &CameraController::getCollisionBodyId);
    cc.addFunc("isObstructed", &CameraController::isObstructed);

    cc.addFunc("addRig", &CameraController::addRig);
    cc.addFunc("removeRig", &CameraController::removeRig);
    cc.addFunc("setRigPriority", &CameraController::setRigPriority);
    cc.addFunc("setRigEnabled", &CameraController::setRigEnabled);
    cc.addFunc("saveRigState", &CameraController::saveRigState);
    cc.addFunc("activateRig", &CameraController::activateRig);
    cc.addFunc("setRigTransition", [](CameraController* self, const std::string& source, const std::string& destination,
                                      float duration, const std::string& curve) {
        return self->setRigTransition(source, destination, duration, curve).ok();
    });
    cc.addFunc("transitionToRig",
               [](CameraController* self, const std::string& name) { return self->transitionToRig(name).ok(); });
    cc.addFunc("setRigZone", [](CameraController* self, const std::string& id, const std::string& rig, int priority,
                                float minX, float minY, float minZ, float maxX, float maxY, float maxZ) {
        return self->setRigZone(id, rig, priority, minX, minY, minZ, maxX, maxY, maxZ).ok();
    });
    cc.addFunc("removeRigZone",
               [](CameraController* self, const std::string& id) { return self->removeRigZone(id).ok(); });
    cc.addFunc("setZoneAnchor",
               [](CameraController* self, float x, float y, float z) { return self->setZoneAnchor(x, y, z).ok(); });
    cc.addFunc("clearZoneAnchor", &CameraController::clearZoneAnchor);
    cc.addFunc("setZoneExitMargin",
               [](CameraController* self, float distance) { return self->setZoneExitMargin(distance).ok(); });
    cc.addFunc("getActiveZone", &CameraController::getActiveZone);
    cc.addFunc("getActiveRig", &CameraController::getActiveRig);
    cc.addFunc("addImpulse", &CameraController::addImpulse);
    cc.addFunc("addFovImpulse", &CameraController::addFovImpulse);
    cc.addFunc("clearImpulses", &CameraController::clearImpulses);
    cc.addFunc("setShakeChannels", &CameraController::setShakeChannels);
    cc.addFunc("addSpatialShake",
               [](CameraController* self, const CameraShakeProfile* profile, float x, float y, float z,
                  unsigned int seed) { return profile && self->addSpatialShake(*profile, x, y, z, seed).ok(); });

    cc.addFunc("addView", &CameraController::addView);
    cc.addFunc("setView", [vm = table.getHandle()](CameraController* self, const std::string& name, float ex, float ey,
                                                   float ez, float tx, float ty, float tz, float fov) {
        return eve::script::projectResult(vm, self->setView(name, ex, ey, ez, tx, ty, tz, fov));
    });
    cc.addFunc("switchTo", &CameraController::switchTo);
    cc.addFunc("playSequence", &CameraController::playSequence);
    cc.addFunc("stopSequence", &CameraController::stopSequence);
    cc.addFunc("isPlaying", &CameraController::isPlaying);
    cc.addFunc("setDirectorEnabled", &CameraController::setDirectorEnabled);
    cc.addFunc("getDirectorEnabled", [](const CameraController* self) { return self->getDirectorEnabled(); });

    cc.addFunc("clearTimeline", &CameraController::clearTimeline);
    cc.addFunc("addTimelineCut", &CameraController::addTimelineCut);
    cc.addFunc("addTimelineCutWithCurve", [](CameraController* self, float time, const std::string& rigName,
                                             float blendTime, const std::string& curve) {
        return self->addTimelineCutWithCurve(time, rigName, blendTime, curve).ok();
    });
    cc.addFunc("editTimelineCut", [](CameraController* self, float currentTime, float time, const std::string& rigName,
                                     float blendTime, const std::string& curve) {
        return self->editTimelineCut(currentTime, time, rigName, blendTime, curve).ok();
    });
    cc.addFunc("setTimelineFloat", [](CameraController* self, float time, const std::string& property, float value) {
        return self->setTimelineFloat(time, property, value).ok();
    });
    cc.addFunc("setTimelineRail", [](CameraController* self, const std::string& orientation, bool constantSpeed) {
        return self->setTimelineRail(orientation, constantSpeed).ok();
    });
    cc.addFunc("addTimelineEvent", &CameraController::addTimelineEvent);
    cc.addFunc("addTimelineFloat", &CameraController::addTimelineFloat);
    cc.addFunc("setTimelinePose",
               [](CameraController* self, float time, float ex, float ey, float ez, float tx, float ty, float tz) {
                   return self->setTimelinePose(time, ex, ey, ez, tx, ty, tz).ok();
               });
    cc.addFunc("setEventSink", &CameraController::setEventSink);
    cc.addFunc("playTimeline", &CameraController::playTimeline);
    cc.addFunc("pauseTimeline", &CameraController::pauseTimeline);
    cc.addFunc("stopTimeline", &CameraController::stopTimeline);
    cc.addFunc("seekTimeline", &CameraController::seekTimeline);
    cc.addFunc("isTimelinePlaying", &CameraController::isTimelinePlaying);
    cc.addFunc("getTimelineTime", &CameraController::getTimelineTime);
    cc.addFunc("consumeTimelineEvent", &CameraController::consumeTimelineEvent);
    cc.addFunc("getTimelineEventData", &CameraController::getTimelineEventData);
    cc.addFunc("getPendingTimelineEventCount", &CameraController::getPendingTimelineEventCount);
    cc.addFunc("getTimelineDuration", &CameraController::getTimelineDuration);
    cc.addFunc("getRigCount", &CameraController::getRigCount);
    cc.addFunc("serializeAsset", &CameraController::serializeAsset);
    cc.addFunc("deserializeAsset", &CameraController::deserializeAsset);

    cc.addFunc("update", &CameraController::update);
    exposeCinemaDirectorBindings(table);
    exposePcgFreeCameraBindings(table);
    exposePcgCarCameraSetupBindings(table);
}

}  // namespace eve::camera
