#pragma once

// Hand a message back to the main thread from a worker.
//
// The thread module's postMain / submitPost need to enqueue onto the event
// queue, which would make the thread pool depend on the event module. Going
// through a capability keeps that edge out and lets a build without the event
// module still use the pool for pure compute.

#include "common/Export.h"
#include "common/Result.h"

#include <string>

namespace eve::caps {

/** @brief Generation-qualified admission to the current main-thread event queue. */
class EVENGINE_API_FOUNDATION_INLINE IMainThreadPost {
public:
    static constexpr const char* capabilityName = "IMainThreadPost";
    static constexpr const char* providerId     = "platform-event";
    /** @brief I main thread post. */
    virtual ~IMainThreadPost() = default;

    /**
     * @brief Admit one message to the main-thread queue.
     * @param name Owning non-empty event name.
     * @param data Owning optional payload.
     * @return Applied once queued. Retirement rejects admission even through a retained lease.
     * Native wakeup accelerates delivery. A failed wake does not make an admitted message retryable.
     * @thread Safe on any thread while holding the owned provider lease.
     * @reentrancy No caller callbacks run during admission or its native wakeup.
     */
    [[nodiscard]] virtual Result<void> postToMainThread(std::string name, std::string data) = 0;
};

}  // namespace eve::caps
