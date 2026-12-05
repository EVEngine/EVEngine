#pragma once

#include "common/Export.h"
#include "common/Result.h"
#include "common/Value.h"

#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace eve::cmd::plugin {

/** @brief Exact SDK compatibility tuple; obtained from the target SDK, never inferred from a package. */
struct SdkIdentity {
    std::string build;
    std::string os;
    std::string architecture;
    std::string configuration;
};

/** @brief Read and validate a target SDK's plugin identity without executing its runtime.
 * @param sdkRoot SDK directory, borrowed for the call.
 * @return An owning identity or a structured file/schema failure.
 * @thread Calling tool thread; does not invoke callbacks.
 * @cost Reads one small metadata file per target selection.
 */
[[nodiscard]] EVENGINE_API_FOUNDATION Result<SdkIdentity> readSdkIdentity(const std::filesystem::path& sdkRoot);

/** @brief Validate a project declaration without loading native code.
 * @param declaration Owning JSON tree borrowed only during validation.
 * @return Success or a diagnostic with the failing field path; input is never mutated.
 * @thread Calling tool thread; reentrant and callback-free.
 */
[[nodiscard]] EVENGINE_API_FOUNDATION Result<void> validateProject(const Value& declaration);

/** @brief Validated native runtime participant, owning configuration and installation paths. */
struct RuntimePlugin {
    std::string           id;
    std::string           version;
    std::string           sha256;
    std::filesystem::path directory;
    std::filesystem::path entry;
    Value                 configuration;
    enum class Kind { Registration, Session } kind              = Kind::Registration;
    enum class Availability { Required, Optional } availability = Availability::Required;
};
/** @brief Owning verified plan; only the package validator can construct it.
 * @ownership Owns paths/configuration; returned views are borrowed and cannot outlive a move or destruction.
 * @thread Immutable after validation; no callbacks or hidden SDK work in accessors.
 */
class RuntimePluginPlan {
public:
    RuntimePluginPlan(const RuntimePluginPlan&)                = delete;
    RuntimePluginPlan& operator=(const RuntimePluginPlan&)     = delete;
    RuntimePluginPlan(RuntimePluginPlan&&) noexcept            = default;
    RuntimePluginPlan& operator=(RuntimePluginPlan&&) noexcept = default;
    /** @brief Release the owning metadata; no native library has been loaded by this value. */
    ~RuntimePluginPlan() = default;
    /** @brief Borrow immutable participants, valid until this plan is moved or destroyed. */
    [[nodiscard]] std::span<const RuntimePlugin> participants() const noexcept { return plugins_; }
    /** @brief Borrow the exact SDK identity, valid until this plan is moved or destroyed. */
    [[nodiscard]] const SdkIdentity& sdkIdentity() const noexcept { return sdk_; }
    /** @brief Borrow the expected executable path, valid until this plan is moved or destroyed. */
    [[nodiscard]] const std::filesystem::path& hostRuntime() const noexcept { return runtime_; }

private:
    RuntimePluginPlan() = default;
    friend EVENGINE_API_FOUNDATION Result<RuntimePluginPlan> prepareRuntimePlugins(const std::filesystem::path&,
                                                                                   const std::filesystem::path&);
    SdkIdentity                                              sdk_;
    std::filesystem::path                                    runtime_;
    std::vector<RuntimePlugin>                               plugins_;
};

/** @brief Verify all selected project plugins before any native code executes.
 * @param projectRoot Explicit game directory, containing a project/lock or a packaged runtime plan.
 * @param sdkRoot Target SDK; only read for a nonempty development project (packaged plans carry identity).
 * @return Owning plan, or a structured schema/compatibility/integrity failure; no native code is loaded.
 * @thread Main/tool thread; project metadata recovery is serialized under its file lock.
 * @cost Reads metadata and hashes every selected native package once per startup or package operation.
 */
[[nodiscard]] EVENGINE_API_FOUNDATION Result<RuntimePluginPlan> prepareRuntimePlugins(
    const std::filesystem::path& projectRoot, const std::filesystem::path& sdkRoot);

/** @brief Copy verified project plugins and emit a player runtime plan into a package candidate.
 * @param plan Previously verified owning plan; package sources are verified again while copying.
 * @param candidate Existing unpublished package directory; no destination replacement is performed here.
 * @param runtime Copied candidate executable whose digest binds the plan to its exact host.
 * @return Success or a structured failure; caller discards the entire candidate on failure.
 * @thread Calling package tool thread; does not load code or initialize platform services.
 * @cost Copies and hashes all selected native package files once per game export.
 */
[[nodiscard]] EVENGINE_API_FOUNDATION Result<void> stageRuntimePlugins(const RuntimePluginPlan&     plan,
                                                                       const std::filesystem::path& candidate,
                                                                       const std::filesystem::path& runtime);

/** @brief Install an explicitly supplied unpacked plugin package into a project.
 * @param projectRoot Existing game directory; no ancestor search is performed.
 * @param packageRoot Explicitly trusted package directory; links and undeclared files are rejected.
 * @param identity Exact target SDK tuple.
 * @return The committed lock entry; failure preserves the previous project/lock pair.
 * @ownership Copies package files and metadata; retains no input references.
 * @thread Calling tool thread; acquires a nonblocking project file lock, invokes no plugin code.
 * @cost Reads and hashes the package twice and copies its files once per explicit install.
 */
[[nodiscard]] EVENGINE_API_FOUNDATION Result<Value> install(const std::filesystem::path& projectRoot,
                                                            const std::filesystem::path& packageRoot,
                                                            const SdkIdentity&           identity);

/** @brief Replace one installed plugin's configuration after validation against its package contract.
 * @param projectRoot Existing project directory.
 * @param id Declared plugin id, copied only during this call.
 * @param configuration Complete owning configuration tree, borrowed during validation.
 * @param identity Exact target SDK identity.
 * @return Success after the project/lock transaction commits; failure preserves both files.
 * @thread Calling tool thread; holds the project file lock and invokes no plugin code.
 * @cost Reads and hashes the selected installed package once per explicit edit.
 */
[[nodiscard]] EVENGINE_API_FOUNDATION Result<void> configure(const std::filesystem::path& projectRoot,
                                                             const std::string& id, const Value& configuration,
                                                             const SdkIdentity& identity);

/** @brief Inspect locked packages and their configuration without initializing any external service.
 * @param projectRoot Existing game directory; a legacy game without a declaration reports no plugins.
 * @param identity Exact target SDK tuple to inspect.
 * @return An owning report or a structured failure; never silently repairs or downloads files.
 * @thread Calling tool thread; serializes with installs and recovers interrupted metadata transactions.
 * @cost Reads metadata and hashes every selected package file once per explicit inspection.
 */
[[nodiscard]] EVENGINE_API_FOUNDATION Result<Value> inspect(const std::filesystem::path& projectRoot,
                                                            const SdkIdentity&           identity);

}  // namespace eve::cmd::plugin
