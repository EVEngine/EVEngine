// clang-format off
/* eve-test-policy:
{
  "schema": "evengine.test-policy",
  "version": 1,
  "default": "render-offscreen",
  "module": "action",
  "modules": [
    "action",
    "asset_graphics",
    "fluids",
    "gpgpu",
    "graphics",
    "graphics_fog",
    "graphics_raytracing"
  ],
  "origins": [
    "action_prefab_runtime.cpp",
    "asset_graphics_vegetation_scene.cpp",
    "diffuse_light_probe.cpp",
    "fluids.cpp",
    "gpgpu.cpp",
    "graphics_backend_parity.cpp",
    "graphics_display_output.cpp",
    "graphics_fog.cpp",
    "graphics_gbuffer_depth.cpp",
    "graphics_headless.cpp",
    "graphics_map_fog.cpp",
    "graphics_pbr_surface.cpp",
    "graphics_raytracing_alignment.cpp",
    "graphics_skin_palette_render.cpp",
    "graphics_texture_mips.cpp"
  ],
  "cases": {
    "render-window": [
      "graphics.backendParity.firstSceneDrawRealizesDeferredPbrTextures",
      "graphics.raytracing.path_scene.pending_frame_preserves_snapshot",
      "graphics.raytracing.path_scene.runtime_mode",
      "graphics.raytracing.path_scene.runtime_benchmark",
      "graphics.raytracing.path_scene.gallery_showcase"
    ],
    "runtime-lifecycle": [
      "gpgpu.module.create",
      "gpgpu.procgen.transformChainRejectsInvalidLength"
    ],
    "script-binding": [
      "graphics.backendParity.pixelWorldAtlasScriptFactoryTransfersOwnership",
      "graphics_fog.scriptFactoryTransfersOwnership",
      "gpgpu.buffer.readFloat32sReturnsAnArrayToScript",
      "gpgpu.ecsPack.registeredScriptEcsComponentsRoundTrip",
      "gpgpu.ecsPack.scriptEcsComponentsRoundTrip"
    ],
    "script-render": [
      "gpgpu.ecsPack.contiguousRange",
      "gpgpu.ecsPack.errors",
      "gpgpu.ecsPack.roundTrip"
    ]
  }
}
*/
// clang-format on

// Related integration contracts share one translation unit to amortize header parsing.

// Contract section: action prefab runtime
#include "PrivateTestScope.h"
#include "common/GpuTimer.h"
#include "common/Profile.h"
#include "zeroerr/assert.h"

#include <filesystem>
#include <string_view>
#include "PathBesideSource.h"
#include "action/ActionBlockRuntime.h"
#include "action/ActionNotifyRegistry.h"
#include "action/ActionPrefabInstances.h"
#include "action/ActionPreview.h"
#include "common/Capability.h"
#include "filesystem/Filesystem.h"
#include "graphics/Graphics.h"
#include "graphics/RenderSystem3D.h"
#include "model3d/Model3D.h"
#include "scene/loader/SceneLoader.h"
#include "zeroerr/unittest.h"
// action_prefab_runtime.cpp
namespace test_action_prefab_runtime {
namespace {

eve::LogicalId id(std::string_view value) {
    auto parsed = eve::LogicalId::parse(value);
    REQUIRE(parsed.has_value());
    return *parsed;
}

std::size_t renderableCount(bool visibleOnly) {
    if (!ecs::current()->getManager<eve::graphics::Renderable3D>()) return 0;
    std::size_t count = 0;
    auto        view  = ecs::View<eve::graphics::Renderable3D, eve::graphics::Renderable3D::MeshRenderer>();
    for (auto it = view.begin(); it != view.end(); ++it) {
        auto [renderer] = *it;
        if (!visibleOnly || renderer->visible) ++count;
    }
    return count;
}

eve::action::ActionTimelineEvent boundary(eve::action::ActionTimelineEventKind kind, std::string_view item,
                                          eve::Value::Object payload) {
    return {kind,
            id("prefab-track:gameplay"),
            id(item),
            id("gameplay:prefab-spawn"),
            eve::Duration::zero(),
            std::move(payload)};
}

eve::action::ActionActiveBlock active(std::string_view item, eve::Value::Object payload) {
    return {id("prefab-track:gameplay"),
            id(item),
            id("gameplay:prefab-spawn"),
            eve::Duration::zero(),
            eve::Duration::fromNanoseconds(1000000000),
            std::move(payload)};
}

}  // namespace

TEST_CASE("actionPrefabRuntime.spawnsRealRenderablePoolsAndAppliesThreeLifecycles") {
    auto      *filesystem    = eve::filesystem::Filesystem::create();
    const auto testDirectory = std::filesystem::path(eve_test_path::sourceBesideTestDir(__FILE__)).parent_path();
    filesystem->allowMountingForPath(testDirectory.string());
    REQUIRE(filesystem->mount(testDirectory.string(), "", false));
    const std::string prefabUri = "fixtures/model3d/uv-origin.gltf";

    auto *graphics = eve::graphics::Graphics::create();
    graphics->initHeadless(64, 64);
    REQUIRE(eve::model3d::Model3D::create() != nullptr);
    REQUIRE(eve::sceneloader::SceneLoader::create() != nullptr);

    auto registry = eve::action::ActionNotifyRegistry::withBuiltins();
    REQUIRE(registry.ok());
    eve::action::ActionBlockRuntime runtime(registry.value());

    eve::Value::Object         recycledPayload{{"uri", prefabUri},
                                               {"lifecycle", "recycle_on_block_exit"},
                                               {"positionOffset", eve::Value::Array{2.0, 3.0, 4.0}}};
    eve::action::ActionAdvance enter;
    enter.id = eve::action::ActionExecutionId{101};
    enter.timelineEvents.push_back(
        boundary(eve::action::ActionTimelineEventKind::StateEnter, "prefab-item:recycled", recycledPayload));
    enter.activeBlocks.push_back(active("prefab-item:recycled", recycledPayload));
    eve::action::ActionNotifyContext context;
    context.executionId = enter.id;
    REQUIRE(runtime.apply(enter, context).ok());
    CHECK_EQ(renderableCount(true), 1u);
    for (auto [transform, renderer] : ecs::View<eve::graphics::Renderable3D, eve::graphics::Renderable3D::Transform3D,
                                                eve::graphics::Renderable3D::MeshRenderer>()) {
        if (!renderer->visible) continue;
        CHECK_EQ(transform->x, 2.f);
        CHECK_EQ(transform->y, 3.f);
        CHECK_EQ(transform->z, 4.f);
    }
    const auto firstTotal = renderableCount(false);
    REQUIRE_EQ(firstTotal, 1u);

    eve::action::ActionAdvance leave;
    leave.id = enter.id;
    leave.timelineEvents.push_back(
        boundary(eve::action::ActionTimelineEventKind::StateExit, "prefab-item:recycled", recycledPayload));
    REQUIRE(runtime.apply(leave, context).ok());
    CHECK_EQ(renderableCount(true), 0u);

    enter.id            = eve::action::ActionExecutionId{102};
    context.executionId = enter.id;
    REQUIRE(runtime.apply(enter, context).ok());
    CHECK_EQ(renderableCount(true), 1u);
    CHECK_EQ(renderableCount(false), firstTotal);
    leave.id            = enter.id;
    context.executionId = leave.id;
    REQUIRE(runtime.apply(leave, context).ok());

    eve::Value::Object timedPayload{
        {"uri", prefabUri}, {"lifecycle", "custom_duration"}, {"customDurationSeconds", 0.1}};
    eve::action::ActionAdvance timedEnter;
    timedEnter.id = eve::action::ActionExecutionId{103};
    timedEnter.timelineEvents.push_back(
        boundary(eve::action::ActionTimelineEventKind::StateEnter, "prefab-item:timed", timedPayload));
    timedEnter.activeBlocks.push_back(active("prefab-item:timed", timedPayload));
    context.executionId = timedEnter.id;
    REQUIRE(runtime.apply(timedEnter, context).ok());
    CHECK_EQ(renderableCount(true), 1u);
    eve::action::ActionAdvance timedExit;
    timedExit.id           = timedEnter.id;
    timedExit.totalElapsed = eve::Duration::fromNanoseconds(50000000);
    timedExit.timelineEvents.push_back(
        boundary(eve::action::ActionTimelineEventKind::StateExit, "prefab-item:timed", timedPayload));
    REQUIRE(runtime.apply(timedExit, context).ok());
    CHECK_EQ(renderableCount(true), 1u);
    eve::action::ActionAdvance timedMaintenance;
    timedMaintenance.id           = timedEnter.id;
    timedMaintenance.totalElapsed = eve::Duration::fromNanoseconds(200000000);
    REQUIRE(runtime.apply(timedMaintenance, context).ok());
    CHECK_EQ(renderableCount(true), 0u);

    eve::Value::Object         independentPayload{{"uri", prefabUri}, {"lifecycle", "independent"}};
    eve::action::ActionAdvance independentEnter;
    independentEnter.id = eve::action::ActionExecutionId{104};
    independentEnter.timelineEvents.push_back(
        boundary(eve::action::ActionTimelineEventKind::StateEnter, "prefab-item:independent", independentPayload));
    independentEnter.activeBlocks.push_back(active("prefab-item:independent", independentPayload));
    context.executionId = independentEnter.id;
    REQUIRE(runtime.apply(independentEnter, context).ok());
    eve::action::ActionAdvance independentExit;
    independentExit.id = independentEnter.id;
    independentExit.timelineEvents.push_back(
        boundary(eve::action::ActionTimelineEventKind::StateExit, "prefab-item:independent", independentPayload));
    REQUIRE(runtime.apply(independentExit, context).ok());
    CHECK_EQ(renderableCount(true), 1u);
    auto *instances = eve::cap::query<eve::action::IActionPrefabInstances>();
    REQUIRE(instances != nullptr);
    const auto independent = instances->independentInstances();
    REQUIRE_EQ(independent.size(), 1u);
    CHECK_EQ(independent.front().uri, prefabUri);
    REQUIRE(instances->recycleIndependent(independent.front().handle).ok());
    CHECK_EQ(renderableCount(true), 0u);
    auto stale = instances->recycleIndependent(independent.front().handle);
    CHECK(!stale.ok());
    CHECK_EQ(stale.status().code(), eve::StatusCode::NotFound);

    REQUIRE_EQ(eve::cap::listenerCount<eve::action::IActionPreviewSinkProvider>(), 1u);
    auto *previewProvider = eve::cap::listenerAt<eve::action::IActionPreviewSinkProvider>(0);
    REQUIRE(previewProvider != nullptr);
    auto preview = previewProvider->createActionPreviewSink();
    REQUIRE(preview.ok());
    eve::action::ActionPreviewFrame frame;
    eve::Value::Object              previewPayload{{"uri", prefabUri},
                                                   {"lifecycle", "recycle_on_block_exit"},
                                                   {"positionOffset", eve::Value::Array{6.0, 7.0, 8.0}}};
    frame.activeBlocks.push_back(active("prefab-item:preview", previewPayload));
    REQUIRE(preview.value()->prepare(frame).ok());
    CHECK_EQ(renderableCount(true), 0u);
    preview.value()->present(frame);
    CHECK_EQ(renderableCount(true), 1u);
    for (auto [transform, renderer] : ecs::View<eve::graphics::Renderable3D, eve::graphics::Renderable3D::Transform3D,
                                                eve::graphics::Renderable3D::MeshRenderer>()) {
        if (!renderer->visible) continue;
        CHECK_EQ(transform->x, 6.f);
        CHECK_EQ(transform->y, 7.f);
        CHECK_EQ(transform->z, 8.f);
    }

    frame.activeBlocks.front().payload["positionOffset"] = eve::Value::Array{9.0, 10.0, 11.0};
    REQUIRE(preview.value()->prepare(frame).ok());
    CHECK_EQ(renderableCount(true), 1u);
    preview.value()->present(frame);
    CHECK_EQ(renderableCount(true), 1u);
    auto invalidFrame = frame;
    invalidFrame.activeBlocks.front().payload.erase("uri");
    CHECK(!preview.value()->prepare(invalidFrame).ok());
    CHECK_EQ(renderableCount(true), 1u);

    auto timedPreview                                                  = frame;
    timedPreview.activeBlocks.front().payload["lifecycle"]             = "custom_duration";
    timedPreview.activeBlocks.front().payload["customDurationSeconds"] = 0.1;
    timedPreview.activeBlocks.front().localTime                        = eve::Duration::fromNanoseconds(200000000);
    REQUIRE(preview.value()->prepare(timedPreview).ok());
    preview.value()->present(timedPreview);
    CHECK_EQ(renderableCount(true), 0u);
    eve::action::ActionPreviewFrame emptyFrame;
    REQUIRE(preview.value()->prepare(emptyFrame).ok());
    preview.value()->present(emptyFrame);
    CHECK_EQ(renderableCount(true), 0u);
}
}  // namespace test_action_prefab_runtime

// Contract section: asset graphics vegetation scene
#include "PrivateTestScope.h"

#include <cstdio>
#include <fstream>
#include "asset/CanonicalImageCook.h"
#include "asset/Evpack.h"
#include "asset/RuntimeDefinition.h"
#include "asset/graphics/EvpackVegetationScene.h"
#include "asset/graphics/VegetationSceneInstance.h"
#include "asset/graphics/VegetationSceneLiveElements.h"
#include "filesystem/FileData.h"
#include "graphics/Canvas.h"
#include "graphics/Mesh.h"
#include "graphics/Texture.h"
#include "image/Image.h"
#include "image/ImageData.h"
// asset_graphics_vegetation_scene.cpp
namespace test_asset_graphics_vegetation_scene {
using namespace eve;
using namespace eve::asset;
using namespace eve::asset_graphics;

namespace {
AssetRef sceneRef() {
    auto result = AssetRef::parse("asset://550e8400-e29b-41d4-a716-446655440000");
    REQUIRE(result.ok());
    return std::move(result).takeValue();
}

AssetRef sceneTemplateRef() {
    auto result = AssetRef::parse("asset://550e8400-e29b-41d4-a716-446655440002");
    REQUIRE(result.ok());
    return std::move(result).takeValue();
}

AssetRef duplicateSceneRef() {
    auto result = AssetRef::parse("asset://550e8400-e29b-41d4-a716-446655440003");
    REQUIRE(result.ok());
    return std::move(result).takeValue();
}

std::shared_ptr<const Evpack> scenePack(std::string_view definition, bool duplicateManager = false) {
    auto parsed = Value::fromJson(definition);
    REQUIRE(parsed.ok());
    auto encoded = encodeRuntimeDefinition(parsed.value());
    REQUIRE(encoded.ok());
    EvpackBuild build;
    build.packageId = *PersistentId::parse("018f6f22-2490-7ad2-bf58-4f1dbca31040");
    build.buildId   = *PersistentId::parse("018f6f22-2490-7ad2-bf58-4f1dbca31041");
    build.variants  = {{"windows", "x86_64", "vulkan", {}, "spirv-1.6", "high", {}}};
    auto imageRef   = AssetRef::parse("asset://550e8400-e29b-41d4-a716-446655440001");
    REQUIRE(imageRef.ok());
    build.chunks.push_back({sceneRef().id(),
                            "eve.vegetation-scene",
                            SchemaVersion(1),
                            0,
                            EvpackChunkKind::Definition,
                            0,
                            EvpackCodec::None,
                            8,
                            {},
                            std::move(encoded).takeValue()});
    if (duplicateManager) {
        auto duplicateValue = Value::fromJson(definition);
        REQUIRE(duplicateValue.ok());
        auto duplicateDefinition = encodeRuntimeDefinition(duplicateValue.value());
        REQUIRE(duplicateDefinition.ok());
        build.chunks.push_back({duplicateSceneRef().id(),
                                "eve.vegetation-scene",
                                SchemaVersion(1),
                                0,
                                EvpackChunkKind::Definition,
                                0,
                                EvpackCodec::None,
                                8,
                                {},
                                std::move(duplicateDefinition).takeValue()});
    }
    const std::string templateJson =
        R"({"schema":"eve.scene-template","schemaVersion":3,"sourceGuid":"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa","coordinateSystem":"right-handed-x-right-y-up-minus-z-forward","nodes":[{"objectId":"018f6f22-2490-7ad2-bf58-4f1dbca31042","sourceFileId":1,"parentSourceFileId":0,"name":"Vegetation Scene","visible":true,"position":[0,0,0],"rotation":[0,0,0,1],"scale":[1,1,1]}],"renderers":[]})";
    auto templateValue = Value::fromJson(templateJson);
    REQUIRE(templateValue.ok());
    auto templateDefinition = encodeRuntimeDefinition(templateValue.value());
    REQUIRE(templateDefinition.ok());
    build.chunks.push_back({sceneTemplateRef().id(),
                            "eve.scene-template",
                            SchemaVersion(3),
                            0,
                            EvpackChunkKind::Definition,
                            0,
                            EvpackCodec::None,
                            8,
                            {sceneRef().id()},
                            std::move(templateDefinition).takeValue()});
    const std::string imageJson =
        R"({"schema":"eve.image","schemaVersion":3,"width":1,"height":1,"encoding":"rgba8-mips","color":{"transfer":"linear"},"mipCount":1})";
    const std::array<std::uint8_t, 4> pixel{64, 128, 192, 255};
    auto                              cookedImage = cookCanonicalImageRgba8(
        {reinterpret_cast<const std::uint8_t *>(imageJson.data()), imageJson.size()}, pixel, 1024);
    REQUIRE(cookedImage.ok());
    auto imageDefinition = Value::fromJson(std::string_view(
        reinterpret_cast<const char *>(cookedImage.value().definition.data()), cookedImage.value().definition.size()));
    REQUIRE(imageDefinition.ok());
    auto encodedImage = encodeRuntimeDefinition(imageDefinition.value());
    REQUIRE(encodedImage.ok());
    build.chunks.push_back({imageRef.value().id(),
                            "eve.image",
                            SchemaVersion(3),
                            0,
                            EvpackChunkKind::Definition,
                            0,
                            EvpackCodec::None,
                            8,
                            {},
                            std::move(encodedImage).takeValue()});
    build.chunks.push_back({imageRef.value().id(),
                            "eve.image",
                            SchemaVersion(3),
                            0,
                            EvpackChunkKind::Bulk,
                            1,
                            EvpackCodec::None,
                            8,
                            {},
                            std::move(cookedImage).takeValue().bulk});
    auto bytes = buildEvpack(std::move(build));
    REQUIRE(bytes.ok());
    auto result = parseEvpack(bytes.value());
    REQUIRE(result.ok());
    return std::make_shared<const Evpack>(std::move(result).takeValue());
}

constexpr std::string_view validScene = R"json({
  "schema":"eve.vegetation-scene","schemaVersion":1,"sourceGuid":"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
  "control":{"values":[3.25,0.75,0.5,0.4,0.8,0.7,0.6,0.55,0.45,0.35,2,0.25,0.2,3,4,5,6],
    "globalColor":[0.2,0.3,0.4,0.5],"overlayColor":[0.6,0.7,0.8,1],
    "overlayAlbedoGuid":"11111111111111111111111111111111","overlayNormalGuid":"","noiseTextureGuid":""},
  "details":{"layers":[2,3,4],"global":[0.6,0.7,0.8,0.9],"colorMask":[0.1,0.2],
    "overlayMask":[0.3,0.4],"alphaThreshold":0.75,"perspective":[1,2,3],
    "motionHighlight":[2,3,4],"bending":[1.2,11,5],"flutter":[0.3,17,8],"interactionAmplitude":1.5},
  "motion":{"values":[0.8,2,1.1,1.2,1.3,2,1,75],"direction":[0.6,0.8],"noiseTextureGuid":"22222222222222222222222222222222"},
  "volume":{"values":[1.5,20,10,0.25],"colors":[10,1024,512],"extras":[-1,256,256],
    "motion":[20,2048,1024],"vertex":[10,512,512]},
  "elements":[{"sourceFileId":99,"shaderGuid":"8aca4d3e46e8b7b458ec65a9bb11f144","kind":"motion-interaction","channel":2,
    "properties":[{"name":"_MotionPower","type":2,"textureGuid":"","textureAsset":"","vector":[0,0,0,0],"value":0.25}],"enabled":true,"visibility":-1,
    "position":[1,2,3],"rotation":[0,0,0,1],"scale":[4,4,4],"layers":1,"intensity":0.8,
    "value":[1,1,0,1],"seasonal":false,"seasons":[[1,1,1,1],[1,1,1,1],[1,1,1,1],[1,1,1,1]],
    "textureGuid":"33333333333333333333333333333333","textureAsset":"asset://550e8400-e29b-41d4-a716-446655440001","remap":[0,1,0,1,0,0],"blendRgb":2,"blendAlpha":0,
    "directionMode":20,"invertDirection":false,"volumeFade":true,"motionMode":15,"motionPower":0.25}]
})json";
}  // namespace

TEST_CASE("asset.graphics.vegetationSceneLoadsAndProjectsAtomically") {
    auto                        pack = scenePack(validScene);
    EvpackResourceReader        reader(pack);
    EvpackVegetationSceneLoader loader(reader);
    EvpackCapabilities          capabilities{"windows", "x86_64", "vulkan", {}, {"spirv-1.6"}, {"high"}, {}};
    auto                        loaded = loader.load(sceneRef(), capabilities);
    REQUIRE(loaded.ok());
    CHECK_EQ(loaded.value().sourceGuid, std::string("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"));
    auto associated = VegetationSceneAssociationLoader(reader).load(sceneTemplateRef(), capabilities);
    REQUIRE(associated.ok());
    CHECK_EQ(associated.value().scene.sourceGuid, loaded.value().sourceGuid);
    CHECK_EQ(associated.value().manager.asset, sceneRef());
    CHECK_EQ(associated.value().masks.size(), std::size_t(1));
    CHECK_EQ(loaded.value().control.season, 3.25f);
    CHECK_EQ(loaded.value().details.motionLayer, std::uint8_t(4));
    CHECK_EQ(loaded.value().motion.windPower, .8f);
    CHECK_EQ(loaded.value().motion.direction[1], .8f);
    CHECK_EQ(loaded.value().volume.visibility, std::uint32_t(20));
    CHECK_EQ(loaded.value().volume.channels[2].width, std::uint32_t(2048));
    REQUIRE_EQ(loaded.value().elements.size(), std::size_t(1));
    CHECK_EQ(loaded.value().elements.front().kind, std::string("motion-interaction"));
    CHECK_EQ(loaded.value().elements.front().motionPower, .25f);
    CHECK_EQ(loaded.value().elements.front().blendRgb, 2);
    CHECK_EQ(loaded.value().elements.front().blendAlpha, 0);
    REQUIRE_EQ(loaded.value().elements.front().properties.size(), std::size_t(1));
    CHECK_EQ(loaded.value().elements.front().properties.front().name, std::string("_MotionPower"));
    auto masks = loadVegetationSceneElementMasks(reader, loaded.value(), capabilities);
    REQUIRE(masks.ok());
    REQUIRE_EQ(masks.value().size(), std::size_t(1));
    const auto &mask = masks.value().at("33333333333333333333333333333333");
    CHECK_EQ(mask.width, std::uint32_t(1));
    CHECK(std::abs(mask.pixels.front().g - 128.f / 255.f) < 1e-6f);

    VegetationSceneElementPixelInput pixelInput;
    pixelInput.mainSample = {.75f, .25f, .5f, 1.f};
    pixelInput.volumeFade = .5f;
    auto interaction      = evaluateVegetationSceneElementPixel(loaded.value().elements.front(), pixelInput);
    REQUIRE(interaction.ok());
    CHECK(std::abs(interaction.value().value.r - .75f) < 1e-5f);
    CHECK(std::abs(interaction.value().value.g - .25f) < 1e-5f);
    CHECK_EQ(interaction.value().value.b, .25f);
    CHECK(std::abs(interaction.value().value.a - .4f) < 2e-4f);
    CHECK_EQ(interaction.value().colorMask, std::uint8_t(15));

    auto element       = loaded.value().elements.front();
    element.volumeFade = false;
    element.seasonal   = false;
    element.value      = {.5f, .25f, .75f, .8f};
    element.kind       = "color-tint";
    auto tint          = evaluateVegetationSceneElementPixel(element, pixelInput);
    REQUIRE(tint.ok());
    CHECK(std::abs(tint.value().value.r - .375f) < 1e-5f);
    CHECK(std::abs(tint.value().value.g - .0625f) < 1e-5f);
    CHECK(std::abs(tint.value().value.b - .375f) < 1e-5f);
    CHECK(std::abs(tint.value().value.a - .64f) < 2e-4f);

    element.kind = "extras-overlay";
    auto overlay = evaluateVegetationSceneElementPixel(element, pixelInput);
    REQUIRE(overlay.ok());
    CHECK(std::abs(overlay.value().value.b - .375f) < 1e-5f);
    const auto composedOverlay = composeVegetationSceneElementPixel({.1f, .2f, .3f, .4f}, overlay.value());
    CHECK_EQ(composedOverlay.r, .1f);
    CHECK_EQ(composedOverlay.g, .2f);
    CHECK(std::abs(composedOverlay.b - .36f) < 2e-4f);
    CHECK_EQ(composedOverlay.a, .4f);
    element.kind = "motion-wind-power";
    auto wind    = evaluateVegetationSceneElementPixel(element, pixelInput);
    REQUIRE(wind.ok());
    CHECK(std::abs(wind.value().value.b - .375f) < 1e-5f);
    element.kind       = "vertex-size";
    element.blendAlpha = 0;
    auto size          = evaluateVegetationSceneElementPixel(element, pixelInput);
    REQUIRE(size.ok());
    CHECK(std::abs(size.value().value.r - .375f) < 1e-5f);
    CHECK(std::abs(size.value().value.a - .5f) < 2e-4f);
    const auto composedSize = composeVegetationSceneElementPixel({.1f, .2f, .3f, .8f}, size.value());
    CHECK(std::abs(composedSize.a - .4f) < 2e-4f);

    const std::array<std::string_view, 19> executableKinds{"color-effect",
                                                           "color-map",
                                                           "color-noise",
                                                           "color-tint",
                                                           "extras-alpha",
                                                           "extras-emissive",
                                                           "extras-overlay",
                                                           "extras-wetness",
                                                           "motion-advanced",
                                                           "motion-interaction",
                                                           "motion-wind-power",
                                                           "vertex-conform-model",
                                                           "vertex-conform-simple",
                                                           "vertex-conform-terrain",
                                                           "vertex-height-offset",
                                                           "vertex-height",
                                                           "vertex-orientation-model",
                                                           "vertex-orientation-terrain",
                                                           "vertex-size"};
    for (const auto kind : executableKinds) {
        element.kind   = kind;
        auto evaluated = evaluateVegetationSceneElementPixel(element, pixelInput);
        REQUIRE(evaluated.ok());
    }

    graphics::VegetationAtlas baseAtlas;
    baseAtlas.width = baseAtlas.height = 1;
    baseAtlas.center                   = {1.f, 2.f, 3.f};
    baseAtlas.extent                   = {1.f, 1.f, 1.f};
    for (auto &channelPixels : baseAtlas.channels) channelPixels.assign(1, glm::vec4(0.f));
    auto bakedElements = bakeVegetationSceneElements(loaded.value(), masks.value(), baseAtlas);
    REQUIRE(bakedElements.ok());
    CHECK(bakedElements.value().channels[2][0].r > .19f);
    CHECK(bakedElements.value().channels[2][0].r < .21f);
    CHECK(bakedElements.value().channels[2][0].a > .79f);
    CHECK_EQ(bakedElements.value().channels[0][0].r, 0.f);

    auto nativeAtlas = convertVegetationSceneAtlasToNative(bakedElements.value());
    REQUIRE(nativeAtlas.ok());
    CHECK(std::abs(nativeAtlas.value().channels[2][0].x - (bakedElements.value().channels[2][0].x * 2.f - 1.f)) <
          1e-6f);
    CHECK(std::abs(nativeAtlas.value().channels[2][0].y - (bakedElements.value().channels[2][0].y * 2.f - 1.f)) <
          1e-6f);
    for (const auto channel : {0u, 1u, 3u})
        for (glm::length_t component = 0; component < 4; ++component)
            CHECK(nativeAtlas.value().channels[channel][0][component] ==
                  bakedElements.value().channels[channel][0][component]);

    graphics::PbrSurface surface;
    surface.vegetationEmission.enabled = true;
    surface.vegetationEmission.global  = .5f;
    graphics::VegetationMotion motion;
    motion.time    = 12;
    auto projected = projectVegetationScene(surface, motion, loaded.value());
    REQUIRE(projected.ok());
    CHECK_EQ(projected.value().season, 3.25f);
    CHECK_EQ(projected.value().surface.vegetationColor.fieldColor[2], .4f);
    CHECK_EQ(projected.value().surface.vegetationAlpha.global, .7f * .75f);
    CHECK_EQ(projected.value().surface.vegetationEmission.global, .4f);
    CHECK_EQ(projected.value().surface.vegetationMotion.fallback[2], .8f);
    CHECK_EQ(projected.value().surface.vegetationMotion.globalBranch, 1.2f);
    CHECK_EQ(projected.value().surface.vegetationMotion.globalDirection[0], .6f);
    CHECK_EQ(projected.value().motion.time, 12.0);
    CHECK_EQ(projected.value().motion.timeScale, 2.0);
    CHECK_EQ(projected.value().motion.fadeDistance, 75.f);

    auto *gfx = graphics::Graphics::create();
    gfx->initHeadless(16, 16);
    const std::array<std::uint8_t, 4> noisePixel{128, 128, 128, 255};
    auto                             *noise = gfx->newTexture(1, 1, noisePixel.data(), true, true);
    REQUIRE(noise != nullptr);
    VegetationSceneGpuBuild gpuBuild;
    gpuBuild.sourceRevision      = 91;
    gpuBuild.runtime.motionNoise = noise;
    const std::array<std::pair<std::uint32_t, std::uint32_t>, 4> dimensions{{{1, 1}, {2, 1}, {1, 2}, {2, 2}}};
    const std::array<glm::vec4, 4>                               defaults{
                                      {{1.f, 1.f, 1.f, 0.f}, {1.f, 0.f, 0.f, 1.f}, {.5f, .5f, .8f, 0.f}, {0.f, 0.f, 0.f, 1.f}}};
    for (std::size_t channel = 0; channel < gpuBuild.channels.size(); ++channel) {
        for (auto &layer : gpuBuild.channels[channel].baseLayers) {
            layer.width  = dimensions[channel].first;
            layer.height = dimensions[channel].second;
            layer.center = baseAtlas.center;
            layer.extent = baseAtlas.extent;
            layer.pixels.assign(std::size_t(layer.width) * layer.height, defaults[channel]);
        }
    }
    graphics::PbrSurface runtimeSurface;
    runtimeSurface.unlit = true;
    auto gpuRuntime =
        VegetationSceneGpuRuntime::create(*gfx, runtimeSurface, motion, loaded.value(), masks.value(), gpuBuild);
    if (!gpuRuntime) std::fprintf(stderr, "vegetation scene GPU runtime: %s\n", gpuRuntime.error()->message().c_str());
    REQUIRE(gpuRuntime.ok());
    CHECK_EQ(gpuRuntime.value()->sourceRevision(), std::uint64_t(91));
    CHECK(gpuRuntime.value()->surface().vegetationMotion.texture != nullptr);
    CHECK_EQ(gpuRuntime.value()->surface().vegetationMotion.time, 12.0);
    CHECK_EQ(gpuRuntime.value()->surface().vegetationMotion.globalDirection[0], .6f);

    const float         positions[]{-.08f, 0, .5f, .08f, 0, .5f, .08f, .8f, .5f, -.08f, .8f, .5f};
    const float         normals[]{0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1};
    const float         uvs[]{0, 0, 1, 0, 1, 1, 0, 1};
    const std::uint32_t indices[]{0, 2, 1, 0, 3, 2};
    auto               *mesh = gfx->newMeshFromArrays(positions, normals, uvs, 4, indices, 6);
    REQUIRE(mesh != nullptr);
    std::vector<float> deformation;
    for (int vertex = 0; vertex < 4; ++vertex) deformation.insert(deformation.end(), {0, 0, 0, 1, 0, 0, .5f, 1, 1});
    REQUIRE(mesh->adoptVegetationDeformationFactors(std::move(deformation)).ok());
    auto *restCanvas  = gfx->newCanvas(64, 64);
    auto *movedCanvas = gfx->newCanvas(64, 64);
    REQUIRE(restCanvas != nullptr);
    REQUIRE(movedCanvas != nullptr);
    auto draw = [&](graphics::Canvas *canvas, const graphics::PbrSurface &drawSurface) {
        REQUIRE(gfx->setMesh3DPbrSurface(&drawSurface).ok());
        gfx->setMesh3DViewProj(glm::mat4(1));
        gfx->setMesh3DView(glm::mat4(1));
        gfx->begin3DFrameToCanvas(canvas);
        gfx->setMesh3DMaterial(0, 1);
        gfx->setMesh3DSurface(graphics::SurfaceMode::Opaque, graphics::BlendMode::Opaque, true, true, .5f, "cutoff");
        gfx->drawMesh(mesh, glm::mat4(1), nullptr, Color(0, 1, 0, 1));
        REQUIRE(gfx->setMesh3DPbrSurface(nullptr).ok());
        gfx->end3DFrameToCanvas();
    };
    draw(restCanvas, runtimeSurface);
    draw(movedCanvas, gpuRuntime.value()->surface());
    std::unique_ptr<eve::image::ImageData> restImage(restCanvas->newImageData());
    std::unique_ptr<eve::image::ImageData> movedImage(movedCanvas->newImageData());
    REQUIRE(restImage != nullptr);
    REQUIRE(movedImage != nullptr);
    auto centroid = [](const eve::image::ImageData &image) {
        int count = 0, xSum = 0;
        for (int y = 0; y < 64; ++y)
            for (int x = 0; x < 64; ++x)
                if (image.getPixel(x, y).g > .95f) {
                    ++count;
                    xSum += x;
                }
        return std::pair(count, count ? float(xSum) / count : 0.f);
    };
    const auto [restCount, restX]   = centroid(*restImage);
    const auto [movedCount, movedX] = centroid(*movedImage);
    REQUIRE(restCount > 100);
    REQUIRE(movedCount >= 20);
    CHECK(std::abs(movedX - restX) > 2.f);
    const auto framePath = std::filesystem::path(EVENGINE_TEST_BINARY_DIR) / "out/tve-scene-runtime.png";
    std::filesystem::create_directories(framePath.parent_path());
    std::unique_ptr<eve::filesystem::FileData> framePng(
        movedImage->encode(medialoader::FormatHandler::ENCODED_PNG, "tve-scene-runtime.png", false));
    REQUIRE(framePng != nullptr);
    std::ofstream frameOutput(framePath, std::ios::binary);
    frameOutput.write(static_cast<const char *>(framePng->getData()), std::streamsize(framePng->getSize()));
    REQUIRE(frameOutput.good());

    auto *originalMotionTexture = gpuRuntime.value()->surface().vegetationMotion.texture;
    auto  staleBuild            = gpuBuild;
    staleBuild.sourceRevision   = 92;
    auto staleReplacement =
        gpuRuntime.value()->replace(90, runtimeSurface, motion, loaded.value(), masks.value(), staleBuild);
    REQUIRE(!staleReplacement.ok());
    CHECK_EQ(gpuRuntime.value()->sourceRevision(), std::uint64_t(91));
    CHECK_EQ(gpuRuntime.value()->surface().vegetationMotion.texture, originalMotionTexture);

    auto invalidBuild                            = staleBuild;
    invalidBuild.channels[0].baseLayers[0].width = 0;
    auto invalidReplacement =
        gpuRuntime.value()->replace(91, runtimeSurface, motion, loaded.value(), masks.value(), invalidBuild);
    REQUIRE(!invalidReplacement.ok());
    CHECK_EQ(gpuRuntime.value()->sourceRevision(), std::uint64_t(91));
    CHECK_EQ(gpuRuntime.value()->surface().vegetationMotion.texture, originalMotionTexture);

    auto replacement =
        gpuRuntime.value()->replace(91, runtimeSurface, motion, loaded.value(), masks.value(), staleBuild);
    REQUIRE(replacement.ok());
    CHECK_EQ(replacement.value().revision, std::uint64_t(92));
    CHECK_EQ(replacement.value().deferredReleaseCount, std::size_t(0));
    CHECK_EQ(gpuRuntime.value()->sourceRevision(), std::uint64_t(92));
    CHECK(gpuRuntime.value()->surface().vegetationMotion.texture != originalMotionTexture);

    auto liveElements = VegetationSceneLiveElements::create(loaded.value(), 7001);
    REQUIRE(liveElements.ok());
    auto dynamicElement              = loaded.value().elements.front();
    dynamicElement.sourceFileId      = 9001;
    auto registrationBuild           = gpuBuild;
    registrationBuild.sourceRevision = 93;
    auto staleRegistration           = liveElements.value()->registerElement(
        0, 92, dynamicElement, *gpuRuntime.value(), runtimeSurface, motion, masks.value(), registrationBuild);
    REQUIRE(!staleRegistration.ok());
    CHECK_EQ(liveElements.value()->revision(), std::uint64_t(1));
    CHECK_EQ(gpuRuntime.value()->sourceRevision(), std::uint64_t(92));
    auto registration = liveElements.value()->registerElement(1, 92, dynamicElement, *gpuRuntime.value(),
                                                              runtimeSurface, motion, masks.value(), registrationBuild);
    REQUIRE(registration.ok());
    CHECK(registration.value().handle.isValid());
    CHECK_EQ(registration.value().registryRevision, std::uint64_t(2));
    CHECK_EQ(registration.value().gpu.revision, std::uint64_t(93));
    auto registeredScene = liveElements.value()->snapshot();
    REQUIRE(registeredScene.ok());
    CHECK_EQ(registeredScene.value().elements.size(), loaded.value().elements.size() + 1);

    auto withdrawalBuild           = gpuBuild;
    withdrawalBuild.sourceRevision = 94;
    const VegetationSceneElementHandle foreignHandle(7002, registration.value().handle.index(),
                                                     registration.value().handle.generation());
    auto                               foreignWithdrawal = liveElements.value()->withdrawElement(
        2, 93, foreignHandle, *gpuRuntime.value(), runtimeSurface, motion, masks.value(), withdrawalBuild);
    REQUIRE(!foreignWithdrawal.ok());
    CHECK_EQ(gpuRuntime.value()->sourceRevision(), std::uint64_t(93));
    auto withdrawal = liveElements.value()->withdrawElement(2, 93, registration.value().handle, *gpuRuntime.value(),
                                                            runtimeSurface, motion, masks.value(), withdrawalBuild);
    REQUIRE(withdrawal.ok());
    CHECK_EQ(withdrawal.value().registryRevision, std::uint64_t(3));
    CHECK_EQ(withdrawal.value().gpu.revision, std::uint64_t(94));
    auto withdrawnScene = liveElements.value()->snapshot();
    REQUIRE(withdrawnScene.ok());
    CHECK_EQ(withdrawnScene.value().elements.size(), loaded.value().elements.size());
    auto repeatedWithdrawal =
        liveElements.value()->withdrawElement(3, 94, registration.value().handle, *gpuRuntime.value(), runtimeSurface,
                                              motion, masks.value(), withdrawalBuild);
    REQUIRE(!repeatedWithdrawal.ok());
    auto reuseBuild           = gpuBuild;
    reuseBuild.sourceRevision = 95;
    auto reusedRegistration   = liveElements.value()->registerElement(3, 94, dynamicElement, *gpuRuntime.value(),
                                                                      runtimeSurface, motion, masks.value(), reuseBuild);
    REQUIRE(reusedRegistration.ok());
    CHECK_EQ(reusedRegistration.value().handle.index(), registration.value().handle.index());
    CHECK(reusedRegistration.value().handle.generation() != registration.value().handle.generation());
    auto finalWithdrawalBuild           = gpuBuild;
    finalWithdrawalBuild.sourceRevision = 96;
    auto staleGenerationWithdrawal =
        liveElements.value()->withdrawElement(4, 95, registration.value().handle, *gpuRuntime.value(), runtimeSurface,
                                              motion, masks.value(), finalWithdrawalBuild);
    REQUIRE(!staleGenerationWithdrawal.ok());
    auto finalWithdrawal =
        liveElements.value()->withdrawElement(4, 95, reusedRegistration.value().handle, *gpuRuntime.value(),
                                              runtimeSurface, motion, masks.value(), finalWithdrawalBuild);
    REQUIRE(finalWithdrawal.ok());
    CHECK_EQ(gpuRuntime.value()->sourceRevision(), std::uint64_t(96));
    REQUIRE(gpuRuntime.value()->release().ok());
    CHECK(gpuRuntime.value()->surface().vegetationMotion.texture == nullptr);

    auto instanceBuild           = gpuBuild;
    instanceBuild.sourceRevision = 101;
    auto instance = VegetationSceneInstance::create(reader, *gfx, sceneTemplateRef(), capabilities, runtimeSurface,
                                                    motion, instanceBuild, 8001);
    REQUIRE(instance.ok());
    CHECK_EQ(instance.value()->scene().sourceGuid, loaded.value().sourceGuid);
    CHECK(instance.value()->surface().vegetationMotion.texture != nullptr);
    auto instanceRegisterBuild           = gpuBuild;
    instanceRegisterBuild.sourceRevision = 102;
    auto instanceRegistration            = instance.value()->registerElement(1, dynamicElement, instanceRegisterBuild);
    REQUIRE(instanceRegistration.ok());
    auto instanceWithdrawBuild           = gpuBuild;
    instanceWithdrawBuild.sourceRevision = 103;
    auto instanceWithdrawal =
        instance.value()->withdrawElement(2, instanceRegistration.value().handle, instanceWithdrawBuild);
    REQUIRE(instanceWithdrawal.ok());
    REQUIRE(instance.value()->release().ok());
    REQUIRE(gfx->releaseTexture(noise));

    auto invalid = Value::fromJson(validScene);
    REQUIRE(invalid.ok());
    (*invalid.value().getIf<Value::Object>())["future"] = Value(true);
    auto text                                           = invalid.value().toJson();
    REQUIRE(text.ok());
    auto                 invalidPack = scenePack(text.value());
    EvpackResourceReader invalidReader(invalidPack);
    auto                 rejected = EvpackVegetationSceneLoader(invalidReader).load(sceneRef(), capabilities);
    REQUIRE(!rejected.ok());
    CHECK_EQ(rejected.error()->code(), DiagnosticCode::ParseError);

    auto fractional = Value::fromJson(validScene);
    REQUIRE(fractional.ok());
    auto &fractionalVolume = *fractional.value().getIf<Value::Object>()->at("volume").getIf<Value::Object>();
    fractionalVolume["colors"].getIf<Value::Array>()->at(1) = Value(1024.5);
    auto fractionalText                                     = fractional.value().toJson();
    REQUIRE(fractionalText.ok());
    auto                 fractionalPack = scenePack(fractionalText.value());
    EvpackResourceReader fractionalReader(fractionalPack);
    auto fractionalRejected = EvpackVegetationSceneLoader(fractionalReader).load(sceneRef(), capabilities);
    REQUIRE(!fractionalRejected.ok());
    CHECK_EQ(fractionalRejected.error()->code(), DiagnosticCode::InvalidArgument);

    EvpackResourceReader duplicateReader(scenePack(validScene, true));
    auto                 duplicateAssociation =
        VegetationSceneAssociationLoader(duplicateReader).load(sceneTemplateRef(), capabilities);
    REQUIRE(!duplicateAssociation.ok());
    CHECK_EQ(duplicateAssociation.error()->code(), DiagnosticCode::Conflict);
}
}  // namespace test_asset_graphics_vegetation_scene

// Contract section: diffuse light probe
#include "PrivateTestScope.h"

#include <zeroerr/unittest.h>
#include <array>
#include <cmath>
#include <limits>
#include <memory>
#include "common/ECS.h"
#include "common/ProcgenProbeSink.h"
#include "graphics/DiffuseLightProbeRegistry.h"
// diffuse_light_probe.cpp
namespace test_diffuse_light_probe {
using namespace eve;
using namespace eve::graphics;


TEST_CASE("graphics.lightProbe.customProvidedChangesRenderedPixels") {
    auto *gfx = Graphics::create();
    REQUIRE(gfx);
    gfx->initHeadless(96, 96);
    Canvas *canvas = gfx->newCanvas(96, 96);
    REQUIRE(canvas);
    const float    positions[] = {-0.8f, -0.7f, 0.f, 0.8f, -0.7f, 0.f, 0.f, 0.8f, 0.f};
    const float    normals[]   = {0.f, 0.f, 1.f, 0.f, 0.f, 1.f, 0.f, 0.f, 1.f};
    const uint32_t indices[]   = {0, 1, 2, 2, 1, 0};
    Mesh          *mesh        = gfx->newMeshFromArrays(positions, normals, nullptr, 3, indices, 6);
    REQUIRE(mesh);
    auto *camera = Camera3D::createCamera();
    camera->setEye(0.f, 0.f, 3.f);
    camera->setTarget(0.f, 0.f, 0.f);
    camera->setAmbient(0.f, 0.f, 0.f);
    auto *renderable = Renderable3D::create();
    renderable->setMeshLod(0, mesh);
    REQUIRE(renderable->setMeshLodRendererState(0, 0, 1, true, 1, true, 4, 0).ok());

    std::array<unsigned long long, 3> totals{};
    for (int pass = 0; pass < 2; ++pass) {
        REQUIRE(renderable->setCustomLightProbe(pass == 0 ? 1.f : 0.f, 0.f, pass == 0 ? 0.f : 1.f).ok());
        RenderSystem3D::renderToCanvas(*gfx, canvas, camera);
        std::unique_ptr<eve::image::ImageData> pixels(canvas->newImageData());
        REQUIRE(pixels);
        const auto        *data = static_cast<const unsigned char *>(pixels->getData());
        unsigned long long red = 0, blue = 0;
        for (size_t i = 0; i < 96u * 96u * 4u; i += 4) {
            red += data[i];
            blue += data[i + 2];
        }
        if (pass == 0) {
            totals[0] = red;
            totals[1] = blue;
        } else {
            totals[2] = blue;
            CHECK(red < totals[0]);
        }
    }
    CHECK(totals[0] > totals[1] + 1000);
    CHECK(totals[2] > totals[1] + 1000);
    unsigned long long directionalRed[2]{};
    for (int pass = 0; pass < 2; ++pass) {
        REQUIRE(renderable->setCustomLightProbe(0.45f, 0.f, 0.f).ok());
        REQUIRE(renderable->setCustomLightProbeCoefficient(2, pass == 0 ? 0.35f : -0.35f, 0.f, 0.f).ok());
        RenderSystem3D::renderToCanvas(*gfx, canvas, camera);
        std::unique_ptr<eve::image::ImageData> pixels(canvas->newImageData());
        REQUIRE(pixels);
        const auto *data = static_cast<const unsigned char *>(pixels->getData());
        for (size_t i = 0; i < 96u * 96u * 4u; i += 4) directionalRed[pass] += data[i];
    }
    CHECK(directionalRed[0] > directionalRed[1] + 1000);

    ProcgenProbeDesc leftProbe;
    leftProbe.sourcePointId = 10;
    leftProbe.type          = 1;
    leftProbe.x             = -0.55f;
    leftProbe.extentX = leftProbe.extentY = leftProbe.extentZ = 2.f;
    leftProbe.irradianceR                                     = 1.f;
    leftProbe.irradianceG = leftProbe.irradianceB = 0.f;
    ProcgenProbeDesc rightProbe                   = leftProbe;
    rightProbe.sourcePointId                      = 11;
    rightProbe.x                                  = 0.55f;
    rightProbe.irradianceR                        = 0.f;
    rightProbe.irradianceB                        = 1.f;
    DiffuseLightProbeRegistry::instance().replaceBatch("pixel-volume-test", {leftProbe, rightProbe});
    REQUIRE(renderable->setMeshLodRendererState(0, 0, 1, true, 1, true, 2, 0).ok());
    RenderSystem3D::renderToCanvas(*gfx, canvas, camera);
    std::unique_ptr<eve::image::ImageData> volumePixels(canvas->newImageData());
    REQUIRE(volumePixels);
    const auto *volumeData = static_cast<const unsigned char *>(volumePixels->getData());
    long long   halfDominance[2]{};
    for (int y = 0; y < 96; ++y)
        for (int x = 0; x < 96; ++x) {
            const size_t offset = static_cast<size_t>(y * 96 + x) * 4;
            halfDominance[x >= 48] += static_cast<long long>(volumeData[offset]) - volumeData[offset + 2];
        }
    CHECK(std::abs(halfDominance[0]) > 1000);
    CHECK(std::abs(halfDominance[1]) > 1000);
    CHECK(halfDominance[0] * halfDominance[1] < 0);
    DiffuseLightProbeRegistry::instance().removeBatch("pixel-volume-test");
    ecs::DestroyEntity(renderable);
    ecs::DestroyEntity(camera);
}
}  // namespace test_diffuse_light_probe

// Contract section: fluids
#include "PrivateTestScope.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <numeric>
#include <utility>
#include <vector>
#include "fluids/FluidMath.h"
#include "fluids/FluidSdf.h"
#include "fluids/FluidSimulation.h"
#include "fluids/FluidSurfaceBinding.h"
#include "fluids/FluidSurfaceRenderer.h"
#include "fluids/Fluids.h"
#include "fluids/SurfaceDropletSimulation.h"
#include "fluids/SurfaceFluidRenderData.h"
#include "fluids/SurfaceFluidSceneRenderer.h"
#include "fluids/SurfaceWetnessField.h"
#include "fluids/VolumeFluid.h"
#include "fluids/VolumeFluidCodec.h"
#include "fluids/VolumeFluidDiffuse.h"
// fluids.cpp
namespace test_fluids {
// fluids.cpp
using namespace eve::fluids;

namespace {

[[maybe_unused]] bool tryInitHeadlessGfx() {
    auto *gfx = eve::graphics::Graphics::create();
    if (!gfx) return false;
    gfx->initHeadless(320, 240);
    return true;
}


[[maybe_unused]] float distToCenter(const glm::vec3 &p) { return glm::length(p); }

}  // namespace


TEST_CASE("fluids.gpu.surfaceFlow") {
    if (!tryInitHeadlessGfx()) return;
    FluidParams params;
    params.gravity   = glm::vec3(0.f, -9.8f, 0.f);
    params.viscosity = 0.02f;
    FluidSimulator sim(2048, params, true);
    sim.setSdfSphere(0.f, 0.f, 0.f, 1.f, 32);
    sim.spawnDrop(glm::vec3(0.f, 1.5f, 0.f), 0.25f, 200);
    sim.step(1.f / 60.f);

    if (!sim.usingGpu()) return;  // no Vulkan device / no shader compiler — skip

    std::vector<float> dens;
    sim.readDensities(dens);
    REQUIRE(dens.size() == size_t(sim.getParticleCount()));
    for (float d : dens) CHECK(d > 0.f);

    float                  meanY0 = 0.f;
    std::vector<glm::vec3> pos;
    sim.readPositions(pos);
    for (const glm::vec3 &p : pos) meanY0 += p.y;
    meanY0 /= float(pos.size());

    for (int s = 0; s < 120; ++s) sim.step(1.f / 60.f);
    sim.readPositions(pos);

    float meanY1       = 0.f;
    bool  allOnSurface = true;
    float maxP         = 0.f;
    for (const glm::vec3 &p : pos) {
        meanY1 += p.y;
        maxP = std::max(maxP, distToCenter(p));
        if (distToCenter(p) < 1.f - 0.05f) allOnSurface = false;
    }
    meanY1 /= float(pos.size());
    CHECK(meanY1 < meanY0 - 0.05f);
    CHECK(allOnSurface);
    // Particles must stay glued to the SDF; a broken upload would let the
    // projection push them straight off the model (regression guard).
    CHECK(maxP < 3.f);
}

TEST_CASE("fluids.gpu.pbfCohesionClusterRemainsBounded") {
    if (!tryInitHeadlessGfx()) return;
    FluidParams params;
    params.gravity       = glm::vec3(0.f, -9.8f, 0.f);
    params.viscosity     = 0.05f;
    params.cohesion      = 0.5f;
    params.adhesion      = 0.5f;
    params.pbfIterations = 2;
    FluidSimulator sim(1024, params, true);
    sim.setSdfSphere(0.f, 0.f, 0.f, 1.f, 32);
    sim.spawnDrop(glm::vec3(0.f, 1.45f, 0.f), 0.22f, 128);
    sim.step(1.f / 60.f);
    if (!sim.usingGpu()) return;

    auto clusterRadius = [&]() {
        std::vector<glm::vec3> pos;
        sim.readPositions(pos);
        glm::vec3 c(0.f);
        for (const glm::vec3 &p : pos) c += p;
        c /= float(pos.size());
        double sum = 0.0;
        for (const glm::vec3 &p : pos) sum += glm::length(p - c);
        return float(sum / double(pos.size()));
    };

    const float before = clusterRadius();
    for (int s = 0; s < 60; ++s) sim.step(1.f / 60.f);
    const float after = clusterRadius();
    // Gravity, density relaxation and cohesion compete on the curved surface.
    // The GPU contract is bounded retention; CPU coverage above separately proves
    // that cohesion contracts a force-isolated cloud.
    CHECK(after < before * 1.25f);

    std::vector<glm::vec3> pos;
    sim.readPositions(pos);
    bool allOnSurface = true;
    for (const glm::vec3 &p : pos) {
        if (distToCenter(p) < 1.f - 0.06f) allOnSurface = false;
    }
    CHECK(allOnSurface);
}

TEST_CASE("fluids.ssf.gpu.pipeline") {
    if (!tryInitHeadlessGfx()) return;
    FluidSurfaceParams params;
    params.width            = 64;
    params.height           = 64;
    params.eye              = glm::vec3(0.f, 0.f, -3.f);
    params.particleRadius   = 0.08f;
    params.smoothIterations = 0;
    FluidSurfaceRenderer r(params, true);
    r.render(std::vector<glm::vec3>{glm::vec3(0.f)}, 0.08f);
    if (!r.usingGpu()) return;

    const int cx = 32;
    const int cy = 32;
    CHECK(std::fabs(r.depth()[size_t(cy * 64 + cx)] - 3.f) < 0.25f);
    CHECK(r.normals()[size_t(cy * 64 + cx)].z > 0.8f);
    CHECK(r.thickness()[size_t(cy * 64 + cx)] > 0.f);
    CHECK(r.color()[size_t(cy * 64 + cx) * 4u + 3] > 0u);

    r.writePpm("fluid_ssf_gpu.ppm");
    std::ifstream f("fluid_ssf_gpu.ppm", std::ios::binary | std::ios::ate);
    REQUIRE(f.good());
    const long size = long(f.tellg());
    f.close();
    CHECK(size > 100);
    std::remove("fluid_ssf_gpu.ppm");
}

// fluids_foam_surface.cpp
using namespace eve::fluids;


TEST_CASE("fluids.ssf.anisotropicProjectionIsOptionalAndGpuMatchesCpu") {
    auto *graphics = eve::graphics::Graphics::create();
    REQUIRE(graphics != nullptr);
    graphics->initHeadless(64, 64);
    VolumeFluidSettings settings;
    settings.gravity = glm::vec3(0.f);
    settings.spacing = .2f;
    auto created     = VolumeFluid::create(settings);
    REQUIRE(created.ok());
    auto                solver = std::move(created).takeValue();
    VolumeFluidParticle particle;
    particle.position    = {0, 1, 0};
    particle.radii       = {.1f, .4f, .1f};
    particle.orientation = {0, 0, .70710677f, .70710677f};
    REQUIRE(solver->emit(std::span(&particle, 1)).ok());
    FluidSurfaceParams params;
    params.width            = 97;
    params.height           = 97;
    params.eye              = {0, 1, 3};
    params.target           = {0, 1, 0};
    params.smoothIterations = 0;
    auto bounds             = [](const FluidSurfaceRenderer &renderer) {
        int x0 = 97, y0 = 97, x1 = -1, y1 = -1;
        for (int y = 0; y < 97; ++y)
            for (int x = 0; x < 97; ++x)
                if (renderer.color()[(size_t(y) * 97u + size_t(x)) * 4u + 3u]) {
                    x0 = std::min(x0, x);
                    x1 = std::max(x1, x);
                    y0 = std::min(y0, y);
                    y1 = std::max(y1, y);
                }
        return glm::ivec4(x0, y0, x1, y1);
    };
    FluidSurfaceRenderer spherical(params, false);
    spherical.renderVolume(*solver);
    const auto           sphericalBounds = bounds(spherical);
    FluidSurfaceRenderer cpu(params, false);
    REQUIRE(cpu.configureAnisotropy(true).ok());
    cpu.renderVolume(*solver);
    const auto cpuBounds = bounds(cpu);
    REQUIRE(cpuBounds.z - cpuBounds.x > sphericalBounds.z - sphericalBounds.x + 4);
    REQUIRE(cpuBounds.w - cpuBounds.y <= sphericalBounds.w - sphericalBounds.y - 4);

    FluidSurfaceRenderer gpu(params, true);
    REQUIRE(gpu.configureAnisotropy(true).ok());
    REQUIRE(gpu.prepare().ok());
    gpu.renderVolume(*solver);
    REQUIRE(gpu.usingGpu());
    const auto gpuBounds = bounds(gpu);
    REQUIRE(glm::all(glm::lessThanEqual(glm::abs(gpuBounds - cpuBounds), glm::ivec4(1))));
    const size_t center = 48u * 97u + 48u;
    REQUIRE(std::abs(gpu.depth()[center] - cpu.depth()[center]) < 1e-4f);
}


TEST_CASE("fluids.ssf.surfaceDownsampleRunsReducedCpuAndGpuTargets") {
    auto *graphics = eve::graphics::Graphics::create();
    REQUIRE(graphics != nullptr);
    graphics->initHeadless(64, 64);
    FluidSurfaceParams params;
    params.width            = 96;
    params.height           = 96;
    params.eye              = {0, 0, 3};
    params.target           = {0, 0, 0};
    params.smoothIterations = 0;
    const std::vector<glm::vec3> particles{{0, 0, 0}};
    FluidSurfaceRenderer         cpu(params, false);
    REQUIRE(cpu.configureSurfaceDownsample(2).ok());
    REQUIRE(!cpu.configureSurfaceDownsample(5).ok());
    cpu.render(particles, .5f);
    REQUIRE(cpu.color().size() == 96u * 96u * 4u);
    REQUIRE(cpu.depth().size() == 96u * 96u);
    for (int y = 42; y < 54; y += 2)
        for (int x = 42; x < 54; x += 2) {
            const size_t a = size_t(y) * 96u + size_t(x);
            REQUIRE(cpu.depth()[a] == cpu.depth()[a + 1u]);
            REQUIRE(cpu.depth()[a] == cpu.depth()[a + 96u]);
            REQUIRE(std::memcmp(cpu.color().data() + a * 4u, cpu.color().data() + (a + 1u) * 4u, 4u) == 0);
        }
    FluidSurfaceRenderer gpu(params, true);
    REQUIRE(gpu.configureSurfaceDownsample(2).ok());
    gpu.render(particles, .5f);
    REQUIRE(gpu.usingGpu());
    const size_t center = 48u * 96u + 48u;
    REQUIRE(std::abs(gpu.depth()[center] - cpu.depth()[center]) < 2e-5f);
    REQUIRE(glm::length(gpu.normals()[center] - cpu.normals()[center]) < .002f);
}

TEST_CASE("fluids.ssf.thicknessDownsampleIsIndependentBeforeVolumeShading") {
    auto *graphics = eve::graphics::Graphics::create();
    REQUIRE(graphics != nullptr);
    graphics->initHeadless(64, 64);
    VolumeFluidSettings settings;
    settings.gravity = glm::vec3(0.f);
    settings.spacing = .4f;
    auto created     = VolumeFluid::create(settings);
    REQUIRE(created.ok());
    auto                solver = std::move(created).takeValue();
    VolumeFluidParticle particle;
    particle.position = {0, 1, 0};
    particle.color    = {.2f, .6f, .9f, 1.f};
    REQUIRE(solver->emit(std::span(&particle, 1)).ok());
    FluidSurfaceParams params;
    params.width = params.height = 96;
    params.eye                   = {0, 1, 3};
    params.target                = {0, 1, 0};
    params.smoothIterations      = 0;
    FluidSurfaceRenderer cpu(params, false);
    REQUIRE(cpu.configureSurfaceDownsample(2).ok());
    REQUIRE(cpu.configureThicknessDownsample(4).ok());
    REQUIRE(!cpu.configureThicknessDownsample(0).ok());
    cpu.renderVolume(*solver);
    const size_t center = 48u * 96u + 48u;
    REQUIRE(cpu.color()[center * 4u + 3u] > 0u);
    for (int oy = 0; oy < 4; ++oy)
        for (int ox = 0; ox < 4; ++ox)
            REQUIRE(cpu.thickness()[center] == cpu.thickness()[size_t(48 + oy) * 96u + size_t(48 + ox)]);
    REQUIRE(cpu.depth()[center] == cpu.depth()[center + 1u]);

    FluidSurfaceRenderer gpu(params, true);
    REQUIRE(gpu.configureSurfaceDownsample(2).ok());
    REQUIRE(gpu.configureThicknessDownsample(4).ok());
    REQUIRE(gpu.prepare().ok());
    gpu.renderVolume(*solver);
    REQUIRE(gpu.usingGpu());
    REQUIRE(std::abs(gpu.depth()[center] - cpu.depth()[center]) < 2e-5f);
    REQUIRE(std::abs(gpu.thickness()[center] - cpu.thickness()[center]) < 1.f / 256.f + .000001f);
    REQUIRE(std::abs(int(gpu.color()[center * 4u + 3u]) - int(cpu.color()[center * 4u + 3u])) <= 1);
}

// fluids_ssf.cpp
using namespace eve::fluids;

TEST_CASE("fluids.ssf.uniformVolumeColorOnlyGpuPath") {
    auto *graphics = eve::graphics::Graphics::create();
    REQUIRE(graphics != nullptr);
    graphics->initHeadless(64, 64);
    VolumeFluidSettings settings;
    settings.gravity = glm::vec3(0.f);
    auto created     = VolumeFluid::create(settings);
    REQUIRE(created.ok());
    auto                solver = std::move(created).takeValue();
    VolumeFluidParticle particle;
    particle.position = glm::vec3(0.f, 1.f, 0.f);
    particle.color    = glm::vec4(.8f, .1f, .05f, .5f);
    REQUIRE(solver->emit(std::span(&particle, 1)).ok());
    FluidSurfaceParams params;
    params.width            = 64;
    params.height           = 64;
    params.eye              = glm::vec3(0.f, 1.f, 3.f);
    params.target           = glm::vec3(0.f, 1.f, 0.f);
    params.smoothIterations = 0;
    FluidSurfaceRenderer renderer(params, true);
    const auto           depthBefore = renderer.depth();
    renderer.renderVolumeColorOnly(*solver);
    REQUIRE(renderer.usingGpu());
    const size_t middle = (32u * 64u + 32u) * 4u;
    REQUIRE(renderer.color()[middle + 3u] > 0);
    REQUIRE(renderer.color()[middle] > renderer.color()[middle + 1u]);
    REQUIRE(renderer.depth() == depthBefore);
    const auto         colorBefore = renderer.color();
    std::vector<float> sceneDepth(64u * 64u, 1e30f);
    REQUIRE(!renderer.occludeWithSceneDepth(sceneDepth).ok());
    REQUIRE(renderer.color() == colorBefore);
}

TEST_CASE("fluids.ssf.customMaterialUniformColorOnlyRemainsGpuFastPath") {
    auto *graphics = eve::graphics::Graphics::create();
    REQUIRE(graphics != nullptr);
    graphics->initHeadless(64, 64);
    VolumeFluidSettings settings;
    settings.gravity = glm::vec3(0.f);
    auto created     = VolumeFluid::create(settings);
    REQUIRE(created.ok());
    auto                solver = std::move(created).takeValue();
    VolumeFluidParticle particle;
    particle.position = glm::vec3(0.f, 1.f, 0.f);
    particle.color    = glm::vec4(.65f, .2f, .08f, .75f);
    REQUIRE(solver->emit(std::span(&particle, 1)).ok());

    FluidSurfaceParams params;
    params.width = params.height = 64;
    params.eye                   = glm::vec3(0.f, 1.f, 3.f);
    params.target                = glm::vec3(0.f, 1.f, 0.f);
    params.smoothIterations      = 0;
    FluidSurfaceRenderer cpu(params, false), gpu(params, true);
    for (auto *renderer : {&cpu, &gpu}) {
        REQUIRE(renderer->configureSurface(1.f, .2f, .08f, 0).ok());
        REQUIRE(renderer->configureMaterial(true, .35f, .4f, 1.25f, .3f, .7f).ok());
        REQUIRE(renderer->configureColors(glm::vec3(.1f, .2f, .3f), glm::vec3(.2f, .7f, .9f)).ok());
    }

    cpu.renderVolume(*solver);
    const auto depthBefore = gpu.depth();
    gpu.renderVolumeColorOnly(*solver);
    REQUIRE(gpu.usingGpu());
    REQUIRE(gpu.depth() == depthBefore);
    const size_t middle = (32u * 64u + 32u) * 4u;
    for (size_t channel = 0; channel < 4; ++channel)
        CHECK(std::abs(int(cpu.color()[middle + channel]) - int(gpu.color()[middle + channel])) <= 3);
}

TEST_CASE("fluids.ssf.multicolorVolumeColorOnlyRemainsDeviceLocal") {
    auto *graphics = eve::graphics::Graphics::create();
    REQUIRE(graphics != nullptr);
    graphics->initHeadless(64, 64);
    VolumeFluidSettings settings;
    settings.gravity = glm::vec3(0.f);
    auto created     = VolumeFluid::create(settings);
    REQUIRE(created.ok());
    auto                solver = std::move(created).takeValue();
    VolumeFluidParticle particles[2];
    particles[0].position    = glm::vec3(-.025f, 1.f, 0.f);
    particles[0].color       = glm::vec4(.9f, .1f, .05f, .8f);
    particles[0].radii       = glm::vec3(.1f, .25f, .1f);
    particles[0].orientation = glm::vec4(0.f, 0.f, .70710677f, .70710677f);
    particles[1].position    = glm::vec3(.025f, 1.f, 0.f);
    particles[1].color       = glm::vec4(.05f, .2f, .9f, .6f);
    particles[1].radii       = glm::vec3(.1f, .25f, .1f);
    particles[1].orientation = particles[0].orientation;
    REQUIRE(solver->emit(particles).ok());

    FluidSurfaceParams params;
    params.width = params.height = 64;
    params.eye                   = glm::vec3(0.f, 1.f, 3.f);
    params.target                = glm::vec3(0.f, 1.f, 0.f);
    params.smoothIterations      = 0;
    FluidSurfaceRenderer cpu(params, false), gpu(params, true);
    REQUIRE(cpu.configureAnisotropy(true).ok());
    REQUIRE(gpu.configureAnisotropy(true).ok());
    cpu.renderVolume(*solver);
    const auto depthBefore = gpu.depth();
    gpu.renderVolumeColorOnly(*solver);
    REQUIRE(gpu.usingGpu());
    REQUIRE(gpu.depth() == depthBefore);
    const size_t middle = (32u * 64u + 32u) * 4u;
    REQUIRE(gpu.color()[middle + 3u] > 0);
    for (size_t channel = 0; channel < 4; ++channel)
        CHECK(std::abs(int(cpu.color()[middle + channel]) - int(gpu.color()[middle + channel])) <= 4);
}


TEST_CASE("fluids.ssf.depthNormalAndBoundedBlurContracts") {
    auto *graphics = eve::graphics::Graphics::create();
    REQUIRE(graphics != nullptr);
    graphics->initHeadless(64, 64);
    SUB_CASE("fluids.ssf.sphericalDepthAndNormalParity") {
        for (int passes : {0, 1, 2}) {
            FluidSurfaceParams params;
            params.width            = 64;
            params.height           = 64;
            params.eye              = {0, 0, 3};
            params.target           = {0, 0, 0};
            params.smoothIterations = passes;
            FluidSurfaceRenderer         cpu(params, false), gpu(params, true);
            const std::vector<glm::vec3> particles{{0, 0, 0}};
            cpu.render(particles, .6f);
            gpu.render(particles, .6f);
            REQUIRE(gpu.usingGpu());
            const size_t middle = 32 * 64 + 32, left = 32 * 64 + 26, right = 32 * 64 + 38;
            const size_t top = 26 * 64 + 32, bottom = 38 * 64 + 32;
            REQUIRE(cpu.depth()[middle] < 2.42f);
            REQUIRE(cpu.depth()[right] > cpu.depth()[middle] + .06f);
            REQUIRE(gpu.normals()[left].x < -.2f);
            REQUIRE(gpu.normals()[right].x > .2f);
            REQUIRE(gpu.normals()[top].y > .2f);
            REQUIRE(gpu.normals()[bottom].y < -.2f);
            REQUIRE(gpu.normals()[middle].z > .95f);
            for (size_t i = 0; i < cpu.depth().size(); ++i) {
                if (cpu.depth()[i] >= 1e29f) {
                    REQUIRE(gpu.depth()[i] >= 1e29f);
                    continue;
                }
                REQUIRE(std::abs(cpu.depth()[i] - gpu.depth()[i]) < .00002f);
                REQUIRE(glm::length(cpu.normals()[i] - gpu.normals()[i]) < .002f);
                // GPU thickness uses 1/256-unit fixed-point accumulation.
                REQUIRE(std::abs(cpu.thickness()[i] - gpu.thickness()[i]) < 1.f / 256.f + .000001f);
            }
            gpu.render({}, .6f);
            REQUIRE(gpu.depth()[middle] >= 1e29f);
            REQUIRE(glm::length(gpu.normals()[middle]) == 0.f);
            REQUIRE(gpu.thickness()[middle] == 0.f);
            REQUIRE(gpu.color()[middle * 4 + 3] == 0);
        }
    };
    SUB_CASE("fluids.ssf.worldSpaceBlurRadiusUsesExistingBoundedPass") {
        FluidSurfaceParams params;
        params.width = params.height = 64;
        params.eye                   = {0, 0, 3};
        params.target                = {0, 0, 0};
        params.smoothIterations      = 1;
        const std::vector<glm::vec3> particles{{-.18f, 0, 0}, {.18f, 0, -.12f}};
        FluidSurfaceRenderer         unblurred(params, false);
        REQUIRE(unblurred.configureSurfaceBlurRadius(0.f).ok());
        REQUIRE(!unblurred.configureSurfaceBlurRadius(.1001f).ok());
        unblurred.render(particles, .35f);
        auto noPassParams             = params;
        noPassParams.smoothIterations = 0;
        FluidSurfaceRenderer noPass(noPassParams, false);
        noPass.render(particles, .35f);
        REQUIRE(unblurred.depth() == noPass.depth());

        params.smoothIterations = 1;
        FluidSurfaceRenderer cpu(params, false), gpu(params, true);
        REQUIRE(cpu.configureSurfaceBlurRadius(.02f).ok());
        REQUIRE(gpu.configureSurfaceBlurRadius(.02f).ok());
        cpu.render(particles, .35f);
        gpu.render(particles, .35f);
        REQUIRE(gpu.usingGpu());
        for (size_t i = 0; i < cpu.depth().size(); ++i) {
            if (cpu.depth()[i] >= 1e29f || gpu.depth()[i] >= 1e29f) continue;
            REQUIRE(std::abs(cpu.depth()[i] - gpu.depth()[i]) < 1e-4f);
        }
    };
}


TEST_CASE("fluids.ssf.orthographicDepthIndependentCoverageAndGpuParity") {
    auto *graphics = eve::graphics::Graphics::create();
    REQUIRE(graphics != nullptr);
    graphics->initHeadless(64, 64);
    FluidSurfaceParams params;
    params.width            = 64;
    params.height           = 64;
    params.eye              = {0, 0, 3};
    params.target           = {0, 0, 0};
    params.smoothIterations = 0;
    params.orthographic     = true;
    params.orthographicSize = 1.f;
    FluidSurfaceRenderer nearCpu(params, false), farCpu(params, false), gpu(params, true);
    nearCpu.render(std::vector<glm::vec3>{{0, 0, 0}}, .25f);
    farCpu.render(std::vector<glm::vec3>{{0, 0, -1}}, .25f);
    gpu.render(std::vector<glm::vec3>{{0, 0, 0}}, .25f);
    REQUIRE(gpu.usingGpu());

    size_t nearCoverage = 0, farCoverage = 0;
    for (size_t i = 0; i < nearCpu.depth().size(); ++i) {
        nearCoverage += nearCpu.depth()[i] < 1e29f;
        farCoverage += farCpu.depth()[i] < 1e29f;
        if (nearCpu.depth()[i] >= 1e29f) {
            REQUIRE(gpu.depth()[i] >= 1e29f);
            continue;
        }
        REQUIRE(std::abs(nearCpu.depth()[i] - gpu.depth()[i]) < .00002f);
        REQUIRE(glm::length(nearCpu.normals()[i] - gpu.normals()[i]) < .002f);
    }
    CHECK(nearCoverage == farCoverage);
    CHECK(nearCoverage > 150);

    const auto previous = nearCpu.depth();
    REQUIRE(!nearCpu.configureProjection(true, 0.f).ok());
    nearCpu.render(std::vector<glm::vec3>{{0, 0, 0}}, .25f);
    CHECK(nearCpu.depth() == previous);
}


TEST_CASE("fluids.ssf.occlusionDoesNotTiltForegroundNormals") {
    auto *graphics = eve::graphics::Graphics::create();
    REQUIRE(graphics != nullptr);
    graphics->initHeadless(64, 64);
    FluidSurfaceParams params;
    params.width            = 64;
    params.height           = 64;
    params.eye              = {0, 0, 3};
    params.target           = {0, 0, 0};
    params.smoothIterations = 0;
    FluidSurfaceRenderer foreground(params, false), combined(params, true), reference(params, false);
    foreground.render(std::vector<glm::vec3>{{0, 0, 0}}, .6f);
    const std::vector<glm::vec3> particles{{0, 0, 0}, {.9f, 0, -2.f}};
    combined.render(particles, .6f);
    reference.render(particles, .6f);
    REQUIRE(combined.usingGpu());
    unsigned occludedEdges = 0;
    for (size_t i = 0; i < foreground.depth().size(); ++i) {
        if (foreground.depth()[i] >= 1e29f) continue;
        REQUIRE(std::abs(combined.depth()[i] - foreground.depth()[i]) < .00002f);
        REQUIRE(glm::length(combined.normals()[i] - reference.normals()[i]) < .002f);
        const size_t x = i % 64;
        if (x < 63 && foreground.depth()[i + 1] >= 1e29f && combined.depth()[i + 1] < 1e29f) {
            ++occludedEdges;
            REQUIRE(glm::length(combined.normals()[i] - foreground.normals()[i]) < .002f);
        }
    }
    REQUIRE(occludedEdges >= 8);
}

// fluids_surface.cpp
using namespace eve::fluids;
}  // namespace test_fluids

// Contract section: gpgpu
#include "PrivateTestScope.h"

#include <chrono>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <string>
#include "ScriptTest.h"
#include "common/Exception.h"
#include "common/ScriptComponentStore.h"
#include "gpgpu/ComputeShader.h"
#include "gpgpu/EcsGpu.h"
#include "gpgpu/EcsScriptPack.h"
#include "gpgpu/Gpgpu.h"
#include "gpgpu/GpuBuffer.h"
#include "gpgpu/Sequence.h"
#include "gpgpu/ShaderSystem.h"
#include "graphics/AmbientOcclusion.h"
#include "graphics/AntiAliasing.h"
#include "graphics/DrawItem2D.h"
#include "graphics/Font.h"
#include "graphics/GBuffer.h"
#include "graphics/GlobalIllumination.h"
#include "graphics/Light.h"
#include "graphics/Material.h"
#include "graphics/Outline.h"
#include "graphics/Quad.h"
#include "graphics/RenderControl.h"
#include "graphics/ScreenSpaceReflection.h"
#include "graphics/Shader.h"
#include "graphics/Volumetric.h"
#include "procgen/PointCompute.h"
#include "procgen/PointGraph.h"
#include "window/Window.h"
#ifndef EVENGINE_WEBGPU
#include "graphics/vulkan/Graphics.h"
#endif
// gpgpu.cpp
namespace test_gpgpu {
using namespace eve;


using namespace eve::gpgpu;

namespace {

/** Compute tests only need a live Vulkan device; headless init is enough. */
bool tryInitHeadlessGfx() {
    auto *gfx = eve::graphics::Graphics::create();
    if (!gfx) return false;
    gfx->initHeadless(320, 240);
    return true;
}

void setPointComputeFailure(const char *stage) {
#ifdef _WIN32
    _putenv_s("EVENGINE_POINT_COMPUTE_FAIL", stage ? stage : "");
#else
    if (stage)
        setenv("EVENGINE_POINT_COMPUTE_FAIL", stage, 1);
    else
        unsetenv("EVENGINE_POINT_COMPUTE_FAIL");
#endif
}

double medianMilliseconds(std::vector<double> samples) {
    std::sort(samples.begin(), samples.end());
    const size_t middle = samples.size() / 2;
    return samples.size() % 2 ? samples[middle] : (samples[middle - 1] + samples[middle]) * 0.5;
}

const char *kScaleKernel = R"(#version 450
layout(local_size_x = 64) in;
layout(set = 0, binding = 0) buffer Data {
    float values[];
} data;
layout(push_constant) uniform PC {
    float data[32];
} pc;
void main() {
    uint i = gl_GlobalInvocationID.x;
    data.values[i] *= pc.data[0];
}
)";

const char *kScaleKernelWgsl = R"(
struct Data { values: array<f32> };
struct Push { data: array<vec4f, 8> };
@group(0) @binding(0) var<storage, read_write> values: Data;
@group(0) @binding(8) var<uniform> push: Push;
@compute @workgroup_size(64)
fn main(@builtin(global_invocation_id) gid: vec3u) {
    values.values[gid.x] *= push.data[0].x;
}
)";

const char *kMoveKernel = R"(#version 450
layout(local_size_x = 64) in;
layout(set = 0, binding = 0) buffer Pos {
    float data[];
} pos;
layout(set = 0, binding = 1) buffer Vel {
    float data[];
} vel;
layout(push_constant) uniform PC {
    float data[32];
} pc;
void main() {
    uint i = gl_GlobalInvocationID.x;
    uint n = uint(pc.data[1]);
    if (i >= n) return;
    float dt = pc.data[0];
    uint b = i * 2u;
    pos.data[b + 0u] += vel.data[b + 0u] * dt;
    pos.data[b + 1u] += vel.data[b + 1u] * dt;
}
)";

const char *kMoveKernelWgsl = R"(
struct Data { values: array<f32> };
struct Push { data: array<vec4f, 8> };
@group(0) @binding(0) var<storage, read_write> pos: Data;
@group(0) @binding(1) var<storage, read_write> vel: Data;
@group(0) @binding(8) var<uniform> push: Push;
@compute @workgroup_size(64)
fn main(@builtin(global_invocation_id) gid: vec3u) {
    if (gid.x >= u32(push.data[0].y)) { return; }
    let base = gid.x * 2u;
    pos.values[base] += vel.values[base] * push.data[0].x;
    pos.values[base + 1u] += vel.values[base + 1u] * push.data[0].x;
}
)";

const char *kDoubleKernel = R"(#version 450
layout(local_size_x = 64) in;
layout(set = 0, binding = 0) buffer In {
    float a[];
} inBuf;
layout(set = 0, binding = 1) buffer Out {
    float b[];
} outBuf;
void main() {
    uint i = gl_GlobalInvocationID.x;
    outBuf.b[i] = inBuf.a[i] * 2.0;
}
)";

const char *kDoubleKernelWgsl = R"(
struct Data { values: array<f32> };
@group(0) @binding(0) var<storage, read_write> input: Data;
@group(0) @binding(1) var<storage, read_write> output: Data;
@compute @workgroup_size(64)
fn main(@builtin(global_invocation_id) gid: vec3u) {
    output.values[gid.x] = input.values[gid.x] * 2.0;
}
)";

const char *backendKernel(const char *glsl, const char *wgsl) {
    auto *gfx = eve::graphics::Graphics::create();
    return gfx && gfx->getBackendName() == "webgpu" ? wgsl : glsl;
}

class GpuNode : public ecs::Entity {
public:
    ENTITY(GpuNode, ecs::Entity)
    void release() override { ecs::DestroyEntity(this); }

    struct Position {
        float x = 0;
        float y = 0;
    };
    COMPONENT(Position, position)

    struct Velocity {
        float dx = 0;
        float dy = 0;
    };
    COMPONENT(Velocity, velocity)
};

}  // namespace

TEST_CASE("gpgpu.module.create") {
    auto *mod = Gpgpu::create();
    REQUIRE(mod != nullptr);
    CHECK_EQ(mod->getName(), std::string("Gpgpu"));
}

TEST_CASE("gpgpu.graphics.backendName") {
    if (!tryInitHeadlessGfx()) return;
    auto *gfx = eve::graphics::Graphics::create();
    REQUIRE(gfx != nullptr);
    const std::string backend          = gfx->getBackendName();
    const bool        supportedBackend = backend == "vulkan" || backend == "webgpu";
    CHECK(supportedBackend);
}

TEST_CASE("gpgpu.newShaderFromSpvFile.delegatesWhenMissing") {
    if (!tryInitHeadlessGfx()) return;
    auto *mod = Gpgpu::create();
    if (!mod->isAvailable()) return;
    bool threw = false;
    try {
        mod->newShaderFromSpvFile("__eve_missing_compute.spv");
    } catch (...) {
        threw = true;
    }
    CHECK(threw);
}

TEST_CASE("gpgpu.dispatch.scaleFloats") {
    if (!tryInitHeadlessGfx()) return;
    auto *mod = Gpgpu::create();
    REQUIRE(mod->isAvailable());

    const int  count = 128;
    GpuBuffer *buf   = mod->newBuffer(count * int(sizeof(float)), "storage");
    REQUIRE(buf != nullptr);
    CHECK_EQ(buf->getSize(), count * int(sizeof(float)));

    for (int i = 0; i < count; ++i) buf->writeFloat32(i, float(i + 1));

    ComputeShader *shader = nullptr;
    try {
        shader = mod->newShader(backendKernel(kScaleKernel, kScaleKernelWgsl));
    } catch (...) {
        // glslc may be missing in some CI images — skip GPU path.
        return;
    }
    REQUIRE(shader != nullptr);
    shader->bindBuffer(0, buf);
    shader->setFloat(0, 2.f);

    const int groups = (count + 63) / 64;
    mod->dispatch(shader, groups, 1, 1);

    CHECK(std::fabs(buf->readFloat32(0) - 2.f) < 1e-4f);
    CHECK(std::fabs(buf->readFloat32(1) - 4.f) < 1e-4f);
    CHECK(std::fabs(buf->readFloat32(count - 1) - float(count) * 2.f) < 1e-3f);

    delete shader;
    delete buf;
}

TEST_CASE("gpgpu.meshDeformationProvider.runsRealCompute") {
    if (!tryInitHeadlessGfx()) return;
    auto *mod = Gpgpu::create();
    REQUIRE(mod->isAvailable());
    eve::MeshDeformationComputeRequest request;
    request.operation = eve::MeshDeformationComputeOperation::Inflate;
    request.positions = {0.f, 0.f, 0.f, 2.f, 0.f, 0.f};
    request.normals   = {0.f, 1.f, 0.f, 0.f, 1.f, 0.f};
    request.centerX   = 0.f;
    request.centerY   = 0.f;
    request.centerZ   = 0.f;
    request.radius    = 1.f;
    request.strength  = 0.5f;
    request.falloff   = 1.f;
    auto output       = mod->deform(std::move(request));
    REQUIRE(output.ok());
    REQUIRE_EQ(output.value().size(), std::size_t{6});
    CHECK(std::abs(output.value()[1] - 0.5f) < 1e-4f);
    CHECK(std::abs(output.value()[4]) < 1e-4f);
}

TEST_CASE("gpgpu.sequence.dispatchScale") {
    if (!tryInitHeadlessGfx()) return;
    auto *mod = Gpgpu::create();
    REQUIRE(mod->isAvailable());

    const int  count   = 128;
    GpuBuffer *in      = mod->newBuffer(count * int(sizeof(float)), "storage");
    GpuBuffer *out     = mod->newBuffer(count * int(sizeof(float)), "storage");
    GpuBuffer *staging = mod->newBuffer(count * int(sizeof(float)), "staging");
    REQUIRE(in != nullptr);
    REQUIRE(out != nullptr);
    REQUIRE(staging != nullptr);

    ComputeShader *shader = nullptr;
    try {
        shader = mod->newShader(backendKernel(kDoubleKernel, kDoubleKernelWgsl));
    } catch (...) {
        delete in;
        delete out;
        delete staging;
        return;  // no compiler available — skip GPU path
    }
    REQUIRE(shader != nullptr);

    std::vector<float> src;
    src.reserve(count);
    for (int i = 0; i < count; ++i) src.push_back(float(i + 1));

    Sequence *seq = mod->newSequence();
    REQUIRE(seq->isAvailable());
    shader->bindBuffer(0, in);
    shader->bindBuffer(1, out);

    const int groups = (count + 63) / 64;
    seq->begin();
    seq->recordUpload(in, src.data(), uint64_t(count) * sizeof(float));
    seq->recordDispatch(shader, groups, 1, 1);
    seq->recordDownload(out, staging, uint64_t(count) * sizeof(float));
    CHECK(int(seq->submitAsync()) == int(SequenceStatus::Submitted));
    CHECK_EQ(seq->getStatusName(), std::string("submitted"));
    bool rejectedPendingReuse = false;
    try {
        seq->begin();
    } catch (const eve::Exception &) {
        rejectedPendingReuse = true;
    }
    CHECK(rejectedPendingReuse);

    // The same shader may be rebound and submitted by another Sequence while
    // the first is pending; descriptor retirement waits for both submissions.
    Sequence *overlap = mod->newSequence();
    REQUIRE(overlap->isAvailable());
    shader->bindBuffer(0, in);
    shader->bindBuffer(1, in);
    overlap->begin();
    overlap->recordDispatch(shader, groups, 1, 1);
    CHECK(int(overlap->submitAsync()) == int(SequenceStatus::Submitted));
    const SequenceStatus observed = seq->poll();
    const bool pendingOrComplete  = observed == SequenceStatus::Submitted || observed == SequenceStatus::Complete;
    CHECK(pendingOrComplete);
    CHECK(int(seq->wait()) == int(SequenceStatus::Complete));
    CHECK(int(overlap->wait()) == int(SequenceStatus::Complete));
    CHECK_EQ(seq->getStatusName(), std::string("complete"));

    std::vector<float> dst(size_t(count), 0.f);
    staging->downloadBytes(dst.data(), uint64_t(count) * sizeof(float));
    CHECK(std::fabs(dst[0] - 2.f) < 1e-4f);
    CHECK(std::fabs(dst[1] - 4.f) < 1e-4f);
    CHECK(std::fabs(dst[count - 1] - float(count) * 2.f) < 1e-3f);

    delete seq;
    delete overlap;
    delete shader;
    delete in;
    delete out;
    delete staging;
}

TEST_CASE("gpgpu.procgen.transformParity") {
    if (!tryInitHeadlessGfx()) return;
    constexpr int          count = 2048;
    eve::procgen::PointSet input;
    for (int index = 0; index < count; ++index) {
        const int point = input.add(float(index % 64), float(index % 7), float(index / 64));
        input.setNormal(point, 0.25f, 1.f, -0.5f);
        input.setYaw(point, float(index % 360));
        input.setScale(point, 0.5f, 1.5f, 2.f);
        input.setDensity(point, float(index % 10) * 0.1f);
        input.setPointSeed(point, uint32_t(index + 17));
        input.setStringAttribute(point, "asset", "oak");
    }
    const eve::procgen::PointSet expected =
        eve::procgen::transformPointSet(input, 12.f, -3.f, 8.f, 31.f, 1.25f, 0.75f, 2.f);
    eve::procgen::PointSet     actual;
    eve::procgen::PointCompute compute;
    REQUIRE(compute.transform(input, actual, 12.f, -3.f, 8.f, 31.f, 1.25f, 0.75f, 2.f));
    REQUIRE(actual.getCount() == expected.getCount());
    for (int index = 0; index < count; ++index) {
        CHECK(std::fabs(actual.getX(index) - expected.getX(index)) < 0.0001f);
        CHECK(std::fabs(actual.getY(index) - expected.getY(index)) < 0.0001f);
        CHECK(std::fabs(actual.getZ(index) - expected.getZ(index)) < 0.0001f);
        CHECK(std::fabs(actual.getNormalX(index) - expected.getNormalX(index)) < 0.0001f);
        CHECK(std::fabs(actual.getNormalY(index) - expected.getNormalY(index)) < 0.0001f);
        CHECK(std::fabs(actual.getNormalZ(index) - expected.getNormalZ(index)) < 0.0001f);
        CHECK(actual.getPointSeed(index) == input.getPointSeed(index));
        CHECK(actual.getStringAttribute(index, "asset", "") == "oak");
    }

    const eve::procgen::PointSet reusedExpected =
        eve::procgen::transformPointSet(input, -4.f, 6.f, 2.f, -17.f, 0.5f, 2.f, 1.25f);
    eve::procgen::PointSet reusedActual;
    REQUIRE(compute.transform(input, reusedActual, -4.f, 6.f, 2.f, -17.f, 0.5f, 2.f, 1.25f));
    REQUIRE(reusedActual.getCount() == reusedExpected.getCount());
    CHECK(std::fabs(reusedActual.getX(0) - reusedExpected.getX(0)) < 0.0001f);
    CHECK(std::fabs(reusedActual.getZ(count - 1) - reusedExpected.getZ(count - 1)) < 0.0001f);

    const std::vector<eve::procgen::PointCompute::Transform> chain{
        {2.f, 3.f, -1.f, 15.f, 1.2f, 0.8f, 1.1f},
        {-7.f, 0.5f, 4.f, -33.f, 0.75f, 2.f, 0.6f},
        {1.f, -2.f, 8.f, 91.f, 1.5f, 1.25f, 0.9f},
        {0.f, 6.f, -3.f, 5.f, 0.5f, 0.5f, 2.f},
    };
    eve::procgen::PointSet fusedExpected = input;
    for (const auto &operation : chain)
        fusedExpected =
            eve::procgen::transformPointSet(fusedExpected, operation.x, operation.y, operation.z, operation.yaw,
                                            operation.scaleX, operation.scaleY, operation.scaleZ);
    eve::procgen::PointSet fusedActual;
    REQUIRE(compute.transformChain(input, fusedActual, chain));
    REQUIRE(fusedActual.getCount() == fusedExpected.getCount());
    CHECK_EQ(compute.getUploadCount(), uint64_t(3));
    CHECK_EQ(compute.getDispatchCount(), uint64_t(3));
    CHECK_EQ(compute.getReadbackCount(), uint64_t(3));
    CHECK_EQ(compute.getBufferReuseCount(), uint64_t(2));
    CHECK(compute.getPeakBufferBytes() >= uint64_t(count * 11 * int(sizeof(float))));
    CHECK_EQ(compute.getLastFusedTransformCount(), 4);
    for (int index : {0, count / 2, count - 1}) {
        CHECK(std::fabs(fusedActual.getX(index) - fusedExpected.getX(index)) < 0.0002f);
        CHECK(std::fabs(fusedActual.getY(index) - fusedExpected.getY(index)) < 0.0002f);
        CHECK(std::fabs(fusedActual.getZ(index) - fusedExpected.getZ(index)) < 0.0002f);
        CHECK(std::fabs(fusedActual.getNormalX(index) - fusedExpected.getNormalX(index)) < 0.0002f);
        CHECK(std::fabs(fusedActual.getNormalY(index) - fusedExpected.getNormalY(index)) < 0.0002f);
        CHECK(std::fabs(fusedActual.getNormalZ(index) - fusedExpected.getNormalZ(index)) < 0.0002f);
    }
}

TEST_CASE("gpgpu.procgen.transformChainRejectsInvalidLength") {
    eve::procgen::PointSet input;
    input.add(1.f, 2.f, 3.f);
    eve::procgen::PointSet                                   output;
    eve::procgen::PointCompute                               compute;
    const std::vector<eve::procgen::PointCompute::Transform> empty;
    CHECK(!compute.transformChain(input, output, empty));
    CHECK(output.empty());
    CHECK_EQ(compute.getDispatchCount(), uint64_t(0));

    const std::vector<eve::procgen::PointCompute::Transform> oversized(5);
    CHECK(!compute.transformChain(input, output, oversized));
    CHECK(output.empty());
    CHECK_EQ(compute.getDispatchCount(), uint64_t(0));
}

TEST_CASE("gpgpu.procgen.pointGraphCompilesLinearTransformSegment") {
    if (!tryInitHeadlessGfx()) return;
    constexpr int          count = 2048;
    eve::procgen::PointSet input;
    for (int index = 0; index < count; ++index) input.add(float(index), 2.f, -3.f);

    eve::procgen::PointGraph graph;
    REQUIRE(graph.addNode("source", "input"));
    REQUIRE(graph.setNodePoints("source", &input));
    std::string previous = "source";
    for (int index = 0; index < 4; ++index) {
        const std::string id = "move-" + std::to_string(index);
        REQUIRE(graph.addNode(id, "transform"));
        REQUIRE(graph.connect(previous, id));
        REQUIRE(graph.setNodeFloat(id, "x", float(index + 1)));
        previous = id;
    }
    REQUIRE(graph.setComputePolicy("gpu"));
    std::unique_ptr<eve::procgen::PointSet> output(graph.execute(previous));
    REQUIRE(bool(output));
    CHECK_EQ(graph.getComputeUploadCount(), uint64_t(1));
    CHECK_EQ(graph.getComputeDispatchCount(), uint64_t(1));
    CHECK_EQ(graph.getComputeReadbackCount(), uint64_t(1));
    CHECK_EQ(graph.getLastFusedTransformCount(), 4);
    CHECK(std::fabs(output->getX(0) - 10.f) < 0.0001f);

    std::unique_ptr<eve::procgen::PointSet> preview(graph.getNodeOutput("move-1"));
    REQUIRE(bool(preview));
    CHECK(std::fabs(preview->getX(0) - 3.f) < 0.0001f);
    CHECK_EQ(graph.getComputeReadbackCount(), uint64_t(1));

    std::unique_ptr<eve::procgen::PointSet> cached(graph.execute(previous));
    REQUIRE(bool(cached));
    CHECK_EQ(graph.getComputeDispatchCount(), uint64_t(1));
    CHECK(graph.getCacheHitCount() > 0);
}

TEST_CASE("gpgpu.procgen.pointGraphFallsBackAtomicallyAfterForcedGpuFailures") {
    if (!tryInitHeadlessGfx()) return;
    for (const char *stage : {"compile", "allocation", "submit", "readback"}) {
        eve::procgen::PointSet input;
        for (int index = 0; index < 2048; ++index) input.add(float(index), 0.f, 0.f);
        eve::procgen::PointGraph graph;
        REQUIRE(graph.addNode("source", "input"));
        REQUIRE(graph.addNode("first", "transform"));
        REQUIRE(graph.addNode("second", "transform"));
        REQUIRE(graph.connect("source", "first"));
        REQUIRE(graph.connect("first", "second"));
        REQUIRE(graph.setNodePoints("source", &input));
        REQUIRE(graph.setNodeFloat("first", "x", 2.f));
        REQUIRE(graph.setNodeFloat("second", "x", 3.f));
        REQUIRE(graph.setComputePolicy("gpu"));

        setPointComputeFailure(stage);
        std::unique_ptr<eve::procgen::PointSet> output(graph.execute("second"));
        setPointComputeFailure(nullptr);
        REQUIRE(bool(output));
        CHECK_EQ(output->getX(0), 5.f);
        CHECK(graph.getComputeFallbackReason().find("forced") != std::string::npos);
        CHECK_EQ(graph.getComputeUploadCount(), uint64_t(0));
        CHECK_EQ(graph.getComputeDispatchCount(), uint64_t(0));
        CHECK_EQ(graph.getComputeReadbackCount(), uint64_t(0));
        std::unique_ptr<eve::procgen::PointSet> intermediate(graph.getNodeOutput("first"));
        REQUIRE(bool(intermediate));
        CHECK_EQ(intermediate->getX(0), 2.f);
    }
}

TEST_CASE("gpgpu.procgen.millionPointAcceptanceBenchmark") {
    if (!std::getenv("EVENGINE_PCG_MILLION_BENCHMARK") || !tryInitHeadlessGfx()) return;
    constexpr int                                            count = 1000000;
    const std::vector<eve::procgen::PointCompute::Transform> chain{
        {2.f, 3.f, -1.f, 15.f, 1.2f, 0.8f, 1.1f},
        {-7.f, 0.5f, 4.f, -33.f, 0.75f, 2.f, 0.6f},
        {1.f, -2.f, 8.f, 91.f, 1.5f, 1.25f, 0.9f},
        {0.f, 6.f, -3.f, 5.f, 0.5f, 0.5f, 2.f},
    };
    eve::procgen::PointSet input;
    for (int index = 0; index < count; ++index) input.add(float(index % 1000), float(index % 31), float(index / 1000));

    const auto measure = [](auto &&operation) {
        const auto started = std::chrono::steady_clock::now();
        operation();
        return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count();
    };
    auto cpuRun = [&] {
        eve::procgen::PointSet output = input;
        for (const auto &transform : chain)
            output = eve::procgen::transformPointSet(output, transform.x, transform.y, transform.z, transform.yaw,
                                                     transform.scaleX, transform.scaleY, transform.scaleZ);
        REQUIRE(output.getCount() == count);
    };
    eve::procgen::PointGraph fusedGraph;
    REQUIRE(fusedGraph.addNode("source", "input"));
    REQUIRE(fusedGraph.setNodePoints("source", &input));
    std::string previous = "source";
    for (int index = 0; index < 4; ++index) {
        const std::string id        = "move-" + std::to_string(index);
        const auto       &transform = chain[size_t(index)];
        REQUIRE(fusedGraph.addNode(id, "transform"));
        REQUIRE(fusedGraph.connect(previous, id));
        REQUIRE(fusedGraph.setNodeFloat(id, "x", transform.x));
        REQUIRE(fusedGraph.setNodeFloat(id, "y", transform.y));
        REQUIRE(fusedGraph.setNodeFloat(id, "z", transform.z));
        REQUIRE(fusedGraph.setNodeFloat(id, "yaw", transform.yaw));
        REQUIRE(fusedGraph.setNodeFloat(id, "scaleX", transform.scaleX));
        REQUIRE(fusedGraph.setNodeFloat(id, "scaleY", transform.scaleY));
        REQUIRE(fusedGraph.setNodeFloat(id, "scaleZ", transform.scaleZ));
        previous = id;
    }
    REQUIRE(fusedGraph.setComputePolicy("gpu"));
    auto fusedRun = [&] {
        fusedGraph.clearCache();
        std::unique_ptr<eve::procgen::PointSet> output(fusedGraph.execute(previous));
        REQUIRE(bool(output));
        REQUIRE(output->getCount() == count);
    };
    eve::procgen::PointCompute isolatedCompute;
    auto                       isolatedRun = [&] {
        eve::procgen::PointSet current = input;
        for (const auto &transform : chain) {
            eve::procgen::PointSet output;
            REQUIRE(isolatedCompute.transform(current, output, transform.x, transform.y, transform.z, transform.yaw,
                                                                    transform.scaleX, transform.scaleY, transform.scaleZ));
            current = std::move(output);
        }
    };

    for (int warmup = 0; warmup < 5; ++warmup) {
        fusedRun();
        isolatedRun();
    }
    cpuRun();
    std::vector<double> cpu, fused, isolated;
    for (int iteration = 0; iteration < 20; ++iteration) {
        cpu.push_back(measure(cpuRun));
        fused.push_back(measure(fusedRun));
        isolated.push_back(measure(isolatedRun));
    }
    const double cpuMedian      = medianMilliseconds(cpu);
    const double fusedMedian    = medianMilliseconds(fused);
    const double isolatedMedian = medianMilliseconds(isolated);
    CHECK(cpuMedian / fusedMedian >= 2.0);
    CHECK(isolatedMedian / fusedMedian >= 1.5);
    CHECK_EQ(fusedGraph.getComputeUploadCount(), uint64_t(25));
    CHECK_EQ(fusedGraph.getComputeDispatchCount(), uint64_t(25));
    CHECK_EQ(fusedGraph.getComputeReadbackCount(), uint64_t(25));
    CHECK_EQ(isolatedCompute.getUploadCount(), uint64_t(100));
    CHECK_EQ(isolatedCompute.getDispatchCount(), uint64_t(100));
    CHECK_EQ(isolatedCompute.getReadbackCount(), uint64_t(100));
    std::cout << "PCG_BENCHMARK_JSON={\"points\":" << count << ",\"operations\":4,\"samples\":20,"
              << "\"cpuMedianMs\":" << cpuMedian << ",\"fusedGpuMedianMs\":" << fusedMedian
              << ",\"isolatedGpuMedianMs\":" << isolatedMedian << ",\"cpuSpeedup\":" << cpuMedian / fusedMedian
              << ",\"roundTripSpeedup\":" << isolatedMedian / fusedMedian << "}\n";
    CHECK_EQ(fusedGraph.getLastFusedTransformCount(), 4);
}

TEST_CASE("gpgpu.sequence.singleSubmitChainedDispatches") {
    if (!tryInitHeadlessGfx()) return;
    auto *mod = Gpgpu::create();
    REQUIRE(mod->isAvailable());

    const int  count   = 256;
    GpuBuffer *a       = mod->newBuffer(count * int(sizeof(float)), "storage");
    GpuBuffer *b       = mod->newBuffer(count * int(sizeof(float)), "storage");
    GpuBuffer *c       = mod->newBuffer(count * int(sizeof(float)), "storage");
    GpuBuffer *staging = mod->newBuffer(count * int(sizeof(float)), "staging");

    ComputeShader *shader = nullptr;
    try {
        shader = mod->newShader(backendKernel(kDoubleKernel, kDoubleKernelWgsl));
    } catch (...) {
        delete a;
        delete b;
        delete c;
        delete staging;
        return;
    }

    std::vector<float> src(static_cast<size_t>(count));
    for (int i = 0; i < count; ++i) src[size_t(i)] = float(i % 7);

    Sequence *seq = mod->newSequence();
    REQUIRE(seq->isAvailable());
    const int groups = (count + 63) / 64;

    // a -> b -> c in one submission; c[i] must be src[i] * 4.
    seq->begin();
    seq->recordUpload(a, src.data(), uint64_t(count) * sizeof(float));
    shader->bindBuffer(0, a);
    shader->bindBuffer(1, b);
    seq->recordDispatch(shader, groups, 1, 1);
    shader->bindBuffer(0, b);
    shader->bindBuffer(1, c);
    seq->recordDispatch(shader, groups, 1, 1);
    seq->recordDownload(c, staging, uint64_t(count) * sizeof(float));
    seq->submit();

    std::vector<float> dst(size_t(count), 0.f);
    staging->downloadBytes(dst.data(), uint64_t(count) * sizeof(float));
    for (int i = 0; i < count; ++i) CHECK(std::fabs(dst[size_t(i)] - float(i % 7) * 4.f) < 1e-3f);

    // Reuse the same sequence for a second cycle.
    seq->begin();
    seq->recordUpload(a, src.data(), uint64_t(count) * sizeof(float));
    shader->bindBuffer(0, a);
    shader->bindBuffer(1, b);
    seq->recordDispatch(shader, groups, 1, 1);
    seq->recordDownload(b, staging, uint64_t(count) * sizeof(float));
    seq->submit();

    staging->downloadBytes(dst.data(), uint64_t(count) * sizeof(float));
    CHECK(std::fabs(dst[0] - 0.f) < 1e-4f);
    CHECK(std::fabs(dst[count - 1] - float((count - 1) % 7) * 2.f) < 1e-3f);

    delete seq;
    delete shader;
    delete a;
    delete b;
    delete c;
    delete staging;
}

TEST_CASE("gpgpu.shaderSystem.ecsMove") {
    if (!tryInitHeadlessGfx()) return;
    auto *mod = Gpgpu::create();
    REQUIRE(mod->isAvailable());

    ecs::Table       world;
    ecs::ScopedTable guard(world);

    auto *a           = GpuNode::create();
    a->position()->x  = 1.f;
    a->position()->y  = 2.f;
    a->velocity()->dx = 10.f;
    a->velocity()->dy = 20.f;

    auto *b           = GpuNode::create();
    b->position()->x  = 0.f;
    b->position()->y  = 0.f;
    b->velocity()->dx = -5.f;
    b->velocity()->dy = 1.f;

    ShaderSystem sys;
    sys.setGpgpu(mod);
    try {
        sys.setShaderSource(backendKernel(kMoveKernel, kMoveKernelWgsl));
    } catch (...) {
        return;
    }

    EcsGpuWorkspace<GpuNode::Position> posWorkspace;
    EcsGpuWorkspace<GpuNode::Velocity> velWorkspace;
    posWorkspace.reserveEntities(1024);
    const int nPos = packViewComponent<GpuNode, GpuNode::Position>(sys, 0, posWorkspace);
    const int nVel = packViewComponent<GpuNode, GpuNode::Velocity>(sys, 1, velWorkspace);
    REQUIRE_EQ(nPos, nVel);
    REQUIRE_GE(nPos, 2);

    sys.dispatch(nPos, 0.5f);

    unpackViewComponent<GpuNode, GpuNode::Position>(sys, 0, nPos, posWorkspace);
    CHECK_GE(posWorkspace.entityCapacity(), size_t(1024));

    CHECK_EQ(sys.getUploadCount(), uint64_t(2));
    CHECK_EQ(sys.getDispatchCount(), uint64_t(1));
    CHECK_EQ(sys.getDownloadCount(), uint64_t(1));

    CHECK(std::fabs(a->position()->x - 6.f) < 1e-3f);
    CHECK(std::fabs(a->position()->y - 12.f) < 1e-3f);
    CHECK(std::fabs(b->position()->x - (-2.5f)) < 1e-3f);
    CHECK(std::fabs(b->position()->y - 0.5f) < 1e-3f);

    // A downstream system can consume the resident buffers in the same GPU
    // command sequence without an intervening CPU download/upload.
    ShaderSystem consumer;
    consumer.setGpgpu(mod);
    consumer.setShaderSource(backendKernel(kMoveKernel, kMoveKernelWgsl));
    consumer.attachBuffer(0, sys.getBuffer(0));
    consumer.attachBuffer(1, sys.getBuffer(1));
    Sequence *sequence = mod->newSequence();
    REQUIRE(sequence->isAvailable());
    sequence->begin();
    consumer.recordDispatch(sequence, nPos, 0.25f);
    sequence->submit();
    const std::vector<float> resident = consumer.download(0, nPos * 2);
    CHECK(std::fabs(resident[0] - 8.5f) < 1e-3f);
    CHECK(std::fabs(resident[1] - 17.f) < 1e-3f);
    CHECK_EQ(consumer.getUploadCount(), uint64_t(0));
    CHECK_EQ(consumer.getDispatchCount(), uint64_t(1));
    CHECK_EQ(consumer.getDownloadCount(), uint64_t(1));
    delete sequence;

    // Patch only the first typed component record; the second resident record
    // remains untouched and the same staging allocation is reused.
    const int patchedCount = packViewComponentRange<GpuNode, GpuNode::Position>(sys, 0, 0, 1, posWorkspace);
    CHECK_EQ(patchedCount, 1);
    float patched[2] = {};
    sys.downloadRange(0, patched, 2, 0);
    CHECK(std::fabs(patched[0] - 6.f) < 1e-3f);
    CHECK(std::fabs(patched[1] - 12.f) < 1e-3f);

    sys.resetStatistics();
    CHECK_EQ(sys.getUploadCount(), uint64_t(0));
    CHECK_EQ(sys.getDispatchCount(), uint64_t(0));
    CHECK_EQ(sys.getDownloadCount(), uint64_t(0));
}

TEST_CASE("gpgpu.shaderSystem.millionResidentBenchmark") {
    if (!std::getenv("EVENGINE_ECS_MILLION_BENCHMARK") || !tryInitHeadlessGfx()) return;
    constexpr int count   = 1000000;
    constexpr int samples = 10;
    auto         *mod     = Gpgpu::create();
    REQUIRE(mod->isAvailable());

    ShaderSystem sys;
    sys.setGpgpu(mod);
    sys.setShaderSource(backendKernel(kMoveKernel, kMoveKernelWgsl));
    std::vector<float> positions(size_t(count) * 2, 0.f);
    std::vector<float> velocities(size_t(count) * 2, 1.f);
    sys.upload(0, positions);
    sys.upload(1, velocities);

    Sequence *sequence = mod->newSequence();
    REQUIRE(sequence->isAvailable());
    auto runResidentTick = [&] {
        sequence->begin();
        sys.recordDispatch(sequence, count, 0.016f);
        sequence->submit();
    };
    for (int warmup = 0; warmup < 3; ++warmup) runResidentTick();

    std::vector<double> timings;
    timings.reserve(samples);
    for (int sample = 0; sample < samples; ++sample) {
        const auto started = std::chrono::steady_clock::now();
        runResidentTick();
        timings.push_back(
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count());
    }
    std::sort(timings.begin(), timings.end());
    const double             p50    = timings[size_t(samples / 2)];
    const double             p95    = timings[size_t(samples - 1)];
    const std::vector<float> result = sys.download(0, 2);
    CHECK(std::fabs(result[0] - 13.f * 0.016f) < 1e-3f);
    CHECK_EQ(sys.getUploadCount(), uint64_t(2));
    CHECK_EQ(sys.getDownloadCount(), uint64_t(1));
    CHECK_EQ(sys.getDispatchCount(), uint64_t(13));
    std::cout << "ECS_GPU_BENCHMARK_JSON={\"entities\":" << count << ",\"residentTicks\":13,\"samples\":" << samples
              << ",\"p50Ms\":" << p50 << ",\"p95Ms\":" << p95
              << ",\"steadyUploadBytes\":0,\"steadyDownloadBytes\":0}\n";
    delete sequence;
}

TEST_CASE("gpgpu.buffer.bulkFloats") {
    if (!tryInitHeadlessGfx()) return;
    auto *mod = Gpgpu::create();
    REQUIRE(mod->isAvailable());

    std::vector<float> src = {1.f, 2.f, 3.f, 4.f};
    GpuBuffer         *buf = mod->newBuffer(int(src.size() * sizeof(float)), "storage");
    buf->writeFloat32s(src.data(), int(src.size()), 0);
    std::vector<float> dst(src.size(), 0.f);
    buf->readFloat32s(dst.data(), int(dst.size()), 0);
    CHECK_EQ(dst[0], 1.f);
    CHECK_EQ(dst[3], 4.f);
    delete buf;
}

namespace {

// CPU-only GpuBuffer so pack/unpackScriptEntityFloats can be exercised without
// a live Vulkan device.
class TestBuffer : public eve::gpgpu::GpuBuffer {
public:
    std::vector<float> floats;

    explicit TestBuffer(int bytes) : floats(size_t(bytes) / sizeof(float), 0.f) {}

    int                  getSize() const override { return int(floats.size()) * int(sizeof(float)); }
    std::string          getUsage() const override { return "test"; }
    void                 writeData(eve::data::ByteData *, int) override {}
    eve::data::ByteData *readData(int, int) override { return nullptr; }
    void                 writeFloat32(int i, float v) override { floats[size_t(i)] = v; }
    float                readFloat32(int i) override { return floats[size_t(i)]; }
    void                 fillFloat32(float v) override { std::fill(floats.begin(), floats.end(), v); }
    void                 writeFloat32s(const float *data, int count, int startIndex) override {
        for (int i = 0; i < count; ++i) floats[size_t(startIndex + i)] = data[i];
    }
    void readFloat32s(float *out, int count, int startIndex) const override {
        for (int i = 0; i < count; ++i) out[i] = floats[size_t(startIndex + i)];
    }
    void uploadBytes(const void *, uint64_t, uint64_t) override {}
    void downloadBytes(void *, uint64_t, uint64_t) const override {}
};

bool throwsException(const std::function<void()> &fn) {
    try {
        fn();
    } catch (const eve::Exception &) {
        return true;
    }
    return false;
}

float readArrayFloat(ssq::VM &vm, ssq::Object arr, int idx) {
    HSQUIRRELVM     h   = arr.getHandle();
    const SQInteger top = sq_gettop(h);
    sq_pushobject(h, arr.getRaw());
    sq_pushinteger(h, idx);
    SQFloat v = 0.f;
    if (SQ_SUCCEEDED(sq_get(h, -2))) sq_getfloat(h, -1, &v);
    sq_settop(h, top);
    return float(v);
}

}  // namespace

// ---------------------------------------------------------------------------
// 脚本面的批量回读（方案 §10.21 决定：给脚本面加"返回数组"的绑定）。
//
// 不用 GPU：把一个 CPU-only 的 `TestBuffer` 当 `GpuBuffer*` 交给脚本，走的就是绑定生成的
// 那条路（`readFloat32s(count, startIndex) -> array`），而裁剪/越界边界可以逐个钉死。
// ---------------------------------------------------------------------------


class GpuBufferBulkReadFixture : public ScriptTest {
public:
    GpuBufferBulkReadFixture()
        : ScriptTest(R"SQ(
// 模块绑定是**惰性**的：不碰 `eve.Gpgpu` 就不会注册 `GpuBuffer` 类，而原生指针要交给脚本
// 就必须先有这个类（否则 simplesquirrel 退化成裸 userpointer，脚本侧一调方法就报错）。
// 这一行就是"先让 exposer 跑一遍"，不需要真的设备。
gpgpuBindingPoked <- (eve.Gpgpu != null)

values <- null
count <- -1
function readRange(buf, count_, startIndex) {
    values = buf.readFloat32s(count_, startIndex)
    count = values.len()
    return true
}
function rejectsWrongArity(buf) {
    local tooFew = false;
    local tooMany = false;
    try { buf.readFloat32s(2); } catch (error) { tooFew = true; }
    try { buf.readFloat32s(2, 0, 0); } catch (error) { tooMany = true; }
    return tooFew && tooMany;
}
)SQ") {}
};

TEST_CASE_FIXTURE(GpuBufferBulkReadFixture, "gpgpu.buffer.readFloat32sReturnsAnArrayToScript") {
    TestBuffer buffer(4 * int(sizeof(float)));
    for (int i = 0; i < 4; ++i) buffer.writeFloat32(i, float(i + 1));

    // 脚本拿到的是一个真数组：能 .len()，也能按下标取值。
    REQUIRE(vm.callFunc(vm.findFunc("readRange"), vm, static_cast<eve::gpgpu::GpuBuffer *>(&buffer), 4, 0).toBool());
    REQUIRE_EQ(vm.find("count").toInt(), 4);
    CHECK(std::fabs(readArrayFloat(vm, vm.find("values"), 0) - 1.f) < 1e-5f);
    CHECK(std::fabs(readArrayFloat(vm, vm.find("values"), 3) - 4.f) < 1e-5f);

    // 多要 -> 裁剪（脚本侧看得见拿到几个，而不是抛错）。
    REQUIRE(vm.callFunc(vm.findFunc("readRange"), vm, static_cast<eve::gpgpu::GpuBuffer *>(&buffer), 100, 2).toBool());
    REQUIRE_EQ(vm.find("count").toInt(), 2);
    CHECK(std::fabs(readArrayFloat(vm, vm.find("values"), 0) - 3.f) < 1e-5f);

    // 起点在容量之后 -> 空数组。
    REQUIRE(vm.callFunc(vm.findFunc("readRange"), vm, static_cast<eve::gpgpu::GpuBuffer *>(&buffer), 4, 9).toBool());
    REQUIRE_EQ(vm.find("count").toInt(), 0);
    REQUIRE(vm.callFunc(vm.findFunc("rejectsWrongArity"), vm, static_cast<eve::gpgpu::GpuBuffer *>(&buffer)).toBool());
}

class EcsPackFixture : public ScriptTest {
public:
    EcsPackFixture()
        : ScriptTest(R"SQ(
class Vec { x = null; y = null }
class Entity { Vec = null }
function makeEntities() {
    local a = Entity(); a.Vec = Vec(); a.Vec.x = 1.0; a.Vec.y = 2.0
    local b = Entity(); b.Vec = Vec(); b.Vec.x = 3.0; b.Vec.y = 4.0
    return [a, b]
}
function getEntities() { return makeEntities() }
function getFields() { return ["x", "y"] }
function getNoComp() { return [Entity()] }
function getNotInstances() { return [1, 2] }
function getScalar() { return 42 }
function readBack(ents) { return [ents[0].Vec.x, ents[0].Vec.y, ents[1].Vec.x, ents[1].Vec.y] }
)SQ") {}
};

TEST_CASE_FIXTURE(EcsPackFixture, "gpgpu.ecsPack.roundTrip") {
    ssq::Object ents   = vm.callFunc(vm.findFunc("getEntities"), vm);
    ssq::Object fields = vm.callFunc(vm.findFunc("getFields"), vm);
    TestBuffer  buf(4 * int(sizeof(float)));

    CHECK_EQ(packScriptEntityFloats(ents, "Vec", fields, &buf), 2);
    CHECK(std::fabs(buf.floats[0] - 1.f) < 1e-5f);
    CHECK(std::fabs(buf.floats[1] - 2.f) < 1e-5f);
    CHECK(std::fabs(buf.floats[2] - 3.f) < 1e-5f);
    CHECK(std::fabs(buf.floats[3] - 4.f) < 1e-5f);

    // Overwrite the buffer and unpack back into the instances.
    buf.floats = {10.f, 20.f, 30.f, 40.f};
    CHECK_EQ(unpackScriptEntityFloats(ents, "Vec", fields, &buf, 2), 2);
    ssq::Object back = vm.callFunc(vm.findFunc("readBack"), vm, ents);
    CHECK(std::fabs(readArrayFloat(vm, back, 0) - 10.f) < 1e-5f);
    CHECK(std::fabs(readArrayFloat(vm, back, 1) - 20.f) < 1e-5f);
    CHECK(std::fabs(readArrayFloat(vm, back, 2) - 30.f) < 1e-5f);
    CHECK(std::fabs(readArrayFloat(vm, back, 3) - 40.f) < 1e-5f);

    // entityCount caps the unpack; non-array / empty inputs are no-ops.
    CHECK_EQ(unpackScriptEntityFloats(ents, "Vec", fields, &buf, 0), 0);
    CHECK_EQ(unpackScriptEntityFloats(ents, "Vec", fields, &buf, 99), 2);
}

TEST_CASE_FIXTURE(EcsPackFixture, "gpgpu.ecsPack.contiguousRange") {
    ssq::Object ents   = vm.callFunc(vm.findFunc("getEntities"), vm);
    ssq::Object fields = vm.callFunc(vm.findFunc("getFields"), vm);
    TestBuffer  buf(4 * int(sizeof(float)));
    buf.floats = {-1.f, -1.f, -1.f, -1.f};

    CHECK_EQ(packScriptEntityFloatsRange(ents, "Vec", fields, &buf, 1, 1), 1);
    CHECK_EQ(buf.floats[0], -1.f);
    CHECK_EQ(buf.floats[1], -1.f);
    CHECK_EQ(buf.floats[2], 3.f);
    CHECK_EQ(buf.floats[3], 4.f);

    buf.floats[2] = 30.f;
    buf.floats[3] = 40.f;
    CHECK_EQ(unpackScriptEntityFloatsRange(ents, "Vec", fields, &buf, 1, 1), 1);
    ssq::Object back = vm.callFunc(vm.findFunc("readBack"), vm, ents);
    CHECK_EQ(readArrayFloat(vm, back, 0), 1.f);
    CHECK_EQ(readArrayFloat(vm, back, 1), 2.f);
    CHECK_EQ(readArrayFloat(vm, back, 2), 30.f);
    CHECK_EQ(readArrayFloat(vm, back, 3), 40.f);

    CHECK_EQ(packScriptEntityFloatsRange(ents, "Vec", fields, &buf, 9, 2), 0);
    CHECK_EQ(unpackScriptEntityFloatsRange(ents, "Vec", fields, &buf, 9, 2), 0);
}

TEST_CASE_FIXTURE(EcsPackFixture, "gpgpu.ecsPack.errors") {
    ssq::Object ents   = vm.callFunc(vm.findFunc("getEntities"), vm);
    ssq::Object fields = vm.callFunc(vm.findFunc("getFields"), vm);
    TestBuffer  buf(4 * int(sizeof(float)));

    CHECK(throwsException([&] { packScriptEntityFloats(ents, "", fields, &buf); }));
    CHECK(throwsException([&] { packScriptEntityFloats(ents, "Vec", fields, nullptr); }));

    ssq::Object noComp = vm.callFunc(vm.findFunc("getNoComp"), vm);
    CHECK(throwsException([&] { packScriptEntityFloats(noComp, "Missing", fields, &buf); }));
    ssq::Object notInst = vm.callFunc(vm.findFunc("getNotInstances"), vm);
    CHECK(throwsException([&] { packScriptEntityFloats(notInst, "Vec", fields, &buf); }));

    TestBuffer small(2 * int(sizeof(float)));
    CHECK(throwsException([&] { packScriptEntityFloats(ents, "Vec", fields, &small); }));

    ssq::Object scalar = vm.callFunc(vm.findFunc("getScalar"), vm);
    CHECK_EQ(packScriptEntityFloats(scalar, "Vec", fields, &buf), 0);
}

// ---------------------------------------------------------------------------
// Script ECS components (eve.Entity / eve.Component), not plain Squirrel classes.
// ---------------------------------------------------------------------------
//
// `EcsPackFixture` above declares `class Vec` / `class Entity` by hand, so it never touched
// the script ECS the engine actually ships: the case below goes through
// `eve.Entity.create()`, whose component instance lives in `_comps[name]` *and* in the
// declared field slot (`e.pos`). That field slot is what `packScriptEntityFloats` reads, so
// this pins the third interop bridge from plan doc 2.1 -- script component numbers entering
// a GPU buffer -- for the real component objects.

class EcsPackScriptEcsFixture : public ScriptTest {
public:
    EcsPackScriptEcsFixture()
        : ScriptTest(R"SQ(
class Pos extends eve.Component { x = 1.0; y = 2.0 }
class Node extends eve.Entity { pos = Pos }
function makeNodes() {
    local a = Node.create(); a.pos.x = 1.0; a.pos.y = 2.0
    local b = Node.create(); b.pos.x = 3.0; b.pos.y = 4.0
    return [a, b]
}
function getNodes() { return makeNodes() }
function getView() { return eve.view(Node) }
function getFields() { return ["x", "y"] }
function readBack(ents) { return [ents[0].pos.x, ents[0].pos.y, ents[1].pos.x, ents[1].pos.y] }
)SQ") {}
};

TEST_CASE_FIXTURE(EcsPackScriptEcsFixture, "gpgpu.ecsPack.scriptEcsComponentsRoundTrip") {
    ssq::Object ents   = vm.callFunc(vm.findFunc("getNodes"), vm);
    ssq::Object view   = vm.callFunc(vm.findFunc("getView"), vm);
    ssq::Object fields = vm.callFunc(vm.findFunc("getFields"), vm);
    TestBuffer  buf(4 * int(sizeof(float)));

    REQUIRE_EQ(packScriptEntityFloats(ents, "pos", fields, &buf), 2);
    REQUIRE(std::fabs(buf.floats[0] - 1.f) < 1e-5f);
    REQUIRE(std::fabs(buf.floats[1] - 2.f) < 1e-5f);
    REQUIRE(std::fabs(buf.floats[2] - 3.f) < 1e-5f);
    REQUIRE(std::fabs(buf.floats[3] - 4.f) < 1e-5f);

    // The same components packed through eve.view() -- the array the GPU system actually
    // packs -- and in entity-id order, which is what makes the row indices deterministic.
    REQUIRE_EQ(packScriptEntityFloats(view, "pos", fields, &buf), 2);
    REQUIRE(std::fabs(buf.floats[0] - 1.f) < 1e-5f);
    REQUIRE(std::fabs(buf.floats[2] - 3.f) < 1e-5f);

    // Read back into the component instances through the entity field slot.
    buf.floats = {10.f, 20.f, 30.f, 40.f};
    REQUIRE_EQ(unpackScriptEntityFloats(ents, "pos", fields, &buf, 2), 2);
    ssq::Object back = vm.callFunc(vm.findFunc("readBack"), vm, ents);
    REQUIRE(std::fabs(readArrayFloat(vm, back, 0) - 10.f) < 1e-5f);
    REQUIRE(std::fabs(readArrayFloat(vm, back, 1) - 20.f) < 1e-5f);
    REQUIRE(std::fabs(readArrayFloat(vm, back, 2) - 30.f) < 1e-5f);
    REQUIRE(std::fabs(readArrayFloat(vm, back, 3) - 40.f) < 1e-5f);
}

// ---------------------------------------------------------------------------
// 登记过的脚本组件：字段槽位在登记时就被摘掉、数据搬进引擎侧存储（方案文档 §9.64），
// 所以打包这条路必须走 ECS 的归属查询，而不是自己去 `sq_get` 实例槽位——后者对这些组件
// 会一律失败（`sq_get` 用 DONT_FALL_BACK，连 `_get` 都不会兜底）。
// ---------------------------------------------------------------------------

class EcsPackRegisteredScriptEcsFixture : public ScriptTest {
public:
    EcsPackRegisteredScriptEcsFixture()
        : ScriptTest(R"SQ(
class RPos extends eve.Component { x = 1.0; y = 2.0 }
class RNode extends eve.Entity { rpos = RPos }
function makeRegistered() {
    registeredOk <- eve.component("RPos", 1, RPos).ok
    local a = RNode.create(); a.rpos.x = 5.0; a.rpos.y = 6.0
    local b = RNode.create(); b.rpos.x = 7.0; b.rpos.y = 8.0
    idA <- a.getId()
    idB <- b.getId()
    return [a, b]
}
function getRegisteredFields() { return ["x", "y"] }
function readBackRegistered(ents) { return [ents[0].rpos.x, ents[0].rpos.y, ents[1].rpos.x, ents[1].rpos.y] }
)SQ") {}
};

TEST_CASE_FIXTURE(EcsPackRegisteredScriptEcsFixture, "gpgpu.ecsPack.registeredScriptEcsComponentsRoundTrip") {
    ssq::Object ents = vm.callFunc(vm.findFunc("makeRegistered"), vm);
    REQUIRE(vm.find("registeredOk").toBool());

    // 登记过的组件：脚本写 `a.rpos.x = 5.0` 落进的是**引擎侧存储**（不是实例槽位），
    // 打包读的也是同一份数据——这条路就是 `readScriptComponentField` 的意义所在。
    const auto                         idA = static_cast<std::uint64_t>(vm.find("idA").toInt());
    const eve::ScriptComponentStoreKey keyA{idA, "RPos", eve::SchemaVersion(1)};
    const eve::Value                  *stored = eve::findScriptComponentValues(keyA);
    REQUIRE(stored != nullptr);
    REQUIRE_EQ(stored->find("x")->asDouble(), 5.0);

    ssq::Object fields = vm.callFunc(vm.findFunc("getRegisteredFields"), vm);
    TestBuffer  buf(4 * int(sizeof(float)));

    REQUIRE_EQ(packScriptEntityFloats(ents, "rpos", fields, &buf), 2);
    REQUIRE(std::fabs(buf.floats[0] - 5.f) < 1e-5f);
    REQUIRE(std::fabs(buf.floats[1] - 6.f) < 1e-5f);
    REQUIRE(std::fabs(buf.floats[2] - 7.f) < 1e-5f);
    REQUIRE(std::fabs(buf.floats[3] - 8.f) < 1e-5f);

    // 解包写回引擎侧存储，脚本侧从 `_get` 读到的就是新值。
    buf.floats = {50.f, 60.f, 70.f, 80.f};
    REQUIRE_EQ(unpackScriptEntityFloats(ents, "rpos", fields, &buf, 2), 2);
    ssq::Object back = vm.callFunc(vm.findFunc("readBackRegistered"), vm, ents);
    REQUIRE(std::fabs(readArrayFloat(vm, back, 0) - 50.f) < 1e-5f);
    REQUIRE(std::fabs(readArrayFloat(vm, back, 1) - 60.f) < 1e-5f);
    REQUIRE(std::fabs(readArrayFloat(vm, back, 2) - 70.f) < 1e-5f);
    REQUIRE(std::fabs(readArrayFloat(vm, back, 3) - 80.f) < 1e-5f);

    // 解包的结果确实落在引擎侧存储里（原生侧直接读得到，不必问脚本）。
    const eve::Value *afterUnpack = eve::findScriptComponentValues(keyA);
    REQUIRE(afterUnpack != nullptr);
    REQUIRE_EQ(afterUnpack->find("x")->asDouble(), 50.0);
    REQUIRE_EQ(afterUnpack->find("y")->asDouble(), 60.0);
}
}  // namespace test_gpgpu

// Contract section: graphics backend parity
#include "PrivateTestScope.h"

#include <cstddef>
#include <glm/ext/matrix_clip_space.hpp>
#include "GraphicsParitySupport.h"
#include "common/Subscription.h"
#include "graphics/PbrSurface.h"
#include "common/config.h"
#include "graphics/AlphaMask.h"
#include "graphics/ClipSpace.h"
#include "graphics/PrimitiveDrawList.h"
#include "graphics/TextureSampler.h"
#if defined(EVENGINE_WEBGPU)
#include "graphics/webgpu/Graphics.h"
#endif
#include <simplesquirrel/simplesquirrel.hpp>
#include "image/Image.h"
#include "pixelworld/PixelWorld.h"
#include "pixelworld/graphics/PixelWorldGraphics.h"
// graphics_backend_parity.cpp
namespace test_graphics_backend_parity {
using namespace eve::graphics;

using namespace eve::graphics::parity_test;


TEST_CASE("graphics.backendParity.shortTextureUpdateAndAlphaBlend") {
    Graphics *gfx = headlessGraphics();
    REQUIRE(gfx != nullptr);
    const std::string backend = gfx->getBackendName();
    REQUIRE(backend == expectedBackendName());

    const uint8_t red[4]   = {255, 0, 0, 255};
    const uint8_t green[4] = {0, 255, 0, 255};
    Texture      *texture  = gfx->newTexture(1, 1, red);
    REQUIRE(texture != nullptr);
    Texture *stable = texture;
    REQUIRE(gfx->updateTexture(texture, 1, 1, green));
    REQUIRE(texture == stable);
    // Short image/descriptor reuse contract; the 400-update pool-pressure workload lives in benchmark.
    for (int frame = 0; frame < 4; ++frame) REQUIRE(gfx->updateTexture(texture, 1, 1, (frame & 1) ? red : green));
    REQUIRE(!gfx->updateTexture(texture, 2, 1, green));
    REQUIRE(gfx->updateTextureRegion(texture, 0, 0, 1, 1, red).ok());
    CHECK(!gfx->updateTextureRegion(texture, 1, 0, 1, 1, red).ok());
    CHECK(!gfx->updateTextureRegion(texture, 0, 0, 1, 1, std::span<const uint8_t>(red, 3)).ok());
    const TextureRegionUpload rejectedBatch[] = {
        {0, 0, 1, 1, green, 0},
        {1, 0, 1, 1, green, 0},
    };
    CHECK(!gfx->updateTextureRegions(texture, rejectedBatch).ok());

    Canvas *canvas = gfx->newCanvas(64, 64);
    REQUIRE(canvas != nullptr);
    gfx->setCanvas(canvas);
    gfx->clear(Color(0.f, 0.f, 1.f, 1.f), std::nullopt, std::nullopt);
    gfx->drawTexturedRect(texture, 8.f, 8.f, 24.f, 24.f, Color(1.f));
    gfx->drawSolidRect(32.f, 8.f, 24.f, 24.f, Color(1.f, 0.f, 0.f, 0.5f), BlendMode::Alpha);
    gfx->setCanvas();

    std::unique_ptr<eve::image::ImageData> image(canvas->newImageData());
    REQUIRE(image.get() != nullptr);
    const uint8_t *background = pixel(*image, 2, 2);
    REQUIRE(background[0] < 8);
    REQUIRE(background[1] < 8);
    REQUIRE(background[2] > 247);

    const uint8_t *updated = pixel(*image, 16, 16);
    REQUIRE(updated[0] > 247);
    REQUIRE(updated[1] < 8);
    REQUIRE(updated[2] < 8);

    const uint8_t *blended    = pixel(*image, 40, 16);
    const bool     redBlended = blended[0] >= 126 && blended[0] <= 129;
    REQUIRE(redBlended);
    REQUIRE(blended[1] < 8);
    const bool blueBlended = blended[2] >= 126 && blended[2] <= 129;
    REQUIRE(blueBlended);
    writeParityArtifact(*image, "texture_update_alpha_blend", backend);
}

TEST_CASE("graphics.backendParity.pixelWorldCrossChunkIncrementalAtlas") {
    Graphics *gfx = headlessGraphics();
    REQUIRE(gfx != nullptr);

    eve::pixelworld::PixelWorld world(4242);
    // Cover four visible chunks and extra off-viewport chunks; scale pressure is benchmark-only.
    REQUIRE(world.paintCircleChecked(64, 64, 91, "stone").ok());
    eve::pixelworld_graphics::PixelWorldAtlasRenderer renderer(0, 0, 128, 128);
    REQUIRE(renderer.sync(&world, gfx) == 4);
    REQUIRE(renderer.texture() != nullptr);
    REQUIRE(renderer.texture()->width == 128);
    REQUIRE(renderer.texture()->height == 128);
    REQUIRE(renderer.uploadCount() == 1);
    REQUIRE(renderer.totalUploadedChunks() == 4);
    REQUIRE(renderer.renderedRevision() == world.revision());

    world.setMaterial(1, 1, "sand");
    world.setMaterial(126, 126, "water");
    REQUIRE(renderer.sync(&world, gfx) == 2);
    REQUIRE(renderer.uploadCount() == 2);
    REQUIRE(renderer.totalUploadedChunks() == 6);
    REQUIRE(renderer.renderedRevision() == world.revision());

    world.clear();
    world.setMaterial(4, 4, "fire");
    REQUIRE(renderer.sync(&world, gfx) == 1);
    REQUIRE(renderer.uploadCount() == 3);
    REQUIRE(renderer.renderedRevision() == world.revision());

    eve::pixelworld::PixelWorld other(7);
    other.setMaterial(70, 4, "stone");
    REQUIRE(other.revision() == world.revision());
    REQUIRE(renderer.sync(&other, gfx) == 1);
    REQUIRE(renderer.uploadCount() == 4);
    REQUIRE(renderer.renderedRevision() == other.revision());

    other.clear();
    REQUIRE(renderer.sync(&other, gfx) == 0);
    REQUIRE(renderer.uploadCount() == 5);
}

TEST_CASE("graphics.backendParity.pixelWorldAtlasFollowsWorldIdentityAndEpoch") {
    Graphics *gfx = headlessGraphics();
    REQUIRE(gfx != nullptr);
    eve::pixelworld::PixelWorld first(4242), second(4242);
    first.setMaterial(1, 1, "stone");
    second.setMaterial(2, 2, "sand");
    REQUIRE(first.revision() == second.revision());

    eve::pixelworld_graphics::PixelWorldAtlasRenderer atlas(0, 0, 64, 64);
    REQUIRE(atlas.sync(&first, gfx) == 1);
    REQUIRE(atlas.sync(&second, gfx) == 1);
    CHECK_EQ(atlas.uploadCount(), std::uint64_t(2));

    const auto previousRevision = second.revision();
    second.clear();
    second.setMaterial(3, 3, "water");
    REQUIRE(second.revision() == previousRevision);
    REQUIRE(atlas.sync(&second, gfx) == 1);
    CHECK_EQ(atlas.uploadCount(), std::uint64_t(3));
}

TEST_CASE("graphics.backendParity.pixelWorldAtlasRebindsAndSurvivesBackendRetirement") {
#if defined(EVENGINE_WEBGPU)
    using Backend = eve::graphics::webgpu::Graphics;
#else
    using Backend = eve::graphics::vulkan::Graphics;
#endif
    eve::pixelworld::PixelWorld world(4242);
    world.setMaterial(1, 1, "stone");
    auto atlas  = std::make_unique<eve::pixelworld_graphics::PixelWorldAtlasRenderer>(0, 0, 64, 64);
    auto first  = std::make_unique<Backend>();
    auto second = std::make_unique<Backend>();
    first->initHeadless(16, 16);
    second->initHeadless(16, 16);
    REQUIRE_EQ(atlas->sync(&world, first.get()), 1);
    REQUIRE_EQ(atlas->sync(&world, second.get()), 0);
    REQUIRE_EQ(atlas->uploadCount(), std::uint64_t{2});
    auto *secondTexture = atlas->texture();
    REQUIRE(secondTexture != nullptr);
    REQUIRE(secondTexture->getSampler() == TextureSampler::nearest());

    bool rejected = false;
    auto retiring = first->onResourcesRetiring([&, backend = first.get()] {
        try {
            atlas->sync(&world, backend);
        } catch (const eve::Exception &) {
            rejected = true;
        }
    });
    REQUIRE(retiring.ok());
    auto observeRetirement = std::move(retiring).takeValue();
    first.reset();
    observeRetirement.dispose();
    REQUIRE(rejected);
    REQUIRE(atlas->texture() == secondTexture);
    REQUIRE_EQ(atlas->uploadCount(), std::uint64_t{2});
    REQUIRE_EQ(atlas->renderedRevision(), world.revision());

    second.reset();
    REQUIRE(atlas->texture() == nullptr);
    Backend replacement;
    replacement.initHeadless(16, 16);
    REQUIRE_EQ(atlas->sync(&world, &replacement), 0);
    REQUIRE(atlas->texture() != nullptr);
    REQUIRE_EQ(atlas->uploadCount(), std::uint64_t{3});
    atlas.reset();
}

TEST_CASE("graphics.backendParity.pixelWorldAtlasScriptFactoryTransfersOwnership") {
    ssq::VM vm(1024, ssq::Libs::ALL);
    eve::ModuleManager::expose(vm);
    vm.run(vm.compileSource(R"(
        atlasRenderer <- eve.PixelWorldGraphics().newRenderer(0, 0, 16, 16);
        if (atlasRenderer.getWidth() != 16) throw "wrong atlas width";
    )"));
    auto renderer = vm.find("atlasRenderer");
    auto raw      = renderer.getHandle();
    sq_pushobject(raw, renderer.getRaw());
    const auto releaseHook = sq_getreleasehook(raw, -1);
    sq_pop(raw, 1);
    REQUIRE(releaseHook != nullptr);
}

TEST_CASE("graphics.backendParity.canvasReadPixelsTransfersSnapshotOwnership") {
#if defined(EVENGINE_WEBGPU)
    using Backend = eve::graphics::webgpu::Graphics;
#else
    using Backend = eve::graphics::vulkan::Graphics;
#endif
    auto gfx = std::make_unique<Backend>();
    gfx->initHeadless(16, 16);
    auto *canvas = gfx->newCanvas(4, 4);
    REQUIRE(canvas != nullptr);
    gfx->setCanvas(canvas);
    gfx->clear(Color(0.f, 0.f, 0.f, 1.f), std::nullopt, std::nullopt);
    gfx->drawSolidRect(0.f, 0.f, 4.f, 4.f, Color(1.f, 0.f, 0.f, 1.f), BlendMode::Opaque);
    gfx->setCanvas(nullptr);

    ssq::VM vm(1024, ssq::Libs::ALL);
    eve::ModuleManager::expose(vm);
    auto eveTable = vm.find("eve").toTable();
    eve::graphics::Graphics::expose(eveTable);
    eve::image::Image::expose(eveTable);
    vm.set("sourceCanvas", canvas);
    vm.run(vm.compileSource(R"(
        local result = sourceCanvas.readPixels();
        if (!result.ok || !result.hasValue || result.ownership != "script-owned") throw "missing owned result";
        canvasSnapshot <- result.value;
        canvasSnapshotRed <- canvasSnapshot.getPixelR(1, 1);
        if (canvasSnapshot.getWidth() != 4 || canvasSnapshotRed < 0.99) throw "unexpected rendered snapshot";
        sourceCanvas = null;
    )"));
    static thread_local int           releases     = 0;
    static thread_local SQRELEASEHOOK releaseImage = nullptr;
    releases                                       = 0;
    {
        const auto snapshot = vm.find("canvasSnapshot");
        const auto raw      = snapshot.getHandle();
        sq_pushobject(raw, snapshot.getRaw());
        releaseImage = sq_getreleasehook(raw, -1);
        if (releaseImage) {
            sq_setreleasehook(
                raw, -1, +[](SQUserPointer pointer, SQInteger size) -> SQInteger {
                    ++releases;
                    return releaseImage(pointer, size);
                });
        }
        sq_pop(raw, 1);
    }
    REQUIRE(releaseImage != nullptr);
    gfx.reset();
    REQUIRE_EQ(releases, 0);
    vm.run(vm.compileSource(R"(
        if (canvasSnapshot.getWidth() != 4 || canvasSnapshot.getPixelR(1, 1) != canvasSnapshotRed) {
            throw "snapshot changed after canvas destruction";
        }
        canvasSnapshot = null;
        collectgarbage();
    )"));
    REQUIRE_EQ(releases, 1);
}

TEST_CASE("graphics.backendParity.canvasReadbackFlushesOnlyRequestedCanvas") {
    auto *gfx = headlessGraphics();
    REQUIRE(gfx != nullptr);
    auto *drawTarget  = gfx->newCanvas(8, 4);
    auto *clearTarget = gfx->newCanvas(8, 4);
    REQUIRE(drawTarget != nullptr);
    REQUIRE(clearTarget != nullptr);

    gfx->setCanvas(drawTarget);
    gfx->clear(Color(0.f, 0.f, 0.f, 1.f), std::nullopt, std::nullopt);
    gfx->drawSolidRect(0.f, 0.f, 4.f, 4.f, Color(1.f, 0.f, 0.f, 1.f), BlendMode::Opaque);
    clearTarget->clear(Color(0.f, 1.f, 0.f, 1.f), std::nullopt, std::nullopt);
    std::unique_ptr<eve::image::ImageData> cleared(clearTarget->newImageData());
    REQUIRE(cleared != nullptr);
    REQUIRE(gfx->getCanvas() == drawTarget);
    REQUIRE(cleared->getPixel(1, 1).g > .99f);
    REQUIRE(cleared->getPixel(1, 1).r < .01f);
    REQUIRE(drawTarget->getPixel(1, 1).r > .99f);
    REQUIRE(drawTarget->getPixel(6, 1).r < .01f);

    gfx->setCanvas(clearTarget);
    gfx->clear(Color(0.f, 0.f, 1.f, 1.f), std::nullopt, std::nullopt);
    gfx->setCanvas(drawTarget);
    gfx->drawTexturedRect(clearTarget->getTexture(), 0.f, 0.f, 8.f, 4.f, Color(1.f));
    gfx->setCanvas(nullptr);
    REQUIRE(drawTarget->getPixel(1, 1).b > .99f);
}

TEST_CASE("graphics.backendParity.hdrCanvasPreservesSolidDrawsWithoutImplicitClear") {
    REQUIRE(eve::image::Image::create() != nullptr);
    auto *gfx = headlessGraphics();
    REQUIRE(gfx != nullptr);
    auto *canvas = gfx->newHDRCanvas(9, 4);
    REQUIRE(canvas != nullptr);
    canvas->clear(Color(0.f, 0.f, 2.f, 1.f), std::nullopt, std::nullopt);
    std::unique_ptr<eve::image::ImageData> cleared(canvas->newHDRImageData());
    REQUIRE(cleared != nullptr);
    REQUIRE(cleared->getPixel(4, 1).b > 1.99f);

    gfx->setCanvas(canvas);
    gfx->drawSolidRect(0.f, 0.f, 3.f, 4.f, Color(1.f, 0.f, 0.f, 1.f), BlendMode::Opaque);
    gfx->setCanvas(nullptr);
    gfx->setCanvas(canvas);
    gfx->drawSolidRect(6.f, 0.f, 3.f, 4.f, Color(0.f, 1.f, 0.f, 1.f), BlendMode::Opaque);
    std::unique_ptr<eve::image::ImageData> pixels(canvas->newHDRImageData());
    gfx->setCanvas(nullptr);

    REQUIRE(pixels != nullptr);
    REQUIRE(pixels->getPixel(1, 1).r > .99f);
    REQUIRE(pixels->getPixel(4, 1).b > 1.99f);
    REQUIRE(pixels->getPixel(7, 1).g > .99f);
}

TEST_CASE("graphics.backendParity.draw2dUvRotationAndBlendModes") {
    Graphics *gfx = headlessGraphics();
    REQUIRE(gfx != nullptr);
    const std::string backend          = gfx->getBackendName();
    const bool        supportedBackend = backend == "vulkan" || backend == "webgpu";
    REQUIRE(supportedBackend);

    const uint8_t stripes[] = {
        255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 255, 255,
    };
    Texture *texture = gfx->newTexture(4, 1, stripes);
    REQUIRE(texture != nullptr);
    gfx->setTextureSampler(texture, TextureSampler::nearest());

    Canvas *canvas = gfx->newCanvas(64, 64);
    REQUIRE(canvas != nullptr);
    gfx->setCanvas(canvas);
    gfx->clear(Color(0.f, 0.f, 0.f, 1.f), std::nullopt, std::nullopt);

    // Crop the second texel. Nearest sampling makes the expected green region exact.
    gfx->drawTexturedRectShaderUV(texture, nullptr, 2.f, 2.f, 18.f, 12.f, 0.25f, 0.f, 0.5f, 1.f, Color(1.f), false,
                                  BlendMode::Opaque);

    // A 90-degree turn changes the wide rectangle into a narrow vertical footprint.
    gfx->drawSolidRectRotated(34.f, 10.f, 18.f, 6.f, 90.f, Color(1.f, 1.f, 0.f, 1.f), BlendMode::Opaque);
    gfx->drawTexturedRectShaderUVRotated(texture, nullptr, 50.f, 10.f, 18.f, 6.f, 90.f, 0.f, 0.f, 0.25f, 1.f,
                                         Color(1.f), false, BlendMode::Opaque);

    gfx->drawSolidRect(2.f, 28.f, 12.f, 12.f, Color(0.f, 0.f, 0.5f, 1.f), BlendMode::Opaque);
    gfx->drawSolidRect(2.f, 28.f, 12.f, 12.f, Color(0.5f, 0.f, 0.f, 1.f), BlendMode::Additive);

    gfx->drawSolidRect(18.f, 28.f, 12.f, 12.f, Color(0.f, 0.f, 1.f, 1.f), BlendMode::Opaque);
    gfx->drawSolidRect(18.f, 28.f, 12.f, 12.f, Color(0.25f, 0.f, 0.f, 0.25f), BlendMode::Premultiplied);

    gfx->drawSolidRect(34.f, 28.f, 12.f, 12.f, Color(0.5f, 1.f, 0.25f, 1.f), BlendMode::Opaque);
    gfx->drawSolidRect(34.f, 28.f, 12.f, 12.f, Color(0.5f, 0.25f, 1.f, 1.f), BlendMode::Multiply);
    gfx->setCanvas();

    std::unique_ptr<eve::image::ImageData> image(canvas->newImageData());
    REQUIRE(image.get() != nullptr);

    const uint8_t *crop = pixel(*image, 10, 8);
    REQUIRE(crop[0] < 8);
    REQUIRE(crop[1] > 247);
    REQUIRE(crop[2] < 8);

    const uint8_t *rotatedSolid = pixel(*image, 34, 3);
    REQUIRE(rotatedSolid[0] > 247);
    REQUIRE(rotatedSolid[1] > 247);
    REQUIRE(rotatedSolid[2] < 8);
    const uint8_t *outsideSolid = pixel(*image, 27, 10);
    REQUIRE(outsideSolid[0] < 8);
    REQUIRE(outsideSolid[1] < 8);
    REQUIRE(outsideSolid[2] < 8);

    const uint8_t *rotatedTexture = pixel(*image, 50, 3);
    REQUIRE(rotatedTexture[0] > 247);
    REQUIRE(rotatedTexture[1] < 8);
    REQUIRE(rotatedTexture[2] < 8);

    const uint8_t *additive    = pixel(*image, 8, 34);
    const bool     additiveRed = additive[0] >= 126 && additive[0] <= 129;
    REQUIRE(additiveRed);
    REQUIRE(additive[1] < 8);
    const bool additiveBlue = additive[2] >= 126 && additive[2] <= 129;
    REQUIRE(additiveBlue);

    const uint8_t *premultiplied    = pixel(*image, 24, 34);
    const bool     premultipliedRed = premultiplied[0] >= 62 && premultiplied[0] <= 65;
    REQUIRE(premultipliedRed);
    REQUIRE(premultiplied[1] < 8);
    const bool premultipliedBlue = premultiplied[2] >= 190 && premultiplied[2] <= 193;
    REQUIRE(premultipliedBlue);

    const uint8_t *multiply      = pixel(*image, 40, 34);
    const bool     multiplyRed   = multiply[0] >= 62 && multiply[0] <= 65;
    const bool     multiplyGreen = multiply[1] >= 62 && multiply[1] <= 65;
    const bool     multiplyBlue  = multiply[2] >= 62 && multiply[2] <= 65;
    REQUIRE(multiplyRed);
    REQUIRE(multiplyGreen);
    REQUIRE(multiplyBlue);
    writeParityArtifact(*image, "draw2d_uv_rotation_blend_modes", backend);
}

TEST_CASE("graphics.backendParity.lighting2dNormalMapAndMultipleLights") {
    Graphics *gfx = headlessGraphics();
    REQUIRE(gfx != nullptr);
    const std::string backend          = gfx->getBackendName();
    const bool        supportedBackend = backend == "vulkan" || backend == "webgpu";
    REQUIRE(supportedBackend);

    const uint8_t white[]       = {255, 255, 255, 255};
    const uint8_t flatNormal[]  = {128, 128, 255, 255};
    const uint8_t rightNormal[] = {255, 128, 128, 255};
    Texture      *albedo        = gfx->newTexture(1, 1, white);
    Texture      *flat          = gfx->newTexture(1, 1, flatNormal);
    Texture      *right         = gfx->newTexture(1, 1, rightNormal);
    REQUIRE(albedo != nullptr);
    REQUIRE(flat != nullptr);
    REQUIRE(right != nullptr);

    Lighting2DUBO directional{};
    directional.ambient             = Color(0.05f, 0.05f, 0.05f, 0.f);
    directional.meta                = Color(1.f, 64.f, 64.f, 0.f);
    directional.lights[0].posRadius = Color(1.f, 0.f, 0.f, 0.f);
    directional.lights[0].color     = Color(0.5f, 0.5f, 0.5f, 0.f);

    Canvas *normalCanvas = gfx->newCanvas(64, 64);
    REQUIRE(normalCanvas != nullptr);
    gfx->setCanvas(normalCanvas);
    gfx->clear(Color(0.f, 0.f, 0.f, 1.f), std::nullopt, std::nullopt);
    gfx->setLighting2D(directional);
    gfx->drawTexturedRectLitUV(albedo, flat, 4.f, 8.f, 24.f, 24.f, 0.f, 0.f, 1.f, 1.f, Color(1.f));
    gfx->drawTexturedRectLitUV(albedo, right, 36.f, 8.f, 24.f, 24.f, 0.f, 0.f, 1.f, 1.f, Color(1.f));
    gfx->setCanvas();

    std::unique_ptr<eve::image::ImageData> normalImage(normalCanvas->newImageData());
    REQUIRE(normalImage.get() != nullptr);
    const uint8_t *flatLit  = pixel(*normalImage, 16, 20);
    const uint8_t *rightLit = pixel(*normalImage, 48, 20);
    REQUIRE(flatLit[0] > 32);
    REQUIRE(rightLit[0] > flatLit[0] + 50);
    REQUIRE(rightLit[1] > flatLit[1] + 50);
    REQUIRE(rightLit[2] > flatLit[2] + 50);
    writeParityArtifact(*normalImage, "lighting2d_normal_map", backend);

    Lighting2DUBO points{};
    points.ambient             = Color(0.02f, 0.02f, 0.02f, 0.f);
    points.meta                = Color(2.f, 64.f, 64.f, 0.f);
    points.lights[0].posRadius = Color(10.f, 48.f, 0.f, 28.f);
    points.lights[0].color     = Color(0.9f, 0.f, 0.f, 0.f);
    points.lights[1].posRadius = Color(54.f, 48.f, 0.f, 28.f);
    points.lights[1].color     = Color(0.f, 0.f, 0.9f, 0.f);

    Canvas *pointCanvas = gfx->newCanvas(64, 64);
    REQUIRE(pointCanvas != nullptr);
    gfx->setCanvas(pointCanvas);
    gfx->clear(Color(0.f, 0.f, 0.f, 1.f), std::nullopt, std::nullopt);
    gfx->setLighting2D(points);
    gfx->drawTexturedRectLitUV(albedo, flat, 2.f, 36.f, 60.f, 24.f, 0.f, 0.f, 1.f, 1.f, Color(1.f));
    gfx->setCanvas();

    std::unique_ptr<eve::image::ImageData> pointImage(pointCanvas->newImageData());
    REQUIRE(pointImage.get() != nullptr);
    const uint8_t *leftLight  = pixel(*pointImage, 10, 48);
    const uint8_t *rightLight = pixel(*pointImage, 54, 48);
    REQUIRE(leftLight[0] > leftLight[2] + 80);
    REQUIRE(rightLight[2] > rightLight[0] + 80);
    REQUIRE(leftLight[0] > 120);
    REQUIRE(rightLight[2] > 120);
    writeParityArtifact(*pointImage, "lighting2d_multiple_lights", backend);
}

TEST_CASE("graphics.backendParity.textureSamplingRepeatAndMipmaps") {
    Graphics *gfx = headlessGraphics();
    REQUIRE(gfx != nullptr);
    REQUIRE(gfx->getMaxAnisotropy() >= 1.f);
    const std::string backend          = gfx->getBackendName();
    const bool        supportedBackend = backend == "vulkan" || backend == "webgpu";
    REQUIRE(supportedBackend);

    const uint8_t redBlue[]      = {255, 0, 0, 255, 0, 0, 255, 255};
    Texture      *nearestTexture = gfx->newTexture(2, 1, redBlue);
    Texture      *repeatTexture  = gfx->newTexture(2, 1, redBlue);
    Texture      *linearTexture  = gfx->newTexture(2, 1, redBlue);
    REQUIRE(nearestTexture != nullptr);
    REQUIRE(repeatTexture != nullptr);
    REQUIRE(linearTexture != nullptr);

    uint8_t checker[4 * 4]{};
    for (int x = 0; x < 4; ++x) {
        uint8_t *p            = checker + x * 4;
        p[x % 2 == 0 ? 0 : 1] = 255;
        p[3]                  = 255;
    }
    TextureCreateInfo mipInfo;
    mipInfo.generateMipmaps = true;
    Texture *mipped         = gfx->newTexture(4, 1, checker, mipInfo);
    REQUIRE(mipped != nullptr);
    REQUIRE(mipped->getMipmapCount() == 3);
    const bool mipSamplingEnabled = mipped->getSampler().mipmap == MipmapMode::Linear;
    REQUIRE(mipSamplingEnabled);

    Canvas *canvas = gfx->newCanvas(64, 64);
    REQUIRE(canvas != nullptr);
    gfx->setCanvas(canvas);
    gfx->clear(Color(0.f, 0.f, 0.f, 1.f), std::nullopt, std::nullopt);

    gfx->setTextureSampler(nearestTexture, TextureSampler::nearest());
    gfx->drawTexturedRectShaderUV(nearestTexture, nullptr, 2.f, 2.f, 28.f, 12.f, 0.f, 0.f, 1.f, 1.f, Color(1.f), false,
                                  BlendMode::Opaque);

    TextureSampler repeat = TextureSampler::nearest();
    repeat.repeatU        = true;
    gfx->setTextureSampler(repeatTexture, repeat);
    gfx->drawTexturedRectShaderUV(repeatTexture, nullptr, 34.f, 2.f, 28.f, 12.f, 0.f, 0.f, 2.f, 1.f, Color(1.f), false,
                                  BlendMode::Opaque);

    gfx->setTextureSampler(linearTexture, TextureSampler::linear());
    gfx->drawTexturedRectShaderUV(linearTexture, nullptr, 2.f, 20.f, 28.f, 12.f, 0.f, 0.f, 1.f, 1.f, Color(1.f), false,
                                  BlendMode::Opaque);

    TextureSampler lastMip = TextureSampler::nearest();
    lastMip.mipmap         = MipmapMode::Nearest;
    lastMip.minLod         = 2.f;
    lastMip.maxLod         = 2.f;
    gfx->setTextureSampler(mipped, lastMip);
    gfx->drawTexturedRect(mipped, 34.f, 20.f, 28.f, 28.f, Color(1.f));
    gfx->setCanvas();

    std::unique_ptr<eve::image::ImageData> image(canvas->newImageData());
    REQUIRE(image.get() != nullptr);
    const uint8_t *nearestLeft  = pixel(*image, 8, 8);
    const uint8_t *nearestRight = pixel(*image, 24, 8);
    REQUIRE(nearestLeft[0] > 247);
    REQUIRE(nearestLeft[2] < 8);
    REQUIRE(nearestRight[0] < 8);
    REQUIRE(nearestRight[2] > 247);

    const uint8_t *repeat0 = pixel(*image, 38, 8);
    const uint8_t *repeat1 = pixel(*image, 45, 8);
    const uint8_t *repeat2 = pixel(*image, 52, 8);
    const uint8_t *repeat3 = pixel(*image, 59, 8);
    REQUIRE(repeat0[0] > 247);
    REQUIRE(repeat1[2] > 247);
    REQUIRE(repeat2[0] > 247);
    REQUIRE(repeat3[2] > 247);

    const uint8_t *linearBoundary = pixel(*image, 16, 26);
    REQUIRE(linearBoundary[0] > 96);
    REQUIRE(linearBoundary[2] > 96);

    const uint8_t *mip      = pixel(*image, 48, 34);
    const bool     mipRed   = mip[0] >= 126 && mip[0] <= 129;
    const bool     mipGreen = mip[1] >= 126 && mip[1] <= 129;
    REQUIRE(mipRed);
    REQUIRE(mipGreen);
    REQUIRE(mip[2] < 8);
    writeParityArtifact(*image, "texture_sampling_repeat_mipmaps", backend);
}

TEST_CASE("graphics.backendParity.webgpuCustomShaderLifetime") {
    Graphics *gfx = headlessGraphics();
    REQUIRE(gfx != nullptr);
    REQUIRE(gfx->getBackendName() == expectedBackendName());
    if (gfx->getBackendName() != "webgpu") {
        return;
    }

    const char *frag   = R"wgsl(
struct FSIn {
    @location(0) color: vec4f,
    @location(1) uv: vec2f,
};
@group(0) @binding(0) var mainTex: texture_2d<f32>;
@group(0) @binding(2) var mainSamp: sampler;
@fragment
fn fs_main(in: FSIn) -> @location(0) vec4f {
    let sampled = textureSample(mainTex, mainSamp, in.uv);
    return vec4f(sampled.r * 0.25, sampled.g * 0.5, sampled.b, sampled.a) * in.color;
}
)wgsl";
    Shader     *shader = gfx->newShaderFromWgsl({}, frag);
    REQUIRE(shader != nullptr);
    REQUIRE(shader->gpuHandle != nullptr);

    const uint8_t white[4] = {255, 255, 255, 255};
    Texture      *texture  = gfx->newTexture(1, 1, white);
    Canvas       *canvas   = gfx->newCanvas(64, 64);
    REQUIRE(texture != nullptr);
    REQUIRE(canvas != nullptr);
    gfx->setCanvas(canvas);
    gfx->clear(Color(0.f, 0.f, 0.f, 1.f), std::nullopt, std::nullopt);
    gfx->drawTexturedRectShader(texture, shader, 8.f, 8.f, 48.f, 48.f, Color(1.f, 1.f, 1.f, 1.f));
    gfx->setCanvas(nullptr);

    const Color center = canvas->getPixel(32, 32);
    REQUIRE(center.r > 0.20f);
    REQUIRE(center.r < 0.30f);
    REQUIRE(center.g > 0.45f);
    REQUIRE(center.g < 0.55f);
    REQUIRE(center.b > 0.95f);
}

TEST_CASE("graphics.backendParity.dynamicMeshUpdate") {
    Graphics *gfx = headlessGraphics();
    REQUIRE(gfx != nullptr);

    const float positions[] = {
        -1.f, -1.f, 0.f, 1.f, -1.f, 0.f, 0.f, 1.f, 0.f,
    };
    const uint32_t indices[] = {0, 1, 2};
    Mesh          *mesh      = gfx->newMeshFromArrays(positions, nullptr, nullptr, 3, indices, 3);
    REQUIRE(mesh != nullptr);
    void *stableGpuHandle = mesh->gpuHandle;

    const float moved[] = {
        -2.f, -1.f, 0.f, 2.f, -1.f, 0.f, 0.f, 2.f, 0.f,
    };
    REQUIRE(gfx->updateMeshVertices(mesh, moved, nullptr, nullptr, 3, nullptr, 0));
    REQUIRE(mesh->gpuHandle == stableGpuHandle);
    REQUIRE(mesh->gpuVertexCount == 3);
    REQUIRE(mesh->indexCount == 3);

    const uint32_t invalid[] = {0, 1, 3};
    REQUIRE(!gfx->updateMeshVertices(mesh, moved, nullptr, nullptr, 3, invalid, 3));
}

TEST_CASE("graphics.backendParity.firstSceneDrawRealizesDeferredPbrTextures") {
    auto                       *window = eve::window::Window::create();
    auto                       *gfx    = Graphics::create();
    eve::window::WindowSettings settings;
    settings.width = settings.height = 96;
    REQUIRE(window->setWindowSettings(settings));
    REQUIRE(window->isOpen());

    const auto assets     = std::filesystem::absolute("test/assets").string();
    auto      *filesystem = eve::filesystem::Filesystem::create();
    filesystem->allowMountingForPath(assets);
    REQUIRE(filesystem->mount(assets, "first-scene-textures", false));

    auto *texture = gfx->newTextureFromFile("first-scene-textures/resource_reuse.png");
    REQUIRE(texture != nullptr);
    REQUIRE(texture->hasDeferredFilePixels());
    REQUIRE(texture->gpuHandle == nullptr);
    Material   material;
    PbrSurface surface;
    surface.textures[0].texture = texture;
    REQUIRE(material.setPbrSurface(surface).ok());

    ecs::Table       world;
    ecs::ScopedTable scope(world);
    auto            *camera = Camera3D::createCamera();
    camera->setEye(0.f, 0.f, 3.f);
    camera->setTarget(0.f, 0.f, 0.f);
    camera->setActive(true);
    auto *object = Renderable3D::create();
    auto *mesh   = gfx->newMeshCube(1.f);
    REQUIRE(mesh != nullptr);
    object->setMesh(mesh);
    object->setMaterial(&material);
    auto *control = gfx->getRenderControl();
    REQUIRE(control->requestFeature("gbuffer", true).ok());

    gfx->render3D();
    REQUIRE(control->getGBuffer()->isValid());
    REQUIRE(!texture->hasDeferredFilePixels());
    REQUIRE(texture->gpuHandle != nullptr);
    gfx->present();
    REQUIRE(filesystem->unmount(assets));
}

TEST_CASE("graphics.backendParity.gbufferAlphaCutout") {
    Graphics *gfx = headlessGraphics();
    REQUIRE(gfx != nullptr);

    const float positions[] = {
        -1.f, -1.f, 0.5f, 1.f, -1.f, 0.5f, 1.f, 1.f, 0.5f, -1.f, 1.f, 0.5f,
    };
    const float normals[] = {
        0.f, 0.f, 1.f, 0.f, 0.f, 1.f, 0.f, 0.f, 1.f, 0.f, 0.f, 1.f,
    };
    const float uvs[] = {0.f, 0.f, 1.f, 0.f, 1.f, 1.f, 0.f, 1.f};
    // These 3D parity fixtures use identity clip transforms rather than
    // perspectiveVulkanRH_ZO, so reverse the quad to preserve the engine's
    // framebuffer-space CCW front-face convention.
    const uint32_t indices[] = {0, 2, 1, 2, 0, 3};
    Mesh          *mesh      = gfx->newMeshFromArrays(positions, normals, uvs, 4, indices, 6);
    REQUIRE(mesh != nullptr);

    const uint8_t cutoutTexture[] = {255, 0, 0, 0, 255, 0, 0, 255};
    Texture      *albedo          = gfx->newTexture(2, 1, cutoutTexture);
    REQUIRE(albedo != nullptr);

    gfx->beginGBufferPass(64, 64);
    gfx->drawMeshGBufferAlpha(mesh, glm::mat4(1.f), glm::mat4(1.f), 0.1f, 100.f, albedo);
    gfx->endGBufferPass();

    std::unique_ptr<eve::image::ImageData> image(gfx->readGBufferToImageData("albedo"));
    REQUIRE(image.get() != nullptr);
    writeParityArtifact(*image, "gbuffer_alpha_cutout", gfx->getBackendName());
    const uint8_t *discarded = pixel(*image, 16, 16);
    REQUIRE(discarded[0] < 8);
    const uint8_t *kept = pixel(*image, 48, 16);
    REQUIRE(kept[0] > 247);
    REQUIRE(kept[1] < 8);
    REQUIRE(kept[2] < 8);

    std::unique_ptr<eve::image::ImageData> normal(gfx->readGBufferToImageData("normal"));
    REQUIRE(normal.get() != nullptr);
    const uint8_t *encodedNormal   = pixel(*normal, 48, 16);
    const bool     normalXCentered = encodedNormal[0] >= 127 && encodedNormal[0] <= 128;
    const bool     normalYCentered = encodedNormal[1] >= 127 && encodedNormal[1] <= 128;
    REQUIRE(normalXCentered);
    REQUIRE(normalYCentered);
    REQUIRE(encodedNormal[2] > 247);
    writeParityArtifact(*normal, "gbuffer_world_normal", gfx->getBackendName());

    std::unique_ptr<eve::image::ImageData> depth(gfx->readGBufferToImageData("depth"));
    REQUIRE(depth.get() != nullptr);
    const uint8_t *linearDepth         = pixel(*depth, 48, 16);
    const bool     expectedLinearDepth = linearDepth[0] <= 1;
    REQUIRE(expectedLinearDepth);
    REQUIRE(linearDepth[1] == linearDepth[0]);
    REQUIRE(linearDepth[2] == linearDepth[0]);
    writeParityArtifact(*depth, "gbuffer_linear_depth", gfx->getBackendName());
}

TEST_CASE("graphics.backendParity.decalLayerProjection") {
    Graphics *gfx = headlessGraphics();
    REQUIRE(gfx != nullptr);
    const float positions[] = {
        -1.f, -1.f, 0.5f, 1.f, -1.f, 0.5f, 1.f, 1.f, 0.5f, -1.f, 1.f, 0.5f,
    };
    const float normals[] = {
        0.f, 0.f, 1.f, 0.f, 0.f, 1.f, 0.f, 0.f, 1.f, 0.f, 0.f, 1.f,
    };
    const float    uvs[]     = {0.f, 0.f, 1.f, 0.f, 1.f, 1.f, 0.f, 1.f};
    const uint32_t indices[] = {0, 2, 1, 2, 0, 3};
    Mesh          *mesh      = gfx->newMeshFromArrays(positions, normals, uvs, 4, indices, 6);
    REQUIRE(mesh != nullptr);
    const uint8_t white[] = {255, 255, 255, 255};
    const uint8_t red[]   = {200, 20, 20, 255};
    Texture      *base    = gfx->newTexture(1, 1, white);
    Texture      *decal   = gfx->newTexture(1, 1, red);
    REQUIRE(base != nullptr);
    REQUIRE(decal != nullptr);

    // Two neighbouring models overlap one projector, but have different receiver indices.
    glm::mat4 left(1.f);
    left[0][0] = 0.5f;
    left[3][0] = -0.5f;
    glm::mat4 right = left;
    right[3][0] = 0.5f;
    gfx->beginGBufferPass(64, 64);
    gfx->drawMeshGBufferAlpha(mesh, left, left, 0.1f, 100.f, base, 1.f, 1.f, 1.f, 0.f, 0.f, 0.45f, 0.f,
                             1.f, {}, eve::graphics::kMaxDecalReceiverIndex, 2);
    gfx->drawMeshGBuffer(mesh, right, right, 0.1f, 100.f, base, 1.f, 1.f, 1.f, 0.f, 0.f, 0.45f, 0.f,
                        1.f, {}, eve::graphics::kMaxDecalReceiverIndex - 1, 5);
    glm::mat4 optOut = right;
    optOut[1][1] = 0.2f;
    optOut[3][1] = 0.35f;
    optOut[3][2] = -0.005f;
    gfx->drawMeshGBuffer(mesh, optOut, optOut, 0.1f, 100.f, base, 1.f, 1.f, 1.f, 0.f, 0.f, 0.45f, 0.f, 1.f,
                        {}, 0, eve::graphics::kDisabledDecalReceiverLayer);
    gfx->endGBufferPass();
    gfx->beginDecalPass(64, 64);
    gfx->setDecalCamera(glm::mat4(1.f), 0.1f, 100.f);
    glm::mat4 decalModel(1.f);
    decalModel[2][2] = 2.f;
    gfx->drawDecal(decalModel, decal, nullptr, nullptr, nullptr, 1.f, 0.f, 0.f, 0.f, 0.f);
    gfx->endDecalPass();

    std::unique_ptr<eve::image::ImageData> image(gfx->readDecalLayerToImageData("albedo"));
    REQUIRE(image.get() != nullptr);
    writeParityArtifact(*image, "decal_layer_projection", gfx->getBackendName());
    const uint8_t *center         = pixel(*image, 32, 32);
    const bool     decalCenterRed = center[0] > 150 && center[1] < 80;
    REQUIRE(decalCenterRed);
    const uint8_t *corner = pixel(*image, 2, 2);
    REQUIRE(corner[0] < 20);

    Lighting3DPack lighting{};
    lighting.ambient = glm::vec4(1.f, 1.f, 1.f, 0.f);
    gfx->setMesh3DLighting(lighting);
    gfx->setMesh3DViewProj(glm::mat4(1.f));
    gfx->setMesh3DView(glm::mat4(1.f));
    gfx->setMesh3DCameraPos(glm::vec3(0.f, 0.f, 3.f));
    Canvas *forwardTarget = gfx->newCanvas(64, 64);
    REQUIRE(forwardTarget != nullptr);
    gfx->begin3DFrameToCanvas(forwardTarget);
    gfx->drawMesh(mesh, glm::mat4(1.f), base, Color(1.f));
    gfx->end3DFrameToCanvas();
    std::unique_ptr<eve::image::ImageData> composited(forwardTarget->newImageData());
    REQUIRE(composited.get() != nullptr);
    const uint8_t *compositedCenter  = pixel(*composited, 32, 32);
    const bool     centerHasRedDecal = compositedCenter[0] > compositedCenter[1] + 80;
    REQUIRE(centerHasRedDecal);
    const uint8_t *compositedCorner = pixel(*composited, 2, 2);
    const bool     cornerHasBase    = compositedCorner[0] > 180 && compositedCorner[1] > 180;
    REQUIRE(cornerHasBase);
    writeParityArtifact(*composited, "decal_forward_composite", gfx->getBackendName());

    // A white decal must leave a white receiver white at fractional coverage.
    // Multiplying the accumulated decal RGB by coverage again makes it grey.
    gfx->beginDecalPass(64, 64);
    gfx->setDecalCamera(glm::mat4(1.f), 0.1f, 100.f);
    gfx->drawDecal(decalModel, base, nullptr, nullptr, nullptr, 0.5f, 0.f, 0.f, 0.f, 0.f);
    gfx->endDecalPass();

    std::unique_ptr<eve::image::ImageData> partialLayer(gfx->readDecalLayerToImageData("albedo"));
    REQUIRE(partialLayer.get() != nullptr);
    const uint8_t *partialCenter = pixel(*partialLayer, 32, 32);
    const bool fractionalCoverage = partialCenter[3] > 32 && partialCenter[3] < 224;
    REQUIRE(fractionalCoverage);

    gfx->begin3DFrameToCanvas(forwardTarget);
    gfx->drawMesh(mesh, glm::mat4(1.f), base, Color(1.f));
    gfx->end3DFrameToCanvas();
    std::unique_ptr<eve::image::ImageData> partialComposite(forwardTarget->newImageData());
    REQUIRE(partialComposite.get() != nullptr);
    const uint8_t *whiteCenter = pixel(*partialComposite, 32, 32);
    const uint8_t *whiteCorner = pixel(*partialComposite, 2, 2);
    const bool whiteMatchesBase = std::abs(int(whiteCenter[0]) - int(whiteCorner[0])) <= 3;
    REQUIRE(whiteMatchesBase);

    // Restrict the projector to the left model in the existing G-buffer.
    gfx->beginDecalPass(64, 64);
    gfx->setDecalCamera(glm::mat4(1.f), 0.1f, 100.f);
    gfx->drawDecal(decalModel, decal, nullptr, nullptr, nullptr, 1.f, 0.f, 0.f, 0.f, 0.f,
                   0, 0, 4.f, 0.f, 8.f, 24.f, 0.06f, eve::graphics::kMaxDecalReceiverIndex);
    gfx->endDecalPass();
    std::unique_ptr<eve::image::ImageData> targeted(gfx->readDecalLayerToImageData("albedo"));
    REQUIRE(targeted.get() != nullptr);
    const bool receiverCovered = pixel(*targeted, 24, 32)[0] > 150;
    const bool neighbourClear  = pixel(*targeted, 40, 32)[0] < 8;
    REQUIRE(receiverCovered);
    REQUIRE(neighbourClear);

    const auto renderLayerSelection = [&](uint8_t mask) {
        gfx->beginDecalPass(64, 64);
        gfx->setDecalCamera(glm::mat4(1.f), 0.1f, 100.f);
        auto projector = decalModel;
        projector[1][1] = 1.4f;
        gfx->drawDecal(projector, decal, nullptr, nullptr, nullptr, 1.f, 0.f, 0.f, 0.f, 0.f,
                       0, 0, 4.f, 0.f, 8.f, 24.f, 0.06f, 0, mask);
        gfx->endDecalPass();
        return std::unique_ptr<eve::image::ImageData>(gfx->readDecalLayerToImageData("albedo"));
    };
    auto rightLayer = renderLayerSelection(1u << 5);
    REQUIRE(rightLayer != nullptr);
    const bool layerExcluded = pixel(*rightLayer, 24, 32)[0] < 8;
    const bool layerIncluded = pixel(*rightLayer, 40, 32)[0] > 150;
    REQUIRE(layerExcluded);
    REQUIRE(layerIncluded);

    auto allLayers = renderLayerSelection(eve::graphics::kAllDecalReceiverLayers);
    REQUIRE(allLayers != nullptr);
    const bool upperCovered = pixel(*allLayers, 40, 21)[0] > 150;
    const bool lowerCovered = pixel(*allLayers, 40, 43)[0] > 150;
    REQUIRE(upperCovered != lowerCovered);

    // Dedicated PBR forward shading consumes the same decal layer at matching depth.
    PbrSurface surface;
    surface.textures[0].texture = base;
    REQUIRE(gfx->setMesh3DPbrSurface(&surface).ok());
    gfx->begin3DFrameToCanvas(forwardTarget);
    gfx->drawMesh(mesh, glm::mat4(1.f), base, Color(1.f));
    gfx->end3DFrameToCanvas();
    REQUIRE(gfx->setMesh3DPbrSurface(nullptr).ok());
    std::unique_ptr<eve::image::ImageData> pbrComposite(forwardTarget->newImageData());
    REQUIRE(pbrComposite != nullptr);
    const auto* pbrPixel = pixel(*pbrComposite, 24, 32);
    const bool pbrHasDecal = pbrPixel[0] > pbrPixel[1] + 30;
    REQUIRE(pbrHasDecal);

    // A mesh decal samples authored UVs and uses the receiver's current skin pose.
    const float patchPositions[] = {-0.61f, -0.15f, 0.5f, -0.49f, -0.15f, 0.5f,
                                    -0.49f, 0.15f, 0.5f, -0.61f, 0.15f, 0.5f};
    auto* patch = gfx->newMeshFromArrays(patchPositions, normals, uvs, 4, indices, 6);
    auto* poseSource = gfx->newMeshFromArrays(positions, normals, uvs, 4, indices, 6);
    const uint16_t joints[16]{};
    const float weights[] = {1.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f,
                             1.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f};
    REQUIRE(patch != nullptr);
    REQUIRE(poseSource != nullptr);
    REQUIRE(gfx->setMeshSkinningData(patch, joints, weights, 4));
    REQUIRE(gfx->setMeshSkinningData(poseSource, joints, weights, 4));
    glm::mat4 pose(1.f);
    pose[3][0] = 0.3f;
    REQUIRE(poseSource->setSkinPalette(&pose[0][0], 1).ok());

    gfx->beginDecalPass(64, 64);
    gfx->setDecalCamera(glm::mat4(1.f), 0.1f, 100.f);
    gfx->drawDecal(glm::mat4(1.f), decal, nullptr, nullptr, nullptr, 1.f, 0.f, 0.f, 0.f, 0.f,
                   0, 0, 4.f, 0.f, 8.f, 24.f, 0.06f, eve::graphics::kMaxDecalReceiverIndex,
                   eve::graphics::kAllDecalReceiverLayers, patch, poseSource);
    gfx->endDecalPass();
    std::unique_ptr<eve::image::ImageData> meshLayer(gfx->readDecalLayerToImageData("albedo"));
    REQUIRE(meshLayer != nullptr);
    const bool restPoseClear = pixel(*meshLayer, 14, 32)[0] < 8;
    const bool skinnedPatchCovered = pixel(*meshLayer, 24, 32)[0] > 150;
    REQUIRE(restPoseClear);
    REQUIRE(skinnedPatchCovered);
}

TEST_CASE("graphics.backendParity.pbrNormalParallaxAndCellBomb") {
    Graphics *gfx = headlessGraphics();
    REQUIRE(gfx != nullptr);
    const std::string backend          = gfx->getBackendName();
    const bool        supportedBackend = backend == "vulkan" || backend == "webgpu";
    REQUIRE(supportedBackend);

    const float positions[] = {
        -1.f, -1.f, 0.5f, 1.f, -1.f, 0.5f, 1.f, 1.f, 0.5f, -1.f, 1.f, 0.5f,
    };
    const float normals[] = {
        0.f, 0.f, 1.f, 0.f, 0.f, 1.f, 0.f, 0.f, 1.f, 0.f, 0.f, 1.f,
    };
    const float    uvs[]     = {0.f, 0.f, 1.f, 0.f, 1.f, 1.f, 0.f, 1.f};
    const uint32_t indices[] = {0, 2, 1, 2, 0, 3};
    Mesh          *mesh      = gfx->newMeshFromArrays(positions, normals, uvs, 4, indices, 6);
    REQUIRE(mesh != nullptr);

    const uint8_t stripes[] = {
        255, 32, 16, 255, 255, 32, 16, 255, 16, 32, 255, 255, 16, 32, 255, 255,
        255, 32, 16, 255, 255, 32, 16, 255, 16, 32, 255, 255, 16, 32, 255, 255,
    };
    const uint8_t flatNormal[]   = {128, 128, 255, 255};
    const uint8_t tiltedNormal[] = {255, 128, 128, 255};
    const uint8_t raisedHeight[] = {64, 64, 64, 255};
    Texture      *albedo         = gfx->newTexture(8, 1, stripes);
    Texture      *flat           = gfx->newTexture(1, 1, flatNormal);
    Texture      *tilted         = gfx->newTexture(1, 1, tiltedNormal);
    Texture      *height         = gfx->newTexture(1, 1, raisedHeight);
    REQUIRE(albedo != nullptr);
    REQUIRE(flat != nullptr);
    REQUIRE(tilted != nullptr);
    REQUIRE(height != nullptr);
    gfx->setTextureSampler(albedo, TextureSampler::nearest());

    Lighting3DPack lighting{};
    lighting.ambient             = glm::vec4(0.02f, 0.02f, 0.02f, 0.f);
    lighting.count               = 1;
    lighting.lights[0].posRadius = glm::vec4(1.f, 0.f, 0.15f, 0.f);
    lighting.lights[0].color     = glm::vec4(0.85f, 0.85f, 0.85f, 1.f);
    gfx->setMesh3DLighting(lighting);
    gfx->setMesh3DViewProj(glm::mat4(1.f));
    gfx->setMesh3DView(glm::mat4(1.f));
    gfx->setMesh3DCameraPos(glm::vec3(1.2f, 0.f, 3.f));
    gfx->setMesh3DMaterial(0.f, 0.8f);

    auto render = [&](Texture *normal, Texture *heightMap, float parallax, float bombStrength, const char *artifact) {
        gfx->setMesh3DNormalTexture(normal);
        gfx->setMesh3DHeightTexture(heightMap);
        gfx->setMesh3DParallax(parallax, 12.f, 12.f);
        gfx->setMesh3DTexCellBomb(4.f, bombStrength, 1.f);
        Canvas *target = gfx->newCanvas(64, 64);
        REQUIRE(target != nullptr);
        gfx->begin3DFrameToCanvas(target);
        gfx->drawMesh(mesh, glm::mat4(1.f), albedo, Color(1.f));
        gfx->end3DFrameToCanvas();
        std::unique_ptr<eve::image::ImageData> image(target->newImageData());
        REQUIRE(image.get() != nullptr);
        writeParityArtifact(*image, artifact, backend);
        return image;
    };

    auto baseline       = render(flat, height, 0.f, 0.f, "pbr_material_baseline");
    auto normalMapped   = render(tilted, height, 0.f, 0.f, "pbr_material_normal_map");
    auto parallaxMapped = render(flat, height, 0.3f, 0.f, "pbr_material_parallax");
    auto cellBombed     = render(flat, height, 0.f, 1.f, "pbr_material_cell_bomb");

    // The albedo texture requests nearest filtering. The center boundary must
    // stay a hard blue-to-red transition on both backends; using WebGPU's
    // backend-global linear sampler here blends the two texels.
    const uint8_t *nearestBlue = pixel(*baseline, 31, 32);
    const uint8_t *nearestRed  = pixel(*baseline, 32, 32);
    REQUIRE(nearestBlue[2] > nearestBlue[0] + 50);
    REQUIRE(nearestRed[0] > nearestRed[2] + 50);
    // A cached material binding must follow sampler edits between offscreen frames.
    gfx->setTextureSampler(albedo, TextureSampler::linear());
    auto linearSampled = render(flat, height, 0.f, 0.f, "pbr_material_linear_sampler");
    REQUIRE(imageRgbDifference(*baseline, *linearSampled) > 0u);
    gfx->setTextureSampler(albedo, TextureSampler::nearest());
    auto nearestAgain = render(flat, height, 0.f, 0.f, "pbr_material_nearest_sampler_restored");
    REQUIRE(imageRgbDifference(*baseline, *nearestAgain) == 0u);
    REQUIRE(imageRgbDifference(*baseline, *normalMapped) > 100000u);
    REQUIRE(imageRgbDifference(*baseline, *parallaxMapped) > 50000u);
    REQUIRE(imageRgbDifference(*baseline, *cellBombed) > 50000u);
}

TEST_CASE("graphics.backendParity.pbrEnvironmentAndCloudShadow") {
    Graphics *gfx = headlessGraphics();
    REQUIRE(gfx != nullptr);
    const std::string backend          = gfx->getBackendName();
    const bool        supportedBackend = backend == "vulkan" || backend == "webgpu";
    REQUIRE(supportedBackend);

    const float positions[] = {
        -1.f, -1.f, 0.5f, 1.f, -1.f, 0.5f, 1.f, 1.f, 0.5f, -1.f, 1.f, 0.5f,
    };
    const float normals[] = {
        0.f, 0.f, 1.f, 0.f, 0.f, 1.f, 0.f, 0.f, 1.f, 0.f, 0.f, 1.f,
    };
    const float    uvs[]     = {0.f, 0.f, 1.f, 0.f, 1.f, 1.f, 0.f, 1.f};
    const uint32_t indices[] = {0, 2, 1, 2, 0, 3};
    Mesh          *mesh      = gfx->newMeshFromArrays(positions, normals, uvs, 4, indices, 6);
    REQUIRE(mesh != nullptr);

    const uint8_t white[]      = {255, 255, 255, 255};
    const uint8_t flatNormal[] = {128, 128, 255, 255};
    const uint8_t greenCube[]  = {
        16, 220, 32, 255, 16, 220, 32, 255, 16, 220, 32, 255, 16, 220, 32, 255, 16, 220, 32, 255, 16, 220, 32, 255,
    };
    Texture *albedo      = gfx->newTexture(1, 1, white);
    Texture *normal      = gfx->newTexture(1, 1, flatNormal);
    Texture *environment = gfx->newCubemap(1, greenCube);
    REQUIRE(albedo != nullptr);
    REQUIRE(normal != nullptr);
    REQUIRE(environment != nullptr);
    gfx->setMesh3DNormalTexture(normal);
    gfx->setMesh3DHeightTexture(nullptr);
    gfx->setMesh3DParallax(0.f);
    gfx->setMesh3DTexCellBomb(1.f, 0.f);
    gfx->setMesh3DViewProj(glm::mat4(1.f));
    gfx->setMesh3DView(glm::mat4(1.f));
    gfx->setMesh3DCameraPos(glm::vec3(0.f, 0.f, 3.f));

    auto render = [&](const char *artifact) {
        Canvas *target = gfx->newCanvas(64, 64);
        REQUIRE(target != nullptr);
        gfx->begin3DFrameToCanvas(target);
        gfx->drawMesh(mesh, glm::mat4(1.f), albedo, Color(1.f));
        gfx->end3DFrameToCanvas();
        std::unique_ptr<eve::image::ImageData> image(target->newImageData());
        REQUIRE(image.get() != nullptr);
        writeParityArtifact(*image, artifact, backend);
        return image;
    };

    Lighting3DPack noLights{};
    noLights.ambient = glm::vec4(0.f);
    gfx->setMesh3DLighting(noLights);
    gfx->setMesh3DMaterial(1.f, 0.1f);
    gfx->setMesh3DEnv(nullptr, 0.f);
    auto environmentOff = render("pbr_environment_off");
    gfx->setMesh3DEnv(environment, 1.f);
    auto           environmentOn = render("pbr_environment_on");
    const uint8_t *reflected     = pixel(*environmentOn, 32, 32);
    REQUIRE(reflected[1] > reflected[0] + 20);
    REQUIRE(imageRgbDifference(*environmentOff, *environmentOn) > 20000u);

    Lighting3DPack sun{};
    sun.ambient             = glm::vec4(0.01f, 0.01f, 0.01f, 0.f);
    sun.count               = 1;
    sun.lights[0].posRadius = glm::vec4(0.f, 0.f, 1.f, 0.f);
    sun.lights[0].color     = glm::vec4(0.9f, 0.9f, 0.9f, 1.f);
    gfx->setMesh3DLighting(sun);
    gfx->setMesh3DMaterial(0.f, 0.8f);
    gfx->setMesh3DEnv(nullptr, 0.f);
    gfx->setCloudShadows(0.f, 1.f, 0.f, 0.f, 0.f, 0.f, 0.f);
    auto cloudOff = render("pbr_cloud_shadow_off");
    gfx->setCloudShadows(1.f, 1.f, 0.f, 0.f, 0.f, 0.f, 0.f);
    auto           cloudOn  = render("pbr_cloud_shadow_on");
    const uint8_t *lit      = pixel(*cloudOff, 32, 32);
    const uint8_t *shadowed = pixel(*cloudOn, 32, 32);
    REQUIRE(lit[0] > shadowed[0] + 80);
    REQUIRE(imageRgbDifference(*cloudOff, *cloudOn) > 100000u);
}

TEST_CASE("graphics.backendParity.maskedMaterialTechniques") {
    Graphics *gfx = headlessGraphics();
    REQUIRE(gfx != nullptr);
    const float positions[] = {
        -1.f, -1.f, 0.5f, 1.f, -1.f, 0.5f, 1.f, 1.f, 0.5f, -1.f, 1.f, 0.5f,
    };
    const float normals[] = {
        0.f, 0.f, 1.f, 0.f, 0.f, 1.f, 0.f, 0.f, 1.f, 0.f, 0.f, 1.f,
    };
    const float    uvs[]       = {0.f, 0.f, 1.f, 0.f, 1.f, 1.f, 0.f, 1.f};
    const uint32_t indices[]   = {0, 2, 1, 2, 0, 3};
    Mesh          *mesh        = gfx->newMeshFromArrays(positions, normals, uvs, 4, indices, 6);
    const uint8_t  halfAlpha[] = {255, 255, 255, 128};
    Texture       *albedo      = gfx->newTexture(1, 1, halfAlpha);
    REQUIRE(mesh != nullptr);
    REQUIRE(albedo != nullptr);

    Lighting3DPack lighting{};
    lighting.ambient = glm::vec4(1.f, 1.f, 1.f, 0.f);
    gfx->setMesh3DLighting(lighting);
    gfx->setMesh3DViewProj(glm::mat4(1.f));
    gfx->setMesh3DView(glm::mat4(1.f));
    gfx->setMesh3DCameraPos(glm::vec3(0.f, 0.f, 3.f));

    auto render = [&](float cutoff, const char *technique, const char *artifact) {
        gfx->setMesh3DSurface(SurfaceMode::Masked, BlendMode::Opaque, true, false, cutoff, technique);
        Canvas *target = gfx->newCanvas(64, 64);
        REQUIRE(target != nullptr);
        gfx->begin3DFrameToCanvas(target);
        gfx->drawMesh(mesh, glm::mat4(1.f), albedo, Color(1.f));
        gfx->end3DFrameToCanvas();
        std::unique_ptr<eve::image::ImageData> image(target->newImageData());
        REQUIRE(image.get() != nullptr);
        writeParityArtifact(*image, artifact, gfx->getBackendName());
        return image;
    };

    auto cutoffKept      = render(0.4f, "cutoff", "masked_cutoff_kept");
    auto cutoffDiscarded = render(0.6f, "cutoff", "masked_cutoff_discarded");
    REQUIRE(pixel(*cutoffKept, 32, 32)[0] > 180);
    REQUIRE(pixel(*cutoffDiscarded, 32, 32)[0] < 32);

    auto visiblePixels = [](const eve::image::ImageData &image) {
        int visible = 0;
        for (int y = 0; y < 64; ++y)
            for (int x = 0; x < 64; ++x)
                if (pixel(image, x, y)[0] > 180) ++visible;
        return visible;
    };
    const int fullyCovered = visiblePixels(*cutoffKept);
    REQUIRE(fullyCovered > 3500);

    for (const char *technique : {"dither", "coverage"}) {
        auto      dithered = render(0.5f, technique, technique);
        const int visible  = visiblePixels(*dithered);
        // Alpha hashing is backend-specific. Validate partial coverage relative to the
        // rendered quad instead of a Vulkan-tuned absolute pixel count. Near-full coverage
        // (visible ~= fullyCovered) means the hash path did not discard — historically seen
        // on Dawn Metal when the hash depended only on a degenerate fragment position.
        REQUIRE(visible * 5 > fullyCovered);
        REQUIRE(visible * 20 < fullyCovered * 17);
    }
}

TEST_CASE("graphics.backendParity.surfaceBlendDepthWriteAndCulling") {
    Graphics *gfx = headlessGraphics();
    REQUIRE(gfx != nullptr);
    const float positions[] = {
        -1.f, -1.f, 0.2f, 1.f, -1.f, 0.2f, 1.f, 1.f, 0.2f, -1.f, 1.f, 0.2f,
    };
    const float normals[] = {
        0.f, 0.f, 1.f, 0.f, 0.f, 1.f, 0.f, 0.f, 1.f, 0.f, 0.f, 1.f,
    };
    const float    uvs[]          = {0.f, 0.f, 1.f, 0.f, 1.f, 1.f, 0.f, 1.f};
    const uint32_t frontIndices[] = {0, 2, 1, 2, 0, 3};
    const uint32_t backIndices[]  = {0, 1, 2, 2, 3, 0};
    Mesh          *front          = gfx->newMeshFromArrays(positions, normals, uvs, 4, frontIndices, 6);
    Mesh          *back           = gfx->newMeshFromArrays(positions, normals, uvs, 4, backIndices, 6);
    const uint8_t  halfRed[]      = {255, 0, 0, 128};
    const uint8_t  green[]        = {0, 255, 0, 255};
    const uint8_t  blue[]         = {0, 0, 255, 255};
    const uint8_t  halfGray[]     = {128, 128, 128, 128};
    Texture       *redTexture     = gfx->newTexture(1, 1, halfRed);
    Texture       *greenTexture   = gfx->newTexture(1, 1, green);
    Texture       *blueTexture    = gfx->newTexture(1, 1, blue);
    Texture       *grayTexture    = gfx->newTexture(1, 1, halfGray);
    REQUIRE(front != nullptr);
    REQUIRE(back != nullptr);
    REQUIRE(redTexture != nullptr);
    REQUIRE(greenTexture != nullptr);
    REQUIRE(blueTexture != nullptr);
    REQUIRE(grayTexture != nullptr);

    Lighting3DPack lighting{};
    lighting.ambient = glm::vec4(1.f, 1.f, 1.f, 0.f);
    gfx->setMesh3DLighting(lighting);
    gfx->setMesh3DViewProj(glm::mat4(1.f));
    gfx->setMesh3DView(glm::mat4(1.f));
    gfx->setMesh3DCameraPos(glm::vec3(0.f, 0.f, 3.f));

    auto renderCulling = [&](bool doubleSided, const char *artifact) {
        gfx->setMesh3DSurface(SurfaceMode::Opaque, BlendMode::Opaque, true, doubleSided, 0.5f, "cutoff");
        Canvas *target = gfx->newCanvas(64, 64);
        gfx->begin3DFrameToCanvas(target);
        gfx->drawMesh(back, glm::mat4(1.f), greenTexture, Color(1.f));
        gfx->end3DFrameToCanvas();
        std::unique_ptr<eve::image::ImageData> image(target->newImageData());
        REQUIRE(image.get() != nullptr);
        writeParityArtifact(*image, artifact, gfx->getBackendName());
        return image;
    };
    auto culled   = renderCulling(false, "surface_backface_culled");
    auto twoSided = renderCulling(true, "surface_double_sided");
    REQUIRE(pixel(*culled, 32, 32)[1] < 32);
    REQUIRE(pixel(*twoSided, 32, 32)[1] > 180);

    auto renderDepthWrite = [&](bool depthWrite, const char *artifact) {
        Canvas *target = gfx->newCanvas(64, 64);
        gfx->begin3DFrameToCanvas(target);
        gfx->setMesh3DSurface(SurfaceMode::Transparent, BlendMode::Alpha, depthWrite, false, 0.5f, "cutoff");
        gfx->drawMesh(front, glm::mat4(1.f), redTexture, Color(1.f));
        glm::mat4 farther(1.f);
        farther[3][2] = 0.6f;
        gfx->setMesh3DSurface(SurfaceMode::Opaque, BlendMode::Opaque, true, false, 0.5f, "cutoff");
        gfx->drawMesh(front, farther, greenTexture, Color(1.f));
        gfx->end3DFrameToCanvas();
        std::unique_ptr<eve::image::ImageData> image(target->newImageData());
        REQUIRE(image.get() != nullptr);
        writeParityArtifact(*image, artifact, gfx->getBackendName());
        return image;
    };
    auto           writesDepth = renderDepthWrite(true, "surface_transparent_depth_write");
    auto           skipsDepth  = renderDepthWrite(false, "surface_transparent_no_depth_write");
    const uint8_t *blocked     = pixel(*writesDepth, 32, 32);
    const uint8_t *overwritten = pixel(*skipsDepth, 32, 32);
    REQUIRE(blocked[0] > 80);
    REQUIRE(blocked[0] > blocked[1] + 60);
    REQUIRE(overwritten[1] > 180);
    REQUIRE(overwritten[0] < 20);

    auto renderBlend = [&](BlendMode blend, Texture *overlay, const char *artifact) {
        Canvas *target = gfx->newCanvas(64, 64);
        gfx->begin3DFrameToCanvas(target);
        glm::mat4 farther(1.f);
        farther[3][2] = 0.6f;
        gfx->setMesh3DSurface(SurfaceMode::Opaque, BlendMode::Opaque, true, false, 0.5f, "cutoff");
        gfx->drawMesh(front, farther, blueTexture, Color(1.f));
        gfx->setMesh3DSurface(SurfaceMode::Transparent, blend, false, false, 0.5f, "cutoff");
        gfx->drawMesh(front, glm::mat4(1.f), overlay, Color(1.f));
        gfx->end3DFrameToCanvas();
        std::unique_ptr<eve::image::ImageData> image(target->newImageData());
        REQUIRE(image.get() != nullptr);
        writeParityArtifact(*image, artifact, gfx->getBackendName());
        return image;
    };
    auto           additive      = renderBlend(BlendMode::Additive, redTexture, "surface_additive");
    auto           premultiplied = renderBlend(BlendMode::Premultiplied, redTexture, "surface_premultiplied");
    auto           multiply      = renderBlend(BlendMode::Multiply, grayTexture, "surface_multiply");
    const uint8_t *added         = pixel(*additive, 32, 32);
    REQUIRE(added[0] > 80);
    REQUIRE(added[2] > 180);
    const uint8_t *premul = pixel(*premultiplied, 32, 32);
    REQUIRE(premul[0] > 180);
    REQUIRE(premul[2] > 80);
    const uint8_t *multiplied = pixel(*multiply, 32, 32);
    REQUIRE(multiplied[0] < 20);
    REQUIRE(multiplied[2] > 60);
    REQUIRE(multiplied[2] < 200);
}

TEST_CASE("graphics.backendParity.alphaMaskThresholdSoftnessAndInversion") {
    Graphics *gfx = headlessGraphics();
    REQUIRE(gfx != nullptr);
    const uint8_t red[]  = {255, 0, 0, 255};
    const uint8_t ramp[] = {
        0, 0, 0, 255, 128, 128, 128, 255, 255, 255, 255, 255,
    };
    Texture *color = gfx->newTexture(1, 1, red);
    Texture *mask  = gfx->newTexture(3, 1, ramp);
    REQUIRE(color != nullptr);
    REQUIRE(mask != nullptr);
    gfx->setTextureSampler(mask, TextureSampler::nearest());
    std::unique_ptr<AlphaMask> alphaMask(gfx->newAlphaMask());
    REQUIRE(alphaMask.get() != nullptr);
    alphaMask->setThreshold(0.5f);
    alphaMask->setSoftness(0.15f);

    auto render = [&](bool inverted, const char *artifact) {
        alphaMask->setInverted(inverted);
        Canvas *canvas = gfx->newCanvas(64, 64);
        gfx->setCanvas(canvas);
        gfx->clear(Color(0.f, 0.f, 1.f, 1.f), std::nullopt, std::nullopt);
        alphaMask->draw(color, mask, 2.f, 8.f, 60.f, 48.f);
        gfx->setCanvas();
        std::unique_ptr<eve::image::ImageData> image(canvas->newImageData());
        REQUIRE(image.get() != nullptr);
        writeParityArtifact(*image, artifact, gfx->getBackendName());
        return image;
    };

    auto           normal     = render(false, "alpha_mask_normal");
    const uint8_t *normalLow  = pixel(*normal, 10, 32);
    const uint8_t *normalMid  = pixel(*normal, 32, 32);
    const uint8_t *normalHigh = pixel(*normal, 54, 32);
    REQUIRE(normalLow[2] > 240);
    REQUIRE(normalLow[0] < 15);
    REQUIRE(normalMid[0] > 80);
    REQUIRE(normalMid[2] > 80);
    REQUIRE(normalHigh[0] > 240);
    REQUIRE(normalHigh[2] < 15);

    auto           inverted     = render(true, "alpha_mask_inverted");
    const uint8_t *invertedLow  = pixel(*inverted, 10, 32);
    const uint8_t *invertedHigh = pixel(*inverted, 54, 32);
    REQUIRE(invertedLow[0] > 240);
    REQUIRE(invertedLow[2] < 15);
    REQUIRE(invertedHigh[2] > 240);
    REQUIRE(invertedHigh[0] < 15);
}
}  // namespace test_graphics_backend_parity

// Contract section: graphics display output
#include "PrivateTestScope.h"

#include "graphics/DisplayOutputEncoding.h"
// graphics_display_output.cpp
namespace test_graphics_display_output {
using eve::graphics::Color;
using eve::graphics::Graphics;
using eve::graphics::display::acesToDisplayLinear;
using eve::graphics::display::ActiveColorSpace;
using eve::graphics::display::encodeHdr10;
using eve::graphics::display::linearToPq;
using eve::graphics::display::packNits;
using eve::graphics::display::sceneResolveTint;
using eve::graphics::display::uiResolveTint;
using eve::graphics::display::unpackNits;


TEST_CASE("graphics.displayOutput.apiValidation") {
    auto *gfx = Graphics::create();
    REQUIRE(gfx != nullptr);
    if (!gfx->isHeadless()) gfx->initHeadless(64, 64);

    CHECK(gfx->setDisplayOutputMode(Graphics::DisplayOutputMode::Sdr).ok());
    CHECK(gfx->setDisplayOutputMode(Graphics::DisplayOutputMode::Auto).ok());
    CHECK_EQ(gfx->getDisplayOutputMode(), Graphics::DisplayOutputMode::Auto);

    // Vulkan accepts the preference even when the surface cannot present HDR.
    // WebGPU rejects strict HDR modes as Unsupported.
    const auto hdr10 = gfx->setDisplayOutputMode(Graphics::DisplayOutputMode::Hdr10);
    if (gfx->getBackendName() == "vulkan") {
        CHECK(hdr10.ok());
        CHECK_EQ(gfx->getDisplayOutputMode(), Graphics::DisplayOutputMode::Hdr10);
    } else {
        CHECK(!hdr10.ok());
        CHECK_EQ(gfx->getDisplayOutputMode(), Graphics::DisplayOutputMode::Auto);
    }
    // Headless has no swapchain, so active present stays SDR.
    CHECK(!gfx->isDisplayHdrActive());
    CHECK_EQ(gfx->getActiveDisplayColorSpace(), Graphics::DisplayColorSpace::Sdr);

    CHECK(gfx->setDisplayHdrCalibration(180.f, 800.f).ok());
    CHECK(std::abs(gfx->getDisplayPaperWhiteNits() - 180.f) < 1e-3f);
    CHECK(std::abs(gfx->getDisplayPeakNits() - 800.f) < 1e-3f);
    CHECK(!gfx->setDisplayHdrCalibration(NAN, 1000.f).ok());

    auto support = gfx->queryDisplayOutputSupport();
    // Headless has no present surface; windowed backends report at least SDR.
    if (gfx->isHeadless()) {
        CHECK(!support.ok());
    } else {
        REQUIRE(support.ok());
        CHECK(support.value().sdr);
    }
}
}  // namespace test_graphics_display_output

// Contract section: graphics fog
#include "PrivateTestScope.h"

#include "graphics/AtmosphereVolume.h"
#include "graphics/fog/AnalyticalVolLight.h"
#include "graphics/fog/ContinuousArt.h"
#include "graphics/fog/FogInteractor.h"
#include "graphics/fog/FogRayMarch.h"
#include "graphics/fog/FogSystem.h"
#include "graphics/fog/ProceduralDust.h"
#include "graphics/fog/RealtimeFog.h"
// graphics_fog.cpp
namespace test_graphics_fog {
// graphics_fog.cpp
using eve::graphics::AtmosphereVolume;
using eve::graphics::fog::AnalyticBeam;
using eve::graphics::fog::BeerLightCache;
using eve::graphics::fog::ContinuousArtParams;
using eve::graphics::fog::FogCflReport;
using eve::graphics::fog::FogDensityField;
using eve::graphics::fog::FogInteractor;
using eve::graphics::fog::FogProfile;
using eve::graphics::fog::FogProxyShape;
using eve::graphics::fog::FogQuality;
using eve::graphics::fog::FogRayMarch;
using eve::graphics::fog::FogRayResult;
using eve::graphics::fog::FogSolidProxy;
using eve::graphics::fog::FogSystem;
using eve::graphics::fog::FogVolumeBound;
using eve::graphics::fog::FogWorldBounds;
using eve::graphics::fog::ProceduralDust;
using eve::graphics::fog::RealtimeFog;
using eve::graphics::fog::SceneWind;

TEST_CASE("graphics_fog.scriptFactoryTransfersOwnership") {
    ssq::VM vm(1024, ssq::Libs::ALL);
    eve::ModuleManager::expose(vm);
    vm.run(vm.compileSource(R"(
        local directRejected = false;
        try { eve.FogSystem(); } catch (error) { directRejected = true; }
        if (!directRejected) throw "FogSystem factory was bypassed";
        fog <- eve.RealtimeFog().newSystem();
        if (fog.quality() != "enhanced") throw "wrong fog quality";
        fogWeak <- fog.weakref();
    )"));
    {
        auto fog = vm.find("fog");
        auto raw = fog.getHandle();
        sq_pushobject(raw, fog.getRaw());
        const auto releaseHook = sq_getreleasehook(raw, -1);
        sq_pop(raw, 1);
        REQUIRE(releaseHook != nullptr);
    }
    vm.run(vm.compileSource(R"(
        fog = null;
        collectgarbage();
        collected <- fogWeak == null;
    )"));
    REQUIRE(vm.find("collected").toBool());
}

// graphics_fog_volumetric.cpp
using eve::graphics::Volumetric;
using eve::graphics::fog::FogQuality;
using eve::graphics::fog::FogSystem;
using eve::graphics::fog::FogWorldBounds;
using eve::graphics::parity_test::headlessGraphics;

TEST_CASE("graphics_fog.syncToVolumetricInjectsMedia") {
    auto *graphics = headlessGraphics();
    REQUIRE(graphics != nullptr);

    FogSystem system;
    REQUIRE(system.setQuality(FogQuality::Fast).ok());
    FogWorldBounds bounds;
    bounds.minimum = {-4.f, 0.f, -4.f};
    bounds.maximum = {4.f, 4.f, 4.f};
    REQUIRE(system.configureDomain(8, 6, 8, bounds).ok());
    REQUIRE(system.seedHeightFog(1.0f, 0.f, 0.3f, 0.2f).ok());

    Volumetric volume(graphics);
    volume.setMode("froxel");
    volume.setCamera(0.f, 3.f, 8.f, 0.f, 1.f, 0.f, 0.f, 1.f, 0.f, 55.f, 1.777f, 0.1f, 40.f);
    volume.configureFroxelGrid(16, 9, 16, 0.1f, 40.f);

    auto *atmosphere = volume.getAtmosphereVolume();
    REQUIRE(atmosphere != nullptr);
    atmosphere->at(8, 4, 4).extinction = 0.7f;
    const glm::mat4 camera             = volume.getInvViewProj();
    volume.setInvViewProj(glm::mat4(0.f));
    REQUIRE(!system.syncToVolumetric(&volume, glm::vec3(0.2f, 1.f, 0.1f), glm::vec3(1.f), 1.2f).ok());
    REQUIRE_EQ(atmosphere->getWidth(), 16);
    REQUIRE_EQ(atmosphere->at(8, 4, 4).extinction, 0.7f);
    volume.setInvViewProj(camera);

    auto written = system.syncToVolumetric(&volume, glm::vec3(0.2f, 1.f, 0.1f), glm::vec3(1.f), 1.2f);
    REQUIRE(written.ok());
    CHECK(written.value() > 0);
    CHECK(volume.getAtmosphereVolume() != nullptr);
    CHECK(volume.getAtmosphereVolume()->getFroxelCount() > 0u);
    // upload must succeed after sync (atlas cols/rows follow configureFroxelGrid).
    volume.uploadFroxel(graphics);

    CHECK(!system.syncToVolumetric(nullptr, glm::vec3(0.f, 1.f, 0.f), glm::vec3(1.f), 1.f).ok());
}

TEST_CASE("graphics_fog.injectToVolumetricKeepsHeightFog") {
    auto *graphics = headlessGraphics();
    REQUIRE(graphics != nullptr);

    FogSystem system;
    REQUIRE(system.setQuality(FogQuality::Fast).ok());
    FogWorldBounds bounds;
    bounds.minimum = {-4.f, 0.f, -4.f};
    bounds.maximum = {4.f, 4.f, 4.f};
    REQUIRE(system.configureDomain(8, 6, 8, bounds).ok());
    REQUIRE(system.seedHeightFog(1.0f, 0.f, 0.3f, 0.2f).ok());

    Volumetric volume(graphics);
    volume.setMode("froxel");
    volume.setCamera(0.f, 3.f, 8.f, 0.f, 1.f, 0.f, 0.f, 1.f, 0.f, 55.f, 1.777f, 0.1f, 40.f);
    volume.configureFroxelGrid(16, 9, 16, 0.1f, 40.f);
    volume.injectFroxelHeightFog(0.035f, 0.72f, 0.82f, 0.98f, 0.f, 0.16f, -2.f, 10.f);
    const float before = volume.getAtmosphereVolume()->at(8, 4, 8).extinction;
    CHECK(before > 0.f);

    auto written = system.injectToVolumetric(&volume);
    REQUIRE(written.ok());
    CHECK(volume.getAtmosphereVolume()->at(8, 4, 8).extinction >= before);
    volume.integrateFroxel(0.55f, 0.62f, 0.78f, 1.f);
    volume.uploadFroxel(graphics);

    CHECK(!system.injectToVolumetric(nullptr).ok());
}
}  // namespace test_graphics_fog

// Contract section: graphics gbuffer depth
#include "PrivateTestScope.h"

#include <glm/gtc/matrix_transform.hpp>
#include "Fixtures.h"
// graphics_gbuffer_depth.cpp
namespace test_graphics_gbuffer_depth {
TEST_CASE("graphics.gbufferPlaneDepthMatchesCameraRay") {
    eve::graphics::Graphics *gfx = nullptr;
    openHeadlessGfx(gfx, 160, 120);
    const float    positions[] = {-30, 0, -20, 30, 0, -20, 30, 0, 10, -30, 0, 10};
    const float    normals[]   = {0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0};
    const float    uv[]        = {0, 0, 1, 0, 1, 1, 0, 1};
    const uint32_t indices[]   = {0, 2, 1, 0, 3, 2};
    auto          *mesh        = gfx->newMeshFromArrays(positions, normals, uv, 4, indices, 6);
    REQUIRE(mesh != nullptr);
    const glm::vec3 eye(0, 7, 16);
    const auto      view       = glm::lookAtRH(eye, glm::vec3(0), glm::vec3(0, 1, 0));
    const auto      projection = eve::graphics::perspectiveVulkanRH_ZO(glm::radians(55.f), 160.f / 120.f, 0.1f, 100.f);
    const auto      vp         = projection * view;
    gfx->beginGBufferPass(160, 120);
    gfx->drawMeshGBuffer(mesh, vp, glm::mat4(1.f), 0.1f, 100.f);
    gfx->endGBufferPass();
    std::unique_ptr<eve::image::ImageData> depth(gfx->readGBufferToImageData("depth"));
    REQUIRE(depth != nullptr);
    const auto inverse = glm::inverse(vp);
    // Ground depth depends on the camera ray, not the triangle diagonal or
    // perspective interpolation of vertex z/w. RGBA8 readback allows 2 LSB.
    for (int y : {60, 75, 90}) {
        for (int x : {45, 80, 115}) {
            auto        farPoint  = inverse * glm::vec4((x + 0.5f) / 80.f - 1.f, (y + 0.5f) / 60.f - 1.f, 1, 1);
            const auto  direction = glm::vec3(farPoint) / farPoint.w - eye;
            const auto  hit       = eye + direction * (-eye.y / direction.y);
            const float viewDepth = -(view * glm::vec4(hit, 1)).z;
            const float expected  = (viewDepth - 0.1f) / 99.9f;
            const float actual    = depth->getPixel(x, y).r;
            CHECK(std::fabs(actual - expected) <= 2.f / 255.f);
        }
    }
}

TEST_CASE("graphics.gbufferInstancedOpaqueMatchesIndividualDraws") {
    eve::graphics::Graphics* gfx = nullptr;
    openHeadlessGfx(gfx, 160, 120);
    const float    positions[] = {-0.04f, -0.04f, 0.5f, 0.04f, -0.04f, 0.5f, 0.04f, 0.04f, 0.5f, -0.04f, 0.04f, 0.5f};
    const float    normals[]   = {0.6f, 0.f, 0.8f, 0.6f, 0.f, 0.8f, 0.6f, 0.f, 0.8f, 0.6f, 0.f, 0.8f};
    const float    uv[]        = {0.f, 0.f, 1.f, 0.f, 1.f, 1.f, 0.f, 1.f};
    const uint32_t indices[]   = {0, 2, 1, 0, 3, 2};
    auto*          meshA       = gfx->newMeshFromArrays(positions, normals, uv, 4, indices, 6);
    auto*          meshB       = gfx->newMeshFromArrays(positions, normals, uv, 4, indices, 6);
    REQUIRE(meshA != nullptr);
    REQUIRE(meshB != nullptr);
    const uint8_t white[] = {255, 255, 255, 255};
    auto*         texture = gfx->newTexture(1, 1, white);
    REQUIRE(texture != nullptr);

    auto draw = [&](bool alternateMeshes) {
        gfx->beginGBufferPass(160, 120);
        for (int i = 0; i < 128; ++i) {
            glm::mat4 model = glm::translate(
                glm::mat4(1.f), glm::vec3(-0.9f + float(i % 16) * 0.12f, -0.84f + float(i / 16) * 0.24f, 0.f));
            model      = glm::scale(model, glm::vec3(0.9f, 1.f, 1.2f));
            auto* mesh = alternateMeshes && (i & 1) ? meshB : meshA;
            gfx->drawMeshGBuffer(mesh, model, model, 0.1f, 100.f, texture, (i & 1) ? 0.f : 1.f, 0.f,
                                 (i & 1) ? 1.f : 0.f);
        }
        gfx->endGBufferPass();
        return std::unique_ptr<eve::image::ImageData>(gfx->readGBufferToImageData("albedo"));
    };
    auto individual = draw(true);
    auto instanced  = draw(false);
    auto normal     = std::unique_ptr<eve::image::ImageData>(gfx->readGBufferToImageData("normal"));
    auto emissive   = std::unique_ptr<eve::image::ImageData>(gfx->readGBufferToImageData("emissive"));
    REQUIRE(individual != nullptr);
    REQUIRE(instanced != nullptr);
    REQUIRE(normal != nullptr);
    REQUIRE(emissive != nullptr);
    float maxDifference = 0.f;
    float maxNormalR    = 0.f;
    float maxNormalB    = 0.f;
    float maxEmissive   = 0.f;
    int   coloredPixels = 0;
    for (int y = 0; y < 120; ++y) {
        for (int x = 0; x < 160; ++x) {
            const auto a  = individual->getPixel(x, y);
            const auto b  = instanced->getPixel(x, y);
            maxDifference = std::max({maxDifference, std::fabs(a.r - b.r), std::fabs(a.g - b.g), std::fabs(a.b - b.b),
                                      std::fabs(a.a - b.a)});
            if (a.r > 0.5f || a.b > 0.5f) {
                ++coloredPixels;
                const auto n = normal->getPixel(x, y);
                maxNormalR   = std::max(maxNormalR, n.r);
                maxNormalB   = std::max(maxNormalB, n.b);
            }
            const auto e = emissive->getPixel(x, y);
            maxEmissive  = std::max({maxEmissive, e.r, e.g, e.b});
        }
    }
    CHECK(coloredPixels > 100);
    CHECK(maxDifference <= 2.f / 255.f);
    CHECK(maxNormalR > 0.85f);
    CHECK(maxNormalB > 0.82f);
    CHECK(maxEmissive <= 1.f / 255.f);
}
}  // namespace test_graphics_gbuffer_depth

// Contract section: graphics headless
#include "PrivateTestScope.h"

// graphics_headless.cpp
namespace test_graphics_headless {
using namespace eve::graphics;

namespace {

bool expectException(const std::function<void()> &fn) {
    try {
        fn();
    } catch (const eve::Exception &) {
        return true;
    }
    return false;
}

}  // namespace

// initHeadless is re-entrant (the shared Graphics singleton persists across
// test cases): a second call updates the viewport instead of throwing.
TEST_CASE("graphics.headless.initCanvasDrawAndErrors") {
    auto *gfx = Graphics::create();
    REQUIRE(gfx != nullptr);

    // Invalid sizes and double-init must throw.
    CHECK(expectException([&] { gfx->initHeadless(0, 240); }));
    CHECK(expectException([&] { gfx->initHeadless(320, -1); }));

    gfx->initHeadless(320, 240);
    CHECK(gfx->isHeadless());
    const std::string backend          = gfx->getBackendName();
    const bool        supportedBackend = backend == "vulkan" || backend == "webgpu";
    CHECK(supportedBackend);
    CHECK(gfx->getWidth() == 320);
    CHECK(gfx->getHeight() == 240);
    // Re-entrant initHeadless resizes the logical viewport.
    gfx->initHeadless(640, 480);
    CHECK(gfx->getWidth() == 640);
    CHECK(gfx->getHeight() == 480);
    gfx->initHeadless(320, 240);
    CHECK(gfx->getWidth() == 320);
    CHECK(gfx->getHeight() == 240);

    // Render a solid rect into an offscreen canvas and read it back.
    Canvas *rt = gfx->newCanvas(64, 64);
    REQUIRE(rt != nullptr);

    gfx->setCanvas(rt);
    gfx->clear(Color(0.f, 0.f, 0.f, 1.f), std::nullopt, std::nullopt);
    // RGBA-float overload matches the script-facing drawSolidRect name.
    gfx->drawSolidRect(8.f, 8.f, 32.f, 32.f, 1.f, 0.f, 0.f, 1.f);
    gfx->setCanvas();

    std::unique_ptr<eve::image::ImageData> img(rt->newImageData());
    REQUIRE(img.get() != nullptr);
    const int w = img->getWidth();
    const int h = img->getHeight();
    REQUIRE(w == 64);
    REQUIRE(h == 64);
    const auto *px = static_cast<const unsigned char *>(img->getData());

    int lit = 0;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const unsigned char *p = px + (static_cast<size_t>(y) * w + x) * 4;
            if (p[0] > 128 && p[1] < 64 && p[2] < 64) ++lit;
        }
    }
    CHECK(lit > 0);  // the red rectangle was rendered into the canvas

    // Background stays the clear color outside the rect.
    const unsigned char *corner = px + (size_t(1) * w + 1) * 4;
    CHECK(corner[0] < 32);
    CHECK(corner[1] < 32);
    CHECK(corner[2] < 32);

    // present() must be a no-op (no swapchain), not a crash; drawing after
    // present also stays valid.
    gfx->present();
    const uint8_t white[4] = {255, 255, 255, 255};
    Texture      *tex      = gfx->newTexture(1, 1, white);
    REQUIRE(tex != nullptr);
    // RGBA-float overload matches the script-facing drawTexturedRect name.
    gfx->drawTexturedRect(tex, 0.f, 0.f, 16.f, 16.f, 1.f, 1.f, 1.f, 1.f);
    gfx->present();
    gfx->clearScreen();
}
}  // namespace test_graphics_headless

// Contract section: graphics map fog
#include "PrivateTestScope.h"

#include "graphics/Color.h"
#include "graphics/MapFog.h"
// graphics_map_fog.cpp
namespace test_graphics_map_fog {
using eve::graphics::Color;
using eve::graphics::Graphics;
using eve::graphics::MapFog;
using eve::graphics::Texture;
using eve::graphics::parity_test::headlessGraphics;

namespace {

const uint8_t *pixel(eve::image::ImageData &img, int x, int y) {
    return static_cast<const uint8_t *>(img.getData()) + size_t((y * img.getWidth() + x) * 4);
}

}  // namespace

TEST_CASE("graphics.mapFog.unlockedCellsStayClear") {
    Graphics *gfx = headlessGraphics();
    REQUIRE(gfx != nullptr);

    // 2x1 mask: left fogged (R=0), right unlocked (R=1).
    const std::vector<uint8_t> maskRgba = {
        0,   0, 0, 255,  // fogged
        255, 0, 0, 255,  // unlocked
    };
    Texture *mask = gfx->newTexture(2, 1, maskRgba.data());
    REQUIRE(mask != nullptr);

    std::unique_ptr<MapFog> fog(gfx->newMapFog());
    REQUIRE(fog.get() != nullptr);
    fog->setMaskTexture(mask);
    fog->setCloudTexture(fog->makeCloudTexture(64));
    fog->setTime(0.25f);
    fog->setShadowEnabled(false);
    fog->setFogAlpha(1.f);
    fog->setFogColor(1.f, 1.f, 1.f);
    fog->setDistort(0.f);
    fog->setEdgeSoftness(0.05f);

    auto *canvas = gfx->newCanvas(64, 32);
    REQUIRE(canvas != nullptr);
    gfx->setCanvas(canvas);
    gfx->clear(Color(0.f, 0.f, 1.f, 1.f), std::nullopt, std::nullopt);
    fog->draw(0.f, 0.f, 64.f, 32.f);
    gfx->setCanvas();

    std::unique_ptr<eve::image::ImageData> image(canvas->newImageData());
    REQUIRE(image.get() != nullptr);

    const uint8_t *left  = pixel(*image, 8, 16);
    const uint8_t *right = pixel(*image, 56, 16);

    // Fogged side should no longer be pure background blue.
    CHECK(int(left[0]) > int(right[0]) + 40);
    // Unlocked side should remain close to the clear blue background.
    CHECK(int(right[2]) > 200);
    CHECK(int(right[0]) < 40);
}

TEST_CASE("graphics.mapFog.makeCloudTextureIsRepeatable") {
    Graphics *gfx = headlessGraphics();
    REQUIRE(gfx != nullptr);
    std::unique_ptr<MapFog> fog(gfx->newMapFog());
    REQUIRE(fog.get() != nullptr);
    Texture *cloud = fog->makeCloudTexture(32);
    REQUIRE(cloud != nullptr);
    CHECK(cloud->getWidth() == 32);
    CHECK(cloud->getHeight() == 32);
    fog->setCloudTiling(2.f, 3.f);
    fog->setCloudSpeed(0.01f, 0.02f);
    CHECK(fog->getCloudTileA() == 2.f);
    CHECK(fog->getCloudTileB() == 3.f);
}
}  // namespace test_graphics_map_fog

// Contract section: graphics pbr surface
#include "PrivateTestScope.h"

#include "graphics/PbrSurface.h"
// graphics_pbr_surface.cpp
namespace test_graphics_pbr_surface {
using namespace eve::graphics;
TEST_CASE("graphics.pbrSurface.atomicValidationAndAbsentBackend") {
    Material   material;
    PbrSurface surface;
    surface.specularFactor = .25f;
    REQUIRE(material.setPbrSurface(surface).ok());
    material.setShadingModel("unlit");
    REQUIRE(!material.getReceiveLight());
    material.setShadingModel("pbr");
    REQUIRE(material.getReceiveLight());
    surface.specularFactor = 2;
    REQUIRE(!material.setPbrSurface(surface).ok());
    REQUIRE_EQ(material.pbrSurface().specularFactor, .25f);
    surface.specularFactor       = .5f;
    surface.textures[0].rotation = std::numeric_limits<float>::quiet_NaN();
    REQUIRE(!validatePbrSurface(surface).ok());
    auto *gfx = Graphics::create();
    REQUIRE(gfx->Graphics::setMesh3DPbrSurface(nullptr).ok());
    surface = PbrSurface{};
    REQUIRE(!gfx->Graphics::setMesh3DPbrSurface(&surface).ok());
}


TEST_CASE("graphics.pbrSurface.extensionFactorsAndUvChangePixels") {
    auto *gfx = Graphics::create();
    REQUIRE(gfx != nullptr);
    gfx->initHeadless(128, 128);
    auto *canvas = gfx->newCanvas(128, 128);
    REQUIRE(canvas != nullptr);
    const float    positions[] = {-.9f, -.9f, .5f, .9f, -.9f, .5f, .9f, .9f, .5f, -.9f, .9f, .5f};
    const float    normals[]   = {0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1};
    const float    uv[]        = {.1f, .1f, .1f, .1f, .1f, .1f, .1f, .1f};
    const float    uv1[]       = {.9f, .1f, .9f, .1f, .9f, .1f, .9f, .1f};
    const uint32_t indices[]   = {0, 2, 1, 0, 3, 2};
    auto          *mesh        = gfx->newMeshFromArrays(positions, normals, uv, 4, indices, 6);
    REQUIRE(mesh != nullptr);
    REQUIRE(mesh->setTexcoordSet(1, uv1).ok());
    gfx->setMesh3DViewProj(glm::mat4(1));
    gfx->setMesh3DView(glm::mat4(1));
    gfx->setMesh3DCameraPos({-.4f, .3f, 2});
    Lighting3DPack lighting{};
    lighting.count               = 1;
    lighting.ambient             = {.15f, .15f, .15f, 0};
    lighting.lights[0].posRadius = {.8f, .1f, .4f, 0};
    lighting.lights[0].color     = {2, 2, 2, 0};
    auto render                  = [&](const PbrSurface &s) {
        gfx->begin3DFrameToCanvas(canvas);
        gfx->setMesh3DLighting(lighting);
        gfx->setMesh3DMaterial(.8f, .75f);
        gfx->setMesh3DSurface(SurfaceMode::Opaque, BlendMode::Opaque, true, true, .5f, "cutoff");
        REQUIRE(gfx->setMesh3DPbrSurface(&s).ok());
        gfx->drawMesh(mesh, glm::mat4(1), nullptr, Color(.8f, .6f, .4f, 1));
        REQUIRE(gfx->setMesh3DPbrSurface(nullptr).ok());
        gfx->end3DFrameToCanvas();
        std::unique_ptr<eve::image::ImageData> pixels(canvas->newImageData());
        REQUIRE(pixels != nullptr);
        const auto *data = static_cast<const unsigned char *>(pixels->getData());
        return std::vector<unsigned char>(data, data + 128 * 128 * 4);
    };
    auto difference = [](const auto &a, const auto &b) {
        size_t changed = 0;
        for (size_t i = 0; i < a.size(); i += 4)
            if (std::abs(int(a[i]) - int(b[i])) + std::abs(int(a[i + 1]) - int(b[i + 1])) +
                    std::abs(int(a[i + 2]) - int(b[i + 2])) >
                0)
                ++changed;
        return changed;
    };
    PbrSurface base;
    base.vegetationColor.backfaceNormalMode = PbrVegetationBackfaceNormalMode::Same;
    const auto reference                    = render(base);
    for (int extension = 0; extension < 6; extension++) {
        auto s = base;
        if (extension == 0) s.specularFactor = 0;
        if (extension == 1) {
            s.anisotropyStrength = .6f;
            s.anisotropyRotation = .6f;
        }
        if (extension == 2) {
            s.clearcoatFactor    = 1;
            s.clearcoatRoughness = .2f;
        }
        if (extension == 3) {
            s.emissive         = {.15f, .02f, .01f};
            s.emissiveStrength = 3;
        }
        if (extension == 4) s.ior = 2.5f;
        if (extension == 5) s.unlit = true;
        auto pixels = render(s);
        std::fprintf(stderr, "PBR extension %d changed %zu pixels\n", extension, difference(reference, pixels));
        REQUIRE(difference(reference, pixels) > 100);
    }
    const uint8_t colors[] = {255, 0, 0, 255, 0, 255, 0, 255};
    auto         *texture  = gfx->newTexture(2, 1, colors);
    REQUIRE(texture != nullptr);
    auto s                  = base;
    s.unlit                 = true;
    s.textures[0].texture   = texture;
    s.textures[0].minFilter = 9728;
    s.textures[0].magFilter = 9728;
    // Begin with the vertex UV0 path so the first UV1 draw also exercises buffer growth.
    auto red               = render(s);
    s.textures[0].texcoord = 1;
    const auto firstGreen  = render(s);
    s.textures[0].texcoord = 0;
    REQUIRE_EQ(difference(red, render(s)), size_t(0));
    s.textures[0].texcoord = 1;
    auto         green     = render(s);
    const size_t center    = (64 * 128 + 64) * 4;
    std::fprintf(stderr, "PBR UV0 RGB=%u,%u,%u UV1 RGB=%u,%u,%u changed=%zu\n", unsigned(red[center]),
                 unsigned(red[center + 1]), unsigned(red[center + 2]), unsigned(green[center]),
                 unsigned(green[center + 1]), unsigned(green[center + 2]), difference(red, green));

    s.textures[0].texcoord = 0;
    s.textures[0].offset   = {.8f, 0};
    auto transformed       = render(s);
    std::fprintf(stderr, "PBR first UV1 RGB=%u,%u,%u transformed UV0 RGB=%u,%u,%u\n", unsigned(firstGreen[center]),
                 unsigned(firstGreen[center + 1]), unsigned(firstGreen[center + 2]), unsigned(transformed[center]),
                 unsigned(transformed[center + 1]), unsigned(transformed[center + 2]));
    REQUIRE(difference(red, green) > 1000);
    REQUIRE_EQ(difference(firstGreen, green), size_t(0));
    REQUIRE_EQ(difference(green, transformed), size_t(0));
    // Every frame owns its parameter and descriptor snapshot; repeated changes must stay deterministic.
    s.textures[0].offset = {0, 0};
    REQUIRE_EQ(difference(red, render(s)), size_t(0));
    REQUIRE_EQ(difference(reference, render(base)), size_t(0));
    // Channel semantics are observable: each texture role is compared against an absent binding.
    const uint8_t sample[] = {30, 190, 90, 80};
    auto         *map      = gfx->newTexture(1, 1, sample);
    REQUIRE(map != nullptr);
    for (size_t role = 0; role < 11; role++) {
        auto plain                   = base;
        plain.emissive               = {.2f, .2f, .2f};
        plain.clearcoatFactor        = 1;
        plain.clearcoatRoughness     = .5f;
        plain.anisotropyStrength     = .8f;
        const auto without           = render(plain);
        plain.textures[role].texture = map;
        auto with                    = render(plain);
        std::fprintf(stderr, "PBR texture %zu changed %zu pixels\n", role, difference(without, with));
        REQUIRE(difference(without, with) > 100);
    }
    // Deferred backends must snapshot the scalar material state for each draw.
    // Changing the second draw must not retroactively shade the first one.
    auto *isolatedCanvas = gfx->newCanvas(128, 128);
    auto *pairedCanvas   = gfx->newCanvas(128, 128);
    REQUIRE(isolatedCanvas != nullptr);
    REQUIRE(pairedCanvas != nullptr);
    glm::mat4 leftModel(.45f);
    leftModel[3] = {-0.5f, 0.f, 0.f, 1.f};
    glm::mat4 rightModel(.45f);
    rightModel[3] = {0.5f, 0.f, 0.f, 1.f};
    auto drawPair = [&](Canvas *target, bool includeRight) {
        gfx->begin3DFrameToCanvas(target);
        gfx->setMesh3DLighting(lighting);
        gfx->setMesh3DSurface(SurfaceMode::Opaque, BlendMode::Opaque, true, true, .5f, "cutoff");
        REQUIRE(gfx->setMesh3DPbrSurface(&base).ok());
        gfx->setMesh3DMaterial(0.f, 1.f);
        gfx->drawMesh(mesh, leftModel, nullptr, Color(.8f, .6f, .4f, 1));
        if (includeRight) {
            auto alteredLighting            = lighting;
            alteredLighting.ambient         = {.8f, .1f, .1f, 0.f};
            alteredLighting.lights[0].color = {.1f, 2.f, .1f, 0.f};
            gfx->setMesh3DLighting(alteredLighting);
            gfx->setMesh3DCameraPos({.8f, -.6f, 1.2f});
            gfx->setMesh3DMaterial(1.f, .1f);
            gfx->drawMesh(mesh, rightModel, nullptr, Color(.8f, .6f, .4f, 1));
        }
        REQUIRE(gfx->setMesh3DPbrSurface(nullptr).ok());
        gfx->end3DFrameToCanvas();
        std::unique_ptr<eve::image::ImageData> image(target->newImageData());
        REQUIRE(image != nullptr);
        const auto *bytes = static_cast<const unsigned char *>(image->getData());
        return std::vector<unsigned char>(bytes, bytes + 128 * 128 * 4);
    };
    const auto   isolated   = drawPair(isolatedCanvas, false);
    const auto   paired     = drawPair(pairedCanvas, true);
    const size_t leftCenter = (64 * 128 + 32) * 4;
    for (size_t channel = 0; channel < 3; ++channel)
        REQUIRE_EQ(isolated[leftCenter + channel], paired[leftCenter + channel]);
    gfx->setMesh3DLighting(lighting);
    gfx->setMesh3DCameraPos({-.4f, .3f, 2});
    const uint16_t joints[]  = {203, 0, 0, 0, 203, 0, 0, 0, 203, 0, 0, 0, 203, 0, 0, 0};
    const float    weights[] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
    REQUIRE(gfx->setMeshSkinningData(mesh, joints, weights, 4));
    std::vector<float> palette(204 * 16, 0);
    for (int j = 0; j < 204; j++)
        for (int k : {0, 5, 10, 15}) palette[j * 16 + k] = 1;
    palette[203 * 16 + 12] = .3f;
    REQUIRE(mesh->setSkinPalette(palette.data(), 204).ok());
    REQUIRE(difference(reference, render(base)) > 100);
}
}  // namespace test_graphics_pbr_surface

// Contract section: graphics raytracing alignment
#include "PrivateTestScope.h"

#include "graphics/IRayTracing.h"
// graphics_raytracing_alignment.cpp
namespace test_graphics_raytracing_alignment {
TEST_CASE("graphics.raytracing.reflectionHitVisibility") {
    using namespace eve::graphics;
    REQUIRE(eve::image::Image::create() != nullptr);
    auto *gfx = Graphics::create();
    gfx->initHeadless(64, 64);
    auto *rt = eve::cap::query<IRayTracing>();
    if (!rt || !rt->isAvailable()) {
        std::fprintf(stderr, "RT pixel probe: hardware/provider unavailable; no GPU output assertion executed\n");
        return;
    }

    // A tilted mirror reflects an off-center sample towards a translated vertical
    // triangle. Identity projection makes projected hit coordinates observable.
    const float    positions[] = {0.f, -2.f, -2.f, 0.f, 2.f, -2.f, 0.f, 0.f, 2.f};
    const uint32_t indices[]   = {0, 1, 2};
    rt->clearScene();
    auto added =
        rt->addTriangleMesh(positions, 3, indices, 3, glm::translate(glm::mat4(1.f), glm::vec3(0.5f, 0.f, 0.f)));
    REQUIRE(added.ok());
    auto built = rt->rebuildScene();
    REQUIRE(built.ok());

    std::vector<uint8_t> scene(64 * 64 * 4, 255);
    std::vector<uint8_t> normals(64 * 64 * 4, 255);
    for (int i = 0; i < 64 * 64; ++i) {
        scene[i * 4] = scene[i * 4 + 1] = 0;
        normals[i * 4] = normals[i * 4 + 2] = 218;
        normals[i * 4 + 1]                  = 128;
        normals[i * 4 + 3]                  = 56;  // smooth metal: packed G-buffer PBR
    }
    for (int y = 16; y <= 20; ++y)
        for (int x = 46; x <= 50; ++x) {
            scene[(y * 64 + x) * 4]     = 255;
            scene[(y * 64 + x) * 4 + 2] = 0;
        }
    auto *color = gfx->newTexture(64, 64, scene.data());
    auto *dest  = gfx->newHDRCanvas(64, 64);
    for (int variant : {0, 1, 2}) {
        const bool occluded   = variant == 1;
        const bool dielectric = variant == 2;
        if (dielectric)
            for (int i = 0; i < 64 * 64; ++i) normals[i * 4 + 3] = 0;
        auto                *normal = gfx->newTexture(64, 64, normals.data());
        std::vector<uint8_t> depths(64 * 64 * 4, 255);
        depths[(18 * 64 + 21) * 4] = 64;
        for (int y = 16; y <= 20; ++y)
            for (int x = 46; x <= 50; ++x) depths[(y * 64 + x) * 4] = occluded ? 26 : 64;
        auto       *depth   = gfx->newTexture(64, 64, depths.data());
        const float centerX = 21.5f / 64.f * 2.f - 1.f;
        const float centerY = 18.5f / 64.f * 2.f - 1.f;
        auto        applied = rt->applyReflections(gfx, color, depth, normal, dest, glm::mat4(1.f), glm::mat4(1.f),
                                                   glm::vec3(centerX, centerY, 1.f));
        REQUIRE(applied.ok());
        REQUIRE(applied.code() != eve::StatusCode::NoOp);
        std::unique_ptr<eve::image::ImageData> image(dest->newHDRImageData());
        REQUIRE(image != nullptr);
        const auto pixel = image->getPixel(21, 18);
        if (occluded) {
            REQUIRE(pixel.a < 0.1f);
        } else if (dielectric) {
            REQUIRE(pixel.a > 0.02f);
            REQUIRE(pixel.a < 0.06f);
            REQUIRE(std::abs(pixel.r - pixel.a) < 0.002f);
        } else {
            REQUIRE(pixel.a > 0.9f);
            REQUIRE(pixel.r > 0.9f);
            REQUIRE(pixel.g < 0.1f);
        }
    }
    rt->clearScene();
}
}  // namespace test_graphics_raytracing_alignment

#include "window/Window.h"

TEST_CASE("graphics.raytracing.path_scene.pending_frame_preserves_snapshot") {
    using namespace eve::graphics;
    REQUIRE(eve::image::Image::create() != nullptr);
    auto                       *window = eve::window::Window::create();
    auto                       *gfx    = Graphics::create();
    eve::window::WindowSettings settings;
    settings.width  = 128;
    settings.height = 128;
    REQUIRE(window->setWindowSettings(settings));
    auto *rt = eve::cap::query<IRayTracing>();
    if (!rt || !rt->isAvailable()) {
        std::fprintf(stderr, "Pending-frame path probe: hardware/provider unavailable\n");
        return;
    }
    const std::array<glm::vec3, 3> positions{{{-3.f, -3.f, 0.5f}, {3.f, -3.f, 0.5f}, {0.f, 3.f, 0.5f}}};
    const std::array<uint32_t, 3>  indices{0, 1, 2};
    PathGeometry                   geometry{positions, {}, indices, 0};
    PathInstance                   instance;
    PathMaterial                   material;
    material.emission = {0.25f, 0.5f, 1.f};
    PathSceneDescription scene{std::span(&geometry, 1), std::span(&instance, 1), std::span(&material, 1)};
    auto                 prepared = rt->preparePathScene(gfx, scene);
    REQUIRE(prepared.ok());
    auto          activeScene = prepared.value();
    auto         *dest        = gfx->newHDRCanvas(16, 16);
    PathTraceView view;
    view.eye        = {0.f, 0.f, -1.f};
    view.maxBounces = 0;
#ifndef EVENGINE_WEBGPU
    auto *vkGraphics = dynamic_cast<eve::graphics::vulkan::Graphics *>(gfx);
    REQUIRE(vkGraphics != nullptr);
    REQUIRE(vkGraphics->recordingPresentSequence() == 0);
    const auto priorSubmission = vkGraphics->submittedPresentSequence();
#endif
    auto output = rt->preparePathFrame(activeScene, 16, 16);
    REQUIRE(output.ok());
    gfx->setScreenReadbackEnabled(true);
    gfx->begin3DFrame();
#ifndef EVENGINE_WEBGPU
    const auto firstSequence = vkGraphics->recordingPresentSequence();
    REQUIRE(firstSequence > priorSubmission);
    REQUIRE(vkGraphics->submittedPresentSequence() == priorSubmission);
#endif
    auto rejectedPrepare = rt->preparePathScene(gfx, scene);
    REQUIRE(!rejectedPrepare.ok());
    auto rejectedUpdate = rt->updatePathInstances(activeScene, scene.instances);
    REQUIRE(!rejectedUpdate.ok());
    auto rejectedRender = rt->renderPaths(activeScene, dest, view);
    REQUIRE(!rejectedRender.ok());
    gfx->setCanvas(dest);
    gfx->setCanvas(nullptr);
    auto recorded = rt->recordPathFrame(activeScene, output.value(), view);
    REQUIRE(recorded.ok());
    auto duplicate = rt->recordPathFrame(activeScene, output.value(), view);
    REQUIRE(!duplicate.ok());
    gfx->drawTexturedRectShaderUV(recorded.value(), nullptr, 0.f, 0.f, 128.f, 128.f, 0.f, 0.f, 1.f, 1.f,
                                  Color(1.f, 1.f, 1.f, 1.f));
    gfx->present();
    const auto displayed = gfx->getPixel(64, 64);
    REQUIRE(displayed.b > 0.9f);
    REQUIRE(displayed.g > displayed.r);
    REQUIRE(displayed.b > displayed.g);
#ifndef EVENGINE_WEBGPU
    REQUIRE(vkGraphics->recordingPresentSequence() == 0);
    REQUIRE(vkGraphics->submittedPresentSequence() == firstSequence);
    auto sequence = firstSequence;
    for (int frame = 0; frame < 4; ++frame) {
        if (frame == 2) {
            material.roughness = 0.7f;
            auto replacement   = rt->preparePathScene(gfx, scene);
            REQUIRE(replacement.ok());
            activeScene         = replacement.value();
            auto replacedOutput = rt->preparePathFrame(activeScene, 16, 16);
            REQUIRE(replacedOutput.ok());
            REQUIRE(replacedOutput.value().generation != output.value().generation);
            output = std::move(replacedOutput);
        }
        auto reused = rt->preparePathFrame(activeScene, 16, 16);
        REQUIRE(reused.ok());
        REQUIRE(reused.value().generation == output.value().generation);
        view.firstSample = view.historySamples = uint32_t(frame < 2 ? frame + 1 : frame - 2);
        view.denoise                           = frame % 2 ? PathDenoise::Spatial : PathDenoise::None;
        gfx->begin3DFrame();
        const auto next = vkGraphics->recordingPresentSequence();
        REQUIRE(next > sequence);
        REQUIRE(vkGraphics->submittedPresentSequence() == sequence);
        gfx->setCanvas(dest);
        gfx->setCanvas(nullptr);
        auto continued = rt->recordPathFrame(activeScene, output.value(), view);
        REQUIRE(continued.ok());
        if (view.denoise == PathDenoise::None) REQUIRE(continued.value() == recorded.value());
        gfx->drawTexturedRectShaderUV(continued.value(), nullptr, 0.f, 0.f, 128.f, 128.f, 0.f, 0.f, 1.f, 1.f,
                                      Color(1.f, 1.f, 1.f, 1.f));
        gfx->present();
        REQUIRE(gfx->getPixel(64, 64).b > 0.9f);
        REQUIRE(vkGraphics->submittedPresentSequence() == next);
        sequence = next;
    }
#endif
    auto resized = rt->preparePathFrame(activeScene, 32, 32);
    REQUIRE(resized.ok());
    REQUIRE(resized.value().generation != output.value().generation);
    gfx->begin3DFrame();
    gfx->setCanvas(dest);
    gfx->setCanvas(nullptr);
    view.firstSample = view.historySamples = 0;
    auto stale                             = rt->recordPathFrame(activeScene, output.value(), view);
    REQUIRE(!stale.ok());
    auto fresh = rt->recordPathFrame(activeScene, resized.value(), view);
    REQUIRE(fresh.ok());
    gfx->drawTexturedRectShaderUV(fresh.value(), nullptr, 0.f, 0.f, 128.f, 128.f, 0.f, 0.f, 1.f, 1.f,
                                  Color(1.f, 1.f, 1.f, 1.f));
    gfx->present();
    REQUIRE(gfx->getPixel(64, 64).b > 0.9f);
    auto rendered = rt->renderPaths(activeScene, dest, view);
    REQUIRE(rendered.ok());
    std::unique_ptr<eve::image::ImageData> image(dest->newHDRImageData());
    REQUIRE(image != nullptr);
    REQUIRE(std::abs(image->getPixel(8, 8).b - 1.f) < 0.002f);
}

// Contract section: path-tracing sampling on the Vulkan device
TEST_CASE("graphics.raytracing.path_scene.emission_and_lifetime") {
    using namespace eve::graphics;
    REQUIRE(eve::image::Image::create() != nullptr);
    auto *gfx = Graphics::create();
    gfx->initHeadless(32, 32);
    auto *rt = eve::cap::query<IRayTracing>();
    if (!rt || !rt->isAvailable()) {
        std::fprintf(stderr, "Path scene probe: hardware/provider unavailable; no path dispatch executed\n");
        return;
    }
    const std::array<glm::vec3, 4> positions{
        {{-2.f, -2.f, 0.5f}, {2.f, -2.f, 0.5f}, {2.f, 2.f, 0.5f}, {-2.f, 2.f, 0.5f}}};
    const std::array<uint32_t, 6> indices{0, 1, 2, 0, 2, 3};
    PathGeometry                  geometry{positions, {}, indices, 0};
    PathInstance                  instance;
    PathMaterial                  material;
    material.emission = {0.25f, 0.5f, 1.f};
    PathSceneDescription scene{std::span(&geometry, 1), std::span(&instance, 1), std::span(&material, 1)};
    auto                 prepared = rt->preparePathScene(gfx, scene);
    REQUIRE(prepared.ok());
    auto          token = prepared.value();
    auto         *dest  = gfx->newHDRCanvas(32, 32);
    PathTraceView view;
    view.eye        = {0.f, 0.f, -1.f};
    view.maxBounces = 0;
    auto rendered   = rt->renderPaths(token, dest, view);
    REQUIRE(rendered.ok());
    view.denoise          = PathDenoise::Spatial;
    auto filteredEmission = rt->renderPaths(token, dest, view);
    REQUIRE(filteredEmission.ok());
    view.denoise = PathDenoise::None;
    std::unique_ptr<eve::image::ImageData> image(dest->newHDRImageData());
    REQUIRE(image != nullptr);
    for (const auto pixel : {image->getPixel(8, 8), image->getPixel(24, 24)}) {
        REQUIRE(std::abs(pixel.r - 0.25f) < 0.002f);
        REQUIRE(std::abs(pixel.g - 0.5f) < 0.002f);
        REQUIRE(std::abs(pixel.b - 1.f) < 0.002f);
        REQUIRE(std::abs(pixel.a - 1.f) < 0.002f);
    }
    view.firstSample    = 1;
    view.historySamples = 1;
    auto accumulated    = rt->renderPaths(token, dest, view);
    REQUIRE(accumulated.ok());
    auto repeated = rt->renderPaths(token, dest, view);
    REQUIRE(!repeated.ok());
    geometry.material = 99;
    auto rejected     = rt->preparePathScene(gfx, scene);
    REQUIRE(!rejected.ok());
    geometry.material   = 0;
    view.firstSample    = 2;
    view.historySamples = 2;
    auto preserved      = rt->renderPaths(token, dest, view);
    REQUIRE(preserved.ok());
    auto unchanged = rt->preparePathScene(gfx, scene);
    REQUIRE(unchanged.ok());
    REQUIRE(unchanged.value().generation == token.generation);
    material.roughness = 0.7f;
    auto replacement   = rt->preparePathScene(gfx, scene);
    REQUIRE(replacement.ok());
    auto stale = rt->renderPaths(token, dest, PathTraceView{});
    REQUIRE(!stale.ok());
    material.roughness = 1.f;
    material.emission  = glm::vec3(0.f);
    material.baseColor = {0.8f, 0.2f, 0.1f};
    auto diffuseScene  = rt->preparePathScene(gfx, scene);
    REQUIRE(diffuseScene.ok());
    view.firstSample    = 0;
    view.historySamples = 0;
    view.samples        = 256;
    view.maxBounces     = 2;
    view.environment    = glm::vec3(1.f);
    auto diffuse        = rt->renderPaths(diffuseScene.value(), dest, view);
    REQUIRE(diffuse.ok());
    std::unique_ptr<eve::image::ImageData> diffuseImage(dest->newHDRImageData());
    REQUIRE(diffuseImage != nullptr);
    glm::vec3 mean(0.f);
    for (int y = 12; y < 20; ++y)
        for (int x = 12; x < 20; ++x) {
            const auto pixel = diffuseImage->getPixel(x, y);
            mean += glm::vec3(pixel.r, pixel.g, pixel.b) / 64.f;
        }
    REQUIRE(mean.r > 0.3f);
    REQUIRE(mean.r < 1.f);
    REQUIRE(mean.g > 0.05f);
    REQUIRE(mean.b > 0.02f);
    REQUIRE(mean.r > 2.f * mean.g);
    REQUIRE(mean.g > mean.b);
    std::fprintf(stderr, "Path diffuse mean: %.5f %.5f %.5f\n", mean.r, mean.g, mean.b);
    view.samples   = 1;
    auto rawSample = rt->renderPaths(diffuseScene.value(), dest, view);
    REQUIRE(rawSample.ok());
    std::unique_ptr<eve::image::ImageData> noisyImage(dest->newHDRImageData());
    REQUIRE(noisyImage != nullptr);
    view.denoise        = PathDenoise::Spatial;
    auto filteredSample = rt->renderPaths(diffuseScene.value(), dest, view);
    REQUIRE(filteredSample.ok());
    std::unique_ptr<eve::image::ImageData> filteredImage(dest->newHDRImageData());
    REQUIRE(filteredImage != nullptr);
    double rawError = 0., filteredError = 0.;
    for (int y = 4; y < 28; ++y)
        for (int x = 4; x < 28; ++x) {
            const auto      reference = diffuseImage->getPixel(x, y);
            const auto      raw       = noisyImage->getPixel(x, y);
            const auto      filtered  = filteredImage->getPixel(x, y);
            const glm::vec3 target(reference.r, reference.g, reference.b);
            const glm::vec3 rawDelta      = glm::vec3(raw.r, raw.g, raw.b) - target;
            const glm::vec3 filteredDelta = glm::vec3(filtered.r, filtered.g, filtered.b) - target;
            rawError += glm::dot(rawDelta, rawDelta);
            filteredError += glm::dot(filteredDelta, filteredDelta);
        }
    REQUIRE(std::isfinite(filteredError));
    REQUIRE(rawError > 0.);
    REQUIRE(filteredError < rawError * 0.7);
    std::fprintf(stderr, "Path spatial filter squared error: %.6f -> %.6f\n", rawError, filteredError);
    view.denoise = PathDenoise::None;
    view.samples = 256;
    // The emitter is behind the eye, so it cannot contribute as a primary hit.
    // Lighting must reach the visible receiver through scene-space transport.
    std::array<PathMaterial, 2> areaMaterials{material, PathMaterial{}};
    areaMaterials[1].baseColor = glm::vec3(0.f);
    std::array<PathGeometry, 2> areaGeometry{geometry, geometry};
    areaGeometry[1].material = 1;
    std::array<PathInstance, 2> areaInstances{PathInstance{}, PathInstance{}};
    areaInstances[1].geometry = 1;
    areaInstances[1].transform =
        glm::translate(glm::mat4(1.f), glm::vec3(0.f, 0.f, -5.f)) * glm::scale(glm::mat4(1.f), glm::vec3(0.25f));
    PathSceneDescription areaScene{areaGeometry, areaInstances, areaMaterials};
    // A zero-strength analytic entry shifts area-light indices without changing
    // their physical contribution, exercising the mixed-light MIS addressing.
    PathLight areaIndexOffset;
    areaIndexOffset.strength = glm::vec3(0.f);
    areaScene.lights         = std::span(&areaIndexOffset, 1);
    view.environment         = glm::vec3(0.f);
    view.samples             = 128;
    std::array<glm::vec3, 2> areaMeans{};
    PathSceneToken           areaToken;
    for (size_t variant = 0; variant < areaMeans.size(); ++variant) {
        areaMaterials[1].emission = glm::vec3(4.f * float(variant + 1));
        auto areaPrepared         = rt->preparePathScene(gfx, areaScene);
        REQUIRE(areaPrepared.ok());
        areaToken         = areaPrepared.value();
        auto areaRendered = rt->renderPaths(areaPrepared.value(), dest, view);
        REQUIRE(areaRendered.ok());
        std::unique_ptr<eve::image::ImageData> areaImage(dest->newHDRImageData());
        REQUIRE(areaImage != nullptr);
        for (int y = 12; y < 20; ++y)
            for (int x = 12; x < 20; ++x) {
                const auto pixel = areaImage->getPixel(x, y);
                REQUIRE(std::isfinite(pixel.r));
                REQUIRE(std::isfinite(pixel.g));
                REQUIRE(std::isfinite(pixel.b));
                areaMeans[variant] += glm::vec3(pixel.r, pixel.g, pixel.b) / 64.f;
            }
    }
    REQUIRE(areaMeans[0].r > 0.005f);
    REQUIRE(areaMeans[0].r > 2.f * areaMeans[0].g);
    for (int channel = 0; channel < 3; ++channel)
        REQUIRE(std::abs(areaMeans[1][channel] - 2.f * areaMeans[0][channel]) < 0.001f);
    std::fprintf(stderr, "Offscreen area light means: %.6f / %.6f (red)\n", areaMeans[0].r, areaMeans[1].r);
    areaInstances[1].transform =
        glm::translate(glm::mat4(1.f), glm::vec3(0.f, 0.f, -5.f)) * glm::scale(glm::mat4(1.f), glm::vec3(0.5f));
    auto instanceUpdate = rt->updatePathInstances(areaToken, areaInstances);
    REQUIRE(instanceUpdate.ok());
    auto oldInstanceToken = rt->renderPaths(areaToken, dest, view);
    REQUIRE(!oldInstanceToken.ok());
    auto invalidInstances        = areaInstances;
    invalidInstances[1].geometry = 99;
    auto failedUpdate            = rt->updatePathInstances(instanceUpdate.value(), invalidInstances);
    REQUIRE(!failedUpdate.ok());
    // Alternate retired snapshots, including growth then shrinkage. The last
    // update restores the reference scene without an intervening render.
    for (int update = 0; update < 8; ++update) {
        std::vector<eve::graphics::PathInstance> changing(areaInstances.begin(), areaInstances.end());
        if (update % 2 == 0) {
            auto extra      = areaInstances[0];
            extra.transform = glm::translate(glm::mat4(1.f), glm::vec3(1000.f));
            changing.insert(changing.end(), 64, extra);
        }
        instanceUpdate = rt->updatePathInstances(instanceUpdate.value(), changing);
        REQUIRE(instanceUpdate.ok());
    }
    auto updatedFrame = rt->renderPaths(instanceUpdate.value(), dest, view);
    REQUIRE(updatedFrame.ok());
    std::unique_ptr<eve::image::ImageData> updatedImage(dest->newHDRImageData());
    REQUIRE(updatedImage != nullptr);
    const auto updatedPixel = updatedImage->getPixel(16, 16);
    // Force an independent build; identical prepare inputs now intentionally reuse the scene.
    rt->detachFromGraphics();
    auto rebuiltScene = rt->preparePathScene(gfx, areaScene);
    REQUIRE(rebuiltScene.ok());
    auto rebuiltFrame = rt->renderPaths(rebuiltScene.value(), dest, view);
    REQUIRE(rebuiltFrame.ok());
    std::unique_ptr<eve::image::ImageData> rebuiltImage(dest->newHDRImageData());
    REQUIRE(rebuiltImage != nullptr);
    const auto rebuiltPixel = rebuiltImage->getPixel(16, 16);
    REQUIRE(std::abs(updatedPixel.r - rebuiltPixel.r) < 0.001f);
    REQUIRE(std::abs(updatedPixel.g - rebuiltPixel.g) < 0.001f);
    REQUIRE(std::abs(updatedPixel.b - rebuiltPixel.b) < 0.001f);
    REQUIRE(updatedPixel.r > areaMeans[1].r);
    PathLight analytic;
    analytic.strength = glm::vec3(8.f);
    scene.lights      = std::span(&analytic, 1);
    view.environment  = glm::vec3(0.f);
    view.samples      = 256;
    std::array<float, 4> analyticRed{};
    for (int variant = 0; variant < 4; ++variant) {
        analytic.kind             = variant < 2 ? PathLightKind::Point : PathLightKind::Directional;
        analytic.position         = {0.f, 0.f, variant == 0 ? -1.5f : -3.5f};
        analytic.directionToLight = {0.f, 0.f, variant == 2 ? -2.f : -7.f};
        auto lightScene           = rt->preparePathScene(gfx, scene);
        REQUIRE(lightScene.ok());
        auto lightUpdate = rt->updatePathInstances(lightScene.value(), scene.instances);
        REQUIRE(lightUpdate.ok());
        // Invalid light input must preserve the published light snapshot.
        const auto strength = analytic.strength;
        analytic.strength.x = -1.f;
        auto badLight       = rt->preparePathScene(gfx, scene);
        REQUIRE(!badLight.ok());
        analytic.strength = strength;
        auto lightFrame   = rt->renderPaths(lightUpdate.value(), dest, view);
        REQUIRE(lightFrame.ok());
        std::unique_ptr<eve::image::ImageData> lightImage(dest->newHDRImageData());
        REQUIRE(lightImage != nullptr);
        analyticRed[variant] = lightImage->getPixel(16, 16).r;
        REQUIRE(std::isfinite(analyticRed[variant]));
        REQUIRE(analyticRed[variant] > 0.01f);
    }
    REQUIRE(std::abs(analyticRed[0] / analyticRed[1] - 4.f) < 0.1f);
    REQUIRE(std::abs(analyticRed[2] - analyticRed[3]) < 0.001f);
    analytic.directionToLight = glm::vec3(0.f);
    auto zeroDirection        = rt->preparePathScene(gfx, scene);
    REQUIRE(!zeroDirection.ok());
    analytic.kind     = PathLightKind::Spot;
    analytic.position = {0.f, 0.f, -1.5f};
    analytic.cosOuter = 0.8f;
    analytic.cosInner = 0.95f;
    std::array<float, 3> spotRed{};
    for (size_t variant = 0; variant < spotRed.size(); ++variant) {
        analytic.beamDirection = variant == 0
                                     ? glm::vec3(0.f, 0.f, 1.f)
                                     : (variant == 1 ? glm::vec3(0.5f, 0.f, 0.8660254f) : glm::vec3(1.f, 0.f, 0.f));
        auto spotScene         = rt->preparePathScene(gfx, scene);
        REQUIRE(spotScene.ok());
        auto spotFrame = rt->renderPaths(spotScene.value(), dest, view);
        REQUIRE(spotFrame.ok());
        std::unique_ptr<eve::image::ImageData> spotImage(dest->newHDRImageData());
        REQUIRE(spotImage != nullptr);
        spotRed[variant] = spotImage->getPixel(16, 16).r;
    }
    REQUIRE(std::abs(spotRed[0] - analyticRed[0]) < 0.002f);
    REQUIRE(spotRed[1] > 0.01f * spotRed[0]);
    REQUIRE(spotRed[1] < 0.6f * spotRed[0]);
    REQUIRE(spotRed[2] < 0.0001f);
    analytic.cosOuter = 0.99f;
    auto invalidCone  = rt->preparePathScene(gfx, scene);
    REQUIRE(!invalidCone.ok());
    scene.lights                                 = {};
    const auto                     originalColor = material.baseColor;
    std::array<glm::vec3, 4>       texels;
    PathColorTexture               colorTexture{2, 2, texels};
    std::array<glm::vec2, 4>       uv;
    const std::array<glm::vec2, 4> coordinates{{{0.25f, 0.25f}, {0.75f, 0.25f}, {0.5f, 0.5f}, {-0.25f, 0.25f}}};
    const std::array<glm::vec3, 4> expectedColors{
        {{1.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, {0.5f, 0.5f, 0.5f}, {0.f, 1.f, 0.f}}};
    view.environment = glm::vec3(1.f);
    for (size_t variant = 0; variant < coordinates.size(); ++variant) {
        texels = {{{1.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, {0.f, 0.f, 1.f}, {1.f, 1.f, 1.f}}};
        uv.fill(coordinates[variant]);
        geometry.texcoords        = uv;
        scene.colorTextures       = std::span(&colorTexture, 1);
        material.baseColor        = glm::vec3(1.f);
        material.baseColorTexture = 0;
        auto textured             = rt->preparePathScene(gfx, scene);
        REQUIRE(textured.ok());
        geometry.texcoords = {};
        auto missingUv     = rt->preparePathScene(gfx, scene);
        REQUIRE(!missingUv.ok());
        geometry.texcoords = uv;
        // Caller storage may change after preparation; updates retain the copy.
        texels.fill(glm::vec3(0.f));
        auto textureUpdate = rt->updatePathInstances(textured.value(), scene.instances);
        REQUIRE(textureUpdate.ok());
        auto texturedFrame = rt->renderPaths(textureUpdate.value(), dest, view);
        REQUIRE(texturedFrame.ok());
        std::unique_ptr<eve::image::ImageData> textureImage(dest->newHDRImageData());
        REQUIRE(textureImage != nullptr);
        const auto texturePixel   = textureImage->getPixel(16, 16);
        material.baseColorTexture = UINT32_MAX;
        material.baseColor        = expectedColors[variant];
        auto colorReference       = rt->preparePathScene(gfx, scene);
        REQUIRE(colorReference.ok());
        auto referenceFrame = rt->renderPaths(colorReference.value(), dest, view);
        REQUIRE(referenceFrame.ok());
        std::unique_ptr<eve::image::ImageData> referenceImage(dest->newHDRImageData());
        REQUIRE(referenceImage != nullptr);
        const auto referencePixel = referenceImage->getPixel(16, 16);
        REQUIRE(std::abs(texturePixel.r - referencePixel.r) < 0.002f);
        REQUIRE(std::abs(texturePixel.g - referencePixel.g) < 0.002f);
        REQUIRE(std::abs(texturePixel.b - referencePixel.b) < 0.002f);
    }
    material.baseColor  = originalColor;
    geometry.texcoords  = {};
    scene.colorTextures = {};
    std::vector<float> meshPositions;
    for (const auto &position : positions)
        meshPositions.insert(meshPositions.end(), {position.x, position.y, position.z});
    auto *sourceMesh = gfx->newMeshFromArrays(meshPositions.data(), nullptr, nullptr, 4, indices.data(), 6);
    REQUIRE(sourceMesh != nullptr);
    PathGeometry engineGeometry;
    engineGeometry.sourceMesh = sourceMesh;
    PathMaterial engineMaterial;
    engineMaterial.emission = {0.25f, 0.5f, 1.f};
    PathSceneDescription engineScene{std::span(&engineGeometry, 1), std::span(&instance, 1),
                                     std::span(&engineMaterial, 1)};
    auto                 enginePrepared = rt->preparePathScene(gfx, engineScene);
    REQUIRE(enginePrepared.ok());
    engineGeometry.positions = positions;
    auto mixedSources        = rt->preparePathScene(gfx, engineScene);
    REQUIRE(!mixedSources.ok());
    engineGeometry.positions = {};
    for (size_t i = 0; i < meshPositions.size(); i += 3) meshPositions[i] += 100.f;
    REQUIRE(gfx->updateMeshVertices(sourceMesh, meshPositions.data(), nullptr, nullptr, 4, nullptr, 0));
    view.environment   = glm::vec3(0.f);
    view.maxBounces    = 0;
    view.samples       = 1;
    auto capturedFrame = rt->renderPaths(enginePrepared.value(), dest, view);
    REQUIRE(capturedFrame.ok());
    std::unique_ptr<eve::image::ImageData> capturedImage(dest->newHDRImageData());
    REQUIRE(capturedImage != nullptr);
    REQUIRE(std::abs(capturedImage->getPixel(16, 16).b - 1.f) < 0.002f);
    auto recaptured = rt->preparePathScene(gfx, engineScene);
    REQUIRE(recaptured.ok());
    REQUIRE(gfx->releaseMesh(sourceMesh));
    engineGeometry.sourceMesh = nullptr;
    auto recapturedFrame      = rt->renderPaths(recaptured.value(), dest, view);
    REQUIRE(recapturedFrame.ok());
    std::unique_ptr<eve::image::ImageData> recapturedImage(dest->newHDRImageData());
    REQUIRE(recapturedImage != nullptr);
    REQUIRE(recapturedImage->getPixel(16, 16).b < 0.002f);
    if (const char *output = std::getenv("EVE_PT_BENCHMARK_CSV")) {
        const auto setting = [&](const char *name, int fallback, int maximum) {
            const char *text = std::getenv(name);
            if (!text) return fallback;
            char      *end   = nullptr;
            const long value = std::strtol(text, &end, 10);
            REQUIRE(end != text);
            REQUIRE(*end == '\0');
            REQUIRE(value > 0);
            REQUIRE(value <= maximum);
            return int(value);
        };
        const int              columns       = setting("EVE_PT_BENCHMARK_COLUMNS", 100, 2000);
        const int              rows          = setting("EVE_PT_BENCHMARK_ROWS", 50, 2000);
        const int              width         = setting("EVE_PT_BENCHMARK_WIDTH", 1920, 4096);
        const int              height        = setting("EVE_PT_BENCHMARK_HEIGHT", 1080, 4096);
        const int              warmup        = setting("EVE_PT_BENCHMARK_WARMUP", 120, 10000);
        const int              frames        = setting("EVE_PT_BENCHMARK_FRAMES", 600, 10000);
        const int              repeats       = setting("EVE_PT_BENCHMARK_REPEATS", 3, 20);
        const char            *motionSetting = std::getenv("EVE_PT_BENCHMARK_UPDATE_INSTANCES");
        const bool             moving        = motionSetting && std::string_view(motionSetting) == "1";
        std::vector<glm::vec3> grid;
        std::vector<uint32_t>  gridIndices;
        grid.reserve(size_t(columns + 1) * size_t(rows + 1));
        gridIndices.reserve(size_t(columns) * size_t(rows) * 6);
        for (int y = 0; y <= rows; ++y)
            for (int x = 0; x <= columns; ++x)
                grid.emplace_back(-2.f + 4.f * float(x) / float(columns), -2.f + 4.f * float(y) / float(rows), 0.5f);
        for (int y = 0; y < rows; ++y)
            for (int x = 0; x < columns; ++x) {
                const auto a = uint32_t(y * (columns + 1) + x);
                const auto b = a + uint32_t(columns + 1);
                gridIndices.insert(gridIndices.end(), {a, a + 1, b + 1, a, b + 1, b});
            }
        geometry.positions        = grid;
        geometry.indices          = gridIndices;
        const auto start          = std::chrono::steady_clock::now();
        auto       benchmarkScene = rt->preparePathScene(gfx, scene);
        REQUIRE(benchmarkScene.ok());
        auto         benchmarkToken = benchmarkScene.value();
        PathInstance movingInstance;
        const double prepareMs =
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        auto *benchmarkCanvas = gfx->newHDRCanvas(width, height);
        REQUIRE(benchmarkCanvas != nullptr);
        PathTraceView batch;
        batch.eye                  = view.eye;
        batch.environment          = glm::vec3(1.f);
        batch.seed                 = 0x12345678u;
        batch.maxBounces           = 4;
        const char *denoiseSetting = std::getenv("EVE_PT_BENCHMARK_SPATIAL_DENOISE");
        const bool  spatial        = denoiseSetting && std::string_view(denoiseSetting) == "1";
        batch.denoise              = spatial ? PathDenoise::Spatial : PathDenoise::None;
        const std::string_view outputUtf8(output);
        const std::u8string    outputPath(outputUtf8.begin(), outputUtf8.end());
        std::ofstream          csv{std::filesystem::path(outputPath)};
        REQUIRE(csv.good());
        csv << "schema_version,scene,triangles,instances,width,height,spp,bounces,repeat,frame,prepare_ms,batch_wall_"
               "ms,instance_motion,instance_update_ms,denoise\n";
        for (int repeat = 0; repeat < repeats; ++repeat) {
            std::vector<std::pair<double, double>> times;
            times.reserve(size_t(frames));
            for (int frame = 0; frame < warmup + frames; ++frame) {
                batch.firstSample   = uint32_t(repeat * (warmup + frames) + frame);
                const auto begin    = std::chrono::steady_clock::now();
                double     updateMs = 0;
                if (moving) {
                    movingInstance.transform = glm::translate(
                        glm::mat4(1.f), glm::vec3(0.25f * std::sin(float(batch.firstSample) * 0.01f), 0.f, 0.f));
                    auto update = rt->updatePathInstances(benchmarkToken, std::span(&movingInstance, 1));
                    REQUIRE(update.ok());
                    benchmarkToken = update.value();
                    updateMs =
                        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count();
                }
                auto         result = rt->renderPaths(benchmarkToken, benchmarkCanvas, batch);
                const double ms =
                    std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count();
                REQUIRE(result.ok());
                if (frame >= warmup) times.emplace_back(ms, updateMs);
            }
            for (size_t frame = 0; frame < times.size(); ++frame)
                csv << "1,planar_grid," << gridIndices.size() / 3 << ",1," << width << ',' << height << ",1,4,"
                    << repeat << ',' << frame << ',' << prepareMs << ',' << times[frame].first << ','
                    << (moving ? "translate_x" : "static") << ',' << times[frame].second << ','
                    << (spatial ? "spatial" : "none") << '\n';
        }
        csv.flush();
        REQUIRE(csv.good());
    }
    rt->detachFromGraphics();
    auto detached = rt->renderPaths(replacement.value(), dest, PathTraceView{});
    REQUIRE(!detached.ok());
    auto detachedUpdate = rt->updatePathInstances(replacement.value(), areaInstances);
    REQUIRE(!detachedUpdate.ok());
    std::fprintf(stderr, "Path scene probe: emissive pixels, accumulation and scene lifetime verified\n");
}

#include "common/config.h"
#ifndef EVENGINE_WEBGPU
#include <array>
#include <cmath>
#include <vulkan/vulkan_raii.hpp>
#include "pt_sampling_spv.inc"
#endif

namespace test_graphics_path_sampling {
#ifndef EVENGINE_WEBGPU
// Run the production sampling functions on the GPU. Uniform hemisphere
// integration supplies an independent estimator, not a copy of the sampler.
TEST_CASE("graphics.raytracing.sampling.gpu_integral_contract") {
    vk::raii::Context      context;
    vk::ApplicationInfo    app("EVEngine sampling contract", 1, "EVEngine", 1, VK_API_VERSION_1_2);
    vk::InstanceCreateInfo instanceInfo({}, &app);
    const char            *portability = VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME;
    for (const auto &extension : context.enumerateInstanceExtensionProperties()) {
        if (std::string_view(extension.extensionName.data()) == portability) {
            instanceInfo.flags                   = vk::InstanceCreateFlagBits::eEnumeratePortabilityKHR;
            instanceInfo.enabledExtensionCount   = 1;
            instanceInfo.ppEnabledExtensionNames = &portability;
        }
    }
    vk::raii::Instance        instance(context, instanceInfo);
    vk::raii::PhysicalDevices devices(instance);
    REQUIRE(!devices.empty());
    auto    &physical = devices.front();
    auto     families = physical.getQueueFamilyProperties();
    uint32_t family   = 0;
    while (family < families.size() && !(families[family].queueFlags & vk::QueueFlagBits::eCompute)) ++family;
    REQUIRE(family < families.size());
    float                     priority = 1.0f;
    vk::DeviceQueueCreateInfo qci({}, family, 1, &priority);
    vk::DeviceCreateInfo      deviceInfo({}, qci);
    const char               *subset = "VK_KHR_portability_subset";
    for (const auto &extension : physical.enumerateDeviceExtensionProperties()) {
        if (std::string_view(extension.extensionName.data()) == subset) {
            deviceInfo.enabledExtensionCount   = 1;
            deviceInfo.ppEnabledExtensionNames = &subset;
        }
    }
    vk::raii::Device device(physical, deviceInfo);
    vk::raii::Queue  queue(device, family, 0);
    constexpr size_t count = 8 * 1024;
    constexpr size_t bytes = count * 12 * sizeof(float);
    vk::raii::Buffer buffer(device, vk::BufferCreateInfo({}, bytes, vk::BufferUsageFlagBits::eStorageBuffer));
    auto             requirements     = buffer.getMemoryRequirements();
    auto             memoryProperties = physical.getMemoryProperties();
    uint32_t         memoryType       = 0;
    auto             wanted = vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent;
    while (memoryType < memoryProperties.memoryTypeCount &&
           (!(requirements.memoryTypeBits & (1u << memoryType)) ||
            (memoryProperties.memoryTypes[memoryType].propertyFlags & wanted) != wanted))
        ++memoryType;
    REQUIRE(memoryType < memoryProperties.memoryTypeCount);
    vk::raii::DeviceMemory memory(device, vk::MemoryAllocateInfo(requirements.size, memoryType));
    buffer.bindMemory(*memory, 0);
    vk::DescriptorSetLayoutBinding binding(0, vk::DescriptorType::eStorageBuffer, 1, vk::ShaderStageFlagBits::eCompute);
    vk::raii::DescriptorSetLayout  layout(device, vk::DescriptorSetLayoutCreateInfo({}, binding));
    vk::DescriptorPoolSize         poolSize(vk::DescriptorType::eStorageBuffer, 1);
    vk::raii::DescriptorPool       descriptorPool(
        device, vk::DescriptorPoolCreateInfo(vk::DescriptorPoolCreateFlagBits::eFreeDescriptorSet, 1, poolSize));
    vk::raii::DescriptorSets sets(device, vk::DescriptorSetAllocateInfo(*descriptorPool, *layout));
    vk::DescriptorBufferInfo bufferInfo(*buffer, 0, bytes);
    device.updateDescriptorSets(
        vk::WriteDescriptorSet(*sets[0], 0, 0, 1, vk::DescriptorType::eStorageBuffer, nullptr, &bufferInfo), {});
    vk::raii::ShaderModule shader(
        device, vk::ShaderModuleCreateInfo({}, pt_sampling_spv_count * sizeof(uint32_t), pt_sampling_spv));
    vk::raii::PipelineLayout          pipelineLayout(device, vk::PipelineLayoutCreateInfo({}, *layout));
    vk::PipelineShaderStageCreateInfo stage({}, vk::ShaderStageFlagBits::eCompute, *shader, "main");
    vk::raii::Pipeline       pipeline(device, nullptr, vk::ComputePipelineCreateInfo({}, stage, *pipelineLayout));
    vk::raii::CommandPool    commandPool(device, vk::CommandPoolCreateInfo({}, family));
    vk::raii::CommandBuffers commands(device,
                                      vk::CommandBufferAllocateInfo(*commandPool, vk::CommandBufferLevel::ePrimary, 1));
    auto                    &cmd = commands[0];
    cmd.begin(vk::CommandBufferBeginInfo(vk::CommandBufferUsageFlagBits::eOneTimeSubmit));
    cmd.bindPipeline(vk::PipelineBindPoint::eCompute, *pipeline);
    cmd.bindDescriptorSets(vk::PipelineBindPoint::eCompute, *pipelineLayout, 0, *sets[0], {});
    cmd.dispatch(static_cast<uint32_t>(count / 64), 1, 1);
    vk::MemoryBarrier barrier(vk::AccessFlagBits::eShaderWrite, vk::AccessFlagBits::eHostRead);
    cmd.pipelineBarrier(vk::PipelineStageFlagBits::eComputeShader, vk::PipelineStageFlagBits::eHost, {}, barrier, {},
                        {});
    cmd.end();
    queue.submit(vk::SubmitInfo({}, {}, *cmd));
    queue.waitIdle();
    std::array<std::array<double, 12>, 8> means{};
    const auto                           *data = static_cast<const float *>(memory.mapMemory(0, bytes));
    for (size_t config = 0; config < means.size(); ++config) {
        for (size_t i = 0; i < 1024; ++i) {
            for (size_t j = 0; j < 12; ++j) means[config][j] += data[(config * 1024 + i) * 12 + j] / 1024.0;
        }
    }
    memory.unmapMemory();
    buffer.clear();
    for (const auto &mean : means) {
        for (double value : mean) CHECK(std::isfinite(value));
        for (size_t channel = 0; channel < 3; ++channel) {
            CHECK(mean[channel] >= 0.0);
            CHECK(mean[channel] <= 1.02);
            CHECK(std::abs(mean[channel] - mean[channel + 4]) < 0.03);
        }
        CHECK(mean[3] == 0.0);  // No invalid PDF, non-finite evaluation or reciprocity error.
        CHECK(std::abs(mean[8] - 0.5) < 0.005);
        CHECK(std::abs(mean[9] - 0.5) < 0.005);
        CHECK(std::abs(mean[10] - 2.0 / 3.0) < 0.005);
        CHECK(mean[11] < 1e-6);
    }
}
#endif

}  // namespace test_graphics_path_sampling

// Contract section: graphics skin palette render
#include "PrivateTestScope.h"

// graphics_skin_palette_render.cpp
namespace test_graphics_skin_palette_render {
TEST_CASE("graphics.skinPalette.largeJointMovesRenderedPixels") {
    using namespace eve::graphics;
    auto *gfx = Graphics::create();
    REQUIRE(gfx != nullptr);
    gfx->initHeadless(128, 128);
    Canvas *canvas = gfx->newCanvas(128, 128);
    REQUIRE(canvas != nullptr);
    const float    positions[] = {-0.2f, -0.2f, 0.5f, 0.2f, -0.2f, 0.5f, 0.f, 0.2f, 0.5f};
    const uint32_t indices[]   = {0, 1, 2, 2, 1, 0};
    auto          *mesh        = gfx->newMeshFromArrays(positions, nullptr, nullptr, 3, indices, 6);
    REQUIRE(mesh != nullptr);
    const float weights[] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
    gfx->setMesh3DViewProj(glm::mat4(1.f));
    std::vector<unsigned char> first;
    for (int count : {129, 204, 1024, 4096, 204}) {
        const uint16_t last     = static_cast<uint16_t>(count - 1);
        const uint16_t joints[] = {last, 0, 0, 0, last, 0, 0, 0, last, 0, 0, 0};
        REQUIRE(gfx->setMeshSkinningData(mesh, joints, weights, 3));
        std::vector<float> palette(size_t(count) * 16, 0.f);
        for (int i = 0; i < count; ++i)
            for (int j : {0, 5, 10, 15}) palette[size_t(i) * 16 + j] = 1.f;
        for (float translation : {-0.5f, 0.5f}) {
            palette[size_t(count - 1) * 16 + 12] = translation;
            REQUIRE(mesh->setSkinPalette(palette.data(), count).ok());
            gfx->begin3DFrameToCanvas(canvas);
            gfx->drawMesh(mesh, glm::mat4(1.f), nullptr, Color(1.f, 0.2f, 0.1f, 1.f));
            gfx->end3DFrameToCanvas();
            std::unique_ptr<eve::image::ImageData> pixels(canvas->newImageData());
            REQUIRE(pixels != nullptr);
            const auto  *data = static_cast<const unsigned char *>(pixels->getData());
            const size_t size = 128u * 128u * 4u;
            if (translation < 0)
                first.assign(data, data + size);
            else {
                size_t changed = 0;
                for (size_t i = 0; i < size; i += 4)
                    if (data[i] != first[i] || data[i + 1] != first[i + 1] || data[i + 2] != first[i + 2]) ++changed;
                REQUIRE(changed > 200);
            }
        }
    }
}

TEST_CASE("graphics.skinPalette.influenceLimitChangesRenderedDeformation") {
    using namespace eve::graphics;
    auto *gfx = Graphics::create();
    REQUIRE(gfx != nullptr);
    gfx->initHeadless(128, 128);
    Canvas *canvas = gfx->newCanvas(128, 128);
    REQUIRE(canvas != nullptr);
    const float    positions[] = {-0.15f, -0.15f, 0.5f, 0.15f, -0.15f, 0.5f, 0.f, 0.15f, 0.5f};
    const uint32_t indices[]   = {0, 1, 2, 2, 1, 0};
    Mesh          *mesh        = gfx->newMeshFromArrays(positions, nullptr, nullptr, 3, indices, 6);
    REQUIRE(mesh != nullptr);
    const uint16_t joints[]  = {0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0};
    const float    weights[] = {.75f, .25f, 0.f, 0.f, .75f, .25f, 0.f, 0.f, .75f, .25f, 0.f, 0.f};
    REQUIRE(gfx->setMeshSkinningData(mesh, joints, weights, 3));
    std::array<float, 32> palette{};
    for (int bone = 0; bone < 2; ++bone)
        for (int diagonal : {0, 5, 10, 15}) palette[static_cast<size_t>(bone) * 16 + diagonal] = 1.f;
    palette[12]      = -.45f;
    palette[16 + 12] = .45f;
    REQUIRE(mesh->setSkinPalette(palette.data(), 2).ok());
    gfx->setMesh3DViewProj(glm::mat4(1.f));

    std::vector<unsigned char> oneInfluence;
    for (SkinInfluenceLimit limit : {SkinInfluenceLimit::One, SkinInfluenceLimit::Two}) {
        gfx->setMesh3DSkinInfluenceLimit(limit);
        gfx->begin3DFrameToCanvas(canvas);
        gfx->drawMesh(mesh, glm::mat4(1.f), nullptr, Color(1.f, .2f, .1f, 1.f));
        gfx->end3DFrameToCanvas();
        std::unique_ptr<eve::image::ImageData> pixels(canvas->newImageData());
        REQUIRE(pixels != nullptr);
        const auto *data = static_cast<const unsigned char *>(pixels->getData());
        if (limit == SkinInfluenceLimit::One) {
            oneInfluence.assign(data, data + 128u * 128u * 4u);
        } else {
            size_t changed = 0;
            for (size_t i = 0; i < oneInfluence.size(); i += 4)
                if (data[i] != oneInfluence[i] || data[i + 1] != oneInfluence[i + 1] ||
                    data[i + 2] != oneInfluence[i + 2])
                    ++changed;
            REQUIRE(changed > 150);
        }
    }
}
}  // namespace test_graphics_skin_palette_render

// Contract section: graphics texture mips
#include "PrivateTestScope.h"

#include "asset/graphics/EvpackImageLoader.h"
// graphics_texture_mips.cpp
namespace test_graphics_texture_mips {
TEST_CASE("graphics.texture.explicit_mips_preserve_every_uploaded_level") {
    using namespace eve;
    using namespace eve::graphics;
    auto *gfx = Graphics::create();
    gfx->initHeadless(32, 32);
    std::cout << "Explicit mip contract backend: " << gfx->getBackendName() << '\n';
    auto *canvas = gfx->newCanvas(32, 32);
    REQUIRE(canvas != nullptr);
    asset_graphics::GraphicsImageFactoryAdapter images(*gfx);
    // Rectangular, non-power-of-two input also exercises the one-texel tail.
    const std::array<std::array<uint8_t, 4>, 3> colors{{{255, 0, 0, 255}, {0, 255, 0, 255}, {0, 0, 255, 255}}};
    std::vector<uint8_t>                        bytes;
    unsigned                                    w = 7, h = 3;
    for (const auto &color : colors) {
        for (unsigned i = 0; i < w * h; ++i) bytes.insert(bytes.end(), color.begin(), color.end());
        w = std::max(w / 2, 1u);
        h = std::max(h / 2, 1u);
    }
    REQUIRE(!images.uploadRgba8MipChain(7, 3, 2, bytes).ok());
    REQUIRE(!images.uploadRgba8MipChain(7, 3, 3, std::span<const uint8_t>(bytes).first(bytes.size() - 1)).ok());
    REQUIRE(!images.uploadRgba8MipChain(0, 3, 3, bytes).ok());
    REQUIRE(!images.uploadRgba8MipChain(std::numeric_limits<uint32_t>::max(), 3, 3, bytes).ok());
    const std::string definition =
        R"({"schema":"eve.image","schemaVersion":3,"width":7,"height":3,"mipCount":3,"encoding":"rgba8-mips","color":{"transfer":"linear"}})";
    auto cooked = asset::cookCanonicalImageRgba8(
        {reinterpret_cast<const uint8_t *>(definition.data()), definition.size()}, bytes, 4096);
    REQUIRE(cooked.ok());
    auto metadata = Value::fromJson(std::string(cooked.value().definition.begin(), cooked.value().definition.end()));
    REQUIRE(metadata.ok());
    auto encoded = asset::encodeRuntimeDefinition(metadata.value());
    REQUIRE(encoded.ok());
    auto reference = AssetRef::parse("asset://550e8400-e29b-41d4-a716-446655440000");
    REQUIRE(reference.ok());
    asset::EvpackBuild build;
    build.packageId                = reference.value().id().child("mip-probe-package");
    build.buildId                  = reference.value().id().child("mip-probe-build");
    const std::string backend      = gfx->getBackendName();
    const std::string shaderFormat = backend == "vulkan" ? "spirv-1.6" : "wgsl";
    build.variants                 = {{"windows", "x86_64", backend, {"rgba8"}, shaderFormat, "high", {}}};
    build.chunks                   = {{reference.value().id(),
                                       "eve.image",
                                       SchemaVersion(3),
                                       0,
                                       asset::EvpackChunkKind::Definition,
                                       0,
                                       asset::EvpackCodec::None,
                                       8,
                                       {},
                                       std::move(encoded).takeValue()},
                                      {reference.value().id(),
                                       "eve.image",
                                       SchemaVersion(3),
                                       0,
                                       asset::EvpackChunkKind::Bulk,
                                       1,
                                       asset::EvpackCodec::None,
                                       8,
                                       {},
                                       std::move(cooked).takeValue().bulk}};
    auto packed                    = asset::buildEvpack(std::move(build));
    REQUIRE(packed.ok());
    auto parsed = asset::parseEvpack(packed.value());
    REQUIRE(parsed.ok());
    asset::EvpackResourceReader       reader(std::make_shared<const asset::Evpack>(std::move(parsed).takeValue()));
    asset_graphics::EvpackImageLoader loader(reader, images);
    auto                              uploaded =
        loader.load(reference.value(), {"windows", "x86_64", backend, {"rgba8"}, {shaderFormat}, {"high"}, {}});
    REQUIRE(uploaded.ok());
    auto *texture = uploaded.value().texture;
    REQUIRE(texture != nullptr);
    CHECK(texture->mipmapCount == 3);
    for (unsigned level = 0; level < colors.size(); ++level) {
        auto sampler   = TextureSampler::linearMipmap();
        sampler.minLod = sampler.maxLod = float(level);
        gfx->setTextureSampler(texture, sampler);
        gfx->setCanvas(canvas);
        gfx->clear(Color(0, 0, 0, 1), std::nullopt, std::nullopt);
        gfx->drawTexturedRectUV(texture, 0, 0, 32, 32, 0, 0, 1, 1, Color(1, 1, 1, 1));
        gfx->setCanvas();
        std::unique_ptr<image::ImageData> pixels(canvas->newImageData());
        REQUIRE(pixels != nullptr);
        const auto pixel = pixels->getPixel(16, 16);
        CHECK(std::abs(pixel.r - colors[level][0] / 255.f) < .01f);
        CHECK(std::abs(pixel.g - colors[level][1] / 255.f) < .01f);
        CHECK(std::abs(pixel.b - colors[level][2] / 255.f) < .01f);
    }
    REQUIRE(images.releaseImage(texture).ok());
}

TEST_CASE("graphics.texture.rgba16f_array_upload_is_atomic_and_backend_explicit") {
    using namespace eve::graphics;
    auto *gfx = Graphics::create();
    gfx->initHeadless(16, 16);
    std::vector<uint16_t> pixels(2u * 3u * 4u * 4u, 0x3800u);
    REQUIRE(!gfx->newTextureArrayRgba16f(2, 3, 4, std::span<const uint16_t>(pixels).first(pixels.size() - 1)).ok());
    auto uploaded = gfx->newTextureArrayRgba16f(2, 3, 4, pixels);
    REQUIRE(uploaded.ok());
    CHECK(uploaded.value()->width == 2);
    CHECK(uploaded.value()->height == 3);
    CHECK(uploaded.value()->layers == 4);
    REQUIRE(gfx->releaseTexture(uploaded.value()));
}

TEST_CASE("graphics.texture.rgba8_volume_upload_is_atomic_and_backend_explicit") {
    using namespace eve::graphics;
    auto *gfx = Graphics::create();
    gfx->initHeadless(16, 16);
    std::vector<uint8_t> pixels(2u * 3u * 4u * 4u, 127u);
    REQUIRE(!gfx->newTexture3DRgba8(2, 3, 4, std::span<const uint8_t>(pixels).first(pixels.size() - 1)).ok());
    REQUIRE(!gfx->newTexture3DRgba8(0, 3, 4, pixels).ok());
    auto uploaded = gfx->newTexture3DRgba8(2, 3, 4, pixels);
    REQUIRE(uploaded.ok());
    CHECK(uploaded.value()->width == 2);
    CHECK(uploaded.value()->height == 3);
    CHECK(uploaded.value()->depth == 4);
    CHECK(uploaded.value()->sampler.repeatU);
    CHECK(uploaded.value()->sampler.repeatV);
    CHECK(uploaded.value()->sampler.repeatW);
    REQUIRE(gfx->releaseTexture(uploaded.value()));
}

TEST_CASE("graphics.pbrSurface.texture_dimensions_are_validated_before_publication") {
    using namespace eve::graphics;
    auto *gfx = Graphics::create();
    gfx->initHeadless(16, 16);
    const std::array<uint8_t, 4>   rgba{255, 255, 255, 255};
    const std::array<uint16_t, 16> half{0x3c00u, 0x3c00u, 0x3c00u, 0x3c00u, 0x3c00u, 0x3c00u, 0x3c00u, 0x3c00u,
                                        0x3c00u, 0x3c00u, 0x3c00u, 0x3c00u, 0x3c00u, 0x3c00u, 0x3c00u, 0x3c00u};
    auto                          *texture2d = gfx->newTexture(1, 1, rgba.data());
    auto                           array     = gfx->newTextureArrayRgba16f(1, 1, 4, half);
    auto                           volume    = gfx->newTexture3DRgba8(1, 1, 1, rgba);
    REQUIRE(texture2d != nullptr);
    REQUIRE(array.ok());
    REQUIRE(volume.ok());

    PbrSurface surface;
    surface.textures[0].texture = array.value();
    REQUIRE(!gfx->setMesh3DPbrSurface(&surface).ok());
    surface.textures[0].texture      = nullptr;
    surface.vegetationExtras.texture = texture2d;
    REQUIRE(!gfx->setMesh3DPbrSurface(&surface).ok());
    surface.vegetationExtras.texture = array.value();
    surface.vegetationExtras.layer   = 3;
    REQUIRE(gfx->setMesh3DPbrSurface(&surface).ok());
    surface.vegetationExtras.layer = 4;
    REQUIRE(!gfx->setMesh3DPbrSurface(&surface).ok());
    surface.vegetationExtras      = {};
    surface.vegetationAlpha.noise = texture2d;
    REQUIRE(!gfx->setMesh3DPbrSurface(&surface).ok());
    surface.vegetationAlpha.noise = volume.value();
    REQUIRE(gfx->setMesh3DPbrSurface(&surface).ok());
    surface.vegetationAlpha.noise  = nullptr;
    surface.vegetationMotion.noise = volume.value();
    REQUIRE(!gfx->setMesh3DPbrSurface(&surface).ok());
    REQUIRE(gfx->setMesh3DPbrSurface(nullptr).ok());
    REQUIRE(gfx->releaseTexture(volume.value()));
    REQUIRE(gfx->releaseTexture(array.value()));
    REQUIRE(gfx->releaseTexture(texture2d));
}
}  // namespace test_graphics_texture_mips

#include "graphics/PathSceneCapture.h"
#include "graphics/RenderSystem3D.h"

namespace {
class PathCaptureObserver final : public eve::graphics::IRayTracing {
    IRayTracing &target;

public:
    explicit PathCaptureObserver(IRayTracing &provider) : target(provider) {}
    size_t                                     geometryCount = 0, instanceCount = 0;
    bool                                       isAvailable() const override { return target.isAvailable(); }
    eve::graphics::RayTracingCaps              caps() const override { return target.caps(); }
    eve::Result<eve::graphics::PathSceneToken> preparePathScene(
        eve::graphics::Graphics *graphics, const eve::graphics::PathSceneDescription &scene) override {
        geometryCount = scene.geometry.size();
        instanceCount = scene.instances.size();
        return target.preparePathScene(graphics, scene);
    }
    eve::Result<eve::graphics::PathSceneToken> updatePathInstances(
        eve::graphics::PathSceneToken token, std::span<const eve::graphics::PathInstance> instances) override {
        return target.updatePathInstances(token, instances);
    }
    eve::Result<void> renderPaths(eve::graphics::PathSceneToken token, eve::graphics::Canvas *canvas,
                                  const eve::graphics::PathTraceView &view) override {
        return target.renderPaths(token, canvas, view);
    }
    eve::Result<eve::graphics::PathFrameToken> preparePathFrame(eve::graphics::PathSceneToken scene, uint32_t width,
                                                                uint32_t height) override {
        return target.preparePathFrame(scene, width, height);
    }
    eve::Result<eve::graphics::Texture *> recordPathFrame(eve::graphics::PathSceneToken       scene,
                                                          eve::graphics::PathFrameToken       output,
                                                          const eve::graphics::PathTraceView &view) override {
        return target.recordPathFrame(scene, output, view);
    }
    eve::Result<void> applyReflections(eve::graphics::Graphics *graphics, eve::graphics::Texture *color,
                                       eve::graphics::Texture *depth, eve::graphics::Texture *normal,
                                       eve::graphics::Canvas *canvas, const glm::mat4 &inverse, const glm::mat4 &matrix,
                                       const glm::vec3 &eye) override {
        return target.applyReflections(graphics, color, depth, normal, canvas, inverse, matrix, eye);
    }
    eve::Result<void>     rebuildScene() override { return target.rebuildScene(); }
    eve::Result<uint32_t> addTriangleMesh(const float *positions, int vertices, const uint32_t *indices, int count,
                                          const glm::mat4 &transform) override {
        return target.addTriangleMesh(positions, vertices, indices, count, transform);
    }
    eve::Result<uint32_t> addMesh(eve::graphics::Mesh *mesh, const glm::mat4 &transform) override {
        return target.addMesh(mesh, transform);
    }
    void clearScene() override { target.clearScene(); }
};
}  // namespace

TEST_CASE("graphics.texture.content_identity") {
#ifndef EVENGINE_WEBGPU
    using namespace eve::graphics;
    REQUIRE(eve::image::Image::create() != nullptr);
    auto *gfx = dynamic_cast<eve::graphics::vulkan::Graphics *>(Graphics::create());
    REQUIRE(gfx != nullptr);
    gfx->initHeadless(16, 16);
    const std::array<uint8_t, 4> red{255, 0, 0, 255}, green{0, 255, 0, 255};
    auto                        *texture = gfx->newTexture(1, 1, red.data());
    REQUIRE(texture != nullptr);
    const auto identity = [&]() {
        auto result = gfx->textureContentIdentity(texture);
        REQUIRE(result.ok());
        REQUIRE(result.value() != 0);
        return result.value();
    };
    const auto initial = identity();
    REQUIRE(identity() == initial);
    Texture foreign;
    foreign.gpuHandle  = texture->gpuHandle;
    auto rejectedOwner = gfx->textureContentIdentity(&foreign);
    REQUIRE(!rejectedOwner.ok());
    auto noTexture = gfx->textureContentIdentity(nullptr);
    REQUIRE(!noTexture.ok());
    auto empty = gfx->updateTextureRegions(texture, {});
    REQUIRE(empty.ok());
    REQUIRE(identity() == initial);
    const TextureRegionUpload invalidBatch[] = {{0, 0, 1, 1, green, 0}, {1, 0, 1, 1, green, 0}};
    auto                      rejectedUpdate = gfx->updateTextureRegions(texture, invalidBatch);
    REQUIRE(!rejectedUpdate.ok());
    REQUIRE(identity() == initial);
    auto updated = gfx->updateTextureRegion(texture, 0, 0, 1, 1, green);
    REQUIRE(updated.ok());
    const auto regionVersion = identity();
    REQUIRE(regionVersion != initial);
    REQUIRE(gfx->updateTexture(texture, 1, 1, red.data()));
    const auto fullVersion = identity();
    REQUIRE(fullVersion != regionVersion);
    REQUIRE(gfx->replaceTexturePixelsRGBA(texture, 1, 1, green.data()));
    const auto replaced = identity();
    REQUIRE(replaced != fullVersion);

    auto              &device = gfx->getDevice();
    vkb::GenericBuffer upload(device, vk::BufferUsageFlagBits::eTransferSrc, 4,
                              vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);
    upload.updateLocal(vkb::FrameSlot::gpuIdle(), red.data(), 4);
    eve::GpuResidentBufferView resident;
    resident.backend   = eve::GpuResidentBackend::Vulkan;
    resident.sizeBytes = 4;
    const VkBuffer raw = upload.buffer;
    static_assert(sizeof(raw) <= sizeof(resident.nativeHandle));
    std::memcpy(&resident.nativeHandle, &raw, sizeof(raw));
    auto gpuWrite = gfx->updateTextureFromResidentRgba8(texture, resident, 1, 1);
    REQUIRE(gpuWrite.ok());
    const auto residentVersion = identity();
    REQUIRE(residentVersion != replaced);
    resident.sizeBytes   = 3;
    auto invalidResident = gfx->updateTextureFromResidentRgba8(texture, resident, 1, 1);
    REQUIRE(!invalidResident.ok());
    REQUIRE(identity() == residentVersion);
    upload.release();
    REQUIRE(gfx->releaseTexture(texture));
    auto released = gfx->textureContentIdentity(texture);
    REQUIRE(!released.ok());
    delete texture;  // releaseTexture transfers the facade back to its caller.
    texture = gfx->newTexture(1, 1, red.data());
    REQUIRE(identity() != residentVersion);
    auto mip = gfx->newTextureMipChain(1, 1, 1, red);
    REQUIRE(mip.ok());
    auto mipIdentity = gfx->textureContentIdentity(mip.value());
    REQUIRE(mipIdentity.ok());
    REQUIRE(mipIdentity.value() != identity());
#endif
}

TEST_CASE("graphics.raytracing.path_scene.native_texture_snapshot") {
    using namespace eve::graphics;
    REQUIRE(eve::image::Image::create() != nullptr);
    auto *gfx = Graphics::create();
    gfx->initHeadless(16, 16);
    auto *rt = eve::cap::query<IRayTracing>();
    if (!rt || !rt->isAvailable()) {
        std::fprintf(stderr, "Native path texture probe: provider/device unavailable; no dispatch executed\n");
        return;
    }
    const std::array<glm::vec3, 4> positions{
        {{-2.f, -2.f, 0.5f}, {2.f, -2.f, 0.5f}, {2.f, 2.f, 0.5f}, {-2.f, 2.f, 0.5f}}};
    const std::array<uint32_t, 6> indices{0, 1, 2, 0, 2, 3};
    std::array<glm::vec2, 4>      uv;
    uv.fill({0.25f, 0.5f});
    PathGeometry geometry{positions, {}, indices, 0, uv};
    PathInstance instance;
    PathMaterial material;
    material.baseColorTexture = 0;
    const std::array<uint8_t, 8> bytes{128, 64, 32, 255, 0, 255, 0, 0};
    TextureCreateInfo            info;
    info.sampler   = TextureSampler::nearest();
    auto *original = gfx->newTexture(2, 1, bytes.data(), info);
    REQUIRE(original != nullptr);
    PathColorTexture source;
    source.sourceTexture = original;
    PathSceneDescription scene{
        std::span(&geometry, 1), std::span(&instance, 1), std::span(&material, 1), {}, std::span(&source, 1)};
    auto         *canvas = gfx->newHDRCanvas(16, 16);
    PathTraceView view;
    view.eye         = {0.f, 0.f, -1.f};
    view.environment = glm::vec3(1.f);
    view.samples     = 256;
    view.maxBounces  = 1;
    const auto read  = [&](PathSceneToken token) {
        auto rendered = rt->renderPaths(token, canvas, view);
        REQUIRE(rendered.ok());
        std::unique_ptr<eve::image::ImageData> image(canvas->newHDRImageData());
        REQUIRE(image != nullptr);
        auto pixel = image->getPixel(8, 8);
        return glm::vec3(pixel.r, pixel.g, pixel.b);
    };
    const auto prepare = [&]() {
        auto result = rt->preparePathScene(gfx, scene);
        REQUIRE(result.ok());
        return result.value();
    };
    const auto compareSolid = [&](glm::vec3 expected) {
        auto textured             = read(prepare());
        material.baseColorTexture = UINT32_MAX;
        material.baseColor        = expected;
        auto solid                = read(prepare());
        REQUIRE(glm::length(textured - solid) < 0.003f);
        material.baseColorTexture = 0;
        material.baseColor        = glm::vec3(1.f);
    };
    compareSolid({0.2158605f, 0.05126946f, 0.01444384f});
    source.srgbDecode = false;
    compareSolid({128.f / 255.f, 64.f / 255.f, 32.f / 255.f});
    source.srgbDecode = true;
    uv.fill({1.25f, 0.5f});
    compareSolid({0.f, 1.f, 0.f});  // Clamp, even outside the authored UV range.
    info.sampler.repeatU = true;
    source.sourceTexture = gfx->newTexture(2, 1, bytes.data(), info);
    compareSolid({0.2158605f, 0.05126946f, 0.01444384f});
    info.sampler         = TextureSampler::linear();
    source.sourceTexture = gfx->newTexture(2, 1, bytes.data(), info);
    uv.fill({0.5f, 0.5f});
    compareSolid({0.10793025f, 0.52563473f, 0.00722192f});  // Decode before filtering.
    const std::array<uint8_t, 4> premultiplied{64, 0, 0, 128};
    auto                        *premultipliedTexture = gfx->newTexture(1, 1, premultiplied.data());
    premultipliedTexture->setAlphaConvention("premultiplied");
    source.sourceTexture = premultipliedTexture;
    source.srgbDecode    = false;
    compareSolid({0.5f, 0.f, 0.f});

    source.sourceTexture = original;
    source.srgbDecode    = true;
    uv.fill({0.75f, 0.5f});
    material.alphaMode = PathAlphaMode::Masked;
    REQUIRE(glm::length(read(prepare()) - glm::vec3(1.f)) < 0.003f);
    material.alphaMode = PathAlphaMode::Opaque;
    uv.fill({0.25f, 0.5f});
    auto snapshot = prepare();
    auto before   = read(snapshot);
    REQUIRE(prepare().generation == snapshot.generation);
    source.width      = 2;
    auto mixedSources = rt->preparePathScene(gfx, scene);
    REQUIRE(!mixedSources.ok());
    source.width = 0;
    const std::array<uint8_t, 8> blue{0, 0, 255, 255, 0, 0, 255, 255};
    REQUIRE(gfx->updateTexture(original, 2, 1, blue.data()));
    REQUIRE(glm::length(read(snapshot) - before) < 0.0001f);
    auto refreshed = prepare();
    REQUIRE(refreshed.generation != snapshot.generation);
    auto bluePixel = read(refreshed);
    REQUIRE(bluePixel.b > bluePixel.r + 0.1f);
#ifndef EVENGINE_WEBGPU
    auto *native = dynamic_cast<eve::graphics::vulkan::Graphics *>(gfx);
    REQUIRE(native != nullptr);
    const std::array<uint8_t, 8> green{0, 255, 0, 255, 0, 255, 0, 255};
    vkb::GenericBuffer           upload(native->getDevice(), vk::BufferUsageFlagBits::eTransferSrc, green.size(),
                                        vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);
    upload.updateLocal(vkb::FrameSlot::gpuIdle(), green.data(), green.size());
    eve::GpuResidentBufferView resident;
    resident.backend   = eve::GpuResidentBackend::Vulkan;
    resident.sizeBytes = green.size();
    const VkBuffer raw = upload.buffer;
    std::memcpy(&resident.nativeHandle, &raw, sizeof(raw));
    auto gpuWritten = native->updateTextureFromResidentRgba8(original, resident, 2, 1);
    REQUIRE(gpuWritten.ok());
    REQUIRE(glm::length(read(refreshed) - bluePixel) < 0.0001f);
    auto gpuSnapshot = prepare();
    REQUIRE(gpuSnapshot.generation != refreshed.generation);
    auto greenPixel = read(gpuSnapshot);
    REQUIRE(greenPixel.g > greenPixel.b + 0.1f);
    upload.release();
    refreshed = gpuSnapshot;
    bluePixel = greenPixel;
#endif
    REQUIRE(gfx->releaseTexture(original));
    auto releasedSource = rt->preparePathScene(gfx, scene);
    REQUIRE(!releasedSource.ok());
    REQUIRE(glm::length(read(refreshed) - bluePixel) < 0.0001f);
    source.sourceTexture = nullptr;
    delete original;
}

TEST_CASE("graphics.raytracing.path_scene.material_texture_roles") {
    using namespace eve::graphics;
    REQUIRE(eve::image::Image::create() != nullptr);
    auto *gfx = Graphics::create();
    gfx->initHeadless(16, 16);
    auto *rt = eve::cap::query<IRayTracing>();
    if (!rt || !rt->isAvailable()) {
        std::fprintf(stderr, "Material texture probe: provider/device unavailable; no dispatch executed\n");
        return;
    }
    const std::array<glm::vec3, 4> positions{{{-2.f, -2.f, .5f}, {2.f, -2.f, .5f}, {2.f, 2.f, .5f}, {-2.f, 2.f, .5f}}};
    const std::array<uint32_t, 6>  indices{0, 1, 2, 0, 2, 3};
    std::array<glm::vec2, 4>       uv;
    uv.fill({.25f, .25f});
    PathGeometry geometry{positions, {}, indices, 0, uv};
    PathInstance instance;
    PathMaterial material;
    material.roughness                = .6f;
    material.metallic                 = .8f;
    material.metallicRoughnessTexture = 0;
    std::array<glm::vec3, 1>      data{{{.9f, .25f, .5f}}};
    const std::array<uint8_t, 16> bytes{128, 64, 32, 0, 0, 255, 0, 0, 0, 0, 255, 0, 255, 255, 255, 0};
    TextureCreateInfo             info;
    info.sampler = TextureSampler::nearest();
    std::array<PathColorTexture, 2> textures;
    textures[0].width = textures[0].height = 1;
    textures[0].pixels                     = data;
    textures[1].sourceTexture              = gfx->newTexture(2, 2, bytes.data(), info);
    REQUIRE(textures[1].sourceTexture != nullptr);
    PathSceneDescription scene{std::span(&geometry, 1), std::span(&instance, 1), std::span(&material, 1), {}, textures};
    auto                *canvas = gfx->newHDRCanvas(16, 16);
    PathTraceView        view;
    view.eye           = {0.f, 0.f, -1.f};
    view.environment   = glm::vec3(1.f);
    view.samples       = 512;
    view.maxBounces    = 1;
    const auto prepare = [&]() {
        auto result = rt->preparePathScene(gfx, scene);
        REQUIRE(result.ok());
        return result.value();
    };
    const auto read = [&](PathSceneToken token) {
        auto result = rt->renderPaths(token, canvas, view);
        REQUIRE(result.ok());
        std::unique_ptr<eve::image::ImageData> image(canvas->newHDRImageData());
        REQUIRE(image != nullptr);
        auto pixel = image->getPixel(8, 8);
        return glm::vec3(pixel.r, pixel.g, pixel.b);
    };
    auto textured = read(prepare());
    data[0].r     = 0.f;
    REQUIRE(glm::length(read(prepare()) - textured) < .0001f);
    material.metallicRoughnessTexture = UINT32_MAX;
    material.roughness                = .15f;
    material.metallic                 = .4f;
    REQUIRE(glm::length(read(prepare()) - textured) < .003f);
    material.emission        = {2.f, 3.f, 4.f};
    material.emissionTexture = 1;
    view.maxBounces          = 0;
    REQUIRE(glm::length(read(prepare()) - glm::vec3(.431721f, .15380838f, .05777536f)) < .003f);
    textures[1].offset.x = .5f;
    REQUIRE(glm::length(read(prepare()) - glm::vec3(0.f, 3.f, 0.f)) < .003f);
    textures[1].scale  = glm::vec2(0.f);
    textures[1].offset = {.25f, .75f};
    REQUIRE(glm::length(read(prepare()) - glm::vec3(0.f, 0.f, 4.f)) < .003f);
    textures[1].scale    = {1.f, 2.f};
    textures[1].rotation = 1.57079632679f;
    textures[1].offset   = {.75f, 0.f};
    auto snapshot        = prepare();
    auto expected        = read(snapshot);
    REQUIRE(glm::length(expected - glm::vec3(.431721f, .15380838f, .05777536f)) < .003f);
    material.metallicRoughnessTexture = 1;
    REQUIRE(!rt->preparePathScene(gfx, scene).ok());
    material.metallicRoughnessTexture = UINT32_MAX;
    textures[1].rotation              = std::numeric_limits<float>::quiet_NaN();
    REQUIRE(!rt->preparePathScene(gfx, scene).ok());
    REQUIRE(glm::length(read(snapshot) - expected) < .0001f);
    // Off-camera emission exercises both explicit light sampling and secondary hits.
    textures[1].rotation = 0.f;
    textures[1].scale    = glm::vec2(1.f);
    textures[1].offset   = {.5f, 0.f};
    const std::array<glm::vec3, 4> emitterPositions{
        {{.3f, -2.f, -.25f}, {1.5f, -2.f, -.25f}, {1.5f, 2.f, -.25f}, {.3f, 2.f, -.25f}}};
    std::array<PathGeometry, 2> geometryPair{PathGeometry{positions, {}, indices, 0},
                                             PathGeometry{emitterPositions, {}, indices, 1, uv}};
    std::array<PathInstance, 2> instancePair{PathInstance{0}, PathInstance{1}};
    std::array<PathMaterial, 2> materialPair{};
    materialPair[1].baseColor       = glm::vec3(0.f);
    materialPair[1].emission        = glm::vec3(3.f);
    materialPair[1].emissionTexture = 1;
    scene                           = {geometryPair, instancePair, materialPair, {}, textures};
    view.environment                = glm::vec3(0.f);
    view.maxBounces                 = 1;
    view.samples                    = 1024;
    auto illuminated                = read(prepare());
    REQUIRE(illuminated.g > .01f);
    REQUIRE(illuminated.r < .0001f);
    REQUIRE(illuminated.b < .0001f);
    materialPair[1].emissionTexture = UINT32_MAX;
    materialPair[1].emission        = {0.f, 3.f, 0.f};
    REQUIRE(glm::length(read(prepare()) - illuminated) < .003f);
    materialPair[1].emissionTexture  = 1;
    materialPair[1].emission         = glm::vec3(3.f);
    materialPair[1].baseColorTexture = 1;
    materialPair[1].alphaMode        = PathAlphaMode::Masked;
    REQUIRE(glm::length(read(prepare())) < .0001f);
}

TEST_CASE("graphics.raytracing.path_scene.alpha_visibility") {
    using namespace eve::graphics;
    REQUIRE(eve::image::Image::create() != nullptr);
    auto *gfx = Graphics::create();
    gfx->initHeadless(16, 16);
    auto *rt = eve::cap::query<IRayTracing>();
    if (!rt || !rt->isAvailable()) {
        std::fprintf(stderr, "Path alpha probe: hardware/provider unavailable; no dispatch executed\n");
        return;
    }
    const std::array<glm::vec3, 4> positions{
        {{-2.f, -2.f, 0.5f}, {2.f, -2.f, 0.5f}, {2.f, 2.f, 0.5f}, {-2.f, 2.f, 0.5f}}};
    const std::array<uint32_t, 6> indices{0, 1, 2, 0, 2, 3};
    std::array<glm::vec2, 4>      uv;
    uv.fill({0.25f, 0.5f});
    PathGeometry geometry{positions, {}, indices, 0, uv};
    PathInstance instance;
    PathMaterial material;
    material.emission = {1.f, 0.f, 0.f};
    PathSceneDescription scene{std::span(&geometry, 1), std::span(&instance, 1), std::span(&material, 1)};
    auto                *canvas = gfx->newHDRCanvas(16, 16);
    PathTraceView        view;
    view.eye              = {0.f, 0.f, -1.f};
    view.environment      = {0.f, 0.f, 1.f};
    view.maxBounces       = 0;
    view.samples          = 512;
    const auto renderMean = [&]() {
        auto prepared = rt->preparePathScene(gfx, scene);
        REQUIRE(prepared.ok());
        auto rendered = rt->renderPaths(prepared.value(), canvas, view);
        REQUIRE(rendered.ok());
        std::unique_ptr<eve::image::ImageData> image(canvas->newHDRImageData());
        REQUIRE(image != nullptr);
        glm::vec3 sum(0.f);
        for (int y = 6; y < 10; ++y)
            for (int x = 6; x < 10; ++x) {
                auto pixel = image->getPixel(x, y);
                sum += glm::vec3(pixel.r, pixel.g, pixel.b);
            }
        return sum / 16.f;
    };
    material.opacity = 0.f;
    REQUIRE(std::abs(renderMean().r - 1.f) < 0.002f);  // Opaque ignores opacity.
    material.alphaMode = PathAlphaMode::Masked;
    REQUIRE(std::abs(renderMean().b - 1.f) < 0.002f);
    material.opacity = material.alphaCutoff;
    REQUIRE(std::abs(renderMean().r - 1.f) < 0.002f);  // Equality is accepted.
    material.alphaMode = PathAlphaMode::Blend;
    auto blended       = renderMean();
    REQUIRE(std::abs(blended.r - 0.5f) < 0.025f);
    REQUIRE(std::abs(blended.b - 0.5f) < 0.025f);
    REQUIRE(glm::length(renderMean() - blended) < 0.0001f);
    const std::array<glm::vec3, 2> texels{glm::vec3(1.f), glm::vec3(1.f)};
    std::array<float, 2>           alpha{0.f, 1.f};
    PathColorTexture               texture{2, 1, texels, alpha};
    scene.colorTextures       = std::span(&texture, 1);
    material.baseColorTexture = 0;
    material.opacity          = 1.f;
    material.alphaMode        = PathAlphaMode::Masked;
    REQUIRE(std::abs(renderMean().b - 1.f) < 0.002f);
    uv.fill({0.75f, 0.5f});
    REQUIRE(std::abs(renderMean().r - 1.f) < 0.002f);
    alpha[1] = 0.f;  // Texture alpha edits must invalidate the scene cache.
    REQUIRE(std::abs(renderMean().b - 1.f) < 0.002f);
    auto valid = rt->preparePathScene(gfx, scene);
    REQUIRE(valid.ok());
    alpha[1]          = std::numeric_limits<float>::quiet_NaN();
    auto invalidAlpha = rt->preparePathScene(gfx, scene);
    REQUIRE(!invalidAlpha.ok());
    alpha[1]          = 0.f;
    texture.alpha     = std::span(alpha).first(1);
    auto invalidCount = rt->preparePathScene(gfx, scene);
    REQUIRE(!invalidCount.ok());
    texture.alpha      = alpha;
    material.alphaMode = static_cast<PathAlphaMode>(99);
    auto invalidMode   = rt->preparePathScene(gfx, scene);
    REQUIRE(!invalidMode.ok());
    material.alphaMode  = PathAlphaMode::Masked;
    material.opacity    = -1.f;
    auto invalidOpacity = rt->preparePathScene(gfx, scene);
    REQUIRE(!invalidOpacity.ok());
    material.opacity = 1.f;
    auto preserved   = rt->renderPaths(valid.value(), canvas, view);
    REQUIRE(preserved.ok());

    // Camera misses the blocker, but directional-light shadow rays cross it.
    const std::array<glm::vec3, 4> blockerPositions{
        {{0.3f, -2.f, -0.25f}, {1.5f, -2.f, -0.25f}, {1.5f, 2.f, -0.25f}, {0.3f, 2.f, -0.25f}}};
    std::array<PathGeometry, 2> geometryPair{PathGeometry{positions, {}, indices, 0},
                                             PathGeometry{blockerPositions, {}, indices, 1}};
    std::array<PathInstance, 2> instancePair{PathInstance{0}, PathInstance{1}};
    std::array<PathMaterial, 2> materialPair{};
    materialPair[1].alphaMode = PathAlphaMode::Blend;
    materialPair[1].baseColor = glm::vec3(0.f);
    PathLight light;
    light.kind              = PathLightKind::Directional;
    light.directionToLight  = {1.f, 0.f, -1.f};
    light.strength          = glm::vec3(1.f);
    scene                   = {geometryPair, instancePair, materialPair, std::span(&light, 1)};
    view.environment        = glm::vec3(0.f);
    view.maxBounces         = 1;
    materialPair[1].opacity = 0.f;
    float unobstructed      = renderMean().r;
    REQUIRE(unobstructed > 0.1f);
    materialPair[1].opacity = 1.f;
    REQUIRE(renderMean().r < 0.0001f);
    materialPair[1].opacity = 0.25f;
    REQUIRE(std::abs(renderMean().r / unobstructed - 0.75f) < 0.04f);
    materialPair[1].alphaMode = PathAlphaMode::Masked;
    REQUIRE(std::abs(renderMean().r / unobstructed - 1.f) < 0.001f);

    // NEE and BSDF hits must both respect coverage of an off-camera emitter.
    scene.lights              = {};
    materialPair[1].emission  = glm::vec3(3.f);
    materialPair[1].opacity   = 1.f;
    materialPair[1].alphaMode = PathAlphaMode::Blend;
    float fullEmission        = renderMean().r;
    REQUIRE(fullEmission > 0.01f);
    materialPair[1].opacity = 0.f;
    REQUIRE(renderMean().r < 0.0001f);
    materialPair[1].opacity = 0.5f;
    REQUIRE(std::abs(renderMean().r / fullEmission - 0.5f) < 0.06f);
}

TEST_CASE("graphics.raytracing.path_scene.world_capture") {
    using namespace eve::graphics;
    REQUIRE(eve::image::Image::create() != nullptr);
    auto *gfx = Graphics::create();
    gfx->initHeadless(16, 16);
    auto *rt = eve::cap::query<IRayTracing>();
    if (!rt || !rt->isAvailable()) return;
    ecs::Table       world;
    ecs::ScopedTable scope(world);
    const float      positions[] = {-3.f, -3.f, 0.5f, 3.f, -3.f, 0.5f, 0.f, 3.f, 0.5f};
    const uint32_t   indices[]   = {0, 1, 2};
    auto            *mesh        = gfx->newMeshFromArrays(positions, nullptr, nullptr, 3, indices, 3);
    REQUIRE(mesh != nullptr);
    auto *object = Renderable3D::create();
    object->setMesh(mesh);
    // No camera exists and the raster LOD distance would cull this object.
    object->meshRenderer()->lodCullDistance = 0.001f;
    object->meshRenderer()->r               = 0.2f;
    object->meshRenderer()->g               = 0.4f;
    object->meshRenderer()->b               = 0.8f;
    PathCaptureObserver observed(*rt);
    for (int i = 0; i < 128; ++i) {
        auto *duplicate = Renderable3D::create();
        duplicate->setMesh(mesh);
        duplicate->setPosition(10.f + float(i), 0.f, 0.f);
        duplicate->meshRenderer()->r = 0.2f;
        duplicate->meshRenderer()->g = 0.4f;
        duplicate->meshRenderer()->b = 0.8f;
    }
    auto captured = preparePathWorld(world, *gfx, observed);
    REQUIRE(captured.ok());
    REQUIRE(observed.geometryCount == 1);
    REQUIRE(observed.instanceCount == 129);
    PathTraceView view;
    view.eye         = {0.f, 0.f, -1.f};
    view.environment = {1.f, 1.f, 1.f};
    view.samples     = 64;
    auto *canvas     = gfx->newHDRCanvas(16, 16);
    auto  rendered   = rt->renderPaths(captured.value(), canvas, view);
    REQUIRE(rendered.ok());
    std::unique_ptr<eve::image::ImageData> initial(canvas->newHDRImageData());
    REQUIRE(initial != nullptr);
    auto pixel = initial->getPixel(8, 8);
    REQUIRE(pixel.b > pixel.g);
    REQUIRE(pixel.g > pixel.r);
    REQUIRE(pixel.r > 0.05f);
    auto identical = preparePathWorld(world, *gfx, observed);
    REQUIRE(identical.ok());
    REQUIRE(identical.value().generation == captured.value().generation);
    // Failed conversion must preserve the already-published scene.
    object->meshRenderer()->receiveLight = false;
    auto rejected                        = preparePathWorld(world, *gfx, *rt);
    REQUIRE(!rejected.ok());
    auto preserved = rt->renderPaths(captured.value(), canvas, view);
    REQUIRE(preserved.ok());
    std::unique_ptr<eve::image::ImageData> after(canvas->newHDRImageData());
    REQUIRE(after != nullptr);
    REQUIRE(std::abs(after->getPixel(8, 8).b - pixel.b) < 0.002f);
    object->meshRenderer()->receiveLight = true;
    auto originalOutput                  = rt->preparePathFrame(captured.value(), 16, 16);
    REQUIRE(originalOutput.ok());
    object->setPosition(100.f, 0.f, 0.f);
    auto transformed = preparePathWorld(world, *gfx, observed);
    REQUIRE(transformed.ok());
    REQUIRE(transformed.value().generation != captured.value().generation);
    auto transformedOutput = rt->preparePathFrame(transformed.value(), 16, 16);
    REQUIRE(transformedOutput.ok());
    REQUIRE(transformedOutput.value().generation == originalOutput.value().generation);
    auto unchangedTransform = preparePathWorld(world, *gfx, observed);
    REQUIRE(unchangedTransform.ok());
    REQUIRE(unchangedTransform.value().generation == transformed.value().generation);
    auto transformedRender = rt->renderPaths(transformed.value(), canvas, view);
    REQUIRE(transformedRender.ok());
    std::unique_ptr<eve::image::ImageData> transformedImage(canvas->newHDRImageData());
    REQUIRE(transformedImage != nullptr);
    REQUIRE(std::abs(transformedImage->getPixel(8, 8).r - 1.f) < 0.002f);
    object->meshRenderer()->roughness = 0.8f;
    auto moved                        = preparePathWorld(world, *gfx, observed);
    REQUIRE(moved.ok());
    REQUIRE(observed.geometryCount == 2);
    REQUIRE(observed.instanceCount == 129);
    auto stale = rt->renderPaths(captured.value(), canvas, view);
    REQUIRE(!stale.ok());
    auto movedRender = rt->renderPaths(moved.value(), canvas, view);
    REQUIRE(movedRender.ok());
    std::unique_ptr<eve::image::ImageData> background(canvas->newHDRImageData());
    REQUIRE(background != nullptr);
    REQUIRE(std::abs(background->getPixel(8, 8).r - 1.f) < 0.002f);
    object->setPosition(0.f, 0.f, 0.f);
    auto *spot              = Light3D::createLight("spot");
    spot->data()->z         = -1.5f;
    spot->data()->dx        = 0.f;
    spot->data()->dy        = 0.f;
    spot->data()->dz        = 1.f;
    spot->data()->intensity = 8.f;
    view.environment        = glm::vec3(0.f);
    auto spotWorld          = preparePathWorld(world, *gfx, observed);
    REQUIRE(spotWorld.ok());
    auto spotRendered = rt->renderPaths(spotWorld.value(), canvas, view);
    REQUIRE(spotRendered.ok());
    std::unique_ptr<eve::image::ImageData> spotPixels(canvas->newHDRImageData());
    REQUIRE(spotPixels != nullptr);
    REQUIRE(spotPixels->getPixel(8, 8).b > 0.01f);
    spot->data()->dz = -1.f;
    auto awayWorld   = preparePathWorld(world, *gfx, observed);
    REQUIRE(awayWorld.ok());
    auto awayRendered = rt->renderPaths(awayWorld.value(), canvas, view);
    REQUIRE(awayRendered.ok());
    std::unique_ptr<eve::image::ImageData> awayPixels(canvas->newHDRImageData());
    REQUIRE(awayPixels != nullptr);
    REQUIRE(awayPixels->getPixel(8, 8).b < 0.0001f);
    spot->data()->enabled = false;
    view.environment      = glm::vec3(1.f);
    Material alphaMaterial;
    alphaMaterial.setTint(0.f, 0.f, 1.f, 0.25f);
    alphaMaterial.setSurfaceMode("masked");
    object->setMaterial(&alphaMaterial);
    for (int variant = 0; variant < 3; ++variant) {
        alphaMaterial.setAlphaCutoff(variant == 0 ? 0.5f : 0.25f);
        if (variant == 2) {
            object->setMaterial(nullptr);
            object->meshRenderer()->a = 0.f;
        }
        auto alphaWorld = preparePathWorld(world, *gfx, observed);
        REQUIRE(alphaWorld.ok());
        auto alphaFrame = rt->renderPaths(alphaWorld.value(), canvas, view);
        REQUIRE(alphaFrame.ok());
        std::unique_ptr<eve::image::ImageData> alphaPixels(canvas->newHDRImageData());
        REQUIRE(alphaPixels != nullptr);
        const auto alphaPixel = alphaPixels->getPixel(8, 8);
        if (variant == 1) {
            REQUIRE(alphaPixel.b > alphaPixel.r + 0.1f);
        } else {
            REQUIRE(std::abs(alphaPixel.r - 1.f) < 0.002f);
            REQUIRE(std::abs(alphaPixel.b - 1.f) < 0.002f);
        }
    }
    object->meshRenderer()->a = 1.f;
    const std::array<uint8_t, 4> redTexture{255, 0, 0, 255}, greenTexture{0, 255, 0, 255};
    auto                        *albedo = gfx->newTexture(1, 1, redTexture.data());
    REQUIRE(albedo != nullptr);
    object->meshRenderer()->texture = albedo;
    auto texturedWorld              = preparePathWorld(world, *gfx, observed);
    REQUIRE(texturedWorld.ok());
    auto sameTexture = preparePathWorld(world, *gfx, observed);
    REQUIRE(sameTexture.ok());
    REQUIRE(sameTexture.value().generation == texturedWorld.value().generation);
    auto textureFrame = rt->renderPaths(texturedWorld.value(), canvas, view);
    REQUIRE(textureFrame.ok());
    std::unique_ptr<eve::image::ImageData> texturePixels(canvas->newHDRImageData());
    REQUIRE(texturePixels != nullptr);
    REQUIRE(texturePixels->getPixel(8, 8).r > texturePixels->getPixel(8, 8).g + 0.01f);
    REQUIRE(gfx->updateTexture(albedo, 1, 1, greenTexture.data()));
    auto updatedTexture = preparePathWorld(world, *gfx, observed);
    REQUIRE(updatedTexture.ok());
    REQUIRE(updatedTexture.value().generation != texturedWorld.value().generation);
    auto updatedFrame = rt->renderPaths(updatedTexture.value(), canvas, view);
    REQUIRE(updatedFrame.ok());
    std::unique_ptr<eve::image::ImageData> updatedPixels(canvas->newHDRImageData());
    REQUIRE(updatedPixels != nullptr);
    REQUIRE(updatedPixels->getPixel(8, 8).g > updatedPixels->getPixel(8, 8).r + 0.01f);
    alphaMaterial.setTint(1.f, 1.f, 1.f, 1.f);
    alphaMaterial.setSurfaceMode("opaque");
    alphaMaterial.setAlbedoTexture(albedo);
    object->setMaterial(&alphaMaterial);
    auto materialTexture = preparePathWorld(world, *gfx, observed);
    REQUIRE(materialTexture.ok());
    auto materialFrame = rt->renderPaths(materialTexture.value(), canvas, view);
    REQUIRE(materialFrame.ok());
    std::unique_ptr<eve::image::ImageData> materialPixels(canvas->newHDRImageData());
    REQUIRE(materialPixels != nullptr);
    REQUIRE(materialPixels->getPixel(8, 8).g > materialPixels->getPixel(8, 8).r + 0.1f);
    object->setMaterial(nullptr);
}

TEST_CASE("graphics.raytracing.path_scene.temporal_reprojection") {
    using namespace eve::graphics;
    REQUIRE(eve::image::Image::create() != nullptr);
    constexpr int edge = 48;
    auto         *gfx  = Graphics::create();
    gfx->initHeadless(edge, edge);
    auto *rt = eve::cap::query<IRayTracing>();
    if (!rt || !rt->isAvailable()) {
        std::fprintf(stderr, "Temporal path probe: provider/device unavailable; no dispatch executed\n");
        return;
    }
    const std::array<glm::vec3, 4> positions{{{-4.f, -4.f, .5f}, {4.f, -4.f, .5f}, {4.f, 4.f, .5f}, {-4.f, 4.f, .5f}}};
    const std::array<uint32_t, 6>  indices{0, 1, 2, 0, 2, 3};
    PathGeometry                   geometry{positions, {}, indices, 0};
    PathInstance                   instance;
    PathMaterial                   material;
    material.baseColor = {.2f, .4f, .8f};
    PathLight light;
    light.kind     = PathLightKind::Point;
    light.position = {1.f, -1.f, -.5f};
    light.strength = glm::vec3(2.f);
    PathSceneDescription scene{std::span(&geometry, 1), std::span(&instance, 1), std::span(&material, 1),
                               std::span(&light, 1)};
    auto                 prepared = rt->preparePathScene(gfx, scene);
    REQUIRE(prepared.ok());
    auto          token  = prepared.value();
    auto         *canvas = gfx->newHDRCanvas(edge, edge);
    PathTraceView view;
    view.environment  = glm::vec3(1.f);
    view.maxBounces   = 1;
    const auto camera = [&](float x) {
        view.eye         = {x, 0.f, -1.f};
        view.invViewProj = glm::inverse(perspectiveVulkanRH_ZO(glm::radians(60.f), 1.f, .01f, 100.f) *
                                        glm::lookAtRH(view.eye, glm::vec3(x, 0.f, .5f), glm::vec3(0.f, 1.f, 0.f)));
    };
    const auto render = [&]() {
        REQUIRE(rt->renderPaths(token, canvas, view).ok());
        std::unique_ptr<eve::image::ImageData> image(canvas->newHDRImageData());
        REQUIRE(image != nullptr);
        std::vector<glm::vec3> pixels;
        for (int y = 0; y < edge; ++y)
            for (int x = 0; x < edge; ++x) {
                auto pixel = image->getPixel(x, y);
                pixels.push_back({pixel.r, pixel.g, pixel.b});
            }
        return pixels;
    };
    const auto mse = [&](const auto &actual, const auto &expected) {
        double error = 0;
        int    count = 0;
        for (int y = 8; y < edge - 8; ++y)
            for (int x = 8; x < edge - 8; ++x) {
                auto difference = actual[size_t(y) * edge + x] - expected[size_t(y) * edge + x];
                error += glm::dot(difference, difference);
                ++count;
            }
        return error / double(count * 3);
    };
    camera(0.f);
    view.samples     = 1024;
    view.firstSample = 10000;
    view.denoise     = PathDenoise::Spatial;
    auto reference   = render();
    camera(.03f);
    auto movedReference = render();
    view.samples        = 1;
    view.firstSample    = 32;
    auto movedSpatial   = render();
    camera(0.f);
    view.firstSample = 0;
    auto spatial     = render();
    view.denoise     = PathDenoise::Temporal;
    auto first       = render();
    REQUIRE(mse(first, spatial) < 1e-8);
    auto invalid           = view;
    invalid.denoise        = PathDenoise::Spatial;
    invalid.firstSample    = 1;
    invalid.historySamples = 1;
    REQUIRE(!rt->renderPaths(token, canvas, invalid).ok());
    invalid             = view;
    invalid.invViewProj = glm::mat4(0.f);
    REQUIRE(!rt->renderPaths(token, canvas, invalid).ok());
    for (uint32_t frame = 1; frame < 32; ++frame) {
        view.firstSample = frame;
        REQUIRE(rt->renderPaths(token, canvas, view).ok());
    }
    view.firstSample    = 32;
    auto   accumulated  = render();
    double spatialError = mse(spatial, reference), temporalError = mse(accumulated, reference);
    std::fprintf(stderr, "Temporal static MSE: spatial=%g temporal=%g\n", spatialError, temporalError);
    REQUIRE(spatialError > 1e-7);
    REQUIRE(temporalError < spatialError * .7);
    camera(.03f);
    view.firstSample  = 33;
    auto   moved      = render();
    double movedError = mse(moved, movedReference), movedSpatialError = mse(movedSpatial, movedReference);
    std::fprintf(stderr, "Temporal camera MSE: spatial=%g temporal=%g\n", movedSpatialError, movedError);
    REQUIRE(movedError < movedSpatialError * .8);
    view.firstSample          = 34;
    view.resetTemporalHistory = true;
    auto reset                = render();
    view.denoise              = PathDenoise::Spatial;
    REQUIRE(mse(reset, render()) < 1e-8);
    view.denoise              = PathDenoise::Temporal;
    view.resetTemporalHistory = false;
    view.historySamples       = 1;
    REQUIRE(!rt->renderPaths(token, canvas, view).ok());
    view.historySamples = 0;
    view.firstSample    = 35;
    render();
    material.baseColor = {.8f, .1f, .1f};
    prepared           = rt->preparePathScene(gfx, scene);
    REQUIRE(prepared.ok());
    token            = prepared.value();
    view.firstSample = 36;
    auto changed     = render();
    view.denoise     = PathDenoise::Spatial;
    REQUIRE(mse(changed, render()) < 1e-8);
    view.denoise     = PathDenoise::Temporal;
    view.firstSample = 37;
    render();
    view.environment = glm::vec3(.1f);
    view.firstSample = 38;
    auto relit       = render();
    view.denoise     = PathDenoise::Spatial;
    REQUIRE(mse(relit, render()) < 1e-8);
    view.denoise     = PathDenoise::Temporal;
    view.firstSample = 39;
    render();
    view.firstSample   = 100;
    auto discontinuous = render();
    view.denoise       = PathDenoise::Spatial;
    REQUIRE(mse(discontinuous, render()) < 1e-8);
    view.denoise     = PathDenoise::Temporal;
    view.firstSample = 101;
    render();
    canvas           = gfx->newHDRCanvas(edge + 4, edge + 4);
    view.firstSample = 102;
    auto resized     = render();
    view.denoise     = PathDenoise::Spatial;
    REQUIRE(mse(resized, render()) < 1e-8);

    // A nearby red occluder reveals a blue background under lateral camera motion.
    // The mask uses world-space visibility in both cameras, not same-pixel color changes.
    canvas = gfx->newHDRCanvas(edge, edge);
    const std::array<glm::vec3, 4> foreground{
        {{-.25f, -4.f, -.4f}, {.25f, -4.f, -.4f}, {.25f, 4.f, -.4f}, {-.25f, 4.f, -.4f}}};
    std::array<PathGeometry, 2> layers{geometry, PathGeometry{foreground, {}, indices, 1}};
    std::array<PathInstance, 2> layerInstances{};
    layerInstances[1].geometry = 1;
    std::array<PathMaterial, 2> layerMaterials{};
    layerMaterials[0].baseColor = glm::vec3(0.f);
    layerMaterials[0].emission  = {.02f, .1f, 1.f};
    layerMaterials[1].baseColor = glm::vec3(0.f);
    layerMaterials[1].emission  = {4.f, .02f, .01f};
    view.maxBounces             = 0;  // Isolate visibility from real interreflection between the emissive layers.
    PathSceneDescription layeredScene{layers, layerInstances, layerMaterials};
    prepared = rt->preparePathScene(gfx, layeredScene);
    REQUIRE(prepared.ok());
    token            = prepared.value();
    view.environment = glm::vec3(0.f);
    for (uint32_t batch : {1u, 2u}) {
        view.samples = batch;
        view.denoise = PathDenoise::Temporal;
        camera(0.f);
        for (uint32_t frame = 0; frame < 32; ++frame) {
            view.firstSample = frame * batch;
            REQUIRE(rt->renderPaths(token, canvas, view).ok());
        }
        camera(.08f);
        view.firstSample          = 32 * batch;
        auto revealed             = render();
        view.resetTemporalHistory = true;
        auto freshReveal          = render();
        view.resetTemporalHistory = false;
        int    revealedPixels     = 0;
        double revealError        = 0.;
        for (int y = 8; y < edge - 8; ++y)
            for (int x = 0; x < edge; ++x) {
                const glm::vec2 ndc             = (glm::vec2(x, y) + .5f) / float(edge) * 2.f - 1.f;
                auto            farPoint        = view.invViewProj * glm::vec4(ndc, 1.f, 1.f);
                const auto      ray             = glm::vec3(farPoint) / farPoint.w - view.eye;
                const auto      background      = view.eye + ray * ((.5f - view.eye.z) / ray.z);
                const float     oldIntersection = background.x * .4f;
                const float     newIntersection = view.eye.x + (background.x - view.eye.x) * .4f;
                const size_t    pixel           = size_t(y) * edge + x;
                // Exclude stochastic silhouette coverage; count only unambiguous new background.
                if (std::abs(oldIntersection) >= .245f || newIntersection <= .255f || freshReveal[pixel].r > .03f)
                    continue;
                ++revealedPixels;
                const auto delta = revealed[pixel] - freshReveal[pixel];
                revealError += glm::dot(delta, delta);
                REQUIRE(revealed[pixel].r < .03f);
                REQUIRE(revealed[pixel].b > .99f);
            }
        std::fprintf(stderr, "Temporal disocclusion: pixels=%d squared-error=%g\n", revealedPixels, revealError);
        REQUIRE(revealedPixels >= 16);
        REQUIRE(revealError / double(revealedPixels * 3) < 1e-7);
    }
    view.denoise = PathDenoise::Spatial;

    // A stationary pixel estimates coverage of both surfaces. First-hit guides
    // fluctuate with stochastic transparency and must not discard that history.
    layerMaterials[1].alphaMode = PathAlphaMode::Blend;
    layerMaterials[1].opacity   = .5f;
    prepared                    = rt->preparePathScene(gfx, layeredScene);
    REQUIRE(prepared.ok());
    token = prepared.value();
    camera(0.f);
    view.samples           = 1024;
    view.firstSample       = 10000;
    auto coverageReference = render();
    view.samples           = 1;
    view.firstSample       = 0;
    auto coverageSpatial   = render();
    view.denoise           = PathDenoise::Temporal;
    for (uint32_t frame = 0; frame < 63; ++frame) {
        view.firstSample = frame;
        REQUIRE(rt->renderPaths(token, canvas, view).ok());
    }
    view.firstSample                   = 63;
    auto         coverageTemporal      = render();
    const double coverageSpatialError  = mse(coverageSpatial, coverageReference);
    const double coverageTemporalError = mse(coverageTemporal, coverageReference);
    std::fprintf(stderr, "Temporal static coverage MSE: spatial=%g temporal=%g\n", coverageSpatialError,
                 coverageTemporalError);
    REQUIRE(coverageSpatialError > 1e-3);
    REQUIRE(coverageTemporalError < coverageSpatialError * .2);

    // Put an opaque vertical silhouette through a pixel center. Complementary
    // subpixel pairs must preserve partial coverage without randomly changing
    // the reconstruction surface. Reset history each frame to expose jitter.
    layerMaterials[1].alphaMode = PathAlphaMode::Opaque;
    layerMaterials[1].opacity   = 1.f;
    prepared                    = rt->preparePathScene(gfx, layeredScene);
    REQUIRE(prepared.ok());
    token                     = prepared.value();
    const int   boundaryPixel = edge / 2;
    const float ndcX          = 2.f * (float(boundaryPixel) + .5f) / float(edge) - 1.f;
    camera(.25f - .6f * std::tan(glm::radians(30.f)) * ndcX);
    view.samples               = 2;
    view.resetTemporalHistory  = true;
    view.firstSample           = 0;
    const auto   edgeReference = render();
    const size_t edgeIndex     = size_t(edge / 2) * edge + boundaryPixel;
    REQUIRE(edgeReference[edgeIndex].r > .1f);
    REQUIRE(edgeReference[edgeIndex].r < 3.9f);
    REQUIRE(edgeReference[edgeIndex].b > .05f);
    REQUIRE(edgeReference[edgeIndex].b < .95f);
    double edgeJitter = 0.;
    for (uint32_t frame = 1; frame <= 16; ++frame) {
        view.firstSample      = frame * 2;
        const auto pixels     = render();
        const auto difference = pixels[edgeIndex] - edgeReference[edgeIndex];
        edgeJitter += glm::dot(difference, difference);
    }
    std::fprintf(stderr, "Temporal silhouette pair jitter: squared-error=%g\n", edgeJitter);
    REQUIRE(edgeJitter < 1e-7);
}

TEST_CASE("graphics.raytracing.path_scene.normal_mapping") {
    using namespace eve::graphics;
    REQUIRE(eve::image::Image::create() != nullptr);
    auto *gfx = Graphics::create();
    gfx->initHeadless(16, 16);
    auto *rt = eve::cap::query<IRayTracing>();
    if (!rt || !rt->isAvailable()) {
        std::fprintf(stderr, "Normal path probe: provider/device unavailable; no dispatch executed\n");
        return;
    }
    const std::array<glm::vec3, 4> positions{{{-2.f, -2.f, .5f}, {2.f, -2.f, .5f}, {2.f, 2.f, .5f}, {-2.f, 2.f, .5f}}};
    std::array<glm::vec3, 4>       normals;
    normals.fill({0.f, 0.f, -1.f});
    std::array<glm::vec2, 4>      uv{{{0.f, 0.f}, {1.f, 0.f}, {1.f, 1.f}, {0.f, 1.f}}};
    const std::array<uint32_t, 6> indices{0, 1, 2, 0, 2, 3};
    PathGeometry                  geometry{positions, normals, indices, 0, uv};
    PathInstance                  instance;
    PathMaterial                  material;
    material.normalTexture = 0;
    std::array<glm::vec3, 1> texels{{{.8f, .5f, .9f}}};
    PathColorTexture         source;
    source.width = source.height = 1;
    source.pixels                = texels;
    PathLight light;
    light.kind             = PathLightKind::Directional;
    light.directionToLight = {1.f, 0.f, -1.f};
    light.strength         = glm::vec3(1.f);
    PathSceneDescription scene{std::span(&geometry, 1), std::span(&instance, 1), std::span(&material, 1),
                               std::span(&light, 1), std::span(&source, 1)};
    PathTraceView        view;
    view.eye          = {0.f, 0.f, -1.f};
    view.environment  = glm::vec3(0.f);
    view.maxBounces   = 1;
    view.samples      = 512;
    auto      *canvas = gfx->newHDRCanvas(16, 16);
    const auto read   = [&](PathSceneToken token) {
        REQUIRE(rt->renderPaths(token, canvas, view).ok());
        std::unique_ptr<eve::image::ImageData> image(canvas->newHDRImageData());
        REQUIRE(image != nullptr);
        auto pixel = image->getPixel(8, 8);
        return glm::vec3(pixel.r, pixel.g, pixel.b);
    };
    const auto prepare = [&]() {
        auto result = rt->preparePathScene(gfx, scene);
        REQUIRE(result.ok());
        return result.value();
    };
    const auto compareNormal = [&](glm::vec3 expectedWorld) {
        auto mapped            = read(prepare());
        material.normalTexture = UINT32_MAX;
        normals.fill(glm::transpose(glm::mat3(instance.transform)) * expectedWorld);
        auto reference = read(prepare());
        REQUIRE(glm::length(mapped - reference) < .003f);
        material.normalTexture = 0;
        normals.fill({0.f, 0.f, -1.f});
        return mapped;
    };
    auto tilted     = compareNormal({.6f, 0.f, -.8f});
    source.rotation = 1.57079632679f;
    compareNormal({0.f, -.6f, -.8f});
    source.rotation = 0.f;
    source.scale.x  = -1.f;
    compareNormal({-.6f, 0.f, -.8f});
    source.scale.x       = 1.f;
    material.normalScale = 0.f;
    auto flat            = compareNormal({0.f, 0.f, -1.f});
    REQUIRE(tilted.r > flat.r + .03f);
    material.normalScale = .5f;
    compareNormal(glm::normalize(glm::vec3(.3f, 0.f, -.8f)));
    material.normalScale = -.5f;
    compareNormal(glm::normalize(glm::vec3(-.3f, 0.f, -.8f)));
    material.normalScale     = 1.f;
    instance.transform[0][0] = -2.f;
    instance.transform[1][1] = .5f;
    compareNormal({-.6f, 0.f, -.8f});
    instance.transform    = glm::mat4(1.f);
    instance.transform[0] = {0.f, 2.f, 0.f, 0.f};
    instance.transform[1] = {-.5f, 0.f, 0.f, 0.f};
    compareNormal({0.f, .6f, -.8f});
    instance.transform = glm::mat4(1.f);
    std::array<glm::vec3, 4> tangents, bitangents;
    tangents.fill({0.f, 1.f, 0.f});
    bitangents.fill({-1.f, 0.f, 0.f});
    geometry.tangents   = tangents;
    geometry.bitangents = bitangents;
    uv.fill({.5f, .5f});
    compareNormal({0.f, .6f, -.8f});
    source.rotation = 1.57079632679f;
    compareNormal({0.f, .6f, -.8f});
    source.rotation     = 0.f;
    auto snapshot       = prepare();
    auto before         = read(snapshot);
    geometry.bitangents = std::span(bitangents).first(1);
    REQUIRE(!rt->preparePathScene(gfx, scene).ok());
    geometry.tangents   = {};
    geometry.bitangents = {};
    REQUIRE(!rt->preparePathScene(gfx, scene).ok());
    REQUIRE(glm::length(read(snapshot) - before) < .0001f);
    geometry.tangents    = tangents;
    geometry.bitangents  = bitangents;
    material.normalScale = std::numeric_limits<float>::quiet_NaN();
    REQUIRE(!rt->preparePathScene(gfx, scene).ok());
    material.normalScale = 1.f;

    // Authoring mutations must invalidate source-mesh capture without retaining mesh pointers.
    uv         = {{{0.f, 0.f}, {1.f, 0.f}, {1.f, 1.f}, {0.f, 1.f}}};
    auto *mesh = gfx->newMeshFromArrays(&positions[0].x, &normals[0].x, &uv[0].x, 4, indices.data(), 6);
    REQUIRE(mesh != nullptr);
    std::vector<float> t(12), b(12);
    for (int i = 0; i < 4; ++i) {
        t[i * 3]     = 1.f;
        b[i * 3 + 1] = 1.f;
    }
    auto revision = mesh->tangentFrameRevision();
    REQUIRE(mesh->setTangentFrame(t, b).ok());
    REQUIRE(mesh->tangentFrameRevision() != revision);
    ecs::Table       world;
    ecs::ScopedTable scope(world);
    auto            *object = Renderable3D::create();
    object->setMesh(mesh);
    const std::array<uint8_t, 4> normalPixel{204, 128, 230, 255};
    auto                        *normalTexture = gfx->newTexture(1, 1, normalPixel.data());
    REQUIRE(normalTexture != nullptr);
    Material   authored;
    PbrSurface pbr;
    auto      &binding = pbr.textures[size_t(PbrTextureSlot::Normal)];
    binding.texture    = normalTexture;
    binding.srgbDecode = false;
    REQUIRE(authored.setPbrSurface(pbr).ok());
    object->setMaterial(&authored);
    auto *sun              = Light3D::createLight("dir");
    sun->data()->dx        = 1.f;
    sun->data()->dy        = 0.f;
    sun->data()->dz        = -1.f;
    sun->data()->intensity = 1.f;
    const auto capture     = [&]() {
        auto result = preparePathWorld(world, *gfx, *rt);
        REQUIRE(result.ok());
        return result.value();
    };
    auto first   = capture();
    auto initial = read(first);
    REQUIRE(capture().generation == first.generation);
    std::vector<float> rotatedT(12), rotatedB(12);
    for (int i = 0; i < 4; ++i) {
        rotatedT[i * 3 + 1] = 1.f;
        rotatedB[i * 3]     = -1.f;
    }
    REQUIRE(mesh->setTangentFrame(rotatedT, rotatedB).ok());
    auto changed = capture();
    REQUIRE(changed.generation != first.generation);
    REQUIRE(initial.r > read(changed).r + .03f);
    revision = mesh->tangentFrameRevision();
    REQUIRE(!mesh->setTangentFrame(t, t).ok());
    REQUIRE(mesh->tangentFrameRevision() == revision);
    REQUIRE(capture().generation == changed.generation);
    REQUIRE(mesh->adoptTangentFrame(std::move(t), std::move(b)).ok());
    REQUIRE(mesh->tangentFrameRevision() != revision);
    auto restored = capture();
    REQUIRE(glm::length(read(restored) - initial) < .003f);
    REQUIRE(mesh->setTangentFrame({}, {}).ok());
    auto derived = capture();
    REQUIRE(derived.generation != restored.generation);
    REQUIRE(glm::length(read(derived) - initial) < .003f);
    const std::array<float, 8> mirroredUv{1.f, 0.f, 0.f, 0.f, 0.f, 1.f, 1.f, 1.f};
    REQUIRE(mesh->setTexcoordSet(0, mirroredUv).ok());
    auto mirrored = capture();
    REQUIRE(mirrored.generation != derived.generation);
    REQUIRE(initial.r > read(mirrored).r + .03f);
    const std::array<float, 8> originalUv{0.f, 0.f, 1.f, 0.f, 1.f, 1.f, 0.f, 1.f};
    REQUIRE(mesh->setTexcoordSet(0, originalUv).ok());
    derived = capture();
    REQUIRE(glm::length(read(derived) - initial) < .003f);
    binding.srgbDecode = true;
    REQUIRE(authored.setPbrSurface(pbr).ok());
    REQUIRE(!preparePathWorld(world, *gfx, *rt).ok());
    REQUIRE(glm::length(read(derived) - initial) < .003f);
    object->setMaterial(nullptr);
}

TEST_CASE("graphics.raytracing.path_scene.world_pbr_material") {
    using namespace eve::graphics;
    REQUIRE(eve::image::Image::create() != nullptr);
    auto *gfx = Graphics::create();
    gfx->initHeadless(16, 16);
    auto *rt = eve::cap::query<IRayTracing>();
    if (!rt || !rt->isAvailable()) {
        std::fprintf(stderr, "PBR world probe: provider/device unavailable; no dispatch executed\n");
        return;
    }
    ecs::Table       world;
    ecs::ScopedTable scope(world);
    const float      positions[]{-3.f, -3.f, .5f, 3.f, -3.f, .5f, 0.f, 3.f, .5f};
    const float      uv[]{.25f, .5f, .25f, .5f, .25f, .5f};
    const uint32_t   indices[]{0, 1, 2};
    auto            *mesh = gfx->newMeshFromArrays(positions, nullptr, uv, 3, indices, 3);
    REQUIRE(mesh != nullptr);
    auto *object = Renderable3D::create();
    object->setMesh(mesh);
    Material material;
    object->setMaterial(&material);
    const std::array<uint8_t, 8> pixels{255, 0, 0, 255, 0, 255, 0, 255};
    auto                        *texture = gfx->newTexture(2, 1, pixels.data());
    REQUIRE(texture != nullptr);
    PbrSurface pbr;
    pbr.emissive         = {2.f, 3.f, 4.f};
    pbr.emissiveStrength = 2.f;
    auto &emission       = pbr.textures[size_t(PbrTextureSlot::Emissive)];
    emission.texture     = texture;
    emission.magFilter   = 9728;
    emission.wrapS       = 10497;
    PathTraceView view;
    view.eye           = {0.f, 0.f, -1.f};
    view.environment   = glm::vec3(0.f);
    view.maxBounces    = 0;
    view.samples       = 256;
    auto      *canvas  = gfx->newHDRCanvas(16, 16);
    const auto prepare = [&]() {
        REQUIRE(material.setPbrSurface(pbr).ok());
        auto result = preparePathWorld(world, *gfx, *rt);
        REQUIRE(result.ok());
        return result.value();
    };
    const auto read = [&](PathSceneToken token) {
        REQUIRE(rt->renderPaths(token, canvas, view).ok());
        std::unique_ptr<eve::image::ImageData> image(canvas->newHDRImageData());
        REQUIRE(image != nullptr);
        auto pixel = image->getPixel(8, 8);
        return glm::vec3(pixel.r, pixel.g, pixel.b);
    };
    REQUIRE(glm::length(read(prepare()) - glm::vec3(4.f, 0.f, 0.f)) < .003f);
    emission.offset[0] = 1.f;
    REQUIRE(glm::length(read(prepare()) - glm::vec3(4.f, 0.f, 0.f)) < .003f);
    emission.wrapS = 33648;
    REQUIRE(glm::length(read(prepare()) - glm::vec3(0.f, 6.f, 0.f)) < .003f);
    emission.offset[0] = -.5f;
    REQUIRE(glm::length(read(prepare()) - glm::vec3(4.f, 0.f, 0.f)) < .003f);
    emission.magFilter = 9729;
    emission.offset[0] = .75f;
    REQUIRE(glm::length(read(prepare()) - glm::vec3(0.f, 6.f, 0.f)) < .003f);
    emission.wrapS = 10497;
    REQUIRE(glm::length(read(prepare()) - glm::vec3(2.f, 3.f, 0.f)) < .003f);
    emission.wrapS = 33071;
    REQUIRE(glm::length(read(prepare()) - glm::vec3(0.f, 6.f, 0.f)) < .003f);
    auto token = prepare();
    REQUIRE(prepare().generation == token.generation);
    const auto previous = read(token);
    pbr.clearcoatFactor = .5f;
    REQUIRE(material.setPbrSurface(pbr).ok());
    REQUIRE(!preparePathWorld(world, *gfx, *rt).ok());
    REQUIRE(glm::length(read(token) - previous) < .0001f);
    pbr.clearcoatFactor = 0.f;
    emission.texcoord   = 1;
    REQUIRE(material.setPbrSurface(pbr).ok());
    REQUIRE(!preparePathWorld(world, *gfx, *rt).ok());
    emission.texcoord    = 0;
    emission             = {};
    pbr.emissive         = {0.f, 0.f, 0.f};
    pbr.emissiveStrength = 1.f;
    auto &base           = pbr.textures[size_t(PbrTextureSlot::BaseColor)];
    base.texture         = texture;
    base.magFilter       = 9728;
    auto &mr             = pbr.textures[size_t(PbrTextureSlot::MetallicRoughness)];
    mr                   = base;
    mr.srgbDecode        = false;
    mr.offset[0]         = .5f;
    material.setMetallic(.8f);
    material.setRoughness(.6f);
    view.maxBounces  = 1;
    view.environment = glm::vec3(1.f);
    auto mapped      = read(prepare());
    mr               = {};
    material.setMetallic(0.f);  // Green texel has G=1 and B=0; independent of the red base-color binding.
    REQUIRE(glm::length(read(prepare()) - mapped) < .003f);
    REQUIRE(mapped.r > mapped.g + .1f);
    object->setMaterial(nullptr);
}

TEST_CASE("graphics.raytracing.path_scene.runtime_mode") {
    using namespace eve::graphics;
    REQUIRE(eve::image::Image::create() != nullptr);
    auto                       *window = eve::window::Window::create();
    auto                       *gfx    = Graphics::create();
    eve::window::WindowSettings settings;
    settings.width = settings.height = 128;
    REQUIRE(window->setWindowSettings(settings));
    auto *provider = eve::cap::query<IRayTracing>();
    if (!provider || !provider->isAvailable()) return;
    ecs::Table       world;
    ecs::ScopedTable scope(world);
    auto            *camera = Camera3D::createCamera();
    camera->setEye(0.f, 0.f, -1.f);
    camera->setTarget(0.f, 0.f, 0.5f);
    camera->setAmbient(1.f, 1.f, 1.f);
    const float    positions[] = {-3.f, -3.f, 0.5f, 3.f, -3.f, 0.5f, 0.f, 3.f, 0.5f};
    const uint32_t indices[]   = {0, 1, 2};
    auto          *mesh        = gfx->newMeshFromArrays(positions, nullptr, nullptr, 3, indices, 3);
    REQUIRE(mesh != nullptr);
    auto *object = Renderable3D::create();
    object->setMesh(mesh);
    auto *control = gfx->getRenderControl();
    REQUIRE(control->supports("pathTracing"));
    REQUIRE(control->supports("pathTemporal"));
    control->disable("shadow");
    control->disable("gbuffer");
    control->disable("aa");
    control->enable("pathTracing");
    gfx->setScreenReadbackEnabled(true);
    const char *frameSetting  = std::getenv("EVE_PT_RUNTIME_FRAMES");
    const int   runtimeFrames = frameSetting ? std::clamp(std::atoi(frameSetting), 3, 2048) : 24;
    std::fprintf(stderr, "Path runtime rebuild endurance: %d frames\n", runtimeFrames);
    for (int frame = 0; frame < runtimeFrames; ++frame) {
        if (frame == 4) control->enable("pathTemporal");
        if (frame == 16) control->disable("pathTemporal");
        object->meshRenderer()->r = frame % 2 == 1 ? 0.9f : 0.05f;
        object->meshRenderer()->g = 0.05f;
        object->meshRenderer()->b = frame % 2 == 1 ? 0.05f : 0.9f;
        gfx->render3D();
        REQUIRE(control->pathTracingFrameState() == PathTracingFrameState::Active);
        REQUIRE(control->pathTracingDiagnostic().empty());
        gfx->drawSolidRect(0.f, 0.f, 16.f, 16.f, 0.f, 1.f, 0.f, 1.f);
        gfx->present();
        const auto pixel = gfx->getPixel(64, 64);
        REQUIRE((frame % 2 == 1 ? pixel.r > pixel.b : pixel.b > pixel.r));
        REQUIRE(gfx->getPixel(8, 8).g > 0.9f);
    }
    object->meshRenderer()->receiveLight = false;
    gfx->render3D();
    REQUIRE(control->pathTracingFrameState() == PathTracingFrameState::SceneRejected);
    REQUIRE(!control->pathTracingDiagnostic().empty());
    gfx->present();
    control->disable("pathTracing");
    gfx->render3D();
    REQUIRE(control->pathTracingFrameState() == PathTracingFrameState::Disabled);
    gfx->present();
}

TEST_CASE("graphics.raytracing.path_scene.runtime_benchmark") {
    const char *output = std::getenv("EVE_PT_BENCHMARK_CSV");
    if (!output || !*output) return;
    using namespace eve::graphics;
    const auto setting = [](const char *name, int fallback, int maximum) {
        const char *value = std::getenv(name);
        return value ? std::clamp(std::atoi(value), 1, maximum) : fallback;
    };
    const int   columns         = setting("EVE_PT_BENCHMARK_COLUMNS", 100, 2000);
    const int   rows            = setting("EVE_PT_BENCHMARK_ROWS", 50, 2000);
    const int   width           = setting("EVE_PT_BENCHMARK_WIDTH", 1920, 4096);
    const int   height          = setting("EVE_PT_BENCHMARK_HEIGHT", 1080, 4096);
    const int   warmup          = setting("EVE_PT_BENCHMARK_WARMUP", 120, 10000);
    const int   frames          = setting("EVE_PT_BENCHMARK_FRAMES", 600, 10000);
    const int   repeats         = setting("EVE_PT_BENCHMARK_REPEATS", 3, 20);
    const char *temporalSetting = std::getenv("EVE_PT_BENCHMARK_TEMPORAL");
    const bool  temporal        = temporalSetting && std::string_view(temporalSetting) == "1";
    const int   instanceCount   = setting("EVE_PT_BENCHMARK_INSTANCES", 1, 10000);
    const char *textureSetting  = std::getenv("EVE_PT_BENCHMARK_TEXTURE_SIZE");
    const int   textureSize     = textureSetting ? std::clamp(std::atoi(textureSetting), 0, 4096) : 0;
    const char *pbrSetting      = std::getenv("EVE_PT_BENCHMARK_PBR_MATERIAL");
    const bool  pbrMaterial     = pbrSetting && std::string_view(pbrSetting) == "1";
    REQUIRE((!pbrMaterial || textureSize > 0));
    const char *normalSetting = std::getenv("EVE_PT_BENCHMARK_NORMAL_MAP");
    const bool  normalMap     = normalSetting && std::string_view(normalSetting) == "1";
    REQUIRE((!normalMap || pbrMaterial));
    const char            *motion       = std::getenv("EVE_PT_BENCHMARK_UPDATE_INSTANCES");
    const bool             moving       = motion && std::string_view(motion) == "1";
    const char            *sceneSetting = std::getenv("EVE_PT_BENCHMARK_SCENE");
    const std::string_view sceneName    = sceneSetting ? sceneSetting : "planar_grid";
    REQUIRE((sceneName == "planar_grid" || sceneName == "corrugated_grid"));
    const char *cameraSetting = std::getenv("EVE_PT_BENCHMARK_MOVING_CAMERA");
    const bool  movingCamera  = cameraSetting && std::string_view(cameraSetting) == "1";
    const bool  corrugated    = sceneName == "corrugated_grid";
    REQUIRE(eve::image::Image::create() != nullptr);
    auto                       *window = eve::window::Window::create();
    auto                       *gfx    = Graphics::create();
    eve::window::WindowSettings settings;
    settings.width    = uint16_t(width);
    settings.height   = uint16_t(height);
    settings.high_dpi = settings.use_dpi_scale = false;
    settings.vsync                             = 0;
    REQUIRE(window->setWindowSettings(settings));
    REQUIRE(gfx->getPixelWidth() == width);
    REQUIRE(gfx->getPixelHeight() == height);
    REQUIRE(window->getVSync() == 0);
    std::string presentMode;
#ifndef EVENGINE_WEBGPU
    auto *vkGraphics = dynamic_cast<eve::graphics::vulkan::Graphics *>(gfx);
    REQUIRE(vkGraphics != nullptr);
    const auto mode = vkGraphics->currentPresentMode();
    REQUIRE((mode == vk::PresentModeKHR::eImmediate || mode == vk::PresentModeKHR::eMailbox));
    presentMode = mode == vk::PresentModeKHR::eImmediate ? "immediate" : "mailbox";
#endif
    auto *provider = eve::cap::query<IRayTracing>();
    REQUIRE(provider != nullptr);
    REQUIRE(provider->isAvailable());
    auto *gpuTimer = eve::cap::query<eve::service::IGpuTimer>();
    REQUIRE(gpuTimer != nullptr);
    ecs::Table       world;
    ecs::ScopedTable scope(world);
    auto            *camera = Camera3D::createCamera();
    camera->setEye(0.f, 0.f, -1.f);
    camera->setTarget(0.f, 0.f, 0.5f);
    camera->setAmbient(1.f, 1.f, 1.f);
    std::vector<float>    positions, texcoords;
    std::vector<uint32_t> indices;
    for (int y = 0; y <= rows; ++y)
        for (int x = 0; x <= columns; ++x) {
            positions.push_back(-3.f + 6.f * float(x) / float(columns));
            positions.push_back(-3.f + 6.f * float(y) / float(rows));
            const float px = positions[positions.size() - 2], py = positions.back();
            positions.push_back(corrugated ? .5f + .4f * std::sin(4.f * px) * std::sin(4.f * py) : .5f);
            texcoords.push_back(float(x) / float(columns));
            texcoords.push_back(float(y) / float(rows));
        }
    for (int y = 0; y < rows; ++y)
        for (int x = 0; x < columns; ++x) {
            const uint32_t a = uint32_t(y * (columns + 1) + x), b = a + uint32_t(columns + 1);
            indices.insert(indices.end(), {a, a + 1, b, a + 1, b + 1, b});
        }
    auto *mesh = gfx->newMeshFromArrays(positions.data(), nullptr, textureSize ? texcoords.data() : nullptr,
                                        int(positions.size() / 3), indices.data(), int(indices.size()));
    REQUIRE(mesh != nullptr);
    Texture *albedo = nullptr;
    if (textureSize) {
        std::vector<uint8_t> pixels(size_t(textureSize) * textureSize * 4);
        for (int y = 0; y < textureSize; ++y)
            for (int x = 0; x < textureSize; ++x) {
                const size_t  offset = (size_t(y) * textureSize + x) * 4;
                const uint8_t value  = ((x / 16 + y / 16) & 1) ? 160 : 255;
                pixels[offset] = pixels[offset + 1] = pixels[offset + 2] = value;
                pixels[offset + 3]                                       = 255;
            }
        albedo = gfx->newTexture(textureSize, textureSize, pixels.data());
        REQUIRE(albedo != nullptr);
    }
    Material benchmarkMaterial;
    if (pbrMaterial) {
        PbrSurface surface;
        auto      &base = surface.textures[size_t(PbrTextureSlot::BaseColor)];
        base.texture    = albedo;
        base.wrapS = base.wrapT = 33071;
        auto &mr                = surface.textures[size_t(PbrTextureSlot::MetallicRoughness)];
        mr.texture              = albedo;
        mr.srgbDecode           = false;
        mr.wrapS = mr.wrapT = 33648;
        mr.scale            = {2.f, 2.f};
        benchmarkMaterial.setTint(.2f, .4f, .8f, 1.f);
        benchmarkMaterial.setMetallic(.7f);
        benchmarkMaterial.setRoughness(.6f);
        if (normalMap) {
            std::vector<uint8_t> pixels(size_t(textureSize) * textureSize * 4);
            for (int y = 0; y < textureSize; ++y)
                for (int x = 0; x < textureSize; ++x) {
                    float  nx          = .4f * std::sin(float(x) * .09817477f);
                    float  ny          = .4f * std::cos(float(y) * .09817477f);
                    float  nz          = std::sqrt(1.f - nx * nx - ny * ny);
                    size_t offset      = (size_t(y) * textureSize + x) * 4;
                    pixels[offset]     = uint8_t((nx * .5f + .5f) * 255.f + .5f);
                    pixels[offset + 1] = uint8_t((ny * .5f + .5f) * 255.f + .5f);
                    pixels[offset + 2] = uint8_t((nz * .5f + .5f) * 255.f + .5f);
                    pixels[offset + 3] = 255;
                }
            auto &normal   = surface.textures[size_t(PbrTextureSlot::Normal)];
            normal.texture = gfx->newTexture(textureSize, textureSize, pixels.data());
            REQUIRE(normal.texture != nullptr);
            normal.srgbDecode = false;
        }
        REQUIRE(benchmarkMaterial.setPbrSurface(surface).ok());
    }
    const int side = int(std::ceil(std::sqrt(float(instanceCount))));
    REQUIRE(side * side == instanceCount);
    std::vector<Renderable3D *> objects;
    std::vector<glm::vec3>      origins;
    for (int index = 0; index < instanceCount; ++index) {
        auto *object = Renderable3D::create();
        object->setMesh(mesh);
        object->meshRenderer()->texture = albedo;
        if (pbrMaterial) object->setMaterial(&benchmarkMaterial);
        object->setScale(1.f / float(side), 1.f / float(side), 1.f);
        const glm::vec3 origin(-3.f + 6.f * (float(index % side) + 0.5f) / float(side),
                               -3.f + 6.f * (float(index / side) + 0.5f) / float(side), 0.f);
        object->setPosition(origin.x, origin.y, origin.z);
        object->meshRenderer()->r = 0.2f;
        object->meshRenderer()->g = 0.4f;
        object->meshRenderer()->b = 0.8f;
        objects.push_back(object);
        origins.push_back(origin);
    }
    auto *control = gfx->getRenderControl();
    control->disable("shadow");
    control->disable("gbuffer");
    control->disable("aa");
    control->enable("pathTracing");
    if (temporal)
        control->enable("pathTemporal");
    else
        control->disable("pathTemporal");
    gfx->setScreenReadbackEnabled(false);
    const std::string_view utf8(output);
    std::ofstream          csv{std::filesystem::path(std::u8string(utf8.begin(), utf8.end()))};
    REQUIRE(csv.good());
    const char  *profileSetting   = std::getenv("EVE_PT_BENCHMARK_PROFILE_TAIL_MS");
    const double profileThreshold = profileSetting ? std::atof(profileSetting) : 0.;
    REQUIRE((std::isfinite(profileThreshold) && profileThreshold >= 0.));
    std::vector<std::string> tailProfiles;
    if (profileThreshold > 0.) eve::prof::Profiler::setEnabled(true);
    csv << "schema_version,scene,triangles,instances,width,height,spp,bounces,repeat,frame,frame_wall_ms,instance_"
           "motion,denoise,path_active,vsync,readback,present_mode,motion_ms,render_ms,present_ui_ms,gpu_available,gpu_"
           "last_completed_ms,texture_size,pbr_material,normal_map,camera_motion,camera_x\n";
    for (int repeat = 0; repeat < repeats; ++repeat) {
        std::vector<std::array<double, 6>> times;
        times.reserve(size_t(frames));
        for (int frame = 0; frame < warmup + frames; ++frame) {
            const auto  begin   = std::chrono::steady_clock::now();
            const float cameraX = movingCamera ? .35f * std::sin(float(frame) * .01f) : 0.f;
            if (movingCamera) camera->setEye(cameraX, 0.f, -1.f);
            if (moving)
                for (size_t i = 0; i < objects.size(); ++i)
                    objects[i]->setPosition(origins[i].x + 0.25f * std::sin(float(frame) * 0.01f) / float(side),
                                            origins[i].y, origins[i].z);
            const auto afterMotion = std::chrono::steady_clock::now();
            gfx->render3D();
            const auto afterRender = std::chrono::steady_clock::now();
            gfx->drawSolidRect(0.f, 0.f, 16.f, 16.f, 0.f, 1.f, 0.f, 1.f);
            gfx->present();
            const auto end          = std::chrono::steady_clock::now();
            const auto milliseconds = [](auto duration) {
                return std::chrono::duration<double, std::milli>(duration).count();
            };
            if (profileThreshold > 0.) {
                (void)eve::prof::Profiler::frameMark();
                if (frame >= warmup && milliseconds(end - begin) >= profileThreshold)
                    tailProfiles.push_back("repeat=" + std::to_string(repeat) +
                                           " frame=" + std::to_string(frame - warmup) +
                                           " wall_ms=" + std::to_string(milliseconds(end - begin)) + "\n" +
                                           eve::prof::Profiler::textReport());
            }
            REQUIRE(control->pathTracingFrameState() == PathTracingFrameState::Active);
            REQUIRE(!gfx->isScreenReadbackEnabled());
            if (frame >= warmup)
                times.push_back({milliseconds(end - begin), milliseconds(afterMotion - begin),
                                 milliseconds(afterRender - afterMotion), milliseconds(end - afterRender),
                                 gpuTimer->gpuTimingAvailable() ? double(gpuTimer->gpuFrameMs()) : 0.0,
                                 double(camera->getEyeX())});
        }
        for (size_t frame = 0; frame < times.size(); ++frame)
            csv << "2," << sceneName << ',' << indices.size() / 3 << ',' << instanceCount << ',' << width << ','
                << height << ",1,4," << repeat << ',' << frame << ',' << times[frame][0] << ','
                << (moving ? "translate_x" : "static") << (temporal ? ",temporal,1,0,0," : ",spatial,1,0,0,")
                << presentMode << ',' << times[frame][1] << ',' << times[frame][2] << ',' << times[frame][3] << ','
                << (times[frame][4] > 0.0 ? 1 : 0) << ',' << times[frame][4] << ',' << textureSize << ','
                << int(pbrMaterial) << ',' << int(normalMap) << ','
                << (movingCamera ? "sine_x_look_at_origin" : "static") << ',' << times[frame][5] << '\n';
    }
    if (profileThreshold > 0.) {
        eve::prof::Profiler::setEnabled(false);
        auto profilePath = std::filesystem::path(std::u8string(utf8.begin(), utf8.end()));
        profilePath += ".profile.txt";
        std::ofstream profiles(profilePath);
        REQUIRE(profiles.good());
        profiles << "Diagnostic instrumented run; profiler aggregation occurs between frames.\n";
        for (const auto &report : tailProfiles) profiles << report << '\n';
        profiles.flush();
        REQUIRE(profiles.good());
    }
    csv.flush();
    REQUIRE(csv.good());
    // One diagnostic frame outside timing; keep motion active to exercise TLAS work.
    eve::prof::Profiler::setEnabled(true);
    if (moving)
        for (size_t i = 0; i < objects.size(); ++i)
            objects[i]->setPosition(origins[i].x + 0.1f / float(side), origins[i].y, origins[i].z);
    gfx->render3D();
    gfx->present();
    (void)eve::prof::Profiler::frameMark();
    std::cout << "Path diagnostic frame (outside samples):\n" << eve::prof::Profiler::textReport();
    eve::prof::Profiler::setEnabled(false);
    // Visual sanity is outside every measured interval.
    gfx->setScreenReadbackEnabled(true);
    gfx->render3D();
    gfx->present();
    const auto reportImage = [&](const eve::image::ImageData &image, const char *label) {
        glm::dvec3 sum(0.0), maximum(0.0);
        size_t     black = 0;
        for (int y = 0; y < image.getHeight(); ++y)
            for (int x = 0; x < image.getWidth(); ++x) {
                const auto       pixel = image.getPixel(x, y);
                const glm::dvec3 rgb(pixel.r, pixel.g, pixel.b);
                REQUIRE((std::isfinite(rgb.x) && std::isfinite(rgb.y) && std::isfinite(rgb.z)));
                sum += rgb;
                maximum = glm::max(maximum, rgb);
                if (glm::dot(rgb, rgb) == 0.) ++black;
            }
        const auto center = image.getPixel(image.getWidth() / 2, image.getHeight() / 2);
        const auto mean   = sum / double(image.getWidth() * image.getHeight());
        std::fprintf(stderr, "%s center=(%g,%g,%g) mean=(%g,%g,%g) max=(%g,%g,%g) black=%zu/%d\n", label, center.r,
                     center.g, center.b, mean.x, mean.y, mean.z, maximum.x, maximum.y, maximum.z, black,
                     image.getWidth() * image.getHeight());
    };
    if (std::getenv("EVENGINE_RENDER_PARITY_DIR")) {
        std::unique_ptr<eve::image::ImageData> image(gfx->newImageData());
        REQUIRE(image != nullptr);
        reportImage(*image, "Path runtime output");
        eve::graphics::parity_test::writeParityArtifact(*image, "path_runtime_" + std::string(sceneName),
                                                        gfx->getBackendName());
    }
    const int referenceSamples = setting("EVE_PT_BENCHMARK_REFERENCE_SPP", 0, 4096);
    if (referenceSamples) {
        auto referenceScene = preparePathWorld(world, *gfx, *provider);
        REQUIRE(referenceScene.ok());
        auto         *referenceCanvas = gfx->newHDRCanvas(width, height);
        const auto    data            = camera->data();
        PathTraceView referenceView;
        referenceView.eye = {data->eyeX, data->eyeY, data->eyeZ};
        referenceView.invViewProj =
            glm::inverse(cameraProjectionVulkanRH_ZO(false, glm::radians(data->fovYDeg), data->orthoHeight,
                                                     float(width) / float(height), data->nearZ, data->farZ) *
                         glm::lookAtRH(referenceView.eye, glm::vec3(data->targetX, data->targetY, data->targetZ),
                                       glm::vec3(data->upX, data->upY, data->upZ)));
        referenceView.environment = {data->ambientR, data->ambientG, data->ambientB};
        referenceView.samples     = uint32_t(referenceSamples);
        referenceView.maxBounces  = uint32_t(setting("EVE_PT_BENCHMARK_REFERENCE_BOUNCES", 4, 64));
        std::fprintf(stderr, "Path reference spp=%u bounces=%u (outside timed frames)\n", referenceView.samples,
                     referenceView.maxBounces);
        REQUIRE(provider->renderPaths(referenceScene.value(), referenceCanvas, referenceView).ok());
        std::unique_ptr<eve::image::ImageData> linear(referenceCanvas->newHDRImageData());
        REQUIRE(linear != nullptr);
        reportImage(*linear, "Path reference linear HDR");
        if (std::getenv("EVENGINE_RENDER_PARITY_DIR")) {
            eve::image::ImageData display(width, height);
            for (int y = 0; y < height; ++y)
                for (int x = 0; x < width; ++x) {
                    const auto pixel = linear->getPixel(x, y);
                    const auto rgb   = glm::pow(
                        glm::vec3(pixel.r, pixel.g, pixel.b) / (glm::vec3(1.f) + glm::vec3(pixel.r, pixel.g, pixel.b)),
                        glm::vec3(1.f / 2.2f));
                    display.setPixel(x, y, {rgb.r, rgb.g, rgb.b, 1.f});
                }
            eve::graphics::parity_test::writeParityArtifact(
                display, "path_reference_reinhard_" + std::string(sceneName), gfx->getBackendName());
        }
    }
    const auto pixel = gfx->getPixel(width / 2, height / 2);
    REQUIRE(pixel.b > pixel.g);
    REQUIRE(pixel.g > pixel.r);
    for (auto *object : objects) object->setMaterial(nullptr);
}


TEST_CASE("graphics.raytracing.path_scene.gallery_showcase") {
    const char *directory = std::getenv("EVE_PT_GALLERY_DIR");
    if (!directory || !*directory) return;
    const char    *sampleSetting   = std::getenv("EVE_PT_GALLERY_SPP");
    const uint32_t samplesPerPixel = sampleSetting ? uint32_t(std::strtoul(sampleSetting, nullptr, 10)) : 2u;
    using namespace eve::graphics;
    REQUIRE(eve::image::Image::create() != nullptr);
    const std::string_view      utf8(directory);
    const std::filesystem::path output(std::u8string(utf8.begin(), utf8.end()));
    std::filesystem::create_directories(output);
    auto                       *window = eve::window::Window::create();
    auto                       *gfx    = Graphics::create();
    eve::window::WindowSettings settings;
    settings.width    = 1920;
    settings.height   = 1080;
    settings.high_dpi = settings.use_dpi_scale = false;
    settings.vsync                             = 0;
    REQUIRE(window->setWindowSettings(settings));
    REQUIRE(gfx->getPixelWidth() == 1920);
    REQUIRE(gfx->getPixelHeight() == 1080);
    REQUIRE(window->getVSync() == 0);
#ifndef EVENGINE_WEBGPU
    auto *vkGraphics = dynamic_cast<eve::graphics::vulkan::Graphics *>(gfx);
    REQUIRE(vkGraphics != nullptr);
    const auto presentMode = vkGraphics->currentPresentMode();
    REQUIRE((presentMode == vk::PresentModeKHR::eImmediate || presentMode == vk::PresentModeKHR::eMailbox));
    std::fprintf(stderr, "Gallery present mode: %s\n",
                 presentMode == vk::PresentModeKHR::eImmediate ? "immediate" : "mailbox");
#endif

    auto *rt = eve::cap::query<IRayTracing>();
    REQUIRE(rt != nullptr);
    REQUIRE(rt->isAvailable());
    auto *timer = eve::cap::query<eve::service::IGpuTimer>();
    REQUIRE(timer != nullptr);
    ecs::Table       world;
    ecs::ScopedTable scope(world);
    auto            *camera = Camera3D::createCamera();
    camera->setTarget(0.f, 1.25f, 1.f);
    camera->setFov(48.f);
    camera->setAmbient(.12f, .14f, .18f);
    camera->setClipPlanes(.05f, 100.f);
    auto *cube     = gfx->newMeshCube();
    auto *sphere   = gfx->newMeshSphere(96, 48);
    auto *cylinder = gfx->newMeshCylinder(64, 1, true);
    REQUIRE(cube != nullptr);
    REQUIRE(sphere != nullptr);
    REQUIRE(cylinder != nullptr);
    std::vector<std::unique_ptr<Material>> materials;
    std::vector<Renderable3D *>            objects;
    uint64_t                               triangles = 0;
    const auto material = [&](glm::vec3 tint, float metallic, float roughness, Texture *texture = nullptr) {
        auto owned = std::make_unique<Material>();
        owned->setTint(tint.r, tint.g, tint.b, 1.f);
        owned->setMetallic(metallic);
        owned->setRoughness(roughness);
        if (texture) {
            PbrSurface surface;
            surface.textures[size_t(PbrTextureSlot::BaseColor)].texture = texture;
            REQUIRE(owned->setPbrSurface(surface).ok());
        }
        auto *result = owned.get();
        materials.push_back(std::move(owned));
        return result;
    };
    const auto texture = [&](bool wood) {
        constexpr int        edge = 512;
        std::vector<uint8_t> pixels(edge * edge * 4);
        for (int y = 0; y < edge; ++y)
            for (int x = 0; x < edge; ++x) {
                glm::vec3 color;
                if (wood) {
                    const float grain = .5f + .5f * std::sin(float(y) * .32f + 2.f * std::sin(float(x) * .014f));
                    color             = glm::vec3(.42f, .23f, .105f) * (.75f + .3f * grain);
                } else {
                    const bool  grout = x % 64 < 2 || y % 64 < 2;
                    const float tile  = ((x / 64 + y / 64) & 1) ? .66f : .78f;
                    color             = glm::vec3(grout ? .22f : tile);
                }
                const size_t i = (size_t(y) * edge + x) * 4;
                pixels[i]      = uint8_t(color.r * 255.f);
                pixels[i + 1]  = uint8_t(color.g * 255.f);
                pixels[i + 2]  = uint8_t(color.b * 255.f);
                pixels[i + 3]  = 255;
            }
        return gfx->newTexture(edge, edge, pixels.data());
    };
    auto      *floorMat   = material({1.f, 1.f, 1.f}, .08f, .32f, texture(false));
    auto      *woodMat    = material({1.f, 1.f, 1.f}, 0.f, .5f, texture(true));
    auto      *wallMat    = material({.72f, .73f, .69f}, 0.f, .9f);
    auto      *darkMat    = material({.035f, .045f, .06f}, .3f, .4f);
    auto      *goldMat    = material({.83f, .51f, .18f}, .95f, .2f);
    auto      *ceramicMat = material({.85f, .83f, .76f}, 0.f, .16f);
    auto      *tealMat    = material({.035f, .35f, .33f}, .35f, .28f);
    auto      *redMat     = material({.5f, .075f, .04f}, 0.f, .55f);
    auto      *blueMat    = material({.035f, .09f, .28f}, .1f, .68f);
    auto      *greenMat   = material({.055f, .22f, .07f}, 0.f, .8f);
    const auto object     = [&](Mesh *mesh, Material *mat, glm::vec3 position, glm::vec3 scale) {
        auto *item = Renderable3D::create();
        item->setMesh(mesh);
        item->setMaterial(mat);
        item->setPosition(position.x, position.y, position.z);
        item->setScale(scale.x, scale.y, scale.z);
        objects.push_back(item);
        triangles += uint64_t(mesh->indexCount / 3);
        return item;
    };
    object(cube, floorMat, {0.f, -.12f, 1.f}, {12.f, .2f, 11.f});
    object(cube, wallMat, {0.f, 2.2f, 5.f}, {12.f, 4.4f, .2f});
    object(cube, wallMat, {-6.f, 2.2f, 2.5f}, {.2f, 4.4f, 5.f});
    object(cube, blueMat, {6.f, 2.2f, 2.5f}, {.2f, 4.4f, 5.f});
    for (int i = -2; i <= 2; ++i) {
        object(cube, woodMat, {float(i) * 2.2f, 2.2f, 4.82f}, {.12f, 4.3f, .12f});
    }
    const std::array<Material *, 3> art{tealMat, redMat, blueMat};
    for (int i = 0; i < 3; ++i) {
        const float x = float(i - 1) * 3.2f;
        object(cube, darkMat, {x, 2.5f, 4.7f}, {2.2f, 2.1f, .12f});
        object(cube, art[size_t(i)], {x, 2.5f, 4.6f}, {2.f, 1.9f, .12f});
        object(cube, goldMat, {x - .55f, 2.5f, 4.5f}, {.10f, 1.5f, .10f});
        object(cube, ceramicMat, {x + .3f, 2.7f, 4.5f}, {.7f, .55f, .10f});
    }
    object(cylinder, darkMat, {-2.5f, .45f, 1.3f}, {.9f, .45f, .9f});
    object(sphere, goldMat, {-2.5f, 1.65f, 1.3f}, {.78f, .78f, .78f});
    object(cube, woodMat, {0.f, .4f, 2.f}, {1.6f, .8f, 1.6f});
    object(sphere, ceramicMat, {0.f, 1.55f, 2.f}, {.72f, .72f, .72f});
    object(cylinder, darkMat, {2.5f, .6f, 1.2f}, {.9f, .6f, .9f});
    object(sphere, tealMat, {2.5f, 1.9f, 1.2f}, {.72f, .72f, .72f});
    for (int i = 0; i < 4; ++i) object(cube, woodMat, {-2.5f, .65f, -1.9f + float(i) * .16f}, {2.7f, .14f, .13f});
    object(cube, darkMat, {-3.5f, .3f, -1.65f}, {.12f, .6f, .7f});
    object(cube, darkMat, {-1.5f, .3f, -1.65f}, {.12f, .6f, .7f});
    object(cube, blueMat, {1.7f, .02f, -1.3f}, {3.5f, .03f, 2.1f});
    for (float x : {-4.7f, 4.7f}) {
        object(cylinder, ceramicMat, {x, .35f, 3.4f}, {.45f, .35f, .45f});
        object(cylinder, woodMat, {x, 1.1f, 3.4f}, {.09f, .6f, .09f});
        object(sphere, greenMat, {x, 1.9f, 3.4f}, {.65f, .8f, .65f});
    }
    const auto light = [&](glm::vec3 position, glm::vec3 color, float intensity) {
        auto *lamp      = Light3D::createLight("point");
        lamp->data()->x = position.x;
        lamp->data()->y = position.y;
        lamp->data()->z = position.z;
        lamp->setColor(color.r, color.g, color.b, intensity);
    };
    light({-3.f, 4.f, -1.f}, {1.f, .83f, .64f}, 65.f);
    light({3.f, 3.5f, -.5f}, {.62f, .8f, 1.f}, 45.f);
    light({0.f, 3.8f, 4.f}, {1.f, .94f, .8f}, 30.f);
    auto *control = gfx->getRenderControl();
    control->disable("shadow");
    control->disable("gbuffer");
    control->disable("aa");
    control->enable("pathTracing");
    control->enable("pathTemporal");
    const auto moveCamera = [&](int frame) {
        const float angle = -.55f + 1.1f * float(frame) / 719.f;
        camera->setEye(8.f * std::sin(angle), 3.25f, -8.f * std::cos(angle));
    };
    auto sampling = control->setPathTracingSamples(samplesPerPixel);
    REQUIRE(sampling.ok());
    REQUIRE(control->pathTracingSamples() == samplesPerPixel);
    std::ofstream csv(output / "frames.csv");
    REQUIRE(csv.good());
    csv << "schema_version,scene,width,height,instances,triangles,spp,bounces,repeat,frame,frame_wall_ms,gpu_available,"
           "gpu_last_completed_ms,camera_x,camera_z\n";
    gfx->setScreenReadbackEnabled(false);
    for (int repeat = 0; repeat < 3; ++repeat) {
        std::vector<std::array<double, 4>> samples;
        for (int frame = 0; frame < 720; ++frame) {
            const auto begin = std::chrono::steady_clock::now();
            moveCamera(frame);
            gfx->render3D();
            gfx->present();
            const double ms =
                std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count();
            REQUIRE(control->pathTracingFrameState() == PathTracingFrameState::Active);
            REQUIRE(control->pathTracingDiagnostic().empty());
            if (frame >= 120)
                samples.push_back({ms, timer->gpuTimingAvailable() ? double(timer->gpuFrameMs()) : 0.,
                                   camera->getEyeX(), camera->getEyeZ()});
        }
        for (size_t i = 0; i < samples.size(); ++i)
            csv << "1,material_gallery,1920,1080," << objects.size() << ',' << triangles << ',' << samplesPerPixel
                << ",4," << repeat << ',' << i << ',' << samples[i][0] << ',' << (samples[i][1] > 0. ? 1 : 0) << ','
                << samples[i][1] << ',' << samples[i][2] << ',' << samples[i][3] << '\n';
    }
    csv.flush();
    REQUIRE(csv.good());
    for (int frame = 0; frame < 720; ++frame) {
        moveCamera(frame);
        const bool capture = frame == 120 || frame == 420 || frame == 719;
        gfx->setScreenReadbackEnabled(capture);
        gfx->render3D();
        gfx->present();
        REQUIRE(control->pathTracingFrameState() == PathTracingFrameState::Active);
        if (capture) {
            std::unique_ptr<eve::image::ImageData> image(gfx->newImageData());
            REQUIRE(image != nullptr);
            eve::graphics::parity_test::writeParityArtifact(*image, "gallery_motion_" + std::to_string(frame),
                                                            gfx->getBackendName());
        }
    }
    std::fprintf(stderr, "Gallery: instances=%zu instanced_triangles=%llu materials=%zu lights=3 native=1920x1080\n",
                 objects.size(), static_cast<unsigned long long>(triangles), materials.size());
    for (auto *item : objects) item->setMaterial(nullptr);
}
