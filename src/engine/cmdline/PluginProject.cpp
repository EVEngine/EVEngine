#include "cmdline/PluginProject.h"

#include "cmdline/Sha256.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <map>
#include <set>
#include <stdexcept>
#include <string_view>
#include <vector>

#if defined(_WIN32)
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif

namespace eve::cmd::plugin {
namespace {
namespace fs                           = std::filesystem;
constexpr std::uintmax_t metadataLimit = 1024 * 1024;
constexpr std::uintmax_t packageLimit  = 512 * 1024 * 1024;

struct Failure {
    Diagnostic diagnostic;
};

[[noreturn]] void reject(DiagnosticCode code, const std::string& message, const std::string& path) {
    throw Failure{Diagnostic::error(code, message, path, {}, "cmdline.plugin")};
}

void fields(const Value& value, std::initializer_list<std::string_view> allowed, const std::string& path) {
    if (!value.isObject()) reject(DiagnosticCode::TypeMismatch, "Expected an object", path);
    for (const auto& [key, member] : *value.getIf<Value::Object>()) {
        (void)member;
        if (std::find(allowed.begin(), allowed.end(), key) == allowed.end())
            reject(DiagnosticCode::InvalidArgument, "Unknown field", path + "." + key);
    }
}

// Only value owns the returned member; key/path are transient text inputs.
const Value& required(const Value& value, std::string_view key, std::string_view path) {
    const auto* member = value.find(std::string(key));
    if (!member)
        reject(DiagnosticCode::InvalidArgument, "Required field is missing",
               std::string(path) + "." + std::string(key));
    return *member;
}

std::string text(const Value& value, const std::string& path) {
    if (!value.isString() || value.asString().empty())
        reject(DiagnosticCode::TypeMismatch, "Expected a nonempty string", path);
    return value.asString();
}

std::string memberText(const Value& value, const std::string& key, const std::string& path) {
    return text(required(value, key, path), path + "." + key);
}

void envelope(const Value& value, const std::string& schema, const std::string& path) {
    if (memberText(value, "schema", path) != schema)
        reject(DiagnosticCode::InvalidArgument, "Unexpected schema id", path + ".schema");
    const auto& version = required(value, "version", path);
    if (!version.isInt64() || version.asInt() != 1)
        reject(DiagnosticCode::UnknownVersion, "Only schema version 1 is supported", path + ".version");
}

void identifier(const std::string& value, const std::string& path) {
    if (value.size() > 96 || value == "." || value == ".." ||
        !std::all_of(value.begin(), value.end(), [](unsigned char c) {
            return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '.';
        }))
        reject(DiagnosticCode::InvalidArgument, "Expected a lowercase package identifier", path);
}

bool present(const fs::path& path) { return fs::symlink_status(path).type() != fs::file_type::not_found; }

void regular(const fs::path& path) {
    if (!fs::is_regular_file(fs::symlink_status(path)))
        reject(DiagnosticCode::InvalidArgument, "Expected a regular file, not a link", path.string());
}

std::string bytes(const fs::path& path, std::uintmax_t limit = metadataLimit) {
    regular(path);
    const auto size = fs::file_size(path);
    if (size > limit) reject(DiagnosticCode::InvalidArgument, "File exceeds size limit", path.string());
    std::ifstream input(path, std::ios::binary);
    std::string   data(static_cast<std::size_t>(size), '\0');
    if (!input || !input.read(data.data(), static_cast<std::streamsize>(data.size())) || input.peek() != EOF)
        reject(DiagnosticCode::Failed, "Cannot read stable file contents", path.string());
    return data;
}

Value read(const fs::path& path, std::uintmax_t limit = metadataLimit) {
    auto parsed = Value::fromJson(bytes(path, limit));
    if (!parsed.ok()) throw Failure{parsed.status().diagnostics().front()};
    return std::move(parsed).takeValue();
}

std::string encode(const Value& value) {
    auto encoded = value.toJson();
    if (!encoded.ok()) throw Failure{encoded.status().diagnostics().front()};
    return std::move(encoded).takeValue() + "\n";
}

void write(const fs::path& path, const std::string& data) {
    if (present(path)) regular(path);
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    output.write(data.data(), static_cast<std::streamsize>(data.size()));
    output.close();
    if (!output) reject(DiagnosticCode::Failed, "Cannot write file", path.string());
}

std::string digest(const std::string& data) {
    sdk::detail::Sha256 hash;
    hash.update(data.data(), data.size());
    return hash.finish();
}

std::string fileDigest(const fs::path& path) {
    regular(path);
    std::ifstream       input(path, std::ios::binary);
    sdk::detail::Sha256 hash;
    char                buffer[65536];
    while (input.read(buffer, sizeof(buffer)) || input.gcount())
        hash.update(buffer, static_cast<std::size_t>(input.gcount()));
    if (!input.eof()) reject(DiagnosticCode::Failed, "Cannot hash file", path.string());
    return hash.finish();
}

void checksum(const std::string& value, const std::string& path) {
    if (value.size() != 64 || !std::all_of(value.begin(), value.end(), [](unsigned char c) {
            return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
        }))
        reject(DiagnosticCode::InvalidArgument, "Expected a lowercase SHA-256 digest", path);
}

fs::path relative(const std::string& value) {
    const fs::path path(value);
    if (value.empty() || path.is_absolute() || path.has_root_name() || value.find('\\') != std::string::npos ||
        value.find(':') != std::string::npos || value.back() == '/' || path.generic_string() != value)
        reject(DiagnosticCode::InvalidArgument, "Expected a portable relative file path", value);
    for (const auto& part : path) {
        const auto name = part.string();
        const auto dot  = name.find('.');
        auto       stem = name.substr(0, dot);
        std::transform(stem.begin(), stem.end(), stem.begin(), [](unsigned char c) { return std::toupper(c); });
        const bool reserved = stem == "CON" || stem == "PRN" || stem == "AUX" || stem == "NUL" ||
                              (stem.size() == 4 && (stem.starts_with("COM") || stem.starts_with("LPT")) &&
                               stem.back() >= '1' && stem.back() <= '9');
        if (reserved || name == "." || name == ".." || name.empty() || name.back() == '.' || name.back() == ' ' ||
            name.find_first_of("<>\"|?*") != std::string::npos ||
            std::any_of(name.begin(), name.end(), [](unsigned char c) { return c < 32 || c == 127; }))
            reject(DiagnosticCode::InvalidArgument, "Unsafe package path", value);
    }
    return path;
}

std::string folded(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) { return std::tolower(c); });
    return value;
}

void directory(const fs::path& path) {
    if (!present(path)) fs::create_directory(path);
    if (!fs::is_directory(fs::symlink_status(path)))
        reject(DiagnosticCode::InvalidArgument, "Expected a directory, not a link", path.string());
}

fs::path project(const fs::path& root) {
    if (!fs::is_directory(root)) reject(DiagnosticCode::NotFound, "Project directory does not exist", root.string());
    return fs::canonical(root);
}

class Lock {
public:
    explicit Lock(const fs::path& root) {
        directory(root / ".eve");
        const auto path = root / ".eve" / "plugins.lock";
        if (present(path)) regular(path);
#if defined(_WIN32)
        file_ = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS,
                            FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        if (file_ == INVALID_HANDLE_VALUE)
            reject(DiagnosticCode::Conflict, "Project is locked by another plugin operation", path.string());
#else
        file_ = ::open(path.c_str(), O_CREAT | O_RDWR | O_NOFOLLOW, 0600);
        if (file_ == -1) reject(DiagnosticCode::Failed, "Cannot open project lock", path.string());
        if (::flock(file_, LOCK_EX | LOCK_NB) != 0) {
            ::close(file_);
            file_ = -1;
            reject(DiagnosticCode::Conflict, "Project is locked by another plugin operation", path.string());
        }
#endif
    }
    ~Lock() {
#if defined(_WIN32)
        if (file_ != INVALID_HANDLE_VALUE) CloseHandle(file_);
#else
        if (file_ != -1) ::close(file_);
#endif
    }
    Lock(const Lock&)            = delete;
    Lock& operator=(const Lock&) = delete;

private:
#if defined(_WIN32)
    HANDLE file_ = INVALID_HANDLE_VALUE;
#else
    int file_ = -1;
#endif
};

void replace(const fs::path& from, const fs::path& to) {
    if (present(to)) regular(to);
#if defined(_WIN32)
    if (!MoveFileExW(from.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        reject(DiagnosticCode::Failed, "Cannot atomically replace metadata", to.string());
#else
    fs::rename(from, to);
#endif
}

void validateDeclaration(const Value& value);

void recover(const fs::path& root) {
    const auto journal = root / ".eve" / "plugin-transaction.json";
    if (!present(journal)) return;
    const auto transaction = read(journal, 8 * metadataLimit);
    fields(transaction, {"schema", "version", "project", "lock"}, "transaction");
    envelope(transaction, "eve.plugin.install-transaction", "transaction");
    // Validate the complete journal before touching either observable file.
    for (const auto& key : {"project", "lock"}) {
        const auto& old = required(transaction, key, "transaction");
        if (old.isNull()) continue;
        const auto data = text(old, std::string("transaction.") + key);
        if (data.size() > metadataLimit) reject(DiagnosticCode::InvalidArgument, "Backup exceeds metadata limit", key);
        auto parsed = Value::fromJson(data);
        if (!parsed.ok()) throw Failure{parsed.status().diagnostics().front()};
        if (std::string_view(key) == "project") {
            validateDeclaration(parsed.value());
        } else {
            fields(parsed.value(), {"schema", "version", "plugins"}, "backup.lock");
            envelope(parsed.value(), "eve.plugin.lock", "backup.lock");
            if (!required(parsed.value(), "plugins", "backup.lock").isObject())
                reject(DiagnosticCode::TypeMismatch, "Invalid locked plugin object", "backup.lock.plugins");
        }
    }
    for (const auto& [key, name] :
         std::map<std::string, std::string>{{"project", "eve-project.json"}, {"lock", "eve-plugins.lock"}}) {
        const auto& old         = required(transaction, key, "transaction");
        const auto  destination = root / name;
        if (old.isNull()) {
            if (present(destination)) {
                regular(destination);
                fs::remove(destination);
            }
        } else {
            const auto temporary = root / ".eve" / (key + ".restore");
            write(temporary, text(old, "transaction." + key));
            replace(temporary, destination);
        }
    }
    fs::remove(journal);
}

Value emptyProject() {
    return Value::object(
        {{"schema", "eve.project"}, {"version", 1}, {"plugins", Value::Object{}}, {"targets", Value::Object{}}});
}

Value emptyLock() {
    return Value::object({{"schema", "eve.plugin.lock"}, {"version", 1}, {"plugins", Value::Object{}}});
}

void validateDeclaration(const Value& value) {
    fields(value, {"schema", "version", "plugins", "targets"}, "project");
    envelope(value, "eve.project", "project");
    const auto& plugins = required(value, "plugins", "project");
    if (!plugins.isObject()) reject(DiagnosticCode::TypeMismatch, "Expected plugin object", "project.plugins");
    for (const auto& [id, declaration] : *plugins.getIf<Value::Object>()) {
        const auto path = "project.plugins." + id;
        identifier(id, path);
        fields(declaration, {"version", "config"}, path);
        text(required(declaration, "version", path), path + ".version");
        if (!required(declaration, "config", path).isObject())
            reject(DiagnosticCode::TypeMismatch, "Expected configuration object", path + ".config");
    }
    const auto& targets = required(value, "targets", "project");
    if (!targets.isObject()) reject(DiagnosticCode::TypeMismatch, "Expected target object", "project.targets");
    for (const auto& [id, target] : *targets.getIf<Value::Object>()) {
        const auto path = "project.targets." + id;
        identifier(id, path);
        fields(target, {"os", "architecture", "configuration", "plugins", "exporter", "settings"}, path);
        for (const auto& key : {"os", "architecture", "configuration"}) memberText(target, key, path);
        const auto& selected = required(target, "plugins", path);
        if (!selected.isArray()) reject(DiagnosticCode::TypeMismatch, "Expected plugin array", path + ".plugins");
        std::set<std::string> seen;
        for (std::size_t i = 0; i < selected.arraySize(); ++i) {
            const auto name = text(selected.at(i), path + ".plugins");
            if (!plugins.find(name) || !seen.insert(name).second)
                reject(DiagnosticCode::InvalidArgument, "Unknown or duplicate target plugin", path + ".plugins");
        }
        if (const auto* exporter = target.find("exporter")) {
            const auto name = text(*exporter, path + ".exporter");
            if (!seen.contains(name)) reject(DiagnosticCode::InvalidArgument, "Exporter must be selected", path);
            if (!required(target, "settings", path).isObject())
                reject(DiagnosticCode::TypeMismatch, "Expected exporter settings", path + ".settings");
        } else if (target.find("settings")) {
            reject(DiagnosticCode::InvalidArgument, "Settings require an exporter", path + ".settings");
        }
    }
}

void compatible(const Value& value, const SdkIdentity& identity, const std::string& path) {
    fields(value, {"build", "os", "architecture", "configuration"}, path);
    for (const auto& [key, expected] : std::map<std::string, std::string>{{"build", identity.build},
                                                                          {"os", identity.os},
                                                                          {"architecture", identity.architecture},
                                                                          {"configuration", identity.configuration}}) {
        if (expected.empty() || memberText(value, key, path) != expected)
            reject(DiagnosticCode::Conflict, "Plugin does not match the selected SDK: " + key, path + "." + key);
    }
}

// Deliberately a small versioned config contract, not a partial implementation of JSON Schema.
void config(const Value& value, const Value& contract) {
    fields(contract, {"schema", "version", "configSchema", "configVersion", "fields"}, "configContract");
    envelope(contract, "eve.plugin.config-contract", "configContract");
    const auto  schema  = memberText(contract, "configSchema", "configContract");
    const auto& version = required(contract, "configVersion", "configContract");
    if (!version.isInt64() || version.asInt() != 1)
        reject(DiagnosticCode::UnknownVersion, "Only configuration version 1 is supported",
               "configContract.configVersion");
    envelope(value, schema, "config");
    const auto& definitions = required(contract, "fields", "configContract");
    if (!definitions.isObject())
        reject(DiagnosticCode::TypeMismatch, "Expected field definitions", "configContract.fields");
    for (const auto& [name, definition] : *definitions.getIf<Value::Object>()) {
        if (name == "schema" || name == "version")
            reject(DiagnosticCode::InvalidArgument, "Envelope fields are reserved", "configContract.fields." + name);
        fields(definition, {"type", "required", "choices", "minimum", "maximum"}, "configContract.fields." + name);
        const auto type = memberText(definition, "type", "configContract.fields." + name);
        if (type != "string" && type != "integer" && type != "boolean")
            reject(DiagnosticCode::Unsupported, "Unsupported configuration field type", name);
        const auto& mandatory = required(definition, "required", name);
        if (!mandatory.isBool()) reject(DiagnosticCode::TypeMismatch, "Expected required boolean", name);
        const auto* input = value.find(name);
        if (!input) {
            if (mandatory.asBool())
                reject(DiagnosticCode::InvalidArgument, "Required configuration field missing", name);
        } else {
            if ((type == "string" && !input->isString()) || (type == "integer" && !input->isInt64()) ||
                (type == "boolean" && !input->isBool()))
                reject(DiagnosticCode::TypeMismatch, "Configuration field has the wrong type", name);
        }
        if (const auto* choices = definition.find("choices")) {
            if (!choices->isArray() || choices->arraySize() == 0)
                reject(DiagnosticCode::InvalidArgument, "Expected nonempty choices", name);
            bool found = false;
            for (std::size_t i = 0; i < choices->arraySize(); ++i) {
                const auto& choice = choices->at(i);
                if ((type == "string" && !choice.isString()) || (type == "integer" && !choice.isInt64()) ||
                    (type == "boolean" && !choice.isBool()))
                    reject(DiagnosticCode::TypeMismatch, "Choice has wrong type", name);
                if (input && choice == *input) found = true;
            }
            if (input && !found) reject(DiagnosticCode::InvalidArgument, "Value is outside allowed choices", name);
        }
        for (const auto& bound : {"minimum", "maximum"}) {
            if (const auto* limit = definition.find(bound)) {
                if (type != "integer" || !limit->isInt64())
                    reject(DiagnosticCode::TypeMismatch, "Bounds require integer fields", name);
                if (input && ((std::string_view(bound) == "minimum" && input->asInt() < limit->asInt()) ||
                              (std::string_view(bound) == "maximum" && input->asInt() > limit->asInt())))
                    reject(DiagnosticCode::InvalidArgument, "Value is outside configured bounds", name);
            }
        }
    }
    if (!value.isObject()) reject(DiagnosticCode::TypeMismatch, "Expected configuration object", "config");
    for (const auto& [name, item] : *value.getIf<Value::Object>()) {
        (void)item;
        if (name != "schema" && name != "version" && !definitions.find(name))
            reject(DiagnosticCode::InvalidArgument, "Unknown configuration field", "config." + name);
    }
}

struct Package {
    Value       manifest;
    std::string hash;
    std::string id;
    std::string version;
};

Package verify(const fs::path& root, const SdkIdentity& identity) {
    if (!fs::is_directory(fs::symlink_status(root)))
        reject(DiagnosticCode::InvalidArgument, "Package must be an unpacked directory without links", root.string());
    const auto raw    = bytes(root / "plugin.json");
    auto       parsed = Value::fromJson(raw);
    if (!parsed.ok()) throw Failure{parsed.status().diagnostics().front()};
    auto manifest = std::move(parsed).takeValue();
    fields(manifest,
           {"schema", "version", "id", "packageVersion", "sdk", "entry", "files", "configContract", "defaultConfig",
            "runtime"},
           "package");
    envelope(manifest, "eve.plugin.package", "package");
    auto id = memberText(manifest, "id", "package");
    identifier(id, "package.id");
    auto version = memberText(manifest, "packageVersion", "package");
    identifier(version, "package.packageVersion");
    compatible(required(manifest, "sdk", "package"), identity, "package.sdk");
    const auto& files = required(manifest, "files", "package");
    if (!files.isObject() || files.getIf<Value::Object>()->empty())
        reject(DiagnosticCode::InvalidArgument, "Package must declare its files", "package.files");
    const auto entry = memberText(manifest, "entry", "package");
    relative(entry);
    if (!files.find(entry)) reject(DiagnosticCode::InvalidArgument, "Entry is not a declared file", "package.entry");
    std::set<std::string> expected{"plugin.json"};
    std::set<std::string> portable{"plugin.json"};
    std::uintmax_t        size = raw.size();
    for (const auto& [name, hash] : *files.getIf<Value::Object>()) {
        const auto file         = root / relative(name);
        const auto expectedHash = text(hash, "package.files." + name);
        checksum(expectedHash, name);
        if (!portable.insert(folded(name)).second)
            reject(DiagnosticCode::Conflict, "Case-insensitive path collision", name);
        expected.insert(name);
        fs::path ancestor = root;
        for (const auto& part : relative(name)) {
            ancestor /= part;
            if (fs::is_symlink(fs::symlink_status(ancestor)))
                reject(DiagnosticCode::InvalidArgument, "Package paths must not traverse links", name);
        }
        regular(file);
        size += fs::file_size(file);
        if (size > packageLimit || expected.size() > 4096)
            reject(DiagnosticCode::InvalidArgument, "Package exceeds resource limits", root.string());
        if (fileDigest(file) != expectedHash)
            reject(DiagnosticCode::HashMismatch, "Package file digest mismatch", name);
    }
    std::size_t visited = 0;
    for (const auto& item : fs::recursive_directory_iterator(root)) {
        if (++visited > 8192)
            reject(DiagnosticCode::InvalidArgument, "Package directory exceeds entry limit", root.string());
        const auto status = item.symlink_status();
        if (fs::is_directory(status)) continue;
        const auto name = item.path().lexically_relative(root).generic_string();
        if (!fs::is_regular_file(status) || !expected.erase(name))
            reject(DiagnosticCode::InvalidArgument, "Unexpected file, link or special file in package", name);
    }
    if (!expected.empty()) reject(DiagnosticCode::NotFound, "Declared package file is missing", *expected.begin());
    if (const auto* runtime = manifest.find("runtime")) {
        fields(*runtime, {"schema", "version", "kind"}, "package.runtime");
        envelope(*runtime, "eve.plugin.runtime-contract", "package.runtime");
        const auto kind = memberText(*runtime, "kind", "package.runtime");
        if (kind != "registration" && kind != "session-v1")
            reject(DiagnosticCode::Unsupported, "Unsupported native lifecycle contract", "package.runtime.kind");
    }
    config(required(manifest, "defaultConfig", "package"), required(manifest, "configContract", "package"));
    return {std::move(manifest), digest(raw), std::move(id), std::move(version)};
}

Value loadProject(const fs::path& root) {
    auto value = present(root / "eve-project.json") ? read(root / "eve-project.json") : emptyProject();
    validateDeclaration(value);
    return value;
}

Value loadLock(const fs::path& root) {
    auto value = present(root / "eve-plugins.lock") ? read(root / "eve-plugins.lock") : emptyLock();
    fields(value, {"schema", "version", "plugins"}, "lock");
    envelope(value, "eve.plugin.lock", "lock");
    if (!required(value, "plugins", "lock").isObject())
        reject(DiagnosticCode::TypeMismatch, "Expected locked plugin object", "lock.plugins");
    return value;
}

void commit(const fs::path& root, const Value& declaration, const Value& lock) {
    const auto projectText = encode(declaration);
    const auto lockText    = encode(lock);
    if (projectText.size() > metadataLimit || lockText.size() > metadataLimit)
        reject(DiagnosticCode::InvalidArgument, "Project metadata exceeds size limit", root.string());
    Value journal = Value::object(
        {{"schema", "eve.plugin.install-transaction"},
         {"version", 1},
         {"project", present(root / "eve-project.json") ? Value(bytes(root / "eve-project.json")) : Value()},
         {"lock", present(root / "eve-plugins.lock") ? Value(bytes(root / "eve-plugins.lock")) : Value()}});
    const auto state = root / ".eve";
    write(state / "transaction.prepare", encode(journal));
    replace(state / "transaction.prepare", state / "plugin-transaction.json");
    try {
        write(state / "project.next", projectText);
        write(state / "lock.next", lockText);
        replace(state / "project.next", root / "eve-project.json");
        replace(state / "lock.next", root / "eve-plugins.lock");
        fs::remove(state / "plugin-transaction.json");
    } catch (...) {
        recover(root);
        throw;
    }
}

template <class T, class F>
Result<T> boundary(F&& operation) {
    try {
        return operation();
    } catch (const Failure& failure) {
        return Result<T>::failure(failure.diagnostic);
    } catch (const std::exception& error) {
        return Result<T>::failure(Diagnostic::error(DiagnosticCode::Failed, error.what(), {}, {}, "cmdline.plugin"));
    }
}
}  // namespace

Result<SdkIdentity> readSdkIdentity(const fs::path& root) {
    return boundary<SdkIdentity>([&]() -> Result<SdkIdentity> {
        const auto value = read(root / "share/eve/PLUGIN_SDK.json");
        fields(value, {"schema", "version", "build", "os", "architecture", "configuration"}, "sdk");
        envelope(value, "eve.plugin.sdk", "sdk");
        return Result<SdkIdentity>::success({memberText(value, "build", "sdk"), memberText(value, "os", "sdk"),
                                             memberText(value, "architecture", "sdk"),
                                             memberText(value, "configuration", "sdk")});
    });
}

Result<void> validateProject(const Value& declaration) {
    return boundary<void>([&]() -> Result<void> {
        validateDeclaration(declaration);
        return Result<void>::success();
    });
}

Result<Value> install(const fs::path& projectRoot, const fs::path& packageRoot, const SdkIdentity& identity) {
    return boundary<Value>([&]() -> Result<Value> {
        const auto root = project(projectRoot);
        Lock       guard(root);
        recover(root);
        auto declaration = loadProject(root);
        auto lock        = loadLock(root);
        if (!fs::is_directory(fs::symlink_status(packageRoot)))
            reject(DiagnosticCode::InvalidArgument, "Package root must not be a link", packageRoot.string());
        const auto source  = fs::canonical(packageRoot);
        auto       package = verify(source, identity);
        directory(root / ".eve" / "plugins");
        const auto destination = root / ".eve" / "plugins" / package.hash;
        if (source == destination || source.native().starts_with(destination.native() + fs::path::preferred_separator))
            reject(DiagnosticCode::InvalidArgument, "Source must not be inside its installation", source.string());
        const auto stage = root / ".eve" / "plugin-stage";
        if (present(stage)) {
            if (!fs::is_directory(fs::symlink_status(stage)))
                reject(DiagnosticCode::InvalidArgument, "Unsafe staging directory", stage.string());
            fs::remove_all(stage);
        }
        try {
            fs::create_directory(stage);
            for (const auto& [name, hash] : *required(package.manifest, "files", "package").getIf<Value::Object>()) {
                (void)hash;
                const auto target = stage / relative(name);
                fs::create_directories(target.parent_path());
                fs::copy_file(source / relative(name), target);
            }
            fs::copy_file(source / "plugin.json", stage / "plugin.json");
            const auto copied = verify(stage, identity);
            if (copied.hash != package.hash)
                reject(DiagnosticCode::HashMismatch, "Package manifest changed during copy", source.string());
            if (present(destination)) {
                const auto previous = verify(destination, identity);
                if (previous.hash != package.hash)
                    reject(DiagnosticCode::HashMismatch, "Installed manifest changed", destination.string());
                fs::remove_all(stage);
            } else {
                fs::rename(stage, destination);
            }
        } catch (...) {
            fs::remove_all(stage);
            throw;
        }
        auto& declarations = *declaration.find("plugins");
        if (const auto* previous = declarations.find(package.id)) {
            config(required(*previous, "config", "plugin"), required(package.manifest, "configContract", "package"));
        } else {
            declarations.set(package.id,
                             Value::object({{"version", package.version},
                                            {"config", required(package.manifest, "defaultConfig", "package")}}));
        }
        declarations.find(package.id)->set("version", package.version);
        Value entry = Value::object({{"version", package.version},
                                     {"source", "explicit-local-package"},
                                     {"sha256", package.hash},
                                     {"sdk", required(package.manifest, "sdk", "package")}});
        lock.find("plugins")->set(package.id, entry);
        validateDeclaration(declaration);
        commit(root, declaration, lock);
        return Result<Value>::success(std::move(entry));
    });
}

Result<void> configure(const fs::path& projectRoot, const std::string& id, const Value& configuration,
                       const SdkIdentity& identity) {
    return boundary<void>([&]() -> Result<void> {
        const auto root = project(projectRoot);
        Lock       guard(root);
        recover(root);
        directory(root / ".eve" / "plugins");
        auto       declaration = loadProject(root);
        const auto lock        = loadLock(root);
        auto&      declared    = *declaration.find("plugins");
        if (!declared.find(id)) reject(DiagnosticCode::NotFound, "Plugin is not declared", id);
        const auto& entry = required(required(lock, "plugins", "lock"), id, "lock.plugins");
        fields(entry, {"version", "source", "sha256", "sdk"}, "lock.plugins." + id);
        compatible(required(entry, "sdk", id), identity, id + ".sdk");
        const auto hash = memberText(entry, "sha256", id);
        checksum(hash, id + ".sha256");
        const auto package = verify(root / ".eve" / "plugins" / hash, identity);
        if (package.hash != hash || package.id != id || package.version != memberText(entry, "version", id) ||
            package.version != memberText(*declared.find(id), "version", id))
            reject(DiagnosticCode::HashMismatch, "Declaration, lock and package do not agree", id);
        config(configuration, required(package.manifest, "configContract", id));
        declared.find(id)->set("config", configuration);
        commit(root, declaration, lock);
        return Result<void>::success();
    });
}

Result<Value> inspect(const fs::path& projectRoot, const SdkIdentity& identity) {
    return boundary<Value>([&]() -> Result<Value> {
        const auto root = project(projectRoot);
        Lock       guard(root);
        recover(root);
        directory(root / ".eve" / "plugins");
        const auto   declaration = loadProject(root);
        const auto   lock        = loadLock(root);
        const auto&  requested   = required(declaration, "plugins", "project");
        const auto&  locked      = required(lock, "plugins", "lock");
        Value::Array reports;
        for (const auto& [id, item] : *requested.getIf<Value::Object>()) {
            const auto& entry = required(locked, id, "lock.plugins");
            fields(entry, {"version", "source", "sha256", "sdk"}, "lock.plugins." + id);
            const auto hash = memberText(entry, "sha256", "lock.plugins." + id);
            checksum(hash, "lock.plugins." + id + ".sha256");
            if (memberText(entry, "source", id) != "explicit-local-package")
                reject(DiagnosticCode::Unsupported, "Unknown package source", id);
            compatible(required(entry, "sdk", id), identity, "lock.plugins." + id + ".sdk");
            const auto location = root / ".eve" / "plugins" / hash;
            const auto package  = verify(location, identity);
            if (package.hash != hash || package.id != id || package.version != memberText(entry, "version", id) ||
                package.version != memberText(item, "version", id))
                reject(DiagnosticCode::HashMismatch, "Declaration, lock and package do not agree", id);
            config(required(item, "config", id), required(package.manifest, "configContract", id));
            reports.push_back(Value::object({{"id", id},
                                             {"version", package.version},
                                             {"state", "verified"},
                                             {"runtime", "not-initialized"},
                                             {"entry", memberText(package.manifest, "entry", id)}}));
        }
        for (const auto& [id, item] : *locked.getIf<Value::Object>()) {
            (void)item;
            if (!requested.find(id)) reject(DiagnosticCode::Conflict, "Lock has an undeclared plugin", id);
        }
        return Result<Value>::success(
            Value::object({{"schema", "eve.plugin.inspection"}, {"version", 1}, {"plugins", std::move(reports)}}));
    });
}

namespace {
Value identityValue(const SdkIdentity& identity) {
    return Value::object({{"build", identity.build},
                          {"os", identity.os},
                          {"architecture", identity.architecture},
                          {"configuration", identity.configuration}});
}
RuntimePlugin descriptor(const Package& package, const fs::path& location, const Value& configuration) {
    config(configuration, required(package.manifest, "configContract", package.id));
    RuntimePlugin result{package.id,
                         package.version,
                         package.hash,
                         location,
                         location / relative(memberText(package.manifest, "entry", package.id)),
                         configuration};
    if (const auto* runtime = package.manifest.find("runtime")) {
        if (memberText(*runtime, "kind", package.id) == "session-v1") result.kind = RuntimePlugin::Kind::Session;
    }
    if (const auto* availability = configuration.find("availability")) {
        const auto policy = text(*availability, "config.availability");
        if (policy == "optional")
            result.availability = RuntimePlugin::Availability::Optional;
        else if (policy != "required")
            reject(DiagnosticCode::InvalidArgument, "Expected required or optional", "config.availability");
    }
    return result;
}
SdkIdentity parseIdentity(const Value& value, const std::string& path) {
    fields(value, {"build", "os", "architecture", "configuration"}, path);
    return {memberText(value, "build", path), memberText(value, "os", path), memberText(value, "architecture", path),
            memberText(value, "configuration", path)};
}
}  // namespace

Result<RuntimePluginPlan> prepareRuntimePlugins(const fs::path& projectRoot, const fs::path& sdkRoot) {
    return boundary<RuntimePluginPlan>([&]() -> Result<RuntimePluginPlan> {
        const auto        root = project(projectRoot);
        RuntimePluginPlan plan;
        if (present(root / "runtime-plan.json")) {
            if (present(root / "eve-project.json") || present(root / "eve-plugins.lock"))
                reject(DiagnosticCode::Conflict, "Packaged and development plugin metadata must not coexist",
                       root.string());
            const auto runtimePlan = read(root / "runtime-plan.json");
            fields(runtimePlan, {"schema", "version", "sdk", "runtime", "runtimeSha256", "plugins"}, "runtimePlan");
            envelope(runtimePlan, "eve.plugin.runtime-plan", "runtimePlan");
            plan.sdk_              = parseIdentity(required(runtimePlan, "sdk", "runtimePlan"), "runtimePlan.sdk");
            const auto runtimeName = memberText(runtimePlan, "runtime", "runtimePlan");
            const auto runtimePath = relative(runtimeName);
            if (runtimePath.has_parent_path())
                reject(DiagnosticCode::InvalidArgument, "Runtime must be in the package root", runtimeName);
            plan.runtime_       = root / runtimePath;
            const auto expected = memberText(runtimePlan, "runtimeSha256", "runtimePlan");
            checksum(expected, "runtimePlan.runtimeSha256");
            if (fileDigest(root / runtimePath) != expected)
                reject(DiagnosticCode::HashMismatch, "Packaged runtime digest mismatch", runtimeName);
            const auto& plugins = required(runtimePlan, "plugins", "runtimePlan");
            if (!plugins.isArray() || plugins.arraySize() > 128)
                reject(DiagnosticCode::InvalidArgument, "Expected bounded plugin array", "runtimePlan.plugins");
            std::set<std::string> seen;
            if (plugins.arraySize() && !fs::is_directory(fs::symlink_status(root / "plugins")))
                reject(DiagnosticCode::InvalidArgument, "Missing or unsafe runtime plugins directory", root.string());
            for (std::size_t index = 0; index < plugins.arraySize(); ++index) {
                const auto& item = plugins.at(index);
                fields(item, {"id", "version", "sha256", "config"}, "runtimePlan.plugin");
                const auto id = memberText(item, "id", "runtimePlan.plugin");
                identifier(id, "runtimePlan.plugin.id");
                if (!seen.insert(id).second) reject(DiagnosticCode::Conflict, "Duplicate runtime plugin", id);
                const auto hash = memberText(item, "sha256", id);
                checksum(hash, id + ".sha256");
                const auto location = root / "plugins" / id / hash;
                if (!fs::is_directory(fs::symlink_status(root / "plugins" / id)))
                    reject(DiagnosticCode::InvalidArgument, "Unsafe runtime plugin directory", id);
                const auto package = verify(location, plan.sdk_);
                if (package.hash != hash || package.id != id || package.version != memberText(item, "version", id))
                    reject(DiagnosticCode::HashMismatch, "Runtime plugin identity mismatch", id);
                plan.plugins_.push_back(descriptor(package, location, required(item, "config", id)));
            }
            return Result<RuntimePluginPlan>::success(std::move(plan));
        }
        if (!present(root / "eve-project.json") && !present(root / ".eve/plugin-transaction.json"))
            return Result<RuntimePluginPlan>::success(std::move(plan));
        Lock guard(root);
        recover(root);
        const auto  declaration = loadProject(root);
        const auto  lock        = loadLock(root);
        const auto& requested   = required(declaration, "plugins", "project");
        const auto& locked      = required(lock, "plugins", "lock");
        if (!requested.getIf<Value::Object>()->empty()) {
            auto identity = readSdkIdentity(sdkRoot);
            if (!identity.ok()) return Result<RuntimePluginPlan>::failure(identity.status());
            plan.sdk_     = std::move(identity).takeValue();
            plan.runtime_ = sdkRoot / "bin" / (plan.sdk_.os == "windows" ? "eve.exe" : "eve");
            directory(root / ".eve" / "plugins");
        }
        if (requested.getIf<Value::Object>()->size() > 128)
            reject(DiagnosticCode::InvalidArgument, "Too many project plugins", "project.plugins");
        for (const auto& [id, item] : *requested.getIf<Value::Object>()) {
            const auto& entry = required(locked, id, "lock.plugins");
            fields(entry, {"version", "source", "sha256", "sdk"}, "lock.plugins." + id);
            if (memberText(entry, "source", id) != "explicit-local-package")
                reject(DiagnosticCode::Unsupported, "Unknown package source", id);
            compatible(required(entry, "sdk", id), plan.sdk_, id + ".sdk");
            const auto hash = memberText(entry, "sha256", id);
            checksum(hash, id + ".sha256");
            const auto location = root / ".eve" / "plugins" / hash;
            const auto package  = verify(location, plan.sdk_);
            if (package.hash != hash || package.id != id || package.version != memberText(entry, "version", id) ||
                package.version != memberText(item, "version", id))
                reject(DiagnosticCode::HashMismatch, "Runtime plugin identity mismatch", id);
            plan.plugins_.push_back(descriptor(package, location, required(item, "config", id)));
        }
        for (const auto& [id, item] : *locked.getIf<Value::Object>()) {
            (void)item;
            if (!requested.find(id)) reject(DiagnosticCode::Conflict, "Lock has an undeclared plugin", id);
        }
        return Result<RuntimePluginPlan>::success(std::move(plan));
    });
}

Result<void> stageRuntimePlugins(const RuntimePluginPlan& plan, const fs::path& candidate, const fs::path& runtime) {
    return boundary<void>([&]() -> Result<void> {
        if (plan.participants().empty()) return Result<void>::success();
        if (present(candidate / "runtime-plan.json") || present(candidate / "plugins"))
            reject(DiagnosticCode::Conflict, "Candidate already contains plugin runtime data", candidate.string());
        fs::create_directory(candidate / "plugins");
        Value::Array entries;
        for (const auto& plugin : plan.participants()) {
            const auto package = verify(plugin.directory, plan.sdkIdentity());
            if (package.hash != plugin.sha256 || package.id != plugin.id || package.version != plugin.version)
                reject(DiagnosticCode::HashMismatch, "Plugin changed after preparation", plugin.id);
            const auto destination = candidate / "plugins" / plugin.id / plugin.sha256;
            fs::create_directories(destination);
            for (const auto& [name, hash] : *required(package.manifest, "files", plugin.id).getIf<Value::Object>()) {
                (void)hash;
                const auto target = destination / relative(name);
                fs::create_directories(target.parent_path());
                fs::copy_file(plugin.directory / relative(name), target);
            }
            fs::copy_file(plugin.directory / "plugin.json", destination / "plugin.json");
            const auto copied = verify(destination, plan.sdkIdentity());
            if (copied.hash != plugin.sha256)
                reject(DiagnosticCode::HashMismatch, "Staged plugin manifest changed", plugin.id);
            config(plugin.configuration, required(copied.manifest, "configContract", plugin.id));
            entries.push_back(Value::object({{"id", plugin.id},
                                             {"version", plugin.version},
                                             {"sha256", plugin.sha256},
                                             {"config", plugin.configuration}}));
        }
        if (runtime.parent_path() != candidate)
            reject(DiagnosticCode::InvalidArgument, "Runtime must be in candidate root", runtime.string());
        write(candidate / "runtime-plan.json", encode(Value::object({{"schema", "eve.plugin.runtime-plan"},
                                                                     {"version", 1},
                                                                     {"sdk", identityValue(plan.sdkIdentity())},
                                                                     {"runtime", runtime.filename().generic_string()},
                                                                     {"runtimeSha256", fileDigest(runtime)},
                                                                     {"plugins", std::move(entries)}})));
        return Result<void>::success();
    });
}
}  // namespace eve::cmd::plugin
