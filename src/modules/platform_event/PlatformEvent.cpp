#include "platform_event/PlatformEvent.h"
#include "platform_event/sdl/Event.h"

#include <simplesquirrel/simplesquirrel.hpp>

namespace eve::platform_event {

Message::Message(const std::string& name, const std::vector<Variant>& vargs) : name(name), args(vargs) {}
Message::~Message() {}

Module_IMPL(PlatformEvent, new sdl::Event());

void PlatformEvent::expose(ssq::Table& table) {
    auto cls = table.addClass(name, PlatformEvent::create, false);
    expose(cls);
}

void PlatformEvent::expose(ssq::Class& cls) {
    cls.addFunc("getName", &PlatformEvent::getName);
    cls.addFunc("pump", &PlatformEvent::pump);
    cls.addFunc("poll", &PlatformEvent::pollName);
    cls.addFunc("pollData", &PlatformEvent::pollData);
    cls.addFunc("getLastData", &PlatformEvent::getLastData);
    cls.addFunc("pushData", &PlatformEvent::pushData);
}

eve::Subscription PlatformEvent::subscribePoll(std::function<void(const Message&)> callback) {
    return pollObservers_.subscribe(std::move(callback));
}

void PlatformEvent::notifyPolled(const Message& message) {
    // The message is consumed before callbacks run. Observers may reenter push/poll.
    static_cast<void>(pollObservers_.notifyChecked([this]() noexcept { ++pollObserverFailures_; }, message));
}

std::string PlatformEvent::pollName() {
    auto msg = pollOwned();
    lastData_.clear();
    if (!msg) return {};
    for (const auto& a : msg->args) {
        if (a.type == Variant::Type::String) {
            lastData_ = a.s;
            break;
        }
    }
    std::string n = msg->name;
    return n;
}

std::string PlatformEvent::getLastData() const { return lastData_; }

std::string PlatformEvent::pollData() {
    auto msg = pollOwned();
    lastData_.clear();
    if (!msg) return {};
    std::string data;
    for (const auto& a : msg->args) {
        if (a.type == Variant::Type::String) {
            data = a.s;
            break;
        }
    }
    lastData_ = data;
    return data;
}

}  // namespace eve::platform_event
