#include "procgen/editing/HeightmapTarget.h"

#include "procgen/heightmap/Heightmap.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace eve::procgen_editing {

HeightmapTarget::HeightmapTarget(std::string id, procgen::Heightmap* heightmap)
    : id_(std::move(id)),
      heightmapLifetime_(heightmap ? heightmap->lifetimeWitness() : LifetimeWitness{}),
      heightmap_(heightmap) {}
int HeightmapTarget::width() const {
    const auto* live = heightmap();
    return live ? live->getWidth() : 0;
}
int HeightmapTarget::height() const {
    const auto* live = heightmap();
    return live ? live->getHeight() : 0;
}
bool HeightmapTarget::containsCell(int x, int y) const {
    const auto* live = heightmap();
    return live && live->inBounds(x, y);
}
float HeightmapTarget::readScalar(int x, int y) const {
    const auto* live = heightmap();
    return live && live->inBounds(x, y) ? live->height(x, y) : 0.0F;
}
editing::FieldWriteStatus HeightmapTarget::writeScalar(int x, int y, float value) {
    auto* live = heightmap();
    if (!live || !live->inBounds(x, y) || !std::isfinite(value)) return editing::FieldWriteStatus::Rejected;
    if (live->height(x, y) == value) return editing::FieldWriteStatus::Unchanged;
    live->setHeight(x, y, value);
    ++revision_;
    dirty_.include(x, y);
    return editing::FieldWriteStatus::Applied;
}
float HeightmapTarget::sampleScalar(float x, float y) const {
    const auto* live = heightmap();
    return live && std::isfinite(x) && std::isfinite(y) ? live->sampleBilinear(x, y) : 0.0F;
}

std::unique_ptr<HeightmapTarget> createHeightmapTarget(std::string id,
                                                       procgen::Heightmap* heightmap) {
    return std::make_unique<HeightmapTarget>(std::move(id), heightmap);
}

editing::Result<int> applyHeightmapBrush(procgen::Heightmap* heightmap, float centerX,
                                         float centerY, float radius, float strength) {
    if (!heightmap || !std::isfinite(centerX) || !std::isfinite(centerY) || !std::isfinite(radius) ||
        !std::isfinite(strength) || radius < 0.0F)
        return eve::editing::failed<int>(
            editing::Status::Rejected, editing::RuleId("procgen.heightmap.invalid-brush"),
            "Heightmap brush requires a target, finite coordinates and strength, and non-negative finite radius");
    const double minX = std::max(0.0, std::floor(double(centerX) - radius));
    const double minY = std::max(0.0, std::floor(double(centerY) - radius));
    const double maxX = std::min(double(heightmap->getWidth() - 1), std::ceil(double(centerX) + radius));
    const double maxY = std::min(double(heightmap->getHeight() - 1), std::ceil(double(centerY) + radius));
    if (strength == 0.0F || minX > maxX || minY > maxY) {
        return editing::Result<int>::success(0, eve::Status::success(editing::Status::NoOp));
    }
    const double edge    = double(radius) + 0.5;
    int changed = 0;
    for (int y = static_cast<int>(minY); y <= static_cast<int>(maxY); ++y) {
        for (int x = static_cast<int>(minX); x <= static_cast<int>(maxX); ++x) {
            const double distance = std::hypot(double(x) - centerX, double(y) - centerY);
            if (distance > radius) continue;
            const float oldHeight = heightmap->height(x, y);
            const float newHeight =
                static_cast<float>(std::clamp(oldHeight + strength * (1.0 - distance / edge), 0.0, 1.0));
            if (newHeight == oldHeight) continue;
            heightmap->setHeight(x, y, newHeight);
            ++changed;
        }
    }
    return eve::editing::applied<int>(changed);
}

}  // namespace eve::procgen_editing
