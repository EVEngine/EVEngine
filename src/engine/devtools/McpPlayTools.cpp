#include "devtools/McpJson.hpp"
#include "devtools/McpToolFamilies.hpp"
#include "devtools/PlayHost.h"

#include <Poco/JSON/Array.h>

namespace eve::dev {
namespace {
std::string_view playSchema() {
    static const std::string schema =
        R"({"name":"eve_play","gameAuthoring":true,"description":"Control the host clock, observe declared game.agent.json roots, perform mapped actions, capture engine screenshots and manage checkpoints or traces.","inputSchema":{"type":"object","properties":{"request":)" +
        playRequestSchemaJson() + R"(},"required":["request"]}})";
    return schema;
}

std::string callPlay(std::string_view, Poco::JSON::Object::Ptr args) {
    if (!args || !args->has("request"))
        return textContentResult(
            R"({"ok":false,"code":"missing_field","path":"request","error":"provide the Play request object"})", true);
    auto result = executePlayJson(mcpStringify(args->get("request")));
    if (result) return textContentResult(std::move(result).takeValue());
    Poco::JSON::Object::Ptr error = new Poco::JSON::Object;
    error->set("ok", false);
    error->set("code", std::string(statusCodeName(result.code())));
    error->set("error", result.status().describe());
    if (const auto* diagnostic = result.status().primaryDiagnostic()) {
        error->set("path", diagnostic->path());
        error->set("diagnosticCode", std::string(diagnosticCodeName(diagnostic->code())));
    }
    Poco::JSON::Array::Ptr diagnostics = new Poco::JSON::Array;
    for (const auto& diagnostic : result.status().diagnostics()) {
        Poco::JSON::Object::Ptr item = new Poco::JSON::Object;
        item->set("code", std::string(diagnosticCodeName(diagnostic.code())));
        item->set("message", diagnostic.message());
        item->set("path", diagnostic.path());
        if (!diagnostic.details().empty()) {
            Poco::JSON::Object::Ptr details = new Poco::JSON::Object;
            for (const auto& [key, value] : diagnostic.details()) details->set(key, value);
            item->set("details", details);
        }
        diagnostics->add(item);
    }
    error->set("diagnostics", diagnostics);
    return textContentResult(mcpStringify(Poco::Dynamic::Var(error)), true);
}
}  // namespace

EVE_MCP_TOOL_FAMILY(Play, playSchema, callPlay, ContentEnvelope)
}  // namespace eve::dev
