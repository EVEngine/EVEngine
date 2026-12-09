#include "common/NativePlugin.h"

#include "common/Exception.h"
#include "common/Module.h"

#include <filesystem>
#include <map>
#include <vector>

#if defined(_WIN32)
#include <windows.h>
#elif !defined(__EMSCRIPTEN__)
#include <dlfcn.h>
#include <unistd.h>
#endif

namespace eve {
namespace {
struct Image {
    void*            native     = nullptr;
    NativePluginLoad policy     = NativePluginLoad::Load;
    bool             registered = false;
};
struct Images {
    std::map<std::string, Image> current;
    std::vector<void*>           resident;
    std::uint64_t                serial   = 0;
    bool                         invoking = false;
};
Images& images() {
    static Images state;
    return state;
}
std::string identity(const std::string& path) {
    if (path.empty()) throw Exception("plugins: empty path");
    return std::filesystem::weakly_canonical(std::filesystem::absolute(path)).string();
}
Result<void> failure(DiagnosticCode code, std::string message, const std::string& path) {
    return Result<void>::failure(Diagnostic::error(code, std::move(message), path, {}, "plugins"));
}
#if !defined(__EMSCRIPTEN__)
std::filesystem::path shadowCopy(const std::filesystem::path& source) {
#if defined(_WIN32)
    const auto process = GetCurrentProcessId();
#else
    const auto process = getpid();
#endif
    for (;;) {
        const auto name = ".eve-" + std::to_string(process) + "-" + std::to_string(++images().serial) + "-" +
                          source.filename().string();
        const auto      shadow = source.parent_path() / name;
        std::error_code error;
        if (std::filesystem::copy_file(source, shadow, std::filesystem::copy_options::none, error)) return shadow;
        if (error == std::errc::file_exists) continue;
        std::filesystem::remove(shadow, error);
        throw Exception("plugins: cannot copy library '%s'", source.string().c_str());
    }
}
void* symbol(void* native, const char* name) {
#if defined(_WIN32)
    return reinterpret_cast<void*>(GetProcAddress(static_cast<HMODULE>(native), name));
#else
    return dlsym(native, name);
#endif
}
#endif
}  // namespace

Result<void> loadNativePlugin(const std::string& path, NativePluginLoad mode) {
#if defined(__EMSCRIPTEN__)
    (void)mode;
    return failure(DiagnosticCode::Unsupported, "Browser plugins require a static build adapter", path);
#else
    bool registering = false;
    bool entered     = false;
    try {
        auto& state = images();
        if (state.invoking) return failure(DiagnosticCode::Conflict, "plugin loading cannot be re-entered", path);
        const auto key   = identity(path);
        const auto found = state.current.find(key);
        if (found != state.current.end()) {
            if (!found->second.registered)
                return failure(DiagnosticCode::Conflict, "resident registration failed; restart the process", key);
            if (found->second.policy == NativePluginLoad::Resident) {
                if (mode == NativePluginLoad::Reload)
                    return failure(DiagnosticCode::Conflict, "project plugin updates require process restart", key);
                return Result<void>::success(Status::success(StatusCode::NoOp));
            }
            if (mode == NativePluginLoad::Resident)
                return failure(DiagnosticCode::Conflict, "library is already loaded as a manual plugin", key);
            if (mode == NativePluginLoad::Load) return Result<void>::success(Status::success(StatusCode::NoOp));
        } else if (mode == NativePluginLoad::Reload) {
            return failure(DiagnosticCode::NotFound, "plugin is not loaded", key);
        }
        state.resident.reserve(state.resident.size() + 1);
        auto registration = ModuleManager::beginPluginRegistration(key);
        if (!registration.ok()) return registration;
        registering      = true;
        state.invoking   = true;
        entered          = true;
        const auto image = mode == NativePluginLoad::Resident ? std::filesystem::path(key) : shadowCopy(key);
        if (mode == NativePluginLoad::Resident) state.current.emplace(key, Image{nullptr, mode, false});
#if defined(_WIN32)
        auto*      native = static_cast<void*>(LoadLibraryExW(
            image.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS));
        const auto error  = GetLastError();
        if (!native) {
            if (mode != NativePluginLoad::Resident) {
                std::error_code ignored;
                std::filesystem::remove(image, ignored);
            }
            throw Exception("plugins: LoadLibrary failed (err=%lu)", error);
        }
#else
        auto*             native = dlopen(image.c_str(), RTLD_NOW | RTLD_LOCAL);
        const std::string error  = native ? "" : dlerror();
        if (mode != NativePluginLoad::Resident) {
            std::error_code ignored;
            std::filesystem::remove(image, ignored);
        }
        if (!native) throw Exception("plugins: dlopen failed: %s", error.c_str());
#endif
        state.resident.push_back(native);
        using Initializer = int (*)();
        const auto init   = reinterpret_cast<Initializer>(symbol(native, "eve_plugin_init"));
        if (!init) throw Exception("plugins: missing eve_plugin_init");
        const auto rc = init();
        if (rc != 0) throw Exception("plugins: eve_plugin_init returned %d", rc);
        auto committed = ModuleManager::finishPluginRegistration(true);
        registering    = false;
        state.invoking = false;
        entered        = false;
        if (!committed.ok()) return committed;
        state.current[key] = {native, mode == NativePluginLoad::Resident ? mode : NativePluginLoad::Load, true};
        return Result<void>::success(Status::success(StatusCode::Applied));
    } catch (const std::exception& error) {
        if (registering) {
            auto rollback = ModuleManager::finishPluginRegistration(false);
            rollback.ignore("failed native registration preserves the previous generation");
        }
        if (entered) images().invoking = false;
        return failure(DiagnosticCode::InvalidArgument, error.what(), path);
    } catch (...) {
        if (registering) {
            auto rollback = ModuleManager::finishPluginRegistration(false);
            rollback.ignore("throwing native registration preserves the previous generation");
        }
        if (entered) images().invoking = false;
        return failure(DiagnosticCode::InvalidArgument, "plugin initializer threw", path);
    }
#endif
}

bool isNativePluginLoaded(const std::string& path) {
    try {
        const auto found = images().current.find(identity(path));
        return found != images().current.end() && found->second.registered;
    } catch (...) {
        return false;
    }
}

Result<std::unique_ptr<IPlatformPluginSession>> createNativePluginSession(const std::string& path) {
    using Outcome = Result<std::unique_ptr<IPlatformPluginSession>>;
#if defined(__EMSCRIPTEN__)
    return Outcome::failure(Diagnostic::error(DiagnosticCode::Unsupported, "Static browser adapter required", path));
#else
    try {
        auto& state = images();
        if (state.invoking)
            return Outcome::failure(
                Diagnostic::error(DiagnosticCode::Conflict, "native factory cannot re-enter loading", path));
        const auto found = state.current.find(identity(path));
        if (found == state.current.end() || !found->second.registered ||
            found->second.policy != NativePluginLoad::Resident)
            return Outcome::failure(
                Diagnostic::error(DiagnosticCode::PreconditionViolation, "Register a resident plugin first", path));
        const auto factory =
            reinterpret_cast<PlatformPluginFactory>(symbol(found->second.native, "eve_platform_plugin_v1"));
        if (!factory)
            return Outcome::failure(Diagnostic::error(DiagnosticCode::Unsupported,
                                                      "Missing eve_platform_plugin_v1 lifecycle factory", path));
        struct Invocation {
            bool& active;
            explicit Invocation(bool& flag) : active(flag) { active = true; }
            ~Invocation() { active = false; }
        } invocation(state.invoking);
        std::unique_ptr<IPlatformPluginSession> session(factory());
        if (!session)
            return Outcome::failure(
                Diagnostic::error(DiagnosticCode::Failed, "Lifecycle factory returned no session", path));
        return Outcome::success(std::move(session));
    } catch (const std::exception& error) {
        return Outcome::failure(Diagnostic::error(DiagnosticCode::Failed, error.what(), path));
    } catch (...) {
        return Outcome::failure(Diagnostic::error(DiagnosticCode::Failed, "Lifecycle factory threw", path));
    }
#endif
}
}  // namespace eve
