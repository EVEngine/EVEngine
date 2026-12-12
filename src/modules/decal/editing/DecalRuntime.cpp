#include "decal/editing/DecalTarget.h"

#include "decal/DecalManager.h"

#include <algorithm>
#include <cmath>
#include <type_traits>
#include <utility>

namespace eve::decal_editing {
namespace {

double number(const DecalDocumentTarget& document, const char* path) {
    return *document.value(path)->getIf<double>();
}

const EditorValue::Array& array(const DecalDocumentTarget& document, const char* path) {
    return *document.value(path)->getIf<EditorValue::Array>();
}

Result<graphics::Texture*> resolve(const IDecalRuntimeAssetResolver* assets, const std::string& name) {
    if (name.empty()) return eve::editing::applied<graphics::Texture*>(nullptr);
    if (!assets)
        return eve::editing::failed<graphics::Texture*>(EditorStatus::Rejected, RuleId("editor.decal.assets"),
                                                        "Decal texture resolver is required");
    return assets->texture(name);
}

}  // namespace

Result<void> DecalRuntimeBinding::publish(const DecalDocumentTarget& document) {
    if (!manager_)
        return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.decal.manager"),
                                          "Live DecalManager is required");
    const auto diagnostics = document.validate();
    if (std::any_of(diagnostics.begin(), diagnostics.end(),
                    [](const auto& diagnostic) { return diagnostic.severity() == DiagnosticSeverity::Error; }))
        return Result<void>::failure(eve::Status(EditorStatus::Rejected, diagnostics));

    const std::string    albedoName = *document.value("texture.albedo")->getIf<std::string>();
    const std::string    normalName = *document.value("texture.normal")->getIf<std::string>();
    const std::string    paramsName = *document.value("texture.params")->getIf<std::string>();
    decal::DecalInstance candidate;
    const auto& position = array(document, "transform.position");
    const auto& direction = array(document, "transform.normal");
    const auto& uv = array(document, "texture.uvRect");
    candidate.x = static_cast<float>(*position[0].getIf<double>());
    candidate.y = static_cast<float>(*position[1].getIf<double>());
    candidate.z = static_cast<float>(*position[2].getIf<double>());
    const double nx                = *direction[0].getIf<double>();
    const double ny                = *direction[1].getIf<double>();
    const double nz                = *direction[2].getIf<double>();
    const double normalLength      = std::hypot(nx, ny, nz);
    candidate.nx                   = static_cast<float>(nx / normalLength);
    candidate.ny                   = static_cast<float>(ny / normalLength);
    candidate.nz                   = static_cast<float>(nz / normalLength);
    candidate.yaw = static_cast<float>(number(document, "transform.yaw"));
    candidate.size = static_cast<float>(number(document, "projection.size"));
    candidate.depth = static_cast<float>(number(document, "projection.depth"));
    candidate.kind                 = *document.value("decal.kind")->getIf<std::string>();
    candidate.receiverMask = uint8_t(*document.value("receiver.mask")->getIf<int64_t>());
    candidate.sortOrder = int(*document.value("decal.sortOrder")->getIf<int64_t>());
    for (int index = 0; index < 4; ++index)
        candidate.uvRect[index] = static_cast<float>(*uv[index].getIf<double>());
    candidate.normalStrength = static_cast<float>(number(document, "channel.normal"));
    candidate.roughnessStrength = static_cast<float>(number(document, "channel.roughness"));
    candidate.metalStrength = static_cast<float>(number(document, "channel.metal"));
    candidate.emissiveStrength = static_cast<float>(number(document, "channel.emissive"));
    candidate.blendMode = *document.value("blend.mode")->getIf<std::string>() == "add" ? 1 : 0;
    const auto& projectionMode = *document.value("projection.mode")->getIf<std::string>();
    candidate.projectionMode = projectionMode == "triplanar" ? 1 : projectionMode == "spherical" ? 2 :
                               projectionMode == "world" ? 3 : 0;
    candidate.blendSharpness = static_cast<float>(number(document, "projection.blendSharpness"));
    candidate.parallaxScale = static_cast<float>(number(document, "projection.parallaxScale"));
    candidate.parallaxMinLayers = static_cast<float>(number(document, "projection.parallaxMinLayers"));
    candidate.parallaxMaxLayers = static_cast<float>(number(document, "projection.parallaxMaxLayers"));
    candidate.edgeFadeWidth = static_cast<float>(number(document, "projection.edgeFadeWidth"));
    candidate.lifetime = static_cast<float>(number(document, "lifetime.seconds"));
    candidate.fadeIn = static_cast<float>(number(document, "lifetime.fadeIn"));
    candidate.fadeOut = static_cast<float>(number(document, "lifetime.fadeOut"));

    const auto targetRef = *document.value("mesh.target")->getIf<std::string>();
    std::array<std::string, kMeshLodProperties.size()> meshRefs;
    for (size_t i = 0; i < meshRefs.size(); ++i)
        meshRefs[i] = *document.value(kMeshLodProperties[i])->getIf<std::string>();
    // A resolver can reenter the document. Resolve only against the captured candidate.
    auto albedo = resolve(assets_, albedoName);
    if (!albedo.ok()) return Result<void>::failure(albedo.status());
    auto normal = resolve(assets_, normalName);
    if (!normal.ok()) return Result<void>::failure(normal.status());
    auto params = resolve(assets_, paramsName);
    if (!params.ok()) return Result<void>::failure(params.status());
    candidate.albedo = albedo.value();
    candidate.normal = normal.value();
    candidate.params = params.value();
    if (!targetRef.empty()) {
        if (!assets_)
            return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.decal.target-resolver"),
                                              "Decal renderable resolver is required");
        const auto target = assets_->renderable(targetRef);
        if (!target.ok()) return Result<void>::failure(target.status());
        auto anchored = decal::DecalManager::configureModelAnchor(candidate, target.value());
        if (!anchored.ok()) return anchored;

        static_assert(kMeshLodProperties.size() == decal::DecalInstance::kMeshLodCount);
        for (int lod = 0; lod < decal::DecalInstance::kMeshLodCount; ++lod) {
            const auto& ref = meshRefs[lod];
            if (ref.empty()) continue;
            const auto mesh = assets_->mesh(ref);
            if (!mesh.ok()) return Result<void>::failure(mesh.status());
            if (!mesh.value())
                return eve::editing::failed<void>(EditorStatus::NotFound, RuleId("editor.decal.mesh-asset"),
                                                  "Decal mesh reference did not resolve to an asset");
            auto configured = decal::DecalManager::configureMeshLod(candidate, lod, mesh.value());
            if (!configured.ok()) return configured;
        }
    }

    const int next = manager_->replace(runtimeId_, std::move(candidate));
    if (next == 0)
        return eve::editing::failed<void>(EditorStatus::Conflict, RuleId("editor.decal.replace"),
                                          "Decal runtime generation is stale or invalid");
    runtimeId_ = next;
    return eve::editing::applied<void>(diagnostics);
}

Result<void> DecalRuntimeBinding::clear() {
    if (runtimeId_ == 0) return eve::editing::noOp();
    if (!manager_->remove(runtimeId_))
        return eve::editing::failed<void>(EditorStatus::NotFound, RuleId("editor.decal.runtime-stale"),
                                          "Published decal generation no longer exists");
    runtimeId_ = 0;
    return eve::editing::applied<void>();
}

Result<void> DecalPublishingTarget::applyDomainOperation(const DomainOperation& operation) {
    if (staging_) return document_.applyDomainOperation(operation);
    auto candidate = cloneDomainState();
    auto applied = candidate->applyDomainOperation(operation);
    if (!applied.ok()) return applied;
    return commitDomainState(std::move(candidate));
}

Result<void> DecalPublishingTarget::loadSnapshot(const EditorValue& snapshot) {
    if (staging_) return document_.loadSnapshot(snapshot);
    auto candidate = std::make_unique<DecalPublishingTarget>(*this);
    candidate->staging_ = true;
    auto loaded = candidate->document_.loadSnapshot(snapshot);
    if (!loaded.ok()) return loaded;
    return commitDomainState(std::move(candidate));
}

std::unique_ptr<IDomainOperationTarget> DecalPublishingTarget::cloneDomainState() const {
    auto candidate = std::make_unique<DecalPublishingTarget>(*this);
    candidate->staging_ = true;
    return candidate;
}

Result<void> DecalPublishingTarget::commitDomainState(
    std::unique_ptr<IDomainOperationTarget> candidate) {
    auto* typed = dynamic_cast<DecalPublishingTarget*>(candidate.get());
    if (!typed || typed->targetId() != targetId() || typed->sink_ != sink_ || !typed->staging_)
        return eve::editing::failed<void>(EditorStatus::Conflict, RuleId("editor.decal.publish-candidate"),
                                          "Decal publishing candidate mismatch");
    if (!sink_)
        return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.decal.publish-sink"),
                                          "Decal publishing target requires a runtime sink");
    auto published = sink_->publish(typed->document_);
    if (!published.ok()) return published;
    static_assert(std::is_nothrow_move_assignable_v<DecalDocumentTarget>);
    document_ = std::move(typed->document_);
    return published;
}

}  // namespace eve::decal_editing
