#include "common/BindingContracts.h"
#include "common/ScriptCompiler.h"
#include "devtools/McpArgs.hpp"
#include "devtools/McpJson.hpp"
#include "devtools/McpToolFamilies.hpp"

#include <algorithm>
#include <cctype>
#include <sstream>

namespace eve::dev {
namespace {
std::string_view bindingSchemas() {
    return "{\"name\":\"eve_api_search\",\"gameAuthoring\":true,\"description\":\"Search this build's EveScript "
           "Binding Contracts "
           "(module/class/method signatures). Look up APIs before writing .nut. Do not use this to invent Unity C# "
           "names.\","
           "\"inputSchema\":{\"type\":\"object\",\"properties\":{"
           "\"query\":{\"type\":\"string\",\"description\":\"case-insensitive method, class, key, or space-separated "
           "tokens\"},"
           "\"module\":{\"type\":\"string\",\"description\":\"optional exact module id\"},"
           "\"class\":{\"type\":\"string\",\"description\":\"optional exact script class\"},"
           "\"projection\":{\"type\":\"string\",\"enum\":[\"full-v1\",\"summary-v1\"],\"default\":\"full-v1\","
           "\"description\":\"Request summary-v1 for paged keys and signatures; fetch details with eve_api_get.\"},"
           "\"offset\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":2147483647,\"description\":\"summary-v1 page "
           "offset\"},"
           "\"limit\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":64}},"
           "\"required\":[]}},"
           "{\"name\":\"eve_api_get\",\"gameAuthoring\":true,\"description\":\"Fetch one EveScript Binding Contract by "
           "key (module/Class.method "
           "or slot.method) or unique method name. Misses return suggestions (did-you-mean). Prefer after "
           "eve_api_search.\","
           "\"inputSchema\":{\"type\":\"object\",\"properties\":{"
           "\"key\":{\"type\":\"string\"},\"class\":{\"type\":\"string\"},\"method\":{\"type\":\"string\"}}}}";
}

// Keep approximate keys separate from exact matches and only cite installed contracts.
void appendAlternatives(std::ostringstream& json, const std::string& query, const std::string& module,
                        const std::string& scriptClass, size_t limit) {
    if (query.find_first_not_of(" ./_\t\r\n") == std::string::npos) return;
    const auto& registry = script::generatedBindingContracts();
    const auto  count    = std::min<size_t>(3, limit);
    auto        hits     = registry.search(query, {}, {}, count);
    if (hits.empty()) {
        std::string words;
        for (unsigned char ch : query) {
            if (ch == '.' || ch == '/' || ch == '_')
                words += ' ';
            else {
                if (std::isupper(ch) && !words.empty()) words += ' ';
                words += static_cast<char>(std::tolower(ch));
            }
        }
        // Try both words together before falling back to the object name.
        if (words.starts_with("new ")) words.replace(0, 4, "create ");
        if (words == "save screenshot") words = "save frame";
        hits = registry.search(words, module, scriptClass, count);
        if (hits.empty()) hits = registry.search(words, {}, {}, count);
        const auto split = words.find_last_of(' ');
        if (hits.empty() && split != std::string::npos && split + 1 < words.size())
            hits = registry.search(words.substr(split + 1), {}, {}, count);
    }
    if (hits.empty()) return;
    json
        << R"(,"suggestionHint":"Related installed bindings may use a different module or operation. Check the signature with eve_api_get.","suggestions":[)";
    for (size_t i = 0; i < hits.size(); ++i) {
        if (i) json << ',';
        const auto& contract = hits[i].contract;
        json << R"({"key":")" << mcpJsonEscape(contract.key()) << R"(","signature":")"
             << mcpJsonEscape(contract.signature()) << R"("})";
    }
    json << ']';
}

std::string callBindingTool(std::string_view name, Poco::JSON::Object::Ptr args) {
    if (name == "eve_api_search") {
        const std::string query       = getArgString(args, "query");
        const std::string module      = getArgString(args, "module");
        const std::string scriptClass = getArgString(args, "class");
        int               limit       = 20;
        if (args && args->has("limit")) {
            const auto value = args->get("limit");
            if (value.isEmpty() || !value.isInteger() || value.type() == typeid(bool))
                return R"({"ok":false,"code":"invalid_type","field":"limit","error":"limit must be an integer"})";
            // Check bounds before narrowing either signed or unsigned JSON integers.
            const auto number = value.convert<double>();
            if (number < 1 || number > 64)
                return R"({"ok":false,"code":"out_of_range","field":"limit","error":"limit must be between 1 and 64"})";
            limit = value.convert<int>();
        }
        const auto projection = getArgString(args, "projection", "full-v1");
        if (args && args->has("projection") &&
            (!args->get("projection").isString() || (projection != "summary-v1" && projection != "full-v1")))
            return R"({"ok":false,"code":"invalid_projection","field":"projection","error":"choose full-v1 or summary-v1"})";
        size_t offset = 0;
        if (args && args->has("offset")) {
            if (projection != "summary-v1")
                return R"({"ok":false,"code":"invalid_projection","field":"offset","error":"offset requires summary-v1"})";
            const auto value = args->get("offset");
            if (value.isEmpty() || !value.isInteger() || value.type() == typeid(bool) || value.convert<double>() < 0 ||
                value.convert<double>() > 2147483647)
                return R"({"ok":false,"code":"invalid_offset","field":"offset","error":"offset must be an integer in 0..2147483647"})";
            offset = value.convert<unsigned>();
        }
        if (projection == "summary-v1") {
            const auto page = script::generatedBindingContracts().searchPage(query, module, scriptClass, offset, limit);
            const size_t       next = offset + page.matches.size();
            std::ostringstream json;
            json << R"({"ok":true,"schema":"eve.binding-api.summary","schemaVersion":1,"total":)" << page.total
                 << R"(,"truncated":)" << (next < page.total ? "true" : "false") << R"(,"next":)"
                 << (next < page.total ? std::to_string(next) : "null") << R"(,"matches":[)";
            for (size_t i = 0; i < page.matches.size(); ++i) {
                const auto& contract = page.matches[i].contract;
                if (i) json << ',';
                json << R"({"key":")" << mcpJsonEscape(contract.key()) << R"(","signature":")"
                     << mcpJsonEscape(contract.signature()) << R"(","documentationId":")"
                     << mcpJsonEscape(contract.documentationId) << R"("})";
            }
            json << ']';
            if (!page.total) appendAlternatives(json, query, module, scriptClass, limit);
            json << '}';
            return json.str();
        }
        const auto hits =
            eve::script::generatedBindingContracts().search(query, module, scriptClass, static_cast<size_t>(limit));
        std::ostringstream json;
        json << "{\"ok\":true,\"schema\":\"eve.binding-api\",\"schemaVersion\":1,\"query\":\"" << mcpJsonEscape(query)
             << "\",\"module\":\"" << mcpJsonEscape(module) << "\",\"class\":\"" << mcpJsonEscape(scriptClass)
             << "\",\"count\":" << hits.size() << ",\"matches\":[";
        for (size_t i = 0; i < hits.size(); ++i) {
            if (i != 0) json << ',';
            json << "{\"score\":" << hits[i].score << ",\"contract\":" << hits[i].contract.toJson() << '}';
        }
        json << ']';
        if (hits.empty()) appendAlternatives(json, query, module, scriptClass, limit);
        json << '}';
        return json.str();
    }

    if (name == "eve_api_get") {
        const std::string                   key         = getArgString(args, "key");
        const std::string                   scriptClass = getArgString(args, "class");
        const std::string                   method      = getArgString(args, "method");
        const auto&                         registry    = eve::script::generatedBindingContracts();
        const eve::script::BindingContract* contract    = nullptr;
        std::string                         lookupKey   = key;
        if (!key.empty()) {
            contract = registry.find(key);
            // Agents often write slot.method or module.Class.method; accept those spellings.
            if (!contract) {
                const auto slash = key.find('/');
                if (slash == std::string::npos) {
                    const auto firstDot = key.find('.');
                    if (firstDot != std::string::npos) {
                        lookupKey           = key;
                        lookupKey[firstDot] = '/';
                        contract            = registry.find(lookupKey);
                    }
                }
            }
        } else if (!scriptClass.empty() && !method.empty()) {
            contract = registry.findMethod(scriptClass, method);
        } else if (!method.empty()) {
            contract = registry.findMethod(method);
        } else {
            return "{\"ok\":false,\"error\":\"missing key or method\"}";
        }
        if (!contract) {
            std::ostringstream json;
            if (key.empty()) {
                const auto candidates = registry.methodKeys(scriptClass, method);
                if (candidates.size() > 1) {
                    json << R"({"ok":false,"code":"ambiguous","error":"use an exact binding key","candidates":[)";
                    const auto count = std::min<size_t>(5, candidates.size());
                    for (size_t i = 0; i < count; ++i) {
                        if (i) json << ',';
                        json << '"' << mcpJsonEscape(candidates[i]) << '"';
                    }
                    json << "],\"total\":" << candidates.size()
                         << ",\"truncated\":" << (count < candidates.size() ? "true" : "false") << '}';
                    return json.str();
                }
            }
            std::string needle = !key.empty() ? key : (!scriptClass.empty() ? scriptClass + "." + method : method);
            for (char& ch : needle) {
                if (ch == '/' || ch == '.') ch = ' ';
            }
            const auto hits = registry.search(needle, {}, {}, 5);
            json << R"({"ok":false,"code":"not_found","error":"binding not found")";
            if (!hits.empty()) {
                json << ",\"suggestions\":[";
                for (size_t i = 0; i < hits.size(); ++i) {
                    if (i != 0) json << ',';
                    json << "{\"score\":" << hits[i].score << ",\"key\":\"" << mcpJsonEscape(hits[i].contract.key())
                         << "\"}";
                }
                json << "]";
            }
            json << "}";
            return json.str();
        }
        return std::string("{\"ok\":true,\"schema\":\"eve.binding-api\",\"schemaVersion\":1,\"contract\":") +
               contract->toJson() + "}";
    }

    return "error: unknown binding tool";
}
}  // namespace

EVE_MCP_TOOL_FAMILY(Binding, bindingSchemas, callBindingTool, TextValue)
}  // namespace eve::dev
