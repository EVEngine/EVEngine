#pragma once
#include <array>
#include <cstdint>

namespace eve::graphics {
/** @brief One allocator heap snapshot; byte values may overlap host memory on UMA. */
struct GraphicsMemoryHeap {
    /** @brief Bytes occupied by allocator allocations. */
    std::uint64_t allocationBytes = 0;
    /** @brief Bytes reserved in allocator memory blocks. */
    std::uint64_t blockBytes = 0;
    /** @brief Allocator estimate of heap usage. */
    std::uint64_t usageBytes = 0;
    /** @brief Allocator estimate of available heap budget. */
    std::uint64_t budgetBytes = 0;
};
/** @brief Bounded graphics memory counters, not a process-wide physical-memory total.
 * @ownership Owns all values; no backend handles or borrowed resources.
 * @thread Collected on the graphics thread. Unsupported heap data has heapCount zero.
 */
struct GraphicsMemoryStats {
    /** @brief Pixels currently realized on graphics thread; excludes worker, compressed input, decoder/mip temporaries
     * and reload. */
    std::uint64_t fileDecodeBytes = 0;
    /** @brief Largest deferred pixel payload on graphics thread; excludes prefetch worker and is not process peak
     * memory. */
    std::uint64_t fileDecodePeakBytes = 0;
    /** @brief Successful deferred file uploads since graphics creation. */
    std::uint64_t uploadedFileCount = 0;
    /** @brief Owning decode submissions accepted by the executor, which may execute inline per its contract. */
    std::uint64_t fileDecodeAsyncJobs = 0;
    /** @brief Direct inline source decodes when no matching executor-submitted job is available. */
    std::uint64_t fileDecodeInlineJobs = 0;
    /** @brief Maximum host-visible texture upload slab, excluding driver buffers. */
    std::uint64_t uploadStagingPeakBytes = 0;
    /** @brief Cumulative completed texture upload bytes. */
    std::uint64_t uploadBytes = 0;
    /** @brief Completed synchronous texture transfer batches. */
    std::uint64_t uploadBatches = 0;
    /** @brief Logical ordinary G-buffer bytes, excluding visibility targets. */
    std::uint64_t gbufferBytes = 0;
    /** @brief Logical visibility target bytes retained in frame slots. */
    std::uint64_t visibilityBytes = 0;
    /** @brief Whether this backend instruments texture upload counters. */
    bool uploadCountersAvailable = false;
    /** @brief Whether this backend instruments G-buffer target counters. */
    bool gbufferCountersAvailable = false;
    /** @brief Number of available allocator heap records; zero means unavailable. */
    std::uint32_t heapCount = 0;
    /** @brief True: VK_EXT_memory_budget is not enabled; heap budget/usage are estimates. */
    bool heapBudgetEstimated = true;
    /** @brief Heap records are separate from logical resource counters; never sum both. */
    std::array<GraphicsMemoryHeap, 16> heaps{};
};
}  // namespace eve::graphics
