// clang-format off
/* eve-test-policy:
{
  "schema": "evengine.test-policy",
  "version": 1,
  "role": "tests",
  "default": "render-window",
  "module": "graphics"
}
*/
// clang-format on

#include <limits>
#include <simplesquirrel/simplesquirrel.hpp>
#include "GraphicsParitySupport.h"
#include "VegetationRuntimeTestFactory.h"
#include "common/Module.h"
#include "graphics/Canvas.h"
#include "graphics/Graphics.h"
#include "graphics/Mesh.h"
#include "graphics/PbrSurface.h"
#include "graphics/RenderControl.h"
#include "graphics/Texture.h"
#include "graphics/VegetationField.h"
#include "graphics/VegetationFieldGpu.h"
#include "graphics/VegetationMotion.h"
#include "graphics/VegetationRuntime.h"
#include "image/ImageData.h"
#include "window/Window.h"
#include "zeroerr/assert.h"
#include "zeroerr/unittest.h"
using namespace eve::graphics;
TEST_CASE("graphics.vegetation.runtime.gpuReuseAndFailedPublication") {
    auto* gfx = Graphics::create();
    gfx->initHeadless(32, 32);
    VegetationTestFactory factory(*gfx);
    VegetationRuntime     runtime;
    REQUIRE(runtime.configure({0, .5f, 0}, {2, 2, 2}, 16, 16).ok());
    PbrSurface surface;
    REQUIRE(runtime.prepareFrame(factory, surface).ok());
    REQUIRE(factory.arrays == 4);
    auto*                motion = runtime.gpuFields().motion.texture;
    auto*                colors = runtime.gpuFields().colors.texture;
    auto*                extras = runtime.gpuFields().extras.texture;
    auto*                vertex = runtime.gpuFields().vertex.texture;
    VegetationInteractor source;
    auto                 handle = runtime.registerInteractor(source);
    REQUIRE(handle.ok());
    for (int i = 0; i < 60; ++i) REQUIRE(runtime.advance(1.f / 60.f).ok());
    factory.failUpdate         = true;
    const auto initialRevision = runtime.gpuFields().motion.fieldRevision;
    REQUIRE(!runtime.prepareFrame(factory, surface).ok());
    REQUIRE(runtime.gpuFields().motion.fieldRevision == initialRevision);
    factory.failUpdate = false;
    REQUIRE(runtime.prepareFrame(factory, surface).ok());
    REQUIRE(factory.arrays == 4);
    REQUIRE(factory.updates > 0);
    REQUIRE(runtime.gpuFields().motion.texture == motion);
    REQUIRE(runtime.gpuFields().colors.texture == colors);
    REQUIRE(runtime.gpuFields().extras.texture == extras);
    REQUIRE(runtime.gpuFields().vertex.texture == vertex);
    REQUIRE(surface.vegetationMotion.time == runtime.time());
    const auto published = runtime.gpuFields().motion.fieldRevision;
    REQUIRE(runtime.advance(.1f).ok());
    auto invalid        = surface;
    invalid.normalScale = std::numeric_limits<float>::quiet_NaN();
    REQUIRE(!runtime.prepareFrame(factory, invalid).ok());
    REQUIRE(runtime.gpuFields().motion.fieldRevision == published);
    REQUIRE(runtime.gpuFields().motion.texture == motion);
    REQUIRE(runtime.prepareFrame(factory, surface).ok());
    factory.failRelease = true;
    REQUIRE(!runtime.release().ok());
    factory.failRelease = false;
    REQUIRE(runtime.release().ok());
}
TEST_CASE("graphics.vegetation.runtime.scriptOwnedLifecycle") {
    ssq::VM vm(2048, ssq::Libs::ALL);
    eve::ModuleManager::expose(vm);
    vm.run(vm.compileSource(R"(
        local created=eve.Graphics().newVegetationRuntime(); assert(created.ok);
        local runtime=created.value;
        local source=eve.VegetationInteractor();
        source.setPosition(0.0,0.0,0.0);
        local registered=runtime.registerInteractor(source); assert(registered.ok);
        assert(runtime.setWeatherWind(6.0,90.0).ok && runtime.isWeatherWind());
        assert(runtime.setWind(1.0,0.0,0.3).ok && !runtime.isWeatherWind());
        assert(runtime.advance(0.1).ok);
        local seconds=runtime.getTime(); assert(seconds>0.0 && seconds<1.0);
        assert(runtime.sample(0.25,0.0,0).ok);
        assert(runtime.withdrawInteractor(registered.value).ok);
        assert(!runtime.updateInteractor(registered.value,source).ok);
        assert(runtime.release().ok);
        local rejected=false;
        try { runtime.updateInteractor(null,source); } catch (e) { rejected=true; }
        assert(rejected);
    )"));
}

TEST_CASE("graphics.vegetation.runtime.renderContactRecoveryAndCpuParity") {
    auto*             gfx = parity_test::headlessGraphics();
    VegetationRuntime runtime;
    REQUIRE(runtime.configure({0, .5f, 0}, {2, 2, 2}, 64, 64).ok());
    const float    positions[] = {-.08f, 0, .5f, .08f, 0, .5f, .08f, .8f, .5f, -.08f, .8f, .5f};
    const float    normals[]   = {0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1};
    const float    uvs[]       = {0, 0, 1, 0, 1, 1, 0, 1};
    const uint32_t indices[]   = {0, 2, 1, 0, 3, 2};
    auto*          mesh        = gfx->newMeshFromArrays(positions, normals, uvs, 4, indices, 6);
    REQUIRE(mesh != nullptr);
    std::vector<float>              factors;
    std::array<VegetationVertex, 4> vertices;
    for (size_t i = 0; i < 4; ++i) {
        const float weight = i < 2 ? 0.f : 1.f;
        factors.insert(factors.end(), {0, 0, .5f, weight, 0, 0, .5f, 1, 1});
        vertices[i].position = {positions[i * 3], positions[i * 3 + 1], positions[i * 3 + 2]};
        vertices[i].pivot    = {0, 0, .5f};
        vertices[i].bending  = weight;
    }
    REQUIRE(mesh->adoptVegetationDeformationFactors(std::move(factors)).ok());
    PbrSurface surface;
    surface.unlit                   = true;
    surface.cullMode                = PbrCullMode::None;
    surface.vegetationMotion.branch = surface.vegetationMotion.flutter = 0;
    REQUIRE(runtime.prepareFrame(*gfx, surface).ok());
    auto draw = [&](Mesh* geometry, const PbrSurface& snapshot) {
        auto* canvas = gfx->newCanvas(96, 96);
        REQUIRE(canvas != nullptr);
        REQUIRE(gfx->setMesh3DPbrSurface(&snapshot).ok());
        gfx->setMesh3DViewProj(glm::mat4(1));
        gfx->setMesh3DView(glm::mat4(1));
        gfx->setMesh3DCameraPos({0, 0, 2});
        gfx->begin3DFrameToCanvas(canvas);
        gfx->setMesh3DMaterial(0, 1);
        gfx->setMesh3DSurface(SurfaceMode::Opaque, BlendMode::Opaque, true, true, .5f, "cutoff");
        gfx->drawMesh(geometry, glm::mat4(1), nullptr, Color(0, 1, 0, 1));
        REQUIRE(gfx->setMesh3DPbrSurface(nullptr).ok());
        gfx->end3DFrameToCanvas();
        return std::unique_ptr<eve::image::ImageData>(canvas->newImageData());
    };
    auto rest = draw(mesh, surface);
    REQUIRE(rest != nullptr);
    VegetationInteractor source;
    source.position = {-.3f, 0, .5f};
    source.radius   = 1;
    source.height   = 2.2f;
    auto handle     = runtime.registerInteractor(source);
    REQUIRE(handle.ok());
    for (int i = 0; i < 60; ++i) REQUIRE(runtime.advance(1.f / 60.f).ok());
    REQUIRE(runtime.prepareFrame(*gfx, surface).ok());
    auto contact = draw(mesh, surface);
    REQUIRE(contact != nullptr);
    REQUIRE(parity_test::imageRgbDifference(*rest, *contact) > 1000);
    VegetationMotion motion;
    motion.branch = motion.flutter = 0;
    motion.time                    = runtime.time();
    motion.camera                  = {0, 0, 2};
    auto cpu                       = deformVegetation(runtime.field(), vertices, motion);
    REQUIRE(cpu.ok());
    auto* cpuMesh =
        gfx->newMeshFromArrays(cpu.value().positions.data(), cpu.value().normals.data(), uvs, 4, indices, 6);
    REQUIRE(cpuMesh != nullptr);
    PbrSurface cpuSurface;
    cpuSurface.unlit    = true;
    cpuSurface.cullMode = PbrCullMode::None;
    auto cpuImage       = draw(cpuMesh, cpuSurface);
    REQUIRE(cpuImage != nullptr);
    size_t mismatch = 0, coverage = 0;
    for (int y = 0; y < 96; ++y)
        for (int x = 0; x < 96; ++x) {
            const bool gpuVisible = parity_test::pixel(*contact, x, y)[1] > 32;
            const bool cpuVisible = parity_test::pixel(*cpuImage, x, y)[1] > 32;
            mismatch += gpuVisible != cpuVisible;
            coverage += gpuVisible;
        }
    REQUIRE(coverage > 30);
    REQUIRE(mismatch < 20);
    REQUIRE(runtime.withdrawInteractor(handle.value()).ok());
    for (int i = 0; i < 120; ++i) REQUIRE(runtime.advance(1.f / 60.f).ok());
    REQUIRE(runtime.prepareFrame(*gfx, surface).ok());
    auto recovered = draw(mesh, surface);
    REQUIRE(recovered != nullptr);
    REQUIRE(parity_test::imageRgbDifference(*rest, *recovered) < 1000);
    const auto backend = gfx->getBackendName();
    parity_test::writeParityArtifact(*rest, "vegetation-runtime-rest", backend);
    parity_test::writeParityArtifact(*contact, "vegetation-runtime-contact", backend);
    parity_test::writeParityArtifact(*cpuImage, "vegetation-runtime-cpu", backend);
    parity_test::writeParityArtifact(*recovered, "vegetation-runtime-recovered", backend);
    REQUIRE(runtime.release().ok());
}

TEST_CASE("graphics.vegetation.runtime.pbrAndOrdinaryShareViewportOrientation") {
    auto*          gfx         = parity_test::headlessGraphics();
    const float    positions[] = {-.5f, .2f, .5f, .1f, .2f, .5f, -.3f, .8f, .5f};
    const float    normals[]   = {0, 0, 1, 0, 0, 1, 0, 0, 1};
    const float    uvs[]       = {0, 0, 1, 0, 0, 1};
    const uint32_t indices[]   = {0, 2, 1};
    auto*          mesh        = gfx->newMeshFromArrays(positions, normals, uvs, 3, indices, 3);
    REQUIRE(mesh != nullptr);
    PbrSurface surface;
    surface.unlit    = true;
    surface.cullMode = PbrCullMode::None;
    auto draw        = [&](const PbrSurface* snapshot) {
        auto* canvas = gfx->newCanvas(64, 64);
        REQUIRE(canvas != nullptr);
        REQUIRE(gfx->setMesh3DPbrSurface(snapshot).ok());
        gfx->setMesh3DViewProj(glm::mat4(1));
        gfx->setMesh3DView(glm::mat4(1));
        gfx->begin3DFrameToCanvas(canvas);
        gfx->setMesh3DMaterial(0, 1);
        gfx->setMesh3DSurface(SurfaceMode::Opaque, BlendMode::Opaque, true, true, .5f, "cutoff");
        gfx->drawMesh(mesh, glm::mat4(1), nullptr, Color(0, 1, 0, 1));
        gfx->end3DFrameToCanvas();
        REQUIRE(gfx->setMesh3DPbrSurface(nullptr).ok());
        return std::unique_ptr<eve::image::ImageData>(canvas->newImageData());
    };
    auto ordinary = draw(nullptr), pbr = draw(&surface);
    REQUIRE(ordinary != nullptr);
    REQUIRE(pbr != nullptr);
    size_t mismatch = 0, coverage = 0;
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 64; ++x) {
            const auto* ordinaryPixel = parity_test::pixel(*ordinary, x, y);
            const auto* pbrPixel      = parity_test::pixel(*pbr, x, y);
            const bool  a             = int(ordinaryPixel[1]) > int(ordinaryPixel[0]) + 8;
            const bool  b             = int(pbrPixel[1]) > int(pbrPixel[0]) + 8;
            mismatch += a != b;
            coverage += a;
        }
    REQUIRE(coverage > 30);
    REQUIRE(mismatch < 5);
}


TEST_CASE("graphics.vegetation.runtime.presentedCaptureKeepsSceneOrientation") {
    auto*                       window = eve::window::Window::create();
    auto*                       gfx    = Graphics::create();
    eve::window::WindowSettings settings;
    settings.width  = 320;
    settings.height = 240;
    REQUIRE(window->setWindowSettings(settings));
    const float    positions[] = {-.7f, -.6f, .5f, .4f, -.6f, .5f, -.7f, .1f, .5f};
    const float    normals[]   = {0, 0, 1, 0, 0, 1, 0, 0, 1};
    const float    uvs[]       = {0, 0, 1, 0, 0, 1};
    const uint32_t indices[]   = {0, 2, 1};
    auto*          mesh        = gfx->newMeshFromArrays(positions, normals, uvs, 3, indices, 3);
    REQUIRE(mesh != nullptr);
    auto draw = [&] {
        gfx->clearScreen();
        gfx->setMesh3DViewProj(glm::mat4(1));
        gfx->setMesh3DView(glm::mat4(1));
        gfx->begin3DFrame();
        gfx->setMesh3DMaterial(0, 1);
        gfx->setMesh3DSurface(SurfaceMode::Opaque, BlendMode::Opaque, true, true, .5f, "cutoff");
        gfx->drawMesh(mesh, glm::mat4(1), nullptr, Color(0, 1, 0, 1));
        gfx->present();
    };
    auto* control = gfx->getRenderControl();
    REQUIRE(control->setLightingMode(LightingMode::ForwardPlus).ok());
    REQUIRE(control->requestFeature("ao", true).ok());
    gfx->setScreenReadbackEnabled(true);
    draw();
    std::unique_ptr<eve::image::ImageData> scene(gfx->newImageData());
    REQUIRE(scene != nullptr);
    // With identity projection, clip (-0.5, -0.5) is inside the triangle, its Y mirror outside.
    const auto* upper = parity_test::pixel(*scene, scene->getWidth() / 4, scene->getHeight() / 4);
    const auto* lower = parity_test::pixel(*scene, scene->getWidth() / 4, 3 * scene->getHeight() / 4);
    REQUIRE(int(upper[1]) > int(upper[0]) + 8);
    REQUIRE(int(lower[1]) <= int(lower[0]) + 8);
    for (int frame = 0; frame < 3; ++frame) {
        REQUIRE(control->requestFeature("ao", frame == 0).ok());
        draw();
        std::unique_ptr<eve::image::ImageData> presented(gfx->newImageData());
        REQUIRE(presented != nullptr);
        REQUIRE(scene->getWidth() == presented->getWidth());
        REQUIRE(scene->getHeight() == presented->getHeight());
        size_t mismatch = 0, coverage = 0;
        for (int y = 0; y < scene->getHeight(); ++y)
            for (int x = 0; x < scene->getWidth(); ++x) {
                const auto* a        = parity_test::pixel(*scene, x, y);
                const auto* b        = parity_test::pixel(*presented, x, y);
                const bool  visibleA = int(a[1]) > int(a[0]) + 8;
                const bool  visibleB = int(b[1]) > int(b[0]) + 8;
                mismatch += visibleA != visibleB;
                coverage += visibleA;
            }
        REQUIRE(coverage > 30);
        REQUIRE(mismatch < 10);
    }
    window->close();
}
