// clang-format off
/* eve-test-policy:
{
  "schema": "evengine.test-policy",
  "version": 1,
  "role": "tests",
  "default": "render-window",
  "module": "graphics",
  "cases": {"performance": ["graphics.clusteredLighting.cpuBuildBenchmark"]}
}
*/
// clang-format on

// Opt-in long-duration GPU resource stability workloads. Short integration
// frame-slot tests do not reproduce reference-count overflow or pool exhaustion.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <glm/glm.hpp>
#include "graphics/ClusteredLight.h"
#include "graphics/Color.h"
#include "graphics/Graphics.h"
#include "graphics/Mesh.h"
#include "window/Window.h"
#include "zeroerr/assert.h"
#include "zeroerr/unittest.h"

namespace test_graphics_lighting_stability {
TEST_CASE("graphics.clusteredLighting.cpuBuildBenchmark") {
    using namespace eve::graphics;
    for (int count : {0, 32, 256}) {
        std::vector<ClusteredLightGpu> lights(size_t(count), ClusteredLightGpu{});
        for (int i = 0; i < count; ++i) {
            lights[size_t(i)].posRadius = {float(i % 8) - 4, float(i % 4) - 2, -5.f, 3.f};
            lights[size_t(i)].color     = glm::vec4(float(i % 7 + 1));
        }
        ClusteredLightingUpload upload;
        std::vector<double>     timings;
        timings.reserve(300);
        for (int frame = -20; frame < 300; ++frame) {
            const auto begin = std::chrono::steady_clock::now();
            buildClusteredLighting(upload, lights, {}, glm::mat4(1), .1f, 100.f, 1920, 1080, 1.f, glm::vec4(0));
            const auto end = std::chrono::steady_clock::now();
            if (frame >= 0) timings.push_back(std::chrono::duration<double, std::micro>(end - begin).count());
        }
        REQUIRE_EQ(upload.lights.size(), size_t(count));
        REQUIRE_EQ(upload.clusterTable.size(), size_t(ClusteredLightConfig::kClusterCount));
        std::sort(timings.begin(), timings.end());
        std::printf("clustered CPU lights=%d frames=300 warmup=20 size=1920x1080 p50_us=%.2f p95_us=%.2f p99_us=%.2f\n",
                    count, timings[150], timings[285], timings[297]);
    }
}

TEST_CASE("graphics.deferredLighting.reusesCompletedFrameResources") {
    auto* window   = eve::window::Window::create();
    auto* graphics = eve::graphics::Graphics::create();
    REQUIRE(window != nullptr);
    REQUIRE(graphics != nullptr);
    struct CloseWindow {
        eve::window::Window* window;
        ~CloseWindow() { window->close(); }
    } cleanup{window};
    eve::window::WindowSettings settings;
    settings.width  = 64;
    settings.height = 48;
    settings.vsync  = 0;
    REQUIRE(window->setWindowSettings(settings));
    if (!graphics->supportsDeferredLighting()) return;

    // Exceeds VMA's mapping reference limit even with three frame slots.
    // Validation also checks that each descriptor is updated only after its
    // previous submission has completed. No readback/idle wait masks overlap.
    for (int frame = 0; frame < 800; ++frame) {
        graphics->beginGBufferPass(64, 48);
        graphics->endGBufferPass();
        graphics->begin3DFrame();
        graphics->setMesh3DViewProj(glm::mat4(1));
        graphics->setMesh3DView(glm::mat4(1));
        graphics->setMesh3DClip(0.1f, 100.f);
        graphics->drawDeferredLighting();
        graphics->present();
    }
}

TEST_CASE("graphics.clusteredLighting.reusesUnchangedStorageBindings") {
    auto* window   = eve::window::Window::create();
    auto* graphics = eve::graphics::Graphics::create();
    REQUIRE(window != nullptr);
    REQUIRE(graphics != nullptr);
    struct CloseWindow {
        eve::window::Window* window;
        ~CloseWindow() { window->close(); }
    } cleanup{window};
    eve::window::WindowSettings settings;
    settings.width  = 64;
    settings.height = 48;
    settings.vsync  = 0;
    REQUIRE(window->setWindowSettings(settings));
    auto* mesh = graphics->newMeshSphere(8, 4);
    REQUIRE(mesh != nullptr);
    eve::graphics::ClusteredLightingUpload lighting;
    eve::graphics::buildClusteredLighting(lighting, {}, {}, glm::mat4(1), 0.1f, 100.f, 64, 48, 1.f, glm::vec4(0.2f));
    // Re-uploading stable lighting must not allocate a fresh descriptor set
    // each frame and exhaust the shared descriptor pool.
    for (int frame = 0; frame < 1000; ++frame) {
        graphics->begin3DFrame();
        graphics->setMesh3DViewProj(glm::mat4(1));
        graphics->setMesh3DClusteredLighting(lighting);
        graphics->drawMesh(mesh, glm::mat4(1), nullptr, eve::graphics::Color(1.f, 1.f, 1.f, 1.f));
        graphics->present();
    }
}
}  // namespace test_graphics_lighting_stability

#ifndef EVENGINE_WEBGPU
#include <glm/gtc/matrix_transform.hpp>
#include "graphics/Canvas.h"
#include "graphics/ClipSpace.h"
#include "graphics/vulkan/Graphics.h"

namespace test_graphics_offscreen_benchmark {
TEST_CASE("graphics.offscreenQueue.waitPolicyBenchmark") {
    using namespace eve::graphics;
    auto*                       window   = eve::window::Window::create();
    auto*                       graphics = Graphics::create();
    eve::window::WindowSettings settings;
    settings.width  = 64;
    settings.height = 64;
    settings.vsync  = 0;
    REQUIRE(window->setWindowSettings(settings));
    struct Close {
        eve::window::Window* window;
        ~Close() { window->close(); }
    } close{window};
    auto* backend = dynamic_cast<vulkan::Graphics*>(graphics);
    REQUIRE(backend != nullptr);
    auto*      mesh = graphics->newMeshCube(2.f);
    const auto view = glm::lookAtRH(glm::vec3(0, 0, 5), glm::vec3(0), glm::vec3(0, 1, 0));
    graphics->setMesh3DView(view);
    graphics->setMesh3DCameraPos({0, 0, 5});
    graphics->setMesh3DClip(.1f, 100.f);
    graphics->setMesh3DLight({0, 0, -1}, {1, 1, 1});
    for (const auto size : {glm::ivec2(1920, 1080), glm::ivec2(2560, 1440)}) {
        Canvas* targets[]{graphics->newCanvas(size.x, size.y), graphics->newCanvas(size.x, size.y),
                          graphics->newCanvas(size.x, size.y)};
        graphics->setMesh3DViewProj(perspectiveVulkanRH_ZO(1.f, float(size.x) / float(size.y), .1f, 100.f) * view);
        // Identical queue workload, toggling only an explicit queue drain after
        // each face to reproduce the old serialized submission policy.
        for (int trial = 0; trial < 3; ++trial)
            for (bool serialized : {true, false}) {
                backend->getDevice()->waitIdle();
                (void)graphics->getLastOffscreen3DGpuDurationMs();
                std::vector<double> times;
                times.reserve(120);
                uint64_t waits = 0;
                double   gpuMs = 0;
                for (int frame = -12; frame < 120; ++frame) {
                    const auto before = graphics->getOffscreenWorkStats();
                    const auto begin  = std::chrono::steady_clock::now();
                    for (int face = 0; face < 3; ++face) {
                        graphics->begin3DFrameToCanvas(targets[face]);
                        graphics->drawMesh(mesh, glm::mat4(1), nullptr, Color(1, 1, 1, 1));
                        graphics->end3DFrameToCanvas();
                        if (serialized) backend->getDevice()->waitIdle();
                    }
                    const auto  end       = std::chrono::steady_clock::now();
                    const float completed = graphics->getLastOffscreen3DGpuDurationMs();
                    if (frame >= 0) {
                        times.push_back(std::chrono::duration<double, std::milli>(end - begin).count());
                        waits += graphics->getOffscreenWorkStats().cpuWaits - before.cpuWaits;
                        gpuMs += completed;
                    }
                }
                backend->getDevice()->waitIdle();
                gpuMs += graphics->getLastOffscreen3DGpuDurationMs();
                std::sort(times.begin(), times.end());
                std::printf(
                    "offscreen policy=%s size=%dx%d trial=%d frames=120 warmup=12 faces=3 vsync=0 "
                    "cpu_p50_ms=%.3f cpu_p95_ms=%.3f cpu_p99_ms=%.3f gpu_sum_ms=%.3f "
                    "slot_waits=%llu explicit_drains=%d\n",
                    serialized ? "serialized" : "queued", size.x, size.y, trial, times[60], times[114], times[118],
                    gpuMs, static_cast<unsigned long long>(waits), serialized ? 360 : 0);
                REQUIRE_EQ(times.size(), size_t(120));
            }
    }
}
}  // namespace test_graphics_offscreen_benchmark
#endif

#include "common/Capability.h"
#include "common/GpuTimer.h"
#include "graphics/AntiAliasing.h"
#include "graphics/Light.h"
#include "graphics/RenderControl.h"
#include "graphics/RenderSystem3D.h"

namespace test_render_frame_baseline {
TEST_CASE("graphics.rendering.fixedMotionFrameBaseline") {
    using namespace eve::graphics;
    auto*                       window = eve::window::Window::create();
    auto*                       gfx    = Graphics::create();
    eve::window::WindowSettings settings;
    settings.width  = 1920;
    settings.height = 1080;
    settings.vsync  = 0;
    REQUIRE(window->setWindowSettings(settings));
    struct Close {
        eve::window::Window* window;
        ~Close() { window->close(); }
    } close{window};
    auto* timer  = eve::cap::query<eve::service::IGpuTimer>();
    auto* camera = Camera3D::createCamera();
    camera->setEye(0, 2.5f, 7);
    camera->setTarget(0, 0, 0);
    camera->setAmbient(.15f, .15f, .15f);
    camera->setAutoExposure(false);
    camera->setBloom(0);
    auto*                        mesh = gfx->newMeshCube(1);
    std::array<Renderable3D*, 3> moving{};
    for (int i = 0; i < 3; ++i) {
        moving[size_t(i)] = Renderable3D::create();
        moving[size_t(i)]->setMesh(mesh);
        moving[size_t(i)]->setPosition(float(i - 1) * 1.8f, 0, 0);
        moving[size_t(i)]->setScale(.8f, 1.8f, .4f);
        moving[size_t(i)]->setTint(.65f, .75f, .9f);
    }
    auto* floor = Renderable3D::create();
    floor->setMesh(mesh);
    floor->setScale(12, .1f, 12);
    floor->setPosition(0, -1, 0);
    floor->setTint(.3f, .3f, .3f);
    for (int i = 0; i < 32; ++i) {
        auto* light = Light3D::createLight("point");
        light->setPosition(float(i % 8) - 3.5f, 1, float(i / 8) - 1.5f);
        light->setRadius(3);
        light->setColor(i % 2 ? .15f : 1.f, .3f, i % 2 ? 1.f : .15f, .6f);
    }
    auto* control = gfx->getRenderControl();
    REQUIRE(control->setLightingMode("forwardPlus").ok());
    for (const char* feature : {"shadow", "ao", "gi", "ssr", "rtgi", "reflectionChain"}) control->disable(feature);
    control->enable("taa");
    control->enable("gbuffer");
    control->compile();
    gfx->setBackgroundColor(Color(.025f, .035f, .05f, 1));
    const auto draw = [&](int frame) {
        for (int i = 0; i < 3; ++i) moving[size_t(i)]->setRotation(float(frame) * .6f + float(i) * 20.f, 0, 0);
        gfx->clearScreen();
        RenderSystem3D::render(*gfx);
        gfx->present();
    };
    for (const auto size : {glm::ivec2(1920, 1080), glm::ivec2(2560, 1440)}) {
        settings.width  = uint16_t(size.x);
        settings.height = uint16_t(size.y);
        REQUIRE(window->setWindowSettings(settings));
        for (int trial = 0; trial < 3; ++trial) {
            gfx->pipelineAntiAliasing()->invalidateTemporalHistory();
            std::vector<double> cpu, gpu;
            cpu.reserve(180);
            gpu.reserve(180);
            for (int frame = -20; frame < 180; ++frame) {
                const auto start = std::chrono::steady_clock::now();
                draw(frame + 20);
                const auto end = std::chrono::steady_clock::now();
                if (frame >= 0) {
                    cpu.push_back(std::chrono::duration<double, std::milli>(end - start).count());
                    if (timer && timer->gpuTimingAvailable()) gpu.push_back(timer->gpuFrameMs());
                }
            }
            std::sort(cpu.begin(), cpu.end());
            std::sort(gpu.begin(), gpu.end());
            std::printf(
                "frame baseline size=%dx%d trial=%d frames=180 warmup=20 dt=1/60 lights=32 "
                "preset=taa-forward-plus vsync=0 cpu_p50_ms=%.3f cpu_p95_ms=%.3f cpu_p99_ms=%.3f gpu_samples=%zu",
                size.x, size.y, trial, cpu[90], cpu[171], cpu[178], gpu.size());
            if (!gpu.empty())
                std::printf(" gpu_p50_ms=%.3f gpu_p95_ms=%.3f gpu_p99_ms=%.3f", gpu[gpu.size() / 2],
                            gpu[gpu.size() * 95 / 100], gpu[gpu.size() * 99 / 100]);
            std::printf("\n");
            REQUIRE_EQ(cpu.size(), size_t(180));
        }
    }
    // Engine-owned captures are outside every performance interval.
    settings.width  = 1920;
    settings.height = 1080;
    REQUIRE(window->setWindowSettings(settings));
    gfx->setScreenReadbackEnabled(true);
    gfx->pipelineAntiAliasing()->invalidateTemporalHistory();
    for (int frame = 0; frame < 28; ++frame) {
        draw(frame);
        if (frame >= 20) REQUIRE(gfx->saveFramePng("build/render-evidence/temporal-" + std::to_string(frame) + ".png"));
    }
}
}  // namespace test_render_frame_baseline
