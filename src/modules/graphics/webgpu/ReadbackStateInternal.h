#pragma once

#include <atomic>
#include <memory>
#include <utility>

namespace eve::graphics::webgpu::readback {

/** @brief The states shared by a buffer map and the playground readback status protocol. */
enum class ReadbackState : int { Idle = 0, Pending = 1, Complete = 2, Failed = 3 };

using ReadbackMapState = std::atomic<ReadbackState>;

/** @brief Own only the map outcome so the callback can finish after the request owner retires. */
[[nodiscard]] inline auto mapReadbackCompletion(std::shared_ptr<ReadbackMapState> state) {
    return [state = std::move(state)](bool succeeded) noexcept {
        state->store(succeeded ? ReadbackState::Complete : ReadbackState::Failed, std::memory_order_relaxed);
    };
}

}  // namespace eve::graphics::webgpu::readback
