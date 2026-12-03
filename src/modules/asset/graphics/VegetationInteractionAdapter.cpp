#include "asset/graphics/VegetationInteractionAdapter.h"
#include "asset/graphics/EvpackVegetationScene.h"
#include "graphics/VegetationField.h"
#include "graphics/VegetationRuntime.h"

namespace eve::asset_graphics {
Result<void> syncVegetationInteractions(graphics::VegetationRuntime& runtime, const LoadedVegetationScene& scene,
                                        const std::map<std::string, graphics::VegetationMask>& masks, glm::vec3 center,
                                        glm::vec3 extent, uint32_t width, uint32_t height) {
    try {
        std::array<graphics::VegetationAtlas, 9> native;
        graphics::VegetationField                base;
        graphics::VegetationGlobals              globals;
        globals.motion   = {.5f, .5f, .5f, 0};
        auto initialized = base.replace(globals, {});
        if (!initialized.ok()) return initialized;
        for (uint8_t layer = 0; layer < 9; ++layer) {
            auto baked = base.bake(center, extent, width, height, {layer, layer, layer, layer}, false);
            if (!baked.ok()) return Result<void>::failure(baked.status());
            auto composed = bakeVegetationSceneElements(scene, masks, baked.value(), {layer, layer, layer, layer});
            if (!composed.ok()) return Result<void>::failure(composed.status());
            auto converted = convertVegetationSceneAtlasToNative(composed.value());
            if (!converted.ok()) return Result<void>::failure(converted.status());
            native[layer] = std::move(converted).takeValue();
        }
        return runtime.replaceBakedFields(native);
    } catch (const std::bad_alloc&) {
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::Failed,
                                                       "imported vegetation interaction projection allocation failed",
                                                       "asset.vegetation.interactions"));
    }
}
}  // namespace eve::asset_graphics
