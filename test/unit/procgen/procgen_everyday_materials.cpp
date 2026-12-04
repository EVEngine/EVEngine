#include "image/ImageData.h"
#include "procgen/texture/EverydayMaterials.h"
#include "procgen/texture/EverydayPatterns.h"
#include "zeroerr/assert.h"
#include "zeroerr/unittest.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <type_traits>

using namespace eve::procgen;

namespace {
constexpr int familyCount = 13;

Params parameters(int width = 37, int height = 29, std::uint32_t seed = 42) {
    Params value;
    value.setSize(width, height);
    value.setSeed(seed);
    return value;
}

bool samePixels(const eve::image::ImageData* first, const eve::image::ImageData* second) {
    REQUIRE(first != nullptr);
    REQUIRE(second != nullptr);
    REQUIRE_EQ(first->getWidth(), second->getWidth());
    REQUIRE_EQ(first->getHeight(), second->getHeight());
    const auto count = static_cast<std::size_t>(first->getWidth() * first->getHeight() * 4);
    return std::memcmp(first->getData(), second->getData(), count) == 0;
}
}  // namespace

TEST_CASE("Everyday material generation determinism contract") {
    SUB_CASE("everyday material contract: every family returns six aligned owning maps") {
        static_assert(!std::is_copy_constructible_v<PbrTextureSet>);
        for (int index = 0; index < familyCount; ++index) {
            auto generated = EverydayMaterials::generate(static_cast<EverydayMaterial>(index), parameters());
            REQUIRE(generated.ok());
            auto                         maps       = std::move(generated).takeValue();
            const eve::image::ImageData* channels[] = {maps->albedo,   maps->normal, maps->roughness,
                                                       maps->metallic, maps->height, maps->ao};
            for (const auto* channel : channels) {
                REQUIRE(channel != nullptr);
                REQUIRE_EQ(channel->getWidth(), 37);
                REQUIRE_EQ(channel->getHeight(), 29);
            }
            const bool  expectedMetal = index == 1 || index == 5 || index == 8 || index == 9;
            const auto* metallic      = static_cast<const unsigned char*>(maps->metallic->getData());
            for (std::size_t pixel = 0; pixel < 37u * 29u; ++pixel)
                REQUIRE_EQ(metallic[pixel * 4], expectedMetal ? 255 : 0);
            REQUIRE_EQ(maps->transmission, index == 6 ? .96f : 0.f);
        }
    };

    SUB_CASE("everyday material contract: same seed and effective parameters reproduce every map byte") {
        for (int index = 0; index < familyCount; ++index) {
            auto a = EverydayMaterials::generate(static_cast<EverydayMaterial>(index), parameters());
            auto b = EverydayMaterials::generate(static_cast<EverydayMaterial>(index), parameters());
            REQUIRE(a.ok());
            REQUIRE(b.ok());
            auto first  = std::move(a).takeValue();
            auto second = std::move(b).takeValue();
            REQUIRE(samePixels(first->albedo, second->albedo));
            REQUIRE(samePixels(first->normal, second->normal));
            REQUIRE(samePixels(first->roughness, second->roughness));
            REQUIRE(samePixels(first->metallic, second->metallic));
            REQUIRE(samePixels(first->height, second->height));
            REQUIRE(samePixels(first->ao, second->ao));
        }
    };

    SUB_CASE("everyday material contract: seed changes pigment and tint changes only color channels") {
        for (int index = 0; index < familyCount; ++index) {
            auto original    = EverydayMaterials::generate(static_cast<EverydayMaterial>(index), parameters(43, 35, 1));
            auto changedSeed = EverydayMaterials::generate(static_cast<EverydayMaterial>(index), parameters(43, 35, 2));
            REQUIRE(original.ok());
            REQUIRE(changedSeed.ok());
            REQUIRE(!samePixels(original.value()->albedo, changedSeed.value()->albedo));
            auto tintedParams = parameters(43, 35, 2);
            tintedParams.setFloat("tintR", 0.f);
            auto tinted = EverydayMaterials::generate(static_cast<EverydayMaterial>(index), tintedParams);
            REQUIRE(tinted.ok());
            REQUIRE(!samePixels(tinted.value()->albedo, changedSeed.value()->albedo));
            REQUIRE(samePixels(tinted.value()->normal, changedSeed.value()->normal));
            REQUIRE(samePixels(tinted.value()->height, changedSeed.value()->height));
        }
    };
}

TEST_CASE("Everyday material bounds seams and scale contract") {
    SUB_CASE("everyday material contract: invalid family or oversized dimensions fail and finite controls clamp") {
        auto invalid = EverydayMaterials::generate(static_cast<EverydayMaterial>(999), parameters(1, 1));
        REQUIRE(!invalid.ok());
        REQUIRE(!EverydayMaterials::glass(parameters(2049, 1)).ok());
        REQUIRE(EverydayMaterials::paper(parameters(1, 1)).ok());

        auto controls = parameters(17, 11);
        controls.setFloat("scale", std::numeric_limits<float>::infinity());
        controls.setFloat("detail", -1e30f);
        controls.setFloat("finish", 1e30f);
        controls.setFloat("variation", std::numeric_limits<float>::quiet_NaN());
        auto direct  = EverydayMaterials::wood(controls);
        auto generic = EverydayMaterials::generate(EverydayMaterial::Wood, controls);
        REQUIRE(direct.ok());
        REQUIRE(generic.ok());
        REQUIRE(samePixels(direct.value()->albedo, generic.value()->albedo));
    };

    SUB_CASE("everyday material contract: direct family samples meet both periodic boundaries") {
        for (int family = 0; family < familyCount; ++family) {
            for (int bandwidth : {7, 21, 171, 341}) {
                for (int step = 0; step <= 32; ++step) {
                    const float t      = float(step) / 32.f;
                    const auto  type   = static_cast<EverydayMaterial>(family);
                    const auto  left   = detail::sampleEveryday(type, 0.f, t, 42, 4, bandwidth);
                    const auto  right  = detail::sampleEveryday(type, 1.f, t, 42, 4, bandwidth);
                    const auto  top    = detail::sampleEveryday(type, t, 0.f, 42, 4, bandwidth);
                    const auto  bottom = detail::sampleEveryday(type, t, 1.f, 42, 4, bandwidth);
                    REQUIRE(std::abs(left.pigment - right.pigment) < .001f);
                    REQUIRE(std::abs(left.relief - right.relief) < .001f);
                    REQUIRE(std::abs(left.roughness - right.roughness) < .001f);
                    REQUIRE(std::abs(top.pigment - bottom.pigment) < .001f);
                    REQUIRE(std::abs(top.relief - bottom.relief) < .001f);
                    REQUIRE(std::abs(top.roughness - bottom.roughness) < .001f);
                }
            }
        }
    };
}

TEST_CASE("Everyday material registry and physical surface contract") {
    SUB_CASE("everyday material contract: marble pigment does not create a large relief range") {
        auto generated = EverydayMaterials::marble(parameters(64, 64));
        REQUIRE(generated.ok());
        const auto* height  = static_cast<const unsigned char*>(generated.value()->height->getData());
        int         minimum = 255;
        int         maximum = 0;
        for (std::size_t pixel = 0; pixel < 64u * 64u; ++pixel) {
            minimum = std::min(minimum, int(height[pixel * 4]));
            maximum = std::max(maximum, int(height[pixel * 4]));
        }
        REQUIRE(maximum - minimum < 5);
    };

    SUB_CASE("everyday material contract: registry recipe and direct factory produce the same wood") {
        auto params = parameters(17, 11);
        auto direct = EverydayMaterials::wood(params);
        REQUIRE(direct.ok());
        auto& registry = PbrRecipeRegistry::instance();
        registry.registerPbrBuiltins();
        std::string error;
        auto        registered = registry.generate("pbr.everyday.wood", params, error);
        REQUIRE(registered != nullptr);
        REQUIRE(error.empty());
        REQUIRE(samePixels(direct.value()->albedo, registered->albedo));
        REQUIRE(samePixels(direct.value()->normal, registered->normal));
    };

    SUB_CASE("everyday material contract: physical surface classes have measurable roughness and relief") {
        for (auto family : {EverydayMaterial::Paint, EverydayMaterial::Cloth, EverydayMaterial::CastIron,
                            EverydayMaterial::Rubber, EverydayMaterial::Cement}) {
            auto generated = EverydayMaterials::generate(family, parameters(512, 512));
            REQUIRE(generated.ok());
            const auto* normal        = static_cast<const unsigned char*>(generated.value()->normal->getData());
            const auto* roughness     = static_cast<const unsigned char*>(generated.value()->roughness->getData());
            const auto* height        = static_cast<const unsigned char*>(generated.value()->height->getData());
            double      meanSlope     = 0.;
            double      meanRoughness = 0.;
            int         raised        = 0;
            int         lowered       = 0;
            for (int pixel = 0; pixel < 512 * 512; ++pixel) {
                const double nx = normal[pixel * 4] / 127.5 - 1.;
                const double ny = normal[pixel * 4 + 1] / 127.5 - 1.;
                const double nz = normal[pixel * 4 + 2] / 127.5 - 1.;
                meanSlope += std::atan2(std::sqrt(nx * nx + ny * ny), nz) * 57.2957795;
                meanRoughness += roughness[pixel * 4];
                raised += height[pixel * 4] > 128;
                lowered += height[pixel * 4] < 127;
            }
            meanSlope /= 512 * 512;
            meanRoughness /= 512 * 512;
            REQUIRE(meanSlope > (family == EverydayMaterial::Paint ? 2. : 5.));
            if (family == EverydayMaterial::CastIron) REQUIRE(meanRoughness > 210.);
            if (family == EverydayMaterial::Rubber) REQUIRE(meanRoughness > 230.);
            if (family == EverydayMaterial::Cement) {
                REQUIRE(raised > 512 * 512 / 10);
                REQUIRE(lowered > 512 * 512 / 10);
            }
        }
    };
}

// Composition shares the recipe pipeline and deliberately tests actual generated maps.
#include "procgen/texture/PbrComposition.h"

#include <array>

namespace {
using eve::image::ImageData;
using Node   = PbrCompositionNode;
using Source = PbrCompositionSource;
using Blend  = PbrCompositionBlend;

void fill(ImageData& image, float value, float alpha = 1.f) {
    for (int y = 0; y < image.getHeight(); ++y)
        for (int x = 0; x < image.getWidth(); ++x) image.setPixel(x, y, {value, value, value, alpha});
}

std::unique_ptr<PbrTextureSet> constant(float color, float metallic = 0) {
    auto maps      = std::make_unique<PbrTextureSet>();
    maps->albedo   = new ImageData(2, 1, "RGBA8");
    maps->metallic = new ImageData(2, 1, "RGBA8");
    fill(*maps->albedo, color);
    fill(*maps->metallic, metallic);
    return maps;
}

void sameSet(const PbrTextureSet& a, const PbrTextureSet& b) {
    REQUIRE(samePixels(a.albedo, b.albedo));
    REQUIRE(samePixels(a.normal, b.normal));
    REQUIRE(samePixels(a.roughness, b.roughness));
    REQUIRE(samePixels(a.metallic, b.metallic));
    REQUIRE(samePixels(a.height, b.height));
    REQUIRE(samePixels(a.ao, b.ao));
}
}  // namespace

TEST_CASE("PBR composition linear light masks and missing channel semantics") {
    auto      dark  = constant(0, 1);
    auto      light = constant(1);
    ImageData mask(2, 1, "RGBA8");
    mask.setPixel(0, 0, {0, 1, 1, 1});
    mask.setPixel(1, 0, {1, 0, 0, 0});
    std::array nodes{Node{{10}, Source{*dark}}, Node{{20}, Source{*light}},
                     Node{{30}, Blend{{10}, {20}, std::cref(mask), .5f}}};
    auto       compiled = PbrComposition::compile(nodes, {30}, 2, 1);
    REQUIRE(compiled.ok());
    auto result = compiled.value()->bake();
    REQUIRE(result.ok());
    REQUIRE_EQ(result.value()->albedo->getPixel(0, 0).r, 0.f);
    // Half coverage in linear light encodes near 188/255, not 128/255.
    REQUIRE(std::abs(result.value()->albedo->getPixel(1, 0).r - .73536f) < .005f);
    REQUIRE(std::abs(result.value()->metallic->getPixel(1, 0).r - .5f) < .005f);
    REQUIRE(std::abs(result.value()->roughness->getPixel(1, 0).r - .5f) < .005f);
    REQUIRE_EQ(result.value()->ao->getPixel(1, 0).r, 1.f);
    REQUIRE_EQ(result.value()->normal->getPixel(1, 0).b, 1.f);

    const std::array zero{PbrCompositionOverride{{30}, 0.f}};
    auto             base = compiled.value()->bake(zero);
    REQUIRE(base.ok());
    REQUIRE_EQ(base.value()->metallic->getPixel(1, 0).r, 1.f);
    const std::array one{PbrCompositionOverride{{30}, 1.f}};
    auto             top = compiled.value()->bake(one);
    REQUIRE(top.ok());
    REQUIRE_EQ(top.value()->metallic->getPixel(1, 0).r, 0.f);
    auto untouched = compiled.value()->bake();
    REQUIRE(untouched.ok());
    sameSet(*result.value(), *untouched.value());
}

TEST_CASE("PBR composition reusable DAG owns snapshots and ignores storage order") {
    auto      base  = constant(.1f, 1);
    auto      paint = constant(.8f);
    auto      dust  = constant(.4f);
    ImageData mask(2, 1, "RGBA8");
    fill(mask, .6f);
    std::array nodes{Node{{50}, Blend{{40}, {30}, std::cref(mask), .7f}},
                     Node{{30}, Source{*dust}},
                     Node{{10}, Source{*base}},
                     Node{{40}, Blend{{10}, {20}, {}, .3f}},
                     Node{{20}, Source{*paint}},
                     Node{{60}, Blend{{40}, {50}, {}, .5f}}};
    auto       compiled = PbrComposition::compile(nodes, {60}, 2, 1);
    REQUIRE(compiled.ok());
    auto before = compiled.value()->bake();
    REQUIRE(before.ok());
    std::reverse(nodes.begin(), nodes.end());
    auto reordered = PbrComposition::compile(nodes, {60}, 2, 1);
    REQUIRE(reordered.ok());
    auto after = reordered.value()->bake();
    REQUIRE(after.ok());
    sameSet(*before.value(), *after.value());
    // Both plans remain valid after caller pixels, masks, and source owners disappear.
    fill(mask, 0);
    fill(*paint->albedo, 0);
    base.reset();
    paint.reset();
    dust.reset();
    auto detached = compiled.value()->bake();
    REQUIRE(detached.ok());
    sameSet(*before.value(), *detached.value());
    const std::array changed{PbrCompositionOverride{{40}, 1.f}};
    auto             instance = reordered.value()->bake(changed);
    REQUIRE(instance.ok());
    REQUIRE(!samePixels(before.value()->albedo, instance.value()->albedo));
    auto original = reordered.value()->bake();
    REQUIRE(original.ok());
    sameSet(*before.value(), *original.value());
}

TEST_CASE("PBR composition normal interpolation and alpha coverage are independent") {
    auto first  = constant(0);
    auto second = constant(1);
    fill(*first->albedo, 0, 0);
    first->normal  = new ImageData(2, 1, "RGBA8");
    second->normal = new ImageData(2, 1, "RGBA8");
    first->normal->setPixel(0, 0, {1, 128.f / 255, 128.f / 255, 1});
    second->normal->setPixel(0, 0, {0, 127.f / 255, 127.f / 255, 1});
    first->normal->setPixel(1, 0, {1, .5f, .5f, 1});
    second->normal->setPixel(1, 0, {.5f, .5f, 1, 1});
    std::array nodes{Node{{1}, Source{*first}}, Node{{2}, Source{*second}}, Node{{3}, Blend{{1}, {2}, {}, .5f}}};
    auto       compiled = PbrComposition::compile(nodes, {3}, 2, 1);
    REQUIRE(compiled.ok());
    auto result = compiled.value()->bake();
    REQUIRE(result.ok());
    REQUIRE(std::abs(result.value()->albedo->getPixel(0, 0).a - .5f) < .005f);
    const auto cancellation = result.value()->normal->getPixel(0, 0);
    REQUIRE(cancellation.r > .99f);
    const auto  normal = result.value()->normal->getPixel(1, 0);
    const float nx = 2 * normal.r - 1, ny = 2 * normal.g - 1, nz = 2 * normal.b - 1;
    REQUIRE(std::abs(nx * nx + ny * ny + nz * nz - 1) < .02f);
    REQUIRE(nx > .69f);
    REQUIRE(nz > .69f);
}

TEST_CASE("PBR composition rejects malformed references data optics and overrides") {
    PbrTextureSet empty;
    std::array    nodes{Node{{1}, Source{empty}}, Node{{2}, Blend{{1}, {1}, {}, .5f}}};
    REQUIRE(!PbrComposition::compile({}, {1}, 2, 1).ok());
    REQUIRE(!PbrComposition::compile(nodes, {2}, 0, 1).ok());
    REQUIRE(!PbrComposition::compile(nodes, {2}, std::numeric_limits<int>::max(), 2).ok());
    REQUIRE(!PbrComposition::compile(nodes, {9}, 2, 1).ok());
    nodes[1].id = {1};
    REQUIRE(!PbrComposition::compile(nodes, {1}, 2, 1).ok());
    nodes[1].id = {0};
    REQUIRE(!PbrComposition::compile(nodes, {1}, 2, 1).ok());
    nodes[1].id = {2};
    auto& layer = std::get<Blend>(nodes[1].expression);
    layer.top   = {99};
    REQUIRE(!PbrComposition::compile(nodes, {2}, 2, 1).ok());
    layer.top  = {2};
    auto cycle = PbrComposition::compile(nodes, {2}, 2, 1);
    REQUIRE(!cycle.ok());
    REQUIRE_EQ(cycle.error()->path(), "nodes/2/expression");
    layer.top     = {1};
    layer.opacity = std::numeric_limits<float>::quiet_NaN();
    REQUIRE(!PbrComposition::compile(nodes, {2}, 2, 1).ok());
    layer.opacity      = 1;
    empty.transmission = .2f;
    auto optics        = PbrComposition::compile(nodes, {2}, 2, 1);
    REQUIRE(!optics.ok());
    REQUIRE_EQ(optics.error()->code(), eve::DiagnosticCode::Unsupported);
    empty.transmission = 0;
    empty.ior          = std::numeric_limits<float>::infinity();
    REQUIRE(!PbrComposition::compile(nodes, {2}, 2, 1).ok());
    empty.ior    = 1.5f;
    empty.albedo = new ImageData(1, 1, "RGBA8");
    REQUIRE(!PbrComposition::compile(nodes, {2}, 2, 1).ok());
    delete empty.albedo;
    empty.albedo = new ImageData(2, 1, "RGBA32F");
    REQUIRE(!PbrComposition::compile(nodes, {2}, 2, 1).ok());
    delete empty.albedo;
    empty.albedo  = nullptr;
    auto compiled = PbrComposition::compile(nodes, {2}, 2, 1);
    REQUIRE(compiled.ok());
    for (const auto id : {1u, 99u}) {
        const std::array override{PbrCompositionOverride{{id}, 1.f}};
        REQUIRE(!compiled.value()->bake(override).ok());
    }
    const std::array duplicates{PbrCompositionOverride{{2}, .2f}, PbrCompositionOverride{{2}, .4f}};
    REQUIRE(!compiled.value()->bake(duplicates).ok());
    const std::array invalid{PbrCompositionOverride{{2}, -1.f}};
    REQUIRE(!compiled.value()->bake(invalid).ok());
    REQUIRE(compiled.value()->bake().ok());
}

TEST_CASE("PBR composition integrates steel paint and pottery recipes") {
    auto steel = EverydayMaterials::steel(parameters(13, 7));
    auto paint = EverydayMaterials::paint(parameters(13, 7));
    PbrRecipeRegistry::instance().registerPbrBuiltins();
    std::string error;
    auto        dust = PbrRecipeRegistry::instance().generate("pbr.terracotta", parameters(13, 7), error);
    REQUIRE(steel.ok());
    REQUIRE(paint.ok());
    REQUIRE(dust != nullptr);
    std::array nodes{Node{{1}, Source{*steel.value()}}, Node{{2}, Source{*paint.value()}}, Node{{3}, Source{*dust}},
                     Node{{4}, Blend{{1}, {2}, {}, .7f}}, Node{{5}, Blend{{4}, {3}, {}, .15f}}};
    auto       compiled = PbrComposition::compile(nodes, {5}, 13, 7);
    REQUIRE(compiled.ok());
    auto first  = compiled.value()->bake();
    auto second = compiled.value()->bake();
    REQUIRE(first.ok());
    REQUIRE(second.ok());
    sameSet(*first.value(), *second.value());
    REQUIRE(!samePixels(first.value()->albedo, steel.value()->albedo));
    REQUIRE(std::abs(first.value()->metallic->getPixel(0, 0).r - .255f) < .005f);
}

TEST_CASE("PBR composite recipe is explicit deterministic and uses coverage endpoints") {
    auto& registry = PbrRecipeRegistry::instance();
    registry.registerPbrBuiltins();
    const auto* schema = registry.descriptor("pbr.composite.coated_metal");
    REQUIRE(schema != nullptr);
    REQUIRE(schema->find("paintCoverage") != nullptr);
    REQUIRE(schema->find("dustCoverage") != nullptr);
    auto        params = parameters(17, 11, 123);
    std::string error;
    auto        first  = registry.generate("pbr.composite.coated_metal", params, error);
    auto        second = registry.generate("pbr.composite.coated_metal", params, error);
    REQUIRE(first != nullptr);
    REQUIRE(second != nullptr);
    sameSet(*first, *second);
    params.setSeed(124);
    auto changed = registry.generate("pbr.composite.coated_metal", params, error);
    REQUIRE(changed != nullptr);
    REQUIRE(!samePixels(first->albedo, changed->albedo));
    for (const float coverage : {0.f, 1.f}) {
        params.setFloat("paintCoverage", coverage);
        params.setFloat("dustCoverage", 0);
        auto output = registry.generate("pbr.composite.coated_metal", params, error);
        auto source = coverage == 0 ? EverydayMaterials::steel(params) : EverydayMaterials::paint(params);
        REQUIRE(output != nullptr);
        REQUIRE(source.ok());
        REQUIRE(samePixels(output->albedo, source.value()->albedo));
        REQUIRE(samePixels(output->metallic, source.value()->metallic));
        REQUIRE(samePixels(output->roughness, source.value()->roughness));
    }
    params.setFloat("dustCoverage", 1);
    auto dust   = registry.generate("pbr.composite.coated_metal", params, error);
    auto cement = EverydayMaterials::cement(params);
    REQUIRE(dust != nullptr);
    REQUIRE(cement.ok());
    REQUIRE(samePixels(dust->albedo, cement.value()->albedo));
    params.setFloat("dustCoverage", std::numeric_limits<float>::quiet_NaN());
    REQUIRE(registry.generate("pbr.composite.coated_metal", params, error) == nullptr);
    REQUIRE(!error.empty());
    params.setFloat("dustCoverage", .2f);
    params.setSize(1025, 1);
    REQUIRE(registry.generate("pbr.composite.coated_metal", params, error) == nullptr);
}

TEST_CASE("PBR composition budgets color encoding and unused definitions are validated") {
    auto              gray  = constant(.5f);
    auto              white = constant(1);
    std::vector<Node> nodes{Node{{1}, Source{*gray, PbrAlbedoEncoding::Linear}}, Node{{2}, Source{*white}},
                            Node{{3}, Blend{{1}, {2}, {}, 0.f}}};
    auto              plan = PbrComposition::compile(nodes, {3}, 2, 1);
    REQUIRE(plan.ok());
    auto baked = plan.value()->bake();
    REQUIRE(baked.ok());
    REQUIRE(std::abs(baked.value()->albedo->getPixel(0, 0).r - .735f) < .005f);
    std::get<Source>(nodes[0].expression).albedoEncoding = static_cast<PbrAlbedoEncoding>(99);
    REQUIRE(!PbrComposition::compile(nodes, {3}, 2, 1).ok());
    std::get<Source>(nodes[0].expression).albedoEncoding = PbrAlbedoEncoding::Srgb;
    ImageData badMask(1, 1, "RGBA8");
    std::get<Blend>(nodes[2].expression).mask = std::cref(badMask);
    REQUIRE(!PbrComposition::compile(nodes, {3}, 2, 1).ok());
    // Even an unreachable malformed expression cannot hide in a valid document.
    nodes.push_back(Node{{4}, Blend{{4}, {1}, {}, 1.f}});
    REQUIRE(!PbrComposition::compile(nodes, {1}, 2, 1).ok());
    PbrTextureSet missing;
    nodes.clear();
    for (std::uint32_t i = 1; i <= PbrComposition::maxNodes + 1; ++i) nodes.push_back(Node{{i}, Source{missing}});
    REQUIRE(!PbrComposition::compile(nodes, {1}, 1, 1).ok());
    nodes.erase(nodes.begin() + 5, nodes.end());
    REQUIRE(!PbrComposition::compile(nodes, {1}, 1024, 1024).ok());
}
