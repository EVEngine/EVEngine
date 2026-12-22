// eve-hot-path
#include <algorithm>
#include <cmath>
#include <glm/gtc/packing.hpp>
#include "graphics/IResourceFactory.h"
#include "graphics/PbrSurface.h"
#include "graphics/Texture.h"
#include "graphics/VegetationRuntimeState.h"

namespace eve::graphics {
namespace {
VegetationGpuRuntime frameSnapshot(const PbrSurface& surface, const VegetationWindState& wind, double seconds,
                                   Texture* noise) {
    VegetationGpuRuntime runtime;
    const auto&          motion = surface.vegetationMotion;
    runtime.motionNoise         = motion.noise ? motion.noise : noise;
    runtime.fadeNoise           = surface.vegetationAlpha.noise;
    runtime.time                = seconds;
    runtime.motionDirection     = {wind.direction.x, wind.direction.z};
    runtime.worldOrigin         = motion.worldOrigin;
    runtime.globalBending       = motion.globalBending;
    runtime.globalBranch        = motion.globalBranch;
    runtime.globalFlutter       = motion.globalFlutter;
    runtime.noiseTiling         = motion.noiseTiling;
    runtime.motionFadeDistance  = motion.fadeDistance;
    runtime.cameraFadeMin       = surface.vegetationAlpha.cameraFadeMin;
    runtime.cameraFadeMax       = surface.vegetationAlpha.cameraFadeMax;
    runtime.fadeNoiseTiling     = surface.vegetationAlpha.noiseTiling;
    return runtime;
}
}  // namespace
const VegetationGpuFieldSet& VegetationRuntime::gpuFields() const noexcept { return impl_->gpu; }
Result<void>                 VegetationRuntime::release() {
    if (!impl_->factory) return Result<void>::success();
    auto& factory  = impl_->factory->get();
    auto  released = releaseVegetationGpuFieldSet(factory, impl_->gpu);
    bool  failed   = !released.ok();
    for (auto& set : impl_->retired) {
        auto result = releaseVegetationGpuFieldSet(factory, set);
        failed |= !result.ok();
    }
    if (impl_->noise) {
        if (factory.releaseTexture(impl_->noise)) {
            delete impl_->noise;
            impl_->noise = nullptr;
        } else
            failed = true;
    }
    if (failed)
        return Result<void>::failure(Diagnostic::error(
            DiagnosticCode::Failed, "vegetation GPU release incomplete; retry before destroying the factory",
            "graphics.vegetation.runtime"));
    impl_->retired.clear();
    impl_->factory.reset();
    impl_->pixels.clear();
    impl_->baseDirty = true;
    return Result<void>::success();
}
Result<void> VegetationRuntime::prepareFrame(IResourceFactory& factory, PbrSurface& surface) {
    auto fail = [](const char* message) {
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, message, "graphics.vegetation.runtime"));
    };
    if (impl_->factory && &impl_->factory->get() != &factory) return fail("factory changed before release");
    auto valid = validatePbrSurface(surface);
    if (!valid.ok()) return valid;
    if (!impl_->baseDirty && impl_->gpu.motion.texture && impl_->gpu.motion.fieldRevision == impl_->field.revision()) {
        const auto runtime = frameSnapshot(surface, impl_->wind, impl_->seconds, impl_->noise);
        return bindVegetationGpuFields(surface, impl_->field, impl_->gpu, runtime);
    }
    try {
        const auto&           grid = impl_->grid;
        std::vector<uint16_t> pixels(size_t(grid.width) * grid.height * 9 * 4);
        for (uint8_t layer = 0; layer < 9; ++layer)
            for (uint32_t y = 0; y < grid.height; ++y)
                for (uint32_t x = 0; x < grid.width; ++x) {
                    const glm::vec3 position(
                        grid.center.x - grid.extent.x + (float(x) + .5f) * 2.f * grid.extent.x / float(grid.width),
                        grid.center.y,
                        grid.center.z - grid.extent.z + (float(y) + .5f) * 2.f * grid.extent.z / float(grid.height));
                    auto sampled = impl_->field.sample(position, {0, 0, layer, 0});
                    if (!sampled.ok()) return Result<void>::failure(sampled.status());
                    const auto   value = sampled.value().motion;
                    const size_t index = ((size_t(layer) * grid.height + y) * grid.width + x) * 4;
                    for (int channel = 0; channel < 4; ++channel) {
                        if (std::abs(value[channel]) > 65504.f) return fail("motion projection exceeds RGBA16F range");
                        pixels[index + size_t(channel)] = glm::packHalf1x16(value[channel]);
                    }
                }
        if (!impl_->factory) impl_->factory = std::ref(factory);
        if (!impl_->noise) {
            constexpr uint8_t noise[] = {51, 179, 217, 255, 204, 102, 140, 255, 102, 51, 166, 255, 179, 204, 128, 255};
            impl_->noise              = factory.newTexture(2, 2, noise, true, true);
            if (!impl_->noise) return fail("wind noise creation failed");
        }
        const auto runtime   = frameSnapshot(surface, impl_->wind, impl_->seconds, impl_->noise);
        PbrSurface candidate = surface;
        auto       gpu       = impl_->gpu;
        const bool rebuild   = impl_->baseDirty || !gpu.motion.texture;
        if (rebuild) {
            impl_->retired.reserve(impl_->retired.size() + 1);
            auto uploaded = uploadVegetationGpuFieldSet(factory, impl_->field, grid.center, grid.extent, grid.width,
                                                        grid.height, false);
            if (!uploaded.ok()) return Result<void>::failure(uploaded.status());
            gpu = std::move(uploaded).takeValue();
        } else {
            for (auto* atlas : {&gpu.extras, &gpu.colors, &gpu.motion, &gpu.vertex})
                atlas->fieldRevision = impl_->field.revision();
        }
        auto bound = bindVegetationGpuFields(candidate, impl_->field, gpu, runtime);
        if (!bound.ok()) {
            if (rebuild) {
                auto cleaned = releaseVegetationGpuFieldSet(factory, gpu);
                if (!cleaned.ok()) impl_->retired.push_back(gpu);
            }
            return bound;
        }
        if (!rebuild) {
            uint32_t x0 = grid.width, y0 = grid.height, x1 = 0, y1 = 0;
            for (size_t i = 0; i < pixels.size(); i += 4) {
                if (std::equal(pixels.begin() + i, pixels.begin() + i + 4, impl_->pixels.begin() + i)) continue;
                const auto     cell = uint32_t(i / 4 % (size_t(grid.width) * grid.height));
                const uint32_t x = cell % grid.width, y = cell / grid.width;
                x0 = std::min(x0, x);
                y0 = std::min(y0, y);
                x1 = std::max(x1, x + 1);
                y1 = std::max(y1, y + 1);
            }
            if (x0 < x1 && y0 < y1) {
                std::vector<uint16_t> rectangle(size_t(x1 - x0) * (y1 - y0) * 9 * 4);
                size_t                out = 0;
                for (uint32_t layer = 0; layer < 9; ++layer)
                    for (uint32_t y = y0; y < y1; ++y) {
                        const size_t begin = ((size_t(layer) * grid.height + y) * grid.width + x0) * 4;
                        const size_t count = size_t(x1 - x0) * 4;
                        std::copy_n(pixels.data() + begin, count, rectangle.data() + out);
                        out += count;
                    }
                auto updated =
                    factory.updateTextureArrayRgba16f(*gpu.motion.texture, x0, y0, x1 - x0, y1 - y0, rectangle);
                if (!updated.ok()) return updated;
            }
        }
        if (rebuild && impl_->gpu.motion.texture) impl_->retired.push_back(impl_->gpu);
        impl_->gpu       = gpu;
        impl_->pixels    = std::move(pixels);
        impl_->baseDirty = false;
        surface          = std::move(candidate);
        for (auto& retired : impl_->retired) {
            auto cleaned = releaseVegetationGpuFieldSet(factory, retired);
            cleaned.ignore("retained for release retry if the factory is temporarily unavailable");
        }
        std::erase_if(impl_->retired, [](const auto& set) {
            return !set.motion.texture && !set.colors.texture && !set.extras.texture && !set.vertex.texture;
        });
        return Result<void>::success();
    } catch (const std::bad_alloc&) {
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::Failed, "vegetation frame allocation failed",
                                                       "graphics.vegetation.runtime"));
    }
}
}  // namespace eve::graphics
