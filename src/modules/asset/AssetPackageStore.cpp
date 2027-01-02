#include "asset/AssetPackageStore.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <exception>
#include <fstream>
#include <limits>

#if defined(_WIN32)
#include <windows.h>
#else
#include <cerrno>
#include <fcntl.h>
#include <unistd.h>
#endif

namespace eve::asset {
namespace {

class TemporaryCleanup {
public:
    explicit TemporaryCleanup(std::filesystem::path path) : path_(std::move(path)) {}
    ~TemporaryCleanup() {
        if (!owned_) return;
        std::error_code ignored;
        std::filesystem::remove(path_, ignored);
    }

    const std::filesystem::path& path() const noexcept { return path_; }
    void                         acquire() noexcept { owned_ = true; }
    void                         release() noexcept { owned_ = false; }

private:
    std::filesystem::path path_;
    bool                  owned_ = false;
};

Result<void> writeExclusiveAndFlush(TemporaryCleanup& temporary, std::span<const std::uint8_t> bytes) {
    const auto& path = temporary.path();
#if defined(_WIN32)
    HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                              FILE_ATTRIBUTE_NORMAL | FILE_FLAG_WRITE_THROUGH, nullptr);
    if (file == INVALID_HANDLE_VALUE)
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::Failed, "cannot create temporary package",
                                                       path.string(), {}, "asset.package.store"));
    temporary.acquire();
    std::size_t cursor = 0;
    bool written = true;
    while (cursor < bytes.size()) {
        const DWORD request = static_cast<DWORD>(std::min<std::size_t>(bytes.size() - cursor, MAXDWORD));
        DWORD count = 0;
        if (!WriteFile(file, bytes.data() + cursor, request, &count, nullptr) || count != request) {
            written = false;
            break;
        }
        cursor += count;
    }
    const bool flushed = written && FlushFileBuffers(file) != 0;
    CloseHandle(file);
    if (!flushed)
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::Failed, "cannot flush temporary package",
                                                       path.string(), {}, "asset.package.store"));
#else
    const int file = ::open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
    if (file < 0)
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::Failed, "cannot create temporary package",
                                                       path.string(), {}, "asset.package.store"));
    temporary.acquire();
    std::size_t cursor = 0;
    bool written = true;
    while (cursor < bytes.size()) {
        const ssize_t count = ::write(file, bytes.data() + cursor, bytes.size() - cursor);
        if (count < 0 && errno == EINTR) continue;
        if (count <= 0) { written = false; break; }
        cursor += static_cast<std::size_t>(count);
    }
    const bool flushed = written && ::fsync(file) == 0;
    ::close(file);
    if (!flushed)
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::Failed, "cannot flush temporary package",
                                                       path.string(), {}, "asset.package.store"));
#endif
    return Result<void>::success();
}

Result<std::vector<std::uint8_t>> readBounded(const std::filesystem::path& path, std::uint64_t maximumBytes) {
    std::error_code ec;
    const auto size = std::filesystem::file_size(path, ec);
    if (ec || size > maximumBytes || size > (std::numeric_limits<std::size_t>::max)())
        return Result<std::vector<std::uint8_t>>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                                            "temporary package size is outside limits",
                                                                            path.string(), {}, "asset.package.store"));
    std::ifstream input(path, std::ios::binary);
    if (!input)
        return Result<std::vector<std::uint8_t>>::failure(Diagnostic::error(
            DiagnosticCode::Failed, "cannot reopen temporary package", path.string(), {}, "asset.package.store"));
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
    if (!bytes.empty()) input.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    if (!input || input.peek() != std::ifstream::traits_type::eof())
        return Result<std::vector<std::uint8_t>>::failure(Diagnostic::error(DiagnosticCode::Failed,
                                                                            "temporary package changed while reading",
                                                                            path.string(), {}, "asset.package.store"));
    return Result<std::vector<std::uint8_t>>::success(std::move(bytes));
}

Result<void> replaceFile(const std::filesystem::path& temporary,
                         const std::filesystem::path& destination) {
#if defined(_WIN32)
    if (!MoveFileExW(temporary.c_str(), destination.c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::Failed,
                                                       "atomic package replacement failed",
                                                       destination.string(), {}, "asset.package.store"));
#else
    std::error_code ec;
    std::filesystem::rename(temporary, destination, ec);
    if (ec)
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::Failed,
                                                       "atomic package replacement failed: " + ec.message(),
                                                       destination.string(), {}, "asset.package.store"));
#endif
    return Result<void>::success();
}

std::filesystem::path temporaryPath(const std::filesystem::path& destination) {
    static std::atomic<std::uint64_t> sequence{0};
#if defined(_WIN32)
    const auto process = static_cast<std::uint64_t>(GetCurrentProcessId());
#else
    const auto process = static_cast<std::uint64_t>(::getpid());
#endif
    std::filesystem::path filename(".");
    filename += destination.filename();
    filename +=
        ".tmp." + std::to_string(process) + "." + std::to_string(sequence.fetch_add(1, std::memory_order_relaxed) + 1);
    return destination.parent_path() / filename;
}

Result<void> verifyFileIdentity(const std::filesystem::path& path, std::span<const std::uint8_t> expected) {
    std::ifstream                       input(path, std::ios::binary);
    std::array<std::uint8_t, 16 * 1024> buffer;
    while (input && !expected.empty()) {
        const auto count = (std::min)(buffer.size(), expected.size());
        if (!input.read(reinterpret_cast<char*>(buffer.data()), static_cast<std::streamsize>(count)) ||
            !std::ranges::equal(std::span(buffer).first(count), expected.first(count)))
            break;
        expected = expected.subspan(count);
    }
    if (!input || !expected.empty() || input.peek() != std::ifstream::traits_type::eof() || input.bad())
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::Conflict,
                                                       "temporary package bytes changed before replacement",
                                                       path.string(), {}, "asset.package.store"));
    return Result<void>::success();
}

template <class MakeReceipt>
Result<PackagePublishReceipt> publishVerified(const std::filesystem::path&  destination,
                                              std::span<const std::uint8_t> bytes, std::uint64_t maximumBytes,
                                              const AtomicAssetPackageStore::BeforeReplace& gate,
                                              MakeReceipt                                   makeReceipt) {
    std::error_code ec;
    if (!destination.parent_path().empty()) std::filesystem::create_directories(destination.parent_path(), ec);
    if (ec)
        return Result<PackagePublishReceipt>::failure(
            Diagnostic::error(DiagnosticCode::Failed, ec.message(), destination.string(), {}, "asset.package.store"));

    TemporaryCleanup temporary(temporaryPath(destination));
    auto             written = writeExclusiveAndFlush(temporary, bytes);
    if (!written) return Result<PackagePublishReceipt>::failure(written.status());
    auto reopened = readBounded(temporary.path(), maximumBytes);
    if (!reopened) return Result<PackagePublishReceipt>::failure(reopened.status());
    if (!std::ranges::equal(bytes, reopened.value()))
        return Result<PackagePublishReceipt>::failure(
            Diagnostic::error(DiagnosticCode::Conflict, "reopened package differs from the admitted bytes",
                              temporary.path().string(), {}, "asset.package.store"));

    auto receipt = makeReceipt(reopened.value());
    if (!receipt) return receipt;
    if (gate) {
        try {
            if (gate(temporary.path(), destination) == PackagePublishGateDecision::Reject)
                return Result<PackagePublishReceipt>::failure(
                    Diagnostic::error(DiagnosticCode::Cancelled, "package replacement rejected before commit",
                                      destination.string(), {}, "asset.package.store"));
        } catch (const std::exception& error) {
            return Result<PackagePublishReceipt>::failure(Diagnostic::error(
                DiagnosticCode::CallbackFailure, error.what(), destination.string(), {}, "asset.package.store"));
        } catch (...) {
            return Result<PackagePublishReceipt>::failure(
                Diagnostic::error(DiagnosticCode::CallbackFailure, "package replacement gate threw",
                                  destination.string(), {}, "asset.package.store"));
        }
        auto unchanged = verifyFileIdentity(temporary.path(), reopened.value());
        if (!unchanged) return Result<PackagePublishReceipt>::failure(unchanged.status());
    }
    auto replaced = replaceFile(temporary.path(), destination);
    if (!replaced) return Result<PackagePublishReceipt>::failure(replaced.status());
    temporary.release();
    return receipt;
}

}  // namespace

AtomicAssetPackageStore::AtomicAssetPackageStore(BeforeReplace beforeReplace)
    : beforeReplace_(std::move(beforeReplace)) {}

Result<PackagePublishReceipt> AtomicAssetPackageStore::publishEva(
    const std::filesystem::path& destination, const EvaManifest& manifest,
    std::vector<EvaArchiveEntry> entries, const EvaArchiveLimits& limits) {
    if (destination.empty() || destination.filename().empty())
        return Result<PackagePublishReceipt>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "package destination is empty", destination.string(), {},
                              "asset.package.store"));
    auto built = buildEvaArchive(manifest, std::move(entries), limits);
    if (!built) return Result<PackagePublishReceipt>::failure(built.status());
    return publishVerified(destination, built.value(), limits.maximumArchiveBytes, beforeReplace_,
                           [&destination, &limits](std::span<const std::uint8_t> reopened) {
                               auto verified = parseEvaArchive(reopened, limits);
                               if (!verified) return Result<PackagePublishReceipt>::failure(verified.status());
                               return Result<PackagePublishReceipt>::success(
                                   {destination, verified.value().manifest.packageId, std::nullopt, reopened.size()});
                           });
}

Result<PackagePublishReceipt> AtomicAssetPackageStore::publishEvpack(
    const std::filesystem::path& destination, std::span<const std::uint8_t> bytes,
    const EvpackLimits& limits, const EvpackTrust& trust) {
    if (destination.empty() || destination.filename().empty())
        return Result<PackagePublishReceipt>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "package destination is empty", destination.string(), {},
                              "asset.package.store"));
    auto admitted = parseEvpack(bytes, limits, trust);
    if (!admitted) return Result<PackagePublishReceipt>::failure(admitted.status());
    return publishVerified(
        destination, bytes, limits.maximumPackageBytes, beforeReplace_,
        [&destination, &admitted](std::span<const std::uint8_t> reopened) {
            return Result<PackagePublishReceipt>::success(
                {destination, admitted.value().packageId(), admitted.value().buildId(), reopened.size()});
        });
}

}  // namespace eve::asset
