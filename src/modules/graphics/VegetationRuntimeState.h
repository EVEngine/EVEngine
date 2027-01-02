#pragma once
#include <array>
#include <functional>
#include <optional>
#include "graphics/VegetationField.h"
#include "graphics/VegetationFieldGpu.h"
#include "graphics/VegetationRuntime.h"
#include "graphics/VegetationWind.h"

namespace eve::graphics {
struct VegetationRuntime::Impl {
    struct Slot {
        std::optional<VegetationInteractor> source;
        uint32_t                            generation = 1;
        bool                                retired    = false;
    };
    uint64_t                                                owner = 0;
    std::array<Slot, 64>                                    slots;
    VegetationField                                         field;
    VegetationInteractionGrid                               grid;
    std::vector<glm::vec2>                                  velocity;
    VegetationWindState                                     wind;
    glm::vec3                                               targetDirection{1.f, 0.f, 0.f};
    float                                                   targetStrength = 0.f;
    double                                                  seconds        = 0.;
    bool                                                    weather = false, baseDirty = true;
    std::optional<std::reference_wrapper<IResourceFactory>> factory;
    VegetationGpuFieldSet                                   gpu;
    Texture*                                                noise = nullptr;
    std::vector<VegetationGpuFieldSet>                      retired;
    std::vector<uint16_t>                                   pixels;
};
}  // namespace eve::graphics
