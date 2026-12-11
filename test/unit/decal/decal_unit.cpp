// clang-format off
/* eve-test-policy:
{
  "schema": "evengine.test-policy",
  "version": 1,
  "origins": [
    "decal.cpp"
  ]
}
*/
// clang-format on

#include "zeroerr/unittest.h"

#include "common/Capability.h"
#include "common/DecalQuery.h"
#include "common/Module.h"
#include "decal/Decal.h"
#include "decal/DecalManager.h"
#include "decal/ProceduralDecal.h"
#include "graphics/Mesh.h"
#include "graphics/RenderControl.h"
#include "graphics/RenderTransformProjection.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>

using namespace eve::decal;

namespace {

int project(DecalManager& manager, const char* kind = "blood", float lifetime = 0.f, float fadeOut = 0.f) {
    return manager.project(1.f, 2.f, 3.f, 0.f, 1.f, 0.f, nullptr, kind, 0.5f, 0.15f, false, 0, 0.f, lifetime, fadeOut,
                           0.f, 0.f, 0.f, 0.f);
}

struct ClearDecals {
    ClearDecals() {
        auto& manager = DecalManager::inst();
        manager.clearAll();
        manager.setLimit("blood", 0);
    }
    ~ClearDecals() {
        auto& manager = DecalManager::inst();
        manager.clearAll();
        manager.setLimit("blood", 0);
    }
};

}  // namespace

TEST_CASE("decal.proceduralDecalPreset and bakeProceduralDecal: valid recipes yield deterministic packed channels") {
    auto preset = proceduralDecalPreset("blood-wet", 1729u);
    REQUIRE(preset.ok());
    preset.value().width  = 32;
    preset.value().height = 24;
    auto first            = bakeProceduralDecal(preset.value());
    auto again            = bakeProceduralDecal(preset.value());
    REQUIRE(first.ok());
    REQUIRE(again.ok());
    CHECK_EQ(first.value().albedo, again.value().albedo);
    CHECK_EQ(first.value().normal, again.value().normal);
    CHECK_EQ(first.value().params, again.value().params);
    REQUIRE_EQ(first.value().albedo.size(), std::size_t{32 * 24 * 4});
    bool hasCoverage = false;
    bool hasHeight   = false;
    for (std::size_t pixel = 0; pixel < first.value().albedo.size(); pixel += 4) {
        hasCoverage |= first.value().albedo[pixel + 3] > 0;
        hasHeight |= first.value().params[pixel + 3] > 0;
        CHECK_EQ(first.value().normal[pixel + 3], first.value().albedo[pixel + 3]);
    }
    CHECK(hasCoverage);
    CHECK(hasHeight);
}

TEST_CASE("decal.proceduralDecalPreset and bakeProceduralDecal: invalid input fails before publishing channels") {
    SUB_CASE("unknown preset is rejected") { CHECK(!proceduralDecalPreset("not-a-preset", 1u).ok()); };

    SUB_CASE("dimensions and schema version are validated") {
        ProceduralDecalRecipe recipe;
        recipe.width = 0;
        CHECK(!bakeProceduralDecal(recipe).ok());
        recipe.width         = 32;
        recipe.schemaVersion = 99;
        CHECK(!bakeProceduralDecal(recipe).ok());
    };

    SUB_CASE("layer scale and contrast must stay within finite supported bounds") {
        ProceduralDecalRecipe recipe;
        recipe.width = recipe.height = 16;
        recipe.layerA.scale          = 0.f;
        CHECK(!bakeProceduralDecal(recipe).ok());
        recipe.layerA.scale    = 1.f;
        recipe.layerA.contrast = std::numeric_limits<float>::max();
        REQUIRE(!bakeProceduralDecal(recipe).ok());
    };
}

TEST_CASE("decal.DecalManager project update remove: each id has an observable lifetime") {
    ClearDecals clean;
    auto*       manager = &DecalManager::inst();

    SUB_CASE("project returns a live id and remove clears only that instance") {
        ClearDecals isolated;
        const int id = project(*manager);
        REQUIRE_GT(id, 0);
        CHECK(manager->contains(id));
        CHECK_EQ(manager->count(), 1);
        CHECK_EQ(manager->instances().front().size, 0.5f);
        CHECK(manager->remove(id));
        CHECK(!manager->contains(id));
        CHECK(!manager->remove(id));
    };

    SUB_CASE("finite lifetime plus fade-out expires while zero lifetime persists") {
        ClearDecals isolated;
        const int temporary  = project(*manager, "temporary", 1.f, 0.5f);
        const int persistent = project(*manager, "persistent");
        manager->update(0.5f);
        CHECK(manager->contains(temporary));
        manager->update(1.2f);
        CHECK(!manager->contains(temporary));
        CHECK(manager->contains(persistent));
        CHECK_EQ(manager->count(), 1);
    };

    SUB_CASE("a per-kind quota evicts the oldest matching id without evicting other kinds") {
        ClearDecals isolated;
        manager->setLimit("blood", 2);
        const int oldest = project(*manager);
        const int newer  = project(*manager);
        const int other  = project(*manager, "dirt");
        const int newest = project(*manager);
        CHECK(!manager->contains(oldest));
        CHECK(manager->contains(newer));
        CHECK(manager->contains(other));
        CHECK(manager->contains(newest));
        CHECK_EQ(manager->count(), 3);
    };
}

TEST_CASE("decal.DecalManager model anchor keeps world pose and expires with its target") {
    ecs::Table world;
    ecs::ScopedTable active(world);
    ClearDecals isolated;
    auto& manager = DecalManager::inst();
    const int id = project(manager);
    auto* model = eve::graphics::Renderable3D::create();
    const auto target = ecs::handle_of(model);

    model->setScale(0.f, 1.f, 1.f);
    CHECK(!manager.attachToModel(id, target).ok());
    REQUIRE(!manager.instances().front().anchor.has_value());

    model->setPosition(3.f, -1.f, 2.f);
    model->setScale(1.f, 2.f, 3.f);
    REQUIRE(manager.attachToModel(id, target).ok());
    REQUIRE(manager.instances().front().anchor.has_value());
    const auto local = manager.instances().front().anchor->localProjection;
    const auto initial = eve::graphics::detail::modelFromTransform(*model->transform()) * local;
    CHECK(std::abs(initial[3].x - 1.f) < 1e-5f);
    CHECK(std::abs(initial[3].y - 2.008f) < 1e-5f);
    CHECK(std::abs(initial[3].z - 3.f) < 1e-5f);

    model->setPosition(7.f, 5.f, 0.f);
    model->setScale(3.f, 1.f, 0.5f);
    model->setRotation(0.4f, 0.2f, -0.5f);
    const auto moved = eve::graphics::detail::modelFromTransform(*model->transform()) * local;
    auto* replacement = eve::graphics::Renderable3D::create();
    const auto replacementHandle = ecs::handle_of(replacement);
    REQUIRE(manager.attachToModel(id, replacementHandle).ok());
    const auto reattached = manager.instances().front().anchor->localProjection;
    for (int column = 0; column < 4; ++column)
        for (int row = 0; row < 4; ++row)
            CHECK(std::abs(reattached[column][row] - moved[column][row]) < 1e-5f);

    ecs::DestroyEntity(model);
    CHECK(!manager.attachToModel(id, target).ok());
    manager.update(0.f);
    CHECK(manager.contains(id));

    ecs::DestroyEntity(replacement);
    const auto recycled = ecs::handle_of(eve::graphics::Renderable3D::create());
    REQUIRE_EQ(recycled.id, replacementHandle.id);
    REQUIRE(recycled.generation != replacementHandle.generation);
    manager.update(0.f);
    CHECK(!manager.contains(id));
}

TEST_CASE("decal.DecalManager receiver mask and sort order survive replacement") {
    ClearDecals isolated;
    auto& manager = DecalManager::inst();
    const int id = project(manager);
    CHECK(!manager.setReceiverMask(id, 256).ok());
    CHECK_EQ(manager.instances().front().receiverMask, uint8_t{255});
    REQUIRE(manager.setReceiverMask(id, 0).ok());
    REQUIRE(manager.setSortOrder(id, -12).ok());
    const auto candidate = manager.instances().front();
    const int newId = manager.replace(id, candidate);
    REQUIRE(newId != 0);
    CHECK(!manager.contains(id));
    CHECK_EQ(manager.instances().front().receiverMask, uint8_t{0});
    CHECK_EQ(manager.instances().front().sortOrder, -12);
    CHECK_EQ(manager.instances().front().creationId, id);
}

TEST_CASE("decal.DecalManager setters: accepted values are visible and invalid ids or modes fail") {
    ClearDecals clean;
    auto*       manager = &DecalManager::inst();
    const int   id      = project(*manager);
    REQUIRE_GT(id, 0);

    SUB_CASE("UV rectangle and blend mode update the instance") {
        CHECK(manager->setUvRect(id, 0.25f, 0.25f, 0.5f, 0.5f));
        CHECK_EQ(manager->instances().front().uvRect[0], 0.25f);
        CHECK_EQ(manager->instances().front().uvRect[3], 0.5f);
        CHECK(manager->setBlend(id, "add"));
        CHECK_EQ(manager->instances().front().blendMode, 1);
        CHECK(!manager->setBlend(id, "unsupported"));
        CHECK(!manager->setUvRect(id + 1000, 0.f, 0.f, 1.f, 1.f));
    };

    SUB_CASE("projection validates mode sharpness and id before changing the instance") {
        CHECK(manager->setProjection(id, "triplanar", 8.f) == DecalProjectionStatus::Applied);
        CHECK_EQ(manager->instances().front().projectionMode, 1);
        CHECK_EQ(manager->instances().front().blendSharpness, 8.f);
        CHECK(manager->setProjection(id, "unknown", 4.f) == DecalProjectionStatus::InvalidMode);
        CHECK(manager->setProjection(id, "triplanar", 0.f) == DecalProjectionStatus::InvalidSharpness);
        CHECK(manager->setProjection(id + 1000, "triplanar", 4.f) == DecalProjectionStatus::UnknownId);
        CHECK_EQ(manager->instances().front().blendSharpness, 8.f);
    };

    SUB_CASE("parallax and edge fade reject out-of-range values without changing accepted values") {
        CHECK(manager->setParallax(id, 0.06f, 8.f, 32.f) == DecalParallaxStatus::Applied);
        CHECK(manager->setParallax(id, -0.1f, 8.f, 32.f) == DecalParallaxStatus::InvalidScale);
        CHECK(manager->setParallax(id, 0.1f, 32.f, 8.f) == DecalParallaxStatus::InvalidLayers);
        CHECK_EQ(manager->instances().front().parallaxScale, 0.06f);
        CHECK(manager->setEdgeFade(id, 0.12f) == DecalEdgeFadeStatus::Applied);
        CHECK(manager->setEdgeFade(id, 0.5f) == DecalEdgeFadeStatus::InvalidWidth);
        CHECK_EQ(manager->instances().front().edgeFadeWidth, 0.12f);
    };
}

TEST_CASE("decal capability and render control: registration exposes queries and enables the required pass") {
    auto* module = eve::ModuleManager::requireInstance<eve::decal::Decal>("Decal");
    REQUIRE(module != nullptr);
    auto* query = eve::cap::query<eve::IDecalQuery>();
    REQUIRE(query != nullptr);
    query->clearAll();
    const int id = query->project(0.f, 0.f, 0.f, 0.f, 1.f, 0.f, nullptr, "blood", 0.5f, 0.15f, false, 0, 0.f, 0.f, 0.f);
    REQUIRE_GT(id, 0);
    CHECK_EQ(query->count(), 1);
    CHECK(query->remove(id));
    query->clearAll();

    eve::graphics::RenderControl render;
    CHECK(render.supports("decal"));
    CHECK(!render.isEnabled("decal"));
    render.enable("decal");
    CHECK(render.isEnabled("gbuffer"));
    render.compile();
    CHECK(render.hasPass("decal"));
    CHECK_EQ(render.getPassName(1), "gbuffer");
    CHECK_EQ(render.getPassName(2), "decal");
    render.disable("gbuffer");
    CHECK(!render.isEnabled("decal"));
}


TEST_CASE("decal.DecalManager mesh LOD slots use the matching skin source and validate before replacing") {
    ecs::Table world;
    ecs::ScopedTable active(world);
    ClearDecals isolated;
    auto& manager = DecalManager::inst();
    auto* model = eve::graphics::Renderable3D::create();
    eve::graphics::Mesh base, skinnedLod, patch;
    skinnedLod.markGpuSkinned(true);
    patch.markGpuSkinned(true);
    patch.gpuHandle = &patch;
    model->setMeshLod(0, &base, 0.f);
    model->setMeshLod(1, &skinnedLod, 5.f);

    const int id = project(manager);
    REQUIRE(manager.attachToModel(id, ecs::handle_of(model)).ok());
    CHECK(!manager.setMeshDecalLod(id, 0, &patch).ok());
    REQUIRE(manager.setMeshDecalLod(id, 1, &patch).ok());
    CHECK(!manager.setMeshDecalLod(id, 4, &patch).ok());
    CHECK(manager.instances().front().meshLods[0] == nullptr);
    CHECK(manager.instances().front().meshLods[1] == &patch);
    REQUIRE(manager.setMeshDecal(id, nullptr).ok());
    CHECK(!manager.instances().front().hasMeshLods());

    ecs::DestroyEntity(model);
}
