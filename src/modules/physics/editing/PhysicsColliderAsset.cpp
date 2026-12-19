#include "physics/editing/PhysicsColliderAsset.h"
#include <cmath>
#include <type_traits>
#include <utility>
#include "editing/EditingValueRead.h"
#include "physics/Body.h"
#include "physics/Body3D.h"
#include "physics/Fixture.h"
#include "physics/Shape3D.h"
#include "physics/editing/PhysicsEditingProvider.h"
#include "physics/editing/PhysicsTarget.h"

// PhysicsColliderAsset.cpp
namespace eve::physics_editing {

static_assert(std::is_polymorphic_v<IPhysicsColliderAssetResolver>);

}  // namespace eve::physics_editing

// PhysicsEditingProvider.cpp
namespace eve::physics_editing {
namespace {
class PhysicsEditingFactory final : public IPhysicsEditingFactory {
public:
    std::unique_ptr<PhysicsColliderPublishingTarget> createCollider(std::string id, int dimensions,
                                                                    IPhysicsColliderRuntimeSink* sink) const override {
        return std::make_unique<PhysicsColliderPublishingTarget>(std::move(id), dimensions, sink);
    }
};
}  // namespace

editing::Result<editing::ProviderHandle> registerEditingProvider(editing::ExtensionProviderRegistry& registry) {
    editing::ExtensionDescriptor descriptor;
    descriptor.id              = "physics.editing";
    descriptor.schemaVersion   = 1;
    descriptor.requiredModules = {"physics"};
    return editing::registerStaticProvider(registry, std::move(descriptor), IPhysicsEditingFactory::capabilityId(),
                                           std::make_shared<PhysicsEditingFactory>());
}

}  // namespace eve::physics_editing

// PhysicsPublishingTarget.cpp
namespace eve::physics_editing {

PhysicsColliderPublishingTarget::PhysicsColliderPublishingTarget(std::string id, int dimensions,
                                                                 IPhysicsColliderRuntimeSink* sink)
    : document_(std::move(id), dimensions), sink_(sink) {}

Result<void> PhysicsColliderPublishingTarget::applyDomainOperation(const DomainOperation& operation) {
    if (staging_) return document_.applyDomainOperation(operation);
    auto candidate = cloneDomainState();
    auto applied   = candidate->applyDomainOperation(operation);
    if (!applied.ok()) return applied;
    return commitDomainState(std::move(candidate));
}

std::unique_ptr<IDomainOperationTarget> PhysicsColliderPublishingTarget::cloneDomainState() const {
    auto candidate      = std::make_unique<PhysicsColliderPublishingTarget>(*this);
    candidate->staging_ = true;
    return candidate;
}

Result<void> PhysicsColliderPublishingTarget::commitDomainState(std::unique_ptr<IDomainOperationTarget> candidate) {
    auto* typed = dynamic_cast<PhysicsColliderPublishingTarget*>(candidate.get());
    if (!typed || typed->targetId() != targetId() || typed->sink_ != sink_ || !typed->staging_ ||
        typed->document_.describe().type != document_.describe().type)
        return eve::editing::failed<void>(EditorStatus::Conflict,
                                          RuleId("editor.physics.publishing-candidate-mismatch"),
                                          "Collider candidate belongs to another live target");
    if (!sink_)
        return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.physics.publishing-sink-missing"),
                                          "Collider publishing target requires a live runtime sink");
    Result<void> published = sink_->publish(typed->document_);
    if (!published.ok()) return published;
    document_ = std::move(typed->document_);
    return eve::editing::applied<void>();
}

}  // namespace eve::physics_editing

// PhysicsRuntime.cpp
namespace eve::physics_editing {
namespace {

template <class T>
const T* propertyValue(const EditorValue::Object& values, const char* path) {
    const auto found = values.find(path);
    return found == values.end() ? nullptr : found->second.getIf<T>();
}

float runtimeFloat(const EditorValue& value) {
    return static_cast<float>(editing::numericValue(value).expect("validated collider runtime value"));
}

float propertyFloat(const EditorValue::Object& values, const char* path) { return runtimeFloat(values.at(path)); }

const EditorValue::Object& colliderProperties(const EditorValue& snapshot) {
    return *snapshot.getIf<EditorValue::Object>()->at("properties").getIf<EditorValue::Object>();
}

Result<physics::Fixture*> buildFixture(const EditorValue::Object& values, physics::Body& body,
                                       const IPhysicsColliderAssetResolver* assets, float density) {
    const auto&       kind        = *propertyValue<std::string>(values, "shape.kind");
    const auto&       offset      = *propertyValue<EditorValue::Array>(values, "shape.offset");
    const float       friction    = propertyFloat(values, "material.friction");
    const float       restitution = propertyFloat(values, "material.restitution");
    const float       offsetX     = runtimeFloat(offset.at(0));
    const float       offsetY     = runtimeFloat(offset.at(1));
    physics::Fixture* fixture     = nullptr;
    if (kind == "box") {
        const auto& size = *propertyValue<EditorValue::Array>(values, "shape.size");
        fixture = body.newRectangleFixtureAt(runtimeFloat(size.at(0)), runtimeFloat(size.at(1)), offsetX, offsetY,
                                             density, friction, restitution);
    } else if (kind == "circle") {
        fixture = body.newCircleFixture(propertyFloat(values, "shape.radius"), density, friction, restitution);
    } else {
        if (!assets)
            return eve::editing::failed<physics::Fixture*>(EditorStatus::Unsupported,
                                                           RuleId("editor.physics.runtime-2d-asset-shape"),
                                                           "Polygon and chain colliders require an asset resolver");
        auto geometry = assets->resolve(*propertyValue<std::string>(values, "shape.asset"), kind);
        if (!geometry.ok()) return Result<physics::Fixture*>::failure(geometry.status());
        auto  resolved = std::move(geometry).takeValue();
        auto& vertices = resolved.vertices;
        if (vertices.size() % 2 != 0)
            return eve::editing::failed<physics::Fixture*>(EditorStatus::Rejected,
                                                           RuleId("editor.physics.runtime-2d-asset-shape"),
                                                           "Collider asset vertices require complete x/y pairs");
        for (std::size_t index = 0; index < vertices.size(); index += 2) {
            vertices[index] += offsetX;
            vertices[index + 1] += offsetY;
            if (!std::isfinite(vertices[index]) || !std::isfinite(vertices[index + 1]))
                return eve::editing::failed<physics::Fixture*>(EditorStatus::Rejected,
                                                               RuleId("editor.physics.runtime-2d-asset-shape"),
                                                               "Offset collider vertices must be finite");
        }
        try {
            if (kind == "polygon")
                fixture = body.newPolygonFixture(vertices, density, friction, restitution);
            else if (kind == "chain")
                fixture = body.newChainFixture(vertices, resolved.loop, friction, restitution);
        } catch (const std::exception& exception) {
            return eve::editing::failed<physics::Fixture*>(
                EditorStatus::Rejected, RuleId("editor.physics.runtime-2d-asset-shape"), exception.what());
        }
    }
    if (!fixture)
        return eve::editing::failed<physics::Fixture*>(EditorStatus::Failed, RuleId("editor.physics.runtime-create"),
                                                       "Physics backend failed to create the fixture");
    fixture->setSensor(*propertyValue<bool>(values, "shape.sensor"));
    fixture->setCategoryBits(static_cast<int>(*propertyValue<int64_t>(values, "collision.category")));
    fixture->setMaskBits(static_cast<int>(*propertyValue<int64_t>(values, "collision.mask")));
    return eve::editing::applied<physics::Fixture*>(fixture);
}

Result<physics::Fixture*> buildFixture(const PhysicsColliderTarget& target, physics::Body* body,
                                       const IPhysicsColliderAssetResolver* assets) {
    if (!body || target.describe().type != "physics-collider-2d")
        return eve::editing::failed<physics::Fixture*>(EditorStatus::Rejected,
                                                       RuleId("editor.physics.runtime-2d-input"),
                                                       "A 2D collider target and body are required");
    const auto  snapshot = target.snapshotValue();
    const auto& values   = colliderProperties(snapshot);
    return buildFixture(values, *body, assets, propertyFloat(values, "material.density"));
}

}  // namespace

Result<physics::Fixture*> PhysicsColliderRuntimeBuilder::build2D(const PhysicsColliderTarget& target,
                                                                 physics::Body*               body) const {
    return buildFixture(target, body, nullptr);
}

Result<physics::Fixture*> PhysicsColliderRuntimeBuilder::build2D(const PhysicsColliderTarget&         target,
                                                                 physics::Body*                       body,
                                                                 const IPhysicsColliderAssetResolver& assets) const {
    return buildFixture(target, body, &assets);
}

namespace {

Result<physics::Shape3D*> buildShape(const EditorValue::Object& values, physics::Body3D& body,
                                     const IPhysicsColliderAssetResolver* assets) {
    const auto&       kind        = *propertyValue<std::string>(values, "shape.kind");
    const float       density     = propertyFloat(values, "material.density");
    const float       friction    = propertyFloat(values, "material.friction");
    const float       restitution = propertyFloat(values, "material.restitution");
    physics::Shape3D* shape       = nullptr;
    if (kind == "box") {
        const auto& size = *propertyValue<EditorValue::Array>(values, "shape.size");
        shape = body.newBoxShape(runtimeFloat(size.at(0)), runtimeFloat(size.at(1)), runtimeFloat(size.at(2)), density,
                                 friction, restitution);
    } else if (kind == "sphere") {
        shape = body.newSphereShape(propertyFloat(values, "shape.radius"), density, friction, restitution);
    } else if (kind == "capsule") {
        shape = body.newCapsuleShape(propertyFloat(values, "shape.capsule-height"),
                                     propertyFloat(values, "shape.radius"), density, friction, restitution);
    } else {
        if (!assets)
            return eve::editing::failed<physics::Shape3D*>(
                EditorStatus::Unsupported, RuleId("editor.physics.runtime-3d-asset-shape"),
                "Mesh, hull and height-field colliders require an asset resolver");
        auto geometry = assets->resolve(*propertyValue<std::string>(values, "shape.asset"), kind);
        if (!geometry.ok()) return Result<physics::Shape3D*>::failure(geometry.status());
        const auto& data = geometry.value();
        try {
            if (kind == "convex-hull")
                shape = body.newConvexHullShape(data.vertices, 64, density, friction, restitution);
            else if (kind == "triangle-mesh")
                shape = body.newTriangleMeshShape(data.vertices, data.indices);
            else if (kind == "height-field")
                shape = body.newHeightFieldShape(data.countX, data.countZ, data.cellSizeX, data.cellSizeZ, data.heights,
                                                 data.minimumHeight, data.maximumHeight);
        } catch (const std::exception& exception) {
            return eve::editing::failed<physics::Shape3D*>(
                EditorStatus::Rejected, RuleId("editor.physics.runtime-complex-shape"), exception.what());
        }
        if (shape) {
            shape->setDensity(density);
            shape->setFriction(friction);
            shape->setRestitution(restitution);
        }
    }
    if (!shape)
        return eve::editing::failed<physics::Shape3D*>(EditorStatus::Failed, RuleId("editor.physics.runtime-create"),
                                                       "Physics backend failed to create the shape");
    const auto& offset = *propertyValue<EditorValue::Array>(values, "shape.offset");
    shape->setLocalPosition(runtimeFloat(offset.at(0)), runtimeFloat(offset.at(1)), runtimeFloat(offset.at(2)));
    shape->setSensor(*propertyValue<bool>(values, "shape.sensor"));
    shape->setFilterBits(static_cast<uint64_t>(*propertyValue<int64_t>(values, "collision.category")),
                         static_cast<uint64_t>(*propertyValue<int64_t>(values, "collision.mask")));
    return eve::editing::applied<physics::Shape3D*>(shape);
}

Result<physics::Shape3D*> buildShape(const PhysicsColliderTarget& target, physics::Body3D* body,
                                     const IPhysicsColliderAssetResolver* assets) {
    if (!body || target.describe().type != "physics-collider-3d")
        return eve::editing::failed<physics::Shape3D*>(EditorStatus::Rejected,
                                                       RuleId("editor.physics.runtime-3d-input"),
                                                       "A 3D collider target and body are required");
    const auto snapshot = target.snapshotValue();
    return buildShape(colliderProperties(snapshot), *body, assets);
}

}  // namespace

Result<physics::Shape3D*> PhysicsColliderRuntimeBuilder::build3D(const PhysicsColliderTarget& target,
                                                                 physics::Body3D*             body) const {
    return buildShape(target, body, nullptr);
}

Result<physics::Shape3D*> PhysicsColliderRuntimeBuilder::build3D(const PhysicsColliderTarget&         target,
                                                                 physics::Body3D*                     body,
                                                                 const IPhysicsColliderAssetResolver& assets) const {
    return buildShape(target, body, &assets);
}

Result<void> PhysicsCollider3DRuntimeSink::publish(const PhysicsColliderTarget& candidate) {
    if (!body_ || !body_->isValid() || candidate.describe().type != "physics-collider-3d")
        return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.physics.live-3d-input"),
                                          "A live Body3D and 3D collider candidate are required");
    if (current_ && current_->isValid() && current_->getBody() != body_)
        return eve::editing::failed<void>(EditorStatus::Conflict, RuleId("editor.physics.live-shape-owner"),
                                          "Current collider shape belongs to another body");
    const auto diagnostics = candidate.validate();
    for (const EditorDiagnostic& diagnostic : diagnostics) {
        if (diagnostic.severity() == DiagnosticSeverity::Error)
            return Result<void>::failure(eve::Status(EditorStatus::Rejected, diagnostics));
    }
    const auto        snapshot              = candidate.snapshotValue();
    const auto&       values                = colliderProperties(snapshot);
    const auto&       desiredBodyType       = *propertyValue<std::string>(values, "body.type");
    const std::string previousBodyType      = body_->getType();
    const bool        currentRequiresStatic = current_ && current_->isValid() &&
                                       (current_->getKind() == "triangleMesh" || current_->getKind() == "heightField");
    if (currentRequiresStatic && desiredBodyType != "static" && desiredBodyType != previousBodyType)
        return eve::editing::failed<void>(EditorStatus::Unsupported,
                                          RuleId("editor.physics.live-complex-type-transition"),
                                          "Swap the complex collider to a primitive before changing its body type");
    try {
        if (previousBodyType != desiredBodyType) body_->setType(desiredBodyType);
    } catch (const std::exception& exception) {
        return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.physics.live-body-type"),
                                          exception.what());
    }

    auto built = buildShape(values, *body_, assets_);
    if (!built.ok()) {
        if (previousBodyType != desiredBodyType) {
            try {
                body_->setType(previousBodyType);
            } catch (...) {
                auto diagnostics = built.diagnostics();
                diagnostics.push_back(eve::editing::ruleDiagnostic(
                    eve::DiagnosticCode::Failed, RuleId("editor.physics.live-rollback-body-type"),
                    DiagnosticSeverity::Error,
                    "Collider build failed and the previous body type could not be restored"));
                return Result<void>::failure(eve::Status(EditorStatus::Failed, std::move(diagnostics)));
            }
        }
        return Result<void>::failure(built.status());
    }

    physics::Shape3D* replacement = built.value();
    if (current_ && current_->isValid()) current_->destroy();
    current_ = replacement;
    return eve::editing::applied<void>();
}

Result<void> PhysicsCollider2DRuntimeSink::publish(const PhysicsColliderTarget& candidate) {
    if (!body_ || !body_->raw() || candidate.describe().type != "physics-collider-2d")
        return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.physics.live-2d-input"),
                                          "A live Body and 2D collider candidate are required");
    if (current_ && current_->raw() && current_->getBody() != body_)
        return eve::editing::failed<void>(EditorStatus::Conflict, RuleId("editor.physics.live-fixture-owner"),
                                          "Current fixture belongs to another body");
    const auto diagnostics = candidate.validate();
    for (const EditorDiagnostic& diagnostic : diagnostics) {
        if (diagnostic.severity() == DiagnosticSeverity::Error)
            return Result<void>::failure(eve::Status(EditorStatus::Rejected, diagnostics));
    }
    const auto  snapshot    = candidate.snapshotValue();
    const auto& values      = colliderProperties(snapshot);
    const auto& desiredType = *propertyValue<std::string>(values, "body.type");
    const bool  changesType = desiredType != body_->getType();
    const float density     = propertyFloat(values, "material.density");
    // A fixture with mass would shift a dynamic body's center before SetType.
    auto built = buildFixture(values, *body_, assets_, changesType ? 0.f : density);
    if (!built.ok()) return Result<void>::failure(built.status());

    auto* replacement = built.value();
    if (changesType) {
        body_->setType(desiredType);
        if (density != 0.f && *propertyValue<std::string>(values, "shape.kind") != "chain")
            replacement->setDensity(density);
    }
    if (current_ && current_->raw()) current_->destroy();
    current_ = replacement;
    return eve::editing::applied<void>();
}

}  // namespace eve::physics_editing
