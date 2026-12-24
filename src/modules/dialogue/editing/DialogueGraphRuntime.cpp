#include "dialogue/editing/DialogueGraph.h"

#include "dialogue/ConversationAuthoring.h"
#include "dialogue/editing/DialogueGraphInternal.h"

#include <memory>
#include <utility>

namespace eve::dialogue_editing {

Result<std::unique_ptr<dialogue::ConversationDocument>> DialogueGraphRuntimeBuilder::build(
    const GraphDocumentData& graph) const {
    using Document = std::unique_ptr<dialogue::ConversationDocument>;
    auto compiled  = detail::compileDefinition(graph);
    if (!compiled.ok()) return Result<Document>::failure(compiled.status());
    auto                     definition = std::move(compiled).takeValue();
    eve::dnut::SequenceAsset asset;
    asset.id      = std::move(definition.id);
    asset.version = definition.version;
    auto document = std::make_unique<dialogue::ConversationDocument>(std::move(asset));
    for (const auto& parameter : definition.parameters) {
        if (!document->addParameter(parameter))
            return eve::editing::failed<Document>(EditorStatus::Failed, RuleId("editor.dialogue.parameter-rejected"),
                                                  "Conversation parameter was rejected: " + parameter);
    }
    for (const auto& node : definition.nodes) {
        if (!document->addNode(node.id, node.kind))
            return eve::editing::failed<Document>(EditorStatus::Failed, RuleId("editor.dialogue.node-rejected"),
                                                  "Conversation node was rejected: " + node.id);
    }
    for (const auto& node : definition.nodes) {
        for (const auto& [key, value] : node.properties) {
            if (!document->setField(node.id, key, value))
                return eve::editing::failed<Document>(EditorStatus::Failed, RuleId("editor.dialogue.field-rejected"),
                                                      "Conversation field was rejected: " + node.id + "." + key);
        }
        if (!node.next.empty() && !document->setField(node.id, "next", node.next))
            return eve::editing::failed<Document>(EditorStatus::Failed, RuleId("editor.dialogue.next-rejected"),
                                                  "Conversation next target was rejected: " + node.id);
        for (const auto& route : node.routes) {
            if (!document->addRoute(node.id, route.label, route.target))
                return eve::editing::failed<Document>(EditorStatus::Failed, RuleId("editor.dialogue.route-rejected"),
                                                      "Conversation route was rejected: " + route.id);
        }
    }
    if (!document->setEntry(definition.entry) || !document->validate()) {
        std::vector<EditorDiagnostic> diagnostics;
        diagnostics.push_back(eve::editing::ruleDiagnostic(
            eve::DiagnosticCode::Failed, RuleId("editor.dialogue.runtime-validation"), DiagnosticSeverity::Error,
            "Conversation runtime validation failed"));
        for (int index = 0; index < document->getDiagnosticCount(); ++index)
            diagnostics.push_back(eve::editing::ruleDiagnostic(
                eve::DiagnosticCode::Failed, RuleId("editor.dialogue.runtime-diagnostic"),
                document->getDiagnosticSeverity(index) == "error" ? DiagnosticSeverity::Error
                                                                    : DiagnosticSeverity::Warning,
                document->getDiagnosticMessage(index)));
        return Result<Document>::failure(eve::Status(EditorStatus::Failed, std::move(diagnostics)));
    }
    return eve::editing::applied<Document>(std::move(document));
}

}  // namespace eve::dialogue_editing
