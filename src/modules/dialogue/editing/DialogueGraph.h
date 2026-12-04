#pragma once
#include "common/Export.h"


#include "dialogue/editing/DialogueEditingTypes.h"

#include <memory>
#include <string>

namespace eve::dialogue {
class ConversationDocument;
}

namespace eve::dialogue_editing {

/** @brief Validated, runtime-neutral conversation definition compiled from a graph. */
struct DialogueGraphCompileResult {
    Revision documentRevision = 0;
    EditorValue definition;
};

/** @brief `dialogue.conversation` domain for line, choice, branch and action flow. */
class EVENGINE_API_ORCHESTRATION DialogueGraphDomain final : public IGraphDomainProvider {
public:
    /** @brief Return the stable dialogue conversation domain identifier. */
    std::string domain() const override;
    /** @brief Can connect. */
    GraphConnectionDecision canConnect(const GraphPinRecord& from,
                                       const GraphPinRecord& to) const override;
    /** @brief Construct a line, branch, choice, call, command, wait, or end node. */
    Result<GraphNodeRecord> makeNode(const GraphNodeId& id, const std::string& kind) const;
    /** @brief Construct one stable labelled route for a branch or choice node. */
    Result<GraphNodeRecord> makeRouteNode(const GraphNodeId& id,
                                                const std::string& label = {}) const;
    /** @brief Validate and compile a borrowed graph into an owning deterministic definition.
     * @return Complete definition at the input revision or diagnostic rejection.
     * @thread Synchronous with an immutable graph; no callbacks or retained references.
     * @cost One complete graph traversal and value projection per compile.
     */
    [[nodiscard]] Result<DialogueGraphCompileResult> compile(const GraphDocumentData& graph) const;
};

/** @brief Optional bridge constructing the dialogue module's editable document. */
class EVENGINE_API_ORCHESTRATION DialogueGraphRuntimeBuilder {
public:
    /** @brief Compile a borrowed graph and build an independently owned ConversationDocument.
     * @return Exclusive document ownership or a validation failure without publication.
     * @thread Synchronous with an immutable graph; no callbacks or retained references.
     * @cost Traverses the complete graph once and validates the resulting runtime document.
     */
    [[nodiscard]] Result<std::unique_ptr<dialogue::ConversationDocument>> build(const GraphDocumentData& graph) const;
};

}  // namespace eve::dialogue_editing
