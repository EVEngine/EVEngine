// clang-format off
/* eve-test-policy:
{
  "schema": "evengine.test-policy",
  "version": 1,
  "origins": [
    "async.cpp"
  ]
}
*/
// clang-format on

#include "common/Capability.h"
#include "common/InputInjection.h"
#include "platform_event/PlatformEvent.h"
#include "thread/Thread.h"
#include "zeroerr/assert.h"
#include "zeroerr/unittest.h"

#if __has_include(<SDL2/SDL_events.h>)
#include <SDL2/SDL_events.h>
#else
#include <SDL_events.h>
#endif

#include <limits>
#include <string>
#include <vector>

// The thread API publishes an event into the platform queue. A poll consumes
// exactly one event and exposes its first string argument as lastData.
TEST_CASE("async.post_main.delivers_name_and_payload_once") {
    auto* events  = eve::platform_event::PlatformEvent::create();
    auto* threads = eve::thread::Thread::create();
    events->clear();

    threads->postMain("async.sample", "payload");
    CHECK_EQ(events->pollName(), std::string("async.sample"));
    CHECK_EQ(events->getLastData(), std::string("payload"));
    CHECK_EQ(events->pollName(), std::string(""));
    REQUIRE_EQ(events->getLastData(), std::string(""));
}

TEST_CASE("async.post_main.preserves_fifo_order_and_empty_payload") {
    auto* events  = eve::platform_event::PlatformEvent::create();
    auto* threads = eve::thread::Thread::create();
    events->clear();

    threads->postMain("first", "one");
    threads->postMain("second");
    threads->postMain("third", "three");

    CHECK_EQ(events->pollName(), std::string("first"));
    CHECK_EQ(events->getLastData(), std::string("one"));
    CHECK_EQ(events->pollName(), std::string("second"));
    CHECK_EQ(events->getLastData(), std::string(""));
    CHECK_EQ(events->pollName(), std::string("third"));
    CHECK_EQ(events->getLastData(), std::string("three"));
    REQUIRE_EQ(events->pollName(), std::string(""));
}

TEST_CASE("platformEvent.waitNotifiesQueuedAndNativeMessages") {
    using namespace eve::platform_event;
    auto* events = PlatformEvent::create();
    events->clear();
    std::vector<std::string> observed;
    auto observer = events->subscribePoll([&](const Message& message) { observed.push_back(message.name); });

    events->pushData("queued");
    auto queued = events->waitOwned();
    REQUIRE(queued != nullptr);
    CHECK_EQ(queued->name, "queued");
    REQUIRE_EQ(observed.size(), 1U);

    SDL_Event quit{};
    quit.type = SDL_QUIT;
    REQUIRE_EQ(SDL_PushEvent(&quit), 1);
    auto native = events->waitOwned();
    REQUIRE(native != nullptr);
    CHECK_EQ(native->name, "quit");
    const std::vector<std::string> expected{"queued", "quit"};
    CHECK(observed == expected);
}

TEST_CASE("platformEvent.inputInjectionRejectsUnrepresentableInput") {
    auto* input = eve::cap::query<eve::IInputInjection>();
    REQUIRE(input != nullptr);
    const float nan = std::numeric_limits<float>::quiet_NaN();
    REQUIRE(!input->injectMouseMove(0.f, 0.f, nan, 0.f).ok());
    REQUIRE(!input->injectMouseButton(1, true, 2147483648.f, 0.f).ok());
    REQUIRE(!input->injectWheel(0.f, std::numeric_limits<float>::infinity()).ok());
    REQUIRE(!input->injectText(std::string(32, 'a')).ok());
    REQUIRE(!input->injectKey(std::string("A\0B", 3), true, false).ok());
}

TEST_CASE("platformEvent.clearReleasesOwnedPayloadsOutsideQueueLock") {
    using namespace eve::platform_event;
    auto* events = PlatformEvent::create();
    events->clear();
    struct Requeue {
        PlatformEvent* events;
        ~Requeue() { events->pushData("from-owner"); }
    };
    events->push(std::make_unique<Message>("discarded", std::vector{Variant::makeOwnedPtr(new Requeue{events})}));
    events->clear();
    REQUIRE_EQ(events->pollName(), std::string("from-owner"));
    REQUIRE_EQ(events->pollName(), std::string(""));
}
