#include <algorithm>
#include "graphics/Texture.h"
#include "graphics/vulkan/Graphics.h"

namespace eve::graphics::vulkan {
Result<void> Graphics::updateTextureArrayRgba16f(Texture& texture, uint32_t x, uint32_t y, uint32_t width,
                                                 uint32_t height, std::span<const uint16_t> pixels) {
    auto fail = [](const char* message) {
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, message, "graphics.texture.array-update"));
    };
    const auto facade = std::find_if(ownedTextures.begin(), ownedTextures.end(),
                                     [&](const auto& owned) { return owned.get() == &texture; });
    if (!initialized || facade == ownedTextures.end()) return fail("array is not owned by this factory");
    auto* gpu = static_cast<GpuTexture*>(texture.gpuHandle);
    if (!gpu || !gpu->isArray || gpu->arrayImage.info().format != vk::Format::eR16G16B16A16Sfloat || width == 0 ||
        height == 0 || x > uint32_t(texture.width) || y > uint32_t(texture.height) ||
        width > uint32_t(texture.width) - x || height > uint32_t(texture.height) - y ||
        pixels.size() != uint64_t(width) * height * uint32_t(texture.layers) * 4)
        return fail("invalid RGBA16F array update");
    try {
        std::vector<vk::BufferImageCopy> copies(size_t(texture.layers));
        for (uint32_t layer = 0; layer < uint32_t(texture.layers); ++layer) {
            auto& copy            = copies[layer];
            copy.bufferOffset     = uint64_t(layer) * width * height * 8;
            copy.imageSubresource = {vk::ImageAspectFlagBits::eColor, 0, layer, 1};
            copy.imageOffset      = vk::Offset3D(int32_t(x), int32_t(y), 0);
            copy.imageExtent      = vk::Extent3D(width, height, 1);
        }
        vkb::GenericBuffer staging(
            device, vk::BufferUsageFlagBits::eTransferSrc, pixels.size_bytes(),
            vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);
        staging.updateLocal(vkb::FrameSlot::gpuIdle(), pixels.data(), pixels.size_bytes());
        waitForSharedGpuResources();
        const auto shaderStages = vk::PipelineStageFlagBits::eVertexShader |
                                  vk::PipelineStageFlagBits::eFragmentShader |
                                  vk::PipelineStageFlagBits::eComputeShader;
        vkb::executeImmediately(
            device.instance, uploadPool, device.getQueue(vkb::QueueType::graphics), [&](vk::CommandBuffer cb) {
                vk::ImageMemoryBarrier barrier;
                barrier.srcAccessMask       = vk::AccessFlagBits::eShaderRead;
                barrier.dstAccessMask       = vk::AccessFlagBits::eTransferWrite;
                barrier.oldLayout           = gpu->arrayImage.currentLayout();
                barrier.newLayout           = vk::ImageLayout::eTransferDstOptimal;
                barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
                barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
                barrier.image               = gpu->arrayImage.image();
                barrier.subresourceRange    = {vk::ImageAspectFlagBits::eColor, 0, 1, 0, uint32_t(texture.layers)};
                cb.pipelineBarrier(shaderStages, vk::PipelineStageFlagBits::eTransfer, {}, 0, nullptr, 0, nullptr, 1,
                                   &barrier);
                cb.copyBufferToImage(staging.buffer, gpu->arrayImage.image(), vk::ImageLayout::eTransferDstOptimal,
                                     copies);
                barrier.srcAccessMask = vk::AccessFlagBits::eTransferWrite;
                barrier.dstAccessMask = vk::AccessFlagBits::eShaderRead;
                barrier.oldLayout     = vk::ImageLayout::eTransferDstOptimal;
                barrier.newLayout     = vk::ImageLayout::eShaderReadOnlyOptimal;
                cb.pipelineBarrier(vk::PipelineStageFlagBits::eTransfer, shaderStages, {}, 0, nullptr, 0, nullptr, 1,
                                   &barrier);
            });
        gpu->arrayImage.setCurrentLayout(vk::ImageLayout::eShaderReadOnlyOptimal);
        staging.release();
        return Result<void>::success();
    } catch (const std::exception& error) {
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::Failed, error.what(), "graphics.texture.array-update"));
    }
}
}  // namespace eve::graphics::vulkan
