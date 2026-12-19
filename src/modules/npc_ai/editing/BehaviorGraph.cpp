#include "npc_ai/editing/BehaviorGraph.h"

#include <algorithm>
#include <set>
#include <utility>

namespace eve::npc_ai_editing {
namespace {
EditorDiagnostic diagnostic(const char* rule, std::string message) {
    return eve::editing::ruleDiagnostic(eve::DiagnosticCode::PreconditionViolation,
                                        RuleId(rule), DiagnosticSeverity::Error,
                                        std::move(message));
}
}  // namespace

GraphConnectionDecision BehaviorGraphDomain::canConnect(const GraphPinRecord& from,
                                                         const GraphPinRecord& to) const {
    GraphConnectionDecision result;
    if (from.direction != GraphPinDirection::Output || to.direction != GraphPinDirection::Input)
        result.diagnostics.push_back(diagnostic("editor.behavior.pin-direction",
                                                "Behavior edges must connect an output to an input"));
    else if (from.node == to.node)
        result.diagnostics.push_back(
            diagnostic("editor.behavior.self-edge", "Behavior nodes cannot connect to themselves"));
    else if (from.type != "flow" || to.type != "flow")
        result.diagnostics.push_back(
            diagnostic("editor.behavior.pin-type", "Behavior control edges require flow pins"));
    result.allowed = result.diagnostics.empty();
    return result;
}

BehaviorCompileResult BehaviorGraphDomain::compile(const GraphDocumentData& graph) const {
    BehaviorCompileResult result; result.documentRevision = graph.revision;
    if (graph.domain != domain()) {
        result.diagnostics.push_back(
            diagnostic("editor.behavior.domain", "Graph domain must be behavior")); return result;
    }
    if (graph.schemaVersion != 1) {
        result.diagnostics.push_back(
            diagnostic("editor.behavior.schema-version", "Unsupported behavior graph schema version"));
        return result;
    }
    std::map<GraphNodeId, const GraphNodeRecord*> nodes;
    std::map<GraphPinId, const GraphPinRecord*>   pins;
    std::vector<GraphNodeId> roots;
    static const std::set<std::string> supported{"root", "sequence", "selector", "condition", "action"};
    for (const auto& node : graph.nodes) {
        if (node.id.empty())
            result.diagnostics.push_back(
                diagnostic("editor.behavior.invalid-node", "Behavior node ids must not be empty"));
        if (!nodes.emplace(node.id, &node).second)
            result.diagnostics.push_back(
                diagnostic("editor.behavior.duplicate-node", "Behavior node ids must be unique"));
        if (!supported.contains(node.type))
            result.diagnostics.push_back(diagnostic("editor.behavior.unsupported-node",
                                                    "Unsupported behavior node type: " + node.type));
        if (node.type == "root") roots.push_back(node.id);
        for (const auto& pin : node.pins) {
            if (pin.id.empty() || pin.node != node.id)
                result.diagnostics.push_back(diagnostic("editor.behavior.invalid-pin",
                                                        "Behavior pins require an id and their enclosing node owner"));
            if (!pins.emplace(pin.id, &pin).second)
                result.diagnostics.push_back(
                    diagnostic("editor.behavior.duplicate-pin", "Behavior pin ids must be unique"));
        }
    }
    if (roots.size() != 1)
        result.diagnostics.push_back(
            diagnostic("editor.behavior.root-count", "Behavior graph requires exactly one root"));
    std::map<GraphNodeId, std::vector<GraphNodeId>> children;
    std::map<GraphNodeId, int> parents;
    for (const auto& edge : graph.edges) {
        const auto from = pins.find(edge.from), to = pins.find(edge.to);
        if (from == pins.end() || to == pins.end()) {
            result.diagnostics.push_back(diagnostic("editor.behavior.dangling-edge",
                                                    "Behavior edge references a missing pin")); continue;
        }
        const auto decision = canConnect(*from->second, *to->second);
        if (!decision.allowed) {
            result.diagnostics.insert(result.diagnostics.end(), decision.diagnostics.begin(),
                                      decision.diagnostics.end());
            continue;
        }
        children[from->second->node].push_back(to->second->node);
        ++parents[to->second->node];
    }
    for (const auto& [node, count] : parents) if (count > 1)
        result.diagnostics.push_back(diagnostic("editor.behavior.multiple-parents",
                                                "Behavior node " + node.value() + " has multiple parents"));
    if (!roots.empty() && parents[roots.front()] != 0)
        result.diagnostics.push_back(
            diagnostic("editor.behavior.root-parent", "Behavior root cannot have a parent"));
    std::set<GraphNodeId> visiting, visited;
    struct VisitFrame {
        GraphNodeId id;
        std::size_t nextChild = 0;
    };
    std::vector<VisitFrame>  pending;
    std::vector<GraphNodeId> preorder;
    if (!roots.empty()) {
        visiting.insert(roots.front());
        pending.push_back({roots.front()});
        preorder.push_back(roots.front());
    }
    while (!pending.empty()) {
        auto&       frame       = pending.back();
        const auto& descendants = children[frame.id];
        if (frame.nextChild == descendants.size()) {
            visiting.erase(frame.id);
            visited.insert(frame.id);
            pending.pop_back();
            continue;
        }
        const auto& child = descendants[frame.nextChild++];
        if (visiting.contains(child)) {
            result.diagnostics.push_back(diagnostic("editor.behavior.cycle", "Behavior graph contains a cycle"));
            continue;
        }
        if (visited.contains(child)) continue;
        visiting.insert(child);
        pending.push_back({child});
        preorder.push_back(child);
    }
    for (const auto& [id, node] : nodes) {
        if (!visited.contains(id)) result.diagnostics.push_back(diagnostic(
            "editor.behavior.unreachable-node",
            "Behavior node " + id.value() + " is unreachable from root"));
        const std::size_t count = children[id].size();
        if ((node->type == "root" && count != 1) ||
            ((node->type == "condition" || node->type == "action") && count != 0) ||
            ((node->type == "sequence" || node->type == "selector") && count == 0))
            result.diagnostics.push_back(diagnostic(
                "editor.behavior.child-count",
                "Behavior node has an invalid number of children: " + id.value()));
    }
    if (std::any_of(result.diagnostics.begin(), result.diagnostics.end(), [](const EditorDiagnostic& diagnostic) {
            return diagnostic.severity() == DiagnosticSeverity::Error;
        })) return result;
    result.root = roots.front();
    result.instructions.reserve(preorder.size());
    for (const auto& id : preorder) {
        const auto* node = nodes.at(id);
        result.instructions.push_back({id, node->type, node->properties, children[id]});
    }
    result.status = EditorStatus::Applied;
    return result;
}

}  // namespace eve::npc_ai_editing
