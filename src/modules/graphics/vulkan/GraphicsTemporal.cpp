// eve-hot-path
#include <array>
#include <cstring>
#include "common/Exception.h"
#include "graphics/vulkan/Graphics.h"

namespace eve::graphics::vulkan {
void Graphics::ensureTemporalSurfaceLayout() {
    if (temporalSurfaceSetLayout) return;
    const std::array bindings{
        vk::DescriptorSetLayoutBinding{0, vk::DescriptorType::eStorageBuffer, 1, vk::ShaderStageFlagBits::eVertex},
        vk::DescriptorSetLayoutBinding{1, vk::DescriptorType::eStorageBuffer, 1, vk::ShaderStageFlagBits::eVertex}};
    vk::DescriptorSetLayoutCreateInfo info{};
    info.setBindings(bindings);
    temporalSurfaceSetLayout = device->createDescriptorSetLayout(info);
}

void Graphics::uploadTemporalSurfaces(GBufferSlot& slot, std::span<const TemporalSurfaceGpu> surfaces,
                                      std::span<const float> palettes) {
    ensureTemporalSurfaceLayout();
    const TemporalSurfaceGpu empty;
    const glm::mat4          identity(1.f);
    if (surfaces.empty()) surfaces = {&empty, 1};
    if (palettes.empty()) palettes = {&identity[0][0], 16};
    const auto upload = [&](vkb::GenericBuffer& buffer, const void* data, size_t bytes) {
        if (bytes > device.physical_device.properties.limits.maxStorageBufferRange)
            throw Exception("Temporal surface upload exceeds device storage range");
        buffer.allocate(frameToken(), device, vk::BufferUsageFlagBits::eStorageBuffer, bytes,
                        vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);
        auto* mapped = buffer.map();
        std::memcpy(mapped, data, bytes);
        buffer.unmap();
    };
    upload(slot.temporalBuffer, surfaces.data(), surfaces.size_bytes());
    upload(slot.temporalPaletteBuffer, palettes.data(), palettes.size_bytes());
    if (!slot.temporalPool) {
        const vk::DescriptorPoolSize size{vk::DescriptorType::eStorageBuffer, 2};
        vk::DescriptorPoolCreateInfo pool{};
        pool.maxSets = 1;
        pool.setPoolSizes(size);
        slot.temporalPool = device->createDescriptorPool(pool);
        vk::DescriptorSetAllocateInfo alloc{};
        alloc.descriptorPool = slot.temporalPool;
        alloc.setSetLayouts(temporalSurfaceSetLayout);
        slot.temporalSet = device->allocateDescriptorSets(alloc).front();
    }
    const std::array buffers{vk::DescriptorBufferInfo{slot.temporalBuffer.buffer, 0, surfaces.size_bytes()},
                             vk::DescriptorBufferInfo{slot.temporalPaletteBuffer.buffer, 0, palettes.size_bytes()}};
    std::array<vk::WriteDescriptorSet, 2> writes{};
    for (uint32_t i = 0; i < 2; ++i) {
        writes[i].dstSet          = slot.temporalSet;
        writes[i].dstBinding      = i;
        writes[i].descriptorCount = 1;
        writes[i].descriptorType  = vk::DescriptorType::eStorageBuffer;
        writes[i].pBufferInfo     = &buffers[i];
    }
    device->updateDescriptorSets(writes, {});
}
}  // namespace eve::graphics::vulkan
