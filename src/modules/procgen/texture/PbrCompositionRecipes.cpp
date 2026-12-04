#include "procgen/texture/PbrComposition.h"

#include "image/ImageData.h"
#include "procgen/texture/EverydayMaterials.h"
#include "procgen/texture/NoiseField.h"
#include "procgen/texture/PbrMaterial.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace eve::procgen {
namespace {
Result<std::unique_ptr<PbrTextureSet>> coatedMetal(const Params& params) {
    using Return      = Result<std::unique_ptr<PbrTextureSet>>;
    const int   width = params.getWidth(), height = params.getHeight();
    const float paintCoverage =
        params.getFloat("paintCoverage", params.has("paintCoverage") ? std::numeric_limits<float>::quiet_NaN() : .8f);
    const float dustCoverage =
        params.getFloat("dustCoverage", params.has("dustCoverage") ? std::numeric_limits<float>::quiet_NaN() : .2f);
    if (width <= 0 || height <= 0 || width > 1024 || height > 1024 || !std::isfinite(paintCoverage) ||
        paintCoverage < 0 || paintCoverage > 1 || !std::isfinite(dustCoverage) || dustCoverage < 0 || dustCoverage > 1)
        return Return::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument,
                              "Coated metal requires at most 1M pixels and finite coverage controls in [0,1]",
                              "pbr.composite.coated_metal"));
    auto steel = EverydayMaterials::steel(params);
    if (!steel) return Return::failure(steel.status());
    auto paint = EverydayMaterials::paint(params);
    if (!paint) return Return::failure(paint.status());
    auto dust = EverydayMaterials::cement(params);
    if (!dust) return Return::failure(dust.status());
    image::ImageData paintMask(width, height, "RGBA8"), dustMask(width, height, "RGBA8");
    // Named independent deterministic streams; no ambient RNG or wall-clock reads.
    const NoiseField paintNoise{params.getSeed() ^ 0x7061696eu, 8, 8};
    const NoiseField dustNoise{params.getSeed() ^ 0x64757374u, 8, 8};
    const auto       coverage = [](float control, float noise) {
        if (control == 0 || control == 1) return control;
        return std::clamp((control - noise) * 8.f + .5f, 0.f, 1.f);
    };
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x) {
            const float u = 8.f * float(x) / float(std::max(1, width - 1));
            const float v = 8.f * float(y) / float(std::max(1, height - 1));
            const float p = coverage(paintCoverage, paintNoise.perlinNoise(u, v));
            const float d = coverage(dustCoverage, dustNoise.perlinNoise(u, v));
            paintMask.setPixel(x, y, {p, p, p, 1});
            dustMask.setPixel(x, y, {d, d, d, 1});
        }
    using Node   = PbrCompositionNode;
    using Source = PbrCompositionSource;
    using Blend  = PbrCompositionBlend;
    const std::array nodes{Node{{1}, Source{*steel.value()}}, Node{{2}, Source{*paint.value()}},
                           Node{{3}, Source{*dust.value()}}, Node{{4}, Blend{{1}, {2}, std::cref(paintMask), 1.f}},
                           Node{{5}, Blend{{4}, {3}, std::cref(dustMask), 1.f}}};
    auto             plan = PbrComposition::compile(nodes, {5}, width, height);
    if (!plan) return Return::failure(plan.status());
    return plan.value()->bake();
}
}  // namespace

// Internal registration hook; the existing registry and script facade remain the only recipe route.
void registerPbrCompositionRecipes(PbrRecipeRegistry& registry) {
    auto descriptor =
        RecipeDescriptor::grid("pbr.composite.coated_metal", "Coated Metal", "Composite Material", 1, 1, 1024, 1024);
    descriptor.params.push_back(ParamDescriptor::floating("paintCoverage", "Paint Coverage", .8f, 0, 1, .01f));
    descriptor.params.push_back(ParamDescriptor::floating("dustCoverage", "Dust Coverage", .2f, 0, 1, .01f));
    registry.registerPbrRecipe(std::move(descriptor), [](const Params& params, std::string& error) {
        auto result = coatedMetal(params);
        if (!result) {
            error = result.error()->message();
            return std::unique_ptr<PbrTextureSet>{};
        }
        return std::move(result).takeValue();
    });
}
}  // namespace eve::procgen
