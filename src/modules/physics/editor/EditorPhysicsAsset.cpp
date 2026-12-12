#include "physics/editor/EditorPhysicsAsset.h"

#include "editing/EditingValueRead.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace eve::editor {
namespace {
const EditorValue* field(const EditorValue& value, const char* key) {
    const auto* object = value.getIf<EditorValue::Object>(); if (!object) return nullptr;
    const auto found = object->find(key); return found == object->end() ? nullptr : &found->second;
}
Result<PhysicsColliderAssetGeometry> error(EditorStatus status, const char* rule, std::string message) {
    return eve::editing::failed<PhysicsColliderAssetGeometry>(status, RuleId(rule), std::move(message));
}
constexpr double coordinateLimit = std::numeric_limits<float>::max();

bool readFloat(const EditorValue* value, float& output) {
    if (!value) return false;
    auto number = eve::editing::numericValue(*value);
    if (!number || !std::isfinite(number.value()) || std::abs(number.value()) > coordinateLimit) return false;
    output = static_cast<float>(number.value());
    return true;
}

bool floats(const EditorValue* value, std::vector<float>& output, std::size_t minimum, std::size_t maximum,
            std::size_t stride) {
    const auto* array = value ? value->getIf<EditorValue::Array>() : nullptr;
    if (!array || array->size() < minimum || array->size() > maximum || array->size() % stride != 0) return false;
    output.reserve(array->size());
    for (const auto& entry : *array) {
        float coordinate = 0.f;
        if (!readFloat(&entry, coordinate)) return false;
        output.push_back(coordinate);
    }
    return true;
}
bool indices(const EditorValue* value, std::vector<std::int32_t>& output) {
    const auto* array = value ? value->getIf<EditorValue::Array>() : nullptr;
    if (!array || array->empty() || array->size() > 6000000 || array->size() % 3 != 0) return false;
    output.reserve(array->size());
    for (const auto& entry : *array) {
        const auto* number = entry.getIf<int64_t>();
        if (!number || *number < 0 || *number > std::numeric_limits<std::int32_t>::max()) return false;
        output.push_back(static_cast<std::int32_t>(*number));
    }
    return true;
}
bool convexPolygon(const std::vector<float>& vertices) {
    const size_t count = vertices.size() / 2;
    double sign = 0.0;
    for (size_t index = 0; index < count; ++index) {
        const size_t next = (index + 1) % count;
        const double x     = vertices[index * 2];
        const double y     = vertices[index * 2 + 1];
        const double edgeX = vertices[next * 2] - x;
        const double edgeY = vertices[next * 2 + 1] - y;
        for (size_t test = 0; test < count; ++test) {
            if (test == index || test == next) continue;
            const double cross = edgeX * (vertices[test * 2 + 1] - y) - edgeY * (vertices[test * 2] - x);
            if (std::abs(cross) <= 1e-8) return false;
            if (sign == 0.0)
                sign = cross;
            else if ((cross > 0.0) != (sign > 0.0))
                return false;
        }
    }
    return true;
}
}

Result<PhysicsColliderAssetGeometry> AssetDatabasePhysicsColliderResolver::resolve(
    const std::string& reference, const std::string& expectedKind) const {
    if (!database_ || reference.empty()) return error(EditorStatus::Rejected,
        "editor.physics.invalid-asset-reference", "Collider resolver requires AssetDB and asset reference");
    auto found = database_->find(AssetGuid(reference));
    if (!found.ok()) found = database_->findByUri(reference);
    if (!found.ok()) return error(EditorStatus::NotFound, "editor.physics.collider-asset-not-found",
                                  "Collider asset was not found by GUID or logical URI");
    const AssetRecord& record = found.value();
    if (record.status != AssetStatus::Ready && record.status != AssetStatus::Warning)
        return error(EditorStatus::Conflict, "editor.physics.collider-asset-not-ready",
                     "Collider asset is not ready for runtime construction");
    const auto* kindEntry = field(record.metadata, "kind");
    const auto* kind = kindEntry ? kindEntry->getIf<std::string>() : nullptr;
    if (!kind || *kind != expectedKind) return error(EditorStatus::Conflict,
        "editor.physics.collider-kind-mismatch", "Collider asset kind does not match the authored shape");
    PhysicsColliderAssetGeometry result; result.kind = *kind;
    if (*kind == "polygon" || *kind == "chain") {
        const bool polygon = *kind == "polygon";
        if (!floats(field(record.metadata, "vertices"), result.vertices, polygon ? 6 : 4, polygon ? 16 : 200000, 2) ||
            (polygon && !convexPolygon(result.vertices)))
            return error(EditorStatus::Rejected, "editor.physics.invalid-collider-vertices-2d",
                         "2D collider requires bounded finite packed XY vertices");
        if (!polygon) {
            const auto* loopValue = field(record.metadata, "loop");
            const auto* loop = loopValue ? loopValue->getIf<bool>() : nullptr;
            if (loopValue && !loop)
                return error(EditorStatus::Rejected, "editor.physics.invalid-chain-loop",
                             "Chain loop flag must be a boolean");
            result.loop = loop ? *loop : false;
            if (result.loop && result.vertices.size() < 6)
                return error(EditorStatus::Rejected, "editor.physics.invalid-chain-loop",
                             "Closed chain collider requires at least three vertices");
            for (size_t index = 2; index < result.vertices.size(); index += 2)
                if (result.vertices[index] == result.vertices[index - 2] &&
                    result.vertices[index + 1] == result.vertices[index - 1])
                    return error(EditorStatus::Rejected, "editor.physics.duplicate-chain-vertex",
                                 "Chain collider contains consecutive duplicate vertices");
            const auto last = result.vertices.size() - 2;
            if (result.loop && result.vertices[0] == result.vertices[last] &&
                result.vertices[1] == result.vertices[last + 1])
                return error(EditorStatus::Rejected, "editor.physics.duplicate-chain-vertex",
                             "Closed chain collider repeats its first vertex at the end");
        }
    } else if (*kind == "convex-hull" || *kind == "triangle-mesh") {
        if (!floats(field(record.metadata, "vertices"), result.vertices, *kind == "convex-hull" ? 12 : 3, 3000000, 3))
            return error(EditorStatus::Rejected, "editor.physics.invalid-collider-vertices",
                         "Collider asset requires finite packed XYZ vertices");
        if (*kind == "triangle-mesh") {
            if (!indices(field(record.metadata, "indices"), result.indices))
                return error(EditorStatus::Rejected, "editor.physics.invalid-collider-indices",
                             "Triangle mesh requires bounded packed triangle indices");
            const std::size_t vertexCount = result.vertices.size() / 3;
            if (std::any_of(result.indices.begin(), result.indices.end(), [vertexCount](std::int32_t index) {
                    return static_cast<std::size_t>(index) >= vertexCount;
                })) return error(EditorStatus::Rejected, "editor.physics.collider-index-range",
                                 "Triangle mesh index exceeds its vertex count");
        }
    } else if (*kind == "height-field") {
        const auto integer = [&](const char* key) -> const int64_t* {
            const auto* value = field(record.metadata, key);
            return value ? value->getIf<int64_t>() : nullptr;
        };
        const auto* countX = integer("countX");
        const auto* countZ = integer("countZ");
        if (!countX || !countZ || *countX < 2 || *countZ < 2 || *countX > 100000 || *countZ > 100000 ||
            static_cast<std::uint64_t>(*countX) * static_cast<std::uint64_t>(*countZ) > 100000000ULL)
            return error(EditorStatus::Rejected, "editor.physics.invalid-height-field",
                         "Height field dimensions, spacing or samples are invalid");
        const auto sampleCount = static_cast<std::size_t>(*countX) * static_cast<std::size_t>(*countZ);
        if (!readFloat(field(record.metadata, "cellSizeX"), result.cellSizeX) ||
            !readFloat(field(record.metadata, "cellSizeZ"), result.cellSizeZ) || result.cellSizeX <= 0.f ||
            result.cellSizeZ <= 0.f ||
            static_cast<double>(result.cellSizeX) * static_cast<double>(*countX - 1) > coordinateLimit ||
            static_cast<double>(result.cellSizeZ) * static_cast<double>(*countZ - 1) > coordinateLimit ||
            !floats(field(record.metadata, "heights"), result.heights, sampleCount, sampleCount, 1))
            return error(EditorStatus::Rejected, "editor.physics.invalid-height-field",
                         "Height field dimensions, spacing or samples are invalid");
        result.countX        = static_cast<int>(*countX);
        result.countZ        = static_cast<int>(*countZ);
        const auto range = std::minmax_element(result.heights.begin(), result.heights.end());
        result.minimumHeight = *range.first; result.maximumHeight = *range.second;
        if (result.minimumHeight == result.maximumHeight) {
            result.maximumHeight = result.minimumHeight + 0.001F;
            if (result.maximumHeight == result.minimumHeight) {
                constexpr float limit = std::numeric_limits<float>::max();
                if (result.maximumHeight == limit)
                    result.minimumHeight = std::nextafter(limit, -limit);
                else
                    result.maximumHeight = std::nextafter(result.minimumHeight, limit);
            }
        }
    } else {
        return error(EditorStatus::Unsupported, "editor.physics.unsupported-collider-asset",
                     "Collider asset kind is unsupported");
    }
    return eve::editing::applied<PhysicsColliderAssetGeometry>(std::move(result));
}

}  // namespace eve::editor
