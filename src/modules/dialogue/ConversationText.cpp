#include "dialogue/ConversationText.h"

#include <algorithm>
#include <cctype>
#include <iomanip>
#include <sstream>

namespace eve::dialogue {
namespace {
std::string scalarText(const eve::Value* value) {
    if (!value || value->isNull()) return {};
    if (value->isString()) return value->asString();
    if (value->isBool()) return value->asBool() ? "true" : "false";
    if (value->isInt64()) return std::to_string(value->asInt());
    if (value->isDouble()) {
        std::ostringstream output;
        output << std::setprecision(12) << value->asDouble();
        return output.str();
    }
    return {};
}
std::string transform(std::string value, const std::string& operation) {
    if (operation == "upper")
        std::transform(value.begin(), value.end(), value.begin(),
                       [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    else if (operation == "lower")
        std::transform(value.begin(), value.end(), value.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    else if (operation == "capitalize" && !value.empty())
        value[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(value[0])));
    return value;
}

const eve::Value* findPath(const eve::Value& root, const std::string& path) {
    const eve::Value* current = &root;
    std::size_t       begin   = 0;
    while (begin <= path.size()) {
        const std::size_t separator = path.find('.', begin);
        const std::string key =
            path.substr(begin, separator == std::string::npos ? std::string::npos : separator - begin);
        current = current->find(key);
        if (!current || separator == std::string::npos) return current;
        begin = separator + 1;
    }
    return current;
}

std::string renderToken(std::string token, const eve::Value& bindings, const eve::Value& locals) {
    std::string operation;
    if (const size_t separator = token.find('|'); separator != std::string::npos) {
        operation = token.substr(separator + 1);
        token.resize(separator);
    }
    std::string fallback;
    if (const size_t separator = token.find("??"); separator != std::string::npos) {
        fallback = token.substr(separator + 2);
        token.resize(separator);
    }
    const eve::Value* value = findPath(locals, token);
    if (!value) value = findPath(bindings, token);
    std::string rendered = scalarText(value);
    if (rendered.empty()) rendered = std::move(fallback);
    return transform(std::move(rendered), operation);
}
void replaceAll(std::string& text, const std::string& find, const std::string& replacement) {
    if (find.empty()) return;
    for (size_t position = 0; (position = text.find(find, position)) != std::string::npos;
         position += replacement.size())
        text.replace(position, find.size(), replacement);
}
}  // namespace

std::string ConversationTextRenderer::render(const std::string& text, const eve::Value& bindings,
                                             const eve::Value& locals, const Evaluator& evaluate) const {
    std::string output;
    output.reserve(text.size());
    for (size_t cursor = 0; cursor < text.size();) {
        if (text[cursor] != '{') {
            output.push_back(text[cursor++]);
            continue;
        }
        const size_t close = text.find('}', cursor + 1);
        if (close == std::string::npos) {
            output.append(text, cursor, std::string::npos);
            break;
        }
        const std::string value = renderToken(text.substr(cursor + 1, close - cursor - 1), bindings, locals);
        if (value.empty())
            output.append(text, cursor, close - cursor + 1);
        else
            output += value;
        cursor = close + 1;
    }
    // The evaluator can edit the renderer while checking a rule.
    const auto rules = evaluate ? rules_ : std::vector<ToneRule>{};
    for (const auto& rule : evaluate ? rules : rules_) {
        if (!rule.expression.empty() && (!evaluate || !evaluate(rule.expression))) continue;
        replaceAll(output, rule.find, rule.replacement);
        output.insert(0, rule.prefix);
        output.append(rule.suffix);
    }
    return output;
}

void ConversationTextRenderer::addToneRule(std::string expression, std::string prefix, std::string suffix,
                                           std::string find, std::string replacement) {
    rules_.push_back(
        {std::move(expression), std::move(prefix), std::move(suffix), std::move(find), std::move(replacement)});
}
}  // namespace eve::dialogue
