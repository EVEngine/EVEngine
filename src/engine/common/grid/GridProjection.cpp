#include "common/grid/GridProjection.h"

#include <algorithm>
#include <cmath>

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
            return {cfg.originX + float(cx - cy) * tw * 0.5f, cfg.originY + float(cx + cy) * th * 0.5f};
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
    switch (cfg.layout) {
        case GridLayout::Rectangle: {
            const float lx = px - cfg.originX;
            const float ly = py - cfg.originY;
            const float tw = cfg.cellW > 0.f ? cellPitchX(cfg) : 1.f;
            const float th = cfg.cellH > 0.f ? cellPitchY(cfg) : 1.f;
            return {int(std::floor(lx / tw)), int(std::floor(ly / th))};
        }
        case GridLayout::Isometric:
        case GridLayout::IsometricZAsY: {
            const float lx = px - cfg.originX;
            const float ly = py - cfg.originY;
            const float tw = cfg.cellW > 0.f ? cellPitchX(cfg) * 0.5f : 1.f;
            const float th = cfg.cellH > 0.f ? cellPitchY(cfg) * 0.5f : 1.f;
            const float a  = lx / tw;
            const float b  = ly / th;
            return {int(std::floor((b + a) * 0.5f)), int(std::floor((b - a) * 0.5f))};
        }
        default: {
            // 最近格中心（staggered / hex）。
            CellCoord closest{};
            float     best = 1e30f;
            const int w    = std::max(1, mapW);
            const int h    = std::max(1, mapH);
            for (int y = 0; y < h; ++y) {
                for (int x = 0; x < w; ++x) {
                    auto [wx, wy] = cellToWorld(cfg, x, y);
                    wx += cfg.cellW * 0.5f;
                    wy += cfg.cellH * 0.5f;
                    const float dx = wx - px;
                    const float dy = wy - py;
                    const float d  = dx * dx + dy * dy;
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
