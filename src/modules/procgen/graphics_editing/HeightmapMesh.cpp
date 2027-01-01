#include "procgen/graphics_editing/HeightmapMesh.h"

#include "common/Module.h"
#include "graphics/Graphics.h"
#include "procgen/heightmap/Heightmap.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

namespace eve::procgen_graphics_editing {
namespace {

struct HeightmapArrays {
    std::vector<float> positions;
    std::vector<float> normals;
    std::vector<float> texcoords;
    std::vector<std::uint32_t> indices;
};

bool canBuild(const procgen::Heightmap& heightmap, float cellSize, float heightScale) {
    const int width  = heightmap.getWidth();
    const int height = heightmap.getHeight();
    if (width < 2 || height < 2 || !std::isfinite(cellSize) || cellSize == 0.f || !std::isfinite(heightScale))
        return false;
    // Graphics takes a signed int index count. The same bound covers vertex
    // counts in both the shared-vertex and per-triangle mesh layouts.
    const auto cells = static_cast<std::uint64_t>(width - 1) * static_cast<std::uint64_t>(height - 1);
    if (cells > static_cast<std::uint64_t>(std::numeric_limits<int>::max()) / 6U) return false;
    const double maxCoordinate = std::numeric_limits<float>::max();
    if (static_cast<double>(std::max(width, height) - 1) * std::abs(static_cast<double>(cellSize)) > maxCoordinate)
        return false;
    const auto& samples = heightmap.data();
    return samples.size() == static_cast<std::size_t>(width) * static_cast<std::size_t>(height) &&
           std::ranges::all_of(samples, [&](float value) {
               return std::abs(static_cast<double>(value) * heightScale) <= maxCoordinate;
           });
}

std::array<float, 3> normalized(double x, double y, double z) {
    const double length = std::sqrt(x * x + y * y + z * z);
    return {static_cast<float>(x / length), static_cast<float>(y / length), static_cast<float>(z / length)};
}

void buildSmooth(const procgen::Heightmap& heightmap, float cellSize, float heightScale,
                 HeightmapArrays& output) {
    const int width  = heightmap.getWidth();
    const int height = heightmap.getHeight();
    const auto vertexCount = static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
    output.positions.reserve(vertexCount * 3U);
    output.normals.reserve(vertexCount * 3U);
    output.texcoords.reserve(vertexCount * 2U);
    output.indices.reserve(static_cast<std::size_t>((width - 1) * (height - 1) * 6));
    auto sample = [&](int x, int y) {
        return static_cast<double>(heightmap.height(std::clamp(x, 0, width - 1), std::clamp(y, 0, height - 1)));
    };
    const double slopeScale = 0.5 * heightScale / cellSize;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            output.positions.insert(output.positions.end(), {static_cast<float>(static_cast<double>(x) * cellSize),
                                                             heightmap.height(x, y) * heightScale,
                                                             static_cast<float>(static_cast<double>(y) * cellSize)});
            const auto normal = normalized(-(sample(x + 1, y) - sample(x - 1, y)) * slopeScale, 1.0,
                                           -(sample(x, y + 1) - sample(x, y - 1)) * slopeScale);
            output.normals.insert(output.normals.end(), normal.begin(), normal.end());
            output.texcoords.insert(output.texcoords.end(),
                                    {static_cast<float>(x) / static_cast<float>(width - 1),
                                     static_cast<float>(y) / static_cast<float>(height - 1)});
        }
    }
    for (int y = 0; y < height - 1; ++y) {
        for (int x = 0; x < width - 1; ++x) {
            const std::uint32_t i00 = static_cast<std::uint32_t>(y * width + x);
            const std::uint32_t i10 = i00 + 1U;
            const std::uint32_t i01 = i00 + static_cast<std::uint32_t>(width);
            const std::uint32_t i11 = i01 + 1U;
            output.indices.insert(output.indices.end(), {i00, i01, i10, i10, i01, i11});
        }
    }
}

void addFlatTriangle(HeightmapArrays& output, float cellSize, float heightScale, float textureWidth,
                     float textureHeight, int ax, int ay, float ah, int bx, int by, float bh, int cx, int cy,
                     float ch) {
    const double        abX      = static_cast<double>(bx - ax) * cellSize;
    const double        abY      = (static_cast<double>(bh) - ah) * heightScale;
    const double        abZ      = static_cast<double>(by - ay) * cellSize;
    const double        acX      = static_cast<double>(cx - ax) * cellSize;
    const double        acY      = (static_cast<double>(ch) - ah) * heightScale;
    const double        acZ      = static_cast<double>(cy - ay) * cellSize;
    const double        nx       = abY * acZ - abZ * acY;
    const double        ny       = abZ * acX - abX * acZ;
    const double        nz       = abX * acY - abY * acX;
    const std::uint32_t base = static_cast<std::uint32_t>(output.positions.size() / 3U);
    const auto          position = [cellSize](int coordinate) {
        return static_cast<float>(static_cast<double>(coordinate) * cellSize);
    };
    output.positions.insert(output.positions.end(),
                            {position(ax), ah * heightScale, position(ay), position(bx), bh * heightScale, position(by),
                             position(cx), ch * heightScale, position(cy)});
    const auto normal = normalized(nx, ny, nz);
    for (int vertex = 0; vertex < 3; ++vertex)
        output.normals.insert(output.normals.end(), normal.begin(), normal.end());
    output.texcoords.insert(output.texcoords.end(),
                            {static_cast<float>(ax) / textureWidth, static_cast<float>(ay) / textureHeight,
                             static_cast<float>(bx) / textureWidth, static_cast<float>(by) / textureHeight,
                             static_cast<float>(cx) / textureWidth, static_cast<float>(cy) / textureHeight});
    output.indices.insert(output.indices.end(), {base, base + 1U, base + 2U});
}

void buildFlat(const procgen::Heightmap& heightmap, float cellSize, float heightScale,
               HeightmapArrays& output) {
    const int width  = heightmap.getWidth();
    const int  height      = heightmap.getHeight();
    const auto vertexCount = static_cast<std::size_t>((width - 1) * (height - 1) * 6);
    output.positions.reserve(vertexCount * 3U);
    output.normals.reserve(vertexCount * 3U);
    output.texcoords.reserve(vertexCount * 2U);
    output.indices.reserve(vertexCount);
    const float textureWidth  = static_cast<float>(width - 1);
    const float textureHeight = static_cast<float>(height - 1);
    for (int y = 0; y < height - 1; ++y) {
        for (int x = 0; x < width - 1; ++x) {
            const float h00 = heightmap.height(x, y);
            const float h10 = heightmap.height(x + 1, y);
            const float h01 = heightmap.height(x, y + 1);
            const float h11 = heightmap.height(x + 1, y + 1);
            addFlatTriangle(output, cellSize, heightScale, textureWidth, textureHeight, x, y, h00, x, y + 1, h01, x + 1,
                            y, h10);
            addFlatTriangle(output, cellSize, heightScale, textureWidth, textureHeight, x + 1, y, h10, x, y + 1, h01,
                            x + 1, y + 1, h11);
        }
    }
}

HeightmapArrays build(const procgen::Heightmap& heightmap, float cellSize, float heightScale,
                      bool smoothNormals) {
    HeightmapArrays result;
    if (!canBuild(heightmap, cellSize, heightScale)) return result;
    if (smoothNormals)
        buildSmooth(heightmap, cellSize, heightScale, result);
    else
        buildFlat(heightmap, cellSize, heightScale, result);
    return result;
}

}  // namespace

editing::Result<graphics::Mesh*> createHeightmapMesh(procgen::Heightmap* heightmap, float cellSize,
                                                     float heightScale, bool smoothNormals) {
    auto* graphics = ModuleManager::getInstance<eve::graphics::Graphics>("Graphics");
    if (!graphics || !heightmap)
        return eve::editing::failed<graphics::Mesh*>(
            editing::Status::Unsupported, editing::RuleId("procgen.preview.provider-absent"),
            "Heightmap preview requires Graphics and a source heightmap");
    HeightmapArrays arrays = build(*heightmap, cellSize, heightScale, smoothNormals);
    if (arrays.indices.empty())
        return eve::editing::failed<graphics::Mesh*>(
            editing::Status::Rejected, editing::RuleId("procgen.preview.empty-heightmap"),
            "Heightmap preview requires a representable grid with finite coordinates and normals");
    auto* mesh = graphics->newMeshFromArrays(
        arrays.positions.data(), arrays.normals.data(), arrays.texcoords.data(),
        static_cast<int>(arrays.positions.size() / 3U), arrays.indices.data(),
        static_cast<int>(arrays.indices.size()));
    if (!mesh)
        return eve::editing::failed<graphics::Mesh*>(
            editing::Status::Failed, editing::RuleId("procgen.preview.mesh-create-failed"),
            "Graphics rejected the heightmap preview mesh");
    return eve::editing::applied<graphics::Mesh*>(mesh);
}

editing::Result<void> updateHeightmapMesh(graphics::Mesh* mesh, graphics::Graphics* graphics,
                                          procgen::Heightmap* heightmap, float cellSize,
                                          float heightScale, bool smoothNormals) {
    if (!mesh || !graphics || !heightmap)
        return eve::editing::failed<void>(
            editing::Status::Rejected, editing::RuleId("procgen.preview.invalid-update"),
            "Heightmap preview update requires mesh, Graphics and heightmap");
    HeightmapArrays arrays = build(*heightmap, cellSize, heightScale, smoothNormals);
    if (arrays.indices.empty())
        return eve::editing::failed<void>(
            editing::Status::Rejected, editing::RuleId("procgen.preview.empty-heightmap"),
            "Heightmap preview requires a representable grid with finite coordinates and normals");
    if (!graphics->updateMeshVertices(mesh, arrays.positions.data(), arrays.normals.data(), arrays.texcoords.data(),
                                      static_cast<int>(arrays.positions.size() / 3U), arrays.indices.data(),
                                      static_cast<int>(arrays.indices.size())))
        return eve::editing::failed<void>(
            editing::Status::Failed, editing::RuleId("procgen.preview.mesh-update-failed"),
            "Graphics rejected the heightmap preview update");
    return eve::editing::applied<void>();
}

}  // namespace eve::procgen_graphics_editing
