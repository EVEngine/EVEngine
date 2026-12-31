#pragma once
#include <memory>
namespace eve {
class LifetimeOwner;
/** @brief Owner-thread lifetime observation; cannot retain or access its owner. */
class LifetimeWitness {
    friend class LifetimeOwner;
    std::weak_ptr<const void> state_;

public:
    /** @brief Construct an invalid witness. */
    LifetimeWitness() = default;
    /** @brief Query original owner liveness; owner-thread only. */
    [[nodiscard]] bool isAlive() const noexcept { return !state_.expired(); }
    /** @brief Test identity of two issued witnesses without testing liveness.
     * @return True for the same original owner, even after teardown. A default witness matches nothing.
     * @thread Owner thread only; never dereferences or retains either owner.
     */
    [[nodiscard]] bool hasSameOwner(const LifetimeWitness& other) const noexcept {
        const std::weak_ptr<const void> empty;
        const bool                      issued = empty.owner_before(state_) || state_.owner_before(empty);
        return issued && !state_.owner_before(other.state_) && !other.state_.owner_before(state_);
    }
};
/** @brief Sole owner of an opaque lifetime record; copying is forbidden. */
class LifetimeOwner {
    std::shared_ptr<const void> state_ = std::make_shared<const unsigned char>(0);

public:
    /** @brief Allocate a lifetime record at owner construction. */
    LifetimeOwner()                                = default;
    LifetimeOwner(const LifetimeOwner&)            = delete;
    LifetimeOwner& operator=(const LifetimeOwner&) = delete;
    /** @brief Invalidate witnesses without callbacks. */
    void reset() noexcept { state_.reset(); }
    /** @brief Copy a witness without granting shared ownership. */
    [[nodiscard]] LifetimeWitness witness() const noexcept {
        LifetimeWitness result;
        result.state_ = state_;
        return result;
    }
};
}  // namespace eve
