#include <algorithm>
#include "graphics/Texture.h"
#include "graphics/webgpu/Graphics.h"

#if !defined(__EMSCRIPTEN__)

namespace eve::graphics::webgpu {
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
    if (!gpu || !gpu->isArray || gpu->texture.GetFormat() != wgpu::TextureFormat::RGBA16Float || !width || !height ||
        x > uint32_t(texture.width) || y > uint32_t(texture.height) || width > uint32_t(texture.width) - x ||
        height > uint32_t(texture.height) - y ||
        pixels.size() != uint64_t(width) * height * uint32_t(texture.layers) * 4)
        return fail("invalid RGBA16F array update");
    wgpu::TexelCopyTextureInfo destination{};
    destination.texture = gpu->texture;
    destination.origin  = {x, y, 0};
    wgpu::TexelCopyBufferLayout layout{};
    layout.bytesPerRow  = width * 8;
    layout.rowsPerImage = height;
    const wgpu::Extent3D extent{width, height, uint32_t(texture.layers)};
    queue.WriteTexture(&destination, pixels.data(), pixels.size_bytes(), &layout, &extent);
    return Result<void>::success();
}
}  // namespace eve::graphics::webgpu
#endif
