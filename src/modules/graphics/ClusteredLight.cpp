// eve-hot-path
#include "graphics/ClusteredLight.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <vector>

namespace eve::graphics {

void buildClusteredLighting(ClusteredLightingUpload& out, const std::vector<ClusteredLightGpu>& points,
                            const std::vector<ClusteredLightGpu>& dirs, const glm::mat4& view, float nearZ, float farZ,
                            int screenW, int screenH, float fovYRad, const glm::vec4& ambient) {
    out.overflowClusterCount       = 0;
    out.droppedLightReferenceCount = 0;
    out.ambient = ambient;
    out.view = view;
    out.clipInfo = glm::vec4(nearZ, farZ, float(std::max(screenW, 1)), float(std::max(screenH, 1)));
    out.gridInfo = glm::vec4(float(ClusteredLightConfig::kTilesX), float(ClusteredLightConfig::kTilesY),
                             float(ClusteredLightConfig::kSlices), 0.f);

    if (!dirs.empty()) {
        glm::vec3 d(dirs[0].posRadius);
        if (glm::length(d) < 1e-6f) d = glm::vec3(0.f, 1.f, 0.f);
        else d = glm::normalize(d);
        out.primaryDir = glm::vec4(d, 1.f);
        out.primaryColor = dirs[0].color;
    } else {
        out.primaryDir = glm::vec4(0.f, 1.f, 0.f, 0.f);
        out.primaryColor = glm::vec4(0.f);
    }

    const int maxPts = std::min(int(points.size()), ClusteredLightConfig::kMaxLights);
    out.truncatedLightCount = uint32_t(points.size() - size_t(maxPts));
    out.lights.assign(points.begin(), points.begin() + maxPts);
    out.gridInfo.w = float(out.lights.size());

    const int C = ClusteredLightConfig::kClusterCount;
    out.clusterTable.assign(size_t(C), ClusterTableEntry{});
    // The frame-wide light budget bounds candidate membership. A dense bitset
    // avoids thousands of independently allocated small vectors per view.
    constexpr size_t wordsPerCluster = (ClusteredLightConfig::kMaxLights + 63) / 64;
    std::array<std::array<uint64_t, wordsPerCluster>, ClusteredLightConfig::kClusterCount> candidates{};

    const float nx = nearZ;
    const float fx = std::max(farZ, nearZ + 1e-3f);
    const float tanHalfFov = std::tan(std::max(fovYRad, 1e-3f) * 0.5f);
    const float aspect = out.clipInfo.z / std::max(out.clipInfo.w, 1.f);

    for (uint32_t li = 0; li < uint32_t(out.lights.size()); ++li) {
        const auto &L = out.lights[li];
        const glm::vec3 worldPos(L.posRadius);
        const float radius = std::max(L.posRadius.w, 0.01f);
        const glm::vec4 vp = view * glm::vec4(worldPos, 1.f);
        const glm::vec3 viewPos(vp);
        const float zCenter = -viewPos.z;  // positive depth in front of camera (RH)
        const float z0 = zCenter - radius;
        const float z1 = zCenter + radius;
        if (z1 < nx || z0 > fx) continue;

        const float zMin = std::max(z0, nx);
        const float zMax = std::min(z1, fx);
        const int slice0 = std::clamp(
            int(std::floor((zMin - nx) / (fx - nx) * float(ClusteredLightConfig::kSlices))), 0,
            ClusteredLightConfig::kSlices - 1);
        const int slice1 = std::clamp(
            int(std::floor((zMax - nx) / (fx - nx) * float(ClusteredLightConfig::kSlices))), 0,
            ClusteredLightConfig::kSlices - 1);

        // Tangents to the sphere in each axial plane bound its perspective
        // projection. Projecting the center +/- radius at center depth misses
        // the silhouette of nearby lights. A sphere crossing the eye plane
        // conservatively covers the screen; its Z range is still clipped above.
        auto projectedBounds = [&](float coordinate, float scale) {
            if (zCenter <= radius) return glm::vec2(-1.f, 1.f);
            const double z = zCenter, r = radius, p = coordinate;
            const double tangent     = r * std::sqrt(p * p + z * z - r * r);
            const double denominator = (z * z - r * r) * double(scale);
            return glm::vec2(float((p * z - tangent) / denominator), float((p * z + tangent) / denominator));
        };
        const auto xBounds = projectedBounds(viewPos.x, tanHalfFov * aspect);
        const auto yBounds = projectedBounds(viewPos.y, tanHalfFov);
        if (xBounds.y < -1.f || xBounds.x > 1.f || yBounds.y < -1.f || yBounds.x > 1.f) continue;
        auto toTile = [](float unit, int count) {
            return std::clamp(int(std::floor(std::clamp(unit, 0.f, 1.f) * float(count))), 0, count - 1);
        };
        const int tx0 = toTile(xBounds.x * 0.5f + 0.5f, ClusteredLightConfig::kTilesX);
        const int tx1 = toTile(xBounds.y * 0.5f + 0.5f, ClusteredLightConfig::kTilesX);
        const int ty0 = toTile(0.5f - yBounds.y * 0.5f, ClusteredLightConfig::kTilesY);
        const int ty1 = toTile(0.5f - yBounds.x * 0.5f, ClusteredLightConfig::kTilesY);

        for (int sz = slice0; sz <= slice1; ++sz) {
            for (int ty = ty0; ty <= ty1; ++ty) {
                for (int tx = tx0; tx <= tx1; ++tx) {
                    const int cid =
                        (sz * ClusteredLightConfig::kTilesY + ty) * ClusteredLightConfig::kTilesX + tx;
                    candidates[size_t(cid)][li / 64u] |= uint64_t(1) << (li % 64u);
                }
            }
        }
    }

    out.lightIndices.clear();
    size_t referenceCount = 0;
    for (const auto& cluster : candidates) {
        uint32_t count = 0;
        for (const auto word : cluster) count += uint32_t(std::popcount(word));
        referenceCount += std::min(count, uint32_t(ClusteredLightConfig::kMaxLightsPerCluster));
    }
    out.lightIndices.reserve(std::max(referenceCount, size_t(1)));
    std::array<float, ClusteredLightConfig::kMaxLights> intensities{};
    for (size_t i = 0; i < out.lights.size(); ++i) intensities[i] = glm::length(glm::vec3(out.lights[i].color));
    for (int ci = 0; ci < C; ++ci) {
        std::array<uint32_t, ClusteredLightConfig::kMaxLights> list;
        size_t                                                 count = 0;
        for (size_t wordIndex = 0; wordIndex < wordsPerCluster; ++wordIndex) {
            auto word = candidates[size_t(ci)][wordIndex];
            while (word != 0) {
                list[count++] = uint32_t(wordIndex * 64) + uint32_t(std::countr_zero(word));
                word &= word - 1;
            }
        }
        if (count > size_t(ClusteredLightConfig::kMaxLightsPerCluster)) {
            ++out.overflowClusterCount;
            out.droppedLightReferenceCount += uint32_t(count - size_t(ClusteredLightConfig::kMaxLightsPerCluster));
            // Explicit index tie-break preserves the prior stable ordering
            // without stable_sort's temporary heap allocation.
            std::partial_sort(list.begin(), list.begin() + ClusteredLightConfig::kMaxLightsPerCluster,
                              list.begin() + count, [&](uint32_t a, uint32_t b) {
                                  if (intensities[a] != intensities[b]) return intensities[a] > intensities[b];
                                  return a < b;
                              });
            count = size_t(ClusteredLightConfig::kMaxLightsPerCluster);
        }
        out.clusterTable[size_t(ci)].offset = uint32_t(out.lightIndices.size());
        out.clusterTable[size_t(ci)].count  = uint32_t(count);
        out.lightIndices.insert(out.lightIndices.end(), list.begin(), list.begin() + count);
    }
    if (out.lightIndices.empty()) out.lightIndices.push_back(0);
    out.active = true;
}

}  // namespace eve::graphics
