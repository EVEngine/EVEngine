#pragma once
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include "common/AsyncWork.h"
#include "common/Capability.h"
namespace eve {
/** @brief FIFO for owned AsyncTask closures. One game-thread producer, one worker at a time.
 * @ownership Accepted operations outlive the submitting owner. No callbacks under the queue lock.
 */
class SerialExecutor final : public caps::IAsyncWorkExecutor, public std::enable_shared_from_this<SerialExecutor> {
    SerialExecutor() = default;
    std::mutex                        mutex;
    std::condition_variable           idle;
    std::deque<std::function<void()>> pending;
    bool                              active = false;

    void pump() {
        for (;;) {
            std::function<void()> work;
            {
                std::lock_guard lock(mutex);
                if (pending.empty()) {
                    active = false;
                    idle.notify_all();
                    return;
                }
                work = std::move(pending.front());
                pending.pop_front();
            }
            work();
        }
    }

public:
    /** @brief Create an independently ordered lane on the shared worker pool. */
    [[nodiscard]] static std::shared_ptr<SerialExecutor> create() {
        return std::shared_ptr<SerialExecutor>(new SerialExecutor);
    }
    /** @brief Check whether synchronous owner access would race queued operations. */
    [[nodiscard]] bool isBusy() {
        std::lock_guard lock(mutex);
        return active;
    }
    /** @brief Admit a nonthrowing closure. @thread Game thread only.
     * @ownership Executor borrowed during submission only. The queue owns accepted closures.
     */
    [[nodiscard]]
    Result<void> submit(std::function<void()> work) override {
        auto *executor = cap::query<caps::IAsyncWorkExecutor>();
        if (!executor)
            return Result<void>::failure(Diagnostic::error(DiagnosticCode::Unsupported, "Serial tasks require Thread"));
        {
            std::lock_guard lock(mutex);
            if (pending.size() >= 128)
                return Result<void>::failure(Diagnostic::error(DiagnosticCode::Conflict, "Serial queue full"));
            pending.push_back(std::move(work));
            if (active) return Result<void>::success();
            active = true;
        }
        auto submitted = executor->submit([owner = shared_from_this()] { owner->pump(); });
        if (!submitted) {
            std::lock_guard lock(mutex);
            pending.clear();
            active = false;
            idle.notify_all();
        }
        return submitted;
    }
    /** @brief Wait at owner shutdown only, never on a worker. */
    void drain() {
        std::unique_lock lock(mutex);
        idle.wait(lock, [this] { return !active; });
    }
};
}  // namespace eve
