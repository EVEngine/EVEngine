#pragma once

#include "common/Result.h"

#include <filesystem>
#include <iostream>
#include <type_traits>

namespace eve::cmd::sdk::detail {

/** @brief Own an already acquired SDK workspace; failed rollback retains its previous installation for recovery. */
class SdkInstallWorkspace {
public:
    /** @brief Take cleanup responsibility only after exclusive create_directory succeeds. */
    explicit SdkInstallWorkspace(std::filesystem::path directory) : directory_(std::move(directory)) {}
    SdkInstallWorkspace(const SdkInstallWorkspace&)            = delete;
    SdkInstallWorkspace& operator=(const SdkInstallWorkspace&) = delete;
    /** @brief Permit cleanup of the obsolete previous SDK after successful publication. */
    void markPublished() noexcept { published_ = true; }
    /** @brief Release temporary files, retaining recovery evidence when publication was not completed. */
    ~SdkInstallWorkspace() {
        std::error_code error;
        if (!published_) {
            const bool retained = std::filesystem::exists(directory_ / "previous", error);
            if (retained || error) {
                std::cerr << "eve get: SDK recovery workspace retained at " << directory_ << '\n';
                return;
            }
        }
        std::filesystem::remove_all(directory_, error);
        if (error)
            std::cerr << "eve get: cannot remove SDK workspace " << directory_ << ": " << error.message() << '\n';
    }

private:
    std::filesystem::path directory_;
    bool                  published_ = false;
};

/** @brief Perform one filesystem rename without throwing; used by the SDK publication transaction. */
[[nodiscard]] inline std::error_code renameSdkDirectory(const std::filesystem::path& from,
                                                        const std::filesystem::path& to) noexcept {
    std::error_code error;
    std::filesystem::rename(from, to, error);
    return error;
}

/**
 * @brief Publish a fully prepared SDK on the destination filesystem, restoring its predecessor on failure.
 * @param candidate Validated directory owned by the caller's exclusively acquired install workspace.
 * @param destination Installed SDK directory; its parent is on the candidate filesystem.
 * @param previous Unoccupied recovery path inside the caller's workspace.
 * @param rename Nonthrowing rename operation; injection is limited to this internal transaction boundary.
 * @return Applied after publication, or a diagnostic identifying the failed operation and any retained recovery path.
 * @ownership The caller retains its workspace if previous still exists after a failed publication.
 * @thread The caller must hold the SDK install lock. External readers/writers must be quiescent.
 * @note The two renames have a brief absent-destination interval; this is not a crash-atomic transaction.
 */
template <class Rename>
[[nodiscard]] Result<void> publishSdkDirectory(const std::filesystem::path& candidate,
                                               const std::filesystem::path& destination,
                                               const std::filesystem::path& previous, Rename&& rename) {
    namespace fs = std::filesystem;
    static_assert(std::is_nothrow_invocable_r_v<std::error_code, Rename, const fs::path&, const fs::path&>);
    const auto failed = [&](std::string message, const fs::path& path) {
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::Failed, std::move(message), path.string(), {}, "cmdline.sdk"));
    };
    std::error_code error;
    const bool      hadPrevious = fs::exists(destination, error);
    if (error) return failed("cannot inspect installed SDK: " + error.message(), destination);
    if (hadPrevious) {
        error = rename(destination, previous);
        if (error) return failed("cannot retain installed SDK before publication: " + error.message(), destination);
    }
    error = rename(candidate, destination);
    if (!error) return Result<void>::success(Status::success(StatusCode::Applied));
    if (hadPrevious) {
        const auto restoreError = rename(previous, destination);
        if (restoreError)
            return failed("SDK publication failed: " + error.message() + "; restoration failed: " +
                              restoreError.message() + "; previous SDK retained at " + previous.string(),
                          previous);
    }
    return failed("SDK publication failed; previous installation unchanged: " + error.message(), destination);
}

}  // namespace eve::cmd::sdk::detail
