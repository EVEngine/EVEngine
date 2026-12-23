#include "common/ScriptCompiler.h"

#include "common/BindingContracts.h"
#include "common/ScriptError.h"
#include "common/ScriptModule.h"

#include <simplesquirrel/vm.hpp>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <iterator>
#include <mutex>
#include <regex>
#include <sstream>
#include <unordered_set>

namespace eve::script {
namespace {

std::mutex                                       compilerRegistryMutex;
std::unordered_map<HSQUIRRELVM, ScriptCompiler*> compilerRegistry;

std::string& namedArgumentChoicesBuffer() {
    // Keep thread storage outside the lambda of a dllexport constructor.
    static thread_local std::string buffer;
    return buffer;
}

std::string hashSource(std::string_view source) {
    uint64_t hash = 1469598103934665603ull;
    for (const unsigned char c : source) {
        hash ^= c;
        hash *= 1099511628211ull;
    }
    std::ostringstream out;
    out << std::hex << hash;
    return out.str();
}

ScriptSourcePosition positionAt(std::string_view source, size_t offset) {
    ScriptSourcePosition position;
    for (size_t i = 0; i < offset && i < source.size(); ++i) {
        if (source[i] == '\n') {
            ++position.line;
            position.column = 1;
        } else {
            ++position.column;
        }
    }
    return position;
}

template <typename Callback>
void forMatches(std::string_view source, const std::regex& pattern, Callback callback) {
    const std::string owned(source);
    for (std::sregex_iterator it(owned.begin(), owned.end(), pattern), end; it != end; ++it)
        callback(*it, static_cast<size_t>(it->position()));
}

void appendUnique(std::vector<std::string>& values, std::string value) {
    if (std::find(values.begin(), values.end(), value) == values.end()) values.push_back(std::move(value));
}

std::string maskComments(std::string_view source, bool maskStrings = false) {
    std::string result(source);
    char        quote        = 0;
    bool        lineComment  = false;
    bool        blockComment = false;
    for (size_t i = 0; i < result.size(); ++i) {
        const char c    = result[i];
        const char next = i + 1 < result.size() ? result[i + 1] : 0;
        if (lineComment) {
            if (c == '\n')
                lineComment = false;
            else
                result[i] = ' ';
        } else if (blockComment) {
            if (c == '*' && next == '/') {
                result[i] = result[i + 1] = ' ';
                ++i;
                blockComment = false;
            } else if (c != '\n') {
                result[i] = ' ';
            }
        } else if (quote != 0) {
            if (maskStrings && c != '\n') result[i] = ' ';
            if (c == '\\' && next != 0) {
                if (maskStrings && next != '\n') result[i + 1] = ' ';
                ++i;
            } else if (c == quote)
                quote = 0;
        } else if (c == '"' || c == '\'') {
            quote = c;
            if (maskStrings) result[i] = ' ';
        } else if (c == '/' && next == '/') {
            result[i] = result[i + 1] = ' ';
            ++i;
            lineComment = true;
        } else if (c == '/' && next == '*') {
            result[i] = result[i + 1] = ' ';
            ++i;
            blockComment = true;
        }
    }
    return result;
}

std::string trim(std::string_view value) {
    const size_t begin = value.find_first_not_of(" \t\r\n");
    if (begin == std::string_view::npos) return {};
    const size_t end = value.find_last_not_of(" \t\r\n");
    return std::string(value.substr(begin, end - begin + 1));
}

std::string attributeValue(std::string_view value) {
    std::string result = trim(value);
    if (result.size() >= 2 &&
        ((result.front() == '"' && result.back() == '"') || (result.front() == '\'' && result.back() == '\'')))
        return result.substr(1, result.size() - 2);
    return result;
}

std::vector<std::string> splitArguments(std::string_view arguments) {
    std::vector<std::string> result;
    size_t                   begin = 0;
    char                     quote = 0;
    for (size_t i = 0; i <= arguments.size(); ++i) {
        const char c = i == arguments.size() ? ',' : arguments[i];
        if ((c == '"' || c == '\'') && (i == 0 || arguments[i - 1] != '\\'))
            quote = quote == 0 ? c : (quote == c ? 0 : quote);
        if (c == ',' && quote == 0) {
            result.push_back(trim(arguments.substr(begin, i - begin)));
            begin = i + 1;
        }
    }
    if (result.size() == 1 && result.front().empty()) result.clear();
    return result;
}

std::vector<std::string> typeChoices(std::string_view type) {
    std::vector<std::string> result;
    static const std::regex  choicePattern(R"([\"']([^\"']+)[\"'])");
    forMatches(type, choicePattern, [&](const std::smatch& match, size_t) { appendUnique(result, match[1].str()); });
    return result;
}

std::string diagnosticCode(std::string_view message) {
    if (message.find("not assignable") != std::string_view::npos) return "EVE2002";
    if (message.find("outside the allowed choices") != std::string_view::npos) return "EVE2101";
    if (message.find("named argument") != std::string_view::npos) return "EVE2201";
    if (message.find("Binding Contract") != std::string_view::npos) return "EVE2202";
    if (message.find("incompatible unit") != std::string_view::npos) return "EVE2301";
    if (message.find("non-exhaustive match") != std::string_view::npos) return "EVE2401";
    if (message.find("persist is only allowed") != std::string_view::npos) return "EVE2501";
    if (message.find("await is only allowed") != std::string_view::npos) return "EVE2601";
    if (message.find("cannot resolve") != std::string_view::npos) return "EVE1101";
    if (message.find("escapes") != std::string_view::npos) return "EVE1102";
    if (message.find("cyclic import") != std::string_view::npos) return "EVE1103";
    if (message.find("export") != std::string_view::npos) return "EVE1104";
    if (message.find("identity") != std::string_view::npos) return "EVE1105";
    return "EVE0001";
}

std::string_view diagnosticLine(std::string_view source, uint32_t line) {
    for (uint32_t n = 1; n < line; ++n) {
        const auto newline = source.find('\n');
        if (newline == std::string_view::npos) return {};
        source.remove_prefix(newline + 1);
    }
    return source.substr(0, source.find('\n'));
}

void describeRepair(ScriptDiagnostic& diagnostic, std::string_view source) {
    const auto   line   = diagnosticLine(source, diagnostic.position.line);
    size_t       column = diagnostic.position.column - 1;
    // The lexer can report the digit immediately after the unexpected decimal point.
    if (column > 0 && column < line.size() && line[column - 1] == '.') --column;
    if (diagnostic.message == "expression expected" && column < line.size() && line[column] == '.' &&
        column + 1 < line.size() && std::isdigit(static_cast<unsigned char>(line[column + 1]))) {
        diagnostic.code = "EVE2003";
        diagnostic.fix  = "Add a leading zero to the decimal literal, for example 0.5.";
    }
    if (diagnostic.message == "can't 'create' a local slot" && line.find("<-") != std::string_view::npos)
        diagnostic.fix = "If this is a comparison with a negative number, separate the tokens: x < -4.";

    if (diagnostic.code == "EVE2002")
        diagnostic.fix =
            "Use a value of the declared type; for example, initialize a float with 0.0. "
            "For a native call, check the parameter type and nullability with eve_api_get.";
    if (diagnostic.code == "EVE2002" && !line.empty()) {
        // Only describe an unambiguous, whole literal initializer after the compiler rejected it.
        static const std::regex declaration(
            R"rx(^\s*local\s+\w+\s*:\s*(int|float|bool|string)\s*=\s*(null|true|false|[0-9]+(?:\.[0-9]+)?|"[^"\\]*")\s*;?\s*$)rx");
        std::match_results<std::string_view::const_iterator> match;
        if (std::regex_match(line.begin(), line.end(), match, declaration)) {
            const auto  expected = match[1].str(), value = match[2].str();
            std::string actual = "int";
            if (value == "null")
                actual = "null";
            else if (value == "true" || value == "false")
                actual = "bool";
            else if (value.front() == '"')
                actual = "string";
            else if (value.find('.') != std::string::npos)
                actual = "float";
            const std::string example = expected == "float"  ? "0.0"
                                        : expected == "int"  ? "0"
                                        : expected == "bool" ? "false"
                                                             : "\"\"";
            diagnostic.fix = "Expected " + expected + ", got " + actual + ". Example: local value: " + expected +
                             " = " + example + ";";
        }
    }
    if (diagnostic.code == "EVE2101")
        diagnostic.fix = "Use one of the allowed string choices in the parameter's Binding Contract.";
    if (diagnostic.code == "EVE2301")
        diagnostic.fix = "Check the parameter unit in its Binding Contract before converting the value.";
    if (diagnostic.code == "EVE2201") diagnostic.fix = "check the parameter names and required arguments";
    if (diagnostic.code == "EVE2401") diagnostic.fix = "add the missing cases or an else arm";
    if (diagnostic.code == "EVE2601") diagnostic.fix = "mark the containing function async";
}

ScriptDiagnostic makeDiagnostic(std::string_view error, std::string_view uri, std::string_view text = {}) {
    std::string source;
    std::string message(error);
    int         line   = 1;
    int         column = 1;
    parseCompileError(std::string(error), &source, &line, &column, &message);
    ScriptErrorContext context;
    context.message = std::move(message);
    context.source  = source.empty() ? std::string(uri) : std::move(source);
    context.line    = line;
    context.column  = column;
    return describeCompileError(context, text);
}

}  // namespace

ScriptDiagnostic describeCompileError(const ScriptErrorContext& context, std::string_view sourceText) {
    ScriptDiagnostic diagnostic;
    diagnostic.code            = diagnosticCode(context.message);
    diagnostic.message         = context.message.empty() ? "script compilation failed" : context.message;
    diagnostic.canonicalUri    = context.source;
    diagnostic.position.line   = static_cast<uint32_t>(std::max(context.line, 1));
    diagnostic.position.column = static_cast<uint32_t>(std::max(context.column, 1));
    describeRepair(diagnostic, sourceText);
    return diagnostic;
}

ScriptSourcePosition ScriptSourceMap::originalPosition(ScriptSourcePosition generated) const noexcept {
    ScriptSourcePosition result = generated;
    for (const ScriptSourceMapEntry& entry : entries) {
        if (entry.generated.line > generated.line ||
            (entry.generated.line == generated.line && entry.generated.column > generated.column))
            break;
        result.line   = entry.original.line + (generated.line - entry.generated.line);
        result.column = generated.line == entry.generated.line
                            ? entry.original.column + (generated.column - entry.generated.column)
                            : generated.column;
    }
    return result;
}

ScriptSourcePosition ScriptSourceMap::generatedPosition(ScriptSourcePosition original) const noexcept {
    ScriptSourcePosition result = original;
    for (const ScriptSourceMapEntry& entry : entries) {
        if (entry.original.line > original.line ||
            (entry.original.line == original.line && entry.original.column > original.column))
            break;
        result.line   = entry.generated.line + (original.line - entry.original.line);
        result.column = original.line == entry.original.line
                            ? entry.generated.column + (original.column - entry.original.column)
                            : original.column;
    }
    return result;
}

namespace {

bool sourceIdentityMatches(std::string_view registered, std::string_view requested) {
    std::string left(registered);
    std::string right(requested);
    std::replace(left.begin(), left.end(), '\\', '/');
    std::replace(right.begin(), right.end(), '\\', '/');
    if (left == right) return true;
    const size_t scheme = left.find(":/");
    if (scheme != std::string::npos) left.erase(0, scheme + 2);
    while (!left.empty() && left.front() == '/') left.erase(left.begin());
    return right.size() >= left.size() && right.compare(right.size() - left.size(), left.size(), left) == 0 &&
           (right.size() == left.size() || right[right.size() - left.size() - 1] == '/');
}

template <typename Mapper>
ScriptSourcePosition mapRegisteredPosition(std::string_view source, ScriptSourcePosition position, Mapper mapper) {
    std::lock_guard lock(compilerRegistryMutex);
    for (const auto& [_, compiler] : compilerRegistry) {
        for (const ScriptMetadata& metadata : compiler->metadataSnapshot()) {
            if (sourceIdentityMatches(metadata.canonicalUri, source)) return mapper(metadata.sourceMap, position);
        }
    }
    return position;
}

}  // namespace

std::string BindingContract::key() const {
    std::string result = module;
    result += '/';
    if (!scriptClass.empty()) {
        result += scriptClass;
        result += '.';
    }
    result += method;
    return result;
}

namespace {

std::string jsonEscape(std::string_view text) {
    std::string out;
    out.reserve(text.size() + 8);
    for (unsigned char c : text) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", c);
                    out += buf;
                } else {
                    out.push_back(static_cast<char>(c));
                }
                break;
        }
    }
    return out;
}

const char* scriptUnitName(ScriptUnit unit) {
    switch (unit) {
        case ScriptUnit::Seconds: return "Seconds";
        case ScriptUnit::Milliseconds: return "Milliseconds";
        case ScriptUnit::Radians: return "Radians";
        case ScriptUnit::Degrees: return "Degrees";
        case ScriptUnit::Pixels: return "Pixels";
        case ScriptUnit::Meters: return "Meters";
        case ScriptUnit::None: break;
    }
    return "None";
}

std::string asciiLower(std::string_view text) {
    std::string out(text);
    for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

std::vector<std::string> splitTokens(const std::string& query) {
    std::vector<std::string> tokens;
    std::string              current;
    for (char c : query) {
        // Treat path separators like spaces so `dialogue.clear` / `dialogue/reset`
        // tokenize into module + method for ranked search and eve_api_get suggestions.
        if (std::isspace(static_cast<unsigned char>(c)) || c == '/' || c == '.') {
            if (!current.empty()) {
                tokens.push_back(current);
                current.clear();
            }
        } else {
            current.push_back(c);
        }
    }
    if (!current.empty()) tokens.push_back(current);
    return tokens;
}

int scoreContract(const BindingContract& contract, const std::string& queryLower,
                  const std::vector<std::string>& tokens) {
    const std::string key    = asciiLower(contract.key());
    const std::string method = asciiLower(contract.method);
    const std::string cls    = asciiLower(contract.scriptClass);
    const std::string module = asciiLower(contract.module);
    const std::string docs   = asciiLower(contract.documentationId);
    const std::string hay    = key + " " + module + " " + cls + " " + method + " " + docs;
    if (queryLower.empty()) return 1;
    for (const std::string& token : tokens) {
        if (hay.find(token) == std::string::npos) return 0;
    }
    if (key == queryLower) return 200;
    if (cls + "." + method == queryLower) return 180;
    if (method == queryLower) return 150;
    if (method.rfind(queryLower, 0) == 0) return 120;
    if (method.find(queryLower) != std::string::npos) return 90;
    if (cls.find(queryLower) != std::string::npos) return 75;
    if (key.find(queryLower) != std::string::npos) return 70;
    if (docs.find(queryLower) != std::string::npos) return 50;
    return 40;
}

}  // namespace

std::string BindingContract::signature() const {
    std::string out = method + "(";
    for (size_t i = 0; i < parameters.size(); ++i) {
        if (i) out += ", ";
        out += parameters[i].name + ": " + parameters[i].type;
    }
    return out + ") -> " + returnType;
}

std::string BindingContract::toJson() const {
    std::ostringstream json;
    json << "{\"key\":\"" << jsonEscape(key()) << "\",\"module\":\"" << jsonEscape(module) << "\",\"scriptClass\":\""
         << jsonEscape(scriptClass) << "\",\"method\":\"" << jsonEscape(method) << "\",\"parameters\":[";
    for (size_t i = 0; i < parameters.size(); ++i) {
        const BindingParameterContract& parameter = parameters[i];
        if (i != 0) json << ',';
        json << "{\"name\":\"" << jsonEscape(parameter.name) << "\",\"type\":\"" << jsonEscape(parameter.type)
             << "\",\"nullable\":" << (parameter.nullable ? "true" : "false");
        if (parameter.scriptDefault) {
            json << ",\"default\":\"" << jsonEscape(*parameter.scriptDefault) << '"';
        }
        if (parameter.unit != ScriptUnit::None) {
            json << ",\"unit\":\"" << scriptUnitName(parameter.unit) << '"';
        }
        if (!parameter.choices.empty()) {
            json << ",\"choices\":[";
            for (size_t c = 0; c < parameter.choices.size(); ++c) {
                if (c != 0) json << ',';
                json << '"' << jsonEscape(parameter.choices[c]) << '"';
            }
            json << ']';
        }
        json << '}';
    }
    json << "],\"returnType\":\"" << jsonEscape(returnType)
         << "\",\"returnNullable\":" << (returnNullable ? "true" : "false") << ",\"ownership\":\""
         << jsonEscape(ownership) << "\",\"threadAffinity\":\"" << jsonEscape(threadAffinity) << "\",\"platforms\":[";
    for (size_t i = 0; i < platforms.size(); ++i) {
        if (i != 0) json << ',';
        json << '"' << jsonEscape(platforms[i]) << '"';
    }
    json << "],\"documentationId\":\"" << jsonEscape(documentationId) << "\",\"source\":\"" << jsonEscape(source)
         << "\",\"cppSymbol\":\"" << jsonEscape(cppSymbol) << "\",\"architecture\":";
    if (architecture) {
        const auto& mapping = *architecture;
        json << "{\"status\":\"mapped\",\"schemaVersion\":1,\"cppSymbol\":\"" << jsonEscape(cppSymbol)
             << "\",\"implementationSource\":\"" << jsonEscape(mapping.implementationSource) << "\",\"stateOwner\":\""
             << jsonEscape(mapping.stateOwner) << "\",\"ownerSource\":\"" << jsonEscape(mapping.ownerSource)
             << "\",\"inputHash\":\"" << jsonEscape(mapping.inputHash)
             << "\",\"evidence\":\"static-binding+reviewed-owner+test-reference\",\"limitations\":\""
             << jsonEscape(mapping.limitations) << '"';
        const auto writeArray = [&json](const char* name, const std::vector<std::string>& values) {
            json << ",\"" << name << "\":[";
            for (size_t index = 0; index < values.size(); ++index) {
                if (index != 0) json << ',';
                json << '"' << jsonEscape(values[index]) << '"';
            }
            json << ']';
        };
        writeArray("writes", mapping.writes);
        writeArray("tests", mapping.tests);
        writeArray("reads", mapping.reads);
        json << '}';
    } else {
        json << "{\"status\":\"unknown\",\"reason\":\"No reviewed owner mapping for this binding\"}";
    }
    json << ",\"semantics\":";
    if (semantics) {
        json << "{\"schemaVersion\":1,\"factory\":\"" << jsonEscape(semantics->factory) << "\",\"role\":\""
             << jsonEscape(semantics->role) << "\",\"resultClass\":\"" << jsonEscape(semantics->resultClass)
             << "\",\"identityArgument\":" << semantics->identityArgument
             << ",\"relatedArgument\":" << semantics->relatedArgument
             << ",\"schema\":" << (semantics->schemaJson.empty() ? "null" : semantics->schemaJson) << '}';
    } else
        json << "null";
    json << '}';
    return json.str();
}

void BindingContractRegistry::registerContract(BindingContract contract) {
    ensureUnique();
    storage_->contracts[contract.key()] = std::move(contract);
}

bool BindingContractRegistry::unregisterContract(std::string_view key) {
    ensureUnique();
    return storage_->contracts.erase(std::string(key)) != 0;
}

const BindingContract* BindingContractRegistry::find(std::string_view key) const noexcept {
    const auto found = storage_->contracts.find(std::string(key));
    return found == storage_->contracts.end() ? nullptr : &found->second;
}

const BindingContract* BindingContractRegistry::findMethod(std::string_view method) const noexcept {
    const BindingContract* result = nullptr;
    for (const auto& [_, contract] : storage_->contracts) {
        if (contract.method != method) continue;
        if (result != nullptr) return nullptr;
        result = &contract;
    }
    return result;
}

const BindingContract* BindingContractRegistry::findMethod(std::string_view scriptClass,
                                                           std::string_view method) const noexcept {
    const BindingContract* result = nullptr;
    for (const auto& [_, contract] : storage_->contracts) {
        if (contract.scriptClass != scriptClass || contract.method != method) continue;
        if (result != nullptr) return nullptr;
        result = &contract;
    }
    return result;
}

std::vector<std::string> BindingContractRegistry::methodKeys(std::string_view scriptClass,
                                                             std::string_view method) const {
    std::vector<std::string> keys;
    for (const auto& [key, contract] : storage_->contracts) {
        if (contract.method == method && (scriptClass.empty() || contract.scriptClass == scriptClass))
            keys.push_back(key);
    }
    std::sort(keys.begin(), keys.end());
    return keys;
}

bool BindingContractRegistry::hasScriptClass(std::string_view scriptClass) const noexcept {
    for (const auto& [_, contract] : storage_->contracts) {
        if (contract.scriptClass == scriptClass) return true;
    }
    return false;
}

std::vector<BindingContract> BindingContractRegistry::snapshot() const {
    std::vector<BindingContract> result;
    result.reserve(storage_->contracts.size());
    for (const auto& [_, contract] : storage_->contracts) result.push_back(contract);
    std::sort(result.begin(), result.end(),
              [](const BindingContract& a, const BindingContract& b) { return a.key() < b.key(); });
    return result;
}

std::vector<BindingSearchHit> BindingContractRegistry::search(std::string_view query, std::string_view moduleFilter,
                                                              std::string_view classFilter, size_t limit) const {
    return searchPage(query, moduleFilter, classFilter, 0, limit).matches;
}

BindingSearchPage BindingContractRegistry::searchPage(std::string_view query, std::string_view moduleFilter,
                                                      std::string_view classFilter, size_t offset, size_t limit) const {
    if (limit == 0) limit = 20;
    limit                 = std::min<size_t>(limit, 64);
    const auto queryLower = asciiLower(query), moduleLower = asciiLower(moduleFilter),
               classLower = asciiLower(classFilter);
    const auto tokens     = splitTokens(queryLower);
    struct Ranked {
        int                    score;
        std::string_view       key;
        const BindingContract* contract;
    };
    std::vector<Ranked> ranked;
    for (const auto& [key, contract] : storage_->contracts) {
        if (!moduleLower.empty() && asciiLower(contract.module) != moduleLower) continue;
        if (!classLower.empty() && asciiLower(contract.scriptClass) != classLower) continue;
        const int score = scoreContract(contract, queryLower, tokens);
        if (score > 0) ranked.push_back({score, key, &contract});
    }
    BindingSearchPage page;
    page.total = ranked.size();
    if (offset >= page.total) return page;
    const size_t end = offset + std::min(limit, page.total - offset);
    std::partial_sort(ranked.begin(), ranked.begin() + end, ranked.end(), [](const Ranked& a, const Ranked& b) {
        return a.score != b.score ? a.score > b.score : a.key < b.key;
    });
    page.matches.reserve(end - offset);
    for (size_t i = offset; i < end; ++i) page.matches.push_back({*ranked[i].contract, ranked[i].score});
    return page;
}

void BindingContractRegistry::ensureUnique() {
    if (storage_.use_count() != 1) storage_ = std::make_shared<Storage>(*storage_);
}

const BindingContractRegistry& generatedBindingContracts() {
    static const BindingContractRegistry contracts = [] {
        BindingContractRegistry result;
        registerEngineBindingContracts(result);
        return result;
    }();
    return contracts;
}

ScriptCompiler::ScriptCompiler(ssq::VM& vm, ScriptModuleResolver& modules) : vm_(&vm), modules_(&modules) {
    bindings_           = generatedBindingContracts();
    const SQInteger top = sq_gettop(vm_->getHandle());
    sq_pushroottable(vm_->getHandle());
    sq_pushnull(vm_->getHandle());
    while (SQ_SUCCEEDED(sq_next(vm_->getHandle(), -2))) {
        if (sq_gettype(vm_->getHandle(), -2) == OT_STRING) {
            const SQChar* name = nullptr;
            if (SQ_SUCCEEDED(sq_getstring(vm_->getHandle(), -2, &name)) && name != nullptr) nativeGlobals_.insert(name);
        }
        sq_pop(vm_->getHandle(), 2);
    }
    sq_settop(vm_->getHandle(), top);
    {
        std::lock_guard lock(compilerRegistryMutex);
        compilerRegistry[vm_->getHandle()] = this;
    }
    sq_setnamedargresolver(
        vm_->getHandle(),
        [](HSQUIRRELVM, const SQChar* callee, SQInteger index, const SQChar** type, SQBool* nullable,
           const SQChar** unit, const SQChar** choices, SQUserPointer user) -> const SQChar* {
            const auto& self = *static_cast<ScriptCompiler*>(user);
            if (self.nativeGlobals_.find(callee) != self.nativeGlobals_.end()) return nullptr;
            const BindingContract* contract = self.bindings_.findMethod(callee);
            if (contract == nullptr || index < 0 || static_cast<size_t>(index) >= contract->parameters.size())
                return nullptr;
            const BindingParameterContract& parameter = contract->parameters[static_cast<size_t>(index)];
            if (type != nullptr) *type = parameter.type.c_str();
            if (nullable != nullptr) *nullable = parameter.nullable ? SQTrue : SQFalse;
            static const char* units[] = {nullptr, "seconds", "milliseconds", "radians", "degrees", "pixels", "meters"};
            if (unit != nullptr) *unit = units[static_cast<size_t>(parameter.unit)];
            if (choices != nullptr) {
                auto& choiceBuffer = namedArgumentChoicesBuffer();
                choiceBuffer.clear();
                for (size_t i = 0; i < parameter.choices.size(); ++i) {
                    if (i != 0) choiceBuffer += ',';
                    choiceBuffer += parameter.choices[i];
                }
                *choices = choiceBuffer.empty() ? nullptr : choiceBuffer.c_str();
            }
            return parameter.name.c_str();
        },
        this);
    sq_setannotationresolver(
        vm_->getHandle(),
        [](HSQUIRRELVM, const SQChar* annotation, SQUserPointer user) -> SQBool {
            const auto& names = static_cast<ScriptCompiler*>(user)->annotations_;
            return names.find(annotation) == names.end() ? SQFalse : SQTrue;
        },
        this);
}

ScriptCompiler::~ScriptCompiler() {
    {
        std::lock_guard lock(compilerRegistryMutex);
        compilerRegistry.erase(vm_->getHandle());
    }
    sq_setannotationresolver(vm_->getHandle(), nullptr, nullptr);
    sq_setnamedargresolver(vm_->getHandle(), nullptr, nullptr);
}

ssq::Script ScriptCompiler::compileSource(std::string_view source, std::string_view sourceName) {
    const std::string uri(sourceName);
    modules_->beginCompilation(uri);
    ScriptMetadata next = analyze(source, uri);
    try {
        ssq::Script compiled = vm_->compileSource(std::string(source).c_str(), uri.c_str());
        modules_->prepareDependencies(uri);
        next.dependencies = modules_->dependencies(uri);
        metadata_[uri]    = std::move(next);
        refreshDependencyMetadata();
        return compiled;
    } catch (const std::exception& error) {
        const auto failure = modules_->takeCompilationFailure();
        next.diagnostics.push_back(
            makeDiagnostic(failure ? *failure : error.what(), uri, failure ? std::string_view{} : source));
        if (failure) {
            metadata_[uri] = std::move(next);
            throw std::runtime_error(*failure);
        }
        metadata_[uri] = std::move(next);
        throw;
    }
}

ssq::Script ScriptCompiler::compileFile(std::string_view path) {
    const std::string uri(path);
    ScriptMetadata    next;
    std::ifstream     input(uri, std::ios::binary);
    std::string       source;
    if (input) {
        source.assign(std::istreambuf_iterator<char>(input), {});
        next = analyze(source, uri);
    } else {
        next.canonicalUri           = uri;
        next.sourceMap.canonicalUri = uri;
    }
    modules_->beginCompilation(uri);
    try {
        ssq::Script compiled = vm_->compileFile(uri.c_str());
        modules_->prepareDependencies(uri);
        next.dependencies = modules_->dependencies(uri);
        metadata_[uri]    = std::move(next);
        refreshDependencyMetadata();
        return compiled;
    } catch (const std::exception& error) {
        const auto failure = modules_->takeCompilationFailure();
        next.diagnostics.push_back(
            makeDiagnostic(failure ? *failure : error.what(), uri, failure ? std::string_view{} : source));
        if (failure) {
            metadata_[uri] = std::move(next);
            throw std::runtime_error(*failure);
        }
        metadata_[uri] = std::move(next);
        throw;
    }
}

eve::OptionalRef<const ScriptMetadata> ScriptCompiler::metadata(std::string_view canonicalUri) const noexcept {
    const auto found = metadata_.find(std::string(canonicalUri));
    return found == metadata_.end() ? eve::OptionalRef<const ScriptMetadata>{}
                                    : eve::OptionalRef<const ScriptMetadata>{std::cref(found->second)};
}

std::vector<ScriptMetadata> ScriptCompiler::metadataSnapshot() const {
    std::vector<ScriptMetadata> result;
    result.reserve(metadata_.size());
    for (const auto& [_, metadata] : metadata_) result.push_back(metadata);
    std::sort(result.begin(), result.end(),
              [](const ScriptMetadata& a, const ScriptMetadata& b) { return a.canonicalUri < b.canonicalUri; });
    return result;
}

void ScriptCompiler::refreshDependencyMetadata() {
    for (auto& [_, metadata] : metadata_) metadata.reverseDependencies.clear();
    for (const auto& [importer, metadata] : metadata_) {
        for (const std::string& dependency : metadata.dependencies) {
            const auto found = metadata_.find(dependency);
            if (found != metadata_.end()) appendUnique(found->second.reverseDependencies, importer);
        }
    }
    for (auto& [_, metadata] : metadata_)
        std::sort(metadata.reverseDependencies.begin(), metadata.reverseDependencies.end());
}

BindingContractRegistry&       ScriptCompiler::bindings() noexcept { return bindings_; }
const BindingContractRegistry& ScriptCompiler::bindings() const noexcept { return bindings_; }

void ScriptCompiler::registerAnnotation(std::string name) {
    if (!name.empty()) annotations_.insert(std::move(name));
}

bool ScriptCompiler::unregisterAnnotation(std::string_view name) { return annotations_.erase(std::string(name)) != 0; }

std::vector<ScriptCompletion> ScriptCompiler::completions(std::string_view canonicalUri,
                                                          std::string_view prefix) const {
    std::vector<ScriptCompletion> result;
    const auto                    matches = [prefix](std::string_view value) { return value.rfind(prefix, 0) == 0; };
    if (const auto unit = metadata(canonicalUri)) {
        for (const ScriptSymbolMetadata& symbol : unit->get().symbols) {
            if (matches(symbol.name)) result.push_back({symbol.name, symbol.kind, symbol.erasedType, symbol.name});
        }
        for (const std::string& name : unit->get().exports) {
            const bool described = std::any_of(result.begin(), result.end(),
                                               [&](const ScriptCompletion& item) { return item.label == name; });
            if (matches(name) && !described) result.push_back({name, "export", "module export", name});
        }
    }
    for (const BindingContract& contract : bindings_.snapshot()) {
        if (!matches(contract.method)) continue;
        std::string insertion = contract.method + "(";
        for (size_t i = 0; i < contract.parameters.size(); ++i) {
            if (i != 0) {
                insertion += ", ";
            }
            insertion += contract.parameters[i].name + ": ";
        }
        insertion += ')';
        result.push_back({contract.method, "function", contract.signature(), std::move(insertion)});
    }
    std::sort(result.begin(), result.end(), [](const ScriptCompletion& a, const ScriptCompletion& b) {
        if (a.label != b.label) return a.label < b.label;
        return a.kind < b.kind;
    });
    result.erase(std::unique(result.begin(), result.end(),
                             [](const ScriptCompletion& a, const ScriptCompletion& b) {
                                 return a.label == b.label && a.kind == b.kind;
                             }),
                 result.end());
    return result;
}

std::optional<ScriptHover> ScriptCompiler::hover(std::string_view canonicalUri, std::string_view symbol) const {
    if (const auto unit = metadata(canonicalUri)) {
        for (const ScriptSymbolMetadata& candidate : unit->get().symbols) {
            if (candidate.name == symbol)
                return ScriptHover{candidate.name,
                                   "`" + candidate.kind + " " + candidate.name + ": " + candidate.erasedType + "`",
                                   candidate.position};
        }
    }
    if (const BindingContract* contract = bindings_.findMethod(symbol)) {
        std::string markdown = "`" + contract->method + "(";
        for (size_t i = 0; i < contract->parameters.size(); ++i) {
            if (i != 0) markdown += ", ";
            markdown += contract->parameters[i].name + ": " + contract->parameters[i].type;
        }
        markdown += ") -> " + contract->returnType + "`";
        if (!contract->documentationId.empty()) markdown += "\n\n" + contract->documentationId;
        return ScriptHover{contract->method, std::move(markdown), {1, 1}};
    }
    return std::nullopt;
}

std::vector<ScriptDiagnostic> ScriptCompiler::diagnostics(std::string_view canonicalUri) const {
    const auto unit = metadata(canonicalUri);
    return unit ? unit->get().diagnostics : std::vector<ScriptDiagnostic>{};
}

bool ScriptCompiler::setSourceMap(std::string_view canonicalUri, ScriptSourceMap sourceMap) {
    const auto found = metadata_.find(std::string(canonicalUri));
    if (found == metadata_.end()) return false;
    sourceMap.canonicalUri  = found->first;
    found->second.sourceMap = std::move(sourceMap);
    return true;
}

ScriptSourcePosition ScriptCompiler::toOriginalPosition(std::string_view source, ScriptSourcePosition generated) {
    return mapRegisteredPosition(source, generated, [](const ScriptSourceMap& map, ScriptSourcePosition position) {
        return map.originalPosition(position);
    });
}

ScriptSourcePosition ScriptCompiler::toGeneratedPosition(std::string_view source, ScriptSourcePosition original) {
    return mapRegisteredPosition(source, original, [](const ScriptSourceMap& map, ScriptSourcePosition position) {
        return map.generatedPosition(position);
    });
}

SQRESULT ScriptCompiler::compileBuffer(HSQUIRRELVM vm, const SQChar* source, SQInteger size, const SQChar* sourceName,
                                       SQBool raiseError) {
    ScriptCompiler* compiler = nullptr;
    {
        std::lock_guard lock(compilerRegistryMutex);
        const auto      found = compilerRegistry.find(vm);
        if (found != compilerRegistry.end()) compiler = found->second;
    }
    if (compiler == nullptr) return sq_compilebuffer(vm, source, size, sourceName, raiseError);

    const std::string_view text(source, static_cast<size_t>(size));
    const std::string      uri  = sourceName == nullptr ? "buffer" : sourceName;
    ScriptMetadata         next = analyze(text, uri);
    compiler->modules_->beginCompilation(uri);
    const SQInteger top    = sq_gettop(vm);
    const SQRESULT  result = sq_compilebuffer(vm, source, size, sourceName, raiseError);
    if (SQ_FAILED(result)) {
        auto context = captureCompileError(vm);
        if (context.source.empty()) context.source = uri;
        next.diagnostics.push_back(describeCompileError(context, context.source == uri ? text : std::string_view{}));
        compiler->metadata_[uri] = std::move(next);
        return result;
    }
    try {
        compiler->modules_->prepareDependencies(uri);
    } catch (const std::exception& error) {
        sq_settop(vm, top);
        next.diagnostics.push_back(makeDiagnostic(error.what(), uri));
        compiler->metadata_[uri] = std::move(next);
        return sq_throwerror(vm, error.what());
    }
    next.dependencies        = compiler->modules_->dependencies(uri);
    compiler->metadata_[uri] = std::move(next);
    compiler->refreshDependencyMetadata();
    return SQ_OK;
}

std::vector<ScriptDiagnostic> ScriptCompiler::validateProjectConfig(std::string_view                source,
                                                                    std::string_view                canonicalUri,
                                                                    const std::vector<std::string>& knownModules,
                                                                    const std::vector<std::string>& activeModules) {
    std::vector<ScriptDiagnostic>                result;
    const std::string                            scanned = maskComments(source);
    static const std::regex                      listPattern(R"(\b(modules|optionalModules)\s*=\s*\[([^\]]*)\])");
    static const std::regex                      allowPattern(R"(\ballowGlobals\s*=\s*\[([^\]]*)\])");
    static const std::regex                      valuePattern(R"([\"']([^\"']+)[\"'])");
    static const std::unordered_set<std::string> knownAllowGlobals = {"dofile", "loadfile", "compilestring"};
    forMatches(scanned, listPattern, [&](const std::smatch& list, size_t listOffset) {
        const bool        required = list[1].str() == "modules";
        const std::string values   = list[2].str();
        forMatches(values, valuePattern, [&](const std::smatch& value, size_t valueOffset) {
            const std::string name  = value[1].str();
            const bool        known = std::find(knownModules.begin(), knownModules.end(), name) != knownModules.end();
            const bool active = std::find(activeModules.begin(), activeModules.end(), name) != activeModules.end();
            if (known && (!required || active)) return;
            ScriptDiagnostic diagnostic;
            diagnostic.code         = known ? "EVE1002" : "EVE1001";
            diagnostic.message      = known ? "required module is absent from the selected profile: " + name
                                            : "config contains an unknown module root slot: " + name;
            diagnostic.canonicalUri = std::string(canonicalUri);
            diagnostic.position = positionAt(source, listOffset + static_cast<size_t>(list.position(2)) + valueOffset);
            diagnostic.related  = name;
            diagnostic.fix      = known ? "enable the module in the selected build profile"
                                        : "use a root slot from the generated Module Contract";
            result.push_back(std::move(diagnostic));
        });
    });
    forMatches(scanned, allowPattern, [&](const std::smatch& list, size_t listOffset) {
        const std::string values = list[1].str();
        forMatches(values, valuePattern, [&](const std::smatch& value, size_t valueOffset) {
            const std::string name = value[1].str();
            if (knownAllowGlobals.count(name) != 0) return;
            ScriptDiagnostic diagnostic;
            diagnostic.code         = "EVE1003";
            diagnostic.message      = "config.allowGlobals contains an unknown name: " + name;
            diagnostic.canonicalUri = std::string(canonicalUri);
            diagnostic.position = positionAt(source, listOffset + static_cast<size_t>(list.position(1)) + valueOffset);
            diagnostic.related  = name;
            diagnostic.fix      = "use one of: dofile, loadfile, compilestring";
            result.push_back(std::move(diagnostic));
        });
    });
    return result;
}

ScriptMetadata ScriptCompiler::analyze(std::string_view source, std::string_view canonicalUri) {
    ScriptMetadata result;
    result.structure              = analyzeScriptStructure(source);
    result.sourceHash             = hashSource(source);
    result.canonicalUri           = std::string(canonicalUri);
    result.providerOrigin         = std::string(canonicalUri);
    result.sourceMap.canonicalUri = result.canonicalUri;
    result.sourceMap.entries.push_back({{1, 1}, {1, 1}});
    const std::string scanned = maskComments(source);
    const std::string code    = maskComments(source, true);

    static const std::regex importPattern(
        R"(\bimport\s+(?:\*\s+as\s+[A-Za-z_]\w*|\{[^}]*\})\s+from\s+[\"']([^\"']+)[\"'])");
    static const std::regex exportPattern(R"(\bexport\s+(?:function|class|const)\s+([A-Za-z_]\w*))");
    static const std::regex persistPattern(R"(\bpersist\s+([A-Za-z_]\w*)\s*(?::[^=]+)?=)");
    static const std::regex symbolPattern(R"(\b(local|function|class)\s+([A-Za-z_]\w*)\s*(?::\s*([^=,\)\{\n]+))?)");
    static const std::regex asyncPattern(R"(\basync\s+function\s+([A-Za-z_]\w*))");
    static const std::regex awaitPattern(R"(\bawait\b)");
    static const std::regex propertyPattern(
        R"(((?:[ \t]*@[A-Za-z_]\w*\([^\r\n]*\)[ \t]*\r?\n)+)[ \t]*([A-Za-z_]\w*)[ \t]*:[ \t]*([^=\r\n]+)[ \t]*=)");
    static const std::regex annotationPattern(R"(@([A-Za-z_]\w*)\(([^)]*)\))");

    forMatches(scanned, importPattern, [&](const std::smatch& match, size_t) {
        appendUnique(result.imports, match[1].str());
        appendUnique(result.moduleReferences, match[1].str());
    });
    forMatches(scanned, exportPattern,
               [&](const std::smatch& match, size_t) { appendUnique(result.exports, match[1].str()); });
    forMatches(scanned, persistPattern, [&](const std::smatch& match, size_t offset) {
        appendUnique(result.persistRoots, match[1].str());
        result.symbols.push_back({match[1].str(), "persist", "dynamic", positionAt(source, offset)});
    });
    forMatches(scanned, symbolPattern, [&](const std::smatch& match, size_t offset) {
        result.symbols.push_back({match[2].str(), match[1].str(), match[3].matched ? match[3].str() : "dynamic",
                                  positionAt(source, offset)});
    });
    forMatches(scanned, asyncPattern,
               [&](const std::smatch& match, size_t) { appendUnique(result.asyncFunctions, match[1].str()); });
    forMatches(code, awaitPattern,
               [&](const std::smatch&, size_t offset) { result.awaitLocations.push_back(positionAt(source, offset)); });
    forMatches(scanned, propertyPattern, [&](const std::smatch& match, size_t offset) {
        ScriptPropertyMetadata property;
        property.name                 = match[2].str();
        property.erasedType           = trim(match[3].str());
        property.position             = positionAt(source, offset + static_cast<size_t>(match.position(2)));
        const std::string annotations = match[1].str();
        forMatches(annotations, annotationPattern, [&](const std::smatch& annotation, size_t) {
            const std::string              name = annotation[1].str();
            const std::vector<std::string> args = splitArguments(annotation[2].str());
            for (size_t i = 0; i < args.size(); ++i) {
                const size_t colon = args[i].find(':');
                if (i == 0 && colon == std::string::npos)
                    property.attributes[name] = attributeValue(args[i]);
                else if (colon != std::string::npos)
                    property.attributes[trim(std::string_view(args[i]).substr(0, colon))] =
                        attributeValue(std::string_view(args[i]).substr(colon + 1));
            }
        });
        property.choices  = typeChoices(property.erasedType);
        const auto editor = property.attributes.find("editor");
        if (editor != property.attributes.end() && editor->second == "combo" && !property.choices.empty()) {
            std::string options;
            for (size_t i = 0; i < property.choices.size(); ++i) {
                if (i != 0) options += ',';
                options += property.choices[i];
            }
            property.attributes["options"] = std::move(options);
        }
        result.properties.push_back(std::move(property));
    });
    return result;
}

}  // namespace eve::script
