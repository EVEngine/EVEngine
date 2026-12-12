#include "physics/action/ActionCollisionIgnoreState.h"

#include "common/Capability.h"
#include "physics/Body3D.h"
#include "physics/World3D.h"

#include <utility>

namespace eve::physics::action_adapter {

ActionCollisionIgnoreState::ActionCollisionIgnoreState(World3D& world, ActionCollisionPairResolver resolver)
    : world_(&world), worldLifetime_(world.queryLifetime_), worldHandle_(world.runtimeHandle()),
      resolver_(std::move(resolver)) {}

ActionCollisionIgnoreState::~ActionCollisionIgnoreState() { setEnabled(false); }

bool ActionCollisionIgnoreState::enabled() const {
    for (std::size_t index = 0; index < cap::listenerCount<eve::action::IActionStateWindowSink>(); ++index)
        if (cap::listenerAt<eve::action::IActionStateWindowSink>(index) == this) return true;
    return false;
}

void ActionCollisionIgnoreState::setEnabled(bool value) {
    if (!value) {
        cap::removeListener<eve::action::IActionStateWindowSink>(this);
        releaseAll();
    } else if (!enabled()) {
        cap::addListener<eve::action::IActionStateWindowSink>(this);
    }
}

bool ActionCollisionIgnoreState::supports(eve::action::ActionStateWindowKind kind) const noexcept {
    return kind == eve::action::ActionStateWindowKind::CollisionIgnore;
}

World3D* ActionCollisionIgnoreState::liveWorld() const noexcept {
    auto lifetime = worldLifetime_.lock();
    if (!lifetime || !world_ || !world_->isValid() || world_->runtimeHandle() != worldHandle_) return nullptr;
    return world_;
}

Result<ActionCollisionIgnoreState::PairKey> ActionCollisionIgnoreState::resolvePair(
    ecs::EntityHandle subject, std::string_view channel) const {
    if (!liveWorld())
        return Result<PairKey>::failure(
            Diagnostic::error(DiagnosticCode::StaleHandle, "collision world is no longer live", "world"));
    if (!resolver_)
        return Result<PairKey>::failure(
            Diagnostic::error(DiagnosticCode::NotFound, "collision pair resolver is unavailable", "resolver"));
    auto pair = resolver_(subject, channel);
    if (!pair) return Result<PairKey>::failure(pair.status());
    if (!pair.value().first.isValid() || !pair.value().second.isValid() ||
        pair.value().first.world != worldHandle_ || pair.value().second.world != worldHandle_)
        return Result<PairKey>::failure(Diagnostic::error(
            DiagnosticCode::InvalidArgument, "collision pair must contain two links owned by this world", "pair"));
    PairKey key{pair.value().first.body, pair.value().second.body};
    if (key.first == key.second)
        return Result<PairKey>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "collision pair bodies must be distinct", "pair"));
    if (key.second < key.first) std::swap(key.first, key.second);
    return Result<PairKey>::success(key);
}

Result<void> ActionCollisionIgnoreState::enter(const eve::action::ActionStateWindowBinding& binding,
                                                const eve::action::ActionTimelineEvent& event,
                                                const eve::action::ActionNotifyContext& context) {
    if (!supports(binding.kind))
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::Unsupported, "physics adapter does not own this window kind", "kind"));
    std::optional<ecs::EntityHandle> subject;
    if (binding.targetIndex) {
        if (*binding.targetIndex >= context.targets.size())
            return Result<void>::failure(
                Diagnostic::error(DiagnosticCode::NotFound, "collision target index is unavailable", "targetIndex"));
        subject = context.targets[*binding.targetIndex];
    } else {
        subject = context.source;
    }
    if (!subject)
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::NotFound, "collision window has no source or target", "subject"));
    auto pair = resolvePair(*subject, binding.resource);
    if (!pair) return Result<void>::failure(pair.status());
    const PairKey key = std::move(pair).takeValue();

    World3D* world  = liveWorld();
    Body3D*  first  = world ? world->findBody(key.first) : nullptr;
    Body3D*  second = world ? world->findBody(key.second) : nullptr;
    if (!world || !first || !second)
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::StaleHandle, "collision pair became stale during enter", "pair"));

    const ActiveKey activeKey{context.executionId, event.itemId.format()};
    const auto [active, inserted] = active_.try_emplace(activeKey, key);
    if (!inserted) {
        if (active->second == key) return Result<void>::success(Status::success(StatusCode::NoOp));
        return Result<void>::failure(Diagnostic::error(
            DiagnosticCode::Conflict, "collision-window key resolves to a different body pair", "itemId"));
    }

    auto existing  = pairs_.end();
    bool addedPair = false;
    try {
        auto [entry, insertedPair] = pairs_.try_emplace(key);
        existing                   = entry;
        addedPair                  = insertedPair;
        if (addedPair) {
            entry->second.restoreEnabled = world->isBodyPairCollisionEnabled(first, second);
            if (entry->second.restoreEnabled) world->setBodyPairCollisionEnabled(first, second, false);
        }
        ++entry->second.owners;
    } catch (...) {
        if (addedPair) pairs_.erase(existing);
        active_.erase(active);
        throw;
    }
    return Result<void>::success(Status::success(StatusCode::Applied));
}

Result<void> ActionCollisionIgnoreState::exit(const eve::action::ActionStateWindowBinding& binding,
                                               const eve::action::ActionTimelineEvent& event,
                                               const eve::action::ActionNotifyContext& context) {
    if (!supports(binding.kind))
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::Unsupported, "physics adapter does not own this window kind", "kind"));
    const ActiveKey activeKey{context.executionId, event.itemId.format()};
    const auto activeFound = active_.find(activeKey);
    if (activeFound == active_.end()) return Result<void>::success(Status::success(StatusCode::NoOp));
    const PairKey pairKey = activeFound->second;
    active_.erase(activeFound);
    const auto pairFound = pairs_.find(pairKey);
    if (pairFound == pairs_.end()) return Result<void>::success(Status::success(StatusCode::NoOp));
    if (pairFound->second.owners > 1) {
        --pairFound->second.owners;
    } else {
        restorePair(pairFound->first, pairFound->second);
        pairs_.erase(pairFound);
    }
    return Result<void>::success(Status::success(StatusCode::Applied));
}

void ActionCollisionIgnoreState::restorePair(const PairKey& key, const PairState& state) noexcept {
    World3D* world = liveWorld();
    Body3D* first = world ? world->findBody(key.first) : nullptr;
    Body3D* second = world ? world->findBody(key.second) : nullptr;
    if (first && second && world->isBodyPairCollisionEnabled(first, second) != state.restoreEnabled)
        world->setBodyPairCollisionEnabled(first, second, state.restoreEnabled);
}

void ActionCollisionIgnoreState::releaseAll() noexcept {
    for (const auto& [key, state] : pairs_) restorePair(key, state);
    active_.clear();
    pairs_.clear();
}

Result<void> ActionCollisionIgnoreState::shutdown() {
    const bool changed = !active_.empty() || !pairs_.empty();
    setEnabled(false);
    return Result<void>::success(Status::success(changed ? StatusCode::Applied : StatusCode::NoOp));
}

}  // namespace eve::physics::action_adapter
