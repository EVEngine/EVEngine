#include "procgen/physics/GtsTerrainColliderRuntime.h"

#include "common/Exception.h"
#include "physics/Body3D.h"
#include "physics/Shape3D.h"
#include "physics/World3D.h"
#include "procgen/GtsTerrainLod.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace eve::procgen_physics {
namespace {
struct ColliderTile {
    std::unique_ptr<physics::Body3D>  body;
    std::unique_ptr<physics::Shape3D> shape;

    bool live() const { return body && body->isValid(); }
};
}  // namespace
struct GtsTerrainColliderRuntime::Impl {
    std::vector<ColliderTile> tiles;
    std::uint64_t             revision = 0;
};
GtsTerrainColliderRuntime::GtsTerrainColliderRuntime() : impl_(std::make_unique<Impl>()) {}
GtsTerrainColliderRuntime::~GtsTerrainColliderRuntime() = default;
Result<std::uint64_t> GtsTerrainColliderRuntime::replace(const procgen::GtsTerrainLodSet& lods, physics::World3D& world,
                                                         int level, float ox, float oy, float oz) {
    if (!world.isValid() || level < 0 || level >= lods.getLevelCount() || !std::isfinite(ox) || !std::isfinite(oy) ||
        !std::isfinite(oz))
        return Result<std::uint64_t>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                                "GTS collider world, level or origin is invalid",
                                                                "procgen.physics.gtsTerrainCollider"));
    try {
        auto candidate = std::make_unique<Impl>();
        candidate->tiles.resize(static_cast<std::size_t>(lods.getTileCount()));
        constexpr double coordinateLimit = std::numeric_limits<float>::max();
        for (int tileIndex = 0; tileIndex < lods.getTileCount(); ++tileIndex) {
            const auto* tile = lods.tileAt(tileIndex);
            if (!tile || level >= static_cast<int>(tile->levels.size())) {
                return Result<std::uint64_t>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                                        "GTS collider tile level is missing",
                                                                        "procgen.physics.gtsTerrainCollider"));
            }
            const auto& mesh = tile->levels[static_cast<std::size_t>(level)];
            if (mesh.empty()) continue;
            const double x = static_cast<double>(ox) + tile->offsetX;
            const double z = static_cast<double>(oz) + tile->offsetZ;
            if (!std::isfinite(x) || !std::isfinite(z) || std::abs(x) > coordinateLimit ||
                std::abs(z) > coordinateLimit)
                return Result<std::uint64_t>::failure(Diagnostic::error(
                    DiagnosticCode::InvalidArgument, "GTS collider tile position is outside the physics range",
                    "procgen.physics.gtsTerrainCollider"));
            std::vector<std::int32_t> indices;
            indices.reserve(mesh.indices().size());
            for (auto index : mesh.indices()) {
                if (index > static_cast<std::uint32_t>(std::numeric_limits<std::int32_t>::max()))
                    throw eve::Exception("mesh index exceeds physics range");
                indices.push_back(static_cast<std::int32_t>(index));
            }
            auto& owned = candidate->tiles[static_cast<std::size_t>(tileIndex)];
            owned.body.reset(world.newBody("static", static_cast<float>(x), oy, static_cast<float>(z)));
            if (!owned.body) throw eve::Exception("collider body creation returned null");
            owned.shape.reset(owned.body->newTriangleMeshShape(mesh.positions(), indices));
            if (!owned.shape) throw eve::Exception("shape creation returned null");
        }
        candidate->revision = impl_->revision + 1;
        if (!candidate->revision) ++candidate->revision;
        impl_.swap(candidate);
        return Result<std::uint64_t>::success(impl_->revision);
    } catch (const std::exception& error) {
        return Result<std::uint64_t>::failure(
            Diagnostic::error(DiagnosticCode::Failed, error.what(), "procgen.physics.gtsTerrainCollider"));
    }
}
Result<int> GtsTerrainColliderRuntime::clear() {
    const int count = static_cast<int>(
        std::count_if(impl_->tiles.begin(), impl_->tiles.end(), [](const ColliderTile& tile) { return tile.live(); }));
    impl_->tiles.clear();
    ++impl_->revision;
    if (!impl_->revision) ++impl_->revision;
    return Result<int>::success(count);
}
physics::Body3D* GtsTerrainColliderRuntime::getBody(int index) const {
    if (index < 0 || index >= static_cast<int>(impl_->tiles.size())) return nullptr;
    const auto& tile = impl_->tiles[static_cast<std::size_t>(index)];
    return tile.live() ? tile.body.get() : nullptr;
}
int           GtsTerrainColliderRuntime::getTileCount() const { return static_cast<int>(impl_->tiles.size()); }
std::uint64_t GtsTerrainColliderRuntime::getRevision() const { return impl_->revision; }
}  // namespace eve::procgen_physics
