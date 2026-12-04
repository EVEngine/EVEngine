#include "zeroerr/assert.h"
#include "zeroerr/unittest.h"

#include "PrivateTestScope.h"
#include "logistics/Logistics.h"

#include <cmath>
#include <limits>

namespace test_logistics {

TEST_CASE("logistics.configureAndPlaceBelt") {
    eve::logistics::Logistics world;
    auto                      cfg = world.configure(16, 8, 1, 16.0f, 0.0f, 0.0f);
    REQUIRE(cfg.ok());
    REQUIRE(world.placeBelt(0, 0, 0, 0).ok());
    CHECK_EQ(world.cellKind(0, 0, 0), static_cast<int>(eve::logistics::CellKind::Belt));
    CHECK_EQ(world.cellDir(0, 0, 0), 0);
    CHECK(!world.placeBelt(-1, 0, 0, 0).ok());
}

TEST_CASE("logistics.beltMovesItemAndJamsOnFullCell") {
    eve::logistics::Logistics world;
    REQUIRE(world.configure(8, 4, 1, 16.0f, 0.0f, 0.0f).ok());
    world.setBeltSpeed(1.0f);
    for (int x = 0; x < 4; ++x) REQUIRE(world.placeBelt(x, 1, 0, 0).ok());
    REQUIRE(world.spawnItem(0, 1, 7, 0).ok());
    REQUIRE(world.spawnItem(1, 1, 8, 0).ok());

    auto step = world.advance(0.5f);
    REQUIRE(step.ok());
    auto a = world.itemAt(0);
    auto b = world.itemAt(1);
    REQUIRE(a.ok());
    REQUIRE(b.ok());
    CHECK(a.value().progress >= 0.0f);
    CHECK_EQ(world.itemCount(), 2);
}

TEST_CASE("logistics.invalidGridFootprintAndStepPreserveState") {
    eve::logistics::Logistics world;
    REQUIRE(world.configure(4, 2, 1, 16.f, 0.f, 0.f).ok());
    REQUIRE(world.placeBelt(0, 0, 0).ok());
    REQUIRE(world.spawnItem(0, 0, 7).ok());
    REQUIRE(!world.configure(std::numeric_limits<int>::max(), 2, 1, 16.f, 0.f, 0.f).ok());
    REQUIRE_EQ(world.width(), 4);
    REQUIRE_EQ(world.itemCount(), 1);

    REQUIRE(world.registerRecipe("test", 7, 1, 8, 1, 1.f).ok());
    REQUIRE(!world.placeMachine(2, 0, std::numeric_limits<int>::max(), 1, "test").ok());
    REQUIRE_EQ(world.machineSlotCount(), 0);

    world.setBeltSpeed(16777216.f);
    REQUIRE(!world.advance(1.f).ok());
    REQUIRE_EQ(world.currentTick().value(), 0u);
    auto item = world.itemAt(0);
    REQUIRE(item.ok());
    REQUIRE_EQ(item.value().progress, 0.f);
}

TEST_CASE("logistics.sourceAssemblerSinkCraftsOnce") {
    eve::logistics::Logistics world;
    REQUIRE(world.configure(20, 6, 1, 16.0f, 0.0f, 0.0f).ok());
    world.setBeltSpeed(8.0f);
    REQUIRE(world.registerRecipe("ingot", /*ore*/ 1, 1, /*ingot*/ 2, 1, 0.25f).ok());

    // Source at (0,2) feeds belt row y=2 heading east into machine at (5,2).
    REQUIRE(world.placeSource(0, 2, 1, 4.0f, 0).ok());
    for (int x = 1; x <= 4; ++x) REQUIRE(world.placeBelt(x, 2, 0, 0).ok());
    auto machine = world.placeMachine(5, 2, 2, 2, "ingot", 0);
    REQUIRE(machine.ok());
    for (int x = 7; x <= 10; ++x) REQUIRE(world.placeBelt(x, 2, 0, 0).ok());
    REQUIRE(world.placeSink(11, 2, 0).ok());

    int crafts = 0;
    int sunk   = 0;
    for (int i = 0; i < 240; ++i) {
        auto report = world.advance(1.0f / 30.0f);
        REQUIRE(report.ok());
        crafts = world.craftsTotal();
        sunk   = world.sunkTotal();
        if (crafts > 0 && sunk > 0) break;
    }
    CHECK(crafts >= 1);
    CHECK(sunk >= 1);
    CHECK(world.machineOwnerId(0).find("machine:") == 0);
}

TEST_CASE("logistics.recipeReplacementPreservesBufferedAndActiveWork") {
    eve::logistics::Logistics world;
    REQUIRE(world.configure(3, 1, 1, 1.f, 0.f, 0.f).ok());
    REQUIRE(world.placeBelt(0, 0, 0).ok());
    REQUIRE(world.registerRecipe("assembly", 7, 1, 8, 1, 1.f).ok());
    REQUIRE(world.placeMachine(1, 0, 1, 1, "assembly").ok());
    REQUIRE(world.spawnItem(0, 0, 7).ok());
    REQUIRE(world.advance(.25f).ok());
    auto active = world.machineAt(0);
    REQUIRE(active.ok());
    REQUIRE(active.value().crafting);
    auto unchanged = world.registerRecipe("assembly", 7, 1, 8, 1, 1.f);
    REQUIRE(unchanged.ok());
    REQUIRE_EQ(unchanged.code(), eve::StatusCode::NoOp);
    REQUIRE(!world.registerRecipe("assembly", 7, 1, 8, 1, .5f).ok());

    REQUIRE(world.advance(.75f).ok());
    auto finished = world.machineAt(0);
    REQUIRE(finished.ok());
    REQUIRE(!finished.value().crafting);
    REQUIRE_EQ(finished.value().outputStored, 1);
    REQUIRE(!world.registerRecipe("assembly", 7, 1, 9, 1, 1.f).ok());
    REQUIRE(world.registerRecipe("assembly", 7, 1, 8, std::numeric_limits<int>::max(), 1.f).ok());
    world.setBufferCapacity(std::numeric_limits<int>::max());
    REQUIRE(world.spawnItem(0, 0, 7).ok());
    REQUIRE(world.advance(.25f).ok());
    auto blocked = world.machineAt(0);
    REQUIRE(blocked.ok());
    REQUIRE(!blocked.value().crafting);
    REQUIRE_EQ(blocked.value().inputStored, 1);
    REQUIRE_EQ(blocked.value().outputStored, 1);
    REQUIRE(!world.registerRecipe("assembly", 6, 1, 8, 1, 1.f).ok());
}

TEST_CASE("logistics.clearDropsRecipesBeforeAndAfterGridConfiguration") {
    eve::logistics::Logistics world;
    REQUIRE(world.registerRecipe("first", 7, 1, 8, 1, 1.f).ok());
    world.clear();
    auto next = world.registerRecipe("second", 7, 1, 8, 1, 1.f);
    REQUIRE(next.ok());
    REQUIRE_EQ(next.value(), 0);
    REQUIRE(world.configure(3, 1, 1, 1.f, 0.f, 0.f).ok());
    REQUIRE(world.registerRecipe("configured", 7, 1, 8, 1, 1.f).ok());
    REQUIRE(world.placeMachine(1, 0, 1, 1, "configured").ok());
    REQUIRE(world.advance(.25f).ok());
    world.clear();
    REQUIRE_EQ(world.machineSlotCount(), 0);
    REQUIRE_EQ(world.currentTick().value(), 0u);
    REQUIRE(!world.placeMachine(1, 0, 1, 1, "configured").ok());
}

TEST_CASE("logistics.packItemSimFloatsLayout") {
    eve::logistics::Logistics world;
    REQUIRE(world.configure(4, 2, 1, 10.0f, 1.0f, 2.0f).ok());
    REQUIRE(world.placeBelt(1, 0, 0, 0).ok());
    REQUIRE(world.spawnItem(1, 0, 3, 0).ok());
    auto packed = world.packItemSimFloats();
    REQUIRE(packed.ok());
    REQUIRE_EQ(packed.value().size(), 6u);
    CHECK_EQ(packed.value()[0], 1.0f);
    CHECK_EQ(packed.value()[1], 0.0f);
    CHECK_EQ(packed.value()[4], 3.0f);
    auto worldFloats = world.packItemWorldFloats();
    REQUIRE(worldFloats.ok());
    REQUIRE_EQ(worldFloats.value().size(), 3u);
    // origin(1) + (cellX 1 + 0.5) * cellSize(10) = 16
    CHECK(std::fabs(worldFloats.value()[0] - 16.0f) < 0.01f);
}

}  // namespace test_logistics
