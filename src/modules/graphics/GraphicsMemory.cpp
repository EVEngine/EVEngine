#include <limits>
#include "common/Exception.h"
#include "common/Value.h"
#include "graphics/Graphics.h"

namespace eve::graphics {
GraphicsMemoryStats Graphics::getMemoryStats() const { return memoryStats_; }

Result<std::string> Graphics::getMemoryStatsJson() const {
    try {
        const auto stats   = getMemoryStats();
        const auto integer = [](std::uint64_t value) -> Value {
            if (value > std::uint64_t(std::numeric_limits<std::int64_t>::max()))
                throw eve::Exception("graphics memory counter exceeds snapshot int64 range");
            return Value(std::int64_t(value));
        };
        Value::Array heaps;
        for (std::uint32_t index = 0; index < stats.heapCount; ++index) {
            const auto& heap = stats.heaps[index];
            heaps.emplace_back(Value::Object{{"allocationBytes", integer(heap.allocationBytes)},
                                             {"blockBytes", integer(heap.blockBytes)},
                                             {"usageBytes", integer(heap.usageBytes)},
                                             {"budgetBytes", integer(heap.budgetBytes)}});
        }
        Value snapshot(Value::Object{
            {"schema", "eve.memory-snapshot"},
            {"version", 1},
            {"unit", "bytes"},
            {"scope", "graphics-upload-and-gbuffer"},
            {"backend", getBackendName()},
            {"fileDecodeBytes", integer(stats.fileDecodeBytes)},
            {"fileDecodePeakBytes", integer(stats.fileDecodePeakBytes)},
            {"uploadedFileCount", integer(stats.uploadedFileCount)},
            {"fileDecodeAsyncJobs", integer(stats.fileDecodeAsyncJobs)},
            {"fileDecodeInlineJobs", integer(stats.fileDecodeInlineJobs)},
            {"uploadCountersAvailable", stats.uploadCountersAvailable},
            {"gbufferCountersAvailable", stats.gbufferCountersAvailable},
            {"uploadStagingPeakBytes", stats.uploadCountersAvailable ? integer(stats.uploadStagingPeakBytes) : Value{}},
            {"uploadBytes", stats.uploadCountersAvailable ? integer(stats.uploadBytes) : Value{}},
            {"uploadBatches", stats.uploadCountersAvailable ? integer(stats.uploadBatches) : Value{}},
            {"gbufferBytes", stats.gbufferCountersAvailable ? integer(stats.gbufferBytes) : Value{}},
            {"visibilityBytes", stats.gbufferCountersAvailable ? integer(stats.visibilityBytes) : Value{}},
            {"heapBudgetEstimated", stats.heapBudgetEstimated},
            {"heaps", std::move(heaps)}});
        return snapshot.toJson();
    } catch (const std::exception& error) {
        return Result<std::string>::failure(
            Diagnostic::error(DiagnosticCode::Failed, error.what(), "graphics.memory.snapshot"));
    }
}
}  // namespace eve::graphics
