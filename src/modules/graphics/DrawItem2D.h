#pragma once

#include "graphics/BlendMode.h"
#include "graphics/Color.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <utility>
#include <vector>

namespace eve::graphics {

class Camera2D;
class Canvas;
class Quad;
class Shader;
class Texture;

/** @brief Shared 2D draw queue item (sprites + tiles). */
struct DrawItem2D {
    float x = 0.f;
    float y = 0.f;
    float w = 0.f;
    float h = 0.f;
    float depthY = 0.f;
    /** @brief Degrees, clockwise, around the rectangle center (screen Y-down). */
    float rotation = 0.f;
    /** @brief Normalized transform pivot; (0,0) top-left, (0.5,0.5) center. */
    float anchorX = 0.5f, anchorY = 0.5f;
    bool flipX = false, flipY = false;
    /** @brief Explicit back-to-front order among ordered items on the same canvas and layer. */
    int  order = 0;
    bool hasOrder = false;
    Color color{1.f, 1.f, 1.f, 1.f};
    int layer = 0;
    /** @brief 2D quad blending (alpha / additive / opaque). */
    BlendMode blend = BlendMode::Alpha;
    Texture *texture = nullptr;
    Texture *normal = nullptr;
    Quad *quad = nullptr;
    Shader *shader = nullptr;
    Canvas *canvas = nullptr;
    Camera2D *camera = nullptr;
    bool receiveLight = true;
    bool litPath = false;
    /** @brief Sample and perturb the resolved 3D scene instead of drawing the texture color. */
    bool sceneColorDistortion = false;
    /** @brief Maximum displacement in screen pixels for sceneColorDistortion. */
    float distortionStrength = 0.f;
    bool hasUV = false;
    /** @brief Atlas-packed rotated region: corner UVs are remapped (rotated 90°). */
    bool rotatedUV = false;
    float u0 = 0.f, v0 = 0.f, u1 = 1.f, v1 = 1.f;
    /** @brief Screen-space camera already resolved; if cameraEntity set, RenderSystem resolves. */
    float camX = 0.f, camY = 0.f, camZoom = 1.f;
    bool camValid = false;
    Color camClear{0.1f, 0.1f, 0.12f, 1.f};
    float camAmbientR = 0.15f, camAmbientG = 0.15f, camAmbientB = 0.18f;
};

/**
 * @brief Group offscreen targets before the screen, then sort each layer by depth.
 * @details Items with explicit order are then reordered within the slots occupied
 * by explicitly ordered items in that target and layer. Equal keys retain
 * submission order. Unordered items keep their depth-sorted positions.
 */
inline void sortDrawItems2D(std::vector<DrawItem2D> &items) {
    std::stable_sort(items.begin(), items.end(), [](const DrawItem2D &a, const DrawItem2D &b) {
        const bool aOff = a.canvas != nullptr;
        const bool bOff = b.canvas != nullptr;
        if (aOff != bOff) return aOff && !bOff;
        if (a.canvas != b.canvas) return std::less<Canvas *>{}(a.canvas, b.canvas);
        if (a.layer != b.layer) return a.layer < b.layer;
        if (std::isnan(b.depthY)) return !std::isnan(a.depthY);
        return a.depthY < b.depthY;
    });

    std::vector<DrawItem2D> ordered;
    for (auto first = items.begin(); first != items.end();) {
        const auto last = std::find_if(first, items.end(), [&](const DrawItem2D &item) {
            return item.canvas != first->canvas || item.layer != first->layer;
        });
        for (auto item = first; item != last; ++item) {
            if (item->hasOrder) ordered.push_back(*item);
        }
        std::stable_sort(ordered.begin(), ordered.end(),
                         [](const DrawItem2D &a, const DrawItem2D &b) { return a.order < b.order; });
        auto next = ordered.begin();
        for (auto item = first; item != last; ++item) {
            if (item->hasOrder) *item = std::move(*next++);
        }
        ordered.clear();
        first = last;
    }
}

}  // namespace eve::graphics
