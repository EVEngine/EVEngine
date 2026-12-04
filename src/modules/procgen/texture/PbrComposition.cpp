#include "procgen/texture/PbrComposition.h"

#include "image/ImageData.h"
#include "procgen/texture/PbrMaterial.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace eve::procgen {
namespace {
using Id = PbrCompositionNodeId;
struct Sample {
    std::array<float, 4> color{1, 1, 1, 1};
    std::array<float, 3> normal{0, 0, 1};
    float                roughness = .5f, metallic = 0, height = .5f, ao = 1;
};

Diagnostic failure(DiagnosticCode code, std::string rule, Id id, std::string channel, std::string message) {
    return Diagnostic::error(code, std::move(message), "nodes/" + std::to_string(id.value) + "/" + channel,
                             {{"rule", std::move(rule)}}, "procgen.pbr-composition");
}

float linear(float v) { return v <= .04045f ? v / 12.92f : std::pow((v + .055f) / 1.055f, 2.4f); }
float srgb(float v) { return v <= .0031308f ? 12.92f * v : 1.055f * std::pow(v, 1.f / 2.4f) - .055f; }

std::array<float, 3> normalized(std::array<float, 3> v, const std::array<float, 3>& fallback) {
    const float length2 = v[0] * v[0] + v[1] * v[1] + v[2] * v[2];
    if (length2 <= 1e-12f) return fallback;
    const float scale = 1.f / std::sqrt(length2);
    for (auto& component : v) component *= scale;
    return v;
}

Sample blend(const Sample& base, const Sample& top, float w) {
    if (w == 0) return base;
    if (w == 1) return top;
    Sample     value;
    const auto mix = [w](float a, float b) { return a * (1 - w) + b * w; };
    for (std::size_t i = 0; i < 4; ++i) value.color[i] = mix(base.color[i], top.color[i]);
    for (std::size_t i = 0; i < 3; ++i) value.normal[i] = mix(base.normal[i], top.normal[i]);
    value.normal    = normalized(value.normal, base.normal);
    value.roughness = mix(base.roughness, top.roughness);
    value.metallic  = mix(base.metallic, top.metallic);
    value.height    = mix(base.height, top.height);
    value.ao        = mix(base.ao, top.ao);
    return value;
}

Result<void> validateImage(const image::ImageData& image, Id id, const char* channel, int width, int height) {
    if (image.getWidth() != width || image.getHeight() != height)
        return Result<void>::failure(failure(DiagnosticCode::InvalidArgument, "pbr-composition.dimensions", id, channel,
                                             "Every map must share the composition raster dimensions"));
    if (image.getFormat() != "RGBA8")
        return Result<void>::failure(failure(DiagnosticCode::Unsupported, "pbr-composition.format", id, channel,
                                             "Composition currently accepts RGBA8 maps only"));
    return Result<void>::success();
}

float channel(const image::ImageData* image, int x, int y, float fallback) {
    return image ? image->getPixel(x, y).r : fallback;
}
}  // namespace

struct PbrComposition::Impl {
    struct Instruction {
        Id                  id;
        bool                source = false;
        std::size_t         base = 0, top = 0;
        float               opacity = 1;
        std::vector<Sample> samples;
        std::vector<float>  mask;
    };
    int                      width = 0, height = 0;
    std::vector<Instruction> instructions;
};

PbrComposition::PbrComposition(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}
PbrComposition::~PbrComposition() = default;

Result<std::unique_ptr<PbrComposition>> PbrComposition::compile(std::span<const PbrCompositionNode> nodes, Id output,
                                                                int width, int height) {
    using Return = Result<std::unique_ptr<PbrComposition>>;
    if (nodes.empty() || nodes.size() > maxNodes || width <= 0 || height <= 0 ||
        std::size_t(width) > maxPixels / std::size_t(height))
        return Return::failure(failure(DiagnosticCode::InvalidArgument, "pbr-composition.budget", output, "definition",
                                       "Node/pixel count exceeds composition admission budgets"));
    const auto                                     pixels = std::size_t(width) * std::size_t(height);
    std::unordered_map<std::uint32_t, std::size_t> indices;
    std::size_t                                    snapshotBytes = 0;
    for (std::size_t i = 0; i < nodes.size(); ++i) {
        const auto& node = nodes[i];
        if (node.id.value == 0 || !indices.emplace(node.id.value, i).second)
            return Return::failure(failure(DiagnosticCode::InvalidArgument, "pbr-composition.identity", node.id, "id",
                                           "Node identities must be nonzero and unique"));
        if (std::holds_alternative<PbrCompositionSource>(node.expression))
            snapshotBytes += pixels * sizeof(Sample);
        else if (std::get<PbrCompositionBlend>(node.expression).mask)
            snapshotBytes += pixels * sizeof(float);
    }
    if (snapshotBytes > maxSnapshotBytes)
        return Return::failure(failure(DiagnosticCode::InvalidArgument, "pbr-composition.snapshot-budget", output,
                                       "definition", "Source/mask snapshots exceed the sample budget"));
    if (!indices.contains(output.value))
        return Return::failure(failure(DiagnosticCode::NotFound, "pbr-composition.reference", output, "output",
                                       "Composition output node is missing"));

    // Check every node, including unused definitions. Postorder resolves forward references and
    // shared children once; re-entering an active node is a cycle, not a reusable subexpression.
    std::vector<unsigned char> state(nodes.size());
    std::vector<std::size_t>   order;
    const auto                 visit = [&](auto&& self, std::size_t index) -> Result<void> {
        if (state[index] == 2) return Result<void>::success();
        const auto& node = nodes[index];
        if (state[index] == 1)
            return Result<void>::failure(failure(DiagnosticCode::InvalidArgument, "pbr-composition.cycle", node.id,
                                                                 "expression", "Composition contains a reference cycle"));
        state[index] = 1;
        if (const auto* layer = std::get_if<PbrCompositionBlend>(&node.expression)) {
            for (const auto child : {layer->base, layer->top}) {
                const auto found = indices.find(child.value);
                if (found == indices.end())
                    return Result<void>::failure(failure(DiagnosticCode::NotFound, "pbr-composition.reference", node.id,
                                                                         "expression", "Blend input node is missing"));
                auto visited = self(self, found->second);
                if (!visited) return visited;
            }
        }
        state[index] = 2;
        order.push_back(index);
        return Result<void>::success();
    };
    // Output traversal first makes the reachable instruction prefix directly executable.
    auto visited = visit(visit, indices.at(output.value));
    if (!visited) return Return::failure(visited.status());
    const auto reachable = order.size();
    for (std::size_t i = 0; i < nodes.size(); ++i) {
        auto checked = visit(visit, i);
        if (!checked) return Return::failure(checked.status());
    }

    auto impl    = std::make_unique<Impl>();
    impl->width  = width;
    impl->height = height;
    std::unordered_map<std::uint32_t, std::size_t> resolved;
    for (const auto index : order) {
        const auto&       node = nodes[index];
        Impl::Instruction instruction;
        instruction.id = node.id;
        if (const auto* source = std::get_if<PbrCompositionSource>(&node.expression)) {
            const auto& maps = source->maps.get();
            if (source->albedoEncoding != PbrAlbedoEncoding::Srgb &&
                source->albedoEncoding != PbrAlbedoEncoding::Linear)
                return Return::failure(failure(DiagnosticCode::InvalidArgument, "pbr-composition.encoding", node.id,
                                               "albedo", "Unknown albedo color encoding"));
            if (maps.transmission != 0 || maps.ior != 1.5f)
                return Return::failure(failure(DiagnosticCode::Unsupported, "pbr-composition.optics", node.id, "optics",
                                               "Transmission and non-default IOR require optical composition"));
            const std::array images{maps.albedo, maps.normal, maps.roughness, maps.metallic, maps.height, maps.ao};
            const std::array names{"albedo", "normal", "roughness", "metallic", "height", "ao"};
            for (std::size_t i = 0; i < images.size(); ++i) {
                if (!images[i]) continue;
                auto checked = validateImage(*images[i], node.id, names[i], width, height);
                if (!checked) return Return::failure(checked.status());
            }
            instruction.source = true;
            instruction.samples.reserve(pixels);
            for (int y = 0; y < height; ++y)
                for (int x = 0; x < width; ++x) {
                    Sample sample;
                    if (maps.albedo) {
                        const auto c = maps.albedo->getPixel(x, y);
                        sample.color = {c.r, c.g, c.b, c.a};
                        if (source->albedoEncoding == PbrAlbedoEncoding::Srgb)
                            for (std::size_t i = 0; i < 3; ++i) sample.color[i] = linear(sample.color[i]);
                    }
                    if (maps.normal) {
                        const auto n  = maps.normal->getPixel(x, y);
                        sample.normal = normalized({2 * n.r - 1, 2 * n.g - 1, 2 * n.b - 1}, {0, 0, 1});
                    }
                    sample.roughness = channel(maps.roughness, x, y, .5f);
                    sample.metallic  = channel(maps.metallic, x, y, 0);
                    sample.height    = channel(maps.height, x, y, .5f);
                    sample.ao        = channel(maps.ao, x, y, 1);
                    instruction.samples.push_back(sample);
                }
        } else {
            const auto& layer = std::get<PbrCompositionBlend>(node.expression);
            if (!std::isfinite(layer.opacity) || layer.opacity < 0 || layer.opacity > 1)
                return Return::failure(failure(DiagnosticCode::InvalidArgument, "pbr-composition.opacity", node.id,
                                               "opacity", "Opacity must be finite and in [0,1]"));
            instruction.base    = resolved.at(layer.base.value);
            instruction.top     = resolved.at(layer.top.value);
            instruction.opacity = layer.opacity;
            if (layer.mask) {
                const auto& mask    = layer.mask->get();
                auto        checked = validateImage(mask, node.id, "mask", width, height);
                if (!checked) return Return::failure(checked.status());
                instruction.mask.reserve(pixels);
                for (int y = 0; y < height; ++y)
                    for (int x = 0; x < width; ++x) instruction.mask.push_back(mask.getPixel(x, y).r);
            }
        }
        resolved.emplace(node.id.value, impl->instructions.size());
        impl->instructions.push_back(std::move(instruction));
    }
    // All definitions were validated, but only the selected output's closure is evaluated.
    impl->instructions.resize(reachable);
    return Return::success(std::unique_ptr<PbrComposition>(new PbrComposition(std::move(impl))));
}

Result<std::unique_ptr<PbrTextureSet>> PbrComposition::bake(std::span<const PbrCompositionOverride> overrides) const {
    using Return = Result<std::unique_ptr<PbrTextureSet>>;
    std::array<float, maxNodes> opacities{};
    for (std::size_t i = 0; i < impl_->instructions.size(); ++i) opacities[i] = impl_->instructions[i].opacity;
    std::unordered_set<std::uint32_t> changed;
    for (const auto& override : overrides) {
        const auto found = std::find_if(impl_->instructions.begin(), impl_->instructions.end(),
                                        [&](const auto& node) { return node.id == override.blend && !node.source; });
        if (found == impl_->instructions.end() || !changed.insert(override.blend.value).second ||
            !std::isfinite(override.opacity) || override.opacity < 0 || override.opacity > 1)
            return Return::failure(
                failure(DiagnosticCode::InvalidArgument, "pbr-composition.override", override.blend, "opacity",
                        "Override requires a unique reachable blend ID and finite opacity in [0,1]"));
        opacities[std::size_t(found - impl_->instructions.begin())] = override.opacity;
    }
    auto result       = std::make_unique<PbrTextureSet>();
    result->albedo    = new image::ImageData(impl_->width, impl_->height, "RGBA8");
    result->normal    = new image::ImageData(impl_->width, impl_->height, "RGBA8");
    result->roughness = new image::ImageData(impl_->width, impl_->height, "RGBA8");
    result->metallic  = new image::ImageData(impl_->width, impl_->height, "RGBA8");
    result->height    = new image::ImageData(impl_->width, impl_->height, "RGBA8");
    result->ao        = new image::ImageData(impl_->width, impl_->height, "RGBA8");
    std::array<Sample, maxNodes> values;
    for (int y = 0; y < impl_->height; ++y)
        for (int x = 0; x < impl_->width; ++x) {
            const auto pixel = std::size_t(y) * std::size_t(impl_->width) + std::size_t(x);
            for (std::size_t i = 0; i < impl_->instructions.size(); ++i) {
                const auto& node = impl_->instructions[i];
                if (node.source)
                    values[i] = node.samples[pixel];
                else {
                    const float weight =
                        std::clamp((node.mask.empty() ? 1.f : node.mask[pixel]) * opacities[i], 0.f, 1.f);
                    values[i] = blend(values[node.base], values[node.top], weight);
                }
            }
            const auto& s = values[impl_->instructions.size() - 1];
            result->albedo->setPixel(x, y, {srgb(s.color[0]), srgb(s.color[1]), srgb(s.color[2]), s.color[3]});
            result->normal->setPixel(x, y,
                                     {.5f + .5f * s.normal[0], .5f + .5f * s.normal[1], .5f + .5f * s.normal[2], 1});
            result->roughness->setPixel(x, y, {s.roughness, s.roughness, s.roughness, 1});
            result->metallic->setPixel(x, y, {s.metallic, s.metallic, s.metallic, 1});
            result->height->setPixel(x, y, {s.height, s.height, s.height, 1});
            result->ao->setPixel(x, y, {s.ao, s.ao, s.ao, 1});
        }
    return Return::success(std::move(result));
}
}  // namespace eve::procgen
