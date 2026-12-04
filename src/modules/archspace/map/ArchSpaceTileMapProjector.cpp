#include "archspace/map/ArchSpaceTileMapProjector.h"

#include "archspace/ArchSpaceDocument.h"
#include "map/TileLayer.h"

#include <cmath>
#include <limits>
#include <utility>

namespace eve::archspace_map {
namespace {

eve::Result<void> ok() { return eve::Result<void>::success(eve::Status::success(eve::StatusCode::Applied)); }

int gidFor(const ArchSpaceTilePalette& palette, archspace::GridCellKind kind) {
    switch (kind) {
        case archspace::GridCellKind::Floor: return palette.floorGid;
        case archspace::GridCellKind::Wall: return palette.wallGid;
        case archspace::GridCellKind::Portal: return palette.portalGid;
        case archspace::GridCellKind::Solid: return palette.solidGid;
        case archspace::GridCellKind::Empty: return 0;
    }
    return 0;
}

}  // namespace

TileMapProjector::~TileMapProjector() { clear(); }

const char* TileMapProjector::kind() const noexcept { return orientation_ == "isometric" ? "tile.iso" : "tile.ortho"; }

void TileMapProjector::setLevelId(std::string levelId) { levelId_ = std::move(levelId); }

void TileMapProjector::setCellSize(float cellSize) { cellSize_ = cellSize; }

eve::Result<void> TileMapProjector::setOrientation(std::string orientation) {
    if (orientation != "orthogonal" && orientation != "isometric")
        return eve::Result<void>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::InvalidArgument, "ArchSpace tile orientation must be orthogonal or isometric",
            "orientation", {}, "archspace.map"));
    orientation_ = std::move(orientation);
    return ok();
}

void TileMapProjector::setPalette(ArchSpaceTilePalette palette) { palette_ = palette; }

void TileMapProjector::setLayer(map::TileLayer* layer) {
    if (layer_ == layer) return;
    if (ownsLayer_) ecs::DestroyEntity(layer_);
    layer_     = layer;
    ownsLayer_ = false;
}

eve::Result<void> TileMapProjector::sync(const archspace::Document& document, std::uint64_t revision) {
    if (levelId_.empty())
        return eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument,
                                                                 "ArchSpace TileMapProjector requires levelId",
                                                                 "levelId", {}, "archspace.map"));
    if (static_cast<double>(cellSize_) > std::numeric_limits<int>::max())
        return eve::Result<void>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::InvalidArgument, "ArchSpace tile size exceeds the TileLayer tileset range", "cellSize",
            {}, "archspace.map"));

    auto baked = archspace::bakeGridProjection(document, levelId_, static_cast<double>(cellSize_), orientation_);
    if (!baked.ok()) return eve::Result<void>::failure(baked.status());
    auto grid = std::move(baked).takeValue();

    if (grid.width == 0 || grid.height == 0) {
        if (layer_) layer_->clear();
        grid_     = std::move(grid);
        revision_ = revision;
        return ok();
    }

    constexpr double maxOrigin = std::numeric_limits<float>::max();
    if (std::abs(grid.originX) > maxOrigin || std::abs(grid.originZ) > maxOrigin)
        return eve::Result<void>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::InvalidArgument, "ArchSpace grid origin exceeds the TileLayer coordinate range",
            "origin", {}, "archspace.map"));

    if (!layer_) {
        layer_     = map::TileLayer::createLayer(grid.width, grid.height, cellSize_, cellSize_);
        ownsLayer_ = true;
    } else {
        layer_->resize(grid.width, grid.height);
        layer_->setTileSize(cellSize_, cellSize_);
    }

    layer_->setOrigin(static_cast<float>(grid.originX), static_cast<float>(grid.originZ));
    layer_->config()->orientation =
        orientation_ == "isometric" ? map::MapOrientation::Isometric : map::MapOrientation::Orthogonal;
    layer_->setTileNavigationProfile(palette_.floorGid, true, 1.f, 15, 15, false);
    layer_->setTileNavigationProfile(palette_.portalGid, true, 1.f, 15, 15, false);
    layer_->setTileNavigationProfile(palette_.wallGid, false, 0.f, 0, 0, true);
    layer_->setTileNavigationProfile(palette_.solidGid, false, 0.f, 0, 0, true);

    for (int z = 0; z < grid.height; ++z) {
        for (int x = 0; x < grid.width; ++x) {
            const std::size_t idx =
                static_cast<std::size_t>(z) * static_cast<std::size_t>(grid.width) + static_cast<std::size_t>(x);
            const int gid = gidFor(palette_, grid.cells[idx]);
            if (gid != 0) layer_->setTile(x, z, gid);
        }
    }
    grid_     = std::move(grid);
    revision_ = revision;
    return ok();
}

void TileMapProjector::clear() {
    if (ownsLayer_) ecs::DestroyEntity(layer_);
    layer_     = nullptr;
    ownsLayer_ = false;
    grid_      = {};
    revision_  = 0;
}

}  // namespace eve::archspace_map
