#pragma once
#include "common/Export.h"


#include "editing/EditableTarget.h"
#include "editing/EditingProperty.h"
#include "editing/EditingTargetOperations.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace eve::graphics {
class Graphics;
class Texture;
class Canvas;
}  // namespace eve::graphics
namespace eve::stylize {
class StyleInstance;
class StyleRecipe;
}  // namespace eve::stylize

namespace eve::stylize_editing {

using editing::CapabilityId;
using editing::DiagnosticSeverity;
using editing::DomainOperation;
using editing::EditRegion;
using editing::IDomainOperationTarget;
using editing::IDomainOperationTargetStaging;
using editing::IEditableTarget;
using editing::IPropertyProvider;
using editing::ObjectId;
using editing::PropertyDescriptor;
using editing::PropertyFlag;
using editing::PropertyPath;
using editing::PropertyReadResult;
using editing::PropertyReadState;
using editing::PropertySchema;
using editing::PropertySetMode;
using editing::PropertyType;
using editing::Revision;
using editing::RuleId;
using editing::SelectionSnapshot;
using editing::TargetDescriptor;
using editing::TargetId;
using editing::Result;
using EditorStatus     = editing::Status;
using EditorValue      = editing::Value;
using EditorDiagnostic = editing::Diagnostic;

/** @brief Stable pass in an authored stylization recipe. */
struct StylizePassValue {
    ObjectId                      id;
    std::string                   style;
    bool                          enabled  = true;
    int                           priority = 0;
    std::map<std::string, double> overrides;
};

/** @brief Serializable ordered style recipe with dynamic parameter Inspector. */
class EVENGINE_API_DOMAINS StylizeRecipeTarget final : public ::eve::editing::EditableTargetState,
                                                       public virtual IEditableTarget,
                                                       public IDomainOperationTarget,
                                                       public IDomainOperationTargetStaging,
                                                       public IPropertyProvider {
public:
    /** @brief Stylize recipe target. */
    explicit StylizeRecipeTarget(std::string id);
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
    Result<void>            commitDomainState(std::unique_ptr<IDomainOperationTarget> candidate) override;
    /** @brief Current revision. */
    eve::Result<eve::Revision>    currentRevision(const SelectionSnapshot& selection) const override;
    /** @brief Schema. */
    PropertySchema                schema(const SelectionSnapshot& selection) const override;
    /** @brief Reads . */
    PropertyReadResult            read(const SelectionSnapshot& selection, const PropertyPath& path) const override;
    /** @brief Make set. */
    Result<DomainOperation> makeSet(const SelectionSnapshot& selection, const PropertyPath& path,
                                          const EditorValue& value, PropertySetMode mode) const override;
    /** @brief Make reset. */
    Result<DomainOperation> makeReset(const SelectionSnapshot& selection,
                                            const PropertyPath&      path) const override;
    /** @brief Plan insertion of a known style under a stable pass ID. */
    Result<DomainOperation> makeCreate(const ObjectId& id, const std::string& style) const;
    /** @brief Plan removal of one pass. */
    Result<DomainOperation> makeDelete(const ObjectId& id) const;
    /** @brief Plan stable reordering by destination index. */
    Result<DomainOperation> makeMove(const ObjectId& id, std::size_t index) const;
    /** @brief Return ordered immutable pass values. */
    std::vector<StylizePassValue> passes() const;
    /** @brief Validate style existence, stage compatibility, parameters and budgets. */
    std::vector<EditorDiagnostic> validate() const;
    /** @brief Capture schema-version-one ordered recipe. */
    EditorValue snapshotValue() const;
    /** @brief Atomically load and validate a persisted recipe. */
    Result<void> loadSnapshot(const EditorValue& snapshot);

private:
    /** @brief Matches. */
    bool                                 matches(const SelectionSnapshot& selection) const;
    /** @brief Content value. */
    EditorValue                          contentValue() const;
    /** @brief Replacement. */
    Result<DomainOperation>        replacement(EditorValue payload, std::string property = {}) const;
    std::string                          id_;
    std::map<ObjectId, StylizePassValue> passes_;
    std::vector<ObjectId>                order_;
};

/** @brief Compiled, owned StyleRecipe generation used for live and offscreen preview. */
class EVENGINE_API_DOMAINS StylizeRecipeRuntime {
public:
    /** @brief Stylize recipe runtime. */
    StylizeRecipeRuntime();
    /** @brief Stylize recipe runtime. */
    ~StylizeRecipeRuntime();
    /**
     * @brief Compile a complete candidate before replacing the active generation.
     * @param document Borrowed recipe document, used during publication.
     * @param graphics Graphics provider whose resources the generation borrows until retirement.
     * @thread Main/render thread only.
     * @cost Compiles all enabled passes once per published revision and Graphics lifetime.
     */
    Result<void> publish(const StylizeRecipeTarget& document, graphics::Graphics* graphics);
    /**
     * @brief Apply the active post recipe into an explicit destination Canvas.
     * @param graphics The live Graphics provider that compiled the active generation.
     * @param source Borrowed source texture belonging to @p graphics.
     * @param destination Borrowed destination canvas belonging to @p graphics.
     * @param expectedRevision Revision of the requested generation.
     * @thread Main/render thread only.
     */
    Result<void> apply(graphics::Graphics* graphics, graphics::Texture* source, graphics::Canvas* destination,
                             Revision expectedRevision) const;
    /** @brief Revision of the compiled generation, or zero before publication. */
    Revision revision() const { return revision_; }

private:
    std::vector<std::unique_ptr<stylize::StyleInstance>> instances_;
    std::unique_ptr<stylize::StyleRecipe>                recipe_;
    std::weak_ptr<const void>                            graphicsLifetime_;
    graphics::Graphics*                                  graphics_ = nullptr;
    Revision                                             revision_ = 0;
};

}  // namespace eve::stylize_editing
