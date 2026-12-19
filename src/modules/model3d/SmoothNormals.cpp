#include "model3d/SmoothNormals.h"

#include <assimp/mesh.h>

#include <cmath>
#include <map>
#include <numeric>
#include <utility>
#include <vector>

namespace eve::model3d::detail {
namespace {
struct Edge {
    unsigned from, to;
    aiVector3D normal;
};

bool finiteVector(const aiVector3D &v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}
}  // namespace

SmoothStatus smoothNormals(aiMesh &mesh) {
    if (!mesh.HasPositions() || !mesh.HasFaces()) return SmoothStatus::NoSurface;

    // Match opposite half-edges by position so a UV split can still shade
    // continuously. Faces touching at only one point stay independent.
    constexpr float cosCrease = 0.17364818f;  // cos(80 degrees)
    std::map<std::pair<aiVector3D, aiVector3D>, Edge> edges;
    std::vector<unsigned> parent(mesh.mNumVertices);
    std::iota(parent.begin(), parent.end(), 0u);
    auto root = [&](unsigned i) {
        while (parent[i] != i) {
            parent[i] = parent[parent[i]];
            i = parent[i];
        }
        return i;
    };

    std::vector<aiVector3D> sums(mesh.mNumVertices);
    const auto *p = mesh.mVertices;
    bool any = false;
    for (unsigned f = 0; f < mesh.mNumFaces; ++f) {
        const auto &face = mesh.mFaces[f];
        const unsigned n = face.mNumIndices;
        if (n < 3) continue;
        const auto *idx = face.mIndices;
        if (!idx) return SmoothStatus::InvalidGeometry;
        for (unsigned k = 0; k < n; ++k)
            if (idx[k] >= mesh.mNumVertices || !finiteVector(p[idx[k]])) return SmoothStatus::InvalidGeometry;

        // One area vector per polygon, including both halves of a warped quad.
        aiVector3D normal;
        for (unsigned k = 2; k < n; ++k)
            normal += (p[idx[k - 1]] - p[idx[0]]) ^ (p[idx[k]] - p[idx[0]]);
        const float length = normal.Length();
        if (!(length > 0) || !std::isfinite(length)) continue;
        normal /= length;
        any = true;
        for (unsigned k = 0; k < n; ++k) {
            const unsigned i = idx[k], j = idx[(k + 1) % n];
            const auto next = p[j] - p[i];
            const auto prev = p[idx[k ? k - 1 : n - 1]] - p[i];
            // The two angles at a triangulation diagonal add up to the
            // original corner angle, avoiding a double vote for that face.
            const float angle = std::atan2((next ^ prev).Length(), next * prev);
            if (std::isfinite(angle)) sums[i] += normal * angle;
            if (p[i] == p[j]) continue;
            auto it = edges.find({p[j], p[i]});
            if (it == edges.end()) {
                edges.emplace(std::make_pair(p[i], p[j]), Edge{i, j, normal});
            } else {
                const auto &other = it->second;
                if (normal * other.normal >= cosCrease) {
                    parent[root(i)] = root(other.to);
                    parent[root(j)] = root(other.from);
                }
                edges.erase(it);
            }
        }
    }
    if (!any) return SmoothStatus::NoSurface;

    for (unsigned i = 0; i < mesh.mNumVertices; ++i)
        if (root(i) != i) sums[root(i)] += sums[i];
    if (!mesh.mNormals) mesh.mNormals = new aiVector3D[mesh.mNumVertices];
    for (unsigned i = 0; i < mesh.mNumVertices; ++i) {
        auto normal = sums[root(i)];
        if (normal.SquareLength() == 0) {
            // Isolated vertices and degenerate faces have no geometric normal.
            normal = mesh.mNormals[i];
            if (!finiteVector(normal) || normal.SquareLength() == 0) normal = aiVector3D(0, 0, 1);
        }
        normal.NormalizeSafe();
        if (mesh.HasTangentsAndBitangents()) {
            // Preserve the UV orientation when projecting the tangent onto the new surface.
            auto &t = mesh.mTangents[i];
            auto &b = mesh.mBitangents[i];
            const auto old = mesh.mNormals[i];
            const float sign = ((old ^ t) * b < 0) ? -1.f : 1.f;
            t -= normal * (normal * t);
            if (t.SquareLength() < 1e-12f) {
                const auto axis = std::abs(normal.x) < 0.9f ? aiVector3D(1, 0, 0) : aiVector3D(0, 1, 0);
                t = axis ^ normal;
            }
            t.NormalizeSafe();
            b = (normal ^ t) * sign;
        }
        mesh.mNormals[i] = normal;
    }
    return SmoothStatus::Applied;
}
}  // namespace eve::model3d::detail
