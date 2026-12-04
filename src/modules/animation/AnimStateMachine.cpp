#include "animation/AnimStateMachine.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>
#include "animation/AnimClip.h"
#include "animation/AnimPlayer.h"
#include "animation/AnimPose.h"
#include "animation/AnimSkeleton.h"
#include "animation/AnimSyncGroup.h"
#include "animation/AnimTrail.h"
#include "animation/AnimationTime.h"
#include "common/Capability.h"
#include "common/Exception.h"
#include "common/IStateProvider.h"
#include "graphics/Graphics.h"

// AnimStateMachine.cpp
namespace eve::animation {
namespace {

std::vector<AnimStateMachine *> &machines() {
    static std::vector<AnimStateMachine *> instances;
    return instances;
}

double stateNumber(const StateValue &v) { return v.isInt() ? static_cast<double>(v.asInt()) : v.asDouble(); }

/** @brief IStateProvider over every live AnimStateMachine (module registry). */
class AnimStateProvider final : public eve::caps::IStateProvider {
public:
    const char *stateKind() const override { return "anim"; }

    Result<Value> capture() override {
        StateValue arr = StateValue::array();
        for (AnimStateMachine *m : machines()) {
            StateValue sv;
            if (!m->captureState(sv))
                return Result<Value>::failure(Diagnostic::error(DiagnosticCode::Failed, "animation capture failed"));
            arr.pushBack(std::move(sv));
        }
        return Result<Value>::success(toCanonicalStateValue(arr));
    }

    Result<void> restore(const Value &value) override {
        const StateValue in = toLegacyStateValue(value);
        if (!in.isArray()) {
            return Result<void>::failure(
                Diagnostic::error(DiagnosticCode::InvalidArgument, "anim: expected array of state machines"));
        }
        const size_t n = std::min(in.arraySize(), machines().size());
        for (size_t i = 0; i < n; ++i) {
            std::string error;
            if (!machines()[i]->restoreState(in.at(i), &error))
                return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument, error));
        }
        return Result<void>::success();
    }

    Result<void> resetToDefaults() override {
        for (AnimStateMachine *m : machines()) {
            if (!m->resetToDefaults())
                return Result<void>::failure(Diagnostic::error(DiagnosticCode::Failed, "animation reset failed"));
        }
        return Result<void>::success();
    }
};

struct Register {
    Register() {
        static AnimStateProvider provider;
        eve::cap::addListener<eve::caps::IStateProvider>(&provider);
    }
} g_register;

}  // namespace

AnimStateMachine::AnimStateMachine(AnimSkeleton *skeleton) : skeleton_(skeleton) {
    if (!skeleton_) throw Exception("AnimStateMachine: skeleton is null");
    pose_.resize(skeleton_->getBoneCount());
    fromPose_.resize(skeleton_->getBoneCount());
    toPose_.resize(skeleton_->getBoneCount());
    skeleton_->applyBindPose(&pose_);
    machines().push_back(this);
}

AnimStateMachine::~AnimStateMachine() {
    machines().erase(std::remove(machines().begin(), machines().end(), this), machines().end());
}

void AnimStateMachine::requireState(const std::string &name) const {
    if (states_.find(name) == states_.end()) {
        throw Exception("AnimStateMachine: unknown state '%s'", name.c_str());
    }
}

AnimStateMachine::Transition &AnimStateMachine::requireTransition(int id) {
    if (id < 0 || id >= static_cast<int>(transitions_.size())) {
        throw Exception("AnimStateMachine: invalid transition id %d", id);
    }
    return transitions_[static_cast<size_t>(id)];
}

AnimStateMachine::FloatOp AnimStateMachine::parseFloatOp(const std::string &op) {
    if (op == ">") return FloatOp::Gt;
    if (op == ">=") return FloatOp::Ge;
    if (op == "<") return FloatOp::Lt;
    if (op == "<=") return FloatOp::Le;
    if (op == "==") return FloatOp::Eq;
    if (op == "!=") return FloatOp::Ne;
    throw Exception("AnimStateMachine: unknown float op '%s'", op.c_str());
}

void AnimStateMachine::addState(const std::string &name, AnimClip *clip) {
    if (name.empty()) throw Exception("AnimStateMachine.addState: name empty");
    if (!clip) throw Exception("AnimStateMachine.addState: clip is null");
    if (states_.count(name)) {
        throw Exception("AnimStateMachine.addState: duplicate state '%s'", name.c_str());
    }
    states_[name] = State{name, clip};
    stateOrder_.push_back(name);
}

void AnimStateMachine::setEntry(const std::string &name) {
    requireState(name);
    currentState_ = name;
    stateTime_    = 0.f;
    blending_     = false;
    started_      = true;
    states_[name].clip->sample(0.f, &pose_, skeleton_);
}

bool AnimStateMachine::hasState(const std::string &name) const { return states_.count(name) > 0; }

int AnimStateMachine::addTransition(const std::string &from, const std::string &to, float blendSeconds) {
    requireState(from);
    requireState(to);
    if (blendSeconds < 0.f) {
        throw Exception("AnimStateMachine.addTransition: blendSeconds must be >= 0");
    }
    Transition tr;
    tr.from         = from;
    tr.to           = to;
    tr.blendSeconds = blendSeconds;
    transitions_.push_back(tr);
    return static_cast<int>(transitions_.size()) - 1;
}

void AnimStateMachine::addFloatCondition(int transitionId, const std::string &param, const std::string &op,
                                         float threshold) {
    if (param.empty()) throw Exception("AnimStateMachine.addFloatCondition: param empty");
    Transition &tr = requireTransition(transitionId);
    Condition   c;
    c.kind      = CondKind::Float;
    c.param     = param;
    c.op        = parseFloatOp(op);
    c.threshold = threshold;
    tr.conditions.push_back(c);
    floats_.emplace(param, 0.f);
}

void AnimStateMachine::addBoolCondition(int transitionId, const std::string &param, bool value) {
    if (param.empty()) throw Exception("AnimStateMachine.addBoolCondition: param empty");
    Transition &tr = requireTransition(transitionId);
    Condition   c;
    c.kind      = CondKind::Bool;
    c.param     = param;
    c.boolValue = value;
    tr.conditions.push_back(c);
    bools_.emplace(param, false);
}

void AnimStateMachine::addTriggerCondition(int transitionId, const std::string &param) {
    if (param.empty()) throw Exception("AnimStateMachine.addTriggerCondition: param empty");
    Transition &tr = requireTransition(transitionId);
    Condition   c;
    c.kind  = CondKind::Trigger;
    c.param = param;
    tr.conditions.push_back(c);
    triggers_.emplace(param, false);
}

void AnimStateMachine::setExitTime(int transitionId, float normalizedTime) {
    Transition &tr = requireTransition(transitionId);
    tr.exitTime    = clampf(normalizedTime, 0.f, 1.f);
    tr.hasExitTime = true;
}

void AnimStateMachine::setHasExitTime(int transitionId, bool enabled) {
    requireTransition(transitionId).hasExitTime = enabled;
}

void AnimStateMachine::setFloat(const std::string &name, float value) { floats_[name] = value; }

float AnimStateMachine::getFloat(const std::string &name) const {
    auto it = floats_.find(name);
    return it == floats_.end() ? 0.f : it->second;
}

void AnimStateMachine::setBool(const std::string &name, bool value) { bools_[name] = value; }

bool AnimStateMachine::getBool(const std::string &name) const {
    auto it = bools_.find(name);
    return it == bools_.end() ? false : it->second;
}

void AnimStateMachine::setTrigger(const std::string &name) { triggers_[name] = true; }

void AnimStateMachine::resetTrigger(const std::string &name) { triggers_[name] = false; }

AnimPose *AnimStateMachine::getPose() { return &pose_; }

bool AnimStateMachine::conditionsMet(const Transition &tr) const {
    for (const Condition &c : tr.conditions) {
        switch (c.kind) {
            case CondKind::Float: {
                const float v  = getFloat(c.param);
                bool        ok = false;
                switch (c.op) {
                    case FloatOp::Gt: ok = v > c.threshold; break;
                    case FloatOp::Ge: ok = v >= c.threshold; break;
                    case FloatOp::Lt: ok = v < c.threshold; break;
                    case FloatOp::Le: ok = v <= c.threshold; break;
                    case FloatOp::Eq: ok = std::fabs(v - c.threshold) < 1e-5f; break;
                    case FloatOp::Ne: ok = std::fabs(v - c.threshold) >= 1e-5f; break;
                }
                if (!ok) return false;
                break;
            }
            case CondKind::Bool: {
                if (getBool(c.param) != c.boolValue) return false;
                break;
            }
            case CondKind::Trigger: {
                auto it = triggers_.find(c.param);
                if (it == triggers_.end() || !it->second) return false;
                break;
            }
        }
    }
    return true;
}

bool AnimStateMachine::tryTransition() {
    if (currentState_.empty() || blending_) return false;
    const State &cur  = states_.at(currentState_);
    const float  dur  = cur.clip ? cur.clip->getDuration() : 0.f;
    const float  norm = dur > 1e-8f ? clampf(stateTime_ / dur, 0.f, 1.f) : 1.f;

    for (const Transition &tr : transitions_) {
        if (tr.from != currentState_) continue;
        if (tr.hasExitTime && norm < tr.exitTime) continue;
        if (!conditionsMet(tr)) continue;

        // Consume triggers used by this transition.
        for (const Condition &c : tr.conditions) {
            if (c.kind == CondKind::Trigger) triggers_[c.param] = false;
        }

        nextState_     = tr.to;
        blendDuration_ = tr.blendSeconds;
        blendElapsed_  = 0.f;
        stateTime_     = 0.f;
        if (blendDuration_ <= 1e-6f) {
            currentState_ = nextState_;
            blending_     = false;
            states_.at(currentState_).clip->sample(0.f, &pose_, skeleton_);
        } else {
            // Switch logical state immediately; pose cross-fades from previous.
            fromPose_.copyFrom(&pose_);
            currentState_ = nextState_;
            blending_     = true;
            states_.at(currentState_).clip->sample(0.f, &toPose_, skeleton_);
            pose_.blendFrom(&fromPose_, &toPose_, 0.f);
        }
        return true;
    }
    return false;
}

std::string AnimStateMachine::getEventName(int index) const {
    return index >= 0 && index < getEventCount() ? events_[static_cast<size_t>(index)].name : std::string{};
}

std::string AnimStateMachine::getEventPayload(int index) const {
    return index >= 0 && index < getEventCount() ? events_[static_cast<size_t>(index)].payload : std::string{};
}

void AnimStateMachine::updateUnchecked(float dt) {
    if (dt < 0.f) throw Exception("AnimStateMachine.update: dt must be >= 0");
    events_.clear();
    if (!started_) {
        if (!stateOrder_.empty())
            setEntry(stateOrder_.front());
        else
            return;
    }
    if (currentState_.empty()) return;

    const float previousTime = stateTime_;
    if (blending_) {
        blendElapsed_ += dt;
        stateTime_ += dt;
        const State &dst = states_.at(currentState_);
        dst.clip->sample(stateTime_, &toPose_, skeleton_);
        dst.clip->collectNotifies(previousTime, stateTime_, dst.clip->getLoop(), events_);
        float t = blendDuration_ > 1e-8f ? blendElapsed_ / blendDuration_ : 1.f;
        if (t >= 1.f) {
            blending_ = false;
            pose_.copyFrom(&toPose_);
        } else {
            // Keep fromPose frozen at transition start for stable crossfade.
            pose_.blendFrom(&fromPose_, &toPose_, t);
        }
        // Allow chained transitions after blend completes next frame.
        if (!blending_) tryTransition();
        return;
    }

    stateTime_ += dt;
    const State &st = states_.at(currentState_);
    st.clip->sample(stateTime_, &pose_, skeleton_);
    st.clip->collectNotifies(previousTime, stateTime_, st.clip->getLoop(), events_);
    tryTransition();
}

eve::Result<void> AnimStateMachine::advance(const eve::SimulationStep &step) {
    if (step.delta.nanoseconds() < 0)
        return eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument,
                                                                 "animation state-machine delta must be non-negative"));
    if (hasLastTick_ && step.tick <= lastTick_)
        return eve::Result<void>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::Conflict, "animation state-machine tick must advance monotonically"));

    const float dt = static_cast<float>(step.delta.seconds());
    if (!std::isfinite(dt))
        return eve::Result<void>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::InvalidArgument, "animation state-machine delta is outside float range"));
    updateUnchecked(dt);
    lastTick_    = step.tick;
    hasLastTick_ = true;
    return eve::Result<void>::success(eve::Status::success(eve::StatusCode::Applied));
}

void AnimStateMachine::update(float dt) {
    auto duration = eve::Duration::fromSeconds(dt);
    if (!duration) {
        duration.ignore("legacy animation state-machine update received an invalid duration");
        return;
    }
    auto nextTick = hasLastTick_ ? lastTick_.incremented() : std::optional<eve::SimulationTick>(eve::SimulationTick(1));
    if (!nextTick) {
        eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvariantViolation,
                                                          "animation state-machine simulation tick overflow"))
            .ignore("legacy animation state-machine update tick overflow");
        return;
    }
    advance({*nextTick, std::move(duration).takeValue()}).ignore("legacy animation state-machine update facade");
}

bool AnimStateMachine::captureState(StateValue &out) const {
    out = StateValue::object();
    out.set("currentState", StateValue::string(currentState_));
    out.set("nextState", StateValue::string(nextState_));
    out.set("stateTime", StateValue::number(stateTime_));
    out.set("blendDuration", StateValue::number(blendDuration_));
    out.set("blendElapsed", StateValue::number(blendElapsed_));
    out.set("blending", StateValue::boolean(blending_));
    out.set("started", StateValue::boolean(started_));
    out.set("hasSimulationTick", StateValue::boolean(hasLastTick_));
    out.set("simulationTick", StateValue::string(std::to_string(lastTick_.value())));

    StateValue floats = StateValue::object();
    for (const auto &kv : floats_) floats.set(kv.first, StateValue::number(kv.second));
    out.set("floats", std::move(floats));

    StateValue bools = StateValue::object();
    for (const auto &kv : bools_) bools.set(kv.first, StateValue::boolean(kv.second));
    out.set("bools", std::move(bools));

    StateValue triggers = StateValue::object();
    for (const auto &kv : triggers_) triggers.set(kv.first, StateValue::boolean(kv.second));
    out.set("triggers", std::move(triggers));
    return true;
}

bool AnimStateMachine::restoreState(const StateValue &in, std::string *err) {
    if (!in.isObject()) {
        if (err) *err = "anim: state is not an object";
        return false;
    }
    const StateValue *current = in.find("currentState");
    const StateValue *started = in.find("started");
    if (!current || !current->isString() || !started || !started->isBool()) {
        if (err) *err = "anim: missing currentState/started";
        return false;
    }
    const std::string stateName  = current->asString();
    const bool        wasStarted = started->asBool();
    if (wasStarted && !stateName.empty() && !hasState(stateName)) {
        if (err) *err = "anim: unknown state '" + stateName + "'";
        return false;
    }

    eve::SimulationTick restoredTick    = eve::SimulationTick::zero();
    bool                restoredHasTick = false;
    if (const StateValue *hasTick = in.find("hasSimulationTick"); hasTick && hasTick->isBool())
        restoredHasTick = hasTick->asBool();
    if (restoredHasTick) {
        const StateValue *tick = in.find("simulationTick");
        if (!tick || !tick->isString()) {
            if (err) *err = "anim: missing simulationTick";
            return false;
        }
        try {
            std::size_t         parsed = 0;
            const std::uint64_t value  = std::stoull(tick->asString(), &parsed);
            if (parsed != tick->asString().size()) throw std::invalid_argument("trailing characters");
            restoredTick = eve::SimulationTick(value);
        } catch (...) {
            if (err) *err = "anim: invalid simulationTick";
            return false;
        }
    }

    floats_.clear();
    bools_.clear();
    triggers_.clear();

    if (const StateValue *floats = in.find("floats"); floats && floats->isObject()) {
        for (const auto &key : floats->keys()) {
            const StateValue *v = floats->find(key);
            if (v && (v->isInt() || v->isFloat())) floats_[key] = static_cast<float>(stateNumber(*v));
        }
    }
    if (const StateValue *bools = in.find("bools"); bools && bools->isObject()) {
        for (const auto &key : bools->keys()) {
            const StateValue *v = bools->find(key);
            if (v && v->isBool()) bools_[key] = v->asBool();
        }
    }
    if (const StateValue *triggers = in.find("triggers"); triggers && triggers->isObject()) {
        for (const auto &key : triggers->keys()) {
            const StateValue *v = triggers->find(key);
            if (v && v->isBool()) triggers_[key] = v->asBool();
        }
    }

    currentState_ = stateName;
    if (const StateValue *ns = in.find("nextState"); ns && ns->isString()) nextState_ = ns->asString();
    if (const StateValue *st = in.find("stateTime"); st && (st->isInt() || st->isFloat()))
        stateTime_ = static_cast<float>(stateNumber(*st));
    if (const StateValue *bd = in.find("blendDuration"); bd && (bd->isInt() || bd->isFloat()))
        blendDuration_ = static_cast<float>(stateNumber(*bd));
    if (const StateValue *be = in.find("blendElapsed"); be && (be->isInt() || be->isFloat()))
        blendElapsed_ = static_cast<float>(stateNumber(*be));
    if (const StateValue *bl = in.find("blending"); bl && bl->isBool()) blending_ = bl->asBool();
    started_     = wasStarted;
    lastTick_    = restoredTick;
    hasLastTick_ = restoredHasTick;

    if (started_ && !currentState_.empty()) {
        states_.at(currentState_).clip->sample(stateTime_, &pose_, skeleton_);
    }
    return true;
}

bool AnimStateMachine::resetToDefaults() {
    floats_.clear();
    bools_.clear();
    triggers_.clear();
    blending_ = false;
    nextState_.clear();
    stateTime_     = 0.f;
    blendDuration_ = 0.f;
    blendElapsed_  = 0.f;
    lastTick_      = eve::SimulationTick::zero();
    hasLastTick_   = false;
    if (!stateOrder_.empty()) {
        setEntry(stateOrder_.front());
        return true;
    }
    started_ = false;
    currentState_.clear();
    return true;
}

}  // namespace eve::animation

// AnimSyncGroup.cpp
namespace eve::animation {

void AnimSyncGroup::addPlayer(AnimPlayer *player, float phaseOffset) {
    if (!player) throw Exception("AnimSyncGroup.addPlayer: player is null");
    entries_.push_back({player, phaseOffset});
}

void AnimSyncGroup::setLeader(int index) {
    if (index < 0 || index >= getCount()) throw Exception("AnimSyncGroup.setLeader: invalid index %d", index);
    leader_ = index;
}

eve::Result<void> AnimSyncGroup::advance(const eve::SimulationStep &step) {
    auto seconds = detail::secondsForStep(step, hasLastTick_, lastTick_, "AnimSyncGroup");
    if (!seconds) return eve::Result<void>::failure(seconds.status());
    (void)std::move(seconds).takeValue();
    usedMarkerSync_ = false;
    if (entries_.empty()) {
        lastTick_    = step.tick;
        hasLastTick_ = true;
        return eve::Result<void>::success(eve::Status::success(eve::StatusCode::NoOp));
    }
    for (const Entry &entry : entries_) {
        if (entry.player->hasCurrentTick() && step.tick <= entry.player->currentTick())
            return eve::Result<void>::failure(eve::Diagnostic::error(
                eve::DiagnosticCode::Conflict, "animation sync-group player already consumed this tick"));
    }
    Entry &leader       = entries_[static_cast<size_t>(leader_)];
    auto   leaderResult = leader.player->advance(step);
    if (!leaderResult) return eve::Result<void>::failure(leaderResult.status());
    AnimClip *leaderClip = leader.player->getClip();
    if (!leaderClip || leaderClip->getDuration() <= 1e-8f) {
        lastTick_    = step.tick;
        hasLastTick_ = true;
        return eve::Result<void>::success(eve::Status::success(eve::StatusCode::NoOp));
    }
    phase_ = leaderClip->wrapTime(leader.player->getTime()) / leaderClip->getDuration();
    for (int i = 0; i < getCount(); ++i) {
        if (i == leader_) continue;
        AnimPlayer *player       = entries_[static_cast<size_t>(i)].player;
        auto        playerResult = player->advance(step);
        if (!playerResult) return eve::Result<void>::failure(playerResult.status());
        AnimClip *clip = player->getClip();
        if (!clip || clip->getDuration() <= 1e-8f) continue;
        float mappedTime;
        if (leaderClip->hasCompatibleSyncMarkers(clip)) {
            mappedTime      = leaderClip->mapSyncTimeTo(leader.player->getTime(), clip);
            usedMarkerSync_ = true;
        } else {
            mappedTime = phase_ * clip->getDuration();
        }
        mappedTime += entries_[static_cast<size_t>(i)].phaseOffset * clip->getDuration();
        player->setTime(clip->wrapTime(mappedTime));
    }
    lastTick_    = step.tick;
    hasLastTick_ = true;
    return eve::Result<void>::success(eve::Status::success(eve::StatusCode::Applied));
}

void AnimSyncGroup::update(float dt) {
    auto step = detail::legacyStep(dt, hasLastTick_, lastTick_, "AnimSyncGroup");
    if (!step) {
        step.ignore("legacy AnimSyncGroup update");
        return;
    }
    advance(std::move(step).takeValue()).ignore("legacy AnimSyncGroup update");
}

}  // namespace eve::animation

// AnimTrail.cpp
namespace eve::animation {

// Color lives in eve::graphics (see graphics/Canvas.h); keep the unqualified form.
using eve::graphics::Color;

AnimTrail::AnimTrail(int capacity) { setCapacity(capacity); }

void AnimTrail::setCapacity(int capacity) {
    if (capacity < 2) throw Exception("AnimTrail.setCapacity: capacity must be >= 2");
    capacity_ = capacity;
    while (static_cast<int>(points_.size()) > capacity_) {
        points_.erase(points_.begin());
    }
}

void AnimTrail::setDuration(float seconds) { duration_ = seconds; }

void AnimTrail::setMinDistance(float distance) {
    if (distance < 0.f) throw Exception("AnimTrail.setMinDistance: must be >= 0");
    minDistance_ = distance;
}

void AnimTrail::setWidth(float pixels) {
    if (pixels <= 0.f) throw Exception("AnimTrail.setWidth: must be > 0");
    width_ = pixels;
}

void AnimTrail::setColor(float r, float g, float b, float a) {
    colorR_ = r;
    colorG_ = g;
    colorB_ = b;
    colorA_ = a;
}

void AnimTrail::setFade(bool enable) { fade_ = enable; }

void AnimTrail::setStyle(const std::string &style) {
    if (style == "line") {
        style_ = Style::Line;
        return;
    }
    if (style == "points") {
        style_ = Style::Points;
        return;
    }
    throw Exception("AnimTrail.setStyle: unknown style '%s' (use line|points)", style.c_str());
}

std::string AnimTrail::getStyle() const { return style_ == Style::Line ? "line" : "points"; }

void AnimTrail::setDrawScale(float sx, float sy) {
    drawScaleX_ = sx;
    drawScaleY_ = sy;
}

void AnimTrail::setDrawOffset(float ox, float oy) {
    drawOffsetX_ = ox;
    drawOffsetY_ = oy;
}

void AnimTrail::addPoint(float x, float y) { pushPoint(x, y, 0.f); }

void AnimTrail::addPoint3(float x, float y, float z) { pushPoint(x, y, z); }

void AnimTrail::projectPlane(float x, float y, float z, const std::string &plane, float *outX, float *outY) const {
    if (!outX || !outY) return;
    if (plane == "xy" || plane.empty()) {
        *outX = x;
        *outY = y;
        return;
    }
    if (plane == "xz") {
        *outX = x;
        *outY = z;
        return;
    }
    if (plane == "yz") {
        *outX = y;
        *outY = z;
        return;
    }
    throw Exception("AnimTrail: unknown plane '%s' (use xy|xz|yz)", plane.c_str());
}

void AnimTrail::sampleBone(const AnimPose *pose, int boneIndex, const std::string &plane) {
    sampleBoneOffset(pose, boneIndex, 0.f, 0.f, 0.f, plane);
}

void AnimTrail::sampleBoneOffset(const AnimPose *pose, int boneIndex, float ox, float oy, float oz,
                                 const std::string &plane) {
    if (!pose) throw Exception("AnimTrail.sampleBone: pose is null");
    if (boneIndex < 0 || boneIndex >= pose->getBoneCount()) {
        throw Exception("AnimTrail.sampleBone: boneIndex %d out of range (count=%d)", boneIndex, pose->getBoneCount());
    }
    const float wx = pose->getWorldPositionX(boneIndex) + ox;
    const float wy = pose->getWorldPositionY(boneIndex) + oy;
    const float wz = pose->getWorldPositionZ(boneIndex) + oz;
    float       px = 0.f, py = 0.f;
    projectPlane(wx, wy, wz, plane, &px, &py);
    pushPoint(px, py, plane == "xy" || plane.empty() ? wz : (plane == "xz" ? wy : wx));
}

void AnimTrail::pushPoint(float x, float y, float z) {
    if (!points_.empty() && minDistance_ > 0.f) {
        const Point &last = points_.back();
        const float  dx   = x - last.x;
        const float  dy   = y - last.y;
        const float  dz   = z - last.z;
        if (dx * dx + dy * dy + dz * dz < minDistance_ * minDistance_) return;
    }
    Point p;
    p.x   = x;
    p.y   = y;
    p.z   = z;
    p.age = 0.f;
    points_.push_back(p);
    while (static_cast<int>(points_.size()) > capacity_) {
        points_.erase(points_.begin());
    }
}

void AnimTrail::clear() { points_.clear(); }

void AnimTrail::updateUnchecked(float dt) {
    if (dt < 0.f) dt = 0.f;
    for (Point &p : points_) p.age += dt;
    if (duration_ > 0.f) {
        auto it = points_.begin();
        while (it != points_.end()) {
            if (it->age > duration_) {
                it = points_.erase(it);
            } else {
                ++it;
            }
        }
    }
}

eve::Result<void> AnimTrail::advance(const eve::SimulationStep &step) {
    auto seconds = detail::secondsForStep(step, hasLastTick_, lastTick_, "AnimTrail");
    if (!seconds) return eve::Result<void>::failure(seconds.status());
    updateUnchecked(std::move(seconds).takeValue());
    lastTick_    = step.tick;
    hasLastTick_ = true;
    return eve::Result<void>::success(eve::Status::success(eve::StatusCode::Applied));
}

void AnimTrail::update(float dt) {
    auto step = detail::legacyStep(dt, hasLastTick_, lastTick_, "AnimTrail");
    if (!step) {
        step.ignore("legacy AnimTrail update");
        return;
    }
    advance(std::move(step).takeValue()).ignore("legacy AnimTrail update");
}

void AnimTrail::requireIndex(int index) const {
    if (index < 0 || index >= getPointCount()) {
        throw Exception("AnimTrail: point index %d out of range (count=%d)", index, getPointCount());
    }
}

float AnimTrail::getPointX(int index) const {
    requireIndex(index);
    return points_[static_cast<size_t>(index)].x;
}

float AnimTrail::getPointY(int index) const {
    requireIndex(index);
    return points_[static_cast<size_t>(index)].y;
}

float AnimTrail::getPointZ(int index) const {
    requireIndex(index);
    return points_[static_cast<size_t>(index)].z;
}

float AnimTrail::getPointAge(int index) const {
    requireIndex(index);
    return points_[static_cast<size_t>(index)].age;
}

float AnimTrail::alphaFor(const Point &p) const {
    if (!fade_ || duration_ <= 0.f) return colorA_;
    const float t = 1.f - std::min(1.f, p.age / duration_);
    return colorA_ * t;
}

float AnimTrail::getPointAlpha(int index) const {
    requireIndex(index);
    return alphaFor(points_[static_cast<size_t>(index)]);
}

void AnimTrail::toScreen(float x, float y, float *sx, float *sy) const {
    if (!sx || !sy) return;
    *sx = x * drawScaleX_ + drawOffsetX_;
    *sy = y * drawScaleY_ + drawOffsetY_;
}

void AnimTrail::drawDot(graphics::Graphics *gfx, float x, float y, float alpha) const {
    if (!gfx || alpha <= 0.f) return;
    float sx = 0.f, sy = 0.f;
    toScreen(x, y, &sx, &sy);
    const float half = width_ * 0.5f;
    gfx->drawSolidRect(sx - half, sy - half, width_, width_, Color(colorR_, colorG_, colorB_, alpha));
}

void AnimTrail::drawSegment(graphics::Graphics *gfx, float x0, float y0, float x1, float y1, float a0, float a1) const {
    if (!gfx) return;
    float sx0 = 0.f, sy0 = 0.f, sx1 = 0.f, sy1 = 0.f;
    toScreen(x0, y0, &sx0, &sy0);
    toScreen(x1, y1, &sx1, &sy1);
    const float dx  = sx1 - sx0;
    const float dy  = sy1 - sy0;
    const float len = std::sqrt(dx * dx + dy * dy);
    if (len < 1e-4f) {
        drawDot(gfx, x1, y1, a1);
        return;
    }
    const float step  = std::max(1.f, width_ * 0.75f);
    const int   steps = std::max(1, int(len / step));
    const float half  = width_ * 0.5f;
    for (int i = 0; i <= steps; ++i) {
        const float t = float(i) / float(steps);
        const float a = a0 + (a1 - a0) * t;
        if (a <= 0.f) continue;
        const float px = sx0 + dx * t;
        const float py = sy0 + dy * t;
        gfx->drawSolidRect(px - half, py - half, width_, width_, Color(colorR_, colorG_, colorB_, a));
    }
}

void AnimTrail::draw(graphics::Graphics *gfx) {
    if (!gfx || points_.empty()) return;

    if (style_ == Style::Points) {
        for (const Point &p : points_) {
            drawDot(gfx, p.x, p.y, alphaFor(p));
        }
        return;
    }

    // Line: connect oldest → newest with per-vertex fade.
    for (size_t i = 1; i < points_.size(); ++i) {
        const Point &a = points_[i - 1];
        const Point &b = points_[i];
        drawSegment(gfx, a.x, a.y, b.x, b.y, alphaFor(a), alphaFor(b));
    }
    // Emphasize the head.
    if (!points_.empty()) {
        const Point &head = points_.back();
        drawDot(gfx, head.x, head.y, alphaFor(head));
    }
}

}  // namespace eve::animation
