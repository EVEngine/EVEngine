#include "building/FootprintRotation.h"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace eve::building::placement_detail {
namespace {

// odd-r offset（staggerAxis=Y, odd）pointy-top hex <-> cube。
void offsetToCube(int col, int row, int &x, int &y, int &z) {
    x = col - (row - (row & 1)) / 2;
    y = row;
    z = -x - y;
}

void cubeToOffset(int x, int y, int &col, int &row) {
    row = y;
    col = x + (row - (row & 1)) / 2;
}

}  // namespace

void foreachRotatedFootprint(int w, int h, const std::vector<uint8_t> &mask, int steps, bool hexMode,
                             const std::function<void(int lx, int ly)> &fn) {
    if (!fn) return;
    if (w <= 0) w = 1;
    if (h <= 0) h = 1;

    // 1. 收集实心局部格。
    std::vector<std::pair<int, int>> solid;
    for (int ly = 0; ly < h; ++ly) {
        for (int lx = 0; lx < w; ++lx) {
            bool solidCell = true;
            if (!mask.empty()) {
                const auto idx = std::size_t(ly) * std::size_t(w) + std::size_t(lx);
                solidCell      = idx < mask.size() && mask[idx] != 0;
            }
            if (solidCell) solid.emplace_back(lx, ly);
        }
    }
    if (solid.empty()) return;

    // 2. 旋转到归一化局部坐标。
    std::vector<std::pair<int, int>> rotated;
    rotated.reserve(solid.size());
    int minX = 1 << 30, minY = 1 << 30;
    for (const auto &c : solid) {
        int rx = c.first;
        int ry = c.second;
        if (hexMode) {
            int x = 0, y = 0, z = 0;
            offsetToCube(c.first, c.second, x, y, z);
            const int s = ((steps % 6) + 6) % 6;
            for (int i = 0; i < s; ++i) {
                const int nx = -z;
                const int ny = -x;
                const int nz = -y;
                x            = nx;
                y            = ny;
                z            = nz;
            }
            cubeToOffset(x, y, rx, ry);
        } else {
            const int q = ((steps % 4) + 4) % 4;
            switch (q) {
                case 1:  // 90° CCW
                    rx = c.second;
                    ry = w - 1 - c.first;
                    break;
                case 2:  // 180°
                    rx = w - 1 - c.first;
                    ry = h - 1 - c.second;
                    break;
                case 3:  // 270° CCW / 90° CW
                    rx = h - 1 - c.second;
                    ry = c.first;
                    break;
                default: break;
            }
        }
        rotated.emplace_back(rx, ry);
        minX = std::min(minX, rx);
        minY = std::min(minY, ry);
    }
    for (const auto &c : rotated) fn(c.first - minX, c.second - minY);
}

void rotatedFootprintSize(int w, int h, const std::vector<uint8_t> &mask, int steps, bool hexMode, int &outW,
                          int &outH) {
    int maxX = -1;
    int maxY = -1;
    foreachRotatedFootprint(w, h, mask, steps, hexMode, [&](int lx, int ly) {
        maxX = std::max(maxX, lx);
        maxY = std::max(maxY, ly);
    });
    outW = maxX + 1;
    outH = maxY + 1;
}

}  // namespace eve::building::placement_detail
