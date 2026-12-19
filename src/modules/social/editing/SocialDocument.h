#pragma once
#include "common/Export.h"


#include "editing/EditableTarget.h"
#include "editing/EditingAuthority.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace eve::social {
class SocialGraph;
}

namespace eve::social_editing {
using CapabilityId       = editing::CapabilityId;
using DiagnosticSeverity = editing::DiagnosticSeverity;
using DomainOperation    = editing::DomainOperation;
using EditRegion         = editing::EditRegion;
using EditorDiagnostic   = editing::Diagnostic;
using editing::Result;
using EditorStatus                  = editing::Status;
using EditorValue                   = editing::Value;
using IDomainOperationTarget        = editing::IDomainOperationTarget;
using IDomainOperationTargetStaging = editing::IDomainOperationTargetStaging;
using IEditableTarget               = editing::IEditableTarget;
using Revision                      = editing::Revision;
using RuleId                        = editing::RuleId;
using StableId                      = editing::StableId;
using TargetDescriptor              = editing::TargetDescriptor;
using TargetId                      = editing::TargetId;

/** @brief Stable social-graph entity metadata for graph presenters. */
struct SocialEntityRecord {
    StableId    id;
    std::string label;
    std::string category;
};

/** @brief Directed ownership, control, assignment or weighted relation edge. */
struct SocialEdgeRecord {
    StableId    id;
    StableId    source;
    StableId    target;
    std::string kind = "relation";
    std::string type;
    double      weight = 1.0;
};

/** @brief UI-neutral revisioned social graph authoring document. */
class EVENGINE_API_BACKENDS SocialDocumentTarget final : public ::eve::editing::EditableTargetState,
                                                         public virtual IEditableTarget,
                                                         public IDomainOperationTarget,
                                                         public IDomainOperationTargetStaging {
public:
    /** @brief Editor capability id. */
    static CapabilityId editorCapabilityId() { return CapabilityId("eve.editor.target.social-graph"); }
    /** @brief Social document target. */
    explicit SocialDocumentTarget(std::string id);
    /** @brief Target id. */
    TargetId         targetId() const override { return TargetId(id_); }
    /** @brief Describe. */
    TargetDescriptor describe() const override;
    /** @brief Query an optional target capability. @return Borrowed pointer owned by this target, or null. @lifetime
     * Valid until this target is destroyed or mutated. */
    void*                                   queryCapability(const CapabilityId& capability) override;
    /** @brief Applies domain operation. */
    Result<void>                      applyDomainOperation(const DomainOperation& operation) override;
    /** @brief Clones domain state. */
    std::unique_ptr<IDomainOperationTarget> cloneDomainState() const override;
    /** @brief Commits domain state. */
    Result<void> commitDomainState(std::unique_ptr<IDomainOperationTarget> candidate) override;
    /** @brief Enumerate entities in stable order. */
    std::vector<SocialEntityRecord> entities() const;
    /** @brief Enumerate edges in stable order. */
    std::vector<SocialEdgeRecord> edges() const;
    /** @brief Plan reversible entity creation or replacement. */
    Result<DomainOperation> makeSetEntity(const SocialEntityRecord& entity) const;
    /** @brief Plan deletion of an entity and reject it while edges reference it. */
    Result<DomainOperation> makeDeleteEntity(const StableId& id) const;
    /**
     * @brief Plan reversible edge creation or replacement.
     * @return A plan for existing endpoints, or Conflict when another edge
     *         occupies the same runtime slot. Owner and controller each have
     *         one slot per source, while assignments and relations are typed.
     */
    Result<DomainOperation> makeSetEdge(const SocialEdgeRecord& edge) const;
    /** @brief Plan reversible edge deletion. */
    Result<DomainOperation> makeDeleteEdge(const StableId& id) const;
    /** @brief Validate references, uniqueness constraints and finite weights. */
    std::vector<EditorDiagnostic> validate() const;
    /** @brief Capture deterministic schema-version-one graph content. */
    EditorValue snapshotValue() const;
    /** @brief Atomically load a validated graph snapshot. */
    Result<void> loadSnapshot(const EditorValue& snapshot);

private:
    [[nodiscard]] Result<void> checkEdgePublication(const SocialEdgeRecord& edge) const;
    [[nodiscard]] bool         entityInUse(const StableId& id) const;

    std::string                            id_;
    std::map<StableId, SocialEntityRecord> entities_;
    std::map<StableId, SocialEdgeRecord>   edges_;
};

/** @brief Publishes a complete validated social document to a runtime SocialGraph. */
class EVENGINE_API_BACKENDS SocialRuntimeApplier {
public:
    /** @brief Applies . */
    Result<void> apply(const SocialDocumentTarget& document, social::SocialGraph* runtime) const;
};

}  // namespace eve::social_editing
