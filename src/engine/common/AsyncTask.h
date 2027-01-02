#pragma once

#include <atomic>
#include <memory>
#include <optional>
#include <type_traits>
#include <utility>
#include "common/AsyncWork.h"
#include "common/Capability.h"

namespace eve {
/** @brief Publication states for a single asynchronous result. */
enum class AsyncPhase { Queued, Running, Ready, Failed, Cancelled, Consumed };

/**
 * @brief Owning nonblocking completion handle. Copies share a single consumption right.
 * @ownership Dropping all handles detaches work, including accepted writes.
 * @thread Poll, cancel and consume from any thread. No user code under locks.
 * @reentrancy Workers own their inputs and never call the VM.
 */
template <class T>
class AsyncTask {
    struct State {
        std::atomic<AsyncPhase>  phase{AsyncPhase::Queued};
        std::optional<Result<T>> result;
    };
    std::shared_ptr<State> state_;
    explicit AsyncTask(std::shared_ptr<State> state) : state_(std::move(state)) {}

    static Result<T> invoke(std::function<Result<T>()>& work) {
        try {
            return work();
        } catch (const std::exception& e) {
            return Result<T>::failure(Diagnostic::error(DiagnosticCode::Failed, e.what()));
        } catch (...) {
            return Result<T>::failure(Diagnostic::error(DiagnosticCode::Failed, "Unknown worker exception"));
        }
    }

public:
    /** @brief Submit owned work on the game thread. Submission and completion are checked separately.
     * @param executor Borrowed only during admission. Null explicitly rejects trimmed configurations.
     * @param work Self-contained worker callable; may run inline with a synchronous provider.
     * @cost One shared state per request plus executor admission. Batch small operations.
     */
    [[nodiscard]] static Result<AsyncTask> submit(caps::IAsyncWorkExecutor* executor, std::function<Result<T>()> work) {
        if (!executor)
            return Result<AsyncTask>::failure(
                Diagnostic::error(DiagnosticCode::Unsupported, "No asynchronous executor"));
        if (!work)
            return Result<AsyncTask>::failure(
                Diagnostic::error(DiagnosticCode::InvalidArgument, "Empty asynchronous operation"));
        auto state     = std::make_shared<State>();
        auto admission = executor->submit([state, work = std::move(work)]() mutable {
            auto expected = AsyncPhase::Queued;
            if (!state->phase.compare_exchange_strong(expected, AsyncPhase::Running)) return;
            state->result.emplace(invoke(work));
            // Observe detached failures too. takeResult reissues a fresh checked result.
            state->phase.store(state->result->ok() ? AsyncPhase::Ready : AsyncPhase::Failed);
        });
        if (!admission) return Result<AsyncTask>::failure(admission.status());
        return Result<AsyncTask>::success(AsyncTask(std::move(state)), Status::success(StatusCode::Pending));
    }
    /** @brief Read the publication phase. Moved-from handles report Consumed. */
    [[nodiscard]] AsyncPhase phase() const noexcept { return state_ ? state_->phase.load() : AsyncPhase::Consumed; }
    /** @brief True for any terminal state, including consumed. */
    [[nodiscard]] bool isDone() const noexcept {
        auto p = phase();
        return p != AsyncPhase::Queued && p != AsyncPhase::Running;
    }
    /** @brief Cancel queued work. Once running, side effects cannot be rolled back. */
    [[nodiscard]] Result<void> cancel() const {
        auto expected = AsyncPhase::Queued;
        if (state_ && state_->phase.compare_exchange_strong(expected, AsyncPhase::Cancelled))
            return Result<void>::success();
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::Conflict, "Task is no longer queued"));
    }
    /** @brief Consume once without waiting. An early attempt leaves the task intact. */
    [[nodiscard]] Result<T> takeResult() const {
        auto p = phase();
        if ((p != AsyncPhase::Ready && p != AsyncPhase::Failed && p != AsyncPhase::Cancelled) ||
            !state_->phase.compare_exchange_strong(p, AsyncPhase::Consumed))
            return Result<T>::failure(
                Diagnostic::error(DiagnosticCode::Conflict, "Task unfinished or already consumed"));
        if (p == AsyncPhase::Cancelled)
            return Result<T>::failure(Diagnostic::error(DiagnosticCode::Cancelled, "Task cancelled"));
        auto result = std::move(*state_->result);
        state_->result.reset();
        if (!result) return Result<T>::failure(result.status());
        auto status = result.status();
        if constexpr (std::is_void_v<T>)
            return Result<void>::success(std::move(status));
        else
            return Result<T>::success(std::move(result).takeValue(), std::move(status));
    }
};
}  // namespace eve
