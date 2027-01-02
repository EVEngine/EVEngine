#include "spritestack/editing/SpriteStackTarget.h"

#include "graphics/Graphics.h"
#include "image/ImageData.h"
#include "model3d/ModelData.h"

#include <algorithm>
#include <exception>
#include <utility>

namespace eve::spritestack_editing {
namespace {
std::uint64_t checksum(const image::ImageData& image) {
    const auto*   bytes = static_cast<const unsigned char*>(image.getData());
    std::uint64_t hash  = 1469598103934665603ull;
    for (std::size_t i = 0; i < image.getSize(); ++i) {
        hash ^= bytes[i];
        hash *= 1099511628211ull;
    }
    return hash;
}
SpriteStackLayerArtifact artifact(const image::ImageData& image, int index) {
    std::size_t covered = 0;
    for (int y = 0; y < image.getHeight(); ++y)
        for (int x = 0; x < image.getWidth(); ++x)
            if (image.getPixel(x, y).a > 0.f) ++covered;
    const std::size_t pixels = static_cast<std::size_t>(image.getWidth()) * image.getHeight();
    return {index, image.getWidth(), image.getHeight(), checksum(image),
            pixels ? static_cast<double>(covered) / pixels : 0.0};
}
}  // namespace

SpriteStackBakeRuntime::SpriteStackBakeRuntime()  = default;
SpriteStackBakeRuntime::~SpriteStackBakeRuntime() = default;

Result<std::vector<SpriteStackLayerArtifact>> SpriteStackBakeRuntime::bake(
    const SpriteStackDocumentTarget& document, const ISpriteStackModelResolver* resolver) {
    using Artifacts  = std::vector<SpriteStackLayerArtifact>;
    auto diagnostics = document.validate();
    for (const auto& d : diagnostics)
        if (d.severity() == DiagnosticSeverity::Error)
            return Result<Artifacts>::failure(eve::Status(EditorStatus::Rejected, std::move(diagnostics)));

    const Revision sourceRevision = document.revisionValue();
    try {
        auto                           value = document.value();
        std::vector<image::ImageData*> raw;
        const auto                     releaseUnclaimed = [](auto* images) {
            for (auto* image : *images) delete image;
        };
        std::unique_ptr<decltype(raw), decltype(releaseUnclaimed)> unclaimed(&raw, releaseUnclaimed);
        if (value.sourceKind == "primitive") {
            raw = spritestack::slicePrimitiveToLayers(value.source, value.bake);
        } else {
            if (!resolver)
                return eve::editing::failed<Artifacts>(EditorStatus::Rejected, RuleId("editor.spritestack.resolver"),
                                                       "Model SpriteStack bake requires an asset resolver");
            auto resolved = resolver->resolveModel(value.source);
            if (!resolved.ok()) return Result<Artifacts>::failure(resolved.status());
            if (sourceRevision != document.revisionValue())
                return eve::editing::failed<Artifacts>(EditorStatus::Conflict, RuleId("editor.spritestack.stale"),
                                                       "SpriteStack document changed during model resolution");
            if (!resolved.value())
                return eve::editing::failed<Artifacts>(EditorStatus::NotFound, RuleId("editor.spritestack.model"),
                                                       "Model resolver returned no model");
            raw = spritestack::sliceModelToLayers(resolved.value(), value.bake);
        }
        if (raw.size() != static_cast<std::size_t>(value.bake.layerCount) ||
            std::any_of(raw.begin(), raw.end(), [](auto* image) { return image == nullptr; }))
            return eve::editing::failed<Artifacts>(EditorStatus::Failed, RuleId("editor.spritestack.layer-count"),
                                                   "SpriteStack baker returned an incomplete generation");

        std::vector<std::unique_ptr<image::ImageData>> layers;
        Artifacts                                      artifacts;
        layers.reserve(raw.size());
        artifacts.reserve(raw.size());
        for (auto*& layer : raw) {
            artifacts.push_back(artifact(*layer, static_cast<int>(layers.size())));
            layers.emplace_back(std::exchange(layer, nullptr));
        }
        auto result = eve::editing::applied<Artifacts>(std::move(artifacts), std::move(diagnostics));
        value_      = std::move(value);
        layers_     = std::move(layers);
        stack_.reset();
        revision_ = sourceRevision;
        return result;
    } catch (const std::exception& exception) {
        return eve::editing::failed<Artifacts>(EditorStatus::Failed, RuleId("editor.spritestack.bake"),
                                               exception.what());
    }
}

Result<spritestack::SpriteStack2D*> SpriteStackBakeRuntime::publish(graphics::Graphics* graphics,
                                                                          Revision expectedRevision) {
    if (expectedRevision != revision_)
        return eve::editing::failed<spritestack::SpriteStack2D*>(
            EditorStatus::Conflict, RuleId("editor.spritestack.stale"), "SpriteStack bake generation is stale");
    if (!graphics || layers_.empty())
        return eve::editing::failed<spritestack::SpriteStack2D*>(
            EditorStatus::Rejected, RuleId("editor.spritestack.publish"),
            "SpriteStack publication requires Graphics and baked layers");
    auto candidate = std::make_unique<spritestack::SpriteStack2D>();
    try {
        candidate->setLayerCount(static_cast<int>(layers_.size()));
        for (std::size_t i = 0; i < layers_.size(); ++i)
            candidate->setLayerImage(graphics, layers_[i].get(), static_cast<int>(i));
        candidate->setThickness(value_.layerOffset);
        candidate->setSize(value_.displayWidth, value_.displayHeight);
        candidate->setShadowEnabled(value_.shadow);
        candidate->setShadowOpacity(value_.shadowOpacity);
        candidate->setOutline(value_.outlineWidth);
    } catch (const std::exception& exception) {
        return eve::editing::failed<spritestack::SpriteStack2D*>(
            EditorStatus::Failed, RuleId("editor.spritestack.publish"), exception.what());
    }
    stack_ = std::move(candidate);
    return eve::editing::applied<spritestack::SpriteStack2D*>(stack_.get());
}

}  // namespace eve::spritestack_editing
