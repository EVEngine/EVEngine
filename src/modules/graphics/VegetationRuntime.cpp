// eve-hot-path
#include <algorithm>
#include <atomic>
#include <cmath>
#include <limits>
#include <stdexcept>
#include "common/Assert.h"
#include "graphics/VegetationRuntimeState.h"

namespace eve::graphics {
namespace {
std::atomic<uint64_t> nextOwner{1};
Diagnostic            invalid(const char* message) {
    return Diagnostic::error(DiagnosticCode::InvalidArgument, message, "graphics.vegetation.runtime");
}
Diagnostic stale() {
    return Diagnostic::error(DiagnosticCode::StaleHandle, "foreign, stale or withdrawn vegetation interaction handle",
                             "graphics.vegetation.runtime");
}
bool finite(glm::vec3 v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }
bool valid(const VegetationInteractor& s) {
    return finite(s.position) && finite(s.velocity) && std::isfinite(s.radius) && s.radius >= .01f &&
           s.radius <= 1000.f && std::isfinite(s.height) && s.height >= 2.f * s.radius && s.height <= 10000.f &&
           std::isfinite(s.strength) && s.strength >= 0.f && s.strength <= 1.f && s.layers && !(s.layers & ~0x1ffu) &&
           glm::length(glm::dvec3(s.position)) < 1e7 && glm::length(glm::dvec3(s.velocity)) <= 1000.;
}
}  // namespace
VegetationRuntime::VegetationRuntime() : impl_(std::make_unique<Impl>()) {
    impl_->owner                 = nextOwner.fetch_add(1);
    impl_->wind.direction        = {1, 0, 0};
    impl_->field.globals_.motion = {1, 0, 0, 0};
    EV_ASSERT(impl_->owner != 0, "vegetation scene identity exhausted");
    auto configured = configure({0, .5f, 0}, {8, 2, 8}, 64, 64);
    if (!configured.ok()) throw std::runtime_error(configured.status().describe());
}
VegetationRuntime::~VegetationRuntime() {
    auto released = release();
    if (!released.ok()) released.ignore();
}
const VegetationField&     VegetationRuntime::field() const noexcept { return impl_->field; }
const VegetationWindState& VegetationRuntime::wind() const noexcept { return impl_->wind; }
double                     VegetationRuntime::time() const noexcept { return impl_->seconds; }
bool                       VegetationRuntime::isWeatherWind() const noexcept { return impl_->weather; }
Result<void>               VegetationRuntime::replaceBakedFields(std::span<const VegetationAtlas, 9> layers) {
    if (impl_->field.revision_ == std::numeric_limits<uint64_t>::max())
        return Result<void>::failure(invalid("field revision exhausted"));
    const auto& grid = impl_->grid;
    for (const auto& atlas : layers) {
        if (atlas.width != grid.width || atlas.height != grid.height || atlas.center != grid.center ||
            atlas.extent != grid.extent)
            return Result<void>::failure(invalid("imported field geometry differs from configured interaction grid"));
        for (const auto& channel : atlas.channels) {
            if (channel.size() != size_t(grid.width) * grid.height)
                return Result<void>::failure(invalid("invalid imported channel pixel count"));
            for (const auto value : channel)
                if (!finite(glm::vec3(value)) || !std::isfinite(value.w))
                    return Result<void>::failure(invalid("nonfinite imported field pixel"));
        }
    }
    try {
        auto snapshot = std::make_shared<std::array<VegetationAtlas, 9>>();
        std::copy(layers.begin(), layers.end(), snapshot->begin());
        impl_->field.bakedBase_ = std::move(snapshot);
        impl_->field.elements_.clear();
        ++impl_->field.revision_;
        impl_->baseDirty = true;
        return Result<void>::success();
    } catch (const std::bad_alloc&) {
        return Result<void>::failure(invalid("imported field allocation failed"));
    }
}
Result<void> VegetationRuntime::restoreField(const Value& document) {
    auto result = impl_->field.restore(document);
    if (!result.ok()) return result;
    impl_->field.globals_.motion.x = impl_->wind.direction.x;
    impl_->field.globals_.motion.y = impl_->wind.direction.z;
    impl_->field.globals_.motion.z = std::clamp(impl_->wind.strength, 0.f, 1.f);
    impl_->baseDirty               = true;
    return Result<void>::success();
}
Result<void> VegetationRuntime::configure(glm::vec3 center, glm::vec3 extent, uint32_t width, uint32_t height) {
    if (impl_->field.revision_ == std::numeric_limits<uint64_t>::max())
        return Result<void>::failure(invalid("field revision exhausted"));
    if (impl_->factory) return Result<void>::failure(invalid("release GPU fields before reconfiguring"));
    if (!finite(center) || !finite(extent) || glm::length(glm::dvec3(center)) > 1e7 || extent.x < .01f ||
        extent.y < .01f || extent.z < .01f || extent.x > 10000.f || extent.y > 10000.f || extent.z > 10000.f ||
        width < 4 || height < 4 || width > 256 || height > 256)
        return Result<void>::failure(invalid("invalid vegetation grid bounds or resolution"));
    try {
        VegetationInteractionGrid grid{center, extent, width, height, {}};
        grid.displacement.resize(size_t(width) * height * 9, glm::vec2(0));
        std::vector<glm::vec2> velocity(grid.displacement.size(), glm::vec2(0));
        auto                   snapshot = std::make_shared<VegetationInteractionGrid>(grid);
        impl_->grid                     = std::move(grid);
        impl_->velocity                 = std::move(velocity);
        impl_->field.interaction_       = std::move(snapshot);
        ++impl_->field.revision_;
        impl_->baseDirty = true;
        return Result<void>::success();
    } catch (const std::bad_alloc&) {
        return Result<void>::failure(invalid("vegetation grid allocation failed"));
    }
}
Result<void> VegetationRuntime::setWind(glm::vec3 direction, float strength) {
    if (!finite(direction) || !std::isfinite(strength) || strength < 0.f || strength > 1.2f)
        return Result<void>::failure(invalid("invalid vegetation wind"));
    const double length = std::hypot(double(direction.x), double(direction.z));
    if (length < 1e-8 && strength > 0.f)
        return Result<void>::failure(invalid("nonzero wind needs a horizontal direction"));
    impl_->targetDirection =
        length > 1e-8 ? glm::vec3(float(direction.x / length), 0, float(direction.z / length)) : glm::vec3(1, 0, 0);
    impl_->targetStrength = strength;
    impl_->weather        = false;
    return Result<void>::success();
}
Result<void> VegetationRuntime::setWeatherWind(float speed, float degrees) {
    if (!std::isfinite(speed) || speed < 0 || !std::isfinite(degrees))
        return Result<void>::failure(invalid("invalid weather wind"));
    const double angle  = std::remainder(double(degrees), 360.) * 0.017453292519943295;
    auto         result = setWind({float(-std::sin(angle)), 0, float(std::cos(angle))}, std::min(speed / 12.f, 1.2f));
    if (!result.ok()) return result;
    impl_->weather = true;
    return Result<void>::success();
}
Result<VegetationInteractorHandle> VegetationRuntime::registerInteractor(const VegetationInteractor& source) {
    if (!valid(source)) return Result<VegetationInteractorHandle>::failure(invalid("invalid interaction capsule"));
    for (uint32_t i = 0; i < impl_->slots.size(); ++i) {
        auto& slot = impl_->slots[i];
        if (slot.source || slot.retired) continue;
        slot.source = source;
        return Result<VegetationInteractorHandle>::success(
            VegetationInteractorHandle{impl_->owner, RuntimeHandle<VegetationInteractorTag>(i, slot.generation)});
    }
    return Result<VegetationInteractorHandle>::failure(invalid("interaction source budget exhausted"));
}
Result<void> VegetationRuntime::updateInteractor(VegetationInteractorHandle  handle,
                                                 const VegetationInteractor& source) {
    if (!valid(source)) return Result<void>::failure(invalid("invalid interaction capsule"));
    if (handle.owner != impl_->owner || !handle.local.isValid() || handle.local.index() >= impl_->slots.size())
        return Result<void>::failure(stale());
    auto& slot = impl_->slots[handle.local.index()];
    if (!slot.source || slot.generation != handle.local.generation()) return Result<void>::failure(stale());
    slot.source = source;
    return Result<void>::success();
}
Result<void> VegetationRuntime::withdrawInteractor(VegetationInteractorHandle handle) {
    if (handle.owner != impl_->owner || !handle.local.isValid() || handle.local.index() >= impl_->slots.size())
        return Result<void>::failure(stale());
    auto& slot = impl_->slots[handle.local.index()];
    if (!slot.source || slot.generation != handle.local.generation()) return Result<void>::failure(stale());
    slot.source.reset();
    const auto next = RuntimeHandle<VegetationInteractorTag>::nextGeneration(slot.generation);
    if (next)
        slot.generation = *next;
    else
        slot.retired = true;
    return Result<void>::success();
}
Result<void> VegetationRuntime::advance(float dt) {
    if (!std::isfinite(dt) || dt < 0 || dt > 1.f || !std::isfinite(impl_->seconds + dt))
        return Result<void>::failure(invalid("dt must be finite and in [0,1]"));
    if (dt == 0.f) return Result<void>::success();
    if (impl_->field.revision_ == std::numeric_limits<uint64_t>::max())
        return Result<void>::failure(invalid("field revision exhausted"));
    try {
        auto                   grid     = std::make_shared<VegetationInteractionGrid>(impl_->grid);
        auto                   velocity = impl_->velocity;
        std::vector<glm::vec2> targets(grid->displacement.size(), glm::vec2(0));
        const double           dx = 2. * grid->extent.x / grid->width, dz = 2. * grid->extent.z / grid->height;
        for (const auto& slot : impl_->slots) {
            if (!slot.source) continue;
            const auto& source = *slot.source;
            if (source.position.x + source.radius < grid->center.x - grid->extent.x ||
                source.position.x - source.radius > grid->center.x + grid->extent.x ||
                source.position.z + source.radius < grid->center.z - grid->extent.z ||
                source.position.z - source.radius > grid->center.z + grid->extent.z)
                continue;
            const float axisBottom = source.position.y + source.radius;
            const float axisTop    = source.position.y + source.height - source.radius;
            const float vertical   = grid->center.y - std::clamp(grid->center.y, axisBottom, axisTop);
            if (std::abs(vertical) >= source.radius) continue;
            const int x0 = std::max(
                0, int(std::floor((source.position.x - source.radius - grid->center.x + grid->extent.x) / dx)));
            const int x1 =
                std::min(int(grid->width) - 1,
                         int(std::ceil((source.position.x + source.radius - grid->center.x + grid->extent.x) / dx)));
            const int y0 = std::max(
                0, int(std::floor((source.position.z - source.radius - grid->center.z + grid->extent.z) / dz)));
            const int y1 =
                std::min(int(grid->height) - 1,
                         int(std::ceil((source.position.z + source.radius - grid->center.z + grid->extent.z) / dz)));
            for (int y = y0; y <= y1; ++y)
                for (int x = x0; x <= x1; ++x) {
                    const glm::vec2 radial(float(grid->center.x - grid->extent.x + (x + .5) * dx) - source.position.x,
                                           float(grid->center.z - grid->extent.z + (y + .5) * dz) - source.position.z);
                    const float     distance = std::sqrt(glm::dot(radial, radial) + vertical * vertical);
                    if (distance >= source.radius) continue;
                    const float weight    = 1.f - distance / source.radius;
                    const float length    = glm::length(radial);
                    glm::vec2   direction = length > 1e-6f ? radial / length : glm::vec2(0);
                    direction += glm::vec2(source.velocity.x, source.velocity.z) * .08f;
                    if (glm::length(direction) > 1.f) direction /= glm::length(direction);
                    const auto push = direction * (weight * weight * (3.f - 2.f * weight) * source.strength);
                    for (size_t layer = 0; layer < 9; ++layer)
                        if (source.layers & (1u << layer))
                            targets[(layer * grid->height + size_t(y)) * grid->width + size_t(x)] += push;
                }
        }
        // Analytic underdamped spring: omega=18 rad/s, damping ratio=.72, no frame-rate-dependent Euler step.
        constexpr double decay = 12.96, frequency = 12.491533133;
        const double     exponential = std::exp(-decay * dt), cosine = std::cos(frequency * dt),
                     sine = std::sin(frequency * dt);
        for (size_t i = 0; i < targets.size(); ++i) {
            auto         target = targets[i];
            const size_t cell   = i % (size_t(grid->width) * grid->height);
            if (cell % grid->width == 0 || cell % grid->width == grid->width - 1 || cell / grid->width == 0 ||
                cell / grid->width == grid->height - 1)
                target = glm::vec2(0);
            if (glm::length(target) > 1.f) target /= glm::length(target);
            const glm::dvec2 a            = glm::dvec2(grid->displacement[i] - target);
            const glm::dvec2 b            = (glm::dvec2(velocity[i]) + decay * a) / frequency;
            auto             displacement = glm::vec2(glm::dvec2(target) + exponential * (a * cosine + b * sine));
            velocity[i] =
                glm::vec2(exponential * ((-decay * a + frequency * b) * cosine + (-decay * b - frequency * a) * sine));
            if (glm::length(displacement) > 1.f) {
                displacement /= glm::length(displacement);
                velocity[i] = glm::vec2(0);
            }
            if (glm::length(displacement - target) < 1e-5f && glm::length(velocity[i]) < 1e-4f) {
                displacement = target;
                velocity[i]  = glm::vec2(0);
            }
            grid->displacement[i] = displacement;
        }
        auto wind     = impl_->wind;
        auto advanced = advanceVegetationWind(wind, impl_->targetDirection, impl_->targetStrength, dt);
        if (!advanced.ok()) return advanced;
        impl_->grid               = *grid;
        impl_->velocity           = std::move(velocity);
        impl_->field.interaction_ = std::move(grid);
        impl_->wind               = wind;
        impl_->seconds += dt;
        impl_->field.globals_.motion.x = wind.direction.x;
        impl_->field.globals_.motion.y = wind.direction.z;
        impl_->field.globals_.motion.z = std::clamp(wind.strength, 0.f, 1.f);
        ++impl_->field.revision_;
        return Result<void>::success();
    } catch (const std::bad_alloc&) {
        return Result<void>::failure(invalid("interaction response allocation failed"));
    }
}
}  // namespace eve::graphics
