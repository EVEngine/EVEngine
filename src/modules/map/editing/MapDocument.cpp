#include "map/editing/MapDocument.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <set>
#include <utility>

namespace eve::map_editing {
namespace {

const EditorValue* field(const EditorValue& value, const char* key) {
    const auto* object = value.getIf<EditorValue::Object>();
    if (!object) return nullptr;
    const auto found = object->find(key);
    return found == object->end() ? nullptr : &found->second;
}

std::optional<double> numberField(const EditorValue& value, const char* key) {
    const auto* entry = field(value, key);
    if (!entry) return std::nullopt;
    if (const auto* real = entry->getIf<double>()) return *real;
    if (const auto* integer = entry->getIf<int64_t>()) return static_cast<double>(*integer);
    return std::nullopt;
}

Result<void> validateLayer(const MapLayerRecord& layer) {
    const auto& kind = layer.kind;
    if (layer.id.empty() || layer.name.empty() ||
        (kind != "tile" && kind != "object" && kind != "road" && kind != "group") || !std::isfinite(layer.opacity) ||
        layer.opacity < 0.0 || layer.opacity > 1.0)
        return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.map.invalid-layer"),
                                          "Map layer has invalid identity, kind or opacity");
    return eve::editing::applied<void>();
}

EditorValue layerValue(const MapLayerRecord& layer) {
    return EditorValue::Object{{"id", layer.id.value()},       {"name", layer.name},     {"kind", layer.kind},
                               {"visible", layer.visible},     {"locked", layer.locked}, {"opacity", layer.opacity},
                               {"order", int64_t{layer.order}}};
}

Result<MapLayerRecord> parseLayer(const EditorValue& value) {
    const auto* idValue      = field(value, "id");
    const auto* nameValue    = field(value, "name");
    const auto* kindValue    = field(value, "kind");
    const auto* visibleValue = field(value, "visible");
    const auto* lockedValue  = field(value, "locked");
    const auto* orderValue   = field(value, "order");

    const auto* id   = idValue ? idValue->getIf<std::string>() : nullptr;
    const auto* name = nameValue ? nameValue->getIf<std::string>() : nullptr;
    const auto* kind = kindValue ? kindValue->getIf<std::string>() : nullptr;

    const auto* visible = visibleValue ? visibleValue->getIf<bool>() : nullptr;
    const auto* locked  = lockedValue ? lockedValue->getIf<bool>() : nullptr;
    const auto  opacity = numberField(value, "opacity");
    const auto* order   = orderValue ? orderValue->getIf<int64_t>() : nullptr;

    if (!id || !name || !kind || !visible || !locked || !opacity || !order ||
        *order < (std::numeric_limits<int>::min)() || *order > (std::numeric_limits<int>::max)())
        return eve::editing::failed<MapLayerRecord>(EditorStatus::Rejected, RuleId("editor.map.invalid-layer"),
                                                    "Map layer has invalid identity, kind, opacity or order");
    MapLayerRecord layer{StableId(*id), *name, *kind, *visible, *locked, *opacity, static_cast<int>(*order)};
    auto           valid = validateLayer(layer);
    if (!valid.ok()) return Result<MapLayerRecord>::failure(valid.status());
    return eve::editing::applied<MapLayerRecord>(std::move(layer));
}

EditorValue pointValue(const MapSplinePointRecord& point) {
    return EditorValue::Object{
        {"id", point.id.value()}, {"x", point.x}, {"y", point.y}, {"z", point.z}, {"width", point.width}};
}

Result<MapSplinePointRecord> parsePoint(const EditorValue& value) {
    const auto* idValue    = field(value, "id");
    const auto* id         = idValue ? idValue->getIf<std::string>() : nullptr;
    const auto  x          = numberField(value, "x");
    const auto  y          = numberField(value, "y");
    const auto  z          = numberField(value, "z");
    const auto  width      = numberField(value, "width");
    if (!id || !x || !y || !z || !width)
        return eve::editing::failed<MapSplinePointRecord>(EditorStatus::Rejected,
                                                          RuleId("editor.map.invalid-spline-point"),
                                                          "Spline point requires an id, coordinates and width");
    return eve::editing::applied<MapSplinePointRecord>({StableId(*id), *x, *y, *z, *width});
}

EditorValue roadValue(const MapRoadRecord& road) {
    EditorValue::Array points;
    for (const MapSplinePointRecord& point : road.points) points.push_back(pointValue(point));
    return EditorValue::Object{{"id", road.id.value()}, {"layer", road.layer.value()},
                               {"name", road.name},     {"materialAsset", road.materialAsset},
                               {"closed", road.closed}, {"points", std::move(points)}};
}

Result<void> validateRoad(const MapRoadRecord& road) {
    if (road.id.empty() || road.layer.empty() || road.name.empty() || road.points.size() < 2)
        return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.map.invalid-road"),
                                          "Road requires identity, layer, name and at least two points");
    if (road.closed && road.points.size() < 3)
        return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.map.closed-road-point-count"),
                                          "Closed road requires at least three points");
    std::set<StableId> pointIds;
    for (const auto& point : road.points) {
        if (point.id.empty() || !std::isfinite(point.x) || !std::isfinite(point.y) || !std::isfinite(point.z) ||
            !std::isfinite(point.width) || point.width <= 0.0)
            return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.map.invalid-spline-point"),
                                              "Spline point requires an id, finite coordinates and positive width");
        if (!pointIds.insert(point.id).second)
            return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.map.duplicate-spline-point"),
                                              "Road spline point ids must be unique");
    }
    return eve::editing::applied<void>();
}

Result<MapRoadRecord> parseRoad(const EditorValue& value) {
    const auto* idValue         = field(value, "id");
    const auto* layerValueEntry = field(value, "layer");
    const auto* nameValue       = field(value, "name");
    const auto* materialValue   = field(value, "materialAsset");
    const auto* closedValue     = field(value, "closed");
    const auto* pointsValue     = field(value, "points");

    const auto* id       = idValue ? idValue->getIf<std::string>() : nullptr;
    const auto* layer    = layerValueEntry ? layerValueEntry->getIf<std::string>() : nullptr;
    const auto* name     = nameValue ? nameValue->getIf<std::string>() : nullptr;
    const auto* material = materialValue ? materialValue->getIf<std::string>() : nullptr;
    const auto* closed   = closedValue ? closedValue->getIf<bool>() : nullptr;
    const auto* points   = pointsValue ? pointsValue->getIf<EditorValue::Array>() : nullptr;

    if (!id || !layer || !name || !material || !closed || !points)
        return eve::editing::failed<MapRoadRecord>(EditorStatus::Rejected, RuleId("editor.map.invalid-road"),
                                                   "Road requires identity, layer, name and at least two points");
    MapRoadRecord      result{StableId(*id), StableId(*layer), *name, *material, *closed, {}};
    result.points.reserve(points->size());
    for (const EditorValue& pointValueEntry : *points) {
        auto point = parsePoint(pointValueEntry);
        if (!point.ok()) return Result<MapRoadRecord>::failure(point.status());
        result.points.push_back(std::move(point).value());
    }
    auto valid = validateRoad(result);
    if (!valid.ok()) return Result<MapRoadRecord>::failure(valid.status());
    return eve::editing::applied<MapRoadRecord>(std::move(result));
}

EditorValue placementValue(const MapPlacementRecord& placement) {
    return EditorValue::Object{{"id", placement.id.value()},
                               {"layer", placement.layer.value()},
                               {"asset", placement.asset},
                               {"x", placement.x},
                               {"y", placement.y},
                               {"z", placement.z},
                               {"rotationX", placement.rotationX},
                               {"rotationY", placement.rotationY},
                               {"rotationZ", placement.rotationZ},
                               {"scaleX", placement.scaleX},
                               {"scaleY", placement.scaleY},
                               {"scaleZ", placement.scaleZ}};
}

Result<void> validatePlacement(const MapPlacementRecord& placement) {
    if (placement.id.empty() || placement.layer.empty() || placement.asset.empty() || placement.scaleX <= 0.0 ||
        placement.scaleY <= 0.0 || placement.scaleZ <= 0.0)
        return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.map.invalid-placement"),
                                          "Placement requires ids, asset and positive scale");
    for (const double value : {placement.x, placement.y, placement.z, placement.rotationX, placement.rotationY,
                               placement.rotationZ, placement.scaleX, placement.scaleY, placement.scaleZ}) {
        if (!std::isfinite(value))
            return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.map.nonfinite-placement"),
                                              "Placement transform must be finite");
    }
    return eve::editing::applied<void>();
}

Result<MapPlacementRecord> parsePlacement(const EditorValue& value) {
    const auto string = [&](const char* key) -> const std::string* {
        const EditorValue* entry = field(value, key);
        return entry ? entry->getIf<std::string>() : nullptr;
    };
    const auto  number = [&](const char* key) { return numberField(value, key); };
    const auto* id    = string("id");
    const auto* layer = string("layer");
    const auto* asset = string("asset");
    const auto  x      = number("x");
    const auto  y      = number("y");
    const auto  z      = number("z");
    const auto  rx     = number("rotationX");
    const auto  ry     = number("rotationY");
    const auto  rz     = number("rotationZ");
    const auto  sx     = number("scaleX");
    const auto  sy     = number("scaleY");
    const auto  sz     = number("scaleZ");
    if (!id || !layer || !asset || !x || !y || !z || !rx || !ry || !rz || !sx || !sy || !sz)
        return eve::editing::failed<MapPlacementRecord>(
            EditorStatus::Rejected, RuleId("editor.map.invalid-placement"),
            "Placement requires ids, asset, complete TRS and positive scale");
    MapPlacementRecord placement{StableId(*id), StableId(*layer), *asset, *x, *y, *z, *rx, *ry, *rz, *sx, *sy, *sz};
    auto               valid = validatePlacement(placement);
    if (!valid.ok()) return Result<MapPlacementRecord>::failure(valid.status());
    return eve::editing::applied<MapPlacementRecord>(std::move(placement));
}

DomainOperation operation(std::string type, std::string inverseType, const std::string& target, EditorValue payload,
                          EditorValue inverse, const StableId& affected) {
    DomainOperation result;
    result.type        = std::move(type);
    result.inverseType = std::move(inverseType);
    result.target      = TargetId(target);
    result.payload     = std::move(payload);
    result.inverse     = std::move(inverse);
    result.hasInverse  = true;
    result.affectedObjects.push_back({TargetId(target), affected.value(), 0});
    return result;
}

}  // namespace

MapDocumentTarget::MapDocumentTarget(std::string id) : id_(std::move(id)) {}

TargetDescriptor MapDocumentTarget::describe() const {
    TargetDescriptor result;
    result.id           = TargetId(id_);
    result.type         = "map-document";
    result.revision     = revisionValue();
    result.capabilities = {IMapStructureEditTarget::editorCapabilityId()};
    return result;
}

void* MapDocumentTarget::queryCapability(const CapabilityId& capability) {
    return capability == IMapStructureEditTarget::editorCapabilityId() ? static_cast<IMapStructureEditTarget*>(this)
                                                                       : nullptr;
}

Result<void> MapDocumentTarget::applyDomainOperation(const DomainOperation& domainOperation) {
    if (domainOperation.target != TargetId(id_))
        return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.map.target-mismatch"),
                                          "Map operation targets another document");
    if (domainOperation.type == "map.layer.create.v1") {
        auto layer = parseLayer(domainOperation.payload);
        if (!layer.ok()) return Result<void>::failure(layer.status());
        if (layers_.contains(layer.value().id))
            return eve::editing::failed<void>(EditorStatus::Conflict, RuleId("editor.map.layer-exists"),
                                              "Map layer already exists");
        for (const auto& [id, current] : layers_) {
            static_cast<void>(id);
            if (current.order == layer.value().order)
                return eve::editing::failed<void>(EditorStatus::Conflict, RuleId("editor.map.layer-order-conflict"),
                                                  "Map layer visual order is already occupied");
        }
        auto layerValue = std::move(layer).value();
        layers_.emplace(layerValue.id, std::move(layerValue));
    } else if (domainOperation.type == "map.layer.delete.v1") {
        auto layer = parseLayer(domainOperation.payload);
        if (!layer.ok()) return Result<void>::failure(layer.status());
        if (!layers_.contains(layer.value().id))
            return eve::editing::failed<void>(EditorStatus::NotFound, RuleId("editor.map.layer-not-found"),
                                              "Map layer was not found");
        if (layers_.at(layer.value().id).locked)
            return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.map.layer-locked"),
                                              "Map layer is locked");
        for (const auto& [id, road] : roads_) {
            static_cast<void>(id);
            if (road.layer == layer.value().id)
                return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.map.layer-not-empty"),
                                                  "Map layer still contains roads");
        }
        for (const auto& [id, placement] : placements_) {
            static_cast<void>(id);
            if (placement.layer == layer.value().id)
                return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.map.layer-not-empty"),
                                                  "Map layer still contains placements");
        }
        layers_.erase(layer.value().id);
    } else if (domainOperation.type == "map.layer.set.v1") {
        auto layer = parseLayer(domainOperation.payload);
        if (!layer.ok()) return Result<void>::failure(layer.status());
        if (!layers_.contains(layer.value().id))
            return eve::editing::failed<void>(EditorStatus::NotFound, RuleId("editor.map.layer-not-found"),
                                              "Map layer was not found");
        for (const auto& [id, current] : layers_)
            if (id != layer.value().id && current.order == layer.value().order)
                return eve::editing::failed<void>(EditorStatus::Conflict, RuleId("editor.map.layer-order-conflict"),
                                                  "Map layer visual order is already occupied");
        if (layers_.at(layer.value().id).kind != layer.value().kind) {
            for (const auto& [id, road] : roads_) {
                static_cast<void>(id);
                if (road.layer == layer.value().id)
                    return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.map.layer-kind-in-use"),
                                                      "Cannot change kind of a layer containing roads");
            }
            for (const auto& [id, placement] : placements_) {
                static_cast<void>(id);
                if (placement.layer == layer.value().id)
                    return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.map.layer-kind-in-use"),
                                                      "Cannot change kind of a layer containing placements");
            }
        }
        auto layerValue = std::move(layer).value();
        layers_[layerValue.id] = std::move(layerValue);
    } else if (domainOperation.type == "map.road.set.v1") {
        auto road = parseRoad(domainOperation.payload);
        if (!road.ok()) return Result<void>::failure(road.status());
        const auto layer = layers_.find(road.value().layer);
        if (layer == layers_.end() || layer->second.kind != "road")
            return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.map.road-layer-required"),
                                              "Road must reference a road layer");
        if (layer->second.locked)
            return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.map.layer-locked"),
                                              "Road layer is locked");
        const auto existing = roads_.find(road.value().id);
        if (existing != roads_.end() && layers_.at(existing->second.layer).locked)
            return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.map.layer-locked"),
                                              "Road cannot be moved out of a locked layer");
        auto roadValue = std::move(road).value();
        roads_[roadValue.id] = std::move(roadValue);
    } else if (domainOperation.type == "map.road.delete.v1") {
        auto road = parseRoad(domainOperation.payload);
        if (!road.ok()) return Result<void>::failure(road.status());
        if (!roads_.contains(road.value().id))
            return eve::editing::failed<void>(EditorStatus::NotFound, RuleId("editor.map.road-not-found"),
                                              "Road was not found");
        if (layers_.at(roads_.at(road.value().id).layer).locked)
            return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.map.layer-locked"),
                                              "Road layer is locked");
        roads_.erase(road.value().id);
    } else if (domainOperation.type == "map.placement.set.v1") {
        auto placement = parsePlacement(domainOperation.payload);
        if (!placement.ok()) return Result<void>::failure(placement.status());
        const auto layer = layers_.find(placement.value().layer);
        if (layer == layers_.end() || layer->second.kind != "object")
            return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.map.object-layer-required"),
                                              "Placement must reference an object layer");
        if (layer->second.locked)
            return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.map.layer-locked"),
                                              "Object layer is locked");
        const auto existing = placements_.find(placement.value().id);
        if (existing != placements_.end() && layers_.at(existing->second.layer).locked)
            return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.map.layer-locked"),
                                              "Placement cannot be moved out of a locked layer");
        auto placementValue = std::move(placement).value();
        placements_[placementValue.id] = std::move(placementValue);
    } else if (domainOperation.type == "map.placement.delete.v1") {
        auto placement = parsePlacement(domainOperation.payload);
        if (!placement.ok()) return Result<void>::failure(placement.status());
        if (!placements_.contains(placement.value().id))
            return eve::editing::failed<void>(EditorStatus::NotFound, RuleId("editor.map.placement-not-found"),
                                              "Placement was not found");
        if (layers_.at(placements_.at(placement.value().id).layer).locked)
            return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.map.layer-locked"),
                                              "Object layer is locked");
        placements_.erase(placement.value().id);
    } else {
        return eve::editing::failed<void>(EditorStatus::Unsupported, RuleId("editor.map.operation-unsupported"),
                                          "Map operation is unsupported: " + domainOperation.type);
    }
    bumpRevision();
    widenDirty(0, 0);
    return eve::editing::applied<void>();
}

std::unique_ptr<IDomainOperationTarget> MapDocumentTarget::cloneDomainState() const {
    return std::make_unique<MapDocumentTarget>(*this);
}

Result<void> MapDocumentTarget::commitDomainState(std::unique_ptr<IDomainOperationTarget> candidate) {
    auto* staged = dynamic_cast<MapDocumentTarget*>(candidate.get());
    if (!staged || staged->id_ != id_)
        return eve::editing::failed<void>(EditorStatus::Conflict, RuleId("editor.map.candidate-mismatch"),
                                          "Map candidate belongs to another target");
    layers_.swap(staged->layers_);
    roads_.swap(staged->roads_);
    placements_.swap(staged->placements_);
    setRevision(staged->revisionValue());
    setDirtyRegion(staged->dirtyRegion());
    return eve::editing::applied<void>();
}

std::vector<MapLayerRecord> MapDocumentTarget::mapLayers() const {
    std::vector<MapLayerRecord> result;
    for (const auto& [id, layer] : layers_) {
        static_cast<void>(id);
        result.push_back(layer);
    }
    std::sort(result.begin(), result.end(), [](const MapLayerRecord& left, const MapLayerRecord& right) {
        return left.order != right.order ? left.order < right.order : left.id < right.id;
    });
    return result;
}

std::vector<MapRoadRecord> MapDocumentTarget::mapRoads() const {
    std::vector<MapRoadRecord> result;
    for (const auto& [id, road] : roads_) {
        static_cast<void>(id);
        result.push_back(road);
    }
    return result;
}

std::vector<MapPlacementRecord> MapDocumentTarget::mapPlacements() const {
    std::vector<MapPlacementRecord> result;
    for (const auto& [id, placement] : placements_) {
        static_cast<void>(id);
        result.push_back(placement);
    }
    return result;
}

Result<DomainOperation> MapDocumentTarget::makeCreateLayer(const MapLayerRecord& layer) const {
    auto valid = validateLayer(layer);
    if (!valid.ok()) return Result<DomainOperation>::failure(valid.status());
    if (layers_.contains(layer.id))
        return eve::editing::failed<DomainOperation>(EditorStatus::Conflict, RuleId("editor.map.layer-exists"),
                                                     "Map layer already exists");
    for (const auto& [id, current] : layers_) {
        static_cast<void>(id);
        if (current.order == layer.order)
            return eve::editing::failed<DomainOperation>(EditorStatus::Conflict,
                                                         RuleId("editor.map.layer-order-conflict"),
                                                         "Map layer visual order is already occupied");
    }
    return eve::editing::applied<DomainOperation>(
        operation("map.layer.create.v1", "map.layer.delete.v1", id_, layerValue(layer), layerValue(layer), layer.id));
}

Result<DomainOperation> MapDocumentTarget::makeDeleteLayer(const StableId& layer) const {
    const auto found = layers_.find(layer);
    if (found == layers_.end())
        return eve::editing::failed<DomainOperation>(EditorStatus::NotFound, RuleId("editor.map.layer-not-found"),
                                                     "Map layer was not found");
    if (found->second.locked)
        return eve::editing::failed<DomainOperation>(EditorStatus::Rejected, RuleId("editor.map.layer-locked"),
                                                     "Map layer is locked");
    for (const auto& [id, road] : roads_) {
        static_cast<void>(id);
        if (road.layer == layer)
            return eve::editing::failed<DomainOperation>(EditorStatus::Rejected, RuleId("editor.map.layer-not-empty"),
                                                         "Delete roads before deleting their layer");
    }
    for (const auto& [id, placement] : placements_) {
        static_cast<void>(id);
        if (placement.layer == layer)
            return eve::editing::failed<DomainOperation>(EditorStatus::Rejected, RuleId("editor.map.layer-not-empty"),
                                                         "Delete placements before deleting their layer");
    }
    return eve::editing::applied<DomainOperation>(operation("map.layer.delete.v1", "map.layer.create.v1", id_,
                                                            layerValue(found->second), layerValue(found->second),
                                                            layer));
}

Result<DomainOperation> MapDocumentTarget::makeSetLayer(const MapLayerRecord& layer) const {
    const auto found = layers_.find(layer.id);
    if (found == layers_.end())
        return eve::editing::failed<DomainOperation>(EditorStatus::NotFound, RuleId("editor.map.layer-not-found"),
                                                     "Map layer was not found");
    auto valid = validateLayer(layer);
    if (!valid.ok()) return Result<DomainOperation>::failure(valid.status());
    for (const auto& [id, current] : layers_)
        if (id != layer.id && current.order == layer.order)
            return eve::editing::failed<DomainOperation>(EditorStatus::Conflict,
                                                         RuleId("editor.map.layer-order-conflict"),
                                                         "Map layer visual order is already occupied");
    if (found->second.kind != layer.kind) {
        for (const auto& [id, road] : roads_) {
            static_cast<void>(id);
            if (road.layer == layer.id)
                return eve::editing::failed<DomainOperation>(EditorStatus::Rejected,
                                                             RuleId("editor.map.layer-kind-in-use"),
                                                             "Cannot change kind of a layer containing roads");
        }
        for (const auto& [id, placement] : placements_) {
            static_cast<void>(id);
            if (placement.layer == layer.id)
                return eve::editing::failed<DomainOperation>(EditorStatus::Rejected,
                                                             RuleId("editor.map.layer-kind-in-use"),
                                                             "Cannot change kind of a layer containing placements");
        }
    }
    return eve::editing::applied<DomainOperation>(
        operation("map.layer.set.v1", "map.layer.set.v1", id_, layerValue(layer), layerValue(found->second), layer.id));
}

Result<DomainOperation> MapDocumentTarget::makeSetRoad(const MapRoadRecord& road) const {
    auto valid = validateRoad(road);
    if (!valid.ok()) return Result<DomainOperation>::failure(valid.status());
    const auto layer = layers_.find(road.layer);
    if (layer == layers_.end() || layer->second.kind != "road")
        return eve::editing::failed<DomainOperation>(EditorStatus::Rejected, RuleId("editor.map.road-layer-required"),
                                                     "Road must reference a road layer");
    if (layer->second.locked)
        return eve::editing::failed<DomainOperation>(EditorStatus::Rejected, RuleId("editor.map.layer-locked"),
                                                     "Road layer is locked");
    const auto found = roads_.find(road.id);
    if (found != roads_.end() && layers_.at(found->second.layer).locked)
        return eve::editing::failed<DomainOperation>(EditorStatus::Rejected, RuleId("editor.map.layer-locked"),
                                                     "Road cannot be moved out of a locked layer");
    const EditorValue inverse     = found == roads_.end() ? roadValue(road) : roadValue(found->second);
    const std::string inverseType = found == roads_.end() ? "map.road.delete.v1" : "map.road.set.v1";
    return eve::editing::applied<DomainOperation>(
        operation("map.road.set.v1", inverseType, id_, roadValue(road), inverse, road.id));
}

Result<DomainOperation> MapDocumentTarget::makeDeleteRoad(const StableId& road) const {
    const auto found = roads_.find(road);
    if (found == roads_.end())
        return eve::editing::failed<DomainOperation>(EditorStatus::NotFound, RuleId("editor.map.road-not-found"),
                                                     "Road was not found");
    if (layers_.at(found->second.layer).locked)
        return eve::editing::failed<DomainOperation>(EditorStatus::Rejected, RuleId("editor.map.layer-locked"),
                                                     "Road layer is locked");
    return eve::editing::applied<DomainOperation>(operation("map.road.delete.v1", "map.road.set.v1", id_,
                                                            roadValue(found->second), roadValue(found->second), road));
}

Result<DomainOperation> MapDocumentTarget::makeSetPlacement(const MapPlacementRecord& placement) const {
    auto valid = validatePlacement(placement);
    if (!valid.ok()) return Result<DomainOperation>::failure(valid.status());
    const auto layer = layers_.find(placement.layer);
    if (layer == layers_.end() || layer->second.kind != "object")
        return eve::editing::failed<DomainOperation>(EditorStatus::Rejected, RuleId("editor.map.object-layer-required"),
                                                     "Placement must reference an object layer");
    if (layer->second.locked)
        return eve::editing::failed<DomainOperation>(EditorStatus::Rejected, RuleId("editor.map.layer-locked"),
                                                     "Object layer is locked");
    const auto found = placements_.find(placement.id);
    if (found != placements_.end() && layers_.at(found->second.layer).locked)
        return eve::editing::failed<DomainOperation>(EditorStatus::Rejected, RuleId("editor.map.layer-locked"),
                                                     "Placement cannot be moved out of a locked layer");
    const EditorValue inverse = found == placements_.end() ? placementValue(placement) : placementValue(found->second);
    const std::string inverseType = found == placements_.end() ? "map.placement.delete.v1" : "map.placement.set.v1";
    return eve::editing::applied<DomainOperation>(
        operation("map.placement.set.v1", inverseType, id_, placementValue(placement), inverse, placement.id));
}

Result<DomainOperation> MapDocumentTarget::makeDeletePlacement(const StableId& placement) const {
    const auto found = placements_.find(placement);
    if (found == placements_.end())
        return eve::editing::failed<DomainOperation>(EditorStatus::NotFound, RuleId("editor.map.placement-not-found"),
                                                     "Placement was not found");
    if (layers_.at(found->second.layer).locked)
        return eve::editing::failed<DomainOperation>(EditorStatus::Rejected, RuleId("editor.map.layer-locked"),
                                                     "Object layer is locked");
    return eve::editing::applied<DomainOperation>(operation("map.placement.delete.v1", "map.placement.set.v1", id_,
                                                            placementValue(found->second),
                                                            placementValue(found->second), placement));
}

std::vector<EditorDiagnostic> MapDocumentTarget::validate() const {
    std::vector<EditorDiagnostic> diagnostics;
    std::set<int>                 orders;
    for (const auto& [id, layer] : layers_) {
        static_cast<void>(id);
        if (!orders.insert(layer.order).second)
            diagnostics.push_back(eve::editing::ruleDiagnostic(
                eve::DiagnosticCode::InvariantViolation, RuleId("editor.map.duplicate-layer-order"),
                DiagnosticSeverity::Error, "Multiple map layers share visual order " + std::to_string(layer.order)));
    }
    for (const auto& [id, road] : roads_) {
        const auto layer = layers_.find(road.layer);
        if (layer == layers_.end() || layer->second.kind != "road")
            diagnostics.push_back(eve::editing::ruleDiagnostic(
                eve::DiagnosticCode::InvariantViolation, RuleId("editor.map.invalid-road-layer"),
                DiagnosticSeverity::Error, "Road references a missing or non-road layer: " + id.value()));
        double lengthSquared = 0.0;
        for (size_t index = 1; index < road.points.size(); ++index) {
            const double dx = road.points[index].x - road.points[index - 1].x;
            const double dy = road.points[index].y - road.points[index - 1].y;
            const double dz = road.points[index].z - road.points[index - 1].z;
            lengthSquared += dx * dx + dy * dy + dz * dz;
        }
        if (lengthSquared <= 1e-12)
            diagnostics.push_back(eve::editing::ruleDiagnostic(
                eve::DiagnosticCode::InvariantViolation, RuleId("editor.map.zero-length-road"),
                DiagnosticSeverity::Error, "Road has no geometric length: " + id.value()));
        if (road.materialAsset.empty())
            diagnostics.push_back(eve::editing::ruleDiagnostic(
                eve::DiagnosticCode::PreconditionViolation, RuleId("editor.map.road-material-missing"),
                DiagnosticSeverity::Warning, "Road has no material asset: " + id.value()));
    }
    for (const auto& [id, placement] : placements_) {
        const auto layer = layers_.find(placement.layer);
        if (layer == layers_.end() || layer->second.kind != "object")
            diagnostics.push_back(eve::editing::ruleDiagnostic(
                eve::DiagnosticCode::InvariantViolation, RuleId("editor.map.invalid-placement-layer"),
                DiagnosticSeverity::Error, "Placement references a missing or non-object layer: " + id.value()));
    }
    return diagnostics;
}

MapRoadPreviewResult MapDocumentTarget::previewRoad(const StableId& roadId, int triangleBudget) const {
    MapRoadPreviewResult result;
    result.documentRevision = revisionValue();
    result.road             = roadId;
    const auto found        = roads_.find(roadId);
    if (found == roads_.end()) {
        result.status = EditorStatus::NotFound;
        result.diagnostics.push_back(eve::editing::ruleDiagnostic(
            eve::DiagnosticCode::NotFound, RuleId("editor.map.road-not-found"), DiagnosticSeverity::Error,
            "Road preview target was not found"));
        return result;
    }
    if (triangleBudget <= 0) {
        result.status = EditorStatus::Rejected;
        result.diagnostics.push_back(eve::editing::ruleDiagnostic(
            eve::DiagnosticCode::InvalidArgument, RuleId("editor.map.invalid-preview-budget"),
            DiagnosticSeverity::Error, "Road preview triangle budget must be positive"));
        return result;
    }
    const MapRoadRecord& road         = found->second;
    const size_t         segmentCount = road.points.size() - (road.closed ? 0 : 1);
    if (segmentCount > static_cast<size_t>(triangleBudget / 2)) {
        result.status = EditorStatus::Rejected;
        result.diagnostics.push_back(eve::editing::ruleDiagnostic(
            eve::DiagnosticCode::PreconditionViolation, RuleId("editor.map.road-preview-budget"),
            DiagnosticSeverity::Error, "Road strip exceeds preview triangle budget"));
        return result;
    }
    const auto nonFinite = [&]() {
        result.status = EditorStatus::Rejected;
        result.diagnostics.push_back(eve::editing::ruleDiagnostic(
            eve::DiagnosticCode::InvalidArgument, RuleId("editor.map.road-preview-range"), DiagnosticSeverity::Error,
            "Road preview exceeds the finite coordinate or length range"));
        return std::move(result);
    };
    EditorValue::Array vertices;
    EditorValue::Array indices;
    vertices.reserve(road.points.size() * 2);
    indices.reserve(segmentCount * 6);
    for (size_t index = 0; index < road.points.size(); ++index) {
        const MapSplinePointRecord& point = road.points[index];
        const MapSplinePointRecord& previous =
            road.points[index == 0 ? (road.closed ? road.points.size() - 1 : 0) : index - 1];
        const MapSplinePointRecord& next =
            road.points[index + 1 == road.points.size() ? (road.closed ? 0 : road.points.size() - 1) : index + 1];
        double       tangentX = next.x - previous.x;
        double       tangentZ = next.z - previous.z;
        const double length   = std::hypot(tangentX, tangentZ);
        if (!std::isfinite(length)) return nonFinite();
        if (length <= 1e-9) {
            result.status = EditorStatus::Failed;
            result.diagnostics.push_back(eve::editing::ruleDiagnostic(
                eve::DiagnosticCode::InvariantViolation, RuleId("editor.map.degenerate-road-tangent"),
                DiagnosticSeverity::Error,
                "Road preview contains a degenerate tangent at point " + point.id.value()));
            return result;
        }
        tangentX /= length;
        tangentZ /= length;
        const double offsetX = tangentZ * point.width * 0.5;
        const double offsetZ = tangentX * point.width * 0.5;
        const double leftX = point.x - offsetX, rightX = point.x + offsetX;
        const double leftZ = point.z + offsetZ, rightZ = point.z - offsetZ;
        if (!std::isfinite(leftX) || !std::isfinite(rightX) || !std::isfinite(leftZ) || !std::isfinite(rightZ))
            return nonFinite();
        vertices.emplace_back(EditorValue::Array{leftX, point.y, leftZ});
        vertices.emplace_back(EditorValue::Array{rightX, point.y, rightZ});
    }
    double centerlineLength = 0.0;
    for (size_t segment = 0; segment < segmentCount; ++segment) {
        const size_t next = (segment + 1) % road.points.size();
        const auto&  from = road.points[segment];
        const auto&  to   = road.points[next];
        centerlineLength += std::hypot(to.x - from.x, to.y - from.y, to.z - from.z);
        if (!std::isfinite(centerlineLength)) return nonFinite();
        const auto startIndex = static_cast<int64_t>(segment) * 2;
        const auto endIndex   = static_cast<int64_t>(next) * 2;
        for (const int64_t value : {startIndex, startIndex + 1, endIndex, endIndex, startIndex + 1, endIndex + 1})
            indices.emplace_back(value);
    }
    result.centerlineLength = centerlineLength;
    result.mesh   = EditorValue::Object{{"primitive", "triangles"},
                                        {"vertices", std::move(vertices)},
                                        {"indices", std::move(indices)},
                                        {"materialAsset", road.materialAsset}};
    result.status = EditorStatus::Applied;
    return result;
}

EditorValue MapDocumentTarget::snapshotValue() const {
    EditorValue::Array layers;
    for (const MapLayerRecord& layer : mapLayers()) layers.push_back(layerValue(layer));
    EditorValue::Array roads;
    for (const MapRoadRecord& road : mapRoads()) roads.push_back(roadValue(road));
    EditorValue::Array placements;
    for (const MapPlacementRecord& placement : mapPlacements()) placements.push_back(placementValue(placement));
    return EditorValue::Object{{"schemaVersion", int64_t{1}},
                               {"layers", std::move(layers)},
                               {"roads", std::move(roads)},
                               {"placements", std::move(placements)}};
}

Result<void> MapDocumentTarget::loadSnapshot(const EditorValue& snapshot) {
    const auto* versionValue    = field(snapshot, "schemaVersion");
    const auto* layersValue     = field(snapshot, "layers");
    const auto* roadsValue      = field(snapshot, "roads");
    const auto* placementsValue = field(snapshot, "placements");
    const auto* version         = versionValue ? versionValue->getIf<int64_t>() : nullptr;
    const auto* layers          = layersValue ? layersValue->getIf<EditorValue::Array>() : nullptr;
    const auto* roads           = roadsValue ? roadsValue->getIf<EditorValue::Array>() : nullptr;
    const auto* placements      = placementsValue ? placementsValue->getIf<EditorValue::Array>() : nullptr;
    if (!version || *version != 1 || !layers || !roads || !placements)
        return eve::editing::failed<void>(EditorStatus::Unsupported, RuleId("editor.map.invalid-snapshot"),
                                          "Map snapshot schema is invalid or unsupported");
    MapDocumentTarget candidate(id_);
    std::set<int>     orders;
    for (const EditorValue& value : *layers) {
        auto layer = parseLayer(value);
        if (!layer.ok()) return Result<void>::failure(layer.status());
        auto record = std::move(layer).value();
        if (!orders.insert(record.order).second || !candidate.layers_.try_emplace(record.id, std::move(record)).second)
            return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.map.invalid-layer-set"),
                                              "Map snapshot contains conflicting layers");
    }
    for (const EditorValue& value : *roads) {
        auto road = parseRoad(value);
        if (!road.ok()) return Result<void>::failure(road.status());
        auto       record = std::move(road).value();
        const auto layer  = candidate.layers_.find(record.layer);
        if (layer == candidate.layers_.end() || layer->second.kind != "road" ||
            !candidate.roads_.try_emplace(record.id, std::move(record)).second)
            return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.map.invalid-road-set"),
                                              "Map snapshot contains a duplicate road id or invalid road layer");
    }
    for (const EditorValue& value : *placements) {
        auto placement = parsePlacement(value);
        if (!placement.ok()) return Result<void>::failure(placement.status());
        auto       record = std::move(placement).value();
        const auto layer  = candidate.layers_.find(record.layer);
        if (layer == candidate.layers_.end() || layer->second.kind != "object" ||
            !candidate.placements_.try_emplace(record.id, std::move(record)).second)
            return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.map.invalid-placement-set"),
                                              "Map snapshot contains a duplicate placement id or invalid object layer");
    }
    layers_.swap(candidate.layers_);
    roads_.swap(candidate.roads_);
    placements_.swap(candidate.placements_);
    bumpRevision();
    clearDirtyRegion();
    return eve::editing::applied<void>();
}

}  // namespace eve::map_editing
