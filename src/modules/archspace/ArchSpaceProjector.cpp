#include "archspace/ArchSpaceProjector.h"

#include "archspace/ArchSpaceDocument.h"
#include "archspace/ArchSpaceQuery.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace eve::archspace {
namespace {

constexpr double kMinimumCellSize  = 1e-8;
constexpr double kMaximumGridCells = 16.0 * 1024 * 1024;

std::size_t gridIndex(const GridProjection& grid, int x, int z) {
    return static_cast<std::size_t>(z) * static_cast<std::size_t>(grid.width) + static_cast<std::size_t>(x);
}

void stampSegment(GridProjection& grid, Vec2 a, Vec2 b, GridCellKind kind) {
    // Every wall endpoint contributes to the bounded grid above. Measure in cells
    // so large world coordinates never enter a squared-length calculation.
    const double cellsX = (b.x - a.x) / grid.cellSize;
    const double cellsZ = (b.z - a.z) / grid.cellSize;
    const int    steps  = std::max(1, static_cast<int>(std::ceil(2.0 * std::hypot(cellsX, cellsZ))));
    for (int s = 0; s <= steps; ++s) {
        const double t  = static_cast<double>(s) / static_cast<double>(steps);
        const double x  = a.x + (b.x - a.x) * t;
        const double z  = a.z + (b.z - a.z) * t;
        const double cx = (x - grid.originX) / grid.cellSize;
        const double cz = (z - grid.originZ) / grid.cellSize;
        if (!(cx >= 0.0 && cx < grid.width && cz >= 0.0 && cz < grid.height)) continue;
        const std::size_t idx = gridIndex(grid, static_cast<int>(cx), static_cast<int>(cz));
        if (kind == GridCellKind::Wall || grid.cells[idx] == GridCellKind::Empty ||
            grid.cells[idx] == GridCellKind::Floor) {
            grid.cells[idx] = kind;
        }
    }
}

}  // namespace

eve::Result<void> MeshSceneProjector::sync(const Document& document, std::uint64_t revision) {
    mesh_     = document.bakeMesh();
    revision_ = revision;
    return eve::Result<void>::success(eve::Status::success(eve::StatusCode::Applied));
}

void MeshSceneProjector::clear() {
    mesh_     = {};
    revision_ = 0;
}

eve::Result<GridProjection> bakeGridProjection(const Document& document, const std::string& levelId, double cellSize,
                                               const std::string& orientation) {
    const Node* level = document.find(levelId);
    if (!level || level->kind != NodeKind::Level)
        return eve::Result<GridProjection>::failure(
            eve::Diagnostic::error(eve::DiagnosticCode::NotFound, "ArchSpace grid bake requires an existing level",
                                   "levelId", {}, "archspace.grid"));
    if (!std::isfinite(cellSize) || cellSize <= kMinimumCellSize)
        return eve::Result<GridProjection>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::InvalidArgument, "ArchSpace grid cellSize must be finite and greater than 1e-8",
            "cellSize", {}, "archspace.grid"));
    if (orientation != "orthogonal" && orientation != "isometric")
        return eve::Result<GridProjection>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::InvalidArgument, "ArchSpace grid orientation must be orthogonal or isometric",
            "orientation", {}, "archspace.grid"));

    double minX = std::numeric_limits<double>::infinity();
    double minZ = std::numeric_limits<double>::infinity();
    double maxX = -std::numeric_limits<double>::infinity();
    double maxZ = -std::numeric_limits<double>::infinity();
    bool   any  = false;
    for (const auto& [id, node] : document.nodes()) {
        (void)id;
        if (node.kind == NodeKind::Zone && node.parentId == levelId) {
            for (const auto& p : node.polygon) {
                minX = std::min(minX, p.x);
                minZ = std::min(minZ, p.z);
                maxX = std::max(maxX, p.x);
                maxZ = std::max(maxZ, p.z);
                any  = true;
            }
        } else if (node.kind == NodeKind::Wall && node.parentId == levelId) {
            minX = std::min({minX, node.start.x, node.end.x});
            minZ = std::min({minZ, node.start.z, node.end.z});
            maxX = std::max({maxX, node.start.x, node.end.x});
            maxZ = std::max({maxZ, node.start.z, node.end.z});
            any  = true;
        }
    }
    GridProjection grid;
    grid.cellSize    = cellSize;
    grid.orientation = orientation;
    if (!any) {
        grid.width  = 0;
        grid.height = 0;
        return eve::Result<GridProjection>::success(std::move(grid));
    }
    // Pad one cell so wall midlines near the AABB edge stay in-bounds.
    minX -= cellSize;
    minZ -= cellSize;
    maxX += cellSize;
    maxZ += cellSize;
    const double width  = std::ceil((maxX - minX) / cellSize);
    const double height = std::ceil((maxZ - minZ) / cellSize);
    if (!std::isfinite(width) || !std::isfinite(height) ||
        std::max(1.0, width) * std::max(1.0, height) > kMaximumGridCells)
        return eve::Result<GridProjection>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument,
                                                                           "ArchSpace grid exceeds the 16M-cell budget",
                                                                           "size", {}, "archspace.grid"));
    grid.originX            = minX;
    grid.originZ            = minZ;
    grid.width              = static_cast<int>(std::max(1.0, width));
    grid.height             = static_cast<int>(std::max(1.0, height));
    const std::size_t count = static_cast<std::size_t>(grid.width) * static_cast<std::size_t>(grid.height);
    grid.cells.assign(count, GridCellKind::Empty);
    grid.regionIds.assign(count, {});

    SpaceQuery query(document);
    for (int z = 0; z < grid.height; ++z) {
        for (int x = 0; x < grid.width; ++x) {
            const Vec2 sample{grid.originX + (static_cast<double>(x) + 0.5) * cellSize,
                              grid.originZ + (static_cast<double>(z) + 0.5) * cellSize};
            const auto region = query.regionAt(sample, levelId);
            if (!region) continue;
            const std::size_t idx = gridIndex(grid, x, z);
            grid.cells[idx]       = GridCellKind::Floor;
            grid.regionIds[idx]   = region->id;
        }
    }

    for (const auto& [id, node] : document.nodes()) {
        (void)id;
        if (node.kind == NodeKind::Wall && node.parentId == levelId) {
            stampSegment(grid, node.start, node.end, GridCellKind::Wall);
        } else if (node.kind == NodeKind::Portal && node.parentId == levelId) {
            stampSegment(grid, Vec2{node.portalPosition.x, node.portalPosition.z},
                         Vec2{node.portalPosition.x, node.portalPosition.z}, GridCellKind::Portal);
        } else if (node.kind == NodeKind::Opening) {
            const Node* wall = document.find(node.parentId);
            if (!wall || wall->parentId != levelId) continue;
            const Vec2 mid{wall->start.x + (wall->end.x - wall->start.x) * node.t,
                           wall->start.z + (wall->end.z - wall->start.z) * node.t};
            stampSegment(grid, mid, mid, GridCellKind::Portal);
        }
    }

    return eve::Result<GridProjection>::success(std::move(grid));
}

}  // namespace eve::archspace
