#include "asset/EvpackRange.h"

#include "asset/EvpackCompression.h"
#include "asset/EvpackHeaderInternal.h"

#include "data/HashFunction.h"

#include <algorithm>
#include <fstream>
#include <limits>

namespace eve::asset {
namespace {

std::array<std::uint8_t, 32> sha256(std::span<const std::uint8_t> bytes) {
    data::HashFunction::Value digest{};
    data::HashFunction::getHashFunction("sha256")
        ->hash("sha256", reinterpret_cast<const char*>(bytes.data()), bytes.size(), digest);
    std::array<std::uint8_t, 32> result{};
    std::copy_n(reinterpret_cast<const std::uint8_t*>(digest.data), result.size(), result.begin());
    return result;
}

}  // namespace

Result<std::uint64_t> FileEvpackRangeSource::size() const {
    std::error_code ec;
    const auto value = std::filesystem::file_size(path_, ec);
    if (ec)
        return Result<std::uint64_t>::failure(Diagnostic::error(DiagnosticCode::NotFound,
                                                                "cannot read runtime package size: " + ec.message(),
                                                                path_.string(), {}, "asset.evpack.range"));
    return Result<std::uint64_t>::success(value);
}

Result<std::vector<std::uint8_t>> FileEvpackRangeSource::read(std::uint64_t offset,
                                                              std::uint64_t size) const {
    if (size > std::numeric_limits<std::size_t>::max() ||
        offset > static_cast<std::uint64_t>(std::numeric_limits<std::streamoff>::max()) ||
        size > static_cast<std::uint64_t>(std::numeric_limits<std::streamsize>::max()))
        return Result<std::vector<std::uint8_t>>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                                            "file range cannot be represented",
                                                                            path_.string(), {}, "asset.evpack.range"));
    std::ifstream input(path_, std::ios::binary);
    if (!input)
        return Result<std::vector<std::uint8_t>>::failure(Diagnostic::error(
            DiagnosticCode::NotFound, "cannot open runtime package", path_.string(), {}, "asset.evpack.range"));
    input.seekg(static_cast<std::streamoff>(offset));
    if (!input)
        return Result<std::vector<std::uint8_t>>::failure(Diagnostic::error(
            DiagnosticCode::Failed, "cannot seek runtime package", path_.string(), {}, "asset.evpack.range"));
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
    if (!bytes.empty()) input.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    if (!input || static_cast<std::uint64_t>(input.gcount()) != size)
        return Result<std::vector<std::uint8_t>>::failure(Diagnostic::error(
            DiagnosticCode::Failed, "runtime package range is truncated", path_.string(), {}, "asset.evpack.range"));
    return Result<std::vector<std::uint8_t>>::success(std::move(bytes));
}

Result<EvpackRangeMount> prepareEvpackRangeMount(std::shared_ptr<const EvpackRangeSource> source,
                                                  const EvpackLimits& limits,
                                                  const EvpackTrust& trust) {
    if (!source)
        return Result<EvpackRangeMount>::failure(Diagnostic::error(
            DiagnosticCode::InvalidArgument, "range source is required", {}, {}, "asset.evpack.range"));
    auto sourceSize = source->size();
    if (!sourceSize) return Result<EvpackRangeMount>::failure(sourceSize.status());
    if (sourceSize.value() < detail::kHeaderSize || sourceSize.value() > limits.maximumPackageBytes)
        return Result<EvpackRangeMount>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                                   "range source size is outside package limits", {},
                                                                   {}, "asset.evpack.range"));
    auto header = source->read(0, detail::kHeaderSize);
    if (!header) return Result<EvpackRangeMount>::failure(header.status());
    if (header.value().size() != detail::kHeaderSize)
        return Result<EvpackRangeMount>::failure(Diagnostic::error(
            DiagnosticCode::Failed, "range source returned a short header", {}, {}, "asset.evpack.range"));
    const auto plan = detail::planEvpackHeader(header.value(), sourceSize.value(), limits);
    if (!plan) return Result<EvpackRangeMount>::failure(plan.status());
    const auto metadataSize = plan.value().metadataEnd;
    if (metadataSize > std::vector<std::uint8_t>{}.max_size())
        return Result<EvpackRangeMount>::failure(Diagnostic::error(
            DiagnosticCode::InvalidArgument, "metadata size cannot be represented", {}, {}, "asset.evpack.range"));
    auto metadata = source->read(0, metadataSize);
    if (!metadata) return Result<EvpackRangeMount>::failure(metadata.status());
    if (metadata.value().size() != metadataSize)
        return Result<EvpackRangeMount>::failure(Diagnostic::error(
            DiagnosticCode::Failed, "range source returned a short metadata prefix", {}, {}, "asset.evpack.range"));
    auto index = parseEvpackMetadata(metadata.value(), sourceSize.value(), limits, trust);
    if (!index) return Result<EvpackRangeMount>::failure(index.status());
    return Result<EvpackRangeMount>::success(
        EvpackRangeMount(std::move(source), std::move(index).takeValue(), limits));
}

Result<std::vector<std::uint8_t>> EvpackRangeMount::readChunk(std::size_t index) const {
    if (index >= index_.chunks().size())
        return Result<std::vector<std::uint8_t>>::failure(Diagnostic::error(
            DiagnosticCode::InvalidArgument, "chunk index is outside the TOC", {}, {}, "asset.evpack.range"));
    const auto& chunk = index_.chunks()[index];
    if (chunk.storedSize > limits_.maximumChunkBytes)
        return Result<std::vector<std::uint8_t>>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                                            "range chunk exceeds configured budget",
                                                                            chunk.type, {}, "asset.evpack.range"));
    auto bytes = source_->read(chunk.offset, chunk.storedSize);
    if (!bytes) return Result<std::vector<std::uint8_t>>::failure(bytes.status());
    if (bytes.value().size() != chunk.storedSize)
        return Result<std::vector<std::uint8_t>>::failure(Diagnostic::error(
            DiagnosticCode::Failed, "range source returned a short chunk", chunk.type, {}, "asset.evpack.range"));
    auto decoded = decompressEvpackChunk(chunk.codec, bytes.value(), chunk.decodedSize,
                                         limits_.maximumDecodedBytes);
    if (!decoded) return Result<std::vector<std::uint8_t>>::failure(decoded.status());
    if (sha256(decoded.value()) != chunk.contentHash)
        return Result<std::vector<std::uint8_t>>::failure(Diagnostic::error(
            DiagnosticCode::HashMismatch, "range chunk hash does not match", chunk.type, {}, "asset.evpack.range"));
    return decoded;
}

}  // namespace eve::asset
