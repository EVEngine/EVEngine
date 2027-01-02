#pragma once
#include "common/Export.h"


#include <algorithm>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "common/Exception.h"

namespace eve::rx {

/**
 * @brief Runtime variant used by the script-facing (Squirrel) streams.
 * The C++ core is templated (Observer<T>/Observable<T>/Subject<T>); the module
 * binds a Value-typed specialization so scripts can push nil/int/float/bool/
 * string/ptr.
 */
class EVENGINE_API_PLATFORM Value {
public:
    /** @brief Type public API. */
    enum class Type { Nil, Int, Float, Bool, String, Ptr };

    Type        type = Type::Nil;
    int64_t     i    = 0;
    double      f    = 0;
    bool        b    = false;
    std::string s;
    void*       p = nullptr;

    /** @brief Constructs a nil value. */
    static Value makeNil() { return {}; }
    /** @brief Constructs an integer value. */
    static Value makeInt(int64_t v) {
        Value x;
        x.type = Type::Int;
        x.i    = v;
        return x;
    }
    /** @brief Constructs a floating-point value. */
    static Value makeFloat(double v) {
        Value x;
        x.type = Type::Float;
        x.f    = v;
        return x;
    }
    /** @brief Constructs a boolean value. */
    static Value makeBool(bool v) {
        Value x;
        x.type = Type::Bool;
        x.b    = v;
        return x;
    }
    /** @brief Constructs a string value (takes ownership). */
    static Value makeString(std::string v) {
        Value x;
        x.type = Type::String;
        x.s    = std::move(v);
        return x;
    }
    /** @brief Constructs a pointer value (borrowed, not owned). */
    static Value makePtr(void* v) {
        Value x;
        x.type = Type::Ptr;
        x.p    = v;
        return x;
    }

    /** @brief Type predicates. */
    bool isNil() const { return type == Type::Nil; }
    bool isInt() const { return type == Type::Int; }
    bool isFloat() const { return type == Type::Float; }
    bool isBool() const { return type == Type::Bool; }
    bool isString() const { return type == Type::String; }
    bool isPtr() const { return type == Type::Ptr; }

    /** @brief Compatibility conversions; unsupported kinds use empty or zero values. */
    int64_t  toInt() const;
    double   toFloat() const;
    bool     toBool() const;
    std::string toString() const;

    /** @brief Value equality across the supported types. */
    bool equals(const Value& o) const;
};

/**
 * @brief RAII-style dispose handle for an active stream subscription.
 * Disposing unsubscribes from the source; move-only.
 */
class Subscription {
public:
    /** @brief Constructs a Subscription. */
    Subscription() = default;
    /** @brief Wraps a dispose callback (usually unsubscribing from a Subject). */
    explicit Subscription(std::function<void()> dispose) : dispose_(std::move(dispose)) {}
    Subscription(const Subscription&) = delete;
    Subscription& operator=(const Subscription&) = delete;
    /** @brief Constructs a Subscription. */
    Subscription(Subscription&& other) noexcept : dispose_(std::move(other.dispose_)), disposed_(other.disposed_) {
        other.dispose_  = nullptr;
        other.disposed_ = true;
    }
    /** @brief Operator =. */
    Subscription& operator=(Subscription&& other) noexcept {
        if (this != &other) {
            /** @brief Dispose. */
            dispose();
            dispose_  = std::move(other.dispose_);
            disposed_ = other.disposed_;
            other.dispose_  = nullptr;
            other.disposed_ = true;
        }
        return *this;
    }
    /** @brief Releases Subscription resources. */
    ~Subscription() { dispose(); }

    /** @brief Runs the dispose callback once; idempotent. */
    void dispose() {
        if (disposed_) return;
        disposed_ = true;
        if (auto fn = std::move(dispose_)) fn();
    }
    /** @brief True once dispose() has run (or the handle was moved from). */
    bool isDisposed() const { return disposed_; }

private:
    friend struct ScriptSubscription;
    void detach() noexcept {
        disposed_ = true;
        dispose_  = nullptr;
    }
    std::function<void()> dispose_;
    bool                  disposed_ = false;
};

/**
 * @brief Callback bundle pushed to a subscriber.
 * Once error() or completed() fires the observer is stopped and later
 * notifications are ignored.
 */
template <typename T>
/** @brief Observer public API. */
class Observer {
public:
    using NextFn      = std::function<void(const T&)>;
    using ErrorFn     = std::function<void(const std::string&)>;
    using CompletedFn = std::function<void()>;

    /** @brief Value callback. */
    NextFn      onNext;
    /** @brief Error callback (terminal). */
    ErrorFn     onError;
    /** @brief Completion callback (terminal). */
    CompletedFn onCompleted;

    /** @brief True after error()/completed() (or setStopped()). */
    bool isStopped() const { return stopped_; }
    /** @brief Manually marks the observer stopped (used by operators). */
    void setStopped() const { stopped_ = true; }

    /** @brief Delivers a value unless stopped. */
    void next(const T& v) const {
        if (!stopped_ && onNext) onNext(v);
    }
    /** @brief Delivers a terminal error and stops. */
    void error(const std::string& e) const {
        if (stopped_) return;
        stopped_ = true;
        if (onError) onError(e);
    }
    /** @brief Delivers a terminal completion and stops. */
    void completed() const {
        if (stopped_) return;
        stopped_ = true;
        if (onCompleted) onCompleted();
    }

private:
    mutable bool stopped_ = false;
};

namespace detail {

// Operators share these closure types per output T instead of generating new
// std::function managers/invokers at every lambda expression. Keep separate
// Observer copies, matching the original error/completion lambda captures.
template <typename T>
struct ForwardError {
    Observer<T> out;
    void        operator()(const std::string& error) const { out.error(error); }
};

template <typename T>
struct ForwardCompleted {
    Observer<T> out;
    void        operator()() const { out.completed(); }
};

}  // namespace detail

/**
 * @brief Push-based stream source. Operators return a new (caller-owned)
 * Observable; subscribe() returns a Subscription used to cancel.
 */
template <typename T>
/** @brief Observable public API. */
class Observable {
public:
    /** @brief Releases Observable resources. */
    virtual ~Observable() = default;

    /** @brief Subscribes with a full observer; returns a cancel handle. */
    virtual Subscription subscribe(Observer<T> obs) = 0;

    /** @brief Subscribes with a value callback only. */
    Subscription subscribe(typename Observer<T>::NextFn next) {
        Observer<T> obs;
        obs.onNext = std::move(next);
        /** @brief Subscribe. */
        return subscribe(std::move(obs));
    }
    /** @brief Subscribes with value/error/completed callbacks. */
    Subscription subscribe(typename Observer<T>::NextFn next,
                           typename Observer<T>::ErrorFn error,
                           typename Observer<T>::CompletedFn completed) {
        Observer<T> obs;
        obs.onNext      = std::move(next);
        obs.onError     = std::move(error);
        obs.onCompleted = std::move(completed);
        /** @brief Subscribe. */
        return subscribe(std::move(obs));
    }

    /** @brief Passes values through only when pred(v) is true. */
    Observable<T>* filter(std::function<bool(const T&)> pred);
    /** @brief Transforms each value with fn. */
    template <typename R>
    /** @brief Map. */
    Observable<R>* map(std::function<R(const T&)> fn);
    /** @brief Emits at most the first n values, then completes. */
    Observable<T>* take(int n);
    /** @brief Drops the first n values. */
    Observable<T>* skip(int n);
    /** @brief Emits only the first value, then completes. */
    Observable<T>* first();
    /** @brief Stops the stream when `other` emits or completes. */
    Observable<T>* takeUntil(Observable<T>* other);
    /** @brief Suppresses consecutive duplicate values (uses operator==). */
    Observable<T>* distinctUntilChanged();
};

/** @brief Internal: observable built directly from a subscribe function. */
template <typename T>
/** @brief AnonymousObservable public API. */
class AnonymousObservable : public Observable<T> {
public:
    /** @brief Constructs a AnonymousObservable. */
    explicit AnonymousObservable(std::function<Subscription(Observer<T>)> fn)
        /** @brief Fn. */
        : fn_(std::move(fn)) {}
    /** @brief Subscribe. */
    Subscription subscribe(Observer<T> obs) override { return fn_(std::move(obs)); }

private:
    std::function<Subscription(Observer<T>)> fn_;
};

// ---- Operators ----
template <typename T>
/** @brief Filter. */
Observable<T>* Observable<T>::filter(std::function<bool(const T&)> pred) {
    auto* self = this;
    return new AnonymousObservable<T>([self, pred](Observer<T> out) {
        Observer<T> in;
        in.onNext = [out, pred](const T& v) {
            if (pred(v)) out.next(v);
        };
        in.onError     = detail::ForwardError<T>{out};
        in.onCompleted = detail::ForwardCompleted<T>{out};
        return self->subscribe(std::move(in));
    });
}

template <typename T>
template <typename R>
/** @brief Map. */
Observable<R>* Observable<T>::map(std::function<R(const T&)> fn) {
    auto* self = this;
    return new AnonymousObservable<R>([self, fn](Observer<R> out) {
        Observer<T> in;
        in.onNext = [out, fn](const T& v) { out.next(fn(v)); };
        in.onError     = detail::ForwardError<R>{out};
        in.onCompleted = detail::ForwardCompleted<R>{out};
        return self->subscribe(std::move(in));
    });
}

template <typename T>
/** @brief Take. */
Observable<T>* Observable<T>::take(int n) {
    auto* self = this;
    return new AnonymousObservable<T>([self, n](Observer<T> out) {
        if (n <= 0) {
            out.completed();
            return Subscription{};
        }
        const auto  downstream = std::make_shared<Observer<T>>(std::move(out));
        auto remaining = std::make_shared<int>(n);
        Observer<T> in;
        in.onNext = [downstream, remaining](const T& v) {
            if (*remaining <= 0) return;
            *remaining -= 1;
            downstream->next(v);
            if (*remaining == 0) downstream->completed();
        };
        in.onError     = [downstream](const std::string& error) { downstream->error(error); };
        in.onCompleted = [downstream] { downstream->completed(); };
        return self->subscribe(std::move(in));
    });
}

template <typename T>
/** @brief Skip. */
Observable<T>* Observable<T>::skip(int n) {
    auto* self = this;
    return new AnonymousObservable<T>([self, n](Observer<T> out) {
        auto remaining = std::make_shared<int>(n);
        Observer<T> in;
        in.onNext = [out, remaining](const T& v) {
            if (*remaining > 0) {
                *remaining -= 1;
                return;
            }
            out.next(v);
        };
        in.onError     = detail::ForwardError<T>{out};
        in.onCompleted = detail::ForwardCompleted<T>{out};
        return self->subscribe(std::move(in));
    });
}

template <typename T>
/** @brief First. */
Observable<T>* Observable<T>::first() {
    return take(1);
}

template <typename T>
/** @brief Take until. */
Observable<T>* Observable<T>::takeUntil(Observable<T>* other) {
    auto* self = this;
    return new AnonymousObservable<T>([self, other](Observer<T> out) {
        const auto  downstream = std::make_shared<Observer<T>>(std::move(out));
        Observer<T> in;
        in.onNext      = [downstream](const T& v) { downstream->next(v); };
        in.onError     = [downstream](const std::string& error) { downstream->error(error); };
        in.onCompleted = [downstream] { downstream->completed(); };
        auto src = std::make_shared<Subscription>(self->subscribe(std::move(in)));

        Observer<T> stopper;
        stopper.onNext = [downstream, src](const T&) {
            downstream->completed();
            src->dispose();
        };
        stopper.onCompleted = [downstream, src] {
            downstream->completed();
            src->dispose();
        };
        auto stop = std::make_shared<Subscription>(other->subscribe(std::move(stopper)));

        /** @brief Subscription. */
        return Subscription([src, stop]() mutable {
            src->dispose();
            stop->dispose();
        });
    });
}

template <typename T>
/** @brief Distinct until changed. */
Observable<T>* Observable<T>::distinctUntilChanged() {
    auto* self = this;
    return new AnonymousObservable<T>([self](Observer<T> out) {
        auto last = std::make_shared<T>();
        auto has  = std::make_shared<bool>(false);
        Observer<T> in;
        in.onNext = [out, last, has](const T& v) {
            if (*has && *last == v) return;
            *has  = true;
            *last = v;
            out.next(v);
        };
        in.onError     = detail::ForwardError<T>{out};
        in.onCompleted = detail::ForwardCompleted<T>{out};
        return self->subscribe(std::move(in));
    });
}

/**
 * @brief Multicast push-based stream: both an Observable and a push source.
 * Subscription and terminal state are synchronized. Callers serialize notifications
 * when observers require ordered delivery; callbacks run outside the state lock.
 */
template <typename T>
/** @brief Subject public API. */
class Subject : public Observable<T> {
public:
    using Observable<T>::subscribe;
    /** @brief Construct an empty active subject with independent subscription state. */
    Subject()                          = default;
    Subject(const Subject&)            = delete;
    Subject& operator=(const Subject&) = delete;
    /** @brief Releases Subject resources. */
    ~Subject() override = default;

    /** @brief Registers an observer; returns a Subscription that unregisters it. */
    Subscription subscribe(Observer<T> obs) override {
        auto slot = std::make_shared<Slot>();
        slot->observer = std::move(obs);
        {
            std::unique_lock lock(state_->mutex);
            if (state_->stopped) {
                const auto error = state_->error;
                lock.unlock();
                if (error)
                    slot->observer.error(*error);
                else
                    slot->observer.completed();
                return {};
            }
            state_->slots.push_back(slot);
        }
        return Subscription([state = std::weak_ptr<State>(state_), weakSlot = std::weak_ptr<Slot>(slot)] {
            const auto activeState = state.lock();
            const auto activeSlot  = weakSlot.lock();
            if (!activeState || !activeSlot) return;
            std::lock_guard lock(activeState->mutex);
            std::erase(activeState->slots, activeSlot);
        });
    }

    /** @brief Pushes a value to every registered observer. */
    void onNext(const T& v) { emit(Notification::Next, std::addressof(v)); }
    /** @brief Pushes a terminal error and stops the subject. */
    void onError(const std::string& e) { emit(Notification::Error, nullptr, &e); }
    /** @brief Pushes a terminal completion and stops the subject. */
    void onCompleted() { emit(Notification::Completed); }

    /** @brief True while at least one live observer is registered. */
    bool hasObservers() const { return observerCount() != 0; }
    /** @brief Number of live (non-disposed) observers. */
    int observerCount() const {
        std::lock_guard lock(state_->mutex);
        return static_cast<int>(state_->slots.size());
    }

private:
    struct Slot {
        Observer<T> observer;
    };
    struct State {
        std::mutex                         mutex;
        std::vector<std::shared_ptr<Slot>> slots;
        bool                               stopped = false;
        std::optional<std::string>         error;
    };

    // The set of notifications is fixed: avoid three std::function closure
    // managers/invokers per T merely to select the observer method.
    enum class Notification { Next, Error, Completed };

    void emit(Notification notification, const T* value = nullptr, const std::string* error = nullptr) {
        std::vector<std::shared_ptr<Slot>> copy;
        {
            std::lock_guard lock(state_->mutex);
            if (state_->stopped) return;
            if (notification == Notification::Next) {
                copy = state_->slots;
            } else {
                if (error) state_->error = *error;
                state_->stopped = true;
                copy.swap(state_->slots);
            }
        }
        for (auto& s : copy) {
            Observer<T> snapshot = s->observer;
            switch (notification) {
                case Notification::Next: snapshot.next(*value); break;
                case Notification::Error: snapshot.error(*error); break;
                case Notification::Completed: snapshot.completed(); break;
            }
        }
    }

    std::shared_ptr<State> state_ = std::make_shared<State>();
};

/**
 * @brief Subject that replays the latest value to every new subscriber.
 * setValue()/onNext() update the stored value and push it to observers.
 */
template <typename T>
/** @brief BehaviorSubject public API. */
class BehaviorSubject : public Observable<T> {
public:
    using Observable<T>::subscribe;
    /** @brief Creates a subject with an initial (replayed) value. */
    explicit BehaviorSubject(T initial) : latest_(std::move(initial)) {}

    /** @brief Replays the latest value, then subscribes the observer. */
    Subscription subscribe(Observer<T> obs) override {
        T latest;
        bool replay = false;
        {
            /** @brief Locks . */
            std::lock_guard<std::mutex> lock(mu_);
            if (!completed_) {
                latest = latest_;
                replay = true;
            }
        }
        if (replay) obs.next(latest);
        return base_.subscribe(std::move(obs));
    }

    /** @brief Current stored value. */
    T getValue() const {
        /** @brief Locks . */
        std::lock_guard<std::mutex> lock(mu_);
        return latest_;
    }
    /** @brief Stores a new value and pushes it to observers. */
    void setValue(T v) {
        T emitted;
        {
            /** @brief Locks . */
            std::lock_guard<std::mutex> lock(mu_);
            latest_ = std::move(v);
            emitted = latest_;
        }
        base_.onNext(emitted);
    }
    /** @brief Alias of setValue(). */
    void onNext(T v) { setValue(std::move(v)); }
    /** @brief Stops replay and delivers a terminal error. */
    void onError(const std::string& e) {
        {
            /** @brief Locks . */
            std::lock_guard<std::mutex> lock(mu_);
            completed_ = true;
        }
        base_.onError(e);
    }
    /** @brief Stops replay and delivers a terminal completion. */
    void onCompleted() {
        {
            /** @brief Locks . */
            std::lock_guard<std::mutex> lock(mu_);
            completed_ = true;
        }
        base_.onCompleted();
    }
    /** @brief True while at least one live observer is registered. */
    bool hasObservers() const { return base_.hasObservers(); }

private:
    mutable std::mutex  mu_;
    T                   latest_;
    bool                completed_ = false;
    Subject<T>          base_;
};

/**
 * @brief Subject that buffers up to `capacity` values (0 = unlimited) and
 * replays the buffer to every new subscriber.
 */
template <typename T>
/** @brief ReplaySubject public API. */
class ReplaySubject : public Observable<T> {
public:
    using Observable<T>::subscribe;
    /** @brief Creates a replaying subject with the given buffer capacity. */
    explicit ReplaySubject(int capacity = 0) : capacity_(capacity) {}

    /** @brief Replays buffered values, then subscribes the observer. */
    Subscription subscribe(Observer<T> obs) override {
        std::vector<T> replay;
        {
            /** @brief Locks . */
            std::lock_guard<std::mutex> lock(mu_);
            replay = buffer_;
        }
        for (const auto& v : replay)
            if (!obs.isStopped()) obs.next(v);
        return base_.subscribe(std::move(obs));
    }

    /** @brief Buffers and pushes a new value to observers. */
    void onNext(T v) {
        T emitted = v;
        {
            /** @brief Locks . */
            std::lock_guard<std::mutex> lock(mu_);
            buffer_.push_back(std::move(v));
            if (capacity_ > 0 && static_cast<int>(buffer_.size()) > capacity_)
                buffer_.erase(buffer_.begin());
        }
        base_.onNext(emitted);
    }
    /** @brief Delivers a terminal error to observers. */
    void onError(const std::string& e) {
        base_.onError(e);
    }
    /** @brief Delivers a terminal completion to observers. */
    void onCompleted() {
        base_.onCompleted();
    }
    /** @brief True while at least one live observer is registered. */
    bool hasObservers() const { return base_.hasObservers(); }

private:
    mutable std::mutex mu_;
    std::vector<T>     buffer_;
    int                capacity_;
    Subject<T>         base_;
};

/**
 * @brief Observable value backed by a BehaviorSubject.
 * get() returns the current value; set() stores and pushes it to subscribers.
 */
template <typename T>
/** @brief ReactiveProperty public API. */
class ReactiveProperty {
public:
    /** @brief Creates a property with an initial value. */
    explicit ReactiveProperty(T initial = T()) : subject_(std::move(initial)) {}

    /** @brief Current value. */
    T get() const { return subject_.getValue(); }
    /** @brief Stores a new value and notifies subscribers. */
    void set(T v) { subject_.setValue(std::move(v)); }

    /** @brief Subscribes with a full observer or a value callback. */
    Subscription subscribe(Observer<T> obs) { return subject_.subscribe(std::move(obs)); }
    /** @brief Subscribe. */
    Subscription subscribe(typename Observer<T>::NextFn next) { return subject_.subscribe(std::move(next)); }

    /** @brief Underlying behavior subject / observable view. */
    BehaviorSubject<T>* asSubject() { return &subject_; }
    /** @brief As observable. */
    Observable<T>*      asObservable() { return &subject_; }

private:
    BehaviorSubject<T> subject_;
};

}  // namespace eve::rx
