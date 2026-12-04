#pragma once
#include "common/Export.h"
#include "common/LifetimeWitness.h"
#include "pixelworld/PixelWorld.h"

namespace eve::thread {
class JobSystem;
}

namespace eve::pixelworld_thread {

/**
 * @brief Synchronous PixelWorld candidate scheduler backed by engine JobSystem.
 *
 * The adapter observes a borrowed JobSystem and never stops or owns it.
 * `parallelFor` joins submitted work before returning and never replays completed
 * callbacks. The first failure by work index propagates after the join.
 */
class EVENGINE_API_PLATFORM JobSystemPixelScheduler final : public eve::pixelworld::PixelWorkScheduler {
public:
    /**
     * @brief Borrow a running scheduler.
     * @param jobs JobSystem that must outlive in-flight calls. Subsequent calls
     * fail after it retires; workerCount() then returns zero.
     */
    explicit JobSystemPixelScheduler(eve::thread::JobSystem& jobs) noexcept;

    /** @brief Parallel for. */
    void parallelFor(std::size_t workItems,
                     /** @brief Void. */
                     const std::function<void(std::size_t)>& body) override;
    /** @brief Worker count. */
    [[nodiscard]] std::size_t workerCount() const noexcept override;

private:
    eve::thread::JobSystem* jobs_ = nullptr;
    LifetimeWitness         lifetime_;
};

}  // namespace eve::pixelworld_thread
