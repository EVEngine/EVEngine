#include "camera/editing/CameraTarget.h"

#include "camera/CameraController.h"
#include "graphics/RenderSystem3D.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace eve::camera_editing {

CameraDocumentRuntime::CameraDocumentRuntime() = default;
CameraDocumentRuntime::~CameraDocumentRuntime() = default;

Result<void> CameraDocumentRuntime::publish(const CameraDocumentTarget& document,
                                                  graphics::Camera3D* camera) {
    const auto diagnostics = document.validate();
    for (const auto& diagnostic : diagnostics)
        if (diagnostic.severity() == DiagnosticSeverity::Error)
            return Result<void>::failure(eve::Status(EditorStatus::Rejected, diagnostics));
    auto candidate = std::make_unique<camera::CameraController>();
    for (const auto& rig : document.rigs()) {
        candidate->setMode(rig.mode);
        candidate->setTarget(rig.target.x, rig.target.y, rig.target.z);
        candidate->setOffset(rig.offset.x, rig.offset.y, rig.offset.z);
        candidate->setLookAhead(rig.lookAhead.x, rig.lookAhead.y, rig.lookAhead.z);
        candidate->setComposition(rig.composition.x, rig.composition.y);
        candidate->setRadius(rig.radius);
        candidate->setAzimuth(rig.azimuth);
        candidate->setElevation(rig.elevation);
        candidate->setYaw(rig.yaw);
        candidate->setPitch(rig.pitch);
        candidate->setFov(rig.fov);
        candidate->setSmooth(rig.smooth);
        candidate->setMaxSpeed(rig.maxSpeed);
        if (!candidate->addRig(rig.id.value(), rig.mode, rig.priority) ||
            !candidate->setRigEnabled(rig.id.value(), rig.enabled))
            return eve::editing::failed<void>(EditorStatus::Failed, RuleId("editor.camera.runtime-rig"), "Camera runtime rejected a validated rig");
    }
    for (const auto& key : document.timeline()) {
        bool accepted = false;
        if (key.kind == "cut")
            accepted = candidate->addTimelineCutWithCurve(key.time, key.rig.value(), key.blend, key.curve).ok();
        else if (key.kind == "float") accepted = candidate->addTimelineFloat(key.time, key.property, key.value);
        else if (key.kind == "event") accepted = candidate->addTimelineEvent(key.time, key.name, key.data);
        if (!accepted)
            return eve::editing::failed<void>(EditorStatus::Failed, RuleId("editor.camera.runtime-key"), "Camera runtime rejected a validated timeline key");
    }
    // Changing rig modes can change the attached camera's projection. Attach
    // only after every candidate rig and timeline entry has been accepted.
    candidate->setCamera(camera);
    controller_ = std::move(candidate);
    revision_ = document.revision();
    target_     = document.targetId().value();
    return eve::editing::applied<void>(diagnostics);
}

Result<void> CameraDocumentRuntime::refresh(const CameraDocumentTarget& document) {
    if (!controller_) return publish(document, nullptr);

    CameraDocumentRuntime candidate;
    auto                  result = candidate.publish(document, nullptr);
    if (!result.ok()) return result;
    controller_->replaceAuthoredState(std::move(*candidate.controller_));
    revision_ = candidate.revision_;
    target_   = std::move(candidate.target_);
    return result;
}

Result<EditorGizmoSnapshot> CameraDocumentRuntime::debugGizmo() const {
    if (!controller_)
        return eve::editing::failed<EditorGizmoSnapshot>(EditorStatus::NotFound, RuleId("editor.camera.runtime"),
                                                         "Camera runtime has no published document");
    const auto          state = controller_->captureDebugState();
    EditorGizmoSnapshot snapshot;
    snapshot.status         = EditorStatus::Applied;
    snapshot.target         = target_;
    snapshot.targetRevision = revision_;

    const auto coordinates = [](glm::vec3 vector) -> std::array<double, 3> { return {vector.x, vector.y, vector.z}; };
    const glm::vec3      delta   = state.look - state.eye;
    const float          depth   = glm::length(delta);
    const glm::vec3      forward = depth > 1e-5f ? delta / depth : glm::vec3(0.f, 0.f, -1.f);
    EditorGizmoPrimitive frustum;
    frustum.id        = "camera.frustum";
    frustum.kind      = "frustum";
    frustum.position  = coordinates(state.eye);
    frustum.direction = coordinates(forward);
    frustum.length    = 1.f;
    frustum.radius    = std::tan(glm::radians(state.fov * .5f));
    snapshot.primitives.push_back(frustum);

    EditorGizmoPrimitive rig;
    rig.id        = "camera.rig";
    rig.kind      = "camera";
    rig.position  = coordinates(state.eye);
    rig.direction = coordinates(forward);
    rig.length    = std::max(depth, .1f);
    rig.text      = state.activeRig + " " + std::to_string(static_cast<int>(state.blendWeight * 100.f)) + "%";
    snapshot.primitives.push_back(std::move(rig));

    const glm::vec3      worldUp = std::abs(forward.y) > .999f ? glm::vec3(0, 0, -1) : glm::vec3(0, 1, 0);
    const glm::vec3      right   = glm::normalize(glm::cross(forward, worldUp));
    const glm::vec3      up      = glm::cross(right, forward);
    EditorGizmoPrimitive composition;
    composition.id       = "camera.composition";
    composition.kind     = "point";
    composition.position = coordinates(state.eye + forward + state.composition.x * right + state.composition.y * up);
    composition.radius   = 5.f;
    composition.color    = {.2, .9, .8, 1.0};
    snapshot.primitives.push_back(composition);

    if (state.probeValid) {
        EditorGizmoPrimitive probe;
        const glm::vec3      ray    = state.probeEnd - state.probeStart;
        const float          length = glm::length(ray);
        probe.id                    = "camera.probe";
        probe.kind                  = length > 1e-5f ? "line" : "point";
        probe.position              = coordinates(state.probeStart);
        probe.direction             = coordinates(length > 1e-5f ? ray / length : forward);
        probe.length                = length;
        probe.color                 = {1.0, .65, .2, 1.0};
        snapshot.primitives.push_back(probe);

        EditorGizmoPrimitive limit;
        limit.id       = "camera.probe-limit";
        limit.kind     = state.probeRadius > 0.f ? "sphere" : "point";
        limit.position = coordinates(state.probeLimit);
        limit.radius   = state.probeRadius;
        limit.color =
            state.obstructed ? std::array<double, 4>{1.0, .25, .2, 1.0} : std::array<double, 4>{.2, .85, .35, 1.0};
        snapshot.primitives.push_back(limit);
    }
    return eve::editing::applied<EditorGizmoSnapshot>(std::move(snapshot));
}

} // namespace eve::camera_editing
