#include "pixelworld/thread/PixelWorldThread.h"

#include "common/Exception.h"
#include "thread/JobSystem.h"

#include <algorithm>
#include <exception>
#include <limits>
#include <memory>
#include <mutex>

namespace eve::pixelworld_thread {

JobSystemPixelScheduler::JobSystemPixelScheduler(eve::thread::JobSystem& jobs) noexcept
    : jobs_(&jobs), lifetime_(jobs.lifetimeWitness()) {}

void JobSystemPixelScheduler::parallelFor(
    std::size_t workItems, const std::function<void(std::size_t)>& body) {
    if (workItems == 0) return;
    if (!lifetime_.isAlive()) throw eve::Exception("PixelWorld scheduler owner has retired");
    if (!body) throw eve::Exception("PixelWorld scheduler requires a callback");

    // Distribute the size_t range over a bounded number of JobSystem work items.
    constexpr auto                    maxWorkers = static_cast<std::size_t>((std::numeric_limits<int>::max)()) / 4;
    const auto                        desired    = std::max(std::size_t{1}, std::min(workerCount(), maxWorkers) * 4);
    const auto                        partitions = static_cast<int>(std::min(workItems, desired));
    const auto                        width      = workItems / static_cast<std::size_t>(partitions);
    const auto                        remainder  = workItems % static_cast<std::size_t>(partitions);
    std::mutex                        errorMutex;
    std::size_t                       failureIndex = workItems;
    std::exception_ptr                failure;
    std::unique_ptr<eve::thread::Job> job(jobs_->parallelFor(
        0, partitions,
        [&](int first, int last) {
            for (int partition = first; partition < last; ++partition) {
                const auto slot  = static_cast<std::size_t>(partition);
                const auto begin = slot * width + std::min(slot, remainder);
                const auto end   = begin + width + (slot < remainder ? 1 : 0);
                for (auto index = begin; index < end; ++index) {
                    try {
                        body(index);
                    } catch (...) {
                        std::lock_guard lock(errorMutex);
                        if (index < failureIndex) {
                            failureIndex = index;
                            failure      = std::current_exception();
                        }
                    }
                }
            }
        },
        1));
    job->wait();
    if (job->hasFailed()) throw eve::Exception("%s", job->getError().c_str());
    if (failure) std::rethrow_exception(failure);
}

std::size_t JobSystemPixelScheduler::workerCount() const noexcept {
    if (!lifetime_.isAlive()) return 0;
    return std::size_t(std::max(0, jobs_->getWorkerCount()));
}

}  // namespace eve::pixelworld_thread
