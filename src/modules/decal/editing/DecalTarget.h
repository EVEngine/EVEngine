#pragma once

#include "common/ECS.h"
#include "editing/EditingGizmo.h"
#include "editing/EditingProperty.h"
#include "editing/EditingTargetOperations.h"
#include "editing/EditableTarget.h"

#include <array>
#include <map>
#include <string>
#include <utility>

namespace eve::graphics { class Mesh; class Texture; }
namespace eve::decal { class DecalManager; }

namespace eve::decal_editing {

using editing::CapabilityId; using editing::DiagnosticSeverity; using editing::DomainOperation;
using editing::EditRegion; using editing::GizmoSnapshot; using editing::IDomainOperationTarget;
using editing::IDomainOperationTargetStaging; using editing::IEditableTarget; using editing::IPropertyProvider;
using editing::PropertyDescriptor; using editing::PropertyFlag; using editing::PropertyPath;
using editing::PropertyReadResult; using editing::PropertyReadState; using editing::PropertySchema;
using editing::PropertySetMode; using editing::PropertyType; using editing::Revision; using editing::RuleId;
using editing::SelectionSnapshot; using editing::TargetDescriptor; using editing::TargetId;
using editing::Result;
using EditorStatus=editing::Status; using EditorValue=editing::Value; using EditorDiagnostic=editing::Diagnostic;
using EditorGizmoSnapshot=editing::GizmoSnapshot; using EditorGizmoPrimitive=editing::GizmoPrimitive;

inline constexpr std::array kMeshLodProperties{"mesh.lod0", "mesh.lod1", "mesh.lod2", "mesh.lod3"};

/** @brief Stable, serializable authoring document for one decal. */
class EVENGINE_API_DOMAINS DecalDocumentTarget final : public ::eve::editing::EditableTargetState,
                                                       public virtual IEditableTarget,
                                                       public IDomainOperationTarget,
                                                       public IDomainOperationTargetStaging,
                                                       public IPropertyProvider {
public:
    /** @brief Decal document target. */
    explicit DecalDocumentTarget(std::string id);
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
    /** @brief Read a renderer-neutral property by stable path. @return Borrowed pointer into this target, or null. @lifetime Valid until the target is mutated or destroyed. */
    const EditorValue* value(const std::string& path) const;
    /** @brief Validate projection geometry, fades, UVs and texture-channel rules. */
    std::vector<EditorDiagnostic> validate() const;
    /** @brief Whether the document specifies authored decal geometry. */
    [[nodiscard]] bool hasMeshGeometry() const;
    /** @brief Capture decal content with its current schema version. */
    EditorValue snapshotValue() const;
    /** @brief Atomically load v5 content or migrate v1–v4 content with compatible defaults. */
    Result<void> loadSnapshot(const EditorValue& snapshot);
private:
    /** @brief Matches. */
    bool matches(const SelectionSnapshot& selection) const;
    /** @brief Decal schema. */
    static PropertySchema decalSchema();
    static std::map<std::string,EditorValue> defaults();
    std::string                              id_;
    std::map<std::string,EditorValue> values_;
};

/** @brief Resolves decal assets and stable scene object references before a live generation is replaced. */
class IDecalRuntimeAssetResolver {
public:
    /** @brief Releases IDecalRuntimeAssetResolver resources. */
    virtual ~IDecalRuntimeAssetResolver() = default;
    /** @brief Resolve a borrowed texture, returning NotFound for missing assets. */
    virtual Result<graphics::Texture*> texture(const std::string& asset) const = 0;
    /** @brief Resolve a borrowed uploaded mesh whose lifetime covers publication. */
    virtual Result<graphics::Mesh*> mesh(const std::string&) const {
        return editing::failed<graphics::Mesh*>(EditorStatus::Unsupported, RuleId("editor.decal.mesh-resolver"),
                                                "Decal mesh resolver is required");
    }
    /** @brief Resolve a stable scene object key to a renderable in the active world. */
    virtual Result<ecs::EntityHandle> renderable(const std::string&) const {
        return editing::failed<ecs::EntityHandle>(EditorStatus::Unsupported, RuleId("editor.decal.target-resolver"),
                                                  "Decal renderable resolver is required");
    }
};

/** @brief Atomic publication boundary for a complete decal candidate. */
class IDecalRuntimeSink {
public:
    /** @brief Releases IDecalRuntimeSink resources. */
    virtual ~IDecalRuntimeSink() = default;
    /** @brief Publish a candidate while preserving runtime state on rejection. */
    virtual Result<void> publish(const DecalDocumentTarget& document) = 0;
};

/** @brief Candidate-first binding from one stable decal document to DecalManager. */
class EVENGINE_API_DOMAINS DecalRuntimeBinding final : public IDecalRuntimeSink {
public:
    /** @brief Decal runtime binding. */
    DecalRuntimeBinding(decal::DecalManager* manager, const IDecalRuntimeAssetResolver* assets)
        /** @brief Manager. */
        : manager_(manager), assets_(assets) {}
    /** @brief Publish a complete replacement; failure preserves the previous generation. */
    Result<void> publish(const DecalDocumentTarget& document) override;
    /** @brief Remove the currently published generation, if any. */
    Result<void> clear();
    /** @brief Runtime integer ID for diagnostics only. */
    int runtimeId() const { return runtimeId_; }
private:
    decal::DecalManager* manager_=nullptr; const IDecalRuntimeAssetResolver* assets_=nullptr;
    int runtimeId_=0;
};

/** @brief Candidate-first operation target synchronizing author state and a live decal. */
class EVENGINE_API_DOMAINS DecalPublishingTarget final : public IDomainOperationTarget,
                                                         public IDomainOperationTargetStaging {
public:
    /** @brief Decal publishing target. */
    DecalPublishingTarget(std::string id, IDecalRuntimeSink* sink)
        /** @brief Document. */
        : document_(std::move(id)), sink_(sink) {}
    /** @brief Target id. */
    TargetId targetId() const override { return TargetId(document_.targetId()); }
    /** @brief Revision. */
    std::uint64_t revision() const override { return document_.revision(); }
    /** @brief Dirty region. */
    EditRegion dirtyRegion() const override { return document_.dirtyRegion(); }
    /** @brief Clears dirty region. */
    void clearDirtyRegion() override { document_.clearDirtyRegion(); }
    /** @brief Applies domain operation. */
    Result<void> applyDomainOperation(const DomainOperation& operation) override;
    /** @brief Clones domain state. */
    std::unique_ptr<IDomainOperationTarget> cloneDomainState() const override;
    /** @brief Commits domain state. */
    Result<void> commitDomainState(std::unique_ptr<IDomainOperationTarget> candidate) override;
    /** @brief Migrate and publish a persisted snapshot as a single edit. */
    Result<void> loadSnapshot(const EditorValue& snapshot);
    /** @brief Mutable document used by the Inspector to plan operations. */
    DecalDocumentTarget& authoringTarget() { return document_; }
    /** @brief Immutable document used by previews and persistence. */
    const DecalDocumentTarget& authoringTarget() const { return document_; }
private:
    DecalDocumentTarget document_; IDecalRuntimeSink* sink_=nullptr; bool staging_=false;
};

/** @brief Builds projection-box and normal overlays for decal placement tools. */
class EVENGINE_API_DOMAINS DecalGizmoPreviewService {
public:
    /** @brief Create a revision-bound projection volume and direction arrow. */
    EditorGizmoSnapshot build(const DecalDocumentTarget& document) const;
};

}  // namespace eve::decal_editing
