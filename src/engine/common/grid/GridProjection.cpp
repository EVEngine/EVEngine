#include "common/grid/GridProjection.h"
#include "common/Exception.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace eve::grid {
namespace {

bool staggerDoShift(const GridConfig &cfg, int cx, int cy) {
    const int  major = (cfg.staggerAxis == StaggerAxis::Y) ? cy : cx;
    const bool odd   = (major & 1) != 0;
    return cfg.staggerIndex == StaggerIndex::Odd ? odd : !odd;
}

}  // namespace

PlanarPoint cellToWorld(const GridConfig &cfg, int cx, int cy) {
    const float tw = cellPitchX(cfg);
    const float th = cellPitchY(cfg);
    switch (cfg.layout) {
        case GridLayout::Rectangle: return {cfg.originX + float(cx) * tw, cfg.originY + float(cy) * th};
        case GridLayout::Isometric:
        case GridLayout::IsometricZAsY:
            // 菱形投影（IsometricZAsY 在 v1 与 Isometric 同构，Z-as-Y 由平面轴承担）。
            return {cfg.originX + (float(cx) - float(cy)) * tw * 0.5f,
                    cfg.originY + (float(cx) + float(cy)) * th * 0.5f};
        case GridLayout::Staggered:
        case GridLayout::Hexagon: {
            const bool hex = cfg.layout == GridLayout::Hexagon && cfg.hexSideLength > 0.f;
            if (cfg.staggerAxis == StaggerAxis::Y) {
                const float pitchY = hex ? (th + cfg.hexSideLength) * 0.5f : th * 0.5f;
                return {cfg.originX + float(cx) * tw + (staggerDoShift(cfg, cx, cy) ? tw * 0.5f : 0.f),
                        cfg.originY + float(cy) * pitchY};
            } else {
                const float pitchX = hex ? (tw + cfg.hexSideLength) * 0.5f : tw * 0.5f;
                return {cfg.originX + float(cx) * pitchX,
                        cfg.originY + float(cy) * th + (staggerDoShift(cfg, cx, cy) ? th * 0.5f : 0.f)};
            }
        }
    }
    return {};
}

float cellToDepthY(const GridConfig &cfg, int cx, int cy) { return cellToWorld(cfg, cx, cy).y + cfg.cellH; }

CellCoord worldToCell(const GridConfig &cfg, float px, float py, int mapW, int mapH) {
    const double tw = double(cfg.cellW) + cfg.cellGapX;
    const double th = double(cfg.cellH) + cfg.cellGapY;
    if (!std::isfinite(px) || !std::isfinite(py) || !std::isfinite(cfg.originX) || !std::isfinite(cfg.originY) ||
        !std::isfinite(tw) || !std::isfinite(th) || tw <= 0.0 || th <= 0.0 || !std::isfinite(cfg.hexSideLength))
        throw eve::Exception("Grid picking requires finite coordinates and positive finite cell pitches.");
    const auto floorIndex = [](double value) {
        const double rounded = std::floor(value);
        if (!std::isfinite(rounded) || rounded < std::numeric_limits<int>::min() ||
            rounded > std::numeric_limits<int>::max())
            throw eve::Exception("Grid coordinate exceeds the supported integer range.");
        return static_cast<int>(rounded);
    };
    const double lx = double(px) - cfg.originX;
    const double ly = double(py) - cfg.originY;
    switch (cfg.layout) {
        case GridLayout::Rectangle: {
            return {floorIndex(lx / tw), floorIndex(ly / th)};
        }
        case GridLayout::Isometric:
        case GridLayout::IsometricZAsY: {
            const double a = lx / tw;
            const double b = ly / th;
            return {floorIndex(b + a), floorIndex(b - a)};
        }
        default: {
            // 最近格中心（staggered / hex）。
            CellCoord closest{};
            double    best = std::numeric_limits<double>::infinity();
            const int w    = std::max(1, mapW);
            const int h    = std::max(1, mapH);
            for (int y = 0; y < h; ++y) {
                for (int x = 0; x < w; ++x) {
                    auto [wx, wy] = cellToWorld(cfg, x, y);
                    if (!std::isfinite(wx) || !std::isfinite(wy))
                        throw eve::Exception("Grid cell position exceeds the supported float range.");
                    const double dx = double(wx) + cfg.cellW * 0.5 - px;
                    const double dy = double(wy) + cfg.cellH * 0.5 - py;
                    const double d  = dx * dx + dy * dy;
                    if (d < best) {
                        best    = d;
                        closest = {x, y};
                    }
                }
            }
            return closest;
        }
    }
}

}  // namespace eve::grid
