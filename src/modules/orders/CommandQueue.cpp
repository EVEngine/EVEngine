#include "orders/CommandQueue.h"

#include "common/Assert.h"
#include "common/Exception.h"
#include "common/SquirrelBinding.h"

#include <simplesquirrel/simplesquirrel.hpp>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <functional>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>
#include <type_traits>

namespace eve::orders {
namespace {

constexpr size_t           noIndex         = static_cast<size_t>(-1);
constexpr std::string_view snapshotSchema  = "orders.command_queue";
constexpr std::int64_t     snapshotVersion = 1;

/** @brief Script-owned proxy; the queue itself remains module-owned. */
struct ScriptCommandQueue {
    ~ScriptCommandQueue() noexcept {
        if (reference.isValid()) Orders::release(reference).ignore("script order queue proxy destruction");
    }

    CommandQueueHandleRef reference;
    std::shared_ptr<const unsigned char> content = std::make_shared<const unsigned char>(0);
};

struct ScriptOrder {
    CommandQueueHandleRef              queue;
    std::weak_ptr<const unsigned char> content;
    std::string                        id;
};

struct ScriptOrderPayload {
    ScriptOrder order;
};

Order* resolveOrder(const ScriptOrder* reference) {
    if (!reference || reference->content.expired()) return nullptr;
    const auto queue = Orders::resolve(reference->queue);
    if (!queue.isBound()) return nullptr;
    const auto order = queue->find(reference->id);
    return order ? &order->get() : nullptr;
}

OrderPayload* resolvePayload(const ScriptOrderPayload* reference) {
    auto* order = reference ? resolveOrder(&reference->order) : nullptr;
    return order ? &order->payload : nullptr;
}

OrderPayload& requirePayload(const ScriptOrderPayload* reference) {
    auto* payload = resolvePayload(reference);
    if (!payload) throw eve::Exception("order payload handle is stale");
    return *payload;
}

eve::Diagnostic stalePayload() {
    return eve::Diagnostic::error(eve::DiagnosticCode::StaleHandle, "order payload handle is stale", "payload", {},
                                  "orders.squirrel");
}

template <class T>
ssq::Object ownedObservation(HSQUIRRELVM vm, T value) {
    auto owned = eve::script::makeOwnedSquirrelInstance<T>(vm, std::make_unique<T>(std::move(value)));
    if (!owned) throw eve::Exception("%s", owned.status().describe().c_str());
    return std::move(owned).takeValue();
}

template <class Lookup>
ssq::Object projectOrder(HSQUIRRELVM vm, const ScriptCommandQueue* value, Lookup&& lookup) {
    if (!value) return ssq::Object(vm);
    const auto queue = Orders::resolve(value->reference);
    if (!queue.isBound()) return ssq::Object(vm);
    const auto order = lookup(*queue);
    if (!order) return ssq::Object(vm);
    return ownedObservation(vm, ScriptOrder{value->reference, value->content, order->get().id});
}

template <class T>
bool readObjectMember(const eve::Value::Object& object, std::string_view key, T& result) {
    const auto it = object.find(std::string(key));
    if (it == object.end()) return false;
    if constexpr (std::is_same_v<T, std::string>) {
        if (!it->second.isString()) return false;
        result = it->second.asString();
        return true;
    } else if constexpr (std::is_same_v<T, std::int64_t>) {
        if (!it->second.isInt64()) return false;
        result = it->second.asInt();
        return true;
    } else if constexpr (std::is_same_v<T, double>) {
        if (!it->second.isDouble() && !it->second.isInt64()) return false;
        result = it->second.isDouble() ? it->second.asDouble() : static_cast<double>(it->second.asInt());
        return std::isfinite(result);
    } else {
        static_assert(std::is_same_v<T, void>, "unsupported snapshot member type");
    }
}

bool readCounter(const eve::Value::Object& object, std::string_view key, std::uint64_t& result) {
    std::string encoded;
    if (!readObjectMember(object, key, encoded) || encoded.empty()) return false;
    const auto*   first  = encoded.data();
    const auto*   last   = first + encoded.size();
    std::uint64_t value  = 0;
    const auto    parsed = std::from_chars(first, last, value);
    if (parsed.ec != std::errc{} || parsed.ptr != last) return false;
    result = value;
    return true;
}

bool parseOrderState(std::string_view name, OrderState& state) {
    if (name == "queued")
        state = OrderState::Queued;
    else if (name == "active")
        state = OrderState::Active;
    else if (name == "completed")
        state = OrderState::Completed;
    else if (name == "failed")
        state = OrderState::Failed;
    else if (name == "cancelled")
        state = OrderState::Cancelled;
    else
        return false;
    return true;
}

bool readOrderState(const eve::Value::Object& object, std::string_view key, OrderState& result) {
    std::string name;
    return readObjectMember(object, key, name) && parseOrderState(name, result);
}

bool readIndex(const eve::Value& value, size_t limit, size_t& result) {
    if (!value.isInt64() || value.asInt() < 0) return false;
    const auto index = static_cast<std::uint64_t>(value.asInt());
    if (index >= limit || index > std::numeric_limits<size_t>::max()) return false;
    result = static_cast<size_t>(index);
    return true;
}

eve::Result<void> admitEventBatch(std::uint64_t nextSequence, std::size_t count) {
    if (count > std::numeric_limits<std::uint64_t>::max() - nextSequence)
        return eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::PreconditionViolation,
                                                                 "order event sequence is exhausted", "nextSequence",
                                                                 {}, "orders"));
    return eve::Result<void>::success();
}

eve::Result<void> admitNewOrder(const std::string& kind, double timeout, std::uint64_t nextId,
                                std::uint64_t nextSequence, std::size_t eventCount) {
    if (kind.empty() || !std::isfinite(timeout) || timeout < 0.0)
        return eve::Result<void>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::InvalidArgument,
            kind.empty() ? "order kind must not be empty" : "order timeout must be finite and non-negative",
            kind.empty() ? "kind" : "timeoutSeconds", {}, "orders"));
    if (nextId == std::numeric_limits<std::uint64_t>::max())
        return eve::Result<void>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::PreconditionViolation, "order id counter is exhausted", "nextId", {}, "orders"));
    return admitEventBatch(nextSequence, eventCount);
}

bool isOrderTransition(OrderState from, OrderState to) {
    if (from == OrderState::Queued)
        return to == OrderState::Queued || to == OrderState::Active || to == OrderState::Cancelled;
    return from == OrderState::Active &&
           (to == OrderState::Completed || to == OrderState::Failed || to == OrderState::Cancelled);
}

bool generatedOrderId(std::string_view id, std::uint64_t& number) {
    constexpr std::string_view prefix = "order-";
    if (!id.starts_with(prefix) || id.size() == prefix.size()) return false;
    const auto digits = id.substr(prefix.size());
    for (const char digit : digits)
        if (digit < '0' || digit > '9') return false;
    const auto parsed = std::from_chars(digits.data(), digits.data() + digits.size(), number);
    return parsed.ec == std::errc{} && parsed.ptr == digits.data() + digits.size() && number != 0;
}

}  // namespace

void OrderPayload::setString(const std::string& key, const std::string& value) {
    if (!key.empty()) values_[key] = eve::Value(value);
}

void OrderPayload::setNumber(const std::string& key, double value) {
    if (key.empty() || !std::isfinite(value)) return;
    values_[key] = eve::Value(value);
}

void OrderPayload::setBool(const std::string& key, bool value) {
    if (!key.empty()) values_[key] = eve::Value(value);
}

void OrderPayload::setNull(const std::string& key) {
    if (!key.empty()) values_[key] = eve::Value();
}

eve::Result<void> OrderPayload::setJson(const std::string& key, std::string_view json) {
    auto parsed = eve::Value::fromJson(json);
    if (!parsed) return eve::Result<void>::failure(*parsed.error());
    return set(key, std::move(parsed).takeValue());
}

eve::Result<void> OrderPayload::set(const std::string& key, eve::Value value) {
    if (key.empty())
        return eve::Result<void>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::InvalidArgument, "order payload key must not be empty", "key", {}, "orders"));
    values_[key] = std::move(value);
    return eve::Result<void>::success(eve::Status::success(eve::StatusCode::Applied));
}

bool OrderPayload::has(const std::string& key) const { return values_.contains(key); }

eve::Result<bool> OrderPayload::erase(const std::string& key) {
    if (key.empty())
        return eve::Result<bool>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::InvalidArgument, "order payload key must not be empty", "key", {}, "orders"));
    return eve::Result<bool>::success(values_.erase(key) != 0);
}

void OrderPayload::clear() { values_.clear(); }

std::string OrderPayload::getJson(const std::string& key) const {
    const auto it = values_.find(key);
    if (it == values_.end()) return {};
    auto json = it->second.toJson();
    return json ? std::move(json).takeValue() : std::string{};
}

std::string OrderPayload::toJson() const {
    auto json = eve::Value(values_).toJson();
    return json ? std::move(json).takeValue() : std::string{};
}

std::string stateName(OrderState state) {
    switch (state) {
        case OrderState::Queued: return "queued";
        case OrderState::Active: return "active";
        case OrderState::Completed: return "completed";
        case OrderState::Failed: return "failed";
        case OrderState::Cancelled: return "cancelled";
    }
    return "unknown";
}

std::string CommandQueue::create(const std::string& kind, int priority, double timeoutSeconds, bool activateNow) {
    Order              order;
    std::ostringstream id;
    id.imbue(std::locale::classic());
    id.exceptions(std::ios::badbit | std::ios::failbit);
    id << "order-" << std::setw(16) << std::setfill('0') << nextId_++;
    order.id             = id.str();
    order.kind           = kind;
    order.priority       = priority;
    order.timeoutSeconds = timeoutSeconds;
    orders_.push_back(std::move(order));
    const size_t index = orders_.size() - 1;
    events_.push_back(
        {{nextSequence_++, {}}, orders_[index].id, orders_[index].kind, OrderState::Queued, OrderState::Queued});
    if (activateNow) {
        active_ = index;
        transition(orders_[index], OrderState::Active, {});
    } else {
        queued_.push_back(index);
        if (queued_.size() > 1)
            std::stable_sort(queued_.begin(), queued_.end(),
                             [this](size_t a, size_t b) { return orders_[a].priority > orders_[b].priority; });
        if (active_ == noIndex) activateNext();
    }
    return orders_[index].id;
}

void CommandQueue::transition(Order& order, OrderState state, const std::string& reason) {
    EV_ASSERT((isOrderTransition(order.state, state) && order.state != state), "invalid order state transition");
    auto ownedReason = reason;
    events_.push_back({{nextSequence_, reason}, order.id, order.kind, order.state, state});
    ++nextSequence_;
    order.state  = state;
    order.reason = std::move(ownedReason);
}

void CommandQueue::activateNext() {
    if (active_ != noIndex || queued_.empty()) return;
    active_ = queued_.front();
    queued_.erase(queued_.begin());
    transition(orders_[active_], OrderState::Active, {});
}

void CommandQueue::finishActiveUnchecked(OrderState state, const std::string& reason) {
    transition(orders_[active_], state, reason);
    active_ = noIndex;
    activateNext();
}

eve::Result<void> CommandQueue::finishActive(const std::string& id, OrderState state, const std::string& reason) {
    if (id.empty())
        return eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument,
                                                                 "order id must not be empty", "id", {}, "orders"));
    if (active_ == noIndex || orders_[active_].id != id)
        return eve::Result<void>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::Conflict, "order is not the active unfinished order", "id", {}, "orders"));
    auto admitted = admitEventBatch(nextSequence_, queued_.empty() ? 1u : 2u);
    if (!admitted) return admitted;
    finishActiveUnchecked(state, reason);
    return eve::Result<void>::success(eve::Status::success(eve::StatusCode::Applied));
}

eve::Result<std::string> CommandQueue::append(const std::string& kind, int priority, double timeoutSeconds) {
    auto admitted = admitNewOrder(kind, timeoutSeconds, nextId_, nextSequence_, active_ == noIndex ? 2u : 1u);
    if (!admitted) return eve::Result<std::string>::failure(admitted.status());
    return eve::Result<std::string>::success(create(kind, priority, timeoutSeconds, false),
                                             eve::Status::success(eve::StatusCode::Applied));
}

eve::Result<std::string> CommandQueue::replace(const std::string& kind, int priority, double timeoutSeconds) {
    auto admitted =
        admitNewOrder(kind, timeoutSeconds, nextId_, nextSequence_, queued_.size() + (active_ == noIndex ? 2u : 3u));
    if (!admitted) return eve::Result<std::string>::failure(admitted.status());
    cancelUnfinished("replaced");
    return eve::Result<std::string>::success(create(kind, priority, timeoutSeconds, true),
                                             eve::Status::success(eve::StatusCode::Applied));
}

eve::Result<std::string> CommandQueue::interrupt(const std::string& kind, int priority, double timeoutSeconds) {
    auto admitted = admitNewOrder(kind, timeoutSeconds, nextId_, nextSequence_, active_ == noIndex ? 2u : 3u);
    if (!admitted) return eve::Result<std::string>::failure(admitted.status());
    if (active_ != noIndex && priority < orders_[active_].priority)
        return eve::Result<std::string>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::Conflict, "order priority cannot preempt the active order", "priority", {}, "orders"));
    if (active_ != noIndex) transition(orders_[active_], OrderState::Cancelled, "interrupted");
    return eve::Result<std::string>::success(create(kind, priority, timeoutSeconds, true),
                                             eve::Status::success(eve::StatusCode::Applied));
}

eve::Result<void> CommandQueue::complete(const std::string& id) { return finishActive(id, OrderState::Completed, {}); }

eve::Result<void> CommandQueue::fail(const std::string& id, const std::string& reason) {
    return finishActive(id, OrderState::Failed, reason);
}

eve::Result<void> CommandQueue::cancel(const std::string& id, const std::string& reason) {
    if (id.empty())
        return eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument,
                                                                 "order id must not be empty", "id", {}, "orders"));
    if (active_ != noIndex && orders_[active_].id == id) return finishActive(id, OrderState::Cancelled, reason);
    const auto queued =
        std::find_if(queued_.begin(), queued_.end(), [&](std::size_t index) { return orders_[index].id == id; });
    if (queued == queued_.end())
        return eve::Result<void>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::NotFound, "order id is not active or queued", "id", {}, "orders"));
    auto admitted = admitEventBatch(nextSequence_, 1);
    if (!admitted) return admitted;
    transition(orders_[*queued], OrderState::Cancelled, reason);
    queued_.erase(queued);
    return eve::Result<void>::success(eve::Status::success(eve::StatusCode::Applied));
}

eve::Result<void> CommandQueue::update(double dtSeconds) {
    if (!std::isfinite(dtSeconds) || dtSeconds < 0.0)
        return eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument,
                                                                 "order update delta must be finite and non-negative",
                                                                 "dtSeconds", {}, "orders"));
    if (active_ == noIndex || dtSeconds == 0.0)
        return eve::Result<void>::success(eve::Status::success(eve::StatusCode::NoOp));
    auto& order = orders_[active_];
    if (dtSeconds > std::numeric_limits<double>::max() - order.elapsedSeconds)
        return eve::Result<void>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::InvalidArgument, "order elapsed time would overflow", "dtSeconds", {}, "orders"));
    const double elapsed = order.elapsedSeconds + dtSeconds;
    if (order.timeoutSeconds > 0.0 && elapsed >= order.timeoutSeconds) {
        auto admitted = admitEventBatch(nextSequence_, queued_.empty() ? 1u : 2u);
        if (!admitted) return admitted;
        finishActiveUnchecked(OrderState::Failed, "timeout");
    }
    order.elapsedSeconds = elapsed;
    return eve::Result<void>::success(eve::Status::success(eve::StatusCode::Applied));
}

void CommandQueue::cancelUnfinished(const std::string& reason) {
    if (active_ != noIndex) transition(orders_[active_], OrderState::Cancelled, reason);
    active_ = noIndex;
    for (size_t index : queued_) transition(orders_[index], OrderState::Cancelled, reason);
    queued_.clear();
}

void CommandQueue::clear() {
    orders_.clear();
    queued_.clear();
    events_.clear();
    active_       = noIndex;
    nextId_       = 1;
    nextSequence_ = 1;
}

eve::OptionalRef<Order> CommandQueue::current() {
    return active_ == noIndex ? eve::OptionalRef<Order>{} : std::ref(orders_[active_]);
}

eve::OptionalRef<const Order> CommandQueue::current() const {
    return active_ == noIndex ? eve::OptionalRef<const Order>{} : std::cref(orders_[active_]);
}

eve::OptionalRef<Order> CommandQueue::find(const std::string& id) {
    const auto it = std::find_if(orders_.begin(), orders_.end(), [&id](const Order& order) { return order.id == id; });
    return it == orders_.end() ? eve::OptionalRef<Order>{} : std::ref(*it);
}

eve::OptionalRef<const Order> CommandQueue::find(const std::string& id) const {
    const auto it = std::find_if(orders_.begin(), orders_.end(), [&id](const Order& order) { return order.id == id; });
    return it == orders_.end() ? eve::OptionalRef<const Order>{} : std::cref(*it);
}

int CommandQueue::queuedCount() const { return static_cast<int>(queued_.size()); }

int CommandQueue::orderCount() const { return static_cast<int>(orders_.size()); }

eve::OptionalRef<Order> CommandQueue::orderAt(int index) {
    if (index < 0 || static_cast<size_t>(index) >= orders_.size()) return {};
    return std::ref(orders_[static_cast<size_t>(index)]);
}

eve::OptionalRef<const Order> CommandQueue::orderAt(int index) const {
    if (index < 0 || static_cast<size_t>(index) >= orders_.size()) return {};
    return std::cref(orders_[static_cast<size_t>(index)]);
}

int CommandQueue::eventCount() const { return static_cast<int>(events_.size()); }

eve::OptionalRef<OrderEvent> CommandQueue::eventAt(int index) {
    if (index < 0 || static_cast<size_t>(index) >= events_.size()) return {};
    return std::ref(events_[static_cast<size_t>(index)]);
}

eve::OptionalRef<const OrderEvent> CommandQueue::eventAt(int index) const {
    if (index < 0 || static_cast<size_t>(index) >= events_.size()) return {};
    return std::cref(events_[static_cast<size_t>(index)]);
}

void CommandQueue::clearEvents() { events_.clear(); }

eve::Result<std::string> CommandQueue::snapshot() const {
    eve::Value::Object root;
    root.emplace("active", active_ == noIndex ? eve::Value() : eve::Value(static_cast<std::int64_t>(active_)));
    root.emplace("nextId", eve::Value(std::to_string(nextId_)));
    root.emplace("nextSequence", eve::Value(std::to_string(nextSequence_)));
    root.emplace("schema", eve::Value(std::string(snapshotSchema)));
    root.emplace("version", eve::Value(snapshotVersion));

    eve::Value::Array queued;
    queued.reserve(queued_.size());
    for (const size_t index : queued_) {
        if (index >= orders_.size() || index > static_cast<size_t>(std::numeric_limits<std::int64_t>::max()))
            return eve::Result<std::string>::failure(eve::Diagnostic::error(eve::DiagnosticCode::ParseError,
                                                                            "queue contains an invalid queued index",
                                                                            "queued", {}, "orders.snapshot"));
        queued.emplace_back(static_cast<std::int64_t>(index));
    }
    root.emplace("queued", eve::Value(std::move(queued)));

    eve::Value::Array orders;
    orders.reserve(orders_.size());
    for (const auto& order : orders_) {
        eve::Value::Object encoded;
        encoded.emplace("elapsedSeconds", eve::Value(order.elapsedSeconds));
        encoded.emplace("id", eve::Value(order.id));
        encoded.emplace("kind", eve::Value(order.kind));
        encoded.emplace("payload", eve::Value(order.payload.values_));
        encoded.emplace("priority", eve::Value(order.priority));
        encoded.emplace("reason", eve::Value(order.reason));
        encoded.emplace("state", eve::Value(stateName(order.state)));
        encoded.emplace("timeoutSeconds", eve::Value(order.timeoutSeconds));
        orders.emplace_back(std::move(encoded));
    }
    root.emplace("orders", eve::Value(std::move(orders)));

    eve::Value::Array events;
    events.reserve(events_.size());
    for (const auto& event : events_) {
        eve::Value::Object encoded;
        encoded.emplace("from", eve::Value(stateName(event.from)));
        encoded.emplace("kind", eve::Value(event.kind));
        encoded.emplace("orderId", eve::Value(event.orderId));
        encoded.emplace("reason", eve::Value(event.reason));
        encoded.emplace("sequence", eve::Value(std::to_string(event.sequence)));
        encoded.emplace("to", eve::Value(stateName(event.to)));
        events.emplace_back(std::move(encoded));
    }
    root.emplace("events", eve::Value(std::move(events)));

    auto encoded = eve::Value(std::move(root)).toJson();
    if (!encoded.ok()) return eve::Result<std::string>::failure(encoded.status());
    return eve::Result<std::string>::success(std::move(encoded).takeValue());
}

eve::Result<void> CommandQueue::restore(std::string_view json) {
    auto parsed = eve::Value::fromJson(json);
    if (!parsed.ok()) return eve::Result<void>::failure(parsed.status());
    eve::Value  snapshotValue = std::move(parsed).takeValue();
    const auto* root          = snapshotValue.getIf<eve::Value::Object>();
    if (!root)
        return eve::Result<void>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::ParseError, "command queue snapshot must be an object", {}, {}, "orders.snapshot"));

    std::string  schema;
    std::int64_t version = 0;
    if (!readObjectMember(*root, "schema", schema) || schema != snapshotSchema ||
        !readObjectMember(*root, "version", version) || version != snapshotVersion)
        return eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::ParseError,
                                                                 "unsupported command queue schema or version",
                                                                 "schema", {}, "orders.snapshot"));

    const auto ordersIt = root->find("orders");
    const auto queuedIt = root->find("queued");
    const auto activeIt = root->find("active");
    const auto eventsIt = root->find("events");
    if (ordersIt == root->end() || queuedIt == root->end() || activeIt == root->end() || eventsIt == root->end() ||
        !ordersIt->second.isArray() || !queuedIt->second.isArray() || !eventsIt->second.isArray())
        return eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::ParseError,
                                                                 "command queue snapshot is missing required arrays",
                                                                 {}, {}, "orders.snapshot"));

    CommandQueue candidate;
    if (!readCounter(*root, "nextId", candidate.nextId_) ||
        !readCounter(*root, "nextSequence", candidate.nextSequence_) || candidate.nextId_ == 0 ||
        candidate.nextSequence_ == 0)
        return eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::ParseError,
                                                                 "command queue snapshot has invalid counters",
                                                                 "counters", {}, "orders.snapshot"));

    const auto&           encodedOrders = *ordersIt->second.getIf<eve::Value::Array>();
    std::map<std::string, std::size_t> ids;
    for (const auto& encoded : encodedOrders) {
        const auto* object = encoded.getIf<eve::Value::Object>();
        if (!object)
            return eve::Result<void>::failure(eve::Diagnostic::error(
                eve::DiagnosticCode::ParseError, "order entry must be an object", "orders", {}, "orders.snapshot"));

        Order        order;
        std::int64_t priority = 0;
        if (!readObjectMember(*object, "id", order.id) || !readObjectMember(*object, "kind", order.kind) ||
            !readObjectMember(*object, "priority", priority) || !readOrderState(*object, "state", order.state) ||
            !readObjectMember(*object, "timeoutSeconds", order.timeoutSeconds) ||
            !readObjectMember(*object, "elapsedSeconds", order.elapsedSeconds) ||
            !readObjectMember(*object, "reason", order.reason))
            return eve::Result<void>::failure(eve::Diagnostic::error(
                eve::DiagnosticCode::ParseError, "order entry has an invalid field", "orders", {}, "orders.snapshot"));
        const auto payloadIt = object->find("payload");
        if (payloadIt == object->end() || !payloadIt->second.isObject())
            return eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::ParseError,
                                                                     "order payload must be an object",
                                                                     "orders.payload", {}, "orders.snapshot"));
        if (priority < std::numeric_limits<int>::min() || priority > std::numeric_limits<int>::max() ||
            order.id.empty() || order.kind.empty() || order.timeoutSeconds < 0.0 || order.elapsedSeconds < 0.0 ||
            !ids.emplace(order.id, candidate.orders_.size()).second)
            return eve::Result<void>::failure(eve::Diagnostic::error(
                eve::DiagnosticCode::ParseError, "order entry violates an invariant", "orders", {}, "orders.snapshot"));

        std::uint64_t idNumber = 0;
        if (!generatedOrderId(order.id, idNumber) || idNumber >= candidate.nextId_)
            return eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::ParseError,
                                                                     "order id does not match the queue counter",
                                                                     "orders.id", {}, "orders.snapshot"));
        order.priority        = static_cast<int>(priority);
        order.payload.values_ = *payloadIt->second.getIf<eve::Value::Object>();
        candidate.orders_.push_back(std::move(order));
    }

    std::vector<bool> queuedMembership(candidate.orders_.size(), false);
    const auto&       encodedQueued = *queuedIt->second.getIf<eve::Value::Array>();
    for (const auto& encodedIndex : encodedQueued) {
        size_t index = 0;
        if (!readIndex(encodedIndex, candidate.orders_.size(), index) || queuedMembership[index] ||
            candidate.orders_[index].state != OrderState::Queued)
            return eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::ParseError,
                                                                     "queued membership violates an invariant",
                                                                     "queued", {}, "orders.snapshot"));
        if (!candidate.queued_.empty()) {
            const size_t previous = candidate.queued_.back();
            if (candidate.orders_[previous].priority < candidate.orders_[index].priority ||
                (candidate.orders_[previous].priority == candidate.orders_[index].priority && previous > index))
                return eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::ParseError,
                                                                         "queued order is not deterministically sorted",
                                                                         "queued", {}, "orders.snapshot"));
        }
        queuedMembership[index] = true;
        candidate.queued_.push_back(index);
    }

    if (activeIt->second.isNull()) {
        candidate.active_ = noIndex;
    } else if (!readIndex(activeIt->second, candidate.orders_.size(), candidate.active_) ||
               candidate.orders_[candidate.active_].state != OrderState::Active) {
        return eve::Result<void>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::ParseError, "active order violates an invariant", "active", {}, "orders.snapshot"));
    }
    for (size_t index = 0; index < candidate.orders_.size(); ++index) {
        const auto state = candidate.orders_[index].state;
        if ((state == OrderState::Queued) != queuedMembership[index] ||
            (state == OrderState::Active) != (candidate.active_ == index))
            return eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::ParseError,
                                                                     "order state and queue membership disagree",
                                                                     "orders", {}, "orders.snapshot"));
    }

    const auto&   encodedEvents    = *eventsIt->second.getIf<eve::Value::Array>();
    std::uint64_t previousSequence = 0;
    std::vector<const OrderEvent*> lastEvent(candidate.orders_.size(), nullptr);
    for (const auto& encoded : encodedEvents) {
        const auto* object = encoded.getIf<eve::Value::Object>();
        if (!object)
            return eve::Result<void>::failure(eve::Diagnostic::error(
                eve::DiagnosticCode::ParseError, "event entry must be an object", "events", {}, "orders.snapshot"));
        OrderEvent  event;
        std::string from;
        std::string to;
        if (!readCounter(*object, "sequence", event.sequence) || !readObjectMember(*object, "orderId", event.orderId) ||
            !readObjectMember(*object, "kind", event.kind) || !readObjectMember(*object, "from", from) ||
            !readObjectMember(*object, "to", to) || !readObjectMember(*object, "reason", event.reason) ||
            !parseOrderState(from, event.from) || !parseOrderState(to, event.to) || event.sequence == 0 ||
            event.sequence <= previousSequence || event.sequence >= candidate.nextSequence_ || event.kind.empty() ||
            !isOrderTransition(event.from, event.to))
            return eve::Result<void>::failure(eve::Diagnostic::error(
                eve::DiagnosticCode::ParseError, "event entry violates an invariant", "events", {}, "orders.snapshot"));
        const auto found = ids.find(event.orderId);
        if (found == ids.end() || candidate.orders_[found->second].kind != event.kind)
            return eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::ParseError,
                                                                     "event does not match its order identity",
                                                                     "events", {}, "orders.snapshot"));
        const auto* previous = lastEvent[found->second];
        if (previous && (previous->to != event.from || event.from == event.to))
            return eve::Result<void>::failure(eve::Diagnostic::error(
                eve::DiagnosticCode::ParseError, "order event history does not form a transition chain", "events", {},
                "orders.snapshot"));
        previousSequence = event.sequence;
        candidate.events_.push_back(std::move(event));
        lastEvent[found->second] = &candidate.events_.back();
    }

    for (std::size_t index = 0; index < lastEvent.size(); ++index) {
        const auto* event = lastEvent[index];
        const auto& order = candidate.orders_[index];
        if (event && (event->to != order.state || event->reason != order.reason))
            return eve::Result<void>::failure(eve::Diagnostic::error(
                eve::DiagnosticCode::ParseError, "last retained event does not match its order state", "events", {},
                "orders.snapshot"));
    }

    *this = std::move(candidate);
    return eve::Result<void>::success(eve::Status::success(eve::StatusCode::Applied));
}

eve::Result<CommandQueueHandleRef> Orders::newQueueHandle() {
    Orders* module = Orders::create();
    return module->queues_.emplace(std::make_unique<CommandQueue>());
}

eve::script::Borrowed<CommandQueue> Orders::resolve(CommandQueueHandleRef reference) noexcept {
    Orders* module = ModuleManager::getInstance<Orders>("Orders");
    if (!module) return {};
    return module->queues_.resolve(reference);
}

eve::Result<void> Orders::release(CommandQueueHandleRef reference) {
    Orders* module = ModuleManager::getInstance<Orders>("Orders");
    if (!module)
        return eve::Result<void>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::StaleHandle, "Orders module is no longer loaded", "queue", {}, "orders"));
    return module->queues_.erase(reference);
}

bool Orders::isStale(CommandQueueHandleRef reference) noexcept {
    if (!reference.isValid()) return false;
    Orders* module = ModuleManager::getInstance<Orders>("Orders");
    return !module || module->queues_.isStale(reference);
}

Module_IMPL(Orders, new Orders());

void Orders::expose(ssq::Table& table) {
    const HSQUIRRELVM vm      = table.getHandle();
    auto              payload = table.addClass<ScriptOrderPayload>(
        "OrderPayload", std::function<ScriptOrderPayload*()>([]() -> ScriptOrderPayload* { return nullptr; }), false);
    payload.addFunc("isStale", [](ScriptOrderPayload* value) { return resolvePayload(value) == nullptr; });
    payload.addFunc("setString", [](ScriptOrderPayload* value, const std::string& key, const std::string& text) {
        requirePayload(value).setString(key, text);
    });
    payload.addFunc("setNumber", [](ScriptOrderPayload* value, const std::string& key, float number) {
        requirePayload(value).setNumber(key, number);
    });
    payload.addFunc("setBool", [](ScriptOrderPayload* value, const std::string& key, bool flag) {
        requirePayload(value).setBool(key, flag);
    });
    payload.addFunc("setNull",
                    [](ScriptOrderPayload* value, const std::string& key) { requirePayload(value).setNull(key); });
    payload.addFunc("setJson", [vm](ScriptOrderPayload* value, const std::string& key, const std::string& json) {
        auto* target = resolvePayload(value);
        return eve::script::projectResult(
            vm, target ? target->setJson(key, json) : eve::Result<void>::failure(stalePayload()));
    });
    payload.addFunc("has", [](ScriptOrderPayload* value, const std::string& key) {
        const auto* target = resolvePayload(value);
        return target && target->has(key);
    });
    payload.addFunc("erase", [vm](ScriptOrderPayload* value, const std::string& key) {
        auto* target = resolvePayload(value);
        return eve::script::projectResult(vm, target ? target->erase(key) : eve::Result<bool>::failure(stalePayload()),
                                          [](bool removed) { return eve::Value(removed); });
    });
    payload.addFunc("clear", [](ScriptOrderPayload* value) { requirePayload(value).clear(); });
    payload.addFunc("getJson", [](ScriptOrderPayload* value, const std::string& key) {
        const auto* target = resolvePayload(value);
        return target ? target->getJson(key) : std::string{};
    });
    payload.addFunc("toJson", [](ScriptOrderPayload* value) {
        const auto* target = resolvePayload(value);
        return target ? target->toJson() : std::string{};
    });

    auto order = table.addClass<ScriptOrder>(
        "Order", std::function<ScriptOrder*()>([]() -> ScriptOrder* { return nullptr; }), false);
    order.addFunc("isStale", [](ScriptOrder* value) { return resolveOrder(value) == nullptr; });
    order.addFunc("getId", [](ScriptOrder* value) {
        const auto* target = resolveOrder(value);
        return target ? target->id : std::string{};
    });
    order.addFunc("getKind", [](ScriptOrder* value) {
        const auto* target = resolveOrder(value);
        return target ? target->kind : std::string{};
    });
    order.addFunc("getPriority", [](ScriptOrder* value) {
        const auto* target = resolveOrder(value);
        return target ? target->priority : 0;
    });
    order.addFunc("getState", [](ScriptOrder* value) {
        const auto* target = resolveOrder(value);
        return target ? stateName(target->state) : std::string{};
    });
    order.addFunc("getTimeout", [](ScriptOrder* value) {
        const auto* target = resolveOrder(value);
        return target ? static_cast<float>(target->timeoutSeconds) : 0.0f;
    });
    order.addFunc("getElapsed", [](ScriptOrder* value) {
        const auto* target = resolveOrder(value);
        return target ? static_cast<float>(target->elapsedSeconds) : 0.0f;
    });
    order.addFunc("getReason", [](ScriptOrder* value) {
        const auto* target = resolveOrder(value);
        return target ? target->reason : std::string{};
    });
    order.addFunc("getPayload", [vm](ScriptOrder* value) -> ssq::Object {
        if (!resolveOrder(value)) return ssq::Object(vm);
        return ownedObservation(vm, ScriptOrderPayload{*value});
    });

    auto event = table.addClass<OrderEvent>(
        "OrderEvent", std::function<OrderEvent*()>([]() -> OrderEvent* { return nullptr; }), false);
    event.addFunc("getSequence",
                  [](OrderEvent* value) { return value ? static_cast<int64_t>(value->sequence) : int64_t{0}; });
    event.addFunc("getSequenceText",
                  [](OrderEvent* value) { return value ? std::to_string(value->sequence) : std::string{}; });
    event.addFunc("getOrderId", [](OrderEvent* value) { return value ? value->orderId : std::string{}; });
    event.addFunc("getKind", [](OrderEvent* value) { return value ? value->kind : std::string{}; });
    event.addFunc("getFrom", [](OrderEvent* value) { return value ? stateName(value->from) : std::string{}; });
    event.addFunc("getTo", [](OrderEvent* value) { return value ? stateName(value->to) : std::string{}; });
    event.addFunc("getReason", [](OrderEvent* value) { return value ? value->reason : std::string{}; });

    // Canonical script ownership path. The returned proxy is an Owned script
    // object (Squirrel release hook); its queue is addressed only by a
    // generation-qualified RuntimeHandleRef and resolves as Borrowed per call.
    auto ownedQueue = table.addClass<ScriptCommandQueue>(
        "OwnedOrderQueue", std::function<ScriptCommandQueue*()>([]() -> ScriptCommandQueue* { return nullptr; }),
        false);
    ownedQueue.addFunc("ownership", [](ScriptCommandQueue*) {
        return std::string(eve::script::objectSemanticName(eve::script::ObjectSemantic::Owned));
    });
    ownedQueue.addFunc("handle",
                       [](ScriptCommandQueue* value) { return value ? value->reference.packed() : std::uint64_t{0}; });
    ownedQueue.addFunc("isStale",
                       [](ScriptCommandQueue* value) { return !value || Orders::isStale(value->reference); });
    ownedQueue.addFunc("release", [vm](ScriptCommandQueue* value) {
        if (!value)
            return eve::script::projectResult(
                vm, eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument,
                                                                      "owned order queue proxy must not be null",
                                                                      "queue", {}, "orders")));
        auto result = Orders::release(value->reference);
        // Retain the coordinates after release so the same script object can
        // report a stale handle and a second release returns StaleHandle.
        return eve::script::projectResult(vm, std::move(result));
    });
    ownedQueue.addFunc("append", [vm](ScriptCommandQueue* value, const std::string& kind, int priority, float timeout) {
        if (!value)
            return eve::script::projectResult(vm,
                                              eve::Result<std::string>::failure(eve::Diagnostic::error(
                                                  eve::DiagnosticCode::InvalidArgument,
                                                  "owned order queue proxy must not be null", "queue", {}, "orders")),
                                              [](std::string&& id) { return eve::Value(std::move(id)); });
        auto queueView = Orders::resolve(value->reference);
        if (!queueView.isBound())
            return eve::script::projectResult(
                vm,
                eve::Result<std::string>::failure(eve::Diagnostic::error(
                    eve::DiagnosticCode::StaleHandle, "owned order queue handle is stale", "queue", {}, "orders")),
                [](std::string&& id) { return eve::Value(std::move(id)); });
        return eve::script::projectResult(vm, queueView->append(kind, priority, timeout),
                                          [](std::string&& id) { return eve::Value(std::move(id)); });
    });
    ownedQueue.addFunc("replace", [vm](ScriptCommandQueue* value, const std::string& kind, int priority, float timeout) {
        if (!value)
            return eve::script::projectResult(vm,
                                              eve::Result<std::string>::failure(eve::Diagnostic::error(
                                                  eve::DiagnosticCode::InvalidArgument,
                                                  "owned order queue proxy must not be null", "queue", {}, "orders")),
                                              [](std::string&& id) { return eve::Value(std::move(id)); });
        auto queueView = Orders::resolve(value->reference);
        if (!queueView.isBound())
            return eve::script::projectResult(
                vm,
                eve::Result<std::string>::failure(eve::Diagnostic::error(
                    eve::DiagnosticCode::StaleHandle, "owned order queue handle is stale", "queue", {}, "orders")),
                [](std::string&& id) { return eve::Value(std::move(id)); });
        return eve::script::projectResult(vm, queueView->replace(kind, priority, timeout),
                                          [](std::string&& id) { return eve::Value(std::move(id)); });
    });
    ownedQueue.addFunc("interrupt", [vm](ScriptCommandQueue* value, const std::string& kind, int priority,
                                         float timeout) {
        if (!value)
            return eve::script::projectResult(vm,
                                              eve::Result<std::string>::failure(eve::Diagnostic::error(
                                                  eve::DiagnosticCode::InvalidArgument,
                                                  "owned order queue proxy must not be null", "queue", {}, "orders")),
                                              [](std::string&& id) { return eve::Value(std::move(id)); });
        auto queueView = Orders::resolve(value->reference);
        if (!queueView.isBound())
            return eve::script::projectResult(
                vm,
                eve::Result<std::string>::failure(eve::Diagnostic::error(
                    eve::DiagnosticCode::StaleHandle, "owned order queue handle is stale", "queue", {}, "orders")),
                [](std::string&& id) { return eve::Value(std::move(id)); });
        return eve::script::projectResult(vm, queueView->interrupt(kind, priority, timeout),
                                          [](std::string&& id) { return eve::Value(std::move(id)); });
    });
    ownedQueue.addFunc("fail", [vm](ScriptCommandQueue* value, const std::string& id, const std::string& reason) {
        if (!value)
            return eve::script::projectResult(
                vm, eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument,
                                                                      "owned order queue proxy must not be null",
                                                                      "queue", {}, "orders")));
        auto queueView = Orders::resolve(value->reference);
        if (!queueView.isBound())
            return eve::script::projectResult(
                vm, eve::Result<void>::failure(eve::Diagnostic::error(
                        eve::DiagnosticCode::StaleHandle, "owned order queue handle is stale", "queue", {}, "orders")));
        return eve::script::projectResult(vm, queueView->fail(id, reason));
    });
    ownedQueue.addFunc("cancel", [vm](ScriptCommandQueue* value, const std::string& id, const std::string& reason) {
        if (!value)
            return eve::script::projectResult(
                vm, eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument,
                                                                      "owned order queue proxy must not be null",
                                                                      "queue", {}, "orders")));
        auto queueView = Orders::resolve(value->reference);
        if (!queueView.isBound())
            return eve::script::projectResult(
                vm, eve::Result<void>::failure(eve::Diagnostic::error(
                        eve::DiagnosticCode::StaleHandle, "owned order queue handle is stale", "queue", {}, "orders")));
        return eve::script::projectResult(vm, queueView->cancel(id, reason));
    });
    ownedQueue.addFunc("current", [vm](ScriptCommandQueue* value) -> ssq::Object {
        return projectOrder(vm, value, [](CommandQueue& queue) { return queue.current(); });
    });
    ownedQueue.addFunc("find", [vm](ScriptCommandQueue* value, const std::string& id) -> ssq::Object {
        return projectOrder(vm, value, [&](CommandQueue& queue) { return queue.find(id); });
    });
    ownedQueue.addFunc("orderAt", [vm](ScriptCommandQueue* value, int index) -> ssq::Object {
        return projectOrder(vm, value, [&](CommandQueue& queue) { return queue.orderAt(index); });
    });
    ownedQueue.addFunc("orderCount", [](ScriptCommandQueue* value) {
        const auto queue = value ? Orders::resolve(value->reference) : eve::script::Borrowed<CommandQueue>{};
        return queue.isBound() ? queue->orderCount() : 0;
    });
    ownedQueue.addFunc("queuedCount", [](ScriptCommandQueue* value) {
        const auto queue = value ? Orders::resolve(value->reference) : eve::script::Borrowed<CommandQueue>{};
        return queue.isBound() ? queue->queuedCount() : 0;
    });
    ownedQueue.addFunc("eventCount", [](ScriptCommandQueue* value) {
        const auto queue = value ? Orders::resolve(value->reference) : eve::script::Borrowed<CommandQueue>{};
        return queue.isBound() ? queue->eventCount() : 0;
    });
    ownedQueue.addFunc("eventAt", [vm](ScriptCommandQueue* value, int index) -> ssq::Object {
        if (!value) return ssq::Object(vm);
        const auto queue = Orders::resolve(value->reference);
        if (!queue.isBound()) return ssq::Object(vm);
        const auto event = queue->eventAt(index);
        return event ? ownedObservation(vm, event->get()) : ssq::Object(vm);
    });
    ownedQueue.addFunc("clearEvents", [](ScriptCommandQueue* value) {
        if (!value) return;
        const auto queue = Orders::resolve(value->reference);
        if (queue.isBound()) queue->clearEvents();
    });
    ownedQueue.addFunc("complete", [vm](ScriptCommandQueue* value, const std::string& id) {
        if (!value)
            return eve::script::projectResult(
                vm, eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument,
                                                                      "owned order queue proxy must not be null",
                                                                      "queue", {}, "orders")));
        auto queueView = Orders::resolve(value->reference);
        if (!queueView.isBound())
            return eve::script::projectResult(
                vm, eve::Result<void>::failure(eve::Diagnostic::error(
                        eve::DiagnosticCode::StaleHandle, "owned order queue handle is stale", "queue", {}, "orders")));
        return eve::script::projectResult(vm, queueView->complete(id));
    });
    ownedQueue.addFunc("snapshot", [vm](ScriptCommandQueue* value) {
        if (!value)
            return eve::script::projectResult(vm,
                                              eve::Result<std::string>::failure(eve::Diagnostic::error(
                                                  eve::DiagnosticCode::InvalidArgument,
                                                  "owned order queue proxy must not be null", "queue", {}, "orders")),
                                              [](std::string&& text) { return eve::Value(std::move(text)); });
        auto queueView = Orders::resolve(value->reference);
        if (!queueView.isBound())
            return eve::script::projectResult(
                vm,
                eve::Result<std::string>::failure(eve::Diagnostic::error(
                    eve::DiagnosticCode::StaleHandle, "owned order queue handle is stale", "queue", {}, "orders")),
                [](std::string&& text) { return eve::Value(std::move(text)); });
        return eve::script::projectResult(vm, queueView->snapshot(),
                                          [](std::string&& text) { return eve::Value(std::move(text)); });
    });
    ownedQueue.addFunc("restore", [vm](ScriptCommandQueue* value, const std::string& json) {
        if (!value)
            return eve::script::projectResult(
                vm, eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument,
                                                                      "owned order queue proxy must not be null",
                                                                      "queue", {}, "orders")));
        auto queueView = Orders::resolve(value->reference);
        if (!queueView.isBound())
            return eve::script::projectResult(
                vm, eve::Result<void>::failure(eve::Diagnostic::error(
                        eve::DiagnosticCode::StaleHandle, "owned order queue handle is stale", "queue", {}, "orders")));
        auto nextContent = std::make_shared<const unsigned char>(0);
        auto restored    = queueView->restore(json);
        if (restored.ok()) value->content = std::move(nextContent);
        return eve::script::projectResult(vm, std::move(restored));
    });
    ownedQueue.addFunc("update", [vm](ScriptCommandQueue* value, float dt) {
        if (!value)
            return eve::script::projectResult(
                vm, eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument,
                                                                      "owned order queue proxy must not be null",
                                                                      "queue", {}, "orders")));
        auto queueView = Orders::resolve(value->reference);
        if (!queueView.isBound())
            return eve::script::projectResult(
                vm, eve::Result<void>::failure(eve::Diagnostic::error(
                        eve::DiagnosticCode::StaleHandle, "owned order queue handle is stale", "queue", {}, "orders")));
        return eve::script::projectResult(vm, queueView->update(dt));
    });
    ownedQueue.addFunc("clear", [](ScriptCommandQueue* value) {
        if (!value) return;
        auto queueView = Orders::resolve(value->reference);
        if (!queueView.isBound()) return;
        auto nextContent = std::make_shared<const unsigned char>(0);
        queueView->clear();
        value->content = std::move(nextContent);
    });

    table.set("CommandQueue", static_cast<const ssq::Object&>(ownedQueue));
    auto cls = table.addClass(name, Orders::create, false);
    expose(cls);
}

void Orders::expose(ssq::Class& cls) {
    cls.addFunc("getName", &Orders::getName);
    cls.addFunc("newQueueOwned", [vm = cls.getHandle()](Orders*) -> ssq::Table {
        auto proxy     = std::make_unique<ScriptCommandQueue>();
        auto reference = Orders::newQueueHandle();
        if (!reference) {
            return eve::script::projectStatusResult(vm, reference.status());
        }
        proxy->reference = std::move(reference).takeValue();
        auto object      = eve::script::makeOwnedSquirrelInstance<ScriptCommandQueue>(vm, std::move(proxy));
        if (!object) {
            return eve::script::projectStatusResult(vm, object.status());
        }
        ssq::Object owned = std::move(object).takeValue();
        auto        result = eve::script::projectStatusResult(vm, eve::Status::success(eve::StatusCode::Applied));
        result.set("value", owned);
        return result;
    });
}

}  // namespace eve::orders
