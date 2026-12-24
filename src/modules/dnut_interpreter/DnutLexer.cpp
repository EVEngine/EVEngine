#include "dnut_interpreter/DnutLexer.h"

#include <cctype>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <locale>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace eve::dnut {

namespace {

bool isIdentifierStart(char c) {
    return std::isalpha(static_cast<unsigned char>(c)) != 0 || c == '_';
}

bool isIdentifierBody(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_' || c == '.';
}

bool isDigit(char c) { return c >= '0' && c <= '9'; }

eve::Result<std::vector<DnutToken>> lexFailure(const std::string& path, int line, int column,
                                               std::string message) {
    return eve::Result<std::vector<DnutToken>>::failure(
        eve::Diagnostic::error(eve::DiagnosticCode::ParseError, std::move(message), path,
                               {{"line", std::to_string(line)}, {"column", std::to_string(column)}}, "dnut.lexer"));
}

/** @brief Number of characters consumed by a two-character punctuator at `i`, or zero. */
std::size_t twoCharacterPunctuatorLength(std::string_view source, std::size_t i) {
    if (i + 1 >= source.size()) return 0;
    const std::string_view pair = source.substr(i, 2);
    for (const std::string_view candidate : {"==", "!=", ">=", "<=", "&&", "||", "->"}) {
        if (pair == candidate) return 2;
    }
    return 0;
}

bool isSingleCharacterPunctuator(char c) {
    switch (c) {
        case '{':
        case '}':
        case '(':
        case ')':
        case '[':
        case ']':
        case ':':
        case ',':
        case '=':
        case '>':
        case '<':
        case '!':
        case '-':
        case '+':
        case '*':
        case '/':
        case '|': return true;
        default: return false;
    }
}

/** @brief Decode known escapes and preserve the legacy literal for unknown ones. */
char decodeEscape(char escape) {
    switch (escape) {
        case 'n': return '\n';
        case 't': return '\t';
        case 'r': return '\r';
        default: return escape;
    }
}

}  // namespace

const char* dnutTokenKindName(DnutTokenKind kind) noexcept {
    switch (kind) {
        case DnutTokenKind::Identifier: return "identifier";
        case DnutTokenKind::String: return "string";
        case DnutTokenKind::Number: return "number";
        case DnutTokenKind::Punctuator: return "punctuator";
        case DnutTokenKind::EndOfFile: return "eof";
    }
    return "unknown";
}

eve::Result<eve::Value> parseDnutNumber(const DnutToken& token, const std::string& path, bool negative) {
    if (token.kind == DnutTokenKind::Number && !token.text.empty()) {
        const auto text = negative ? "-" + token.text : token.text;
        if (text.find_first_of(".eE") == std::string::npos) {
            std::int64_t integer = 0;
            const auto   end     = text.data() + text.size();
            const auto   parsed  = std::from_chars(text.data(), end, integer);
            if (parsed.ec == std::errc{} && parsed.ptr == end)
                return eve::Result<eve::Value>::success(eve::Value::integer(integer));
        } else {
            std::istringstream input(text);
            input.imbue(std::locale::classic());
            double real = 0.0;
            input >> std::noskipws >> real;
            if (input && input.eof() && std::isfinite(real))
                return eve::Result<eve::Value>::success(eve::Value::number(real));
        }
    }
    return eve::Result<eve::Value>::failure(eve::Diagnostic::error(
        eve::DiagnosticCode::ParseError, "invalid or out-of-range number", path,
        {{"line", std::to_string(token.line)}, {"column", std::to_string(token.column)}}, "dnut.number"));
}

eve::Result<std::vector<DnutToken>> lexDnut(std::string_view source, const std::string& path) {
    std::vector<DnutToken> tokens;
    std::size_t            i    = 0;
    int                    line = 1;
    int                    column = 1;
    const std::size_t      size = source.size();

    const auto advanceOne = [&]() {
        if (source[i] == '\n') {
            ++line;
            column = 1;
        } else {
            ++column;
        }
        ++i;
    };

    while (i < size) {
        const char c = source[i];

        if (c == '\n' || c == ' ' || c == '\t' || c == '\r') {
            advanceOne();
            continue;
        }
        if (c == '/' && i + 1 < size && source[i + 1] == '/') {
            while (i < size && source[i] != '\n') advanceOne();
            continue;
        }
        if (c == '/' && i + 1 < size && source[i + 1] == '*') {
            const int startLine   = line;
            const int startColumn = column;
            advanceOne();
            advanceOne();
            bool closed = false;
            while (i < size) {
                if (source[i] == '*' && i + 1 < size && source[i + 1] == '/') {
                    advanceOne();
                    advanceOne();
                    closed = true;
                    break;
                }
                advanceOne();
            }
            if (!closed)
                return lexFailure(path, startLine, startColumn, "unterminated block comment");
            continue;
        }
        if (c == '"' || c == '\'') {
            const char quote       = c;
            const int  startLine   = line;
            const int  startColumn = column;
            advanceOne();
            std::string text;
            bool        terminated = false;
            while (i < size) {
                if (source[i] == quote) {
                    advanceOne();
                    terminated = true;
                    break;
                }
                if (source[i] == '\\') {
                    advanceOne();
                    if (i >= size) break;
                    text += decodeEscape(source[i]);
                    advanceOne();
                    continue;
                }
                text += source[i];
                advanceOne();
            }
            if (!terminated) return lexFailure(path, startLine, startColumn, "unterminated string literal");
            tokens.push_back({DnutTokenKind::String, std::move(text), startLine, startColumn});
            continue;
        }
        if (isDigit(c) || (c == '.' && i + 1 < size && isDigit(source[i + 1]))) {
            const int    startLine   = line;
            const int    startColumn = column;
            const std::size_t start  = i;
            while (i < size) {
                const char d = source[i];
                if (isDigit(d) || d == '.') {
                    advanceOne();
                } else if ((d == 'e' || d == 'E') && i + 1 < size &&
                           (isDigit(source[i + 1]) || source[i + 1] == '+' || source[i + 1] == '-')) {
                    advanceOne();
                    advanceOne();
                } else {
                    break;
                }
            }
            tokens.push_back({DnutTokenKind::Number, std::string(source.substr(start, i - start)), startLine,
                              startColumn});
            continue;
        }
        if (isIdentifierStart(c)) {
            const int    startLine   = line;
            const int    startColumn = column;
            const std::size_t start  = i;
            // A '-' joins an identifier only when a word character follows it, so
            // dashed content ids (`iron-sword`) stay one token while arrow and
            // minus punctuation (`->`, `-3`) are unaffected.
            const auto continuesIdentifier = [&source, size](std::size_t position) {
                if (isIdentifierBody(source[position])) return true;
                return source[position] == '-' && position + 1 < size && isIdentifierBody(source[position + 1]);
            };
            while (i < size && continuesIdentifier(i)) advanceOne();
            tokens.push_back(
                {DnutTokenKind::Identifier, std::string(source.substr(start, i - start)), startLine, startColumn});
            continue;
        }
        if (const std::size_t pairLength = twoCharacterPunctuatorLength(source, i); pairLength != 0) {
            const int startLine   = line;
            const int startColumn = column;
            const std::string text(source.substr(i, pairLength));
            advanceOne();
            advanceOne();
            tokens.push_back({DnutTokenKind::Punctuator, text, startLine, startColumn});
            continue;
        }
        if (isSingleCharacterPunctuator(c)) {
            const int startLine   = line;
            const int startColumn = column;
            const std::string text(1, c);
            advanceOne();
            tokens.push_back({DnutTokenKind::Punctuator, std::move(text), startLine, startColumn});
            continue;
        }
        return lexFailure(path, line, column, std::string("unexpected character '") + c + "'");
    }

    tokens.push_back({DnutTokenKind::EndOfFile, std::string{}, line, column});
    return eve::Result<std::vector<DnutToken>>::success(std::move(tokens));
}

bool hasErrors(const std::vector<DnutDiagnostic>& diagnostics) {
    for (const auto& diagnostic : diagnostics) {
        if (diagnostic.severity == DnutSeverity::Error) return true;
    }
    return false;
}

}  // namespace eve::dnut
