#include "i18n/I18n.h"
#include "common/StringMapInstances.h"

#include "common/Json.h"
#include "common/Module.h"
#include "common/SquirrelBinding.h"
#include "filesystem/FileData.h"
#include "filesystem/Filesystem.h"

#include <squirrel.h>
#include <simplesquirrel/simplesquirrel.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>
#include <set>
#include <sstream>
#include <unordered_set>
#include <vector>

namespace eve::i18n {

Module_IMPL(I18n, new I18n());

namespace {

bool isPluralCategory(const std::string& key) {
    static const char* cats[] = {"zero", "one", "two", "few", "many", "other"};
    for (const char* c : cats)
        if (key == c) return true;
    return false;
}

/** Default ostream formatting, so script floats interpolate like JSON numbers. */
std::string numberToString(double v) {
    std::ostringstream os;
    os << v;
    return os.str();
}

bool validIdentifier(const std::string& value) {
    if (value.empty() || value.size() > 64) return false;
    for (const unsigned char ch : value)
        if (!((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '-' ||
              ch == '_'))
            return false;
    return true;
}

bool collectPlaceholders(const std::string& text, std::set<std::string>& result, std::string& error) {
    result.clear();
    for (size_t offset = 0; offset < text.size();) {
        if (text[offset] == '}') {
            error = "unmatched closing placeholder brace";
            return false;
        }
        if (text[offset] != '{') {
            ++offset;
            continue;
        }
        const size_t close = text.find('}', offset + 1);
        if (close == std::string::npos) {
            error = "unterminated placeholder";
            return false;
        }
        const std::string name = text.substr(offset + 1, close - offset - 1);
        if (!validIdentifier(name)) {
            error = "placeholder names must be stable identifiers";
            return false;
        }
        result.insert(name);
        offset = close + 1;
    }
    return true;
}

bool flattenStrict(eve::json::Value node, const std::string& prefix, int depth,
                   std::unordered_map<std::string, std::string>&                                  strings,
                   std::unordered_map<std::string, std::unordered_map<std::string, std::string>>& plurals,
                   std::string& error, std::string& errorPath) {
    if (depth > 16) {
        error     = "locale nesting exceeds 16 levels";
        errorPath = prefix;
        return false;
    }
    if (!node.isObject() || node.size() == 0) {
        error     = "translation namespaces must be non-empty objects";
        errorPath = prefix;
        return false;
    }
    const std::vector<std::string> names     = node.keys();
    bool                           allPlural = true;
    bool                           anyPlural = false;
    for (const auto& name : names) {
        if (isPluralCategory(name))
            anyPlural = true;
        else
            allPlural = false;
        if (!validIdentifier(name)) {
            error     = "translation key segments must be stable identifiers";
            errorPath = prefix + "." + name;
            return false;
        }
    }
    if (anyPlural && !allPlural) {
        error     = "plural categories cannot be mixed with namespace keys";
        errorPath = prefix;
        return false;
    }
    if (allPlural) {
        if (prefix.empty() || !node.has("other")) {
            error     = "plural tables require a non-empty key and an other form";
            errorPath = prefix;
            return false;
        }
        std::unordered_map<std::string, std::string> forms;
        for (const auto& name : names) {
            const auto value = node.get(name);
            if (!value.isString() || value.asString().empty() || value.asString().size() > 16384) {
                error     = "plural forms must be non-empty strings of at most 16384 bytes";
                errorPath = prefix + "." + name;
                return false;
            }
            forms.emplace(name, value.asString());
        }
        plurals.emplace(prefix, std::move(forms));
        return true;
    }
    for (const auto& name : names) {
        const auto        value = node.get(name);
        const std::string path  = prefix.empty() ? name : prefix + "." + name;
        if (value.isString()) {
            if (value.asString().empty() || value.asString().size() > 16384) {
                error     = "translations must be non-empty strings of at most 16384 bytes";
                errorPath = path;
                return false;
            }
            strings.emplace(path, value.asString());
        } else if (value.isObject()) {
            if (!flattenStrict(value, path, depth + 1, strings, plurals, error, errorPath)) return false;
        } else {
            error     = "translations must be strings, namespaces, or plural tables";
            errorPath = path;
            return false;
        }
        if (strings.size() + plurals.size() > 10000) {
            error     = "a locale may contain at most 10000 translation keys";
            errorPath = path;
            return false;
        }
    }
    return true;
}

void flatten(eve::json::Value node, const std::string& prefix, std::unordered_map<std::string, std::string>& strings,
             std::unordered_map<std::string, std::unordered_map<std::string, std::string>>& plurals) {
    if (node.isObject()) {
        const std::vector<std::string> names = node.keys();
        // A plain object of plural categories is a plural form table.
        bool allCats    = !names.empty();
        bool allStrings = true;
        for (const auto& k : names) {
            if (!isPluralCategory(k)) {
                allCats = false;
                break;
            }
            if (!node.get(k).isString()) allStrings = false;
        }
        if (allCats && allStrings && !prefix.empty()) {
            std::unordered_map<std::string, std::string> forms;
            for (const auto& k : names) forms[k] = node.get(k).asString();
            plurals[prefix] = std::move(forms);
            return;
        }
        for (const auto& k : names) {
            const std::string path = prefix.empty() ? k : prefix + "." + k;
            flatten(node.get(k), path, strings, plurals);
        }
        return;
    }
    if (prefix.empty()) return;
    // Scalars stringify; arrays and nulls are not translatable and are skipped.
    if (node.isString() || node.isNumber() || node.isBool()) strings[prefix] = node.asString();
}

bool parseLocale(const std::string& text, std::unordered_map<std::string, std::string>& strings,
                 std::unordered_map<std::string, std::unordered_map<std::string, std::string>>& plurals,
                 std::string*                                                                   error) {
    const eve::json::Document doc = eve::json::Document::parse(text, error);
    if (!doc.valid()) return false;
    if (!doc.root().isObject()) {
        if (error) *error = "locale root must be a JSON object";
        return false;
    }
    strings.clear();
    plurals.clear();
    flatten(doc.root(), "", strings, plurals);
    return true;
}

std::optional<filesystem::Filesystem::Info> fileInfo(const filesystem::Filesystem& fs, const std::string& path) {
    filesystem::Filesystem::Info info{};
    if (!fs.getInfo(path, info)) return std::nullopt;
    return info;
}

bool fileChanged(const std::optional<filesystem::Filesystem::Info>& before,
                 const std::optional<filesystem::Filesystem::Info>& after, std::size_t bytesRead) {
    if (before.has_value() != after.has_value()) return true;
    if (!before) return false;
    return before->modtime != after->modtime || before->size != after->size || before->type != after->type ||
           (after->size >= 0 && static_cast<std::uint64_t>(after->size) != bytesRead);
}

// Only legacy parameter names containing an opening brace can match an outer
// opener. Index their suffixes once so overlapping names do not rescan or copy
// the same template bytes for every opener.
struct LegacyParameterSuffixes {
    struct Node {
        std::unordered_map<char, std::size_t> edges;
        const std::string*                    replacement = nullptr;
    };

    explicit LegacyParameterSuffixes(const std::unordered_map<std::string, std::string>& params) {
        for (const auto& [name, replacement] : params) {
            if (name.find('{') == std::string::npos || name.find('}') != std::string::npos) continue;
            std::size_t node = 0;
            for (auto ch = name.rbegin(); ch != name.rend(); ++ch) {
                const auto [edge, inserted] = nodes[node].edges.try_emplace(*ch, nodes.size());
                node                        = edge->second;
                if (inserted) nodes.emplace_back();
            }
            nodes[node].replacement = &replacement;
        }
    }

    void find(const std::string& text, std::size_t firstOpen, std::size_t close, std::size_t& matchedOpen,
              const std::string*& replacement) const {
        std::size_t node = 0;
        for (std::size_t at = close; at > firstOpen; --at) {
            const char ch = text[at - 1];
            if (ch == '{' && nodes[node].replacement) {
                matchedOpen = at - 1;
                replacement = nodes[node].replacement;
            }
            const auto edge = nodes[node].edges.find(ch);
            if (edge == nodes[node].edges.end()) break;
            node = edge->second;
        }
    }

    std::vector<Node> nodes{1};
};

// Convert a Squirrel table (or null) into a string params map.
std::unordered_map<std::string, std::string> readParams(ssq::Object params) {
    std::unordered_map<std::string, std::string> out;
    HSQUIRRELVM                                  vm = params.getHandle();
    if (!vm) return out;
    const HSQOBJECT raw = params.getRaw();
    if (raw._type != OT_TABLE) return out;

    struct RestoreStack {
        HSQUIRRELVM vm;
        SQInteger   top;
        ~RestoreStack() { sq_settop(vm, top); }
    } restore{vm, sq_gettop(vm)};
    sq_pushobject(vm, raw);
    sq_pushnull(vm);  // iterator
    while (SQ_SUCCEEDED(sq_next(vm, -2))) {
        // key at -2, value at -1
        const SQChar* key     = nullptr;
        SQInteger     keySize = 0;
        if (sq_gettype(vm, -2) == OT_STRING && SQ_SUCCEEDED(sq_getstringandsize(vm, -2, &key, &keySize)) && key &&
            keySize >= 0) {
            std::string        v;
            const SQObjectType vt = sq_gettype(vm, -1);
            if (vt == OT_STRING) {
                const SQChar* data = nullptr;
                SQInteger     size = 0;
                if (SQ_SUCCEEDED(sq_getstringandsize(vm, -1, &data, &size)) && data && size >= 0)
                    v.assign(data, static_cast<std::size_t>(size));
            } else if (vt == OT_INTEGER) {
                SQInteger iv = 0;
                if (SQ_SUCCEEDED(sq_getinteger(vm, -1, &iv))) v = std::to_string(iv);
            } else if (vt == OT_FLOAT) {
                SQFloat fv = 0;
                if (SQ_SUCCEEDED(sq_getfloat(vm, -1, &fv))) v = numberToString(fv);
            } else if (vt == OT_BOOL) {
                SQBool bv = SQFalse;
                if (SQ_SUCCEEDED(sq_getbool(vm, -1, &bv))) v = bv ? "true" : "false";
            }
            out.emplace(std::string(key, static_cast<std::size_t>(keySize)), std::move(v));
        }
        sq_pop(vm, 2);
    }
    return out;
}

}  // namespace

// ---------------------------------------------------------------------------
// Module implementation
// ---------------------------------------------------------------------------

I18n::Locale* I18n::findLocale(const std::string& lang) {
    auto it = locales_.find(lang);
    return it == locales_.end() ? nullptr : &it->second;
}

const I18n::Locale* I18n::findLocale(const std::string& lang) const {
    auto it = locales_.find(lang);
    return it == locales_.end() ? nullptr : &it->second;
}

eve::Result<void> I18n::replaceLocaleFromJson(const std::string& lang, const std::string& json) {
    if (lang.empty())
        return eve::Result<void>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::InvalidArgument, "locale identifier must not be empty", "locale", {}, "i18n.bundle"));
    Locale      loc;
    std::string error;
    if (!parseLocale(json, loc.strings, loc.plurals, &error))
        return eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::ParseError,
                                                                 error.empty() ? "invalid locale JSON" : error,
                                                                 "locale." + lang, {}, "i18n.bundle"));
    loc.path       = "";
    loc.modtime    = -1;
    locales_[lang] = std::move(loc);
    return eve::Result<void>::success(eve::Status::success(eve::StatusCode::Applied));
}

bool I18n::loadFromJson(const std::string& lang, const std::string& json) {
    return replaceLocaleFromJson(lang, json).ok();
}

eve::Result<int> I18n::replaceBundleFromJson(const std::string& json) {
    std::string parseError;
    const auto  document = eve::json::Document::parse(json, &parseError);
    if (!document.valid())
        return eve::Result<int>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::ParseError, parseError.empty() ? "invalid localization bundle JSON" : parseError, "$",
            {}, "i18n.bundle"));
    const auto root = document.root();
    if (!root.isObject())
        return eve::Result<int>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument,
                                                                "localization bundle root must be an object", "$", {},
                                                                "i18n.bundle"));
    const std::unordered_set<std::string> rootFields = {"schema", "version", "defaultLocale", "locales"};
    for (const auto& field : root.keys())
        if (!rootFields.contains(field))
            return eve::Result<int>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument,
                                                                    "localization bundle contains an unknown field",
                                                                    "$." + field, {}, "i18n.bundle"));
    const auto schema        = root.get("schema");
    const auto version       = root.get("version");
    const auto defaultLocale = root.get("defaultLocale");
    const auto locales       = root.get("locales");
    if (!schema.isString() || schema.asString() != "eve.i18n.bundle")
        return eve::Result<int>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument,
                                                                "localization bundle schema id is invalid", "$.schema",
                                                                {}, "i18n.bundle"));
    if (!version.isInt64() || version.asInt64() != 1)
        return eve::Result<int>::failure(eve::Diagnostic::error(eve::DiagnosticCode::UnknownVersion,
                                                                "unsupported localization bundle schema version",
                                                                "$.version", {}, "i18n.bundle"));
    std::string nextDefault = defaultLocale.asString();
    if (!defaultLocale.isString() || !validIdentifier(nextDefault))
        return eve::Result<int>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument,
                                                                "defaultLocale must be a stable locale identifier",
                                                                "$.defaultLocale", {}, "i18n.bundle"));
    if (!locales.isObject() || locales.size() == 0 || locales.size() > 32)
        return eve::Result<int>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument,
                                                                "locales must contain between 1 and 32 locale objects",
                                                                "$.locales", {}, "i18n.bundle"));
    if (!locales.has(nextDefault))
        return eve::Result<int>::failure(eve::Diagnostic::error(eve::DiagnosticCode::NotFound,
                                                                "defaultLocale is not present in locales",
                                                                "$.defaultLocale", {}, "i18n.bundle"));

    std::unordered_map<std::string, Locale> proposed;
    for (const auto& lang : locales.keys()) {
        if (!validIdentifier(lang))
            return eve::Result<int>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument,
                                                                    "locale names must be stable identifiers",
                                                                    "$.locales." + lang, {}, "i18n.bundle"));
        Locale      candidate;
        std::string error;
        std::string errorPath;
        if (!flattenStrict(locales.get(lang), "", 0, candidate.strings, candidate.plurals, error, errorPath))
            return eve::Result<int>::failure(eve::Diagnostic::error(
                eve::DiagnosticCode::InvalidArgument, error,
                "$.locales." + lang + (errorPath.empty() ? "" : "." + errorPath), {}, "i18n.bundle"));
        proposed.emplace(lang, std::move(candidate));
    }

    const Locale& source = proposed.at(nextDefault);
    for (const auto& [lang, locale] : proposed) {
        for (const auto& [key, sourceText] : source.strings) {
            const auto translated = locale.strings.find(key);
            if (translated == locale.strings.end())
                return eve::Result<int>::failure(eve::Diagnostic::error(
                    eve::DiagnosticCode::NotFound, "locale is missing a required singular translation",
                    "$.locales." + lang + "." + key, {}, "i18n.bundle"));
            std::set<std::string> expected;
            std::set<std::string> actual;
            std::string           placeholderError;
            if (!collectPlaceholders(sourceText, expected, placeholderError))
                return eve::Result<int>::failure(
                    eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument, placeholderError,
                                           "$.locales." + nextDefault + "." + key, {}, "i18n.bundle"));
            if (!collectPlaceholders(translated->second, actual, placeholderError))
                return eve::Result<int>::failure(
                    eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument, placeholderError,
                                           "$.locales." + lang + "." + key, {}, "i18n.bundle"));
            if (expected != actual)
                return eve::Result<int>::failure(eve::Diagnostic::error(
                    eve::DiagnosticCode::InvalidArgument, "translation placeholders do not match the default locale",
                    "$.locales." + lang + "." + key, {}, "i18n.bundle"));
        }
        for (const auto& [key, translated] : locale.strings)
            if (!source.strings.contains(key))
                return eve::Result<int>::failure(
                    eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument,
                                           "locale contains a singular key absent from the default locale",
                                           "$.locales." + lang + "." + key, {}, "i18n.bundle"));
        for (const auto& [key, sourceForms] : source.plurals) {
            const auto translated = locale.plurals.find(key);
            if (translated == locale.plurals.end())
                return eve::Result<int>::failure(eve::Diagnostic::error(
                    eve::DiagnosticCode::NotFound, "locale is missing a required plural translation",
                    "$.locales." + lang + "." + key, {}, "i18n.bundle"));
            for (const auto& [form, translatedText] : translated->second) {
                const auto         exactSource    = sourceForms.find(form);
                const auto         fallbackSource = sourceForms.find("other");
                const std::string& sourceText =
                    exactSource != sourceForms.end() ? exactSource->second : fallbackSource->second;
                std::set<std::string> expected;
                std::set<std::string> actual;
                std::string           placeholderError;
                if (!collectPlaceholders(sourceText, expected, placeholderError))
                    return eve::Result<int>::failure(
                        eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument, placeholderError,
                                               "$.locales." + nextDefault + "." + key + "." + form, {}, "i18n.bundle"));
                if (!collectPlaceholders(translatedText, actual, placeholderError))
                    return eve::Result<int>::failure(
                        eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument, placeholderError,
                                               "$.locales." + lang + "." + key + "." + form, {}, "i18n.bundle"));
                if (expected != actual)
                    return eve::Result<int>::failure(eve::Diagnostic::error(
                        eve::DiagnosticCode::InvalidArgument, "plural placeholders do not match the default locale",
                        "$.locales." + lang + "." + key + "." + form, {}, "i18n.bundle"));
            }
        }
        for (const auto& [key, forms] : locale.plurals) {
            (void)forms;
            if (!source.plurals.contains(key))
                return eve::Result<int>::failure(eve::Diagnostic::error(
                    eve::DiagnosticCode::InvalidArgument, "locale contains a plural key absent from the default locale",
                    "$.locales." + lang + "." + key, {}, "i18n.bundle"));
        }
    }

    std::string nextLanguage = proposed.contains(language_) ? language_ : nextDefault;
    locales_.swap(proposed);
    defaultLanguage_.swap(nextDefault);
    language_.swap(nextLanguage);
    return eve::Result<int>::success(static_cast<int>(locales_.size()), eve::Status::success(eve::StatusCode::Applied));
}

eve::Result<void> I18n::replaceLocaleFromFile(const std::string& lang, const std::string& path) {
    if (lang.empty() || path.empty())
        return eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument,
                                                                 "locale identifier and VFS path must not be empty",
                                                                 "locale.file", {}, "i18n.bundle"));

    auto* fs = filesystem_ ? filesystem_ : filesystem::Filesystem::create();

    const auto                            before = fileInfo(*fs, path);
    std::unique_ptr<filesystem::FileData> fd;
    try {
        fd.reset(fs->read(path));
    } catch (const eve::Exception&) {
        return eve::Result<void>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::NotFound, "locale file could not be read", path, {}, "i18n.bundle"));
    }
    if (!fd || !fd->getData() || fd->getSize() == 0) {
        return eve::Result<void>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::NotFound, "locale file is missing or empty", path, {}, "i18n.bundle"));
    }

    Locale      loc;
    std::string error;
    if (!parseLocale(std::string(static_cast<const char*>(fd->getData()), fd->getSize()), loc.strings, loc.plurals,
                     &error))
        return eve::Result<void>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::ParseError, error.empty() ? "invalid locale JSON" : error, path, {}, "i18n.bundle"));
    const auto after = fileInfo(*fs, path);
    if (fileChanged(before, after, fd->getSize()))
        return eve::Result<void>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::Conflict, "locale file changed while it was being loaded", path, {}, "i18n.bundle"));

    loc.path    = path;
    loc.modtime = after ? after->modtime : -1;
    locales_.insert_or_assign(lang, std::move(loc));
    filesystem_ = fs;
    return eve::Result<void>::success(eve::Status::success(eve::StatusCode::Applied));
}

bool I18n::loadFromFile(const std::string& lang, const std::string& path) {
    return replaceLocaleFromFile(lang, path).ok();
}

void I18n::unload(const std::string& lang) { locales_.erase(lang); }

void I18n::clear() { locales_.clear(); }

eve::Result<void> I18n::selectLanguage(const std::string& lang) {
    if (!hasLanguage(lang))
        return eve::Result<void>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::NotFound, "language has not been admitted", "language." + lang, {}, "i18n.bundle"));
    language_ = lang;
    return eve::Result<void>::success(eve::Status::success(eve::StatusCode::Applied));
}

bool I18n::setLanguage(const std::string& lang) { return selectLanguage(lang).ok(); }

std::string I18n::getLanguageAt(int index) const {
    if (index < 0 || size_t(index) >= locales_.size()) return {};
    std::vector<std::string> langs;
    langs.reserve(locales_.size());
    for (const auto& [lang, loc] : locales_) langs.push_back(lang);
    std::sort(langs.begin(), langs.end());
    return langs[size_t(index)];
}

bool I18n::hasLanguage(const std::string& lang) const { return findLocale(lang) != nullptr; }

bool I18n::hasInLanguage(const std::string& lang, const std::string& key) const {
    const Locale* locale = findLocale(lang);
    return locale && (locale->strings.contains(key) || locale->plurals.contains(key));
}

eve::Result<int> I18n::validateKeyCoverage(const std::string& key) const {
    if (key.empty() || key.back() == '.')
        return eve::Result<int>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument,
                                                                "translation key must not be empty", "requiredKey", {},
                                                                "i18n.bundle"));
    size_t offset = 0;
    while (offset < key.size()) {
        const size_t      separator = key.find('.', offset);
        const std::string segment   = key.substr(offset, separator == std::string::npos ? std::string::npos
                                                                                       : separator - offset);
        if (!validIdentifier(segment))
            return eve::Result<int>::failure(eve::Diagnostic::error(
                eve::DiagnosticCode::InvalidArgument, "translation key segments must be stable identifiers",
                "requiredKey." + key, {}, "i18n.bundle"));
        if (separator == std::string::npos) break;
        offset = separator + 1;
    }
    if (locales_.empty())
        return eve::Result<int>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::NotFound, "no locales have been admitted", "locales", {}, "i18n.bundle"));
    std::vector<std::string> languages;
    languages.reserve(locales_.size());
    for (const auto& [language, locale] : locales_) languages.push_back(language);
    std::sort(languages.begin(), languages.end());
    for (const auto& language : languages)
        if (!hasInLanguage(language, key))
            return eve::Result<int>::failure(
                eve::Diagnostic::error(eve::DiagnosticCode::NotFound, "required translation key is missing",
                                       "locales." + language + "." + key, {}, "i18n.bundle"));
    return eve::Result<int>::success(static_cast<int>(languages.size()));
}

int I18n::getKeyCount(const std::string& lang) const {
    const Locale* locale = findLocale(lang);
    return locale ? static_cast<int>(locale->strings.size() + locale->plurals.size()) : 0;
}

bool I18n::has(const std::string& key) const {
    const Locale* cur = findLocale(language_);
    if (cur && (cur->strings.find(key) != cur->strings.end() || cur->plurals.find(key) != cur->plurals.end()))
        return true;
    if (defaultLanguage_ != language_) {
        if (const Locale* def = findLocale(defaultLanguage_))
            if (def->strings.find(key) != def->strings.end() || def->plurals.find(key) != def->plurals.end())
                return true;
    }
    return false;
}

std::string I18n::get(const std::string& key) const {
    if (const Locale* cur = findLocale(language_)) {
        auto it = cur->strings.find(key);
        if (it != cur->strings.end()) return it->second;
    }
    if (defaultLanguage_ != language_) {
        if (const Locale* def = findLocale(defaultLanguage_)) {
            auto it = def->strings.find(key);
            if (it != def->strings.end()) return it->second;
        }
    }
    return key;
}

std::string I18n::formatString(const std::string&                                  tpl,
                               const std::unordered_map<std::string, std::string>& params) const {
    if (params.empty()) return tpl;
    std::string out;
    out.reserve(tpl.size());
    // Each interval ending at '}' is scanned a bounded number of times, with
    // one plain key lookup. Expected work is linear in template and emitted
    // bytes, plus parameter-name bytes if a nested key needs the suffix index.
    std::optional<LegacyParameterSuffixes> legacy;
    for (std::size_t begin = 0; begin < tpl.size();) {
        const auto open  = tpl.find('{', begin);
        const auto close = open == std::string::npos ? std::string::npos : tpl.find('}', open + 1);
        if (close == std::string::npos) {
            out.append(tpl, begin);
            break;
        }
        auto        matchedOpen = tpl.rfind('{', close - 1);
        const auto  param       = params.find(tpl.substr(matchedOpen + 1, close - matchedOpen - 1));
        const auto* replacement = param == params.end() ? nullptr : &param->second;
        if (matchedOpen != open) {
            if (!legacy) legacy.emplace(params);
            legacy->find(tpl, open, close, matchedOpen, replacement);
        }
        if (replacement) {
            out.append(tpl, begin, matchedOpen - begin);
            out += *replacement;
        } else {
            out.append(tpl, begin, close - begin + 1);
        }
        begin = close + 1;
    }
    return out;
}

std::string I18n::getWithParams(const std::string&                                  key,
                                const std::unordered_map<std::string, std::string>& params) const {
    return formatString(get(key), params);
}

std::string I18n::getPlural(const std::string& key, int n) const { return getPluralWithParams(key, n, {}); }

std::string I18n::getPluralWithParams(const std::string& key, int n,
                                      const std::unordered_map<std::string, std::string>& params) const {
    const auto findText = [&](const std::string& lang) -> const std::string* {
        const auto* loc = findLocale(lang);
        if (!loc) return nullptr;
        const auto plural = loc->plurals.find(key);
        if (plural == loc->plurals.end()) {
            const auto singular = loc->strings.find(key);
            return singular == loc->strings.end() ? nullptr : &singular->second;
        }
        const auto& forms = plural->second;
        auto        form  = forms.find(pluralForm(lang, n));
        if (form == forms.end()) form = forms.find("other");
        if (form == forms.end()) form = forms.find("one");
        return form == forms.end() ? nullptr : &form->second;
    };
    const auto* text = findText(language_);
    if (!text && defaultLanguage_ != language_) text = findText(defaultLanguage_);
    if (!text) return key;
    auto merged = params;
    merged["n"] = std::to_string(n);
    return formatString(*text, merged);
}

std::string I18n::pluralForm(const std::string& lang, int n) const {
    std::string base = lang;
    if (const size_t dash = base.find('-'); dash != std::string::npos) base = base.substr(0, dash);
    if (const size_t under = base.find('_'); under != std::string::npos) base = base.substr(0, under);

    if (base == "zh" || base == "ja" || base == "ko" || base == "th" || base == "vi" || base == "id" || base == "ms" ||
        base == "tr" || base == "my")
        return "other";

    if (base == "fr" || base == "pt") return (n == 0 || n == 1) ? "one" : "other";

    if (base == "ru" || base == "uk" || base == "be") {
        const int mod10  = n % 10;
        const int mod100 = n % 100;
        if (mod10 == 1 && mod100 != 11) return "one";
        if (mod10 >= 2 && mod10 <= 4 && (mod100 < 12 || mod100 > 14)) return "few";
        return "many";
    }

    if (base == "pl") {
        const int mod10  = n % 10;
        const int mod100 = n % 100;
        if (n == 1) return "one";
        if (mod10 >= 2 && mod10 <= 4 && (mod100 < 12 || mod100 > 14)) return "few";
        return "many";
    }

    if (base == "cs" || base == "sk") {
        if (n == 1) return "one";
        if (n >= 2 && n <= 4) return "few";
        return "other";
    }

    return (n == 1) ? "one" : "other";
}

int I18n::update(float dt) {
    (void)dt;
    if (!autoReload_ || !filesystem_) return 0;

    // Collect dirty entries first so reloading cannot invalidate the iterator.
    std::vector<std::string> dirty;
    for (const auto& [lang, loc] : locales_) {
        if (loc.path.empty()) continue;
        const auto info = fileInfo(*filesystem_, loc.path);
        if (info && info->modtime >= 0 && info->modtime != loc.modtime) dirty.push_back(lang);
    }

    int reloaded = 0;
    for (const std::string& lang : dirty) {
        if (replaceLocaleFromFile(lang, locales_[lang].path).ok()) ++reloaded;
    }
    return reloaded;
}

// ---------------------------------------------------------------------------
// Script binding
// ---------------------------------------------------------------------------

void I18n::expose(ssq::Table& table) {
    auto cls = table.addClass(name, I18n::create, false);
    expose(cls);
}

void I18n::expose(ssq::Class& cls) {
    cls.addFunc("getName", &I18n::getName);
    cls.addFunc("loadFromJson", &I18n::loadFromJson);
    cls.addFunc("loadFromFile", &I18n::loadFromFile);
    cls.addFunc("replaceLocaleFromJson", [vm = cls.getHandle()](I18n* self, const std::string& lang,
                                                                const std::string& json) {
        if (!self)
            return eve::script::projectResult(vm, eve::Result<void>::failure(eve::Diagnostic::error(
                                                      eve::DiagnosticCode::InvalidArgument,
                                                      "I18n receiver must not be null", "i18n", {}, "i18n.squirrel")));
        return eve::script::projectResult(vm, self->replaceLocaleFromJson(lang, json));
    });
    cls.addFunc("replaceLocaleFromFile", [vm = cls.getHandle()](I18n* self, const std::string& lang,
                                                                const std::string& path) {
        if (!self)
            return eve::script::projectResult(vm, eve::Result<void>::failure(eve::Diagnostic::error(
                                                      eve::DiagnosticCode::InvalidArgument,
                                                      "I18n receiver must not be null", "i18n", {}, "i18n.squirrel")));
        return eve::script::projectResult(vm, self->replaceLocaleFromFile(lang, path));
    });
    cls.addFunc("replaceBundleFromJson", [vm = cls.getHandle()](I18n* self, const std::string& json) {
        if (!self)
            return eve::script::projectResult(vm,
                                              eve::Result<int>::failure(eve::Diagnostic::error(
                                                  eve::DiagnosticCode::InvalidArgument,
                                                  "I18n receiver must not be null", "i18n", {}, "i18n.squirrel")),
                                              [](int count) { return eve::Value(count); });
        return eve::script::projectResult(vm, self->replaceBundleFromJson(json),
                                          [](int count) { return eve::Value(count); });
    });
    cls.addFunc("unload", &I18n::unload);
    cls.addFunc("clear", &I18n::clear);
    cls.addFunc("setLanguage", &I18n::setLanguage);
    cls.addFunc("selectLanguage", [vm = cls.getHandle()](I18n* self, const std::string& lang) {
        if (!self)
            return eve::script::projectResult(vm, eve::Result<void>::failure(eve::Diagnostic::error(
                                                      eve::DiagnosticCode::InvalidArgument,
                                                      "I18n receiver must not be null", "i18n", {}, "i18n.squirrel")));
        return eve::script::projectResult(vm, self->selectLanguage(lang));
    });
    cls.addFunc("getLanguage", &I18n::getLanguage);
    cls.addFunc("setDefaultLanguage", &I18n::setDefaultLanguage);
    cls.addFunc("getDefaultLanguage", &I18n::getDefaultLanguage);
    cls.addFunc("getLanguageCount", &I18n::getLanguageCount);
    cls.addFunc("getLanguageAt", &I18n::getLanguageAt);
    cls.addFunc("hasLanguage", &I18n::hasLanguage);
    cls.addFunc("hasInLanguage", &I18n::hasInLanguage);
    cls.addFunc("validateKeyCoverage", [vm = cls.getHandle()](I18n* self, const std::string& key) {
        if (!self)
            return eve::script::projectResult(vm,
                                              eve::Result<int>::failure(eve::Diagnostic::error(
                                                  eve::DiagnosticCode::InvalidArgument,
                                                  "I18n receiver must not be null", "i18n", {}, "i18n.squirrel")),
                                              [](int count) { return eve::Value(count); });
        return eve::script::projectResult(vm, self->validateKeyCoverage(key),
                                          [](int count) { return eve::Value(count); });
    });
    cls.addFunc("getKeyCount", &I18n::getKeyCount);
    cls.addFunc("has", &I18n::has);
    cls.addFunc("get", &I18n::get);
    cls.addFunc("getWithParams", [](I18n* self, const std::string& key, ssq::Object params) -> std::string {
        return self->getWithParams(key, readParams(params));
    });
    cls.addFunc("getPlural", &I18n::getPlural);
    cls.addFunc("getPluralWithParams",
                [](I18n* self, const std::string& key, int n, ssq::Object params) -> std::string {
                    return self->getPluralWithParams(key, n, readParams(params));
                });
    cls.addFunc("setAutoReload", &I18n::setAutoReload);
    cls.addFunc("isAutoReload", &I18n::isAutoReload);
    cls.addFunc("update", &I18n::update);
}

}  // namespace eve::i18n
