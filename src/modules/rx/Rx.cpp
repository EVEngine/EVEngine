#include "rx/Rx.h"
#include "common/ScriptBinding.h"

#include "common/SquirrelBinding.h"
#include "common/SquirrelOwnership.h"
#include "platform_event/PlatformEvent.h"

#include <simplesquirrel/simplesquirrel.hpp>

#include <squirrel.h>

#include <limits>
#include <unordered_map>
#include <utility>

namespace eve::rx {

// ---------------------------------------------------------------------------
// Value conversion helpers.
// ---------------------------------------------------------------------------
int64_t Value::toInt() const {
    switch (type) {
        case Type::Int: return i;
        case Type::Float: {
            constexpr auto minimum = static_cast<double>(std::numeric_limits<std::int64_t>::min());
            if (!(f >= minimum && f < -minimum)) return 0;
            return static_cast<std::int64_t>(f);
        }
        case Type::Bool: return b ? 1 : 0;
        case Type::String:
            try {
                return static_cast<int64_t>(std::stoll(s));
            } catch (...) {
                return 0;
            }
        default: return 0;
    }
}

double Value::toFloat() const {
    switch (type) {
        case Type::Int: return static_cast<double>(i);
        case Type::Float: return f;
        case Type::Bool: return b ? 1.0 : 0.0;
        case Type::String:
            try {
                return std::stod(s);
            } catch (...) {
                return 0.0;
            }
        default: return 0.0;
    }
}

bool Value::toBool() const {
    switch (type) {
        case Type::Int: return i != 0;
        case Type::Float: return f != 0.0;
        case Type::Bool: return b;
        case Type::String: return !s.empty();
        case Type::Ptr: return p != nullptr;
        default: return false;
    }
}

std::string Value::toString() const {
    switch (type) {
        case Type::Int: return std::to_string(i);
        case Type::Float: return std::to_string(f);
        case Type::Bool: return b ? "true" : "false";
        case Type::String: return s;
        case Type::Ptr: return "ptr";
        default: return "";
    }
}

bool Value::equals(const Value& o) const {
    if (type != o.type) return false;
    switch (type) {
        case Type::Int: return i == o.i;
        case Type::Float: return f == o.f;
        case Type::Bool: return b == o.b;
        case Type::String: return s == o.s;
        case Type::Ptr: return p == o.p;
        default: return true;
    }
}

}  // namespace eve::rx

// ---------------------------------------------------------------------------
// ssq::detail specializations so Value can cross the Squirrel boundary in
// bound method parameters / return values. Declared here so all bindings in
// this TU instantiate against them.
// ---------------------------------------------------------------------------
namespace ssq {
namespace detail {

template <>
inline void pushValue(HSQUIRRELVM vm, const eve::rx::Value& v) {
    switch (v.type) {
        case eve::rx::Value::Type::Nil: sq_pushnull(vm); break;
        case eve::rx::Value::Type::Int: sq_pushinteger(vm, static_cast<SQInteger>(v.i)); break;
        case eve::rx::Value::Type::Float: sq_pushfloat(vm, static_cast<SQFloat>(v.f)); break;
        case eve::rx::Value::Type::Bool: sq_pushbool(vm, v.b ? SQTrue : SQFalse); break;
        case eve::rx::Value::Type::String:
            sq_pushstring(vm, v.s.c_str(), static_cast<SQInteger>(v.s.size()));
            break;
        case eve::rx::Value::Type::Ptr: sq_pushuserpointer(vm, v.p); break;
    }
}

template <>
inline eve::rx::Value popValue(HSQUIRRELVM vm, SQInteger index) {
    switch (sq_gettype(vm, index)) {
        case OT_NULL: return eve::rx::Value::makeNil();
        case OT_INTEGER: {
            SQInteger i = 0;
            sq_getinteger(vm, index, &i);
            return eve::rx::Value::makeInt(static_cast<int64_t>(i));
        }
        case OT_FLOAT: {
            SQFloat f = 0;
            sq_getfloat(vm, index, &f);
            return eve::rx::Value::makeFloat(static_cast<double>(f));
        }
        case OT_BOOL: {
            SQBool b = SQFalse;
            sq_getbool(vm, index, &b);
            return eve::rx::Value::makeBool(b == SQTrue);
        }
        case OT_STRING: {
            const SQChar* s = nullptr;
            SQInteger     size = 0;
            sq_getstringandsize(vm, index, &s, &size);
            return eve::rx::Value::makeString(s ? std::string(s, static_cast<std::size_t>(size)) : std::string{});
        }
        case OT_USERPOINTER: {
            SQUserPointer p = nullptr;
            sq_getuserpointer(vm, index, &p);
            return eve::rx::Value::makePtr(p);
        }
        default: return eve::rx::Value::makeNil();
    }
}

}  // namespace detail
}  // namespace ssq

namespace eve::rx {

struct ScriptSubscription {
    explicit ScriptSubscription(Subscription subscription) : subscription(std::move(subscription)) {}

    // Existing scripts may discard the handle and keep listening. In script,
    // disposal is explicit and the active registration belongs to the source.
    ~ScriptSubscription() { subscription.detach(); }

    Subscription subscription;
};

namespace {

using ObservableV = Observable<Value>;
using SubjectV    = Subject<Value>;

template <class T>
struct ScriptSource {
    explicit ScriptSource(std::shared_ptr<T> source) : source(std::move(source)) {}

    std::shared_ptr<T> source;
};

using ScriptObservable = ScriptSource<ObservableV>;
using ScriptSubject    = ScriptSource<SubjectV>;
using ScriptBehavior   = ScriptSource<BehaviorSubject<Value>>;
using ScriptReplay     = ScriptSource<ReplaySubject<Value>>;
using ScriptProperty   = ScriptSource<ReactiveProperty<Value>>;

class RxVmState {
public:
    static RxVmState& get(HSQUIRRELVM vm) {
        if (sq_getsharedreleasehook(vm) == &release) return *static_cast<RxVmState*>(sq_getsharedforeignptr(vm));

        auto candidate           = std::make_unique<RxVmState>();
        candidate->previousHook_ = sq_getsharedreleasehook(vm);
        candidate->previousData_ = sq_getsharedforeignptr(vm);
        sq_setsharedforeignptr(vm, candidate.get());
        sq_setsharedreleasehook(vm, &release);
        return *candidate.release();
    }

    std::shared_ptr<ssq::Function> retain(HSQUIRRELVM vm, const ssq::Object& callback) {
        // Root against the binding's owning VM instead of a coroutine that
        // may be collected before the observable emits its next value.
        ssq::Object rooted(vm);
        rooted.getRaw() = callback.getRaw();
        sq_addref(vm, &rooted.getRaw());
        auto function = std::make_shared<ssq::Function>(rooted.toFunction());
        std::erase_if(callbacks_, [](const auto& entry) { return entry.expired(); });
        callbacks_.push_back(function);
        return function;
    }

    std::shared_ptr<SubjectV> event(const std::string& name) {
        auto& subject = events_[name];
        if (!subject) subject = std::make_shared<SubjectV>();
        return subject;
    }

    void pump(platform_event::PlatformEvent* events) {
        if (!events) return;
        while (auto message = events->pollOwned()) {
            const auto found = events_.find(message->name);
            if (found == events_.end()) continue;
            const auto subject = found->second;
            const auto data    = std::find_if(message->args.begin(), message->args.end(), [](const auto& argument) {
                return argument.type == platform_event::Variant::Type::String;
            });
            subject->onNext(Value::makeString(data == message->args.end() ? std::string{} : data->s));
        }
    }

private:
    static SQInteger release(SQUserPointer pointer, SQInteger size) noexcept {
        auto context = std::unique_ptr<RxVmState>(static_cast<RxVmState*>(pointer));
        // Squirrel calls its shared-state hook before destroying the ref
        // table. Release every VM root while sq_release can still use it.
        for (const auto& weak : context->callbacks_)
            if (const auto callback = weak.lock()) callback->reset();
        const auto previousHook = context->previousHook_;
        const auto previousData = context->previousData_;
        context.reset();
        return previousHook ? previousHook(previousData, size) : 0;
    }

    std::unordered_map<std::string, std::shared_ptr<SubjectV>> events_;
    std::vector<std::weak_ptr<ssq::Function>>                  callbacks_;
    SQRELEASEHOOK                                              previousHook_ = nullptr;
    SQUserPointer                                              previousData_ = nullptr;
};

struct StackReset {
    HSQUIRRELVM vm;
    SQInteger   top;
    ~StackReset() { sq_settop(vm, top); }
};

template <bool WantResult, class... Args>
Value callScript(const ssq::Function& function, const Args&... arguments) {
    if (function.isEmpty()) return Value::makeNil();
    const auto vm = function.getHandle();
    if constexpr (WantResult) {
        const StackReset restore{vm, sq_gettop(vm)};
        if (SQ_SUCCEEDED(script::callFunctionResult(vm, function.getRaw(), script::rootTable, arguments...)))
            return ssq::detail::popValue<Value>(vm, -1);
    } else {
        (void)script::callFunction(vm, function.getRaw(), script::rootTable, arguments...);
    }
    return Value::makeNil();
}

bool isClosure(const ssq::Object& value) {
    if (value.isEmpty()) return false;
    const auto type = value.getType();
    return type == ssq::Type::CLOSURE || type == ssq::Type::NATIVECLOSURE;
}

Observer<Value> makeObserver(HSQUIRRELVM vm, const ssq::Object& next, const ssq::Object& error,
                             const ssq::Object& completed) {
    auto&           context = RxVmState::get(vm);
    Observer<Value> observer;
    if (isClosure(next))
        observer.onNext = [fn = context.retain(vm, next)](const Value& value) { callScript<false>(*fn, value); };
    if (isClosure(error))
        observer.onError = [fn = context.retain(vm, error)](const std::string& value) {
            callScript<false>(*fn, Value::makeString(value));
        };
    if (isClosure(completed)) observer.onCompleted = [fn = context.retain(vm, completed)] { callScript<false>(*fn); };
    return observer;
}

template <class Wrapper, class... Args>
ssq::Object own(HSQUIRRELVM vm, Args&&... args) {
    auto result = script::makeOwnedSquirrelInstance(vm, std::make_unique<Wrapper>(std::forward<Args>(args)...));
    if (!result.ok()) throw Exception("Could not create an owned Rx object");
    return std::move(result).takeValue();
}

template <class Wrapper>
std::function<Wrapper*()> useFactory() {
    return []() -> Wrapper* { throw Exception("Use an Rx factory or an observable operator"); };
}

std::shared_ptr<ObservableV> keepSource(std::shared_ptr<ObservableV> source, ObservableV* operation) {
    return std::shared_ptr<ObservableV>(operation, [source = std::move(source)](ObservableV* value) { delete value; });
}

ObservableV* distinct(ObservableV& source) {
    return new AnonymousObservable<Value>([upstream = &source](Observer<Value> downstream) {
        const auto      last = std::make_shared<std::optional<Value>>();
        Observer<Value> observer;
        observer.onNext = [downstream, last](const Value& value) {
            if (*last && last->value().equals(value)) return;
            *last = value;
            downstream.next(value);
        };
        observer.onError     = detail::ForwardError<Value>{downstream};
        observer.onCompleted = detail::ForwardCompleted<Value>{downstream};
        return upstream->subscribe(std::move(observer));
    });
}

template <class Wrapper>
void bindSubscriberMethods(ssq::Class& cls) {
    const auto vm = cls.getHandle();
    cls.addFunc("subscribe", [vm](Wrapper* self, const ssq::Object& next) {
        const auto source = self->source;
        return own<ScriptSubscription>(vm, source->subscribe(makeObserver(vm, next, {}, {})));
    });
    cls.addFunc("subscribe3",
                [vm](Wrapper* self, const ssq::Object& next, const ssq::Object& error, const ssq::Object& completed) {
                    const auto source = self->source;
                    return own<ScriptSubscription>(vm, source->subscribe(makeObserver(vm, next, error, completed)));
                });
}

template <class Wrapper>
void bindCommon(ssq::Class& cls) {
    bindSubscriberMethods<Wrapper>(cls);
    const auto vm = cls.getHandle();
    cls.addFunc("map", [vm](Wrapper* self, const ssq::Function& fn) {
        const auto source   = self->source;
        auto       callback = RxVmState::get(vm).retain(vm, fn);
        return own<ScriptObservable>(
            vm, keepSource(source, source->template map<Value>([callback = std::move(callback)](const Value& value) {
                return callScript<true>(*callback, value);
            })));
    });
    cls.addFunc("filter", [vm](Wrapper* self, const ssq::Function& fn) {
        const auto source   = self->source;
        auto       callback = RxVmState::get(vm).retain(vm, fn);
        return own<ScriptObservable>(
            vm, keepSource(source, source->filter([callback = std::move(callback)](const Value& value) {
                return callScript<true>(*callback, value).toBool();
            })));
    });
    cls.addFunc("take", [vm](Wrapper* self, int n) {
        return own<ScriptObservable>(vm, keepSource(self->source, self->source->take(n)));
    });
    cls.addFunc("skip", [vm](Wrapper* self, int n) {
        return own<ScriptObservable>(vm, keepSource(self->source, self->source->skip(n)));
    });
    cls.addFunc("first", [vm](Wrapper* self) {
        return own<ScriptObservable>(vm, keepSource(self->source, self->source->first()));
    });
    cls.addFunc("distinctUntilChanged", [vm](Wrapper* self) {
        return own<ScriptObservable>(vm, keepSource(self->source, distinct(*self->source)));
    });
}

template <class Wrapper>
void bindPushMethods(ssq::Class& cls) {
    cls.addFunc("onNext", [](Wrapper* self, const Value& value) {
        const auto source = self->source;
        source->onNext(value);
    });
    cls.addFunc("onError", [](Wrapper* self, const std::string& error) {
        const auto source = self->source;
        source->onError(error);
    });
    cls.addFunc("onCompleted", [](Wrapper* self) {
        const auto source = self->source;
        source->onCompleted();
    });
    cls.addFunc("hasObservers", [](const Wrapper* self) { return self->source->hasObservers(); });
}

}  // namespace

class Rx final : public Module {
public:
    Module_REG(Rx);
};

Module_IMPL(Rx, new Rx());

void Rx::expose(ssq::Table& table) {
    auto cls = table.addClass(name, Rx::create, false);
    expose(cls);

    auto obs = table.addClass<ScriptObservable>("Observable", useFactory<ScriptObservable>(), true);
    bindCommon<ScriptObservable>(obs);

    auto subject = table.addClass<ScriptSubject>("Subject", useFactory<ScriptSubject>(), true);
    bindPushMethods<ScriptSubject>(subject);
    bindCommon<ScriptSubject>(subject);

    auto behavior = table.addClass<ScriptBehavior>("BehaviorSubject", useFactory<ScriptBehavior>(), true);
    bindPushMethods<ScriptBehavior>(behavior);
    behavior.addFunc("getValue", [](const ScriptBehavior* self) { return self->source->getValue(); });
    behavior.addFunc("setValue", [](ScriptBehavior* self, const Value& value) {
        const auto source = self->source;
        source->setValue(value);
    });
    bindCommon<ScriptBehavior>(behavior);

    auto replay = table.addClass<ScriptReplay>("ReplaySubject", useFactory<ScriptReplay>(), true);
    bindPushMethods<ScriptReplay>(replay);
    bindCommon<ScriptReplay>(replay);

    auto property = table.addClass<ScriptProperty>("ReactiveProperty", useFactory<ScriptProperty>(), true);
    property.addFunc("get", [](const ScriptProperty* self) { return self->source->get(); });
    property.addFunc("set", [](ScriptProperty* self, const Value& value) {
        const auto source = self->source;
        source->set(value);
    });
    bindSubscriberMethods<ScriptProperty>(property);

    auto sub = table.addClass<ScriptSubscription>("Subscription", useFactory<ScriptSubscription>(), true);
    sub.addFunc("dispose", [](ScriptSubscription* self) { self->subscription.dispose(); });
    sub.addFunc("isDisposed", [](const ScriptSubscription* self) { return self->subscription.isDisposed(); });
}

void Rx::expose(ssq::Class& cls) {
    const auto vm = cls.getHandle();
    cls.addFunc("getName", &Rx::getName);
    cls.addFunc("newSubject", [vm](Rx*) { return own<ScriptSubject>(vm, std::make_shared<SubjectV>()); });
    cls.addFunc("newBehaviorSubject", [vm](Rx*, const Value& initial) {
        return own<ScriptBehavior>(vm, std::make_shared<BehaviorSubject<Value>>(initial));
    });
    cls.addFunc("newReplaySubject", [vm](Rx*, int capacity) {
        return own<ScriptReplay>(vm, std::make_shared<ReplaySubject<Value>>(capacity));
    });
    cls.addFunc("newProperty", [vm](Rx*, const Value& initial) {
        return own<ScriptProperty>(vm, std::make_shared<ReactiveProperty<Value>>(initial));
    });
    cls.addFunc("fromEvent", [vm](Rx*, const std::string& name) {
        return own<ScriptObservable>(vm, RxVmState::get(vm).event(name));
    });
    cls.addFunc("pump", [vm](Rx*, platform_event::PlatformEvent* events) { RxVmState::get(vm).pump(events); });
}

}  // namespace eve::rx
