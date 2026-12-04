// Vulkan backend implementation — texture creation, upload and reload.
//
// Split out of Graphics2D.cpp (pure move; shared helpers live in
// GraphicsInternal.h). Keep the include list tight: the embedded shader
// .inc arrays are unused here and would trip -Wunused-const-variable under
// strict-warning CI builds.

#include "graphics/vulkan/Graphics.h"

#include <utility>
#include "graphics/vulkan/Canvas.h"
#include "graphics/vulkan/GraphicsInternal.h"

#include "common/Diagnostic.h"
#include "common/Exception.h"
#include "common/Resource.h"
#include "common/Result.h"
#include "image/Image.h"
#include "image/ImageData.h"
#include "zeroerr/assert.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <string>
#include <vector>

#if __has_include("graphics/shaders/reflection_probe_filter_comp_spv.inc")
#include "graphics/shaders/reflection_probe_filter_comp_spv.inc"
#define EVENGINE_HAS_REFLECTION_PROBE_FILTER_SPV 1
#endif


namespace eve::graphics::vulkan {

namespace {
uint64_t nextTextureContentIdentity() {
    static std::atomic<uint64_t> next{1};
    auto                         value = next.load(std::memory_order_relaxed);
    while (value != UINT64_MAX) {
        if (next.compare_exchange_weak(value, value + 1, std::memory_order_relaxed)) return value;
    }
    // Saturation disables snapshots instead of reusing an old identity.
    return 0;
}
}  // namespace

Result<uint64_t> Graphics::textureContentIdentity(const Texture *texture) const {
    const auto owned = std::find_if(ownedTextures.begin(), ownedTextures.end(),
                                    [texture](const auto &candidate) { return candidate.get() == texture; });
    if (!texture || owned == ownedTextures.end())
        return Result<uint64_t>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                           "Texture is not owned by this graphics device",
                                                           "graphics.texture.content_identity"));
    auto      *gpu      = static_cast<GpuTexture *>(texture->gpuHandle);
    const auto resource = std::find_if(ownedGpuTextures.begin(), ownedGpuTextures.end(),
                                       [gpu](const auto &candidate) { return candidate.get() == gpu; });
    if (!gpu || resource == ownedGpuTextures.end() || gpu->isCube || gpu->isArray || gpu->isVolume || gpu->isHDR ||
        gpu->viewOverride || !gpu->contentIdentity)
        return Result<uint64_t>::failure(Diagnostic::error(DiagnosticCode::Unsupported,
                                                           "Texture requires a realized owned RGBA8 2D resource",
                                                           "graphics.texture.content_identity"));
    return Result<uint64_t>::success(gpu->contentIdentity);
}

// A completed synchronous transfer owns this slab until its fence has signalled.
// Reuse within the upload bounds host-visible staging independently of texture size.
constexpr std::size_t kTextureUploadBatchBytes = 4u * 1024u * 1024u;

template <class TextureImage>
void finishTextureUpload(vk::CommandBuffer cb, TextureImage& image, uint32_t levels, uint32_t layers) {
    vk::ImageMemoryBarrier barrier{};
    barrier.srcAccessMask       = vk::AccessFlagBits::eTransferWrite;
    barrier.dstAccessMask       = vk::AccessFlagBits::eShaderRead;
    barrier.oldLayout           = vk::ImageLayout::eTransferDstOptimal;
    barrier.newLayout           = vk::ImageLayout::eShaderReadOnlyOptimal;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image               = image.image();
    barrier.subresourceRange    = {vk::ImageAspectFlagBits::eColor, 0, levels, 0, layers};
    cb.pipelineBarrier(vk::PipelineStageFlagBits::eTransfer,
                       vk::PipelineStageFlagBits::eVertexShader | vk::PipelineStageFlagBits::eFragmentShader |
                           vk::PipelineStageFlagBits::eComputeShader,
                       {}, 0, nullptr, 0, nullptr, 1, &barrier);
    image.setCurrentLayout(vk::ImageLayout::eShaderReadOnlyOptimal);
}

template <class TextureImage>
void uploadTextureForAllShaderStages(GraphicsMemoryStats& stats, vkb::Device& device, vk::CommandPool commandPool,
                                     vk::Queue graphicsQueue, TextureImage& image, uint32_t width, uint32_t height,
                                     uint32_t mipLevels, uint32_t layers, std::span<const uint8_t> bytes,
                                     uint32_t bytesPerPixel = 4, uint32_t depth = 1) {
    const std::size_t capacity = std::min(bytes.size(), kTextureUploadBatchBytes);
    if (!capacity || std::uint64_t(width) * bytesPerPixel > capacity)
        throw Exception("texture row exceeds upload batch budget");
    vkb::GenericBuffer staging(device, vk::BufferUsageFlagBits::eTransferSrc, vk::DeviceSize(capacity),
                               vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);
    stats.uploadStagingPeakBytes            = std::max(stats.uploadStagingPeakBytes, std::uint64_t(capacity));
    std::size_t                      offset = 0;
    std::size_t                      used   = 0;
    std::vector<vk::BufferImageCopy> copies;
    auto                             flush = [&]() {
        if (copies.empty()) return;
        vkb::executeImmediately(device.instance, commandPool, graphicsQueue, [&](vk::CommandBuffer cb) {
            image.setLayout(cb, vk::ImageLayout::eTransferDstOptimal);
            cb.copyBufferToImage(staging.buffer, image.image(), vk::ImageLayout::eTransferDstOptimal, copies);
            if (offset == bytes.size()) finishTextureUpload(cb, image, mipLevels, layers);
        });
        stats.uploadBytes += used;
        ++stats.uploadBatches;
        used = 0;
        copies.clear();
    };
    for (uint32_t mip = 0; mip < mipLevels; ++mip) {
        const uint32_t    w        = std::max(width >> mip, 1u);
        const uint32_t    h        = std::max(height >> mip, 1u);
        const uint32_t    d        = std::max(depth >> mip, 1u);
        const std::size_t rowBytes = std::size_t(w) * bytesPerPixel;
        for (uint32_t layer = 0; layer < layers; ++layer) {
            for (uint32_t z = 0; z < d; ++z) {
                for (uint32_t y = 0; y < h;) {
                    if (capacity - used < rowBytes || copies.size() == 256) flush();
                    const uint32_t    rows = std::min(uint32_t((capacity - used) / rowBytes), h - y);
                    const std::size_t size = rowBytes * rows;
                    if (offset > bytes.size() || size > bytes.size() - offset)
                        throw Exception("texture upload bytes do not cover all subresources");
                    auto* mapped = static_cast<uint8_t*>(staging.map());
                    std::memcpy(mapped + used, bytes.data() + offset, size);
                    staging.unmap();
                    vk::BufferImageCopy copy{};
                    copy.bufferOffset     = used;
                    copy.imageSubresource = {vk::ImageAspectFlagBits::eColor, mip, layer, 1};
                    copy.imageOffset      = vk::Offset3D{0, int32_t(y), int32_t(z)};
                    copy.imageExtent      = vk::Extent3D{w, rows, 1};
                    copies.push_back(copy);
                    offset += size;
                    used += size;
                    y += rows;
                }
            }
        }
    }
    flush();
    staging.release();
}

void Graphics::writeCombinedImageDescriptor(GpuTexture *gpu) {
    if (!gpu || !gpu->descriptorSet || !gpu->sampler) return;
    vk::ImageView view = gpu->imageView();
    if (!view) return;
    vkb::UnboundSet unbound = vkb::UnboundSet::reopenAfterIdle(gpu->descriptorSet);
    vkb::DescriptorSetUpdater updater;
    updater.beginDescriptorSet(unbound)
        .beginImages(0, 0, vk::DescriptorType::eCombinedImageSampler)
        .image(vkb::SampledImage::forLaterSample(gpu->sampler, view))
        .beginImages(1, 0, vk::DescriptorType::eCombinedImageSampler)
        .image(vkb::SampledImage::forLaterSample(gpu->sampler, view))
        .update(device.instance);
    gpu->descriptorSet = std::move(unbound).publish();
}

Texture *Graphics::newTexture(int w, int h, const uint8_t *rgba, bool repeatU, bool repeatV) {
    TextureCreateInfo info;
    info.sampler.repeatU = repeatU;
    info.sampler.repeatV = repeatV;
    return newTexture(w, h, rgba, info);
}

Texture *Graphics::newTexture(int w, int h, const uint8_t *rgba, const TextureCreateInfo &rawInfo) {
    ASSERT(initialized);
    ASSERT_GT(w, 0);
    ASSERT_GT(h, 0);
    ASSERT(rgba != nullptr);
    if (!initialized) throw Exception("newTexture: graphics not initialized");
    if (w <= 0 || h <= 0 || !rgba) throw Exception("newTexture: invalid args");

    TextureCreateInfo info = normalizeTextureInfo(rawInfo);
    const uint32_t mipLevels =
        info.generateMipmaps ? uint32_t(mipmapCountForSize(w, h)) : 1u;

    auto gpu = std::make_unique<GpuTexture>();
    gpu->width = w;
    gpu->height = h;
    gpu->isCube = false;
    gpu->mipLevels = mipLevels;
    gpu->samplerState = info.sampler;
    gpu->image = vkb::TextureImage2D(device, uint32_t(w), uint32_t(h), mipLevels);
    gpu->contentIdentity = nextTextureContentIdentity();

    std::vector<uint8_t> mipBytes;
    if (mipLevels > 1) mipBytes = buildMipChain2D(rgba, uint32_t(w), uint32_t(h), mipLevels);
    const std::span<const uint8_t> bytes =
        mipLevels > 1 ? std::span<const uint8_t>(mipBytes) : std::span<const uint8_t>(rgba, size_t(w) * size_t(h) * 4);
    uploadTextureForAllShaderStages(memoryStats_, device, uploadPool, device.getQueue(vkb::QueueType::graphics),
                                    gpu->image, uint32_t(w), uint32_t(h), mipLevels, 1, bytes);

    gpu->sampler = createVkSampler(info.sampler, mipLevels);

    auto sets = vkb::DescriptorSetBuilder().layout(texSetLayout).build(device.instance, descriptorPool);

    gpu->descriptorSet = vkb::BoundSet{sets[0]};
    writeCombinedImageDescriptor(gpu.get());
    registerBindlessTexture2D(gpu.get());

    auto tex = std::make_unique<Texture>();
    tex->width = w;
    tex->height = h;
    tex->pixelWidth = w;
    tex->pixelHeight = h;
    tex->mipmapCount = int(mipLevels);
    tex->sampler = info.sampler;
    tex->gpuHandle = gpu.get();

    Texture *raw = tex.get();
    ownedTextures.push_back(std::move(tex));
    ownedGpuTextures.push_back(std::move(gpu));
    return raw;
}

Result<Texture *> Graphics::newTextureMipChain(uint32_t width, uint32_t height, uint32_t levels,
                                               std::span<const uint8_t> rgba) {
    auto fail = [](DiagnosticCode code, std::string message) {
        return Result<Texture*>::failure(Diagnostic::error(code, std::move(message), {}, {}, "graphics.texture.mips"));
    };
    if (!initialized) return fail(DiagnosticCode::Failed, "graphics is not initialized");
    const auto maximum = device.physical_device.properties.limits.maxImageDimension2D;
    if (!width || !height || width > maximum || height > maximum)
        return fail(DiagnosticCode::InvalidArgument, "mip dimensions exceed device limits");
    uint64_t expected = 0;
    uint32_t count = 0, w = width, h = height;
    for (;;) {
        expected += uint64_t(w) * h * 4;
        ++count;
        if (w == 1 && h == 1) break;
        w = std::max(w / 2, 1u);
        h = std::max(h / 2, 1u);
    }
    if (levels != count || expected != rgba.size() || expected > UINT32_MAX)
        return fail(DiagnosticCode::InvalidArgument, "mip count, packed bytes or staging offset budget invalid");
    std::unique_ptr<GpuTexture> gpu;
    try {
        // Reserve both registries before allocating GPU state; publication then cannot allocate.
        ownedTextures.reserve(ownedTextures.size() + 1);
        ownedGpuTextures.reserve(ownedGpuTextures.size() + 1);
        auto                 tex = std::make_unique<Texture>();
        gpu               = std::make_unique<GpuTexture>();
        gpu->width        = int(width);
        gpu->height       = int(height);
        gpu->mipLevels    = levels;
        gpu->samplerState = TextureSampler::linearMipmap();
        gpu->image        = vkb::TextureImage2D(device, width, height, levels);
        gpu->contentIdentity = nextTextureContentIdentity();
        uploadTextureForAllShaderStages(memoryStats_, device, uploadPool, device.getQueue(vkb::QueueType::graphics),
                                        gpu->image, width, height, levels, 1, rgba);
        gpu->sampler       = createVkSampler(gpu->samplerState, levels);
        auto sets          = vkb::DescriptorSetBuilder().layout(texSetLayout).build(device.instance, descriptorPool);
        gpu->descriptorSet = vkb::BoundSet{sets[0]};
        writeCombinedImageDescriptor(gpu.get());
        tex->width = tex->pixelWidth = int(width);
        tex->height = tex->pixelHeight = int(height);
        tex->mipmapCount               = int(levels);
        tex->sampler                   = gpu->samplerState;
        tex->gpuHandle                 = gpu.get();
        registerBindlessTexture2D(gpu.get());
        auto *result = tex.get();
        ownedTextures.push_back(std::move(tex));
        ownedGpuTextures.push_back(std::move(gpu));
        return Result<Texture *>::success(result);
    } catch (const std::exception &error) {
        if (gpu) {
            unregisterBindlessTexture(gpu.get());
            if (gpu->descriptorSet) device->freeDescriptorSets(descriptorPool, {gpu->descriptorSet.handle});
            if (gpu->sampler) device->destroySampler(gpu->sampler);
        }
        return fail(DiagnosticCode::Failed, error.what());
    }
}

Result<Texture *> Graphics::newTextureArrayRgba16f(uint32_t width, uint32_t height, uint32_t layers,
                                                   std::span<const uint16_t> rgbaHalf) {
    auto fail = [](DiagnosticCode code, std::string message) {
        return Result<Texture*>::failure(Diagnostic::error(code, std::move(message), {}, {}, "graphics.texture.array"));
    };
    if (!initialized) return fail(DiagnosticCode::Failed, "graphics is not initialized");
    const auto    &limits = device.physical_device.properties.limits;
    const uint64_t texels = uint64_t(width) * height * layers;
    if (!width || !height || !layers || width > limits.maxImageDimension2D || height > limits.maxImageDimension2D ||
        layers > limits.maxImageArrayLayers || texels > SIZE_MAX / 4 || rgbaHalf.size() != texels * 4)
        return fail(DiagnosticCode::InvalidArgument, "array dimensions or packed RGBA16F size are invalid");
    std::unique_ptr<GpuTexture> gpu;
    try {
        ownedTextures.reserve(ownedTextures.size() + 1);
        ownedGpuTextures.reserve(ownedGpuTextures.size() + 1);
        auto tex = std::make_unique<Texture>();
        gpu      = std::make_unique<GpuTexture>();
        vk::ImageCreateInfo imageInfo{{},
                                      vk::ImageType::e2D,
                                      vk::Format::eR16G16B16A16Sfloat,
                                      {width, height, 1},
                                      1,
                                      layers,
                                      vk::SampleCountFlagBits::e1,
                                      vk::ImageTiling::eOptimal,
                                      vk::ImageUsageFlagBits::eSampled | vk::ImageUsageFlagBits::eTransferDst,
                                      vk::SharingMode::eExclusive};
        gpu->arrayImage =
            vkb::GenericImage(device, imageInfo, vk::ImageViewType::e2DArray, vk::ImageAspectFlagBits::eColor, false);
        gpu->isArray      = true;
        gpu->width        = int(width);
        gpu->height       = int(height);
        gpu->samplerState = TextureSampler::linear();
        const std::span<const uint8_t> bytes(reinterpret_cast<const uint8_t*>(rgbaHalf.data()), rgbaHalf.size_bytes());
        uploadTextureForAllShaderStages(memoryStats_, device, uploadPool, device.getQueue(vkb::QueueType::graphics),
                                        gpu->arrayImage, width, height, 1, layers, bytes, 8);
        gpu->sampler = createVkSampler(gpu->samplerState, 1);
        tex->width = tex->pixelWidth = int(width);
        tex->height = tex->pixelHeight = int(height);
        tex->layers                    = int(layers);
        tex->sampler                   = gpu->samplerState;
        tex->gpuHandle                 = gpu.get();
        auto *result                   = tex.get();
        ownedTextures.push_back(std::move(tex));
        ownedGpuTextures.push_back(std::move(gpu));
        return Result<Texture *>::success(result);
    } catch (const std::exception &error) {
        if (gpu && gpu->sampler) device->destroySampler(gpu->sampler);
        return fail(DiagnosticCode::Failed, error.what());
    }
}

Result<Texture *> Graphics::newTexture3DRgba8(uint32_t width, uint32_t height, uint32_t depth,
                                              std::span<const uint8_t> rgba) {
    auto fail = [](DiagnosticCode code, std::string message) {
        return Result<Texture*>::failure(
            Diagnostic::error(code, std::move(message), {}, {}, "graphics.texture.volume"));
    };
    if (!initialized) return fail(DiagnosticCode::Failed, "graphics is not initialized");
    const auto    &limits = device.physical_device.properties.limits;
    const uint64_t texels = uint64_t(width) * height * depth;
    if (!width || !height || !depth || width > limits.maxImageDimension3D || height > limits.maxImageDimension3D ||
        depth > limits.maxImageDimension3D || texels > SIZE_MAX / 4 || rgba.size() != texels * 4)
        return fail(DiagnosticCode::InvalidArgument, "volume dimensions or packed RGBA8 size are invalid");
    std::unique_ptr<GpuTexture> gpu;
    try {
        ownedTextures.reserve(ownedTextures.size() + 1);
        ownedGpuTextures.reserve(ownedGpuTextures.size() + 1);
        auto tex = std::make_unique<Texture>();
        gpu      = std::make_unique<GpuTexture>();
        vk::ImageCreateInfo imageInfo{{},
                                      vk::ImageType::e3D,
                                      vk::Format::eR8G8B8A8Unorm,
                                      {width, height, depth},
                                      1,
                                      1,
                                      vk::SampleCountFlagBits::e1,
                                      vk::ImageTiling::eOptimal,
                                      vk::ImageUsageFlagBits::eSampled | vk::ImageUsageFlagBits::eTransferDst,
                                      vk::SharingMode::eExclusive};
        gpu->arrayImage =
            vkb::GenericImage(device, imageInfo, vk::ImageViewType::e3D, vk::ImageAspectFlagBits::eColor, false);
        gpu->isArray              = true;
        gpu->isVolume             = true;
        gpu->width                = int(width);
        gpu->height               = int(height);
        gpu->samplerState         = TextureSampler::linear();
        gpu->samplerState.repeatU = gpu->samplerState.repeatV = gpu->samplerState.repeatW = true;
        uploadTextureForAllShaderStages(memoryStats_, device, uploadPool, device.getQueue(vkb::QueueType::graphics),
                                        gpu->arrayImage, width, height, 1, 1, rgba, 4, depth);
        gpu->sampler = createVkSampler(gpu->samplerState, 1);
        tex->width = tex->pixelWidth = int(width);
        tex->height = tex->pixelHeight = int(height);
        tex->depth                     = int(depth);
        tex->sampler                   = gpu->samplerState;
        tex->gpuHandle                 = gpu.get();
        auto *result                   = tex.get();
        ownedTextures.push_back(std::move(tex));
        ownedGpuTextures.push_back(std::move(gpu));
        return Result<Texture *>::success(result);
    } catch (const std::exception &error) {
        if (gpu && gpu->sampler) device->destroySampler(gpu->sampler);
        return fail(DiagnosticCode::Failed, error.what());
    }
}

Texture *Graphics::newCubemap(int faceSize, const uint8_t *rgbaFaces) {
    // IBL shaders query the actual GGX-prefiltered mip count; generate it by default.
    return newCubemap(faceSize, rgbaFaces, TextureCreateInfo::withMipmaps(false));
}

Texture *Graphics::newCubemap(int faceSize, const uint8_t *rgbaFaces,
                              const TextureCreateInfo &rawInfo) {
    ASSERT(initialized);
    ASSERT_GT(faceSize, 0);
    ASSERT(rgbaFaces != nullptr);
    if (!initialized) throw Exception("newCubemap: graphics not initialized");
    if (faceSize <= 0 || !rgbaFaces) throw Exception("newCubemap: invalid args");

    TextureCreateInfo info = normalizeTextureInfo(rawInfo);
    info.sampler.repeatU = false;
    info.sampler.repeatV = false;
    info.sampler.repeatW = false;
    const uint32_t mipLevels =
        info.generateMipmaps ? uint32_t(mipmapCountForSize(faceSize, faceSize)) : 1u;

    const size_t faceBytes = size_t(faceSize) * size_t(faceSize) * 4u;
    auto gpu = std::make_unique<GpuTexture>();
    gpu->width = faceSize;
    gpu->height = faceSize;
    gpu->isCube = true;
    gpu->mipLevels = mipLevels;
    gpu->samplerState = info.sampler;
    // Optimal-tiled images cannot start in PREINITIALIZED. Uploads transition
    // every cube face from UNDEFINED before copying the staging buffer.
    vk::ImageCreateInfo cubeInfo{};
    cubeInfo.flags       = vk::ImageCreateFlagBits::eCubeCompatible;
    cubeInfo.imageType   = vk::ImageType::e2D;
    cubeInfo.format      = vk::Format::eR8G8B8A8Unorm;
    cubeInfo.extent      = vk::Extent3D{uint32_t(faceSize), uint32_t(faceSize), 1};
    cubeInfo.mipLevels   = mipLevels;
    cubeInfo.arrayLayers = 6;
    cubeInfo.samples     = vk::SampleCountFlagBits::e1;
    cubeInfo.tiling      = vk::ImageTiling::eOptimal;
    cubeInfo.usage =
        vk::ImageUsageFlagBits::eSampled | vk::ImageUsageFlagBits::eTransferSrc | vk::ImageUsageFlagBits::eTransferDst;
    cubeInfo.initialLayout = vk::ImageLayout::eUndefined;
    gpu->cubeImage =
        vkb::GenericImage(device, cubeInfo, vk::ImageViewType::eCube, vk::ImageAspectFlagBits::eColor, false);

    std::vector<uint8_t> bytes =
        (mipLevels > 1) ? buildMipChainCube(rgbaFaces, uint32_t(faceSize), mipLevels)
                        : std::vector<uint8_t>(rgbaFaces, rgbaFaces + faceBytes * 6u);
    uploadTextureForAllShaderStages(memoryStats_, device, uploadPool, device.getQueue(vkb::QueueType::graphics),
                                    gpu->cubeImage, uint32_t(faceSize), uint32_t(faceSize), mipLevels, 6, bytes);

    gpu->sampler = createVkSampler(info.sampler, mipLevels);
    // Cubemap sampled via mesh3d descriptor sets — no 2D texSetLayout binding required here.
    registerBindlessTextureCube(gpu.get());

    auto tex = std::make_unique<Texture>();
    tex->width = faceSize;
    tex->height = faceSize;
    tex->pixelWidth = faceSize;
    tex->pixelHeight = faceSize;
    tex->layers = 6;
    tex->mipmapCount = int(mipLevels);
    tex->sampler = info.sampler;
    tex->gpuHandle = gpu.get();

    Texture *raw = tex.get();
    ownedTextures.push_back(std::move(tex));
    ownedGpuTextures.push_back(std::move(gpu));
    return raw;
}

Texture *Graphics::newHDRCubemap(int faceSize) {
    if (!initialized || faceSize <= 0) return nullptr;
    const uint32_t size = static_cast<uint32_t>(faceSize);
    const uint32_t mipLevels = uint32_t(mipmapCountForSize(faceSize, faceSize));

    auto gpu = std::make_unique<GpuTexture>();
    try {
        gpu->hdrCube = device.createCubemapRenderTarget(size, mipLevels);
    } catch (const std::exception &) {
        return nullptr;
    }
    gpu->width = faceSize;
    gpu->height = faceSize;
    gpu->isCube = true;
    gpu->isHDR = true;
    gpu->mipLevels = mipLevels;
    gpu->samplerState = TextureSampler::linearMipmap();
    gpu->sampler = createVkSampler(gpu->samplerState, mipLevels);

    vkb::executeImmediately(
        device.instance, uploadPool, device.getQueue(vkb::QueueType::graphics),
        [&](vk::CommandBuffer command) { gpu->hdrCube.setLayout(command, vk::ImageLayout::eShaderReadOnlyOptimal); });
    registerBindlessTextureCube(gpu.get());

    auto texture = std::make_unique<Texture>();
    texture->width = faceSize;
    texture->height = faceSize;
    texture->pixelWidth = faceSize;
    texture->pixelHeight = faceSize;
    texture->layers = 6;
    texture->mipmapCount = int(mipLevels);
    texture->sampler = gpu->samplerState;
    texture->gpuHandle = gpu.get();
    Texture *raw = texture.get();
    ownedTextures.push_back(std::move(texture));
    ownedGpuTextures.push_back(std::move(gpu));
    return raw;
}

bool Graphics::copyHDRCanvasToCubemapFace(Canvas *source, Texture *cubemap, int face) {
    auto *canvas = dynamic_cast<OffscreenCanvas *>(source);
    if (!canvas || !canvas->isHDR() || !cubemap || !cubemap->gpuHandle || face < 0 || face >= 6)
        return false;
    auto *target = static_cast<GpuTexture *>(cubemap->gpuHandle);
    if (!target->isCube || !target->isHDR || !target->hdrCube.valid() || canvas->getWidth() != target->width ||
        canvas->getHeight() != target->height)
        return false;
    ensureOffscreen3DResources();
    vkb::executeImmediately(device.instance, uploadPool,
                            device.getQueue(vkb::QueueType::graphics),
                            [&](vk::CommandBuffer command) {
                                if (offscreen3DTimestampQueryPool) {
                                    command.resetQueryPool(offscreen3DTimestampQueryPool, 0, 2);
                                    command.writeTimestamp(vk::PipelineStageFlagBits::eTopOfPipe,
                                                           offscreen3DTimestampQueryPool, 0);
                                }
                                canvas->colorImage().setLayout(command,
                                                              vk::ImageLayout::eTransferSrcOptimal);
                                vk::ImageMemoryBarrier toCopy{};
                                toCopy.srcAccessMask = vk::AccessFlagBits::eShaderRead;
                                toCopy.dstAccessMask = vk::AccessFlagBits::eTransferWrite;
                                toCopy.oldLayout = vk::ImageLayout::eShaderReadOnlyOptimal;
                                toCopy.newLayout = vk::ImageLayout::eTransferDstOptimal;
                                toCopy.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
                                toCopy.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
                                toCopy.image               = target->hdrCube.image();
                                toCopy.subresourceRange = {vk::ImageAspectFlagBits::eColor, 0, 1,
                                                           uint32_t(face), 1};
                                command.pipelineBarrier(vk::PipelineStageFlagBits::eFragmentShader,
                                                        vk::PipelineStageFlagBits::eTransfer, {}, 0,
                                                        nullptr, 0, nullptr, 1, &toCopy);
                                vk::ImageCopy copy{};
                                copy.srcSubresource = {vk::ImageAspectFlagBits::eColor, 0, 0, 1};
                                copy.dstSubresource = {vk::ImageAspectFlagBits::eColor, 0,
                                                       uint32_t(face), 1};
                                copy.extent = vk::Extent3D{uint32_t(target->width),
                                                           uint32_t(target->height), 1};
                                command.copyImage(canvas->colorImage().image(), vk::ImageLayout::eTransferSrcOptimal,
                                                  target->hdrCube.image(), vk::ImageLayout::eTransferDstOptimal, 1,
                                                  &copy);
                                std::swap(toCopy.srcAccessMask, toCopy.dstAccessMask);
                                std::swap(toCopy.oldLayout, toCopy.newLayout);
                                command.pipelineBarrier(vk::PipelineStageFlagBits::eTransfer,
                                                        vk::PipelineStageFlagBits::eFragmentShader,
                                                        {}, 0, nullptr, 0, nullptr, 1, &toCopy);
                                canvas->colorImage().setLayout(
                                    command, vk::ImageLayout::eShaderReadOnlyOptimal);
                                if (offscreen3DTimestampQueryPool)
                                    command.writeTimestamp(
                                        vk::PipelineStageFlagBits::eBottomOfPipe,
                                        offscreen3DTimestampQueryPool, 1);
                            });
    if (offscreen3DTimestampQueryPool && offscreen3DTimestampPeriodNs > 0.f) {
        std::array<uint64_t, 2> ticks{};
        const vk::Result result = device->getQueryPoolResults(
            offscreen3DTimestampQueryPool, 0, uint32_t(ticks.size()), sizeof(ticks), ticks.data(),
            sizeof(uint64_t), vk::QueryResultFlagBits::e64 | vk::QueryResultFlagBits::eWait);
        if (result != vk::Result::eSuccess) throw Exception("Offscreen copy/filter timestamp failed: %d", int(result));
        if (ticks[1] >= ticks[0])
            lastOffscreen3DGpuDurationMs +=
                float(double(ticks[1] - ticks[0]) * double(offscreen3DTimestampPeriodNs) * 1.0e-6);
    }
    return true;
}

bool Graphics::copyHDRCanvasesToCubemap(Canvas *const *sources, int faceCount,
                                        Texture *cubemap) {
    if (!sources || faceCount < 1 || faceCount > 6 || !cubemap || !cubemap->gpuHandle)
        return false;
    auto *target = static_cast<GpuTexture *>(cubemap->gpuHandle);
    if (!target->isCube || !target->isHDR || !target->hdrCube.valid()) return false;

    std::array<OffscreenCanvas *, 6> canvases{};
    for (int face = 0; face < faceCount; ++face) {
        auto *canvas = dynamic_cast<OffscreenCanvas *>(sources[face]);
        if (!canvas || !canvas->isHDR() || canvas->getWidth() != target->width ||
            canvas->getHeight() != target->height)
            return false;
        canvases[static_cast<size_t>(face)] = canvas;
    }

    ensureOffscreen3DResources();
    vkb::executeImmediately(device.instance, uploadPool,
                            device.getQueue(vkb::QueueType::graphics),
                            [&](vk::CommandBuffer command) {
                                if (offscreen3DTimestampQueryPool) {
                                    command.resetQueryPool(offscreen3DTimestampQueryPool, 0, 2);
                                    command.writeTimestamp(vk::PipelineStageFlagBits::eTopOfPipe,
                                                           offscreen3DTimestampQueryPool, 0);
                                }
                                for (int face = 0; face < faceCount; ++face) {
                                    auto *canvas = canvases[static_cast<size_t>(face)];
                                    canvas->colorImage().setLayout(
                                        command, vk::ImageLayout::eTransferSrcOptimal);

                                    vk::ImageMemoryBarrier toCopy{};
                                    toCopy.srcAccessMask = vk::AccessFlagBits::eShaderRead;
                                    toCopy.dstAccessMask = vk::AccessFlagBits::eTransferWrite;
                                    toCopy.oldLayout = vk::ImageLayout::eShaderReadOnlyOptimal;
                                    toCopy.newLayout = vk::ImageLayout::eTransferDstOptimal;
                                    toCopy.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
                                    toCopy.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
                                    toCopy.image               = target->hdrCube.image();
                                    toCopy.subresourceRange =
                                        vk::ImageSubresourceRange(vk::ImageAspectFlagBits::eColor,
                                                                  0, 1, uint32_t(face), 1);
                                    command.pipelineBarrier(
                                        vk::PipelineStageFlagBits::eFragmentShader,
                                        vk::PipelineStageFlagBits::eTransfer, {}, 0, nullptr, 0,
                                        nullptr, 1, &toCopy);

                                    vk::ImageCopy copy{};
                                    copy.srcSubresource =
                                        vk::ImageSubresourceLayers(vk::ImageAspectFlagBits::eColor,
                                                                   0, 0, 1);
                                    copy.dstSubresource =
                                        vk::ImageSubresourceLayers(vk::ImageAspectFlagBits::eColor,
                                                                   0, uint32_t(face), 1);
                                    copy.extent = vk::Extent3D(uint32_t(canvas->getWidth()),
                                                               uint32_t(canvas->getHeight()), 1);
                                    command.copyImage(canvas->colorImage().image(),
                                                      vk::ImageLayout::eTransferSrcOptimal, target->hdrCube.image(),
                                                      vk::ImageLayout::eTransferDstOptimal, 1, &copy);

                                    std::swap(toCopy.srcAccessMask, toCopy.dstAccessMask);
                                    std::swap(toCopy.oldLayout, toCopy.newLayout);
                                    command.pipelineBarrier(
                                        vk::PipelineStageFlagBits::eTransfer,
                                        vk::PipelineStageFlagBits::eFragmentShader, {}, 0, nullptr,
                                        0, nullptr, 1, &toCopy);
                                    canvas->colorImage().setLayout(
                                        command, vk::ImageLayout::eShaderReadOnlyOptimal);
                                }
                                if (offscreen3DTimestampQueryPool)
                                    command.writeTimestamp(
                                        vk::PipelineStageFlagBits::eBottomOfPipe,
                                        offscreen3DTimestampQueryPool, 1);
                            });
    if (offscreen3DTimestampQueryPool && offscreen3DTimestampPeriodNs > 0.f) {
        std::array<uint64_t, 2> ticks{};
        const vk::Result result = device->getQueryPoolResults(
            offscreen3DTimestampQueryPool, 0, uint32_t(ticks.size()), sizeof(ticks), ticks.data(),
            sizeof(uint64_t), vk::QueryResultFlagBits::e64 | vk::QueryResultFlagBits::eWait);
        if (result != vk::Result::eSuccess) throw Exception("Offscreen copy/filter timestamp failed: %d", int(result));
        if (ticks[1] >= ticks[0])
            lastOffscreen3DGpuDurationMs +=
                float(double(ticks[1] - ticks[0]) * double(offscreen3DTimestampPeriodNs) * 1.0e-6);
    }
    return true;
}

bool Graphics::filterHDRReflectionCubemap(Texture *cubemap, int sampleCount) {
#ifndef EVENGINE_HAS_REFLECTION_PROBE_FILTER_SPV
    (void)cubemap;
    (void)sampleCount;
    return false;
#else
    if (!cubemap || !cubemap->gpuHandle) return false;
    auto *target = static_cast<GpuTexture *>(cubemap->gpuHandle);
    if (!target->isCube || !target->isHDR || !target->hdrCube.valid() || target->mipLevels < 2) return false;
    sampleCount = std::clamp(sampleCount, 8, 512);
    ensureOffscreen3DResources();

    if (!reflectionProbeFilterPass.pipeline()) {
        std::array<vk::DescriptorSetLayoutBinding, 2> bindings{
            vk::DescriptorSetLayoutBinding{0, vk::DescriptorType::eCombinedImageSampler, 1,
                                           vk::ShaderStageFlagBits::eCompute},
            vk::DescriptorSetLayoutBinding{1, vk::DescriptorType::eStorageImage, 1,
                                           vk::ShaderStageFlagBits::eCompute},
        };
        reflectionProbeFilterSetLayout = device->createDescriptorSetLayoutUnique(
            vk::DescriptorSetLayoutCreateInfo{{}, uint32_t(bindings.size()), bindings.data()});
        vk::DescriptorSetLayout layout = *reflectionProbeFilterSetLayout;
        vk::PushConstantRange push{vk::ShaderStageFlagBits::eCompute, 0, 16};
        reflectionProbeFilterPipelineLayout = device->createPipelineLayoutUnique(
            vk::PipelineLayoutCreateInfo{{}, 1, &layout, 1, &push});
        const std::vector<uint32_t> spv(reflection_probe_filter_comp_spv,
                                        reflection_probe_filter_comp_spv +
                                            reflection_probe_filter_comp_spv_count);
        if (!reflectionProbeFilterPass.create(device, *reflectionProbeFilterPipelineLayout, spv))
            return false;
    }

    vk::UniqueImageView              sourceView = target->hdrCube.createBaseCubeView();
    std::vector<vk::UniqueImageView> targetViews;
    targetViews.reserve(target->mipLevels - 1u);
    for (uint32_t mip = 1; mip < target->mipLevels; ++mip)
        targetViews.push_back(target->hdrCube.createMipArrayView(mip));

    std::array<vk::DescriptorPoolSize, 2> poolSizes{
        vk::DescriptorPoolSize{vk::DescriptorType::eCombinedImageSampler,
                               target->mipLevels - 1u},
        vk::DescriptorPoolSize{vk::DescriptorType::eStorageImage, target->mipLevels - 1u},
    };
    vk::UniqueDescriptorPool pool = device->createDescriptorPoolUnique(vk::DescriptorPoolCreateInfo{
        {}, target->mipLevels - 1u, uint32_t(poolSizes.size()), poolSizes.data()});
    std::vector<vk::DescriptorSetLayout> layouts(target->mipLevels - 1u,
                                                  *reflectionProbeFilterSetLayout);
    std::vector<vk::DescriptorSet> sets = device->allocateDescriptorSets(
        vk::DescriptorSetAllocateInfo{*pool, uint32_t(layouts.size()), layouts.data()});
    for (size_t index = 0; index < sets.size(); ++index) {
        vk::DescriptorImageInfo sourceImage{target->sampler, *sourceView,
                                             vk::ImageLayout::eShaderReadOnlyOptimal};
        vk::DescriptorImageInfo destinationImage{{}, *targetViews[index],
                                                  vk::ImageLayout::eGeneral};
        std::array<vk::WriteDescriptorSet, 2> writes{
            vk::WriteDescriptorSet{sets[index], 0, 0, 1,
                                   vk::DescriptorType::eCombinedImageSampler, &sourceImage},
            vk::WriteDescriptorSet{sets[index], 1, 0, 1,
                                   vk::DescriptorType::eStorageImage, &destinationImage},
        };
        device->updateDescriptorSets(uint32_t(writes.size()), writes.data(), 0, nullptr);
    }

    struct FilterPush {
        float roughness;
        uint32_t sampleCount;
        uint32_t diffuseMode;
        uint32_t targetSize;
    };
    vkb::executeImmediately(device.instance, uploadPool,
                            device.getQueue(vkb::QueueType::graphics),
                            [&](vk::CommandBuffer command) {
                                if (offscreen3DTimestampQueryPool) {
                                    command.resetQueryPool(offscreen3DTimestampQueryPool, 0, 2);
                                    command.writeTimestamp(vk::PipelineStageFlagBits::eTopOfPipe,
                                                           offscreen3DTimestampQueryPool, 0);
                                }
                                for (uint32_t mip = 1; mip < target->mipLevels; ++mip) {
                                    vk::ImageMemoryBarrier toWrite{};
                                    toWrite.srcAccessMask = vk::AccessFlagBits::eShaderRead;
                                    toWrite.dstAccessMask = vk::AccessFlagBits::eShaderWrite;
                                    toWrite.oldLayout = vk::ImageLayout::eShaderReadOnlyOptimal;
                                    toWrite.newLayout = vk::ImageLayout::eGeneral;
                                    toWrite.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
                                    toWrite.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
                                    toWrite.image               = target->hdrCube.image();
                                    toWrite.subresourceRange = {vk::ImageAspectFlagBits::eColor, mip,
                                                                1, 0, 6};
                                    command.pipelineBarrier(vk::PipelineStageFlagBits::eFragmentShader,
                                                            vk::PipelineStageFlagBits::eComputeShader,
                                                            {}, 0, nullptr, 0, nullptr, 1, &toWrite);
                                    const uint32_t size = std::max(uint32_t(target->width) >> mip, 1u);
                                    const FilterPush push{
                                        float(mip) / float(target->mipLevels - 1u),
                                        uint32_t(sampleCount),
                                        mip + 1u == target->mipLevels ? 1u : 0u, size};
                                    command.bindDescriptorSets(
                                        vk::PipelineBindPoint::eCompute,
                                        *reflectionProbeFilterPipelineLayout, 0, 1,
                                        &sets[static_cast<size_t>(mip - 1u)], 0, nullptr);
                                    command.pushConstants(*reflectionProbeFilterPipelineLayout,
                                                          vk::ShaderStageFlagBits::eCompute, 0,
                                                          sizeof(push), &push);
                                    reflectionProbeFilterPass.record(command, (size + 7u) / 8u,
                                                                     (size + 7u) / 8u, 6);
                                    std::swap(toWrite.srcAccessMask, toWrite.dstAccessMask);
                                    std::swap(toWrite.oldLayout, toWrite.newLayout);
                                    command.pipelineBarrier(vk::PipelineStageFlagBits::eComputeShader,
                                                            vk::PipelineStageFlagBits::eFragmentShader,
                                                            {}, 0, nullptr, 0, nullptr, 1, &toWrite);
                                }
                                if (offscreen3DTimestampQueryPool)
                                    command.writeTimestamp(
                                        vk::PipelineStageFlagBits::eBottomOfPipe,
                                        offscreen3DTimestampQueryPool, 1);
                            });
    if (offscreen3DTimestampQueryPool && offscreen3DTimestampPeriodNs > 0.f) {
        std::array<uint64_t, 2> ticks{};
        const vk::Result result = device->getQueryPoolResults(
            offscreen3DTimestampQueryPool, 0, uint32_t(ticks.size()), sizeof(ticks), ticks.data(),
            sizeof(uint64_t), vk::QueryResultFlagBits::e64 | vk::QueryResultFlagBits::eWait);
        if (result != vk::Result::eSuccess) throw Exception("Offscreen copy/filter timestamp failed: %d", int(result));
        if (ticks[1] >= ticks[0])
            lastOffscreen3DGpuDurationMs +=
                float(double(ticks[1] - ticks[0]) * double(offscreen3DTimestampPeriodNs) * 1.0e-6);
    }
    return true;
#endif
}

Texture *Graphics::newTexture(image::ImageData *data) {
    ASSERT(data != nullptr);
    if (!data) throw Exception("newTexture: null ImageData");
    if (data->getFormat() != "RGBA8")
        throw Exception("newTexture: only RGBA8 ImageData supported for now");
    return newTexture(data->getWidth(), data->getHeight(),
                      static_cast<const uint8_t *>(data->getData()));
}

Texture *Graphics::newTexture(image::ImageData *data, const TextureCreateInfo &info) {
    ASSERT(data != nullptr);
    if (!data) throw Exception("newTexture: null ImageData");
    if (data->getFormat() != "RGBA8")
        throw Exception("newTexture: only RGBA8 ImageData supported for now");
    return newTexture(data->getWidth(), data->getHeight(),
                      static_cast<const uint8_t *>(data->getData()), info);
}

ResultRef<Texture> Graphics::newSharedTexture(image::ImageData *data, const std::string &contentKey) {
    if (!data || contentKey.empty() || data->getFormat() != "RGBA8")
        return ResultRef<Texture>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                             "RGBA8 image and nonempty content key are required", {},
                                                             {}, "graphics.texture.shared"));
    if (auto found = sharedTexturesByContent.find(contentKey); found != sharedTexturesByContent.end())
        return ResultRef<Texture>::success(std::ref(*found->second));
    try {
        Texture *texture = newTexture(data);
        if (!texture) throw Exception("shared texture upload produced no texture");
        sharedTexturesByContent.emplace(contentKey, texture);
        return ResultRef<Texture>::success(std::ref(*texture));
    } catch (const std::exception &error) {
        return ResultRef<Texture>::failure(
            Diagnostic::error(DiagnosticCode::Failed, error.what(), {}, {}, "graphics.texture.shared"));
    }
}


bool Graphics::releaseTexture(Texture *texture) {
    if (!texture) return false;
    dropDeferredFileTexture(texture);
    if (!texture->gpuHandle) {
        auto texIt = std::find_if(ownedTextures.begin(), ownedTextures.end(),
                                  [&](const std::unique_ptr<Texture> &t) {
                                      return t.get() == texture;
                                  });
        if (texIt == ownedTextures.end()) return false;
        for (auto it = texturesByPath.begin(); it != texturesByPath.end();) {
            if (it->second == texture)
                it = texturesByPath.erase(it);
            else
                ++it;
        }
        for (auto it = sharedTexturesByContent.begin(); it != sharedTexturesByContent.end();) {
            if (it->second == texture)
                it = sharedTexturesByContent.erase(it);
            else
                ++it;
        }
        (void)texIt->release();
        ownedTextures.erase(texIt);
        return true;
    }
    // Renderer-owned fallback textures must never be released by callers.
    if (texture == whiteTexture || texture == flatNormalTexture || texture == flatNormalTexture3D ||
        texture == defaultEnvCubemap || texture == defaultExtrasArray || texture == defaultColorsArray ||
        texture == defaultVertexArray || texture == defaultMotionArray || texture == defaultVegetationFadeNoise)
        return false;

    auto *gpu = static_cast<GpuTexture *>(texture->gpuHandle);
    auto gpuIt = std::find_if(ownedGpuTextures.begin(), ownedGpuTextures.end(),
                              [&](const std::unique_ptr<GpuTexture> &g) {
                                  return g.get() == gpu;
                              });
    if (gpuIt == ownedGpuTextures.end()) return false;

    auto texIt = std::find_if(ownedTextures.begin(), ownedTextures.end(),
                              [&](const std::unique_ptr<Texture> &t) {
                                  return t.get() == texture;
                              });
    if (texIt == ownedTextures.end()) return false;

    // Path-cached textures must leave the hot-reload cache once released.
    for (auto it = texturesByPath.begin(); it != texturesByPath.end();) {
        if (it->second == texture)
            it = texturesByPath.erase(it);
        else
            ++it;
    }
    for (auto it = sharedTexturesByContent.begin(); it != sharedTexturesByContent.end();) {
        if (it->second == texture)
            it = sharedTexturesByContent.erase(it);
        else
            ++it;
    }

    // In-flight frames may still sample the image / sampler; drain first.
    waitForSharedGpuResources();
    unregisterBindlessTexture(gpu);
    invalidateTextureBindings();
    if (gpu->descriptorSet) device->freeDescriptorSets(descriptorPool, {gpu->descriptorSet.handle});
    if ((*gpuIt)->sampler && !(*gpuIt)->sharedSampler) device->destroySampler((*gpuIt)->sampler);
    texture->gpuHandle = nullptr;
    ownedGpuTextures.erase(gpuIt);
    // Transfer the CPU facade to the caller instead of destroying it.
    (void)texIt->release();
    ownedTextures.erase(texIt);
    return true;
}

bool Graphics::replaceTexturePixels(Texture *tex, image::ImageData *data) {
    if (!tex || !data) return false;
    if (data->getFormat() != "RGBA8") return false;
    return replaceTexturePixelsRGBA(tex, data->getWidth(), data->getHeight(),
                                    static_cast<const uint8_t *>(data->getData()));
}

bool Graphics::updateTexture(Texture *tex, int width, int height, const uint8_t *rgba) {
    if (!tex || width <= 0 || height <= 0 || !rgba) return false;
    if (width != tex->width || height != tex->height) return false;
    // Dynamic single-mip textures keep their image, sampler and descriptor set.
    // Replacing the complete texture here used to allocate one descriptor set
    // per frame from the shared pool, eventually raising ErrorOutOfPoolMemory.
    if (tex->mipmapCount == 1) {
        const auto bytes = std::span<const uint8_t>(rgba, size_t(width) * size_t(height) * 4u);
        return updateTextureRegion(tex, 0, 0, width, height, bytes, size_t(width) * 4u).ok();
    }
    return replaceTexturePixelsRGBA(tex, width, height, rgba);
}

eve::Result<void> Graphics::updateTextureFromResidentRgba8(Texture* tex, const GpuResidentBufferView& source, int width,
                                                           int height) {
    constexpr const char* context = "graphics.updateTextureFromResidentRgba8";
    if (!tex || width <= 0 || height <= 0 || width != tex->width || height != tex->height || tex->mipmapCount != 1)
        return eve::Result<void>::failure(
            eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument,
                                   "Resident upload requires a matching owned single-mip texture", context));
    const uint64_t required = uint64_t(width) * uint64_t(height) * 4u;
    if (source.backend != GpuResidentBackend::Vulkan || source.nativeHandle == 0 ||
        source.offsetBytes > source.sizeBytes || required > source.sizeBytes - source.offsetBytes ||
        (source.offsetBytes & 3u) != 0)
        return eve::Result<void>::failure(
            eve::Diagnostic::error(source.backend == GpuResidentBackend::Vulkan ? eve::DiagnosticCode::InvalidArgument
                                                                                : eve::DiagnosticCode::Unsupported,
                                   "Resident RGBA8 buffer is incompatible with the Vulkan texture", context));

    auto*      gpu = static_cast<GpuTexture*>(tex->gpuHandle);
    const auto owned =
        std::find_if(ownedGpuTextures.begin(), ownedGpuTextures.end(),
                     [gpu](const std::unique_ptr<GpuTexture>& candidate) { return candidate.get() == gpu; });
    if (!initialized || !gpu || owned == ownedGpuTextures.end() || gpu->isCube)
        return eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument,
                                                                 "Texture is not an owned Vulkan 2D texture", context));

    VkBuffer rawBuffer = VK_NULL_HANDLE;
    static_assert(sizeof(rawBuffer) <= sizeof(source.nativeHandle));
    std::memcpy(&rawBuffer, &source.nativeHandle, sizeof(rawBuffer));
    const vk::Buffer buffer(rawBuffer);

    waitForSharedGpuResources();
    vkb::executeImmediately(
        device.instance, uploadPool, device.getQueue(vkb::QueueType::graphics), [&](vk::CommandBuffer cb) {
            gpu->image.setLayout(cb, vk::ImageLayout::eTransferDstOptimal);
            vk::BufferImageCopy copy{};
            copy.bufferOffset     = source.offsetBytes;
            copy.imageSubresource = {vk::ImageAspectFlagBits::eColor, 0, 0, 1};
            copy.imageExtent      = vk::Extent3D{uint32_t(width), uint32_t(height), 1};
            cb.copyBufferToImage(buffer, gpu->image.image(), vk::ImageLayout::eTransferDstOptimal, copy);

            vk::ImageMemoryBarrier barrier{};
            barrier.srcAccessMask       = vk::AccessFlagBits::eTransferWrite;
            barrier.dstAccessMask       = vk::AccessFlagBits::eShaderRead;
            barrier.oldLayout           = vk::ImageLayout::eTransferDstOptimal;
            barrier.newLayout           = vk::ImageLayout::eShaderReadOnlyOptimal;
            barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            barrier.image               = gpu->image.image();
            barrier.subresourceRange    = {vk::ImageAspectFlagBits::eColor, 0, 1, 0, 1};
            cb.pipelineBarrier(vk::PipelineStageFlagBits::eTransfer,
                               vk::PipelineStageFlagBits::eVertexShader | vk::PipelineStageFlagBits::eFragmentShader |
                                   vk::PipelineStageFlagBits::eComputeShader,
                               {}, 0, nullptr, 0, nullptr, 1, &barrier);
            gpu->image.setCurrentLayout(vk::ImageLayout::eShaderReadOnlyOptimal);
        });
    gpu->contentIdentity = nextTextureContentIdentity();
    return eve::Result<void>::success();
}

eve::Result<void> Graphics::updateTextureRegion(Texture *tex, int x, int y, int width,
                                                int height,
                                                std::span<const std::uint8_t> rgba,
                                                std::size_t bytesPerRow) {
    const TextureRegionUpload upload{x, y, width, height, rgba, bytesPerRow};
    return updateTextureRegions(tex, std::span<const TextureRegionUpload>(&upload, 1));
}

eve::Result<void> Graphics::updateTextureRegions(
    Texture *tex, std::span<const TextureRegionUpload> regions) {
    if (!tex)
        return eve::Result<void>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::InvalidArgument, "texture must be non-null",
            "graphics.updateTextureRegions.texture"));
    if (tex->mipmapCount != 1)
        return eve::Result<void>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::Unsupported, "partial updates require a single-mip texture",
            "graphics.updateTextureRegions.mipmaps"));

    auto *gpu = static_cast<GpuTexture *>(tex->gpuHandle);
    const auto owned = std::find_if(ownedGpuTextures.begin(), ownedGpuTextures.end(),
                                    [gpu](const std::unique_ptr<GpuTexture> &candidate) {
                                        return candidate.get() == gpu;
                                    });
    if (!gpu || owned == ownedGpuTextures.end() || gpu->isCube)
        return eve::Result<void>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::InvalidArgument, "texture is not an owned 2D texture",
            "graphics.updateTextureRegions.texture"));
    if (regions.empty()) return eve::Result<void>::success();

    std::size_t packedSize = 0;
    for (const TextureRegionUpload &region : regions) {
        if (region.x < 0 || region.y < 0 || region.width <= 0 || region.height <= 0 ||
            region.x > tex->width - region.width || region.y > tex->height - region.height)
            return eve::Result<void>::failure(eve::Diagnostic::error(
                eve::DiagnosticCode::InvalidArgument, "invalid texture region",
                "graphics.updateTextureRegions.region"));
        const std::size_t packedRow = std::size_t(region.width) * 4U;
        const std::size_t stride = region.bytesPerRow == 0 ? packedRow : region.bytesPerRow;
        if (stride < packedRow ||
            (region.height > 1 && stride > (SIZE_MAX - packedRow) / std::size_t(region.height - 1)) ||
            std::size_t(region.height) > (SIZE_MAX - packedSize) / packedRow)
            return eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument,
                                                                     "texture region byte size overflows",
                                                                     "graphics.updateTextureRegions.bytes"));
        const std::size_t requiredBytes = stride * std::size_t(region.height - 1) + packedRow;
        if (stride < packedRow || region.rgba.size() < requiredBytes)
            return eve::Result<void>::failure(eve::Diagnostic::error(
                eve::DiagnosticCode::InvalidArgument,
                "source bytes do not cover the texture region",
                "graphics.updateTextureRegions.bytes"));
        packedSize += packedRow * std::size_t(region.height);
    }

    const std::size_t capacity = std::min(packedSize, kTextureUploadBatchBytes);
    for (const auto& region : regions) {
        if (std::size_t(region.width) * 4u > capacity)
            return eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument,
                                                                     "texture row exceeds upload batch budget",
                                                                     "graphics.updateTextureRegions.bytes"));
    }
    try {
        vkb::GenericBuffer staging(
            device, vk::BufferUsageFlagBits::eTransferSrc, vk::DeviceSize(capacity),
            vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);
        memoryStats_.uploadStagingPeakBytes = std::max(memoryStats_.uploadStagingPeakBytes, std::uint64_t(capacity));
        waitForSharedGpuResources();
        std::size_t                      used = 0;
        std::vector<vk::BufferImageCopy> copies;
        auto                             flush = [&]() {
            if (copies.empty()) return;
            vkb::executeImmediately(device.instance, uploadPool, device.getQueue(vkb::QueueType::graphics),
                                    [&](vk::CommandBuffer cb) {
                                        gpu->image.setLayout(cb, vk::ImageLayout::eTransferDstOptimal);
                                        cb.copyBufferToImage(staging.buffer, gpu->image.image(),
                                                             vk::ImageLayout::eTransferDstOptimal, copies);
                                        finishTextureUpload(cb, gpu->image, 1, 1);
                                    });
            memoryStats_.uploadBytes += used;
            ++memoryStats_.uploadBatches;
            used = 0;
            copies.clear();
        };
        for (const auto& region : regions) {
            const std::size_t rowBytes = std::size_t(region.width) * 4u;
            const std::size_t stride   = region.bytesPerRow == 0 ? rowBytes : region.bytesPerRow;
            for (int row = 0; row < region.height;) {
                if (capacity - used < rowBytes || copies.size() == 256) flush();
                int       rows = std::min(int((capacity - used) / rowBytes), region.height - row);
                const int y    = region.y + row;
                // A Vulkan copy command requires disjoint destinations. Flush earlier
                // writes before appending an overlapping source region to preserve order.
                const bool overlap = std::any_of(copies.begin(), copies.end(), [&](const vk::BufferImageCopy& copy) {
                    return region.x < copy.imageOffset.x + int(copy.imageExtent.width) &&
                           copy.imageOffset.x < region.x + region.width &&
                           y < copy.imageOffset.y + int(copy.imageExtent.height) && copy.imageOffset.y < y + rows;
                });
                if (overlap) {
                    flush();
                    rows = std::min(int(capacity / rowBytes), region.height - row);
                }
                auto* mapped = static_cast<std::uint8_t*>(staging.map());
                for (int i = 0; i < rows; ++i)
                    std::memcpy(mapped + used + std::size_t(i) * rowBytes,
                                region.rgba.data() + std::size_t(row + i) * stride, rowBytes);
                staging.unmap();
                vk::BufferImageCopy copy{};
                copy.bufferOffset     = used;
                copy.imageSubresource = {vk::ImageAspectFlagBits::eColor, 0, 0, 1};
                copy.imageOffset      = vk::Offset3D{region.x, y, 0};
                copy.imageExtent      = vk::Extent3D{std::uint32_t(region.width), std::uint32_t(rows), 1};
                copies.push_back(copy);
                used += rowBytes * std::size_t(rows);
                row += rows;
            }
        }
        flush();
        staging.release();
        gpu->contentIdentity = nextTextureContentIdentity();
        return eve::Result<void>::success();
    } catch (const std::exception& error) {
        gpu->contentIdentity = nextTextureContentIdentity();
        return eve::Result<void>::failure(
            eve::Diagnostic::error(eve::DiagnosticCode::Failed, error.what(), "graphics.updateTextureRegions.upload"));
    }
}

bool Graphics::replaceTexturePixelsRGBA(Texture *tex, int w, int h, const uint8_t *rgba) {
    if (!tex || !rgba || w <= 0 || h <= 0 || !initialized) return false;

    TextureCreateInfo info;
    info.sampler = tex->sampler;
    info.generateMipmaps = tex->mipmapCount > 1;
    info = normalizeTextureInfo(info);
    const uint32_t mipLevels =
        info.generateMipmaps ? uint32_t(mipmapCountForSize(w, h)) : 1u;

    auto gpu = std::make_unique<GpuTexture>();
    gpu->width = w;
    gpu->height = h;
    gpu->isCube = false;
    gpu->mipLevels = mipLevels;
    gpu->samplerState = info.sampler;
    gpu->image = vkb::TextureImage2D(device, uint32_t(w), uint32_t(h), mipLevels);
    gpu->contentIdentity = nextTextureContentIdentity();
    std::vector<uint8_t> mipBytes;
    if (mipLevels > 1) mipBytes = buildMipChain2D(rgba, uint32_t(w), uint32_t(h), mipLevels);
    const std::span<const uint8_t> bytes =
        mipLevels > 1 ? std::span<const uint8_t>(mipBytes) : std::span<const uint8_t>(rgba, size_t(w) * size_t(h) * 4);
    uploadTextureForAllShaderStages(memoryStats_, device, uploadPool, device.getQueue(vkb::QueueType::graphics),
                                    gpu->image, uint32_t(w), uint32_t(h), mipLevels, 1, bytes);

    gpu->sampler = createVkSampler(info.sampler, mipLevels);

    auto sets = vkb::DescriptorSetBuilder().layout(texSetLayout).build(device.instance, descriptorPool);

    gpu->descriptorSet = vkb::BoundSet{sets[0]};
    writeCombinedImageDescriptor(gpu.get());
    registerBindlessTexture2D(gpu.get());

    void *oldHandle = tex->gpuHandle;
    for (auto &owned : ownedGpuTextures) {
        if (owned.get() != oldHandle) continue;
        // Destroying the old image/sampler while an in-flight frame still
        // samples it is a typical TDR. Drain first, then drop cached sets.
        waitForSharedGpuResources();
        unregisterBindlessTexture(static_cast<GpuTexture *>(oldHandle));
        if (owned->sampler && !owned->sharedSampler) device->destroySampler(owned->sampler);
        owned = std::move(gpu);
        tex->gpuHandle = owned.get();
        tex->width = w;
        tex->height = h;
        tex->pixelWidth = w;
        tex->pixelHeight = h;
        tex->mipmapCount = int(mipLevels);
        tex->sampler = info.sampler;
        registerBindlessTexture2D(owned.get());
        invalidateTextureBindings();
        return true;
    }

    // Texture not in owned list — attach as new ownership.
    tex->gpuHandle = gpu.get();
    registerBindlessTexture2D(static_cast<GpuTexture *>(tex->gpuHandle));
    tex->width = w;
    tex->height = h;
    tex->pixelWidth = w;
    tex->pixelHeight = h;
    tex->mipmapCount = int(mipLevels);
    tex->sampler = info.sampler;
    ownedGpuTextures.push_back(std::move(gpu));
    return true;
}


}  // namespace eve::graphics::vulkan
