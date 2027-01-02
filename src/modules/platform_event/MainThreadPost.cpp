// Thread posts to the same queue that PlatformEvent polls. A lease owns only
// queue state, never the PlatformEvent object or native transport.
#include "platform_event/PlatformEvent.h"

#include "common/Assert.h"
#include "common/CapabilityOwned.h"
#include "common/MainThreadPost.h"

#include <condition_variable>
#include <mutex>
#include <queue>

namespace eve::platform_event {
namespace {
using PostRegistry = cap::OwnedProviderRegistry<caps::IMainThreadPost>;

std::unique_ptr<Message> dataMessage(std::string name, std::string data) {
    std::vector<Variant> args;
    if (!data.empty()) args.push_back(Variant::makeString(std::move(data)));
    return std::make_unique<Message>(name, args);
}
}  // namespace

struct PlatformEvent::Queue final : caps::IMainThreadPost {
    std::mutex                           mutex;
    std::condition_variable              idle;
    std::queue<std::unique_ptr<Message>> messages;
    cap::OwnedProviderHandle             publication;
    std::function<void()>                nativeWake;
    bool                                 accepting = false;
    std::size_t                          waking    = 0;

    [[nodiscard]] Result<void> postToMainThread(std::string name, std::string data) override {
        if (name.empty())
            return Result<void>::failure(
                Diagnostic::error(DiagnosticCode::InvalidArgument, "Main-thread event name is empty"));
        auto message = dataMessage(std::move(name), std::move(data));
        {
            std::lock_guard lock(mutex);
            if (!accepting)
                return Result<void>::failure(
                    Diagnostic::error(DiagnosticCode::StaleHandle, "Main-thread event queue has retired"));
            messages.push(std::move(message));
            ++waking;
        }
        struct WakeCompletion {
            Queue& queue;
            ~WakeCompletion() {
                std::lock_guard lock(queue.mutex);
                if (--queue.waking == 0) queue.idle.notify_all();
            }
        } completion{*this};
        if (nativeWake) nativeWake();
        return Result<void>::success(Status::success(StatusCode::Applied));
    }
};

PlatformEvent::PlatformEvent() : queue_(std::make_shared<Queue>()) {}

PlatformEvent::~PlatformEvent() { retireMainThreadPost(); }

Result<void> PlatformEvent::publishMainThreadPost(std::function<void()> wake) {
    if (queue_->publication.generation != 0)
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::Conflict, "Main-thread event queue already published"));
    queue_->nativeWake = std::move(wake);
    queue_->accepting  = true;
    auto published     = PostRegistry::provide(caps::IMainThreadPost::providerId, queue_);
    if (!published.ok()) {
        queue_->accepting  = false;
        queue_->nativeWake = {};
        return Result<void>::failure(published.status());
    }
    queue_->publication = std::move(published).takeValue();
    return Result<void>::success(Status::success(StatusCode::Applied));
}

void PlatformEvent::retireMainThreadPost() noexcept {
    if (queue_->publication.generation == 0) return;
    {
        std::lock_guard lock(queue_->mutex);
        if (!queue_->accepting) return;
        queue_->accepting = false;
    }
    auto retired = PostRegistry::unload(queue_->publication);
    if (!retired.ok()) {
        // External withdrawal may already have removed this endpoint. It is
        // still closed locally, so existing leases cannot accept new work.
        EV_ASSERT(retired.status().code() == StatusCode::Unsupported || retired.status().code() == StatusCode::Conflict,
                  "Unexpected main-thread event endpoint retirement failure");
    }
    std::function<void()> retiredWake;
    {
        std::unique_lock lock(queue_->mutex);
        queue_->idle.wait(lock, [&] { return queue_->waking == 0; });
        retiredWake = std::move(queue_->nativeWake);
    }
}

void PlatformEvent::push(Message* msg) { push(std::unique_ptr<Message>(msg)); }

void PlatformEvent::push(std::unique_ptr<Message> msg) {
    EV_PARAM_CHECK(msg.get() != nullptr, "event message must not be null");
    if (!msg) return;
    {
        std::lock_guard lock(queue_->mutex);
        queue_->messages.push(std::move(msg));
    }
    wakeWaiters();
}

void PlatformEvent::pushData(std::string name, std::string data) {
    push(dataMessage(std::move(name), std::move(data)));
}

Message* PlatformEvent::poll() { return pollOwned().release(); }

std::unique_ptr<Message> PlatformEvent::pollOwned() {
    std::unique_ptr<Message> msg;
    {
        std::lock_guard lock(queue_->mutex);
        if (queue_->messages.empty()) return nullptr;
        msg = std::move(queue_->messages.front());
        queue_->messages.pop();
    }
    if (msg) notifyPolled(*msg);
    return msg;
}

void PlatformEvent::clear() {
    std::queue<std::unique_ptr<Message>> discarded;
    {
        std::lock_guard lock(queue_->mutex);
        discarded.swap(queue_->messages);
    }
}

}  // namespace eve::platform_event
