#include "animation/AnimGraph.h"

#include "animation/AnimClip.h"
#include "animation/AnimMath.h"
#include "animation/AnimSkeleton.h"
#include "animation/AnimationTime.h"
#include "common/Exception.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace eve::animation {

AnimGraph::AnimGraph(AnimSkeleton* skeleton) : skeleton_(skeleton) {
    if (!skeleton_) throw Exception("AnimGraph: skeleton is null");
    output_.resize(skeleton_->getBoneCount());
}

int AnimGraph::addNode(Kind kind) {
    nodes_.emplace_back();
    Node& node = nodes_.back();
    node.kind  = kind;
    node.mask.assign(static_cast<size_t>(skeleton_->getBoneCount()), 1.f);
    node.cache.resize(skeleton_->getBoneCount());
    node.scratch.resize(skeleton_->getBoneCount());
    return static_cast<int>(nodes_.size()) - 1;
}

AnimGraph::Node& AnimGraph::requireNode(int node) {
    if (node < 0 || node >= getNodeCount()) throw Exception("AnimGraph: invalid node %d", node);
    return nodes_[static_cast<size_t>(node)];
}
const AnimGraph::Node& AnimGraph::requireNode(int node) const {
    if (node < 0 || node >= getNodeCount()) throw Exception("AnimGraph: invalid node %d", node);
    return nodes_[static_cast<size_t>(node)];
}
void AnimGraph::requireChild(int child) const { (void)requireNode(child); }

int AnimGraph::addClip(AnimClip* clip) {
    if (!clip) throw Exception("AnimGraph.addClip: clip is null");
    const int id                         = addNode(Kind::Clip);
    nodes_[static_cast<size_t>(id)].clip = clip;
    return id;
}
int AnimGraph::addBlend(int a, int b, float weight) {
    requireChild(a);
    requireChild(b);
    const int id = addNode(Kind::Blend);
    Node&     n  = nodes_[static_cast<size_t>(id)];
    n.a          = a;
    n.b          = b;
    n.weight     = clampf(weight, 0.f, 1.f);
    return id;
}
int AnimGraph::addAdditive(int base, int additive, float weight) {
    requireChild(base);
    requireChild(additive);
    const int id = addNode(Kind::Additive);
    Node&     n  = nodes_[static_cast<size_t>(id)];
    n.a          = base;
    n.b          = additive;
    n.weight     = clampf(weight, 0.f, 1.f);
    return id;
}
int AnimGraph::addLayer(int base, int overlay, float weight) {
    requireChild(base);
    requireChild(overlay);
    const int id = addNode(Kind::Layer);
    Node&     n  = nodes_[static_cast<size_t>(id)];
    n.a          = base;
    n.b          = overlay;
    n.weight     = clampf(weight, 0.f, 1.f);
    std::fill(n.mask.begin(), n.mask.end(), 0.f);
    return id;
}
int AnimGraph::addOneShot(int base, int shot, float fadeIn, float fadeOut) {
    requireChild(base);
    requireChild(shot);
    if (fadeIn < 0.f || fadeOut < 0.f) throw Exception("AnimGraph.addOneShot: fades must be >= 0");
    const int id = addNode(Kind::OneShot);
    Node&     n  = nodes_[static_cast<size_t>(id)];
    n.a          = base;
    n.b          = shot;
    n.fadeIn     = fadeIn;
    n.fadeOut    = fadeOut;
    return id;
}
namespace {
template <class T>
Result<T> invalidFullBodyGraph(std::string message) {
    return Result<T>::failure(
        Diagnostic::error(DiagnosticCode::InvalidArgument, std::move(message), "AnimGraph.fullBodyIK"));
}
}  // namespace

Result<int> AnimGraph::addFullBodyIK(int child, int rootBone, const AnimFullBodyOptions& options) {
    if (child < 0 || child >= getNodeCount() || rootBone < 0 || rootBone >= skeleton_->getBoneCount() ||
        options.iterations < 1 || options.iterations > 256 || !std::isfinite(options.positionTolerance) ||
        options.positionTolerance <= 0.f || !std::isfinite(options.rotationTolerance) ||
        options.rotationTolerance <= 0.f || !std::isfinite(options.maxRootOffset) || options.maxRootOffset < 0.f ||
        (options.rootMode != AnimIKRootMode::Fixed && options.rootMode != AnimIKRootMode::RotationOnly &&
         options.rootMode != AnimIKRootMode::Free))
        return invalidFullBodyGraph<int>("invalid Full Body IK child, root or options");
    auto state     = std::make_unique<FullBodyState>();
    state->root    = rootBone;
    state->options = options;
    const int id   = addNode(Kind::FullBodyIK);
    auto&     node = nodes_[static_cast<size_t>(id)];
    node.a         = child;
    node.fullBody  = std::move(state);
    return Result<int>::success(id);
}

Result<void> AnimGraph::setFullBodyIKGoal(int node, int bone, const AnimIKGoal& target, float influence) {
    if (node < 0 || node >= getNodeCount() || !nodes_[static_cast<size_t>(node)].fullBody)
        return invalidFullBodyGraph<void>("node is not Full Body IK");
    auto& state = *nodes_[static_cast<size_t>(node)].fullBody;
    if (bone < 0 || bone >= skeleton_->getBoneCount() || target.spaceBone < -1 ||
        target.spaceBone >= skeleton_->getBoneCount() || influence <= 0.f)
        return invalidFullBodyGraph<void>("invalid Full Body IK goal bone, space or influence");
    for (float value : {target.x, target.y, target.z, target.positionWeight, target.rotationWeight, influence})
        if (!std::isfinite(value)) return invalidFullBodyGraph<void>("nonfinite Full Body IK goal");
    if (target.rotationWeight > 0.f) {
        const double length = std::hypot(std::hypot(double(target.qx), double(target.qy)),
                                         std::hypot(double(target.qz), double(target.qw)));
        if (!std::isfinite(length) || length < 1e-7) return invalidFullBodyGraph<void>("invalid goal rotation");
    }
    int parent = bone;
    while (parent >= 0 && parent != state.root) parent = skeleton_->getParent(parent);
    if (parent != state.root) return invalidFullBodyGraph<void>("effector must descend from the IK root");
    const AnimFullBodyGoal goal{bone, target, influence};
    auto                   existing =
        std::find_if(state.goals.begin(), state.goals.end(), [bone](const auto& item) { return item.bone == bone; });
    if (existing != state.goals.end()) {
        *existing = goal;
    } else {
        if (state.goals.size() == 32) return invalidFullBodyGraph<void>("Full Body IK goal capacity exceeded");
        state.goals.push_back(goal);
    }
    return Result<void>::success();
}

Result<void> AnimGraph::clearFullBodyIKGoals(int node) {
    if (node < 0 || node >= getNodeCount() || !nodes_[static_cast<size_t>(node)].fullBody)
        return invalidFullBodyGraph<void>("node is not Full Body IK");
    nodes_[static_cast<size_t>(node)].fullBody->goals.clear();
    return Result<void>::success();
}

Result<AnimFullBodyReport> AnimGraph::getFullBodyIKReport(int node) const {
    if (node < 0 || node >= getNodeCount() || !nodes_[static_cast<size_t>(node)].fullBody)
        return invalidFullBodyGraph<AnimFullBodyReport>("node is not Full Body IK");
    const auto& state = *nodes_[static_cast<size_t>(node)].fullBody;
    if (state.error) return Result<AnimFullBodyReport>::failure(*state.error);
    if (!state.report) return invalidFullBodyGraph<AnimFullBodyReport>("Full Body IK node has not been evaluated");
    return Result<AnimFullBodyReport>::success(*state.report);
}

int AnimGraph::addBlendSpace1D() { return addNode(Kind::BlendSpace1D); }
int AnimGraph::addBlendSpace2D() { return addNode(Kind::BlendSpace2D); }

void AnimGraph::addBlendSpace1DPoint(int node, float x, int child) {
    Node& n = requireNode(node);
    requireChild(child);
    if (n.kind != Kind::BlendSpace1D) throw Exception("AnimGraph: node is not BlendSpace1D");
    n.points.push_back({x, 0.f, child});
    std::sort(n.points.begin(), n.points.end(), [](const Point& a, const Point& b) { return a.x < b.x; });
}
void AnimGraph::addBlendSpace2DPoint(int node, float x, float y, int child) {
    Node& n = requireNode(node);
    requireChild(child);
    if (n.kind != Kind::BlendSpace2D) throw Exception("AnimGraph: node is not BlendSpace2D");
    n.points.push_back({x, y, child});
}

void AnimGraph::setBoneMask(int node, int boneIndex, float weight, bool includeChildren) {
    Node& n = requireNode(node);
    if (boneIndex < 0 || boneIndex >= skeleton_->getBoneCount())
        throw Exception("AnimGraph: invalid bone %d", boneIndex);
    n.mask[static_cast<size_t>(boneIndex)] = clampf(weight, 0.f, 1.f);
    if (includeChildren) {
        for (int i = boneIndex + 1; i < skeleton_->getBoneCount(); ++i) {
            int p = skeleton_->getParent(i);
            while (p >= 0 && p != boneIndex) p = skeleton_->getParent(p);
            if (p == boneIndex) n.mask[static_cast<size_t>(i)] = clampf(weight, 0.f, 1.f);
        }
    }
}
void AnimGraph::clearBoneMask(int node) {
    std::fill(requireNode(node).mask.begin(), requireNode(node).mask.end(), 0.f);
}
void AnimGraph::setRoot(int node) {
    requireChild(node);
    root_ = node;
}
void AnimGraph::setWeight(int node, float weight) { requireNode(node).weight = clampf(weight, 0.f, 1.f); }
void AnimGraph::setPosition1D(int node, float x) { requireNode(node).x = x; }
void AnimGraph::setPosition2D(int node, float x, float y) {
    Node& n = requireNode(node);
    n.x     = x;
    n.y     = y;
}
void AnimGraph::setSpeed(int node, float speed) {
    Node& n = requireNode(node);
    if (n.kind != Kind::Clip) throw Exception("AnimGraph.setSpeed: node is not a clip");
    n.speed = speed;
}
void AnimGraph::trigger(int node) {
    Node& n = requireNode(node);
    if (n.kind != Kind::OneShot) throw Exception("AnimGraph.trigger: node is not one-shot");
    n.active              = true;
    n.time                = 0.f;
    requireNode(n.b).time = 0.f;
}
bool AnimGraph::isOneShotActive(int node) const { return requireNode(node).active; }

void AnimGraph::blendMasked(AnimPose& out, const AnimPose& base, const AnimPose& overlay, float weight,
                            const std::vector<float>* mask) const {
    out.resize(base.getBoneCount());
    for (int i = 0; i < base.getBoneCount(); ++i) {
        const float w = clampf(weight * (mask ? (*mask)[static_cast<size_t>(i)] : 1.f), 0.f, 1.f);
        out.local(i)  = blendTRS(base.local(i), overlay.local(i), w);
    }
}

eve::Result<void> AnimGraph::setAdditiveReference(int node, const std::string& reference) {
    Node& n = requireNode(node);
    if (n.kind != Kind::Additive)
        return eve::Result<void>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::InvalidArgument, "AnimGraph.setAdditiveReference requires an Additive node"));
    if (reference == "bind" || reference == "bind_pose" || reference == "BindPose")
        n.additiveReference = AnimAdditiveReference::BindPose;
    else if (reference == "identity" || reference == "Identity")
        n.additiveReference = AnimAdditiveReference::Identity;
    else
        return eve::Result<void>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::InvalidArgument, "AnimGraph additive reference must be \"bind\" or \"identity\""));
    return eve::Result<void>::success(eve::Status::success(eve::StatusCode::Applied));
}

bool AnimGraph::setAdditiveReferenceCompat(int node, const std::string& reference) {
    auto result = setAdditiveReference(node, reference);
    if (!result) {
        result.ignore("AnimGraph.setAdditiveReferenceCompat");
        return false;
    }
    return true;
}

std::string AnimGraph::getAdditiveReference(int node) const {
    if (node < 0 || node >= getNodeCount()) return {};
    const Node& n = nodes_[static_cast<size_t>(node)];
    if (n.kind != Kind::Additive) return {};
    return n.additiveReference == AnimAdditiveReference::Identity ? "identity" : "bind";
}

void AnimGraph::applyAdditive(AnimPose& out, const AnimPose& base, const AnimPose& delta, float weight,
                              const std::vector<float>* mask, AnimAdditiveReference reference) const {
    out.resize(base.getBoneCount());
    const TransformTRS identity = TransformTRS::identity();
    for (int i = 0; i < base.getBoneCount(); ++i) {
        const float w = clampf(weight * (mask ? (*mask)[static_cast<size_t>(i)] : 1.f), 0.f, 1.f);
        out.local(i)  = base.local(i);
        if (w <= 0.f) continue;
        const TransformTRS& ref = reference == AnimAdditiveReference::BindPose ? skeleton_->bindLocal(i) : identity;
        applyAdditiveTRS(out.local(i), delta.local(i), ref, w);
    }
}

const AnimPose& AnimGraph::evaluateBlendSpace(Node& node, bool twoDimensional) {
    if (node.points.empty()) {
        skeleton_->applyBindPose(&node.cache);
        return node.cache;
    }
    if (node.points.size() == 1) {
        node.cache.copyFrom(&evaluate(node.points.front().child));
        return node.cache;
    }
    if (!twoDimensional) {
        if (node.x <= node.points.front().x) {
            node.cache.copyFrom(&evaluate(node.points.front().child));
            return node.cache;
        }
        if (node.x >= node.points.back().x) {
            node.cache.copyFrom(&evaluate(node.points.back().child));
            return node.cache;
        }
        for (size_t i = 0; i + 1 < node.points.size(); ++i) {
            const Point &a = node.points[i], &b = node.points[i + 1];
            if (node.x >= a.x && node.x <= b.x) {
                blendMasked(node.cache, evaluate(a.child), evaluate(b.child), (node.x - a.x) / (b.x - a.x), nullptr);
                return node.cache;
            }
        }
    }
    // Inverse-distance weights are stable outside the convex hull and degrade
    // gracefully for authoring-time sparse 2D spaces.
    std::vector<float> weights(node.points.size());
    float              sum = 0.f;
    for (size_t i = 0; i < node.points.size(); ++i) {
        const float dx = node.x - node.points[i].x, dy = node.y - node.points[i].y;
        weights[i] = 1.f / std::max(1e-6f, dx * dx + dy * dy);
        sum += weights[i];
    }
    node.cache.copyFrom(&evaluate(node.points.front().child));
    float accumulated = weights[0] / sum;
    for (size_t i = 1; i < node.points.size(); ++i) {
        const float w        = weights[i] / sum;
        const float relative = w / (accumulated + w);
        node.scratch.copyFrom(&node.cache);
        blendMasked(node.cache, node.scratch, evaluate(node.points[i].child), relative, nullptr);
        accumulated += w;
    }
    return node.cache;
}

const AnimPose& AnimGraph::evaluate(int id) {
    Node& node = requireNode(id);
    if (node.cacheGeneration == generation_) return node.cache;
    node.cacheGeneration = generation_;
    switch (node.kind) {
        case Kind::Clip: node.clip->sample(node.time, &node.cache, skeleton_); break;
        case Kind::Blend: blendMasked(node.cache, evaluate(node.a), evaluate(node.b), node.weight, nullptr); break;
        case Kind::Layer: blendMasked(node.cache, evaluate(node.a), evaluate(node.b), node.weight, &node.mask); break;
        case Kind::Additive:
            applyAdditive(node.cache, evaluate(node.a), evaluate(node.b), node.weight, &node.mask,
                          node.additiveReference);
            break;
        case Kind::OneShot: {
            const AnimPose& base = evaluate(node.a);
            if (!node.active)
                node.cache.copyFrom(&base);
            else {
                const float duration = requireNode(node.b).clip ? requireNode(node.b).clip->getDuration() : 0.f;
                float       w        = 1.f;
                if (node.fadeIn > 0.f) w = std::min(w, node.time / node.fadeIn);
                if (node.fadeOut > 0.f) w = std::min(w, (duration - node.time) / node.fadeOut);
                blendMasked(node.cache, base, evaluate(node.b), clampf(w, 0.f, 1.f), &node.mask);
            }
            break;
        }
        case Kind::FullBodyIK: {
            const auto& base  = evaluate(node.a);
            auto&       state = *node.fullBody;
            state.error.reset();
            state.report.reset();
            node.cache.copyFrom(&base);
            if (node.weight <= 0.f || state.goals.empty()) {
                state.report = AnimFullBodyReport{0, true, {}};
                break;
            }
            auto solved = solveFullBodyIK(node.cache, *skeleton_, state.root, state.goals, {}, state.options);
            if (solved.ok()) {
                state.report = std::move(solved).takeValue();
                if (node.weight < 1.f) {
                    node.scratch.copyFrom(&node.cache);
                    blendMasked(node.cache, base, node.scratch, node.weight, nullptr);
                }
            } else {
                state.error = solved.status();
            }
            break;
        }
        case Kind::BlendSpace1D: return evaluateBlendSpace(node, false);
        case Kind::BlendSpace2D: return evaluateBlendSpace(node, true);
    }
    return node.cache;
}

void AnimGraph::updateUnchecked(float dt) {
    if (dt < 0.f) throw Exception("AnimGraph.update: dt must be >= 0");
    if (root_ < 0) throw Exception("AnimGraph.update: root is not set");
    for (Node& node : nodes_) {
        if (node.kind == Kind::Clip) node.time = node.clip->wrapTime(node.time + dt * node.speed);
        if (node.kind == Kind::OneShot && node.active) {
            node.time += dt;
            const Node& shot = requireNode(node.b);
            if (shot.clip && node.time >= shot.clip->getDuration()) node.active = false;
        }
    }
    if (++generation_ == 0) {
        generation_ = 1;
        for (Node& n : nodes_) n.cacheGeneration = 0;
    }
    output_.copyFrom(&evaluate(root_));
}

eve::Result<void> AnimGraph::advance(const eve::SimulationStep& step) {
    auto seconds = detail::secondsForStep(step, hasLastTick_, lastTick_, "AnimGraph");
    if (!seconds) return eve::Result<void>::failure(seconds.status());
    updateUnchecked(std::move(seconds).takeValue());
    lastTick_    = step.tick;
    hasLastTick_ = true;
    return eve::Result<void>::success(eve::Status::success(eve::StatusCode::Applied));
}

void AnimGraph::update(float dt) {
    auto step = detail::legacyStep(dt, hasLastTick_, lastTick_, "AnimGraph");
    if (!step) {
        step.ignore("legacy AnimGraph update");
        return;
    }
    advance(std::move(step).takeValue()).ignore("legacy AnimGraph update");
}

}  // namespace eve::animation
