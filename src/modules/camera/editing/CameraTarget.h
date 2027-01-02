#pragma once

#include "editing/EditingAuthority.h"
#include "editing/EditingGizmo.h"
#include "editing/EditingProperty.h"
#include "editing/EditableTarget.h"

#include <glm/glm.hpp>

#include <memory>
#include <string>
#include <vector>

namespace eve::camera { class CameraController; }
namespace eve::graphics { class Camera3D; }

namespace eve::camera_editing {

using CapabilityId=editing::CapabilityId;using DiagnosticSeverity=editing::DiagnosticSeverity;using DomainOperation=editing::DomainOperation;
using EditRegion=editing::EditRegion;using EditorDiagnostic=editing::Diagnostic;using editing::Result;
using EditorStatus=editing::Status;using EditorValue=editing::Value;using IDomainOperationTarget=editing::IDomainOperationTarget;
using IDomainOperationTargetStaging=editing::IDomainOperationTargetStaging;using IEditableTarget=editing::IEditableTarget;
using IPropertyProvider=editing::IPropertyProvider;using ObjectId=editing::ObjectId;using PropertyDescriptor=editing::PropertyDescriptor;
using PropertyFlag=editing::PropertyFlag;using PropertyPath=editing::PropertyPath;using PropertyReadResult=editing::PropertyReadResult;
using PropertyReadState=editing::PropertyReadState;using PropertySchema=editing::PropertySchema;using PropertySetMode=editing::PropertySetMode;
using PropertyType=editing::PropertyType;using Revision=editing::Revision;using RuleId=editing::RuleId;
using SelectionSnapshot=editing::SelectionSnapshot;using TargetDescriptor=editing::TargetDescriptor;using TargetId=editing::TargetId;
using EditorGizmoSnapshot=editing::GizmoSnapshot;using EditorGizmoPrimitive=editing::GizmoPrimitive;using editing::validatePropertyValue;

/** @brief Stable authored camera rig independent of a live scene camera. */
struct CameraRigValue {
    ObjectId id;
    std::string name;
    std::string mode = "follow";
    int priority = 0;
    bool enabled = true;
    glm::vec3 target{0.f};
    glm::vec3 offset{0.f, 2.f, 6.f};
    glm::vec3 lookAhead{0.f};
    glm::vec2 composition{0.f};
    float radius = 10.f;
    float azimuth = 45.f;
    float elevation = 30.f;
    float yaw = 0.f;
    float pitch = 0.f;
    float fov = 60.f;
    float smooth = 6.f;
    float maxSpeed = 0.f;
};

/** @brief Stable camera timeline key (cut, event, or scalar automation). */
struct CameraTimelineKeyValue {
    ObjectId id;
    std::string kind;
    float time = 0.f;
    ObjectId rig;
    float blend = 0.f;
    std::string property;
    float value = 0.f;
    std::string name;
    std::string data;
    std::string curve = "smoothstep";
};

/** @brief Revisioned camera-rig and director-timeline editing document. */
class EVENGINE_API_DOMAINS CameraDocumentTarget final : public ::eve::editing::EditableTargetState,
                                                        public virtual IEditableTarget,
                                                        public IDomainOperationTarget,
                                                        public IDomainOperationTargetStaging,
                                                        public IPropertyProvider {
public:
    /** @brief Camera document target. */
    explicit CameraDocumentTarget(std::string id);
    /** @brief Target id. */
    TargetId         targetId() const override { return TargetId(id_); }
    /** @brief Describe. */
    TargetDescriptor describe() const override;
    /** @brief Query an optional target capability. @return Borrowed pointer owned by this target, or null. @lifetime Valid until this target is destroyed or mutated. */
    void* queryCapability(const CapabilityId& capability) override;
    /** @brief Applies domain operation. */
    Result<void> applyDomainOperation(const DomainOperation& operation) override;
    /** @brief Clones domain state. */
    std::unique_ptr<IDomainOperationTarget> cloneDomainState() const override;
    /** @brief Commits domain state. */
    Result<void> commitDomainState(std::unique_ptr<IDomainOperationTarget> candidate) override;
    /** @brief Current revision. */
    eve::Result<eve::Revision> currentRevision(const SelectionSnapshot& selection) const override;
    /** @brief Schema. */
    PropertySchema schema(const SelectionSnapshot& selection) const override;
    /** @brief Reads . */
    PropertyReadResult read(const SelectionSnapshot& selection, const PropertyPath& path) const override;
    /** @brief Make set. */
    Result<DomainOperation> makeSet(const SelectionSnapshot& selection, const PropertyPath& path,
                                          const EditorValue& value, PropertySetMode mode) const override;
    /** @brief Make reset. */
    Result<DomainOperation> makeReset(const SelectionSnapshot& selection,
                                            const PropertyPath& path) const override;
    /** @brief Add a rig with a stable identity. */
    Result<DomainOperation> makeCreateRig(const CameraRigValue& rig) const;
    /** @brief Delete a rig only when no timeline cut references it. */
    Result<DomainOperation> makeDeleteRig(const ObjectId& id) const;
    /** @brief Add a stable timeline key. */
    Result<DomainOperation> makeCreateKey(const CameraTimelineKeyValue& key) const;
    /** @brief Replace a timeline key while retaining its stable identity. */
    Result<DomainOperation> makeUpdateKey(const CameraTimelineKeyValue& key) const;
    /** @brief Remove a timeline key. */
    Result<DomainOperation> makeDeleteKey(const ObjectId& id) const;
    /** @brief Return authored rigs in stable document order. */
    const std::vector<CameraRigValue>& rigs() const { return rigs_; }
    /** @brief Return timeline keys sorted by time then stable identity. */
    std::vector<CameraTimelineKeyValue> timeline() const;
    /** @brief Validate references, ranges, names and document budgets. */
    std::vector<EditorDiagnostic> validate() const;
    /** @brief Capture a versioned atomic persistence value. */
    EditorValue snapshotValue() const;
    /** @brief Atomically replace the document from a snapshot. */
    Result<void> loadSnapshot(const EditorValue& snapshot);
private:
    /** @brief Matches. */
    bool matches(const SelectionSnapshot& selection) const;
    /** @brief Content value. */
    EditorValue contentValue() const;
    /** @brief Replacement. */
    Result<DomainOperation> replacement(EditorValue content, std::string property = {}) const;
    std::string                   id_;
    std::vector<CameraRigValue> rigs_; std::vector<CameraTimelineKeyValue> keys_;
};

/** @brief Renderer-neutral camera pose sampled from an authored timeline. */
struct CameraPreviewPose {
    glm::vec3 eye{0.f};
    glm::vec3 target{0.f};
    float     fov = 60.f;
    ObjectId  rig;
    float     blendWeight = 1.f;
};

/** @brief Deterministic scrub evaluator and camera/frustum gizmo producer. */
class EVENGINE_API_DOMAINS CameraPreview {
public:
    /** @brief Evaluate the authored shot, transition and scalar keys at a bounded time. */
    Result<CameraPreviewPose> evaluate(const CameraDocumentTarget& document, float time) const;
    /** @brief Build camera position, look line, target and near-plane overlay primitives. */
    Result<EditorGizmoSnapshot> gizmo(const CameraDocumentTarget& document, float time) const;
};

/** @brief Candidate-first bridge from camera assets to CameraController. */
class EVENGINE_API_DOMAINS CameraDocumentRuntime {
public:
    /** @brief Camera document runtime. */
    CameraDocumentRuntime();
    /** @brief Camera document runtime. */
    ~CameraDocumentRuntime();
    /**
     * @brief Build a complete controller before replacing the active generation.
     * @param document Source document borrowed for this call.
     * @param camera Optional camera borrowed by the published controller. Pass nullptr to publish without a camera.
     * @return Applied, or a diagnostic with the active generation and its camera preserved.
     * @ownership Keep the camera alive while it is attached. Before destroying it, detach it on the controller or
     * successfully publish with a different camera or nullptr.
     * @thread Call on the controller-owning thread. No callbacks are invoked.
     * @cost Rebuilds all document rigs and timeline keys. Publish when the document changes.
     */
    [[nodiscard]] Result<void> publish(const CameraDocumentTarget& document, graphics::Camera3D* camera);
    /**
     * @brief Borrow the active controller on its owning thread.
     * @return Runtime-owned pointer, or nullptr until the first successful publish.
     * @lifetime Valid until the next successful publish or runtime destruction.
     */
    [[nodiscard]] camera::CameraController* controller() const { return controller_.get(); }
    /** @brief Apply an authored edit in place and resample the playhead without replacing the live controller. */
    Result<void> refresh(const CameraDocumentTarget& document);
    /** @brief Build a live camera overlay from the most recent runtime evaluation. */
    Result<EditorGizmoSnapshot> debugGizmo() const;
    /** @brief Revision. */
    Revision revision() const { return revision_; }
private:
    std::unique_ptr<camera::CameraController> controller_;
    Revision                                  revision_ = 0;
    std::string                               target_;
};

} // namespace eve::camera_editing
