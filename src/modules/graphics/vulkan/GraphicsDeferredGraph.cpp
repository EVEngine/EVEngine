// Deferred shadow/G-buffer graph ownership and recording.
#include <algorithm>
#include <array>
#include <cstring>
#include <memory>
#include <string>
#include "common/Profile.h"
#include "graphics/RenderControl.h"
#include "graphics/vulkan/FrameGraphJobs.h"
#include "graphics/vulkan/Graphics.h"
#include "graphics/vulkan/GraphicsInternal.h"
#include "thread/Thread.h"

namespace eve::graphics::vulkan {

void Graphics::resetDeferredFrameGraphs() {
    // Graph command pools/framebuffers borrow these targets. Retire every
    // submitted slot before destroying graphs, then destroy target images.
    if (device.instance) device->waitIdle();
    for (auto &slot : deferredFrameGraphs_)
        for (auto &graph : slot) graph.reset();
    deferredRecordingState_    = {};
    deferredGraphRecorded_     = false;
    deferredGraphRecordedSlot_ = 0;
}

vkb::FrameGraph *Graphics::currentDeferredFrameGraph() {
    const size_t variant = shadowPendingMask != 0 ? 1u : 0u;
    return deferredFrameGraphs_[currentFrameSlot() % deferredFrameGraphs_.size()][variant].get();
}

void Graphics::buildDeferredFrameGraphs() {
    // Cache both shadow-update and G-buffer-only plans per in-flight slot.
    // Build a variant lazily, once, rather than rebuilding on light toggles.
    // Shadow resources are initialized into sampled layout at creation; frames
    // without pending updates need neither clear passes nor layout transitions.
    // The engine keeps image ownership so
    // renderEntityIdMask / readGBufferToImageData and the postFX wrappers are
    // unaffected. Each graph is only used on its slot's frames, so its command
    // buffer is reused two frames later — by then the present slot fence
    // guarantees the previous graph submit completed (same queue, submitted
    // before the present command buffer).
    const vk::Format depthFmt     = vk::Format::eD32Sfloat;
    const vk::Format colorFmt     = pickGBufferColorFormat(device);
    const uint32_t   mapSize      = uint32_t(
        allocatedShadowMapSize > 0 ? allocatedShadowMapSize : ShadowSchemeSettings::current().resolvedAtlasMapSize());
    const uint32_t   shadowLayers = uint32_t(ShadowConfig::kTotalLayers);
    const uint32_t   w            = gbufferWidth > 0 ? uint32_t(gbufferWidth) : 1u;
    const uint32_t   h            = gbufferHeight > 0 ? uint32_t(gbufferHeight) : 1u;
    const size_t     variant      = shadowPendingMask != 0 ? 1u : 0u;

    for (size_t i = 0; i < deferredFrameGraphs_.size(); ++i) {
        auto graph = std::make_unique<vkb::FrameGraph>(&device, 1);

        vkb::TextureDesc shadowDesc;
        shadowDesc.format      = depthFmt;
        shadowDesc.extent      = vk::Extent3D{mapSize, mapSize, 1};
        shadowDesc.arrayLayers = shadowLayers;
        shadowDesc.aspect      = vk::ImageAspectFlagBits::eDepth;
        shadowDesc.usage       = vk::ImageUsageFlagBits::eSampled | vk::ImageUsageFlagBits::eDepthStencilAttachment;
        // Shadow descriptors sample the depth array in SHADER_READ_ONLY, matching
        // the legacy shadow pass and the layout of every imported cascade.
        shadowDesc.afterLayout = vk::ImageLayout::eShaderReadOnlyOptimal;
        vk::ClearValue shadowClear{};
        shadowClear.depthStencil  = vk::ClearDepthStencilValue{1.0f, 0};
        const bool haveShadowSlot = i < shadowMaps.size() && shadowMaps[i].image.layerCount() >= shadowLayers;
        if (haveShadowSlot && variant != 0) {
            const vk::Image shadowImage = shadowMaps[i].image.image();
            for (uint32_t c = 0; c < shadowLayers; ++c) {
                auto shadowH = graph->importTexture("shadowCascade" + std::to_string(c), shadowImage,
                                                    shadowMaps[i].image.layerView(c), shadowDesc);
                graph->addPass("shadow" + std::to_string(c))
                    .depthAttachment(shadowH, vkb::AttachmentOp::clear(shadowClear))
                    .record([this, c](vkb::FrameGraphPassContext &ctx) { recordShadowCascadePass(ctx, int(c)); });
            }
        }

        if (i < gbufferSlots.size() && gbufferWidth > 0 && gbufferHeight > 0) {
            auto            &slot = gbufferSlots[i];
            vkb::TextureDesc colorDesc;
            colorDesc.format = colorFmt;
            colorDesc.extent = vk::Extent3D{w, h, 1};
            colorDesc.usage  = vk::ImageUsageFlagBits::eSampled | vk::ImageUsageFlagBits::eColorAttachment |
                              vk::ImageUsageFlagBits::eTransferSrc;
            colorDesc.afterLayout = vk::ImageLayout::eShaderReadOnlyOptimal;
            auto normalH = graph->importTexture("gbNormal", slot.normal.image(), slot.normal.imageView(), colorDesc);
            auto motionDesc   = colorDesc;
            motionDesc.format = vk::Format::eR16G16B16A16Sfloat;
            auto depthColorH =
                graph->importTexture("gbDepthColor", slot.depthColor.image(), slot.depthColor.imageView(), motionDesc);
            auto albedoH = graph->importTexture("gbAlbedo", slot.albedo.image(), slot.albedo.imageView(), colorDesc);
            auto pbrParamsH =
                graph->importTexture("gbPbrParams", slot.pbrParams.image(), slot.pbrParams.imageView(), colorDesc);
            colorDesc.format = vk::Format::eR16G16B16A16Sfloat;
            auto emissiveH =
                graph->importTexture("gbEmissive", slot.emissive.image(), slot.emissive.imageView(), colorDesc);

            vkb::TextureDesc depthDesc;
            depthDesc.format      = depthFmt;
            depthDesc.extent      = vk::Extent3D{w, h, 1};
            depthDesc.aspect      = vk::ImageAspectFlagBits::eDepth;
            depthDesc.usage       = vk::ImageUsageFlagBits::eSampled | vk::ImageUsageFlagBits::eDepthStencilAttachment;
            depthDesc.afterLayout = vk::ImageLayout::eShaderReadOnlyOptimal;
            auto depthH = graph->importTexture("gbHwDepth", slot.depth.image(), slot.depth.imageView(), depthDesc);

            std::array<vk::ClearValue, 6> clears{};
            clears[0].color        = vk::ClearColorValue(std::array<float, 4>{0, 0, 0, 0});
            clears[1].color        = vk::ClearColorValue(std::array<float, 4>{1, 0, 0, 0});
            clears[2].color        = vk::ClearColorValue(std::array<float, 4>{0, 0, 0, 0});
            clears[3].color        = vk::ClearColorValue(std::array<float, 4>{0, 1, 1, 1});
            clears[4].color        = vk::ClearColorValue(std::array<float, 4>{0, 0, 0, 0});
            clears[5].depthStencil = vk::ClearDepthStencilValue{1.0f, 0};
            graph->addPass("gbuffer")
                .colorAttachment(normalH, vkb::AttachmentOp::clear(clears[0]))
                .colorAttachment(depthColorH, vkb::AttachmentOp::clear(clears[1]))
                .colorAttachment(albedoH, vkb::AttachmentOp::clear(clears[2]))
                .colorAttachment(pbrParamsH, vkb::AttachmentOp::clear(clears[3]))
                .colorAttachment(emissiveH, vkb::AttachmentOp::clear(clears[4]))
                .depthAttachment(depthH, vkb::AttachmentOp::clear(clears[5]))
                .record([this](vkb::FrameGraphPassContext& ctx) { recordGBufferPassDraws(ctx); });
        }
        graph->compile();
        deferredFrameGraphs_[i][variant] = std::move(graph);
    }
}

void Graphics::recordShadowCascadePass(vkb::FrameGraphPassContext &ctx, int cascade) {
    // Runs inside the FrameGraph's "shadow<cascade>" render-pass instance
    // (already begun with a depth clear); only draw commands go here. The pass
    // may be recorded on a JobSystem worker, so everything below must be
    // read-only: shadowCascadeDraws was captured by endShadowPass on the main
    // thread before the graph records.
    auto &cb = ctx.commandBuffer();
    // Adaptive CSM: each cascade may occupy only a top-left viewport of the
    // shared depth-array layer. Local spot layers keep the full atlas extent.
    uint32_t size = uint32_t(allocatedShadowMapSize > 0 ? allocatedShadowMapSize
                                                        : ShadowSchemeSettings::current().resolvedAtlasMapSize());
    if (cascade >= 0 && cascade < ShadowConfig::kCascades && mesh3dShadows.active) {
        size = uint32_t(std::max(1, mesh3dShadows.cascadeMapSizes[cascade]));
    }
    recordShadowCascadeDraws(cb, cascade, size);
}

void Graphics::recordShadowCascadeDraws(vk::CommandBuffer cb, int cascade, uint32_t size) {
    setViewportAndScissor(cb, size, size);
    const auto temporalSet  = currentGBufferSlot()->temporalSet;
    const auto bindTemporal = [&](vk::PipelineLayout layout) {
        cb.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, layout, 1, 1, &temporalSet, 0, nullptr);
    };
    vk::Pipeline boundPipeline{};
    for (const auto &d : shadowCascadeDraws[cascade]) {
        if (!d.mesh || !d.mesh->gpuHandle) continue;
        const bool   wantAlpha = d.alphaTest && shadowAlphaPipeline;
        const bool   skinned   = d.skinSet && d.mesh->hasGpuSkinning();
        vk::Pipeline wanted{};
        if (skinned) {
            wanted = wantAlpha ? (d.doubleSided ? shadowSkinAlphaPipeline : shadowSkinAlphaSingleSidedPipeline)
                               : (d.doubleSided ? shadowSkinPipeline : shadowSkinSingleSidedPipeline);
        } else {
            wanted = wantAlpha ? (d.doubleSided ? shadowAlphaPipeline : shadowAlphaSingleSidedPipeline)
                               : (d.doubleSided ? shadowPipeline : shadowSingleSidedPipeline);
        }
        if (wanted != boundPipeline) {
            cb.bindPipeline(vk::PipelineBindPoint::eGraphics, wanted);
            boundPipeline = wanted;
        }
        auto *gpuMesh = static_cast<GpuMesh *>(d.mesh->gpuHandle);
        if (skinned) {
            cb.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, skinPassPipelineLayout, 0, 1, &d.skinSet, 1,
                                  &d.skinUboOffset);
        } else if (wantAlpha) {
            Texture *alb = d.albedo ? d.albedo : whiteTexture;
            if (alb && alb->gpuHandle && texSetLayout) {
                auto *gpuTex = static_cast<GpuTexture *>(alb->gpuHandle);
                cb.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, shadowAlphaPipelineLayout, 0, 1,
                                      gpuTex->descriptorSet.ptr(), 0, nullptr);
            }
        }
        if (!skinned) {
            if (wantAlpha) {
                ShadowAlphaPush push{d.mvp, d.lodFade};
                cb.pushConstants(shadowAlphaPipelineLayout,
                                 vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment,
                                 0, sizeof(push), &push);
            } else {
                cb.pushConstants(shadowPipelineLayout, vk::ShaderStageFlagBits::eVertex,
                                 0, sizeof(glm::mat4), &d.mvp);
            }
        }
        bindTemporal(skinned ? skinPassPipelineLayout : gbufferPipelineLayout);
        drawIndexedMesh(cb, *gpuMesh);
    }
}

void Graphics::recordGBufferPassDraws(vkb::FrameGraphPassContext &ctx) {
    EV_PROFILE_MODULE("graphics", "GBuffer.RecordDraws");
    // Runs inside the FrameGraph's "gbuffer" render-pass instance (already
    // begun with the planned clear values); only draw commands go here. The
    // pass may be recorded on a JobSystem worker, so everything below must be
    // read-only: gbufferPassDraws was captured on the main thread.
    auto              &cb     = ctx.commandBuffer();
    const vk::Extent2D extent = ctx.extent();
    const uint32_t     w      = extent.width ? extent.width : uint32_t(gbufferWidth);
    const uint32_t     h      = extent.height ? extent.height : uint32_t(gbufferHeight);
    setViewportAndScissor(cb, w, h);
    const auto temporalSet  = currentGBufferSlot()->temporalSet;
    const auto bindTemporal = [&](vk::PipelineLayout layout) {
        cb.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, layout, 1, 1, &temporalSet, 0, nullptr);
    };
    vk::Pipeline boundPipeline{};
    size_t       batchIndex = 0;
    for (size_t drawIndex = 0; drawIndex < gbufferPassDraws.size();) {
        const auto& d = gbufferPassDraws[drawIndex];
        if (batchIndex < gbufferInstancedBatches.size() && gbufferInstancedBatches[batchIndex].first == drawIndex) {
            const auto& batch   = gbufferInstancedBatches[batchIndex++];
            auto*       gpuMesh = static_cast<GpuMesh*>(d.mesh->gpuHandle);
            if (gbufferInstancedPipeline != boundPipeline) {
                cb.bindPipeline(vk::PipelineBindPoint::eGraphics, gbufferInstancedPipeline);
                boundPipeline = gbufferInstancedPipeline;
            }
            Texture* alb    = d.albedo ? d.albedo : whiteTexture;
            auto*    gpuTex = static_cast<GpuTexture*>(alb->gpuHandle);
            cb.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, gbufferPipelineLayout, 0, 1,
                                  gpuTex->descriptorSet.ptr(), 0, nullptr);
            bindTemporal(gbufferPipelineLayout);
            cb.bindVertexBuffers(1, 1, &batch.buffer, &batch.offset);
            drawIndexedMesh(cb, *gpuMesh, batch.count);
            drawIndex += batch.count;
            continue;
        }
        ++drawIndex;
        if (!d.mesh || !d.mesh->gpuHandle) continue;
        if (d.pbrPipeline) {
            cb.bindPipeline(vk::PipelineBindPoint::eGraphics, d.pbrPipeline);
            boundPipeline = d.pbrPipeline;
            cb.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, d.pbrLayout, 0, 1, &d.pbrSet, 0, nullptr);
            bindTemporal(d.pbrLayout);
            std::array<vk::Buffer, 11> uvBuffers;
            uvBuffers.fill(d.pbrUv);
            cb.bindVertexBuffers(1, uvBuffers, d.pbrUvOffsets);
            drawIndexedMesh(cb, *static_cast<GpuMesh *>(d.mesh->gpuHandle));
            continue;
        }
        const bool   wantAlpha = d.alphaTest && gbufferAlphaPipeline;
        const bool   skinned   = d.skinSet && d.mesh->hasGpuSkinning();
        vk::Pipeline wanted    = skinned ? (wantAlpha ? gbufferSkinAlphaPipeline : gbufferSkinPipeline)
                                         : (wantAlpha ? gbufferAlphaPipeline : gbufferPipeline);
        if (wanted != boundPipeline) {
            cb.bindPipeline(vk::PipelineBindPoint::eGraphics, wanted);
            boundPipeline = wanted;
        }
        auto    *gpuMesh = static_cast<GpuMesh *>(d.mesh->gpuHandle);
        Texture *alb     = d.albedo ? d.albedo : whiteTexture;
        if (skinned) {
            cb.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, skinPassPipelineLayout, 0, 1, &d.skinSet, 1,
                                  &d.skinUboOffset);
        } else if (alb && alb->gpuHandle && texSetLayout) {
            auto *gpuTex = static_cast<GpuTexture *>(alb->gpuHandle);
            cb.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, gbufferPipelineLayout, 0, 1,
                                  gpuTex->descriptorSet.ptr(), 0, nullptr);
        }
        bindTemporal(skinned ? skinPassPipelineLayout : gbufferPipelineLayout);
        if (!skinned)
            cb.pushConstants(gbufferPipelineLayout,
                             vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment, 0,
                             sizeof(GBufferPush), &d.push);
        drawIndexedMesh(cb, *gpuMesh);
    }
}

void Graphics::prepareGBufferInstanceBatches() {
    EV_PROFILE_MODULE("graphics", "GBuffer.PrepareInstances");
    gbufferInstancedBatches.clear();
    if (!gbufferPending || !gbufferInstancedPipeline || gbufferSlots.empty()) return;
    size_t total = 0;
    for (size_t i = 0; i < gbufferPassDraws.size();) {
        const auto& first = gbufferPassDraws[i];
        if (!first.mesh || !first.mesh->gpuHandle || first.mesh->hasGpuSkinning() || first.alphaTest || first.skinSet ||
            first.pbrPipeline) {
            ++i;
            continue;
        }
        size_t end = i + 1;
        while (end < gbufferPassDraws.size()) {
            const auto& next = gbufferPassDraws[end];
            if (next.mesh != first.mesh || next.albedo != first.albedo || next.alphaTest || next.skinSet ||
                next.pbrPipeline)
                break;
            ++end;
        }
        if (end - i >= 128) {
            gbufferInstancedBatches.push_back({i, uint32_t(end - i), {}, vk::DeviceSize(total * sizeof(GBufferPush))});
            total += end - i;
        }
        i = end;
    }
    if (total == 0) return;
    auto& slot = *currentGBufferSlot();
    if (slot.instanceCapacity < total) {
        const size_t capacity = std::max(total, slot.instanceCapacity * 2);
        slot.instanceBuffer =
            vkb::GenericBuffer(device, vk::BufferUsageFlagBits::eVertexBuffer, capacity * sizeof(GBufferPush),
                               vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);
        slot.instanceCapacity = capacity;
    }
    auto*  mapped = static_cast<GBufferPush*>(slot.instanceBuffer.map());
    size_t cursor = 0;
    for (auto& batch : gbufferInstancedBatches) {
        batch.buffer = slot.instanceBuffer.buffer;
        batch.offset = vk::DeviceSize(cursor * sizeof(GBufferPush));
        for (uint32_t j = 0; j < batch.count; ++j) mapped[cursor++] = gbufferPassDraws[batch.first + j].push;
    }
    slot.instanceBuffer.unmap();
}

void Graphics::recordDeferredFrameGraph() {
    // Voxel / script begin3DFrame paths never fill G-buffer or CSM. Submitting
    // the empty four-pass graph every frame still waits on the JobSystem and
    // can hitch the orbit camera (MAILBOX then shows a newer pose, then an
    // older in-flight image — a short reverse jump).
    if (!gbufferPending && shadowPendingMask == 0) {
        dropPendingOffscreenPasses();
        return;
    }
    const size_t slot = currentFrameSlot();
    if (deferredGraphRecorded_ && deferredGraphRecordedSlot_ == slot) {
        // render3D can be called several times per script frame (e.g. the
        // render tests call it 3x before present). The deferred graph's command
        // buffers must only be recorded once per slot per frame — re-recording
        // them while the previous submit is still in flight would reset
        // in-use command buffers (UB, GPU hang).
        return;
    }
    auto *graph = currentDeferredFrameGraph();
    if (!graph && (!shadowMaps.empty() || !gbufferSlots.empty())) {
        // Shadows can be enabled without a G-buffer pass (or vice versa); build
        // the deferred graphs on demand from whatever targets exist today.
        buildDeferredFrameGraphs();
        graph = currentDeferredFrameGraph();
    }
    if (!graph || !gbufferPipeline || !gbufferRenderPass || !shadowPipeline) {
        dropPendingOffscreenPasses();
        return;
    }
    // Acquisition can rebuild the swapchain and change the slot after
    // endGBufferPass published its targets. Consumers must sample the slot
    // this graph actually writes, including the first frame after a resize.
    if (gbufferPending && renderControl_) {
        auto *targets = currentGBufferSlot();
        renderControl_->getGBuffer()->setTargets(gbufferWidth, gbufferHeight, &targets->depthColorTex,
                                                 &targets->normalTex, &targets->albedoTex, &targets->depthTex,
                                                 &targets->pbrParamsTex, &targets->emissiveTex);
    }
    if (auto* targets = currentGBufferSlot()) {
        auto& surfaces = targets->temporalRecords;
        surfaces.clear();
        surfaces.reserve(gbufferPassDraws.size() + 1);
        surfaces.emplace_back();
        for (const auto& draw : gbufferPassDraws) surfaces.push_back(draw.temporal);
        uploadTemporalSurfaces(*targets, surfaces, gbufferTemporalPalettes);
    }
    prepareGBufferInstanceBatches();
    // Record the selected deferred plan (G-buffer, plus shadow layers only
    // when updates are pending) with the JobSystem executor, then submit on the
    // graphics queue before the swapchain pass begins. Layout transitions and
    // the render-pass instances are planned by the FrameGraph. Same-queue
    // submission order plus the present slot fence (waited in Present::begin)
    // keep this slot's graph command buffers safe to reuse two frames later.
    auto *jobs = thread::Thread::create()->getJobSystem();
    jobs->beginFrame();  // idempotent wait; recycles the per-frame arena
    // Re-plan every frame (cheap; device objects are cached) so the graph is
    // in the compiled phase for this record cycle — vkb::FrameGraph enforces
    // build -> compile -> record -> submit and record() exactly once per
    // compile.
    {
        EV_PROFILE_MODULE("graphics", "DeferredGraph.Compile");
        graph->compile();
    }
    // Parallel executor: each pass owns a dedicated command pool (one pool per
    // frame slot per pass), so the workers never share a pool while recording
    // concurrently — the Vulkan external-synchronization rule for command
    // pools is satisfied structurally.
    {
        EV_PROFILE_MODULE("graphics", "DeferredGraph.RecordAndJoin");
        recordFrameGraphWithJobSystem(*graph, jobs, deferredRecordingState_);
    }
    {
        EV_PROFILE_MODULE("graphics", "DeferredGraph.Submit");
        submitGpuTimingPrefix();
        graph->submit();
    }
    // Match shadowDesc.afterLayout: descriptors must describe the layout the
    // graph actually submitted, including clear-only shadow passes.
    if (!shadowMaps.empty()) currentShadowMap().image.setCurrentLayout(vk::ImageLayout::eShaderReadOnlyOptimal);
    jobs->endFrame();
    for (auto &d : shadowCascadeDraws) d.clear();
    gbufferPassDraws.clear();
    gbufferInstancedBatches.clear();
    shadowPendingMask          = 0;
    gbufferPending             = false;
    deferredGraphRecorded_     = true;
    deferredGraphRecordedSlot_ = slot;
}

}  // namespace eve::graphics::vulkan
