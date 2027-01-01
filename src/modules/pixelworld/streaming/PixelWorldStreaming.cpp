#include "pixelworld/streaming/PixelWorldStreaming.h"
#include <algorithm>
#include <limits>
#include <string>
#include <vector>
#include "pixelworld/streaming/PixelWorldTransport.h"

// PixelWorldStreaming.cpp
namespace eve::pixelworld_streaming {
namespace {

using Coord = std::pair<int, int>;

Coord coord(const eve::pixelworld::PixelChunkSnapshot& chunk) { return {chunk.y, chunk.x}; }

bool contains(eve::pixelworld::PixelChunkRegion region, Coord value) noexcept {
    const auto [y, x] = value;
    return x >= region.minX && x <= region.maxX && y >= region.minY && y <= region.maxY;
}

}  // namespace

eve::Result<PixelChunkStreamUpdate> PixelChunkStreamCursor::capture(const eve::pixelworld::PixelWorld& source,
                                                                    eve::pixelworld::PixelChunkRegion  interest) {
    auto all = source.snapshotChunksInRegion(interest, 0);
    if (!all) return eve::Result<PixelChunkStreamUpdate>::failure(all.status());

    const auto                                       link       = source.worldLink();
    const bool                                       fullResync = source_.world == 0 || source_ != link;
    std::set<Coord>                                  nextKnown;
    std::set<Coord>                                  emitted;
    std::vector<eve::pixelworld::PixelChunkSnapshot> output;
    output.reserve(all.value().size() + known_.size());
    PixelChunkStreamUpdate update;
    update.fullResync = fullResync;

    for (const auto& chunk : all.value()) {
        const Coord key = coord(chunk);
        if (chunk.removed) {
            if (fullResync || known_.contains(key)) {
                output.push_back(chunk);
                emitted.insert(key);
            }
            continue;
        }
        nextKnown.insert(key);
        if (fullResync || !known_.contains(key) || chunk.revision > revision_) {
            output.push_back(chunk);
            emitted.insert(key);
            if (!known_.contains(key)) ++update.chunksEntered;
        }
    }

    for (const Coord& key : known_) {
        if (nextKnown.contains(key) || emitted.contains(key)) continue;
        ++update.chunksEvicted;
        if (fullResync || contains(interest, key)) continue;
        const auto [y, x] = key;
        output.push_back({x, y, source.revision(), true, {}});
    }
    std::sort(output.begin(), output.end(),
              [](const auto& left, const auto& right) { return coord(left) < coord(right); });

    update.batch.catalogFingerprint     = source.materialCatalogFingerprint();
    update.batch.sourceSeed             = source.seed();
    update.batch.sourceRevision         = source.revision();
    update.batch.sourceTick             = eve::SimulationTick(source.tickValue());
    update.batch.sourceLastEditSequence = source.lastEditSequence();
    update.batch.fullResync             = fullResync;
    update.batch.chunks                 = std::move(output);

    source_   = link;
    revision_ = source.revision();
    known_    = std::move(nextKnown);
    return eve::Result<PixelChunkStreamUpdate>::success(std::move(update));
}

void PixelChunkStreamCursor::reset() noexcept {
    source_   = {};
    revision_ = 0;
    known_.clear();
}

}  // namespace eve::pixelworld_streaming

// PixelWorldTransport.cpp
namespace eve::pixelworld_streaming {
namespace {

bool valid(PixelChunkTransportConfig config) {
    return config.maximumInFlightTransfers > 0 && config.maximumInFlightTransfers <= 1024 &&
           config.maximumChunksPerPart > 0 && config.maximumChunksPerPart <= 1024 &&
           config.maximumPartsPerTransfer > 0 && config.maximumPartsPerTransfer <= 65'536 &&
           config.maximumBufferedTransfers > 0 && config.maximumBufferedTransfers <= 1024;
}

bool sameMetadata(const PixelChunkTransferPart& left, const PixelChunkTransferPart& right) {
    return left.streamId == right.streamId && left.transferId == right.transferId &&
           left.partCount == right.partCount && left.interest == right.interest &&
           left.batch.catalogFingerprint == right.batch.catalogFingerprint &&
           left.batch.sourceSeed == right.batch.sourceSeed && left.batch.sourceRevision == right.batch.sourceRevision &&
           left.batch.sourceTick == right.batch.sourceTick &&
           left.batch.sourceLastEditSequence == right.batch.sourceLastEditSequence &&
           left.batch.fullResync == right.batch.fullResync;
}

}  // namespace

ReliablePixelChunkSender::ReliablePixelChunkSender(std::uint64_t streamId, PixelChunkTransportConfig config)
    : streamId_(streamId), config_(config) {}

eve::Result<ReliablePixelChunkSender> ReliablePixelChunkSender::create(std::uint64_t             streamId,
                                                                       PixelChunkTransportConfig config) {
    if (streamId == 0 || !valid(config))
        return eve::Result<ReliablePixelChunkSender>::failure(
            eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument, "stream id or transport policy is invalid",
                                   "config", {}, "pixelworld.reliable-transport"));
    return eve::Result<ReliablePixelChunkSender>::success(ReliablePixelChunkSender(streamId, config));
}

eve::Result<std::vector<PixelChunkTransferPart>> ReliablePixelChunkSender::capture(
    const eve::pixelworld::PixelWorld& source, eve::pixelworld::PixelChunkRegion interest) {
    if (inFlight_.size() >= config_.maximumInFlightTransfers)
        return eve::Result<std::vector<PixelChunkTransferPart>>::failure(
            eve::Diagnostic::error(eve::DiagnosticCode::PreconditionViolation, "reliable send window is full",
                                   "maximumInFlightTransfers", {}, "pixelworld.reliable-transport"));
    if (nextTransferId_ == std::numeric_limits<std::uint64_t>::max())
        return eve::Result<std::vector<PixelChunkTransferPart>>::failure(
            eve::Diagnostic::error(eve::DiagnosticCode::PreconditionViolation, "transfer id space is exhausted",
                                   "transferId", {}, "pixelworld.reliable-transport"));
    auto candidateCursor = cursor_;
    auto captured        = candidateCursor.capture(source, interest);
    if (!captured.ok()) return eve::Result<std::vector<PixelChunkTransferPart>>::failure(captured.status());
    auto update = std::move(captured).takeValue();
    if (captured_ && !update.fullResync && update.batch.chunks.empty() &&
        update.batch.sourceRevision == lastEnqueuedRevision_) {
        cursor_ = std::move(candidateCursor);
        return eve::Result<std::vector<PixelChunkTransferPart>>::success({});
    }

    const std::size_t chunkCount = update.batch.chunks.size();
    const std::size_t partCount =
        std::max<std::size_t>(1, (chunkCount + config_.maximumChunksPerPart - 1) / config_.maximumChunksPerPart);
    if (partCount > config_.maximumPartsPerTransfer)
        return eve::Result<std::vector<PixelChunkTransferPart>>::failure(
            eve::Diagnostic::error(eve::DiagnosticCode::PreconditionViolation, "captured update exceeds part budget",
                                   "maximumPartsPerTransfer", {}, "pixelworld.reliable-transport"));
    std::vector<PixelChunkTransferPart> parts;
    parts.reserve(partCount);
    for (std::size_t index = 0; index < partCount; ++index) {
        PixelChunkTransferPart part;
        part.streamId                     = streamId_;
        part.transferId                   = nextTransferId_;
        part.partIndex                    = std::uint32_t(index);
        part.partCount                    = std::uint32_t(partCount);
        part.interest                     = interest;
        part.batch.catalogFingerprint     = update.batch.catalogFingerprint;
        part.batch.sourceSeed             = update.batch.sourceSeed;
        part.batch.sourceRevision         = update.batch.sourceRevision;
        part.batch.sourceTick             = update.batch.sourceTick;
        part.batch.sourceLastEditSequence = update.batch.sourceLastEditSequence;
        part.batch.fullResync             = update.batch.fullResync;
        const std::size_t begin           = index * config_.maximumChunksPerPart;
        const std::size_t end             = std::min(chunkCount, begin + config_.maximumChunksPerPart);
        if (begin < end)
            part.batch.chunks.assign(update.batch.chunks.begin() + std::ptrdiff_t(begin),
                                     update.batch.chunks.begin() + std::ptrdiff_t(end));
        parts.push_back(std::move(part));
    }
    inFlight_.emplace(nextTransferId_, parts);
    cursor_ = std::move(candidateCursor);
    ++nextTransferId_;
    captured_             = true;
    lastEnqueuedRevision_ = update.batch.sourceRevision;
    return eve::Result<std::vector<PixelChunkTransferPart>>::success(std::move(parts));
}

std::vector<PixelChunkTransferPart> ReliablePixelChunkSender::pendingParts() const {
    std::vector<PixelChunkTransferPart> result;
    for (const auto& [transfer, parts] : inFlight_) {
        (void)transfer;
        result.insert(result.end(), parts.begin(), parts.end());
    }
    return result;
}

eve::Result<PixelChunkAckReceipt> ReliablePixelChunkSender::acknowledge(PixelChunkTransferAck ack) {
    if (ack.streamId != streamId_)
        return eve::Result<PixelChunkAckReceipt>::failure(
            eve::Diagnostic::error(eve::DiagnosticCode::Conflict, "ACK belongs to another stream", "streamId", {},
                                   "pixelworld.reliable-transport"));
    if (ack.acknowledgedThrough <= acknowledgedThrough_)
        return eve::Result<PixelChunkAckReceipt>::success({0, 0, acknowledgedThrough_});
    if (ack.acknowledgedThrough >= nextTransferId_)
        return eve::Result<PixelChunkAckReceipt>::failure(
            eve::Diagnostic::error(eve::DiagnosticCode::Conflict, "ACK advances beyond the sent window",
                                   "acknowledgedThrough", {}, "pixelworld.reliable-transport"));
    const auto acknowledged = inFlight_.find(ack.acknowledgedThrough);
    if (acknowledged == inFlight_.end() || acknowledged->second.empty() ||
        acknowledged->second.front().batch.sourceRevision != ack.appliedRevision)
        return eve::Result<PixelChunkAckReceipt>::failure(
            eve::Diagnostic::error(eve::DiagnosticCode::Conflict, "ACK revision does not match the transfer",
                                   "appliedRevision", {}, "pixelworld.reliable-transport"));
    PixelChunkAckReceipt receipt;
    for (auto iterator = inFlight_.begin();
         iterator != inFlight_.end() && iterator->first <= ack.acknowledgedThrough;) {
        for (const auto& part : iterator->second)
            receipt.tombstonesReleased += std::uint32_t(std::count_if(
                part.batch.chunks.begin(), part.batch.chunks.end(), [](const auto& chunk) { return chunk.removed; }));
        iterator = inFlight_.erase(iterator);
        ++receipt.transfersReleased;
    }
    acknowledgedThrough_        = ack.acknowledgedThrough;
    receipt.acknowledgedThrough = acknowledgedThrough_;
    return eve::Result<PixelChunkAckReceipt>::success(receipt);
}

std::size_t ReliablePixelChunkSender::inFlightTransferCount() const noexcept { return inFlight_.size(); }

std::size_t ReliablePixelChunkSender::retainedTombstoneCount() const noexcept {
    std::size_t count = 0;
    for (const auto& [transfer, parts] : inFlight_) {
        (void)transfer;
        for (const auto& part : parts)
            count += std::count_if(part.batch.chunks.begin(), part.batch.chunks.end(),
                                   [](const auto& chunk) { return chunk.removed; });
    }
    return count;
}

ReliablePixelChunkReceiver::ReliablePixelChunkReceiver(std::uint64_t streamId, PixelChunkTransportConfig config)
    : streamId_(streamId), config_(config) {}

eve::Result<ReliablePixelChunkReceiver> ReliablePixelChunkReceiver::create(std::uint64_t             streamId,
                                                                           PixelChunkTransportConfig config) {
    if (streamId == 0 || !valid(config))
        return eve::Result<ReliablePixelChunkReceiver>::failure(
            eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument, "stream id or transport policy is invalid",
                                   "config", {}, "pixelworld.reliable-transport"));
    return eve::Result<ReliablePixelChunkReceiver>::success(ReliablePixelChunkReceiver(streamId, config));
}

eve::Result<PixelChunkReceiveReceipt> ReliablePixelChunkReceiver::receive(PixelChunkTransferPart       part,
                                                                          eve::pixelworld::PixelWorld& replica) {
    if (part.streamId != streamId_ || part.transferId == 0 ||
        part.transferId == std::numeric_limits<std::uint64_t>::max() || part.partCount == 0 ||
        part.partCount > config_.maximumPartsPerTransfer || part.partIndex >= part.partCount ||
        part.batch.chunks.size() > config_.maximumChunksPerPart)
        return eve::Result<PixelChunkReceiveReceipt>::failure(
            eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument, "transfer part metadata exceeds policy",
                                   "part", {}, "pixelworld.reliable-transport"));
    PixelChunkReceiveReceipt receipt;
    if (part.transferId < expectedTransferId_) {
        receipt.duplicate     = true;
        receipt.ack           = {streamId_, expectedTransferId_ - 1, replica.revision()};
        receipt.partsBuffered = std::uint32_t(bufferedPartCount());
        return eve::Result<PixelChunkReceiveReceipt>::success(receipt);
    }
    if (part.transferId - expectedTransferId_ >= config_.maximumBufferedTransfers)
        return eve::Result<PixelChunkReceiveReceipt>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::PreconditionViolation, "transfer id lies outside the receive window", "transferId", {},
            "pixelworld.reliable-transport"));
    auto found = buffered_.find(part.transferId);
    if (found == buffered_.end()) {
        Assembly assembly;
        assembly.partCount = part.partCount;
        assembly.parts.resize(part.partCount);
        found = buffered_.emplace(part.transferId, std::move(assembly)).first;
    }
    Assembly& assembly = found->second;
    if (assembly.partCount != part.partCount)
        return eve::Result<PixelChunkReceiveReceipt>::failure(
            eve::Diagnostic::error(eve::DiagnosticCode::Conflict, "transfer part count changed", "partCount", {},
                                   "pixelworld.reliable-transport"));
    auto& slot = assembly.parts[part.partIndex];
    if (slot) {
        if (*slot != part)
            return eve::Result<PixelChunkReceiveReceipt>::failure(
                eve::Diagnostic::error(eve::DiagnosticCode::Conflict, "duplicate part payload conflicts", "part", {},
                                       "pixelworld.reliable-transport"));
        receipt.duplicate = true;
    } else {
        slot = std::make_unique<PixelChunkTransferPart>(std::move(part));
    }

    auto rejectTransfer = [&](eve::Status status) {
        buffered_.erase(expectedTransferId_);
        if (receipt.transfersApplied == 0) return eve::Result<PixelChunkReceiveReceipt>::failure(std::move(status));
        auto warning = eve::Diagnostic::warning(
            eve::DiagnosticCode::Conflict,
            "Transfer " + std::to_string(expectedTransferId_) + " was rejected: " + status.describe(), "transferId", {},
            "pixelworld.reliable-transport");
        receipt.ack           = {streamId_, expectedTransferId_ - 1, replica.revision()};
        receipt.partsBuffered = std::uint32_t(bufferedPartCount());
        return eve::Result<PixelChunkReceiveReceipt>::success(
            receipt, eve::Status(eve::StatusCode::Applied, {std::move(warning)}));
    };
    while (true) {
        auto next = buffered_.find(expectedTransferId_);
        if (next == buffered_.end()) break;
        const bool complete = std::all_of(next->second.parts.begin(), next->second.parts.end(),
                                          [](const auto& value) { return bool(value); });
        if (!complete) break;
        const PixelChunkTransferPart&    first    = *next->second.parts.front();
        eve::pixelworld::PixelChunkBatch combined = first.batch;
        combined.chunks.clear();
        for (const auto& value : next->second.parts) {
            if (!sameMetadata(first, *value))
                return rejectTransfer(eve::Status::failure(eve::Diagnostic::error(
                    eve::DiagnosticCode::Conflict, "transfer parts disagree on authority metadata", "part.batch", {},
                    "pixelworld.reliable-transport")));
            combined.chunks.insert(combined.chunks.end(), value->batch.chunks.begin(), value->batch.chunks.end());
        }
        auto applied = replica.applyChunkBatch(combined, replica.revision());
        if (!applied.ok()) return rejectTransfer(applied.status());
        buffered_.erase(next);
        ++expectedTransferId_;
        ++receipt.transfersApplied;
    }
    receipt.ack           = {streamId_, expectedTransferId_ - 1, replica.revision()};
    receipt.partsBuffered = std::uint32_t(bufferedPartCount());
    return eve::Result<PixelChunkReceiveReceipt>::success(receipt);
}

std::size_t ReliablePixelChunkReceiver::bufferedPartCount() const noexcept {
    std::size_t count = 0;
    for (const auto& [transfer, assembly] : buffered_) {
        (void)transfer;
        count +=
            std::count_if(assembly.parts.begin(), assembly.parts.end(), [](const auto& value) { return bool(value); });
    }
    return count;
}

}  // namespace eve::pixelworld_streaming
