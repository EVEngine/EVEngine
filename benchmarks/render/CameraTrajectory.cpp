#include "camera/CameraController.h"
#include "graphics/Graphics.h"
#include "graphics/RenderSystem3D.h"
#include "image/ImageData.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <glm/gtc/matrix_transform.hpp>
#include <memory>
#include <stdexcept>
#include <vector>

namespace {
using namespace eve::graphics;
using Vec            = glm::vec3;
constexpr int frames = 120;
struct Box {
    Vec center, size;
};
struct Pose {
    Vec              player{0}, offset{0, 2, 6};
    std::vector<Box> obstacles;
};

Pose pose(std::string_view scenario, float t) {
    Pose        p;
    const float phase = t * 6.2831853f;
    if (scenario == "corner") {
        p.player    = {1.8f * std::min(2 * t, 1.f) - 2, 0, -2 * std::max(2 * t - 1, 0.f)};
        p.obstacles = {{{1, 1, 2}, {0.5f, 3, 5}}, {{-1, 1, 4}, {4, 3, .5f}}};
    } else if (scenario == "pillar") {
        p.player.x  = 4 * t - 2;
        p.obstacles = {{{0, 1, 3}, {.8f, 4, .8f}}};
    } else if (scenario == "boss") {
        p.obstacles = {{{4 * t - 2, 1.4f, 2.7f}, {1.9f, 2.8f, 1}}};
    } else if (scenario == "orbit") {
        p.offset    = {5 * std::sin(2 * phase), 2, 5 * std::cos(2 * phase)};
        p.obstacles = {{{2, 1, 2}, {1, 3, 1}}};
    } else if (scenario == "corridor") {
        p.player    = {.3f * std::sin(phase), 0, 4 * t - 2};
        p.offset.x  = 2 * std::sin(phase);
        p.obstacles = {{{-1.3f, 1, 1}, {.4f, 3, 9}}, {{1.3f, 1, 1}, {.4f, 3, 9}}};
    } else if (scenario == "wall") {
        p.player.z  = 2.2f * t;
        p.obstacles = {{{0, 1, 3}, {8, 4, .5f}}};
    } else
        throw std::runtime_error("unknown camera trajectory");
    return p;
}
}  // namespace

int captureCameraTrajectory(eve::graphics::Graphics& gfx, std::string_view scenario, const char* output) {
    using namespace eve::graphics;
    using Clock                       = std::chrono::steady_clock;
    const auto                  start = pose(scenario, 0);
    const std::filesystem::path dir(output);
    if (!std::filesystem::create_directory(dir)) throw std::runtime_error("output directory must be new");
    std::ofstream log(dir / "frames.csv"), raw(dir / "frames.rgba", std::ios::binary);
    log.exceptions(std::ios::badbit | std::ios::failbit);
    raw.exceptions(std::ios::badbit | std::ios::failbit);
    log << "frame,present_ns,width,height,head_x,head_y,chest_x,chest_y,inside,swept,boom,obstructed,eye_error\n";
    std::ofstream(dir / "backend.txt") << gfx.getBackendName() << '\n';
    gfx.setScreenReadbackEnabled(true);
    if (!gfx.setSceneToneMapping(Graphics::SceneToneMapping::Aces))
        throw std::runtime_error("tone mapping unavailable");
    const auto cube = gfx.newMeshCube(1);
    if (!cube) throw std::runtime_error("cube mesh unavailable");
    auto object = [&](Vec color, Vec size) {
        auto* r = Renderable3D::create();
        r->setMesh(cube);
        r->setTint(color.x, color.y, color.z);
        r->setReceiveLight(false);
        r->setScale(size.x, size.y, size.z);
        return r;
    };
    auto*                      head  = object({1, 0, 0}, {.38f, .38f, .38f});
    auto*                      chest = object({0, 1, 0}, {.62f, .9f, .38f});
    std::vector<Renderable3D*> obstacles;
    for (auto b : start.obstacles) obstacles.push_back(object({.25f, .25f, .25f}, b.size));
    auto* camera = Camera3D::createCamera();
    camera->setActive(true);
    eve::camera::CameraController controller;
    controller.setCamera(camera);
    controller.setMode("lockon");
    if (!controller.setLockOnFraming(float(gfx.getWidth()) / gfx.getHeight(), .25f, 118.f).ok())
        throw std::runtime_error("invalid framing");
    controller.setSmooth(7);
    controller.setComposition(.05f, .04f);
    if (!controller.setOcclusionOffsets(4.f, 3.f).ok()) throw std::runtime_error("invalid camera offsets");
    controller.setFov(52);
    controller.setCollisionEnabled(true);
    controller.setCollisionRadius(.28f);
    controller.setCollisionRecovery(6);
    const auto epoch = Clock::now();
    Vec        previousEye{};
    auto       previousBoxes = start.obstacles;
    for (int i = 0; i <= frames + 62; ++i) {
        auto p = pose(scenario, float(std::min(i, frames)) / frames);
        // A separate one-second recovery probe freezes both target and boom and clears the obstructions.
        if (i > frames)
            for (auto& b : p.obstacles) b.center.y = -100.f;
        controller.clearCollisionBoxes();
        for (size_t j = 0; j < p.obstacles.size(); ++j) {
            const auto b = p.obstacles[j];
            obstacles[j]->setPosition(b.center.x, b.center.y, b.center.z);
            const Vec lo = b.center - b.size * .5f, hi = b.center + b.size * .5f;
            controller.addCollisionBox(lo.x, lo.y, lo.z, hi.x, hi.y, hi.z);
        }
        controller.setTarget(p.player.x, .84f, p.player.z);
        controller.setSecondaryTarget(p.player.x, 1.55f, p.player.z);
        controller.setOffset(p.offset.x, p.offset.y, p.offset.z);
        if (i == 0)
            controller.snap();
        else
            controller.update(1.f / 60);
        head->setPosition(p.player.x, 1.55f, p.player.z);
        chest->setPosition(p.player.x, .84f, p.player.z);
        // Two terminal controls exercise the exact scored raster path with the player
        // fully revealed, then hidden behind an opaque foreground box.
        if (i == frames + 62) {
            const Vec eye(camera->getEyeX(), camera->getEyeY(), camera->getEyeZ());
            const Vec center = (eye + p.player + Vec(0, 1.1f, 0)) * .5f;
            obstacles.front()->setScale(3.f, 3.f, 3.f);
            obstacles.front()->setPosition(center.x, center.y, center.z);
        }
        RenderSystem3D::render(gfx);
        // Binary frame identity lives outside the central scoring area.
        for (int bit = 0; bit < 8; ++bit) {
            const float value = float(((i + 1) >> bit) & 1);
            gfx.drawSolidRect(float(8 * bit), 0, 8, 8, value, value, value, 1);
        }
        gfx.present();
        const auto stamp = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - epoch).count();
        std::unique_ptr<eve::image::ImageData> image(gfx.newImageData());
        if (!image || image->getPixelSize() != 4) throw std::runtime_error("missing RGBA frame");
        const int  w = image->getWidth(), h = image->getHeight();
        const Vec  eye(camera->getEyeX(), camera->getEyeY(), camera->getEyeZ());
        const Vec  target(camera->getTargetX(), camera->getTargetY(), camera->getTargetZ());
        const auto vp = glm::perspective(glm::radians(camera->data()->fovYDeg), float(w) / h, .01f, 100.f) *
                        glm::lookAt(eye, target, Vec(0, 1, 0));
        auto project = [&](float y) {
            const auto clip = vp * glm::vec4(p.player.x, y, p.player.z, 1);
            if (clip.w <= 0) return glm::vec2(-1);
            return glm::vec2(.5f + .5f * clip.x / clip.w, .5f - .5f * clip.y / clip.w);
        };
        const auto a = project(1.55f), b = project(.84f);
        bool       swept = false;
        if (i > 0 && i != frames + 1) {
            // Slab intersection in box space accounts for the moving foreground actor.
            for (size_t j = 0; j < p.obstacles.size(); ++j) {
                const Vec a = previousEye - previousBoxes[j].center, b = eye - p.obstacles[j].center;
                float     enter = 0, leave = 1;
                for (int axis = 0; axis < 3; ++axis) {
                    const float half = p.obstacles[j].size[axis] * .5f, step = b[axis] - a[axis];
                    if (std::abs(step) < 1e-6f) {
                        if (std::abs(a[axis]) >= half) {
                            leave = -1;
                            break;
                        }
                    } else {
                        const float lo = (-half - a[axis]) / step, hi = (half - a[axis]) / step;
                        enter = std::max(enter, std::min(lo, hi));
                        leave = std::min(leave, std::max(lo, hi));
                    }
                }
                swept |= enter < leave;
            }
        }
        previousEye   = eye;
        previousBoxes = p.obstacles;
        bool inside   = false;
        for (auto box : p.obstacles) inside |= glm::all(glm::lessThan(glm::abs(eye - box.center), box.size * .5f));
        log << i + 1 << ',' << stamp << ',' << w << ',' << h << ',' << a.x << ',' << a.y << ',' << b.x << ',' << b.y
            << ',' << inside << ',' << swept << ',' << glm::distance(eye, p.player + Vec(0, 1, 0)) << ','
            << controller.isObstructed() << ',' << glm::distance(eye, p.player + Vec(0, .84f, 0) + p.offset) << '\n';
        raw.write(static_cast<const char*>(image->getData()), std::streamsize(w) * h * 4);
    }
    return 0;
}
