#pragma once

/**
 * @file Result.h
 * @brief Move-only, checked operation results for the common layer.
 */

#include "common/Status.h"

#include <exception>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#if !defined(ZEROERR_NO_ASSERT)
#define EV_DETAIL_RESULT_ASSERT(cond, message) \
    ::eve::detail::checkResultInvariant((cond), #cond, __FILE__, __LINE__, (message))
#else
#define EV_DETAIL_RESULT_ASSERT(cond, message) ((void)0)
#endif

namespace eve {
namespace detail {

/**
 * @brief Check one Result invariant without instantiating the assertion backend in its caller.
 * @param condition Invariant evaluated once by the caller.
 * @param expression Original expression spelling.
 * @param file Static-lifetime source file name containing the check.
 * @param line Source line containing the check.
 * @param message Synchronous failure context, borrowed only for this call.
 * @throws zeroerr::AssertionData if the invariant fails.
 * @note Runs on the calling thread; the exception borrows the static file name; invokes no callbacks.
 */
EVENGINE_API_FOUNDATION void checkResultInvariant(bool condition, const char* expression, const char* file,
                                                  unsigned line, const char* message);

/**
 * @brief Report a failed expect operation with its Status and caller context.
 * @param status Failed outcome, borrowed during this call.
 * @param message Caller context, borrowed during this call.
 * @param file Static-lifetime source file name containing the check.
 * @param line Source line containing the check.
 * @param assertionsEnabled Assertion policy selected by the calling translation unit.
 * @throws zeroerr::AssertionData; terminates if assertions are disabled by the caller.
 * @note Runs synchronously; the exception borrows the static file name; invokes no callbacks.
 */
[[noreturn]] EVENGINE_API_FOUNDATION void failResultExpectation(const Status& status, std::string_view message,
                                                                const char* file, unsigned line,
                                                                bool assertionsEnabled);

/**
 * @brief Debug-only observation token shared by Result<T> specializations.
 *
 * The token starts active for a newly-created Result. A move transfers its
 * responsibility after payload movement succeeds; a moved-from Result is
 * disarmed. The two bytes remain present in non-assert builds so Result keeps
 * one ABI when a Release engine library is consumed by an assertion-enabled
 * test or tool; observation and move flags update consistently; only runtime checks disappear.
 */
class ResultObservation {
public:
    /** @brief Constructs a ResultObservation. */
    ResultObservation() noexcept = default;

    ResultObservation(const ResultObservation&)            = delete;
    ResultObservation& operator=(const ResultObservation&) = delete;

    /** @brief Start an inactive token used while a Result move is constructed. */
    struct InactiveTag {};
    explicit ResultObservation(InactiveTag) noexcept { mustObserve_ = false; }

#if !defined(ZEROERR_NO_ASSERT)
    ~ResultObservation() noexcept(false) {
        const bool observationSatisfied = !mustObserve_ || observed_;
        EV_DETAIL_RESULT_ASSERT(observationSatisfied,
                                "Result destroyed without checking; inspect it or call ignore() explicitly");
    }
#else
    ~ResultObservation() noexcept = default;
#endif

protected:
    /** @brief Observe. */
    void observe() const noexcept { observed_ = true; }

    /** @brief Check the destination before a move under the caller's assertion policy. */
    template <bool AssertionsEnabled>
    void assertCanBeOverwritten() const {
        if constexpr (AssertionsEnabled) {
            const bool observationSatisfied = !mustObserve_ || observed_;
            checkResultInvariant(observationSatisfied, "!mustObserve_ || observed_", __FILE__, __LINE__,
                                 "move assignment would overwrite an unchecked Result");
        }
    }

    /** @brief Adopt observation from. */
    void adoptObservationFrom(ResultObservation& other) noexcept {
        observed_          = other.observed_;
        mustObserve_       = other.mustObserve_;
        other.mustObserve_ = false;
    }

    /** @brief Drop observation duty; used when a moved-from result is empty. */
    void disarmObservation() noexcept { mustObserve_ = false; }

    /** @brief Require a fresh check after replacing the carried outcome. */
    void requireObservation() noexcept {
        observed_    = false;
        mustObserve_ = true;
    }

private:
    // Do not condition these fields on ZEROERR_NO_ASSERT. Public Result<T>
    // values cross static/shared-library boundaries whose assertion policy may
    // intentionally differ from the consumer (notably Release unit tests).
    mutable bool observed_    = false;
    bool         mustObserve_ = true;
};

template <class T>
using ResultReturn = std::invoke_result_t<T>;

/**
 * @brief True when `From` may convert into `To` only by adding const.
 *
 * Allows `T` → `const T` and `T*` → `const T*`. Dropping const, including
 * `const T*` → `T*`, is rejected so a const Result cannot be widened back
 * into a mutable one. `void` is excluded; `Result<void>` is a separate type.
 */
template <class From, class To>
concept ResultConstConversion = std::is_same_v<To, const From> ||
                                (std::is_pointer_v<From> && std::is_same_v<To, const std::remove_pointer_t<From>*>);

}  // namespace detail

/**
 * @brief Move-only operation result carrying either a value or Status.
 *
 * Every Result is checked in an assertion-enabled build before destruction.
 * Calling `ok`, `status`, `value`, `error`, a composition helper, `ignore`, or
 * `expect` counts as an explicit observation. In release-style builds where
 * `ZEROERR_NO_ASSERT` is defined, observation checks have no branch cost. The
 * small observation token retains a stable ABI and the class remains
 * `[[nodiscard]]` at compile time.
 *
 * `Result<U>` implicitly converts to `Result<T>` when `T` is `U` with added
 * const, including `Result<T*>` → `Result<const T*>`. Returning the const form
 * makes `value()` yield a const view even from a non-const Result, so callers
 * cannot mutate through a read-only operation.
 *
 * Observation belongs to one owner thread; synchronized handoff is supported,
 * but concurrent checking of one shared Result is unsupported. No callbacks run.
 *
 * @tparam T Owning value type. References and void use a different form.
 */
template <class T>
/** @brief Result public API. */
class [[nodiscard("Result must be checked or explicitly ignored")]] Result : private detail::ResultObservation {
    static_assert(!std::is_reference_v<T>, "Result<T> cannot hold a reference; use a handle or value");
    static_assert(!std::is_void_v<T>, "Result<void> has a dedicated specialization");

    template <class U>
    friend class Result;

public:
    /**
     * @brief Construct a successful result owning `value`.
     * @remarks Payload construction may throw. Observation responsibility starts
     *          only after the complete Result exists; failed construction leaves none.
     */
    static Result success(T value) { return Result(Status::success(), std::optional<T>(std::move(value))); }

    /** @brief Construct a successful result with an explicit non-error status. */
    static Result success(T value, Status status) {
        /** @brief Ev assert. */
        EV_DETAIL_RESULT_ASSERT(status.isSuccess(), "Result::success requires a successful Status");
        /** @brief Constructs a Result. */
        return Result(std::move(status), std::optional<T>(std::move(value)));
    }

    /** @brief Construct a failed result from a structured status. */
    static Result failure(Status status) {
        /** @brief Ev assert. */
        EV_DETAIL_RESULT_ASSERT(status.isFailure(), "Result::failure requires a failure Status");
        /** @brief Constructs a Result. */
        return Result(std::move(status), std::nullopt);
    }

    /** @brief Construct a failed result from one structured diagnostic. */
    static Result failure(Diagnostic diagnostic) { return failure(Status::failure(std::move(diagnostic))); }

    Result(const Result&)            = delete;
    Result& operator=(const Result&) = delete;

    /**
     * @brief Move a result and transfer its debug observation responsibility.
     * @throws Any exception from the payload move; the source retains its status and observation duty.
     */
    Result(Result&& other)
        /** @brief Result observation. */
        : detail::ResultObservation(detail::ResultObservation::InactiveTag{}),
          /** @brief Value. */
          value_(std::move(other.value_)) {
        status_ = std::move(other.status_);
        /** @brief Adopt observation from. */
        adoptObservationFrom(other);
    }

    /**
     * @brief Move-assign a result after checking the destination's old result.
     * @remarks In Debug, overwriting an unobserved destination asserts before
     *          either result's observation responsibility is changed. The caller policy is
     *          part of the operation specialization, including mixed Release/assert builds.
     * @throws Any exception from the payload move. The destination then has Failed status
     *         and no value; the source retains its status and observation duty. Payload
     *         contents follow T's exception guarantee. The exception carries the failure detail.
     */
#if !defined(ZEROERR_NO_ASSERT)
    template <bool AssertionsEnabled = true>
#else
    template <bool AssertionsEnabled = false>
#endif
    Result& operator=(Result&& other) {
        if (this == &other) return *this;
        /** @brief Assert can be overwritten. */
        assertCanBeOverwritten<AssertionsEnabled>();
        assignOutcome(other);
        return *this;
    }

    /**
     * @brief Convert a Result into a more const-qualified Result of the same outcome.
     * @param other Source result whose value type converts to `T` by adding const.
     * @remarks Observation responsibility is transferred, matching same-type move.
     * @throws Payload exceptions; the source retains its status and observation duty.
     */
    template <class U>
        requires detail::ResultConstConversion<U, T>
    /** @brief Constructs a Result. */
    Result(Result<U>&& other)
        /** @brief Result observation. */
        : detail::ResultObservation(detail::ResultObservation::InactiveTag{}),
          /** @brief Value. */
          value_(std::optional<T>(std::move(other.value_))) {
        status_ = std::move(other.status_);
        /** @brief Adopt observation from. */
        adoptObservationFrom(other);
    }

    /**
     * @brief Move-assign from a Result whose value converts to `T` by adding const.
     * @param other Source result whose value type converts to `T` by adding const.
     * @throws Payload exceptions with the same basic guarantee as same-type move assignment.
     */
#if !defined(ZEROERR_NO_ASSERT)
    template <class U, bool AssertionsEnabled = true>
#else
    template <class U, bool AssertionsEnabled = false>
#endif
        requires detail::ResultConstConversion<U, T>
    /** @brief Operator =. */
    Result& operator=(Result<U>&& other) {
        /** @brief Assert can be overwritten. */
        assertCanBeOverwritten<AssertionsEnabled>();
        assignOutcome(other);
        return *this;
    }

    /** @brief Whether this result represents a non-failure outcome. */
    bool ok() const noexcept {
        /** @brief Observe. */
        observe();
        return status_.isSuccess() && value_.has_value();
    }

    /** @brief Whether the result owns a value; observing this is a check. */
    bool hasValue() const noexcept {
        /** @brief Observe. */
        observe();
        return status_.isSuccess() && value_.has_value();
    }

    /** @brief Inspect the structured operation status. */
    const Status& status() const noexcept {
        /** @brief Observe. */
        observe();
        return status_;
    }

    /** @brief Inspect the stable operation code. */
    StatusCode code() const noexcept {
        /** @brief Observe. */
        observe();
        return status_.code();
    }

    /** @brief Inspect all diagnostics; this counts as checking the Result. */
    const std::vector<Diagnostic>& diagnostics() const noexcept {
        /** @brief Observe. */
        observe();
        return status_.diagnostics();
    }

    /**
     * @brief Inspect the first diagnostic, or null when none was supplied.
     * @return Borrowed pointer into this Result's Status; nullptr when no diagnostic exists.
     * @ownership Borrowed; the Result owns the diagnostic storage.
     * @nullable Yes.
     * @lifetime Valid until this Result is destroyed or move-assigned.
     * @thread Affine to this Result; no synchronization.
     * @reentrancy Does not invoke callbacks.
     */
    const Diagnostic* error() const noexcept {
        /** @brief Observe. */
        observe();
        return status_.primaryDiagnostic();
    }

    /** @brief Explicit boolean conversion for control-flow checks. */
    explicit operator bool() const noexcept { return ok(); }

    /** @brief Borrow the value from a const lvalue after checking success. */
    const T& value() const& {
        /** @brief Observe. */
        observe();
        [[maybe_unused]] const bool hasSuccessfulValue = status_.isSuccess() && value_.has_value();
        /** @brief Ev assert. */
        EV_DETAIL_RESULT_ASSERT(hasSuccessfulValue, "Result::value requires a successful Result with a value");
        return value_.value();
    }

    /** @brief Borrow the value from a mutable lvalue after checking success. */
    T& value() & {
        /** @brief Observe. */
        observe();
        [[maybe_unused]] const bool hasSuccessfulValue = status_.isSuccess() && value_.has_value();
        /** @brief Ev assert. */
        EV_DETAIL_RESULT_ASSERT(hasSuccessfulValue, "Result::value requires a successful Result with a value");
        return value_.value();
    }

    /** @brief Move the value out after checking success. */
    T&& value() && {
        /** @brief Observe. */
        observe();
        [[maybe_unused]] const bool hasSuccessfulValue = status_.isSuccess() && value_.has_value();
        /** @brief Ev assert. */
        EV_DETAIL_RESULT_ASSERT(hasSuccessfulValue, "Result::value requires a successful Result with a value");
        /** @brief Moves . */
        return std::move(value_.value());
    }

    /** @brief Move the value out and remove it from this Result. */
    T takeValue() && {
        /** @brief Observe. */
        observe();
        [[maybe_unused]] const bool hasSuccessfulValue = status_.isSuccess() && value_.has_value();
        /** @brief Ev assert. */
        EV_DETAIL_RESULT_ASSERT(hasSuccessfulValue, "Result::takeValue requires a successful Result with a value");
        T result = std::move(value_.value());
        value_.reset();
        return result;
    }

    /** @brief Return the value or an explicit alternate value, consuming this Result. */
    T valueOr(T fallback) && {
        /** @brief Observe. */
        observe();
        if (status_.isSuccess() && value_.has_value()) return std::move(value_.value());
        return fallback;
    }

    /**
     * @brief Compose a successful value with a function returning another Result.
     * @param function Invoked with the owned value only on success.
     * @return The function's Result, or this Result's failure status.
     */
    template <class Function>
    /** @brief And then. */
    auto andThen(Function&& function) && -> std::invoke_result_t<Function, T&&> {
        /** @brief Observe. */
        observe();
        using Return = std::invoke_result_t<Function, T&&>;
        if (!status_.isSuccess() || !value_.has_value()) return Return::failure(status_);
        /** @brief Invoke. */
        return std::invoke(std::forward<Function>(function), std::move(value_.value()));
    }

    /**
     * @brief Recover a failure with a function receiving its Status.
     * @param function Invoked only on failure and expected to return Result<T>.
     * @return The recovery result or this successful Result.
     */
    template <class Function>
    /** @brief Or else. */
    Result orElse(Function&& function) && {
        /** @brief Observe. */
        observe();
        if (status_.isSuccess() && value_.has_value()) return std::move(*this);
        /** @brief Invoke. */
        return std::invoke(std::forward<Function>(function), status_);
    }

    /**
     * @brief Explicitly discard this result after documenting the reason.
     * @param reason Human-readable reason for intentionally ignoring the result.
     */
    void ignore(std::string_view reason = {}) const noexcept {
        (void)reason;
        /** @brief Observe. */
        observe();
    }

    /**
     * @brief Require success and move out the value.
     * @param message Context to include in the assertion on failure.
     * @return The owned successful value.
     * @throws zeroerr::AssertionData in assertion-enabled builds on failure.
     */
    T expect(std::string_view message) && {
        /** @brief Observe. */
        observe();
        if (!status_.isSuccess() || !value_.has_value()) {
#if !defined(ZEROERR_NO_ASSERT)
            detail::failResultExpectation(status_, message, __FILE__, __LINE__, true);
#else
            detail::failResultExpectation(status_, message, __FILE__, __LINE__, false);
#endif
        }
        /** @brief Moves . */
        return std::move(value_.value());
    }

private:
    Result(Status status, std::optional<T> value)
        : detail::ResultObservation(detail::ResultObservation::InactiveTag{}),
          status_(std::move(status)),
          value_(std::move(value)) {
        requireObservation();
    }

    template <class U>
    void assignOutcome(Result<U>& other) {
        // Reconstruct to support const and non-assignable payloads. No source
        // status or observation ownership transfers until construction succeeds.
        value_.reset();
        try {
            if (other.value_) value_.emplace(std::move(*other.value_));
        } catch (...) {
            // Empty diagnostics allocate nothing, including on bad_alloc. The
            // already-checked destination must not advertise success without a value.
            status_ = Status(StatusCode::Failed, {});
            throw;
        }
        status_ = std::move(other.status_);
        adoptObservationFrom(other);
    }

    Status           status_;
    std::optional<T> value_;
};

/**
 * @brief Move-only operation result for actions with no value payload.
 */
template <>
/** @brief Result public API. */
class [[nodiscard("Result must be checked or explicitly ignored")]] Result<void> : private detail::ResultObservation {
public:
    /** @brief Construct a successful void result. */
    static Result success() { return Result(Status::success()); }

    /** @brief Construct a successful void result with an explicit status. */
    static Result success(Status status) {
        /** @brief Ev assert. */
        EV_DETAIL_RESULT_ASSERT(status.isSuccess(), "Result::success requires a successful Status");
        /** @brief Constructs a Result. */
        return Result(std::move(status));
    }

    /** @brief Construct a failed void result from a structured status. */
    static Result failure(Status status) {
        /** @brief Ev assert. */
        EV_DETAIL_RESULT_ASSERT(status.isFailure(), "Result::failure requires a failure Status");
        /** @brief Constructs a Result. */
        return Result(std::move(status));
    }

    /** @brief Construct a failed void result from one structured diagnostic. */
    static Result failure(Diagnostic diagnostic) { return failure(Status::failure(std::move(diagnostic))); }

    Result(const Result&)            = delete;
    Result& operator=(const Result&) = delete;

    /** @brief Move a result and transfer its debug observation responsibility. */
    Result(Result&& other)
        /** @brief Result observation. */
        : detail::ResultObservation(detail::ResultObservation::InactiveTag{}), status_(std::move(other.status_)) {
        /** @brief Adopt observation from. */
        adoptObservationFrom(other);
    }

    /** @brief Move-assign after checking the destination's old result. */
#if !defined(ZEROERR_NO_ASSERT)
    template <bool AssertionsEnabled = true>
#else
    template <bool AssertionsEnabled = false>
#endif
    Result& operator=(Result&& other) {
        if (this == &other) return *this;
        /** @brief Assert can be overwritten. */
        assertCanBeOverwritten<AssertionsEnabled>();
        status_ = std::move(other.status_);
        /** @brief Adopt observation from. */
        adoptObservationFrom(other);
        return *this;
    }

    /** @brief Whether this result represents a non-failure outcome. */
    bool ok() const noexcept {
        /** @brief Observe. */
        observe();
        return status_.isSuccess();
    }

    /** @brief Inspect the structured operation status. */
    const Status& status() const noexcept {
        /** @brief Observe. */
        observe();
        return status_;
    }

    /** @brief Inspect the stable operation code. */
    StatusCode code() const noexcept {
        /** @brief Observe. */
        observe();
        return status_.code();
    }

    /** @brief Inspect all diagnostics; this counts as checking the Result. */
    const std::vector<Diagnostic>& diagnostics() const noexcept {
        /** @brief Observe. */
        observe();
        return status_.diagnostics();
    }

    /**
     * @brief Inspect the first diagnostic, or null when none was supplied.
     * @return Borrowed pointer into this Result's Status; nullptr when no diagnostic exists.
     * @ownership Borrowed; the Result owns the diagnostic storage.
     * @nullable Yes.
     * @lifetime Valid until this Result is destroyed or move-assigned.
     * @thread Affine to this Result; no synchronization.
     * @reentrancy Does not invoke callbacks.
     */
    const Diagnostic* error() const noexcept {
        /** @brief Observe. */
        observe();
        return status_.primaryDiagnostic();
    }

    /** @brief Explicit boolean conversion for control-flow checks. */
    explicit operator bool() const noexcept { return ok(); }

    /** @brief Mark a successful void operation as checked. */
    void value() const {
        /** @brief Observe. */
        observe();
        /** @brief Ev assert. */
        EV_DETAIL_RESULT_ASSERT(status_.isSuccess(), "Result<void>::value requires a successful Result");
    }

    /**
     * @brief Explicitly discard this result after documenting the reason.
     * @param reason Human-readable reason for intentionally ignoring the result.
     */
    void ignore(std::string_view reason = {}) const noexcept {
        (void)reason;
        /** @brief Observe. */
        observe();
    }

    /**
     * @brief Require success for a void operation.
     * @param message Context to include in the assertion on failure.
     * @throws zeroerr::AssertionData in assertion-enabled builds on failure.
     */
    void expect(std::string_view message) const {
        /** @brief Observe. */
        observe();
        if (!status_.isSuccess()) {
#if !defined(ZEROERR_NO_ASSERT)
            detail::failResultExpectation(status_, message, __FILE__, __LINE__, true);
#else
            detail::failResultExpectation(status_, message, __FILE__, __LINE__, false);
#endif
        }
    }

private:
    explicit Result(Status status) : status_(std::move(status)) {}

    Status status_;
};

/**
 * @brief True only when every argument Result succeeded, observing all of them.
 *
 * Use this helper for any condition that combines several Results instead of a
 * short-circuiting chain such as `if (!first || !second)`. `||` stops at the first
 * failing operand, so the operands after it are never observed; destroying an
 * unobserved Result asserts in Debug, and when two such destructors run during the
 * same unwinding the second throw terminates the process instead of reporting the
 * intended structured failure. The fold below uses `&` rather than `&&` for exactly
 * that reason: every argument is observed before the answer is computed.
 *
 * @param results One or more Results to observe; pass them as lvalues.
 * @return True when every argument represents a successful outcome.
 * @remarks Evaluation order follows the fold's grouping and is deterministic; the
 *          helper never throws, never allocates, and invokes no callbacks.
 */
template <typename... Results>
/** @brief Every result valid. */
[[nodiscard]] bool everyResultValid(const Results&... results) noexcept {
    static_assert(sizeof...(Results) > 0, "everyResultValid requires at least one Result");
    return (results.ok() & ...);
}

}  // namespace eve

#undef EV_DETAIL_RESULT_ASSERT
