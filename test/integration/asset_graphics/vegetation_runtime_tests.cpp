// clang-format off
/* eve-test-policy:
{
  "schema": "evengine.test-policy",
  "version": 1,
  "role": "tests",
  "default": "module-composition",
  "module": "asset_graphics"
}
*/
// clang-format on

#include "asset/graphics/EvpackVegetationScene.h"
#include "asset/graphics/VegetationInteractionAdapter.h"
#include "graphics/VegetationField.h"
#include "graphics/VegetationRuntime.h"
#include "zeroerr/assert.h"
#include "zeroerr/unittest.h"

TEST_CASE("asset.vegetation.runtime.managerProjectionAndGeometryFailure") {
    eve::graphics::VegetationRuntime runtime;
    REQUIRE(runtime.configure({0, .5f, 0}, {2, 2, 2}, 16, 16).ok());
    auto reference = eve::AssetRef::parse("asset://550e8400-e29b-41d4-a716-446655440000");
    REQUIRE(reference.ok());
    eve::asset_graphics::LoadedVegetationScene                 scene{reference.value()};
    const std::map<std::string, eve::graphics::VegetationMask> masks;
    REQUIRE(
        eve::asset_graphics::syncVegetationInteractions(runtime, scene, masks, {0, .5f, 0}, {2, 2, 2}, 16, 16).ok());
    const auto revision = runtime.field().revision();
    REQUIRE(!eve::asset_graphics::syncVegetationInteractions(runtime, scene, masks, {0, .5f, 0}, {2, 2, 2}, 8, 8).ok());
    REQUIRE(runtime.field().revision() == revision);
}
