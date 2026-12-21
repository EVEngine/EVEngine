// Vulkan backend implementation — backend lifecycle and frame orchestration.
//
// Re-split from the merged dev single-TU Graphics.cpp (pure move;
// dev changes preserved). Shared helpers live in GraphicsInternal.h.

#define VKB_IMPL
#include "graphics/vulkan/Graphics.h"
#include "common/Profile.h"
#include "graphics/AmbientOcclusion.h"
#include "graphics/AntiAliasing.h"
#include "graphics/GlobalIllumination.h"
#include "graphics/Light.h"
#include "graphics/Outline.h"
#include "graphics/RenderControl.h"
#include "graphics/vulkan/Canvas.h"
#include "graphics/vulkan/GlslCompiler.h"

#include <SDL2/SDL.h>
#include <SDL2/SDL_vulkan.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <future>
#include <mutex>
#include <stdexcept>
#include <string>
#include <vector>
#if !defined(_WIN32)
#include <unistd.h>
#endif

#include "common/BootWarmup.h"
#include "common/Capability.h"
#include "common/CrashLog.h"
#include "common/Exception.h"
#include "common/StartupTiming.h"
#include "common/config.h"
#if defined(EVENGINE_MACOSX) || defined(EVENGINE_IOS)
#include <vulkan/vulkan_beta.h>
#endif
#include "filesystem/Filesystem.h"
#include "graphics/GraphicsCapabilities.h"
#include "graphics/IRayTracing.h"
#include "image/Image.h"
#include "image/ImageData.h"
#include "zeroerr/assert.h"

#include <memory>


#include <assimp/matrix3x3.h>
#include <assimp/matrix4x4.h>
#include <assimp/mesh.h>
#include <assimp/vector3.h>
#include <glm/gtc/matrix_transform.hpp>

#include "graphics/vulkan/GraphicsInternal.h"

namespace eve::graphics::vulkan {

namespace {

bool wantVulkanValidation() {
#if defined(EVENGINE_IOS)
    return false;
#else
    const char* vkVal = std::getenv("EVENGINE_VULKAN_VALIDATION");
    return vkVal && vkVal[0] != '\0' && vkVal[0] != '0';
#endif
}

void disableImplicitLayersIfSafe() {
    if (wantVulkanValidation()) return;
    if (const char* existing = std::getenv("VK_LOADER_LAYERS_DISABLE")) {
        if (existing[0] != '\0') return;
    }
    if (const char* layers = std::getenv("VK_INSTANCE_LAYERS")) {
        if (layers[0] != '\0') return;
    }
#if defined(_WIN32)
    _putenv_s("VK_LOADER_LAYERS_DISABLE", "~implicit~");
#else
    setenv("VK_LOADER_LAYERS_DISABLE", "~implicit~", 0);
#endif
}

bool extensionAvailable(const std::vector<vk::ExtensionProperties>& props, const char* name) {
    for (const auto& p : props) {
        if (std::strcmp(p.extensionName, name) == 0) return true;
    }
    return false;
}

// Subgroup size of a compute 16x16x16 FP16-in, FP32-accumulate cooperative-matrix
// mode, or 0 when this build or device cannot enable that mode. The feature bit
// has to be set at vkCreateDevice; callers only learn the size here.
uint32_t queryCooperativeMatrixSubgroupSize(vkb::Instance& inst, const vkb::PhysicalDevice& phys, bool api12) {
#if !defined(VK_KHR_cooperative_matrix)
    (void)inst;
    (void)phys;
    (void)api12;
    return 0;
#else
    if (!api12) return 0;
    const auto extensions = phys->enumerateDeviceExtensionProperties();
    if (!extensionAvailable(extensions, VK_KHR_COOPERATIVE_MATRIX_EXTENSION_NAME)) return 0;
    auto* enumerate = reinterpret_cast<PFN_vkGetPhysicalDeviceCooperativeMatrixPropertiesKHR>(
        inst.instance.getProcAddr("vkGetPhysicalDeviceCooperativeMatrixPropertiesKHR"));
    if (!enumerate) return 0;

    VkPhysicalDeviceCooperativeMatrixFeaturesKHR matrix{
        VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_COOPERATIVE_MATRIX_FEATURES_KHR};
    VkPhysicalDevice16BitStorageFeatures storage{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_16BIT_STORAGE_FEATURES};
    vk::PhysicalDeviceVulkan12Features   supported12{};
    supported12.sType = vk::StructureType::ePhysicalDeviceVulkan12Features;
    supported12.pNext = &storage;
    storage.pNext     = &matrix;
    vk::PhysicalDeviceFeatures2 features{};
    features.sType = vk::StructureType::ePhysicalDeviceFeatures2;
    features.pNext = &supported12;
    phys->getFeatures2(&features);
    if (!supported12.shaderFloat16 || !storage.storageBuffer16BitAccess || !matrix.cooperativeMatrix) return 0;

    VkPhysicalDeviceCooperativeMatrixPropertiesKHR caps{
        VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_COOPERATIVE_MATRIX_PROPERTIES_KHR};
    vk::PhysicalDeviceSubgroupProperties subgroup{};
    subgroup.sType = vk::StructureType::ePhysicalDeviceSubgroupProperties;
    subgroup.pNext = &caps;
    vk::PhysicalDeviceProperties2 props{};
    props.sType = vk::StructureType::ePhysicalDeviceProperties2;
    props.pNext = &subgroup;
    phys->getProperties2(&props);
    if ((caps.cooperativeMatrixSupportedStages & VK_SHADER_STAGE_COMPUTE_BIT) == 0 || subgroup.subgroupSize == 0)
        return 0;

    uint32_t count = 0;
    if (enumerate(phys.instance, &count, nullptr) != VK_SUCCESS || count == 0) return 0;
    std::vector<VkCooperativeMatrixPropertiesKHR> modes(count);
    for (auto& mode : modes) mode.sType = VK_STRUCTURE_TYPE_COOPERATIVE_MATRIX_PROPERTIES_KHR;
    if (enumerate(phys.instance, &count, modes.data()) != VK_SUCCESS) return 0;
    if (count > modes.size()) count = static_cast<uint32_t>(modes.size());
    for (uint32_t i = 0; i < count; ++i) {
        const VkCooperativeMatrixPropertiesKHR& mode = modes[i];
        if (mode.scope != VK_SCOPE_SUBGROUP_KHR || mode.MSize != 16 || mode.NSize != 16 || mode.KSize != 16 ||
            mode.AType != VK_COMPONENT_TYPE_FLOAT16_KHR || mode.BType != VK_COMPONENT_TYPE_FLOAT16_KHR ||
            mode.CType != VK_COMPONENT_TYPE_FLOAT32_KHR || mode.ResultType != VK_COMPONENT_TYPE_FLOAT32_KHR ||
            mode.saturatingAccumulation)
            continue;
        return subgroup.subgroupSize;
    }
    return 0;
#endif
}

void addIfAvailable(std::vector<const char*>& exts, const std::vector<vk::ExtensionProperties>& props,
                    const char* name) {
    if (extensionAvailable(props, name)) exts.push_back(name);
}

std::vector<const char*> collectFastInstanceExtensions(const std::vector<vk::ExtensionProperties>& props,
                                                       vk::InstanceCreateFlags*                    flagsOut) {
    std::vector<const char*> exts;
    addIfAvailable(exts, props, "VK_KHR_surface");
    // Required before surface formats report HDR10 / extended-sRGB color spaces.
    addIfAvailable(exts, props, "VK_EXT_swapchain_colorspace");
#if defined(_WIN32)
    addIfAvailable(exts, props, "VK_KHR_win32_surface");
#elif defined(__ANDROID__)
    addIfAvailable(exts, props, "VK_KHR_android_surface");
#elif defined(__APPLE__)
    addIfAvailable(exts, props, "VK_EXT_metal_surface");
    if (extensionAvailable(props, "VK_KHR_portability_enumeration")) {
        exts.push_back("VK_KHR_portability_enumeration");
        if (flagsOut) *flagsOut |= vk::InstanceCreateFlagBits::eEnumeratePortabilityKHR;
    }
#else
    addIfAvailable(exts, props, "VK_KHR_xcb_surface");
    addIfAvailable(exts, props, "VK_KHR_xlib_surface");
    addIfAvailable(exts, props, "VK_KHR_wayland_surface");
#endif
    return exts;
}

void initVulkanDispatcher() {
#if defined(EVENGINE_MACOSX)
    if (PFN_vkGetInstanceProcAddr sdlGpa =
            reinterpret_cast<PFN_vkGetInstanceProcAddr>(SDL_Vulkan_GetVkGetInstanceProcAddr())) {
        VULKAN_HPP_DEFAULT_DISPATCHER.init(sdlGpa);
        vkb::InstanceBuilder::loaded = true;
        return;
    }
#endif
    if (!vkb::InstanceBuilder::loaded) {
        vkb::InstanceBuilder::loadDefault();
        vkb::InstanceBuilder::loaded = true;
    }
}

uint32_t negotiatedInstanceApiVersion() {
    // Vulkan 1.0 loaders do not expose vkEnumerateInstanceVersion. Newer
    // loaders let us advertise the highest core version used by this backend,
    // capped at 1.2 because that is the newest feature struct queried below.
    uint32_t loaderVersion = VK_API_VERSION_1_0;
    if (VULKAN_HPP_DEFAULT_DISPATCHER.vkEnumerateInstanceVersion) {
        if (VULKAN_HPP_DEFAULT_DISPATCHER.vkEnumerateInstanceVersion(&loaderVersion) != VK_SUCCESS)
            loaderVersion = VK_API_VERSION_1_0;
    }
    return std::min(loaderVersion, static_cast<uint32_t>(VK_API_VERSION_1_2));
}

vkb::Instance createInstanceFast() {
    initVulkanDispatcher();
    disableImplicitLayersIfSafe();
    const uint32_t apiVersion = negotiatedInstanceApiVersion();
    // Enumerate instance extensions only. vk-bootstrap's SystemInfo::query() also
    // walks every implicit layer (and each layer's extensions), which is the
    // bulk of "instance + surface" on a Windows SDK install.
    const auto              props = vk::enumerateInstanceExtensionProperties();
    vk::InstanceCreateFlags flags{};
    const auto              exts = collectFastInstanceExtensions(props, &flags);

    if (wantVulkanValidation()) {
        vkb::InstanceBuilder builder;
        builder.require_api_version(VK_API_VERSION_MAJOR(apiVersion), VK_API_VERSION_MINOR(apiVersion));
        builder.request_validation_layers();
        builder.use_default_debug_messenger();
        for (auto* e : exts) builder.enable_extension(e);
#if defined(EVENGINE_MACOSX) || defined(EVENGINE_IOS)
        builder.set_headless(true);
        builder.add_flags(flags);
#endif
        std::printf("EVEngine: Vulkan validation layers enabled (EVENGINE_VULKAN_VALIDATION)\n");
        return builder.build();
    }

    vk::ApplicationInfo app{};
    app.pApplicationName = "EVEngine";
    app.pEngineName      = "EVEngine";
    app.apiVersion       = apiVersion;

    vk::InstanceCreateInfo ci{};
    ci.flags                   = flags;
    ci.pApplicationInfo        = &app;
    ci.enabledExtensionCount   = static_cast<uint32_t>(exts.size());
    ci.ppEnabledExtensionNames = exts.data();

    vkb::Instance inst;
    inst.instance = vk::createInstance(ci);
    VULKAN_HPP_DEFAULT_DISPATCHER.init(inst.instance);
    return inst;
}

struct InstanceWarmup {
    std::mutex                 mu;
    std::future<vkb::Instance> future;
    bool                       started  = false;
    bool                       consumed = false;
};

InstanceWarmup& instanceWarmup() {
    static InstanceWarmup state;
    return state;
}

void startVulkanInstanceWarmupImpl() {
#if defined(EVENGINE_MACOSX) || defined(EVENGINE_IOS)
    // MoltenVK / SDL loader affinity is main-thread on Apple.
    return;
#else
    auto&                       w = instanceWarmup();
    std::lock_guard<std::mutex> lock(w.mu);
    if (w.started) return;
    w.started = true;
    w.future  = std::async(std::launch::async, [] {
        StartupStage stage("  vulkan: instance (warmup thread)");
        return createInstanceFast();
    });
#endif
}

vkb::Instance consumeWarmedInstance() {
#if defined(EVENGINE_MACOSX) || defined(EVENGINE_IOS)
    StartupStage stage("  vulkan: instance");
    return createInstanceFast();
#else
    startVulkanInstanceWarmupImpl();
    std::future<vkb::Instance> fut;
    {
        auto&                       w = instanceWarmup();
        std::lock_guard<std::mutex> lock(w.mu);
        if (!w.consumed) {
            w.consumed = true;
            fut        = std::move(w.future);
        }
    }
    // Boot warmup transfers one instance only. A later Graphics owner creates
    // its own instance after the previous owner has retired; never reuse its handle.
    if (!fut.valid()) {
        StartupStage stage("  vulkan: instance (new owner)");
        return createInstanceFast();
    }
    StartupStage waitStage("  vulkan: wait instance warmup");
    return fut.get();
#endif
}

void discardWarmedInstance() noexcept {
#if !defined(EVENGINE_MACOSX) && !defined(EVENGINE_IOS)
    std::future<vkb::Instance> fut;
    {
        auto&                       w = instanceWarmup();
        std::lock_guard<std::mutex> lock(w.mu);
        if (!w.started || w.consumed) return;
        w.consumed = true;
        fut        = std::move(w.future);
    }
    try {
        vkb::Instance warmed = fut.get();
        if (static_cast<VkInstance>(warmed.instance) != VK_NULL_HANDLE) warmed.destroy();
    } catch (const std::exception& e) {
        std::fprintf(stderr, "[vulkan] instance warmup cleanup failed: %s\n", e.what());
    } catch (...) {
        std::fprintf(stderr, "[vulkan] instance warmup cleanup failed with an unknown error\n");
    }
#endif
}

struct RegisterVulkanWarmup {
    RegisterVulkanWarmup() { eve::boot::registerVulkanInstanceWarmup(&startVulkanInstanceWarmupImpl); }
} gRegisterVulkanWarmup;

}  // namespace

// --- Backend lifecycle and frame orchestration --------------------------------

#if defined(VKB_ENABLE_VMA)
VmaAllocatorOwner::~VmaAllocatorOwner() {
    if (allocator_) vmaDestroyAllocator(allocator_);
}

void VmaAllocatorOwner::create(const vkb::Instance& instance, const vkb::PhysicalDevice& physicalDevice,
                               vkb::Device& device) {
    VmaAllocatorCreateInfo createInfo{};
    createInfo.instance       = static_cast<VkInstance>(instance.instance);
    createInfo.physicalDevice = static_cast<VkPhysicalDevice>(physicalDevice.instance);
    createInfo.device         = static_cast<VkDevice>(device.instance);
    VmaVulkanFunctions vulkanFunctions{};
    // The headless backend does not ask SDL to load Vulkan, so its loader
    // accessor may legitimately be null. Reuse the dispatcher that created
    // this instance; it is also the portable path on Android.
    vulkanFunctions.vkGetInstanceProcAddr = VULKAN_HPP_DEFAULT_DISPATCHER.vkGetInstanceProcAddr;
    if (!vulkanFunctions.vkGetInstanceProcAddr) {
        throw Exception("VMA could not resolve vkGetInstanceProcAddr from the Vulkan dispatcher");
    }
    vulkanFunctions.vkGetDeviceProcAddr = reinterpret_cast<PFN_vkGetDeviceProcAddr>(
        vulkanFunctions.vkGetInstanceProcAddr(createInfo.instance, "vkGetDeviceProcAddr"));
    if (!vulkanFunctions.vkGetDeviceProcAddr) {
        throw Exception("VMA could not resolve vkGetDeviceProcAddr");
    }
    createInfo.pVulkanFunctions = &vulkanFunctions;
    // VMA is compiled with VMA_VULKAN_VERSION=1.0 so Android never statically
    // imports newer core entry points. Keep the allocator on that contract even
    // when the application instance negotiates a newer API version.
    createInfo.vulkanApiVersion = VK_API_VERSION_1_0;
    const VkResult result       = vmaCreateAllocator(&createInfo, &allocator_);
    if (result != VK_SUCCESS) throw Exception("vmaCreateAllocator failed: %d", int(result));
    device.attachVmaAllocator(allocator_);
}
#endif

std::string Graphics::getBackendName() const { return "vulkan"; }

GraphicsMemoryStats Graphics::getMemoryStats() const {
    auto stats                     = eve::graphics::Graphics::getMemoryStats();
    stats.uploadCountersAvailable  = true;
    stats.gbufferCountersAvailable = true;
    stats.gbufferBytes    = std::uint64_t(gbufferWidth) * std::uint64_t(gbufferHeight) * 32u * gbufferSlots.size();
    stats.visibilityBytes = gbufferVisRenderPass
                                ? std::uint64_t(gbufferWidth) * std::uint64_t(gbufferHeight) * 12u * gbufferSlots.size()
                                : 0;
#if defined(VKB_ENABLE_VMA)
    if (device.vma_allocator) {
        const VkPhysicalDeviceMemoryProperties* properties = nullptr;
        vmaGetMemoryProperties(device.vma_allocator, &properties);
        VmaBudget budgets[VK_MAX_MEMORY_HEAPS]{};
        vmaGetHeapBudgets(device.vma_allocator, budgets);
        stats.heapCount = properties->memoryHeapCount;
        for (std::uint32_t index = 0; index < stats.heapCount; ++index) {
            stats.heaps[index] = {budgets[index].statistics.allocationBytes, budgets[index].statistics.blockBytes,
                                  budgets[index].usage, budgets[index].budget};
        }
    }
#endif
    return stats;
}


bool Graphics::supportsRuntimeGlslCompilation() const { return glslRuntimeCompilationAvailable(); }

Graphics::Graphics() {
    FrameCaptureCapabilities caps;
    caps.backend = "vulkan";
    for (int i = 0; i < 11; ++i) caps.attachments.push_back(static_cast<FrameAttachment>(i));
    frameCaptures().configure(std::move(caps));
}

Graphics::~Graphics() {
    abort3DFrameToCanvas();
    retireResourceLifetime();
    detachGraphicsArtifactProvider(this);
    if (!initialized) {
        // A process-level boot warmup may exist even when callers decide not
        // to initialize graphics. Join it before the Vulkan loader unloads.
        discardWarmedInstance();
        if (static_cast<VkInstance>(inst.instance) != VK_NULL_HANDLE) inst.destroy();
        return;
    }
    device->waitIdle();
    // Drop optional RT resources while the logical device is still valid.
    if (auto* rt = eve::cap::query<eve::graphics::IRayTracing>()) rt->detachFromGraphics();
    destroyPbrResources();
    deferredFileTextures_.clear();
    if (gpuQueryPool_) device->destroyQueryPool(gpuQueryPool_);
    gpuQueryPool_ = nullptr;
    gpuTimingReady_ = false;
    gpuFrameMs_     = 0.f;
    gpuTimingPrefix_.fill(vk::CommandBuffer{});
    gpuTimingPrefixSubmitted_.fill(false);
    // Pipeline objects hold raw Shader* owned by ownedShaders. Drop them
    // first so their destructors do not see freed shader pointers.
    pipelineAA_.reset();
    pipelineAO_.reset();
    pipelineGI_.reset();
    renderControl_.reset();
    destroyGpuParticleResources();
    for (auto& slots : framePostTargets_) slots.clear();
    for (auto& target : sharedFramePostTargets_) target = nullptr;
    spatialAAResolve_ = nullptr;
    ownedCanvases.clear();
    ownedMeshes.clear();
    ownedGpuMeshes.clear();
    ownedTextures.clear();
    for (auto& g : ownedGpuTextures) {
        if (g->sampler && !g->sharedSampler) device->destroySampler(g->sampler);
    }
    ownedGpuTextures.clear();
    cachedSamplers_.clear();
    samplerChangesPending_ = false;
    texturesByPath.clear();
    for (auto& g : ownedGpuShaders) {
        if (g->swapchainPipeline) device->destroyPipeline(g->swapchainPipeline);
        if (g->offscreenPipeline) device->destroyPipeline(g->offscreenPipeline);
        if (g->swapchainOpaquePipeline) device->destroyPipeline(g->swapchainOpaquePipeline);
        if (g->offscreenOpaquePipeline) device->destroyPipeline(g->offscreenOpaquePipeline);
        if (g->hdrOffscreenPipeline) device->destroyPipeline(g->hdrOffscreenPipeline);
        if (g->hdrOffscreenOpaquePipeline) device->destroyPipeline(g->hdrOffscreenOpaquePipeline);
        if (g->mesh3dPipeline) device->destroyPipeline(g->mesh3dPipeline);
        if (g->mesh3dXrayPipeline) device->destroyPipeline(g->mesh3dXrayPipeline);
        if (g->mesh3dOffscreenPipeline) device->destroyPipeline(g->mesh3dOffscreenPipeline);
        if (g->mesh3dHdrOffscreenPipeline) device->destroyPipeline(g->mesh3dHdrOffscreenPipeline);
        // pipelineLayout is shared; do not destroy per-shader
    }
    ownedGpuShaders.clear();
    ownedShaders.clear();
    destroySwapchainResources();
    if (pipeline) device->destroyPipeline(pipeline);
    if (solidAlphaPipeline) device->destroyPipeline(solidAlphaPipeline);
    if (additiveSolidPipeline) device->destroyPipeline(additiveSolidPipeline);
    if (premultipliedSolidPipeline) device->destroyPipeline(premultipliedSolidPipeline);
    if (multiplySolidPipeline) device->destroyPipeline(multiplySolidPipeline);
    if (pipelineLayout) device->destroyPipelineLayout(pipelineLayout);
    if (texPipeline) device->destroyPipeline(texPipeline);
    if (additiveTexPipeline) device->destroyPipeline(additiveTexPipeline);
    if (premultipliedTexPipeline) device->destroyPipeline(premultipliedTexPipeline);
    if (multiplyTexPipeline) device->destroyPipeline(multiplyTexPipeline);
    if (opaqueTexPipeline) device->destroyPipeline(opaqueTexPipeline);
    if (particleDistortionPipeline) device->destroyPipeline(particleDistortionPipeline);
    if (sceneTonemapPipeline) device->destroyPipeline(sceneTonemapPipeline);
    if (texPipelineLayout) device->destroyPipelineLayout(texPipelineLayout);
    if (shaderPipelineLayout) device->destroyPipelineLayout(shaderPipelineLayout);
    if (mesh3dPipeline) device->destroyPipeline(mesh3dPipeline);
    if (mesh3dTransparentPipeline) device->destroyPipeline(mesh3dTransparentPipeline);
    for (auto pipeline : mesh3dSurfacePipelines)
        if (pipeline) device->destroyPipeline(pipeline);
    for (auto pipeline : primitive3DPipelines)
        if (pipeline) device->destroyPipeline(pipeline);
    destroyOffscreen3DResources();
    if (mesh3dPipelineLayout) device->destroyPipelineLayout(mesh3dPipelineLayout);
    if (mesh3dShaderPipelineLayout) device->destroyPipelineLayout(mesh3dShaderPipelineLayout);
    mesh3dSetLayoutUnique.reset();
    mesh3dFrameSlots.clear();
    destroyVoxelRectResources();
    if (mesh3dClusteredPipeline) device->destroyPipeline(mesh3dClusteredPipeline);
    if (mesh3dClusteredPipelineLayout) device->destroyPipelineLayout(mesh3dClusteredPipelineLayout);
    mesh3dClusteredSetLayoutUnique.reset();
    mesh3dClusteredFrameSlots.clear();
    destroyShadowResources();
    destroyGBufferResources();
    if (skinPassPipelineLayout) device->destroyPipelineLayout(skinPassPipelineLayout);
    skinPassPipelineLayout = nullptr;
    skinPassSetLayoutUnique.reset();
    skinPassSetLayout = nullptr;
    if (temporalSurfaceSetLayout) device->destroyDescriptorSetLayout(temporalSurfaceSetLayout);
    temporalSurfaceSetLayout = nullptr;
    destroyDecalResources();
    destroySceneColorResources();
    destroyUiColorResources();
    auto destroyBuf = [&](vkb::GenericBuffer& b) { b.release(); };
    for (auto& st : clusteredStorages) {
        destroyBuf(st.lightsBuf);
        destroyBuf(st.tableBuf);
        destroyBuf(st.indicesBuf);
    }
    clusteredStorages.clear();
    if (lit2dPipeline) device->destroyPipeline(lit2dPipeline);
    if (lit2dAdditivePipeline) device->destroyPipeline(lit2dAdditivePipeline);
    if (lit2dPremultipliedPipeline) device->destroyPipeline(lit2dPremultipliedPipeline);
    if (lit2dMultiplyPipeline) device->destroyPipeline(lit2dMultiplyPipeline);
    if (lit2dOpaquePipeline) device->destroyPipeline(lit2dOpaquePipeline);
    if (offscreenLitPipeline) device->destroyPipeline(offscreenLitPipeline);
    if (offscreenLitAdditivePipeline) device->destroyPipeline(offscreenLitAdditivePipeline);
    if (offscreenLitPremultipliedPipeline) device->destroyPipeline(offscreenLitPremultipliedPipeline);
    if (offscreenLitMultiplyPipeline) device->destroyPipeline(offscreenLitMultiplyPipeline);
    if (offscreenLitOpaquePipeline) device->destroyPipeline(offscreenLitOpaquePipeline);
    if (lit2dPipelineLayout) device->destroyPipelineLayout(lit2dPipelineLayout);
    lit2dSetLayoutUnique.reset();
    for (auto& m : lit2dSets) m.clear();
    lit2dSets.clear();
    offscreenLit2dSets.clear();
    for (auto& slot : offscreen3DSlots_) {
        slot.meshes.sets.clear();
        slot.meshes.skinSets.clear();
        slot.clusteredMeshes.sets.clear();
    }
    destroyBuf(offscreenLighting2dUbo);
    if (offscreenSolidPipeline) device->destroyPipeline(offscreenSolidPipeline);
    if (offscreenSolidAlphaPipeline) device->destroyPipeline(offscreenSolidAlphaPipeline);
    if (offscreenAdditiveSolidPipeline) device->destroyPipeline(offscreenAdditiveSolidPipeline);
    if (offscreenPremultipliedSolidPipeline) device->destroyPipeline(offscreenPremultipliedSolidPipeline);
    if (offscreenMultiplySolidPipeline) device->destroyPipeline(offscreenMultiplySolidPipeline);
    if (offscreenTexPipeline) device->destroyPipeline(offscreenTexPipeline);
    if (offscreenAdditiveTexPipeline) device->destroyPipeline(offscreenAdditiveTexPipeline);
    if (offscreenPremultipliedTexPipeline) device->destroyPipeline(offscreenPremultipliedTexPipeline);
    if (offscreenMultiplyTexPipeline) device->destroyPipeline(offscreenMultiplyTexPipeline);
    if (offscreenOpaqueTexPipeline) device->destroyPipeline(offscreenOpaqueTexPipeline);
    if (offscreenRenderPass) device->destroyRenderPass(offscreenRenderPass);
    if (hdrOffscreenTexPipeline) device->destroyPipeline(hdrOffscreenTexPipeline);
    if (hdrOffscreenOpaqueTexPipeline) device->destroyPipeline(hdrOffscreenOpaqueTexPipeline);
    if (hdrOffscreenAdditiveTexPipeline) device->destroyPipeline(hdrOffscreenAdditiveTexPipeline);
    if (hdrOffscreenPremultipliedTexPipeline) device->destroyPipeline(hdrOffscreenPremultipliedTexPipeline);
    if (hdrOffscreenMultiplyTexPipeline) device->destroyPipeline(hdrOffscreenMultiplyTexPipeline);
    if (hdrOffscreenSolidPipeline) device->destroyPipeline(hdrOffscreenSolidPipeline);
    if (hdrOffscreenSolidAlphaPipeline) device->destroyPipeline(hdrOffscreenSolidAlphaPipeline);
    if (hdrOffscreenAdditiveSolidPipeline) device->destroyPipeline(hdrOffscreenAdditiveSolidPipeline);
    if (hdrOffscreenPremultipliedSolidPipeline) device->destroyPipeline(hdrOffscreenPremultipliedSolidPipeline);
    if (hdrOffscreenMultiplySolidPipeline) device->destroyPipeline(hdrOffscreenMultiplySolidPipeline);
    if (hdrOffscreenLitPipeline) device->destroyPipeline(hdrOffscreenLitPipeline);
    if (hdrOffscreenLitAdditivePipeline) device->destroyPipeline(hdrOffscreenLitAdditivePipeline);
    if (hdrOffscreenLitPremultipliedPipeline) device->destroyPipeline(hdrOffscreenLitPremultipliedPipeline);
    if (hdrOffscreenLitMultiplyPipeline) device->destroyPipeline(hdrOffscreenLitMultiplyPipeline);
    if (hdrOffscreenLitOpaquePipeline) device->destroyPipeline(hdrOffscreenLitOpaquePipeline);
    if (hdrOffscreenTonemapPipeline) device->destroyPipeline(hdrOffscreenTonemapPipeline);
    if (hdrOffscreenParticleDistortionPipeline) device->destroyPipeline(hdrOffscreenParticleDistortionPipeline);
    destroyPresentComposeResources();
    if (hdrOffscreenRenderPass) device->destroyRenderPass(hdrOffscreenRenderPass);
    texSetLayoutUnique.reset();
    if (descriptorPool) device->destroyDescriptorPool(descriptorPool);
    if (uploadPool) device->destroyCommandPool(uploadPool);
    if (renderpass) device->destroyRenderPass(renderpass);
    if (surface) inst.instance.destroySurfaceKHR(surface);
}

void Graphics::createInstanceAndDevice(const std::vector<const char*>& extNames, void* nativeWindow,
                                       vk::SurfaceKHR* surfaceOut) {
    (void)extNames;
    if (static_cast<VkInstance>(inst.instance) == VK_NULL_HANDLE) inst = consumeWarmedInstance();

    if (nativeWindow != nullptr && surfaceOut != nullptr) {
        StartupStage stage("  vulkan: surface");
        auto*        window     = static_cast<SDL_Window*>(nativeWindow);
        VkSurfaceKHR rawSurface = VK_NULL_HANDLE;
        if (!SDL_Vulkan_CreateSurface(window, static_cast<VkInstance>(inst.instance), &rawSurface))
            throw Exception("SDL_Vulkan_CreateSurface failed: %s", SDL_GetError());
        surface     = rawSurface;
        *surfaceOut = rawSurface;
    }

    {
        StartupStage stage("  vulkan: physical device + device");
        auto         selector = inst.selectPhysicalDevice();
        selector.set_minimum_version(1, 0);
        if (surface) {
            selector.set_surface(surface);
        } else {
            // Headless: pick a device without requiring a presentable surface.
            // VKBuilder's instance.headless flag is not propagated from
            // InstanceBuilder, so defer_surface_initialization() is the
            // supported way to select a device with no VkSurfaceKHR.
            selector.defer_surface_initialization();
        }
#if defined(EVENGINE_MACOSX) || defined(EVENGINE_IOS)
        selector.add_required_extension("VK_KHR_portability_subset");
#endif
        // Soft-request KHR ray tracing. Devices without these extensions remain
        // selectable; supported ones get the extensions into extensions_to_enable.
        selector.add_desired_extension(VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME);
        selector.add_desired_extension(VK_KHR_RAY_TRACING_PIPELINE_EXTENSION_NAME);
        selector.add_desired_extension(VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME);
        selector.add_desired_extension(VK_KHR_BUFFER_DEVICE_ADDRESS_EXTENSION_NAME);
        selector.add_desired_extension(VK_KHR_SPIRV_1_4_EXTENSION_NAME);
        selector.add_desired_extension(VK_KHR_SHADER_FLOAT_CONTROLS_EXTENSION_NAME);
        selector.add_desired_extension(VK_KHR_RAY_QUERY_EXTENSION_NAME);
#ifdef VK_KHR_cooperative_matrix
        // Cooperative matrix is selected with the logical device. Request it when
        // the instance can express the Vulkan 1.2 features it depends on; devices
        // that lack the extension remain selectable.
        if (negotiatedInstanceApiVersion() >= VK_API_VERSION_1_2)
            selector.add_desired_extension(VK_KHR_COOPERATIVE_MATRIX_EXTENSION_NAME);
#endif
        auto phys = selector.select();
        {
            // Record the GPU identity into the crash/error log before any Vulkan
            // work, so a device/driver crash can be tied to the exact GPU+driver.
            const auto& pp     = phys.properties;
            const char* vendor = "unknown";
            switch (pp.vendorID) {
                case 0x10DE: vendor = "NVIDIA"; break;
                case 0x1002: vendor = "AMD"; break;
                case 0x8086: vendor = "Intel"; break;
                case 0x13B5: vendor = "ARM"; break;
                case 0x5143: vendor = "Qualcomm"; break;
                default: break;
            }
            char vendorHex[16], deviceHex[16], driverHex[16];
            std::snprintf(vendorHex, sizeof(vendorHex), "%04X", pp.vendorID);
            std::snprintf(deviceHex, sizeof(deviceHex), "%04X", pp.deviceID);
            std::snprintf(driverHex, sizeof(driverHex), "%08X", pp.driverVersion);
            const uint32_t maj = VK_API_VERSION_MAJOR(pp.apiVersion);
            const uint32_t min = VK_API_VERSION_MINOR(pp.apiVersion);
            const uint32_t pat = VK_API_VERSION_PATCH(pp.apiVersion);
            eve::recordLogEvent("info", std::string("gpu: ") + vendor + " '" + std::string(pp.deviceName.data()) +
                                            "' vendorId=0x" + vendorHex + " deviceId=0x" + deviceHex +
                                            " api=" + std::to_string(maj) + "." + std::to_string(min) + "." +
                                            std::to_string(pat) + " driver=0x" + driverHex +
                                            (nativeWindow ? "" : " [headless]"));
        }
        {
            const vk::PhysicalDeviceFeatures supported = phys->getFeatures();
            if (supported.samplerAnisotropy) {
                phys.features.samplerAnisotropy = VK_TRUE;
                maxSamplerAnisotropy            = phys.properties.limits.maxSamplerAnisotropy;
                if (maxSamplerAnisotropy < 1.f) maxSamplerAnisotropy = 1.f;
            } else {
                maxSamplerAnisotropy = 1.f;
            }
            if (supported.independentBlend) phys.features.independentBlend = VK_TRUE;
            // Probe Vulkan 1.2 GPU-driven capabilities (bindless tables + GPU
            // cull chain). The vendored headers omit `computeShader` / draw
            // features from VkPhysicalDeviceFeatures; compute is core and
            // universal, so treat it as present.
            gpuDrivenCaps_ = GpuDrivenCaps{};
            vk::PhysicalDeviceVulkan12Features vk12{};
            gpuDrivenCaps_.api12 = negotiatedInstanceApiVersion() >= VK_API_VERSION_1_2 &&
                                   phys.properties.apiVersion >= VK_API_VERSION_1_2;
            if (gpuDrivenCaps_.api12) {
                vk::PhysicalDeviceFeatures2 features2{};
                vk12.sType      = vk::StructureType::ePhysicalDeviceVulkan12Features;
                features2.sType = vk::StructureType::ePhysicalDeviceFeatures2;
                features2.pNext = &vk12;
                phys->getFeatures2(&features2);
            }
            gpuDrivenCaps_.computeShader     = true;
            gpuDrivenCaps_.multiDrawIndirect = supported.multiDrawIndirect == VK_TRUE;
            gpuDrivenCaps_.shaderSampledImageArrayDynamicIndexing =
                supported.shaderSampledImageArrayDynamicIndexing == VK_TRUE;
            gpuDrivenCaps_.drawIndirectCount  = vk12.drawIndirectCount == VK_TRUE;
            gpuDrivenCaps_.descriptorIndexing = vk12.descriptorIndexing == VK_TRUE;
            gpuDrivenCaps_.samplerArrayCapacity =
                phys.properties.limits.maxPerStageDescriptorSamplers >= kMaxBindlessTextures;
            if (gpuDrivenCaps_.gpuDrivenAvailable()) {
                phys.features.shaderSampledImageArrayDynamicIndexing  = VK_TRUE;
                phys.features.shaderStorageBufferArrayDynamicIndexing = VK_TRUE;
                phys.features.multiDrawIndirect                       = VK_TRUE;
            }
        }
        // Optional KHR ray tracing: soft-request extensions via desired list
        // (already added before select). Probe features here; enable them only
        // when every required extension is present on the physical device.
        // extensions_to_enable is private to vk-bootstrap — re-enumerate instead.
        rayTracingCaps_ = RayTracingCaps{};
        vk::PhysicalDeviceAccelerationStructureFeaturesKHR rtAsEnable{};
        vk::PhysicalDeviceRayTracingPipelineFeaturesKHR    rtPipeEnable{};
        vk::PhysicalDeviceRayQueryFeaturesKHR              rtQueryEnable{};
        bool                                               enableRtFeatures = false;
        {
            const auto extProps = phys->enumerateDeviceExtensionProperties();
            auto       hasExt   = [&](const char* name) {
                for (const auto& p : extProps) {
                    if (std::strcmp(p.extensionName, name) == 0) return true;
                }
                return false;
            };
            const bool extsOk  = hasExt(VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME) &&
                                 hasExt(VK_KHR_RAY_TRACING_PIPELINE_EXTENSION_NAME) &&
                                 hasExt(VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME);
            const bool api12   = phys.properties.apiVersion >= VK_API_VERSION_1_2;
            const bool bdaExt  = hasExt(VK_KHR_BUFFER_DEVICE_ADDRESS_EXTENSION_NAME) || api12;
            const bool spirv14 = hasExt(VK_KHR_SPIRV_1_4_EXTENSION_NAME) || api12;

            vk::PhysicalDeviceBufferDeviceAddressFeatures bdaFeat{};
            bdaFeat.sType = vk::StructureType::ePhysicalDeviceBufferDeviceAddressFeatures;
            vk::PhysicalDeviceAccelerationStructureFeaturesKHR asFeat{};
            asFeat.sType = vk::StructureType::ePhysicalDeviceAccelerationStructureFeaturesKHR;
            asFeat.pNext = &bdaFeat;
            vk::PhysicalDeviceRayTracingPipelineFeaturesKHR rtFeat{};
            rtFeat.sType = vk::StructureType::ePhysicalDeviceRayTracingPipelineFeaturesKHR;
            rtFeat.pNext = &asFeat;
            vk::PhysicalDeviceFeatures2 features2Rt{};
            features2Rt.sType = vk::StructureType::ePhysicalDeviceFeatures2;
            features2Rt.pNext = &rtFeat;
            phys->getFeatures2(&features2Rt);

            vk::PhysicalDeviceRayQueryFeaturesKHR rqFeat{};
            rqFeat.sType = vk::StructureType::ePhysicalDeviceRayQueryFeaturesKHR;
            if (hasExt(VK_KHR_RAY_QUERY_EXTENSION_NAME)) {
                // Probe rayQuery separately so its feature struct is not required
                // on devices that only expose the acceleration-structure path.
                vk::PhysicalDeviceFeatures2 features2Rq{};
                features2Rq.sType = vk::StructureType::ePhysicalDeviceFeatures2;
                features2Rq.pNext = &rqFeat;
                phys->getFeatures2(&features2Rq);
            }

            const bool featuresOk = rtFeat.rayTracingPipeline == VK_TRUE && asFeat.accelerationStructure == VK_TRUE &&
                                    bdaFeat.bufferDeviceAddress == VK_TRUE;

            if (extsOk && bdaExt && spirv14 && featuresOk) {
                rayTracingCaps_.accelerationStructure = true;
                rayTracingCaps_.rayTracingPipeline    = true;
                rayTracingCaps_.bufferDeviceAddress   = true;
                rayTracingCaps_.available             = true;
                if (hasExt(VK_KHR_RAY_QUERY_EXTENSION_NAME) && rqFeat.rayQuery == VK_TRUE)
                    rayTracingCaps_.rayQuery = true;

                vk::PhysicalDeviceRayTracingPipelinePropertiesKHR rtProps{};
                rtProps.sType = vk::StructureType::ePhysicalDeviceRayTracingPipelinePropertiesKHR;
                vk::PhysicalDeviceProperties2 props2{};
                props2.sType = vk::StructureType::ePhysicalDeviceProperties2;
                props2.pNext = &rtProps;
                phys->getProperties2(&props2);
                rayTracingCaps_.shaderGroupHandleSize      = rtProps.shaderGroupHandleSize;
                rayTracingCaps_.shaderGroupBaseAlignment   = rtProps.shaderGroupBaseAlignment;
                rayTracingCaps_.shaderGroupHandleAlignment = rtProps.shaderGroupHandleAlignment;
                rayTracingCaps_.maxRecursionDepth          = rtProps.maxRayRecursionDepth;

                // VUID-02830: do not chain VkPhysicalDeviceBufferDeviceAddressFeatures
                // alongside VkPhysicalDeviceVulkan12Features. Enable BDA via the 1.2
                // feature struct below; only AS / RT pipeline / optional rayQuery here.
                rtAsEnable.sType                 = vk::StructureType::ePhysicalDeviceAccelerationStructureFeaturesKHR;
                rtAsEnable.accelerationStructure = VK_TRUE;
                rtPipeEnable.sType               = vk::StructureType::ePhysicalDeviceRayTracingPipelineFeaturesKHR;
                rtPipeEnable.rayTracingPipeline  = VK_TRUE;
                if (rayTracingCaps_.rayQuery) {
                    rtQueryEnable.sType    = vk::StructureType::ePhysicalDeviceRayQueryFeaturesKHR;
                    rtQueryEnable.rayQuery = VK_TRUE;
                }
                enableRtFeatures = true;
            }
            // When features are missing, desired RT extensions may still be
            // listed on the device; they stay inert without the feature bits.
        }

        vkb::DeviceBuilder deviceBuilder = phys.createDevice();
        matrixSubgroupSize_              = queryCooperativeMatrixSubgroupSize(inst, phys, gpuDrivenCaps_.api12);
#if defined(EVENGINE_MACOSX) || defined(EVENGINE_IOS)
        // Portability features are disabled unless explicitly enabled, even
        // when the physical device supports updating comparison descriptors.
        VkPhysicalDevicePortabilitySubsetFeaturesKHR portabilitySupported{};
        // The pinned core headers hide this beta extension's enum token.
        constexpr auto portabilityFeatureType = static_cast<VkStructureType>(1000163000);
        portabilitySupported.sType            = portabilityFeatureType;
        vk::PhysicalDeviceFeatures2 portabilityQuery{};
        portabilityQuery.pNext = &portabilitySupported;
        phys->getFeatures2(&portabilityQuery);
        VkPhysicalDevicePortabilitySubsetFeaturesKHR portabilityEnable{};
        portabilityEnable.sType                     = portabilityFeatureType;
        portabilityEnable.mutableComparisonSamplers = portabilitySupported.mutableComparisonSamplers;
        deviceBuilder.add_pNext(&portabilityEnable);
#endif
        // Vulkan 1.2 feature: vkCmdDrawIndirectCount (VG cluster draws) and BDA for RT.
        vk::PhysicalDeviceVulkan12Features vk12Enable{};
        vk12Enable.sType = vk::StructureType::ePhysicalDeviceVulkan12Features;
#ifdef VK_KHR_cooperative_matrix
        // These structs are read again inside deviceBuilder.build().
        VkPhysicalDevice16BitStorageFeatures         storage{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_16BIT_STORAGE_FEATURES};
        VkPhysicalDeviceCooperativeMatrixFeaturesKHR matrix{
            VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_COOPERATIVE_MATRIX_FEATURES_KHR};
        if (matrixSubgroupSize_) {
            vk12Enable.shaderFloat16                   = VK_TRUE;
            storage.storageBuffer16BitAccess           = VK_TRUE;
            matrix.cooperativeMatrix                   = VK_TRUE;
            matrix.cooperativeMatrixRobustBufferAccess = VK_FALSE;
            deviceBuilder.add_pNext(&storage);
            deviceBuilder.add_pNext(&matrix);
        }
#endif
        if (gpuDrivenCaps_.drawIndirectCount) vk12Enable.drawIndirectCount = VK_TRUE;
        if (enableRtFeatures) {
            vk12Enable.bufferDeviceAddress = VK_TRUE;
            // DeviceBuilder reconstructs the chain from individually registered
            // structures, overwriting any prelinked pNext pointers.
            deviceBuilder.add_pNext(&rtPipeEnable);
            deviceBuilder.add_pNext(&rtAsEnable);
            if (rayTracingCaps_.rayQuery) deviceBuilder.add_pNext(&rtQueryEnable);
        }
        if (gpuDrivenCaps_.api12) deviceBuilder.add_pNext(&vk12Enable);
        device = deviceBuilder.build();
        // Load device-level extension entry points (needed for KHR RT).
        VULKAN_HPP_DEFAULT_DISPATCHER.init(device.instance);
#if defined(VKB_ENABLE_VMA)
        vmaAllocatorOwner_.create(inst, phys, device);
#endif
        maxSamplerAnisotropy = device.caps.maxSamplerAnisotropy;
        eve::recordLogEvent(
            "info", "gpu: logical device created (gpuDriven=" +
                        std::string(gpuDrivenCaps_.gpuDrivenAvailable() ? "on" : "off") + ", rayTracing=" +
                        std::string(rayTracingCaps_.rayTracingAvailable() ? "on" : "off") + ", cooperativeMatrix=" +
                        (matrixSubgroupSize_ ? std::to_string(matrixSubgroupSize_) : std::string("off")) +
#if defined(VKB_ENABLE_VMA)
                        ", allocator=VMA" +
#else
                        ", allocator=native" +
#endif
                        ", maxAniso=" + std::to_string(maxSamplerAnisotropy) + ")");
    }
}

void Graphics::initHeadless(int width, int height) {
    StartupStage initStage("graphics: initHeadless (total)");
    if (initialized) {
        if (headless_) {
            // Re-entrant: test cases share the process-wide Graphics singleton.
            // Update the logical viewport and keep the existing device.
            setViewportSize(width, height, width, height);
            return;
        }
        throw Exception("Graphics::initHeadless: already initialized with a window");
    }
    if (width <= 0 || height <= 0) throw Exception("Graphics::initHeadless: invalid size");

    // No window, no surface extensions, no swapchain: a bare Vulkan device that
    // renders into offscreen canvases and reads pixels back on the CPU.
    createInstanceAndDevice({}, nullptr, nullptr);

    uploadPool = device.createCommandPool();
    setViewportSize(width, height, width, height);
    headless_ = true;

    {
        StartupStage stage("  vulkan: headless renderpass + pipelines");
        // Plain color+depth render pass mirroring the swapchain pass format so
        // the shared pipeline builders can reuse it; nothing is ever presented.
        vkb::RenderPassBuilder rpBuilder{device};
        renderpass =
            rpBuilder.addPresentAttachment(vk::Format::eB8G8R8A8Unorm, vk::AttachmentLoadOp::eClear)
                .addDepthAttachment(depthFormat, vk::AttachmentLoadOp::eClear, vk::AttachmentStoreOp::eDontCare)
                .addSubpass(vkb::SubpassBuilder()
                                .addAttachmentRef(0, vk::ImageLayout::eColorAttachmentOptimal)
                                .setDepthStencilAttachment(1, vk::ImageLayout::eDepthStencilAttachmentOptimal))
                .addDependency(
                    VK_SUBPASS_EXTERNAL, 0,
                    vk::PipelineStageFlagBits::eColorAttachmentOutput | vk::PipelineStageFlagBits::eEarlyFragmentTests,
                    vk::PipelineStageFlagBits::eColorAttachmentOutput | vk::PipelineStageFlagBits::eEarlyFragmentTests,
                    {},
                    vk::AccessFlagBits::eColorAttachmentRead | vk::AccessFlagBits::eColorAttachmentWrite |
                        vk::AccessFlagBits::eDepthStencilAttachmentWrite)
                .build();
        depthImage     = vkb::DepthStencilImage{device, uint32_t(width), uint32_t(height), depthFormat};
        pipelineLayout = createPipelineLayout(device);
        createTexturedPipeline();
        createMesh3DPipeline();
        createMesh3DClusteredPipeline();
        createVoxelRectPipeline();
    }

    initialized = true;
    {
        StartupStage stage("  vulkan: shadow resources (CSM atlas + pipelines)");
        createShadowResources();
    }
    {
        StartupStage  stage("  vulkan: white texture");
        const uint8_t whitePixel[4] = {255, 255, 255, 255};
        whiteTexture                = newTexture(1, 1, whitePixel);
        const std::vector<uint8_t> cubePx(6 * 4, 255);
        defaultBindlessCube = newCubemap(1, cubePx.data());
    }
    {
        StartupStage stage("  vulkan: gpu-driven bindless set + pipeline");
        initGpuDrivenResources();
    }
    eve::recordLogEvent("info", "gfx: graphics initialized (headless)");
}

void Graphics::initWithWindow(void* nativeWindow) {
    eve::cap::provide<eve::service::IGpuTimer>(this);
    StartupStage initStage("graphics: initWithWindow (total)");
    if (initialized) {
        // Window module may destroy/recreate the SDL window (tests, setWindowSettings).
        // The Vulkan surface is tied to the native window. SDL can hand back the
        // same pointer for a freshly recreated window, so pointer identity alone
        // can't tell whether the surface is still valid: Window::close() drops it
        // via onNativeWindowDestroyed(), and a missing surface must be rebuilt too.
        if (sdlWindow == nativeWindow && surface) return;
        sdlWindow = nativeWindow;
        recreateSurfaceForResume();
        // Restore the initWithWindow contract (device + swapchain valid on
        // return): rebuild the swapchain synchronously. On desktop this runs
        // immediately; on Android/iOS isRenderSurfaceStable() defers it until
        // the native surface settles, leaving swapchainDirty set (same as before).
        rebuildSwapchainIfNeeded();
        return;
    }
    sdlWindow    = nativeWindow;
    auto* window = static_cast<SDL_Window*>(nativeWindow);
    ASSERT(window != nullptr);
    if (!window) throw Exception("Graphics::initWithWindow: null SDL_Window");

    unsigned int count = 0;
    if (!SDL_Vulkan_GetInstanceExtensions(window, &count, nullptr))
        throw Exception("SDL_Vulkan_GetInstanceExtensions failed: %s", SDL_GetError());

    std::vector<const char*> extNames(count);
    if (!SDL_Vulkan_GetInstanceExtensions(window, &count, extNames.data()))
        throw Exception("SDL_Vulkan_GetInstanceExtensions failed: %s", SDL_GetError());

    createInstanceAndDevice(extNames, nativeWindow, &surface);

    uploadPool = device.createCommandPool();

    int pw = 0, ph = 0;
    SDL_Vulkan_GetDrawableSize(window, &pw, &ph);
    int lw = 0, lh = 0;
    SDL_GetWindowSize(window, &lw, &lh);
    setViewportSize(lw, lh, pw, ph);

    {
        StartupStage stage("  vulkan: swapchain + solid pipelines");
        createSwapchainAndPipeline();
        eve::recordLogEvent("info", "gfx: swapchain + solid pipelines created");
    }
    {
        StartupStage stage("  vulkan: textured/lit2d pipelines");
        createTexturedPipeline();
    }
    {
        StartupStage stage("  vulkan: mesh3d pipeline");
        createMesh3DPipeline();
    }
    {
        StartupStage stage("  vulkan: clustered pipeline");
        createMesh3DClusteredPipeline();
    }
    {
        StartupStage stage("  vulkan: voxel pipeline");
        createVoxelRectPipeline();
    }
    initialized = true;
    {
        StartupStage stage("  vulkan: shadow resources (CSM atlas + pipelines)");
        createShadowResources();
    }
    {
        StartupStage  stage("  vulkan: white texture");
        const uint8_t whitePixel[4] = {255, 255, 255, 255};
        whiteTexture                = newTexture(1, 1, whitePixel);
        const std::vector<uint8_t> cubePx(6 * 4, 255);
        defaultBindlessCube = newCubemap(1, cubePx.data());
    }
    {
        StartupStage stage("  vulkan: gpu-driven bindless set + pipeline");
        initGpuDrivenResources();
    }
    eve::recordLogEvent("info", "gfx: graphics initialized (window)");
}

void Graphics::onNativeWindowDestroyed() {
    if (!initialized) return;
    if (swapchainPassOpen || sceneColorPassOpen) abortOpen3DFrame();
    // Fire registered window-destroyed callbacks (UI backend tears down its
    // ImGui context here) before the device/surface resources are released.
    for (auto& cb : windowDestroyedCallbacks_) cb.first(cb.second);
    windowDestroyedCallbacks_.clear();
    clearPresentOverlay();

    device->waitIdle();
    destroySwapchainResources();
    swapchain.destroy();
    swapchain = vkb::Swapchain{};
    if (surface) {
        inst.instance.destroySurfaceKHR(surface);
        surface = VK_NULL_HANDLE;
    }
    sdlWindow      = nullptr;
    swapchainDirty = true;
}

void Graphics::destroySwapchainResources() {
    destroyPbrResources();
    presentRecording = {};
    swapchainPass    = {};
    presentModel.destroy();
    presentModel = vkb::Present{};
    destroyGpuDrivenCullResources();
    depthImage = vkb::DepthStencilImage{};
    destroyReadbackResources();
    // Release reused per-frame vertex buffers. Callers hold a device-wide
    // waitIdle before this runs.
    for (auto& fb : frame2dBuffers) releaseFrame2dBuffers(fb);
    frame2dBuffers.clear();
    releaseFrame2dBuffers(offscreenBuffers);
    // Per-frame lit-2D UBOs are keyed to the in-flight slot count; release them
    // here (slot count may change across recreation).
    for (auto& ubo : lighting2dUboSlots) ubo.release();
    lighting2dUboSlots.clear();
    // Descriptor sets cached against the released UBO handles must be dropped;
    // they live in the shared descriptor pool, so only the cache is cleared.
    lit2dSets.clear();
}

uint32_t Graphics::frameSlotCount() const {
    uint32_t n = presentModel.frames_in_flight;
    if (n == 0) n = swapchain.image_count;
    return n ? n : 1u;
}

size_t Graphics::currentFrameSlot() const {
    const uint32_t n    = frameSlotCount();
    size_t         slot = presentRecording ? presentRecording.slot().index : swapchain.current_frame;
    return (n > 0 && slot >= n) ? 0 : slot;
}

vk::CommandBuffer& Graphics::currentPresentCb() {
    if (offscreen3DPassOpen) return offscreen3DCommand();
    if (swapchainPass) return swapchainPass.commandBuffer();
    return presentRecording.commandBuffer();
}

vkb::FrameSlot Graphics::frameToken() const {
    if (offscreen3DCanvas) return vkb::FrameSlot::gpuIdle();
    if (presentRecording) return presentRecording.slot();
    return vkb::FrameSlot::gpuIdle();
}

void Graphics::waitForSharedGpuResources() {
    EV_PROFILE_MODULE("graphics", "GpuResources.WaitAllFrames");
    presentModel.waitForAllFrames();
    waitForOffscreen3DWork();
}

void Graphics::invalidateTextureBindings() {
    for (auto& frame : mesh3dFrameSlots) frame.sets.clear();
    for (auto& frame : mesh3dClusteredFrameSlots) frame.sets.clear();
    for (auto& m : lit2dSets) m.clear();
    offscreenLit2dSets.clear();
    post2Sets.clear();
    voxelRectSets.clear();
}

Graphics::Frame2DBuffers& Graphics::currentFrame2DBuffers() {
    return currentSlot(frame2dBuffers, frameSlotCount(), currentFrameSlot());
}

Graphics::Mesh3dFrameSlots& Graphics::currentMesh3dFrameSlots() {
    if (offscreen3DCanvas) return offscreen3DSlots_[offscreen3DSlot_].meshes;
    return currentSlot(mesh3dFrameSlots, frameSlotCount(), currentFrameSlot());
}

Graphics::Mesh3dClusteredFrameSlots& Graphics::currentMesh3dClusteredFrameSlots() {
    if (offscreen3DCanvas) return offscreen3DSlots_[offscreen3DSlot_].clusteredMeshes;
    return currentSlot(mesh3dClusteredFrameSlots, frameSlotCount(), currentFrameSlot());
}

vkb::GenericBuffer& Graphics::currentLighting2dUbo() {
    auto& ubo = currentSlot(lighting2dUboSlots, frameSlotCount(), currentFrameSlot());
    // allocate() reuses the slot's buffer when it already fits (same usage/
    // memflags, fixed sizeof(Lighting2DUBO)), so this is a no-op after first use.
    ubo.allocate(frameToken(), device, vk::BufferUsageFlagBits::eUniformBuffer, sizeof(Lighting2DUBO),
                 vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);
    return ubo;
}

std::unordered_map<Graphics::LitSetKey, vkb::BoundSet, Graphics::LitSetKeyHash>& Graphics::currentLit2dSets() {
    return currentSlot(lit2dSets, frameSlotCount(), currentFrameSlot());
}

Graphics::ClusteredStorage& Graphics::currentClusteredStorage() {
    if (offscreen3DCanvas) return offscreen3DSlots_[offscreen3DSlot_].clusteredStorage;
    return currentSlot(clusteredStorages, frameSlotCount(), currentFrameSlot());
}

Graphics::VoxelInstanceFrame& Graphics::currentVoxelInstanceFrame() {
    return currentSlot(voxelInstanceFrames, frameSlotCount(), currentFrameSlot());
}

Graphics::ShadowMapSlot& Graphics::currentShadowMap() {
    ASSERT(!shadowMaps.empty());
    return shadowMaps[currentFrameSlot() % shadowMaps.size()];
}

vk::ImageView Graphics::currentShadowArrayView() {
    if (shadowMaps.empty()) return vk::ImageView{};
    return currentShadowMap().image.arrayView();
}

Graphics::GBufferSlot* Graphics::currentGBufferSlot() {
    if (gbufferSlots.empty()) return nullptr;
    return &gbufferSlots[currentFrameSlot() % gbufferSlots.size()];
}

Texture* Graphics::getSceneLinearDepthTexture() {
    if (auto* slot = currentGBufferSlot(); slot && gbufferPending && slot->depthColorTex.gpuHandle)
        return &slot->depthColorTex;
    GBuffer* gbuffer = renderControl_ ? renderControl_->getGBuffer() : nullptr;
    return gbuffer && gbuffer->isValid() ? gbuffer->getDepthTexture() : nullptr;
}

Graphics::DecalSlot* Graphics::currentDecalSlot() {
    if (decalSlots.empty()) return nullptr;
    return &decalSlots[currentFrameSlot() % decalSlots.size()];
}

Graphics::SceneColorSlot* Graphics::currentSceneColorSlot() {
    if (sceneColorSlots.empty()) return nullptr;
    return &sceneColorSlots[currentFrameSlot() % sceneColorSlots.size()];
}

Texture* Graphics::getSceneColorTexture() {
    auto* slot = currentSceneColorSlot();
    if (!slot || !slot->colorTex.gpuHandle) return nullptr;
    return &slot->colorTex;
}

Graphics::UiColorSlot* Graphics::currentUiColorSlot() {
    if (uiColorSlots.empty()) return nullptr;
    return &uiColorSlots[currentFrameSlot() % uiColorSlots.size()];
}

void Graphics::dropPendingOffscreenPasses() {
    shadowPendingMask = 0;
    for (auto& d : shadowCascadeDraws) d.clear();
    gbufferPending = false;
    gbufferPassDraws.clear();
    gbufferInstancedBatches.clear();
    decalPending = false;
    decalPassDraws.clear();
}

bool Graphics::beginSwapchainRenderPass() {
    if (!beginPresentCommandBuffer()) {
        dropPendingOffscreenPasses();
        return false;
    }
    recordDeferredFrameGraph();
    beginSwapchainColorPass();
    return true;
}

void Graphics::beginSwapchainColorPass() {
    std::array<vk::ClearValue, 2> clears{};
    clears[0].color = vk::ClearColorValue(std::array<float, 4>{clearColor.r, clearColor.g, clearColor.b, clearColor.a});
    clears[1].depthStencil = vk::ClearDepthStencilValue{1.0f, 0};
    swapchainPass          = presentRecording.beginRenderPass(renderpass, clears.data(), uint32_t(clears.size()));
}

bool Graphics::rebuildSwapchainIfNeeded() {
    const bool wantRecreate = surfaceNeedsRecreate.load() || swapchainDirty || presentModel.needs_recreate;
    if (!wantRecreate) return true;
    if (!isRenderSurfaceStable()) return false;

    if (surfaceNeedsRecreate.exchange(false)) recreateSurfaceForResume();
    if (presentModel.needs_recreate) {
        presentModel.needs_recreate = false;
        // presentKHR sets needs_recreate on both OUT_OF_DATE and SUBOPTIMAL.
        // After a Cocoa resize MoltenVK often stays SUBOPTIMAL for many presents
        // even when the drawable size already matches the live swapchain; forcing
        // a rebuild every frame then never leaves the first-frame clear path
        // (SpatialAA/offscreen recreate). Rebuild only when the drawable size
        // actually disagrees — true OUT_OF_DATE with a matching size still trips
        // the acquire-failure path in beginPresentCommandBuffer, which forces a
        // recreate.
        auto* window = static_cast<SDL_Window*>(sdlWindow);
        int   pw = 0, ph = 0;
        if (window) SDL_Vulkan_GetDrawableSize(window, &pw, &ph);
        // vkb::Swapchain's bool conversion is explicit; use extent as the live-
        // chain probe (empty/destroyed swapchains keep extent at 0x0).
        const bool sizeMismatch = swapchain.extent.width == 0 || swapchain.extent.height == 0 || pw <= 0 || ph <= 0 ||
                                  uint32_t(pw) != swapchain.extent.width || uint32_t(ph) != swapchain.extent.height;
        if (sizeMismatch) swapchainDirty = true;
    }
    if (swapchainDirty) {
        device->waitIdle();
        createSwapchainAndPipeline();
    }
    return true;
}

bool Graphics::beginPresentCommandBuffer() {
    pollFrameCapture();
    if (!presentRecording && gbufferVisRenderPass && !gpuDrivenResolveWanted()) {
        waitForSharedGpuResources();
        destroyGpuDrivenVisResources();
    }
    for (int attempt = 0; attempt < 3; ++attempt) {
        if (!rebuildSwapchainIfNeeded()) return false;
        {
            EV_PROFILE_MODULE("graphics", "Frame.Acquire");
            const bool newFrame = !presentRecording;
            presentRecording    = presentModel.begin();
            // A slot can recur after empty frames. Its number is not a frame identity.
            if (presentRecording && newFrame) {
                ++presentSequence_;
                deferredGraphRecorded_ = false;
            }
        }
        if (presentRecording) {
            pollFrameCapture();
            readGpuFrameTiming();
            writeGpuTimestampBegin();
            return true;
        }
        // Acquire failed without beginning the CB (see Present::begin). Rebuild once.
        if (presentModel.needs_recreate) {
            presentModel.needs_recreate = false;
            swapchainDirty              = true;
            continue;
        }
        return false;
    }
    return false;
}

bool Graphics::isRenderSurfaceReady() const {
    auto* window = static_cast<SDL_Window*>(sdlWindow);
    if (!window) return false;
    // Mobile background/resume and desktop minimize can report a zero drawable
    // size until the native window settles — skip present rather than touching
    // an invalid swapchain.
    int pw = 0, ph = 0;
    SDL_Vulkan_GetDrawableSize(window, &pw, &ph);
    return pw > 0 && ph > 0;
}

bool Graphics::isRenderSurfaceStable() {
#if defined(EVENGINE_ANDROID) || defined(EVENGINE_IOS)
    auto* window = static_cast<SDL_Window*>(sdlWindow);
    if (!window) return false;
    int pw = 0, ph = 0;
    SDL_Vulkan_GetDrawableSize(window, &pw, &ph);
    if (pw <= 0 || ph <= 0) {
        surfaceStableFrames = 0;
        return false;
    }
    if (pw != pendingSurfaceW || ph != pendingSurfaceH) {
        // Size still changing (mid-rotation / Split View); wait for it to settle.
        pendingSurfaceW     = pw;
        pendingSurfaceH     = ph;
        surfaceStableFrames = 1;
        return false;
    }
    // Require a couple of consecutive identical polls before rebuilding.
    if (surfaceStableFrames < 3) {
        ++surfaceStableFrames;
        return false;
    }
    return true;
#else
    return true;
#endif
}

void Graphics::recreateSurfaceForResume() {
    // Mobile platforms destroy the native window when backgrounded, which
    // invalidates the VkSurfaceKHR. On resume SDL creates a fresh native
    // window, so we must rebuild the surface (and the swapchain that depends on
    // it) before presenting again. Runs on the render thread.
    if (!initialized) return;
    auto* window = static_cast<SDL_Window*>(sdlWindow);
    if (!window) return;

    device->waitIdle();

    // Tear down surface-dependent resources first.
    destroySwapchainResources();
    swapchain.destroy();
    swapchain = vkb::Swapchain{};
    if (surface) {
        inst.instance.destroySurfaceKHR(surface);
        surface = VK_NULL_HANDLE;
    }

    // Create a new surface from the freshly created native window.
    VkSurfaceKHR rawSurface = VK_NULL_HANDLE;
    if (!SDL_Vulkan_CreateSurface(window, static_cast<VkInstance>(inst.instance), &rawSurface))
        throw Exception("resume: SDL_Vulkan_CreateSurface failed: %s", SDL_GetError());
    surface        = rawSurface;
    device.surface = surface;

    // Refresh drawable size (orientation / Split View may have changed).
    int pw = 0, ph = 0, lw = 0, lh = 0;
    SDL_Vulkan_GetDrawableSize(window, &pw, &ph);
    SDL_GetWindowSize(window, &lw, &lh);
    if (pw > 0 && ph > 0) setViewportSize(lw, lh, pw, ph);

    swapchainDirty = true;
}

void Graphics::present() {
    pollFrameCapture();
    if (!initialized) return;
    if (headless_) return;
    if (!isActive()) return;
    if (isCanvasActive()) throw Exception("present: cannot present while a Canvas is active");
    if (!isRenderSurfaceReady()) {
        // Native window is mid-(re)creation / rotation; drop this frame's work
        // instead of touching an invalid swapchain (which crashes the driver).
        if (swapchainPassOpen)
            abortOpen3DFrame();
        else
            clear2DBatches();
        hasPendingClear = false;
        return;
    }
    flushBatch();
    retireStreamTextures();
}

void Graphics::draw(eve::graphics::Graphics*, const glm::mat4&) const {}
void Graphics::draw(Canvas*, const glm::mat4&) const {}

// ---- GPU frame timing ------------------------------------------------------

void Graphics::initGpuTiming() {
    if (const char* setting = std::getenv("EVENGINE_GPU_TIMING"); setting && std::strcmp(setting, "0") == 0) return;
    if (gpuQueryPool_) return;
    try {
        timestampPeriod_ = device.physical_device.properties.limits.timestampPeriod;
        vk::QueryPoolCreateInfo ci;
        ci.queryType    = vk::QueryType::eTimestamp;
        ci.queryCount      = 2 * kAsyncResourceCopies;
        gpuQueryPool_   = device->createQueryPool(ci);
        const auto buffers = device->allocateCommandBuffers(
            vk::CommandBufferAllocateInfo{uploadPool, vk::CommandBufferLevel::ePrimary, kAsyncResourceCopies});
        std::copy(buffers.begin(), buffers.end(), gpuTimingPrefix_.begin());
        gpuTimingPrefixSubmitted_.fill(false);
        gpuTimingReady_ = true;
    } catch (...) {
        gpuTimingReady_ = false;
        if (gpuQueryPool_) device->destroyQueryPool(gpuQueryPool_);
        gpuQueryPool_   = nullptr;
    }
}

void Graphics::writeGpuTimestampBegin() {
    if (!gpuTimingReady_ || !presentRecording) return;
    const uint32_t slot = uint32_t(currentFrameSlot() % kAsyncResourceCopies);
    auto           cb   = gpuTimingPrefix_[slot];
    cb.reset();
    cb.begin(vk::CommandBufferBeginInfo{});
    cb.resetQueryPool(gpuQueryPool_, slot * 2, 2);
    cb.writeTimestamp(vk::PipelineStageFlagBits::eTopOfPipe, gpuQueryPool_, slot * 2);
    cb.end();
    gpuTimingPrefixSubmitted_[slot] = false;
}

void Graphics::submitGpuTimingPrefix() {
    if (!gpuTimingReady_ || !presentRecording) return;
    const uint32_t slot = uint32_t(currentFrameSlot() % kAsyncResourceCopies);
    if (gpuTimingPrefixSubmitted_[slot]) return;
    EV_PROFILE_MODULE("graphics", "GpuTiming.SubmitPrefix");
    vk::SubmitInfo info{};
    info.commandBufferCount = 1;
    info.pCommandBuffers    = &gpuTimingPrefix_[slot];
    const auto result       = device.getQueue(vkb::QueueType::graphics).submit(1, &info, vk::Fence{});
    if (result != vk::Result::eSuccess) throw Exception("GPU timing prefix submission failed");
    gpuTimingPrefixSubmitted_[slot] = true;
}

void Graphics::writeGpuTimestampEnd() {
    if (!gpuTimingReady_ || !presentRecording) return;
    vk::CommandBuffer cb = presentRecording.commandBuffer();
    const uint32_t    first = uint32_t(currentFrameSlot() % kAsyncResourceCopies) * 2;
    cb.writeTimestamp(vk::PipelineStageFlagBits::eBottomOfPipe, gpuQueryPool_, first + 1);
}

void Graphics::readGpuFrameTiming() {
    EV_PROFILE_MODULE("graphics", "GpuTiming.Readback");
    if (!gpuTimingReady_ || !gpuQueryPool_) return;
    // Called after acquiring this frame slot (its prior fence has completed),
    // before resetting its query pair. Never wait for the just-submitted frame
    // or race a different in-flight slot's reset. GPU values are delayed.
    const uint32_t slot = uint32_t(currentFrameSlot() % kAsyncResourceCopies);
    if (!gpuTimingPrefixSubmitted_[slot]) {
        gpuFrameMs_ = 0.f;
        return;
    }
    const uint32_t          first = slot * 2;
    std::array<uint64_t, 4> ts{};
    const auto              result =
        device->getQueryPoolResults(gpuQueryPool_, first, 2, sizeof(ts), ts.data(), 2 * sizeof(uint64_t),
                                    vk::QueryResultFlagBits::e64 | vk::QueryResultFlagBits::eWithAvailability);
    if (result == vk::Result::eSuccess && ts[1] && ts[3] && ts[2] > ts[0])
        gpuFrameMs_ = float(double(ts[2] - ts[0]) * double(timestampPeriod_) / 1'000'000.0);
    else
        gpuFrameMs_ = 0.f;
}

bool Graphics::gpuTimingAvailable() const { return gpuTimingReady_ && gpuFrameMs_ > 0.f; }

float Graphics::gpuFrameMs() const { return gpuFrameMs_; }

}  // namespace eve::graphics::vulkan
