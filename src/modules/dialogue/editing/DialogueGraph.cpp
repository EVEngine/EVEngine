#include "dialogue/editing/DialogueGraph.h"
#include "dialogue/editing/DialogueGraphInternal.h"

#include <map>
#include <set>
#include <utility>

namespace eve::dialogue_editing {
namespace {

constexpr auto dialogueDomain = "dialogue.conversation";

const EditorValue* field(const EditorValue& value, const char* key) {
    const auto* object = value.getIf<EditorValue::Object>();
    if (!object) return nullptr;
    const auto found = object->find(key);
    return found == object->end() ? nullptr : &found->second;
}

void diagnostic(std::vector<EditorDiagnostic>& diagnostics, const char* rule, std::string message) {
    diagnostics.push_back(eve::editing::ruleDiagnostic(eve::DiagnosticCode::InvalidArgument, RuleId(rule),
                                                       DiagnosticSeverity::Error, std::move(message)));
}

bool connects(const GraphPinRecord& from, const GraphPinRecord& to) {
    return from.direction == GraphPinDirection::Output && to.direction == GraphPinDirection::Input &&
           from.type == "dialogue.flow" && to.type == "dialogue.flow" && from.node != to.node;
}

bool isDialogueKind(const std::string& kind) {
    static const std::set<std::string> kinds{"line", "branch", "choice", "call", "command", "wait", "end"};
    return kinds.contains(kind);
}

const std::set<std::string>& propertyKeys(const std::string& kind) {
    static const std::set<std::string> line{"speaker", "text", "pool", "i18nKey", "voice", "expression"};
    static const std::set<std::string> call{"target", "returnNode", "arguments"};
    static const std::set<std::string> command{"target", "expression", "arguments"};
    static const std::set<std::string> route{"label"};
    static const std::set<std::string> empty;
    if (kind == "line") return line;
    if (kind == "call") return call;
    if (kind == "command") return command;
    if (kind == "route") return route;
    return empty;
}

EditorValue::Object defaultProperties(const std::string& kind) {
    EditorValue::Object properties;
    if (kind == "line") {
        properties["speaker"] = "";
        properties["text"] = "";
        properties["pool"] = "";
        properties["i18nKey"] = "";
        properties["voice"] = "";
        properties["expression"] = "";
    } else if (kind == "call") {
        properties["target"] = "";
        properties["returnNode"] = "";
        properties["arguments"] = "{}";
    } else if (kind == "command") {
        properties["target"] = "";
        properties["expression"] = "";
        properties["arguments"] = "{}";
    }
    return properties;
}

}  // namespace

std::string DialogueGraphDomain::domain() const { return dialogueDomain; }

GraphConnectionDecision DialogueGraphDomain::canConnect(const GraphPinRecord& from,
                                                         const GraphPinRecord& to) const {
    GraphConnectionDecision decision;
    decision.allowed = connects(from, to);
    if (!decision.allowed)
        decision.diagnostics.push_back(eve::editing::ruleDiagnostic(
            eve::DiagnosticCode::PreconditionViolation, RuleId("editor.dialogue.invalid-connection"),
            DiagnosticSeverity::Error, "Dialogue flow requires output-to-input pins on distinct nodes"));
    return decision;
}

Result<GraphNodeRecord> DialogueGraphDomain::makeNode(const GraphNodeId& id,
                                                            const std::string& kind) const {
    if (id.empty() || !isDialogueKind(kind))
        return eve::editing::failed<GraphNodeRecord>(EditorStatus::Rejected, RuleId("editor.dialogue.invalid-node"),
                                                     "Dialogue node requires an id and supported kind");
    GraphNodeRecord node;
    node.id = id;
    node.type = "dialogue." + kind;
    node.properties = EditorValue(defaultProperties(kind));
    node.pins.push_back({GraphPinId(id.value() + ".in"), id, "dialogue.flow", GraphPinDirection::Input});
    if (kind != "end")
        node.pins.push_back({GraphPinId(id.value() + ".out"), id, "dialogue.flow",
                             GraphPinDirection::Output});
    return eve::editing::applied<GraphNodeRecord>(std::move(node));
}

Result<GraphNodeRecord> DialogueGraphDomain::makeRouteNode(const GraphNodeId& id,
                                                                 const std::string& label) const {
    if (id.empty())
        return eve::editing::failed<GraphNodeRecord>(EditorStatus::Rejected, RuleId("editor.dialogue.invalid-route"),
                                                     "Dialogue route requires an id");
    GraphNodeRecord node;
    node.id = id;
    node.type = "dialogue.route";
    node.properties = EditorValue::Object{{"label", label}};
    node.pins = {{GraphPinId(id.value() + ".in"), id, "dialogue.flow", GraphPinDirection::Input},
                 {GraphPinId(id.value() + ".out"), id, "dialogue.flow", GraphPinDirection::Output}};
    return eve::editing::applied<GraphNodeRecord>(std::move(node));
}

Result<detail::CompiledDefinition> detail::compileDefinition(const GraphDocumentData& graph) {
    using Compiled = Result<CompiledDefinition>;
    if (graph.domain != dialogueDomain)
        return eve::editing::failed<CompiledDefinition>(EditorStatus::Rejected, RuleId("editor.dialogue.wrong-domain"),
                                                        "Graph is not a dialogue conversation document");
    if (graph.schemaVersion != 1)
        return eve::editing::failed<CompiledDefinition>(EditorStatus::Unsupported,
                                                        RuleId("editor.dialogue.unsupported-schema"),
                                                        "Dialogue graph schema version is unsupported");
    const auto* idValue = field(graph.parameters, "id");
    const auto* versionValue = field(graph.parameters, "version");
    const auto* entryValue = field(graph.parameters, "entry");
    const auto* parametersValue = field(graph.parameters, "parameters");
    const auto* id = idValue ? idValue->getIf<std::string>() : nullptr;
    const auto* version = versionValue ? versionValue->getIf<int64_t>() : nullptr;
    const auto* entry = entryValue ? entryValue->getIf<std::string>() : nullptr;
    const auto* parameters = parametersValue ? parametersValue->getIf<EditorValue::Array>() : nullptr;
    if (!id || id->empty() || !version || *version <= 0 || !std::in_range<int>(*version) || !entry || entry->empty() ||
        !parameters)
        return eve::editing::failed<CompiledDefinition>(
            EditorStatus::Failed, RuleId("editor.dialogue.invalid-document"),
            "Dialogue parameters require id, positive runtime-sized version, entry and a parameter array");

    std::vector<EditorDiagnostic>                 diagnostics;
    CompiledDefinition                            definition{*id, static_cast<int>(*version), *entry, {}, {}};
    std::map<GraphNodeId, const GraphNodeRecord*> nodes;
    std::map<GraphPinId, const GraphPinRecord*>   pins;
    for (const GraphNodeRecord& node : graph.nodes) {
        const std::string kind = node.type.starts_with("dialogue.") ? node.type.substr(9) : "";
        if (!isDialogueKind(kind) && kind != "route") {
            diagnostic(diagnostics, "editor.dialogue.unknown-node", "Unknown dialogue node type: " + node.type);
            continue;
        }
        if (node.id.empty()) {
            diagnostic(diagnostics, "editor.dialogue.empty-node", "Dialogue nodes require stable identities");
            continue;
        }
        if (!nodes.emplace(node.id, &node).second) {
            diagnostic(diagnostics, "editor.dialogue.duplicate-node", "Duplicate dialogue node id: " + node.id.value());
            continue;
        }
        int inputs = 0, outputs = 0;
        for (const GraphPinRecord& pin : node.pins) {
            if (pin.id.empty() || pin.node != node.id || pin.type != "dialogue.flow") {
                diagnostic(diagnostics, "editor.dialogue.invalid-pin",
                           "Dialogue pin has invalid identity, owner or type");
                continue;
            }
            if (!pins.emplace(pin.id, &pin).second)
                diagnostic(diagnostics, "editor.dialogue.duplicate-pin",
                           "Duplicate dialogue pin id: " + pin.id.value());
            if (pin.direction == GraphPinDirection::Input) ++inputs;
            if (pin.direction == GraphPinDirection::Output) ++outputs;
        }
        if (inputs != 1 || outputs != (kind == "end" ? 0 : 1) ||
            node.pins.size() != static_cast<std::size_t>(inputs + outputs))
            diagnostic(diagnostics, "editor.dialogue.pin-layout", "Invalid dialogue pin layout: " + node.id.value());
    }
    const auto entryNode = nodes.find(GraphNodeId(*entry));
    if (entryNode == nodes.end() || entryNode->second->type == "dialogue.route")
        diagnostic(diagnostics, "editor.dialogue.invalid-entry", "Entry must reference a dialogue business node");

    std::map<GraphNodeId, std::vector<GraphNodeId>> outgoing;
    std::map<GraphNodeId, std::vector<GraphNodeId>> incoming;
    for (const GraphEdgeRecord& edge : graph.edges) {
        const auto from = pins.find(edge.from);
        const auto to   = pins.find(edge.to);
        if (from == pins.end() || to == pins.end()) {
            diagnostic(diagnostics, "editor.dialogue.dangling-edge", "Dialogue edge references a missing pin");
            continue;
        }
        if (!connects(*from->second, *to->second)) {
            diagnostic(diagnostics, "editor.dialogue.invalid-edge", "Dialogue edge has invalid direction or type");
            continue;
        }
        outgoing[from->second->node].push_back(to->second->node);
        incoming[to->second->node].push_back(from->second->node);
    }

    for (const auto& [nodeId, node] : nodes) {
        const std::string kind = node->type.substr(9);
        const auto* properties = node->properties.getIf<EditorValue::Object>();
        CompiledNode      compiled{nodeId.value(), kind, {}, {}, {}};
        if (!properties) {
            diagnostic(diagnostics, "editor.dialogue.invalid-properties",
                       "Dialogue node properties must be an object: " + nodeId.value());
        } else {
            const auto& allowed = propertyKeys(kind);
            for (const auto& [key, value] : *properties) {
                const auto* text = value.getIf<std::string>();
                if (!allowed.contains(key) || !text)
                    diagnostic(diagnostics, "editor.dialogue.invalid-property",
                               "Dialogue property is unknown or not a string: " + nodeId.value() + "." + key);
                else
                    compiled.properties.emplace(key, *text);
            }
            for (const std::string& key : allowed)
                if (!properties->contains(key))
                    diagnostic(diagnostics, "editor.dialogue.missing-property",
                               "Dialogue node is missing property: " + nodeId.value() + "." + key);
        }
        if (kind == "route") {
            if (incoming[nodeId].size() != 1 || outgoing[nodeId].size() != 1)
                diagnostic(diagnostics, "editor.dialogue.incomplete-route",
                           "Route requires exactly one source and target: " + nodeId.value());
            else {
                const auto source = nodes.at(incoming[nodeId].front());
                if (source->type != "dialogue.branch" && source->type != "dialogue.choice")
                    diagnostic(diagnostics, "editor.dialogue.invalid-route-source",
                               "Routes may only originate from branch or choice nodes: " + nodeId.value());
                if (nodes.at(outgoing[nodeId].front())->type == "dialogue.route")
                    diagnostic(diagnostics, "editor.dialogue.invalid-route-target",
                               "A route must target a business node: " + nodeId.value());
            }
            continue;
        }
        const bool routed = kind == "branch" || kind == "choice";
        for (const GraphNodeId& target : outgoing[nodeId]) {
            const bool targetIsRoute = nodes.at(target)->type == "dialogue.route";
            if (routed != targetIsRoute)
                diagnostic(diagnostics, "editor.dialogue.invalid-flow",
                           routed ? "Branch and choice outputs must connect through route nodes"
                                  : "Only branch and choice nodes may connect to route nodes");
        }
        if (kind == "end" && !outgoing[nodeId].empty())
            diagnostic(diagnostics, "editor.dialogue.end-has-output", "End node cannot have outgoing flow");
        if (!routed && kind != "end" && outgoing[nodeId].size() != 1)
            diagnostic(diagnostics, "editor.dialogue.next-required",
                       "Dialogue node requires exactly one next target: " + nodeId.value());
        if (routed && outgoing[nodeId].empty())
            diagnostic(diagnostics, "editor.dialogue.route-required",
                       "Branch or choice requires at least one route: " + nodeId.value());

        if (!routed && kind != "end" && outgoing[nodeId].size() == 1) compiled.next = outgoing[nodeId].front().value();
        if (routed) {
            for (const GraphNodeId& routeId : outgoing[nodeId]) {
                if (nodes.at(routeId)->type != "dialogue.route" || outgoing[routeId].size() != 1) continue;
                const EditorValue* labelValue = field(nodes.at(routeId)->properties, "label");
                const auto* label = labelValue ? labelValue->getIf<std::string>() : nullptr;
                if (!label)
                    diagnostic(diagnostics, "editor.dialogue.invalid-route-label",
                               "Route label must be a string: " + routeId.value());
                else
                    compiled.routes.push_back({routeId.value(), *label, outgoing[routeId].front().value()});
            }
        }
        definition.nodes.push_back(std::move(compiled));
    }
    std::set<std::string> parameterNames;
    for (const EditorValue& parameter : *parameters) {
        const auto* name = parameter.getIf<std::string>();
        if (!name || name->empty() || !parameterNames.insert(*name).second)
            diagnostic(diagnostics, "editor.dialogue.invalid-parameter",
                       "Conversation parameters must be unique non-empty strings");
        else
            definition.parameters.push_back(*name);
    }
    if (!diagnostics.empty()) return Compiled::failure(eve::Status(EditorStatus::Failed, std::move(diagnostics)));
    return eve::editing::applied<CompiledDefinition>(std::move(definition));
}

Result<DialogueGraphCompileResult> DialogueGraphDomain::compile(const GraphDocumentData& graph) const {
    auto compiled = detail::compileDefinition(graph);
    if (!compiled.ok()) return Result<DialogueGraphCompileResult>::failure(compiled.status());
    auto               definition = std::move(compiled).takeValue();
    EditorValue::Array nodes;
    nodes.reserve(definition.nodes.size());
    for (auto& node : definition.nodes) {
        EditorValue::Object properties;
        for (auto& [key, value] : node.properties) properties.emplace(key, std::move(value));
        EditorValue::Array routes;
        routes.reserve(node.routes.size());
        for (auto& route : node.routes)
            routes.emplace_back(EditorValue::Object{
                {"id", std::move(route.id)}, {"label", std::move(route.label)}, {"target", std::move(route.target)}});
        EditorValue::Object output{{"id", std::move(node.id)},
                                   {"kind", std::move(node.kind)},
                                   {"properties", std::move(properties)},
                                   {"routes", std::move(routes)}};
        if (!node.next.empty()) output.emplace("next", std::move(node.next));
        nodes.emplace_back(std::move(output));
    }
    EditorValue::Array parameters;
    parameters.reserve(definition.parameters.size());
    for (auto& parameter : definition.parameters) parameters.emplace_back(std::move(parameter));
    return eve::editing::applied<DialogueGraphCompileResult>(
        {graph.revision, EditorValue::Object{{"id", std::move(definition.id)},
                                             {"version", definition.version},
                                             {"entry", std::move(definition.entry)},
                                             {"parameters", std::move(parameters)},
                                             {"nodes", std::move(nodes)}}});
}

}  // namespace eve::dialogue_editing
