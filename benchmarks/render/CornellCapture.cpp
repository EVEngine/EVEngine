#include <glm/glm.hpp>
#include "common/Capability.h"
#include "common/GpuInfo.h"
#include "filesystem/FileData.h"
#include "graphics/AntiAliasing.h"
#include "graphics/GlobalIllumination.h"
#include "graphics/Graphics.h"
#include "graphics/Light.h"
#include "graphics/RenderControl.h"
#include "graphics/RenderSystem.h"
#include "graphics/RenderSystem3D.h"
#include "image/Image.h"
#include "image/ImageData.h"

#include <Poco/JSON/Object.h>
#include <Poco/JSON/Parser.h>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <vector>

namespace {
using namespace eve::graphics;
using Triple = std::array<float, 3>;

Triple triple(Poco::JSON::Array::Ptr values) {
    if (!values || values->size() != 3) throw std::runtime_error("expected a triple");
    Triple out;
    for (int i = 0; i < 3; ++i) {
        out[i] = values->getElement<float>(i);
        if (!std::isfinite(out[i])) throw std::runtime_error("nonfinite scene value");
    }
    return out;
}

void save(Graphics &gfx, const std::filesystem::path &path, int frames = 4) {
    for (int i = 0; i < frames; ++i) {
        RenderSystem3D::render(gfx);
        RenderSystem::render(gfx);
    }
    std::unique_ptr<eve::image::ImageData> frame(gfx.newImageData());
    if (!frame || frame->getWidth() != 384 || frame->getHeight() != 384)
        throw std::runtime_error("invalid Cornell readback");
    if (!eve::image::Image::create()) throw std::runtime_error("image module unavailable");
    std::unique_ptr<eve::filesystem::FileData> png(
        frame->encode(medialoader::FormatHandler::ENCODED_PNG, path.string().c_str(), false));
    if (!png) throw std::runtime_error("PNG encoding failed");
    std::ofstream stream(path, std::ios::binary);
    stream.write(static_cast<const char *>(png->getData()), png->getSize());
    stream.close();
    if (!stream) throw std::runtime_error("PNG write failed");
}

// Presentation performs linear -> sRGB even when tone mapping is off.
float linearIdBlue(unsigned id) {
    const float encoded = float(id >> 2) * 127.f / 255.f;
    return encoded == 0.f ? 0.f : std::pow((encoded + 0.055f) / 1.055f, 2.4f);
}
void qualityStages(Graphics &gfx, Camera3D *cam, Texture *tex, const std::filesystem::path &dir,
                   const std::vector<Renderable3D *> &objects, const std::vector<Triple> &colors) {
    auto *rc      = gfx.getRenderControl();
    auto *lambert = gfx.newMeshShader("", R"(#version 450
layout(location=0) in vec3 N;
layout(location=2) in vec4 tint;
layout(location=0) out vec4 color;
void main() {
    vec3 L = normalize(vec3(0.6, 1.0, 0.65));
    color = vec4(tint.rgb * max(0.0, dot(normalize(N), L)), 1.0);
}
)");
    if (!lambert) throw std::runtime_error("Lambert shader unavailable");
    for (unsigned i = 0; i < objects.size(); ++i) {
        const auto &kd = colors[i];
        objects[i]->setTint(kd[0], kd[1], kd[2]);
        objects[i]->setShader(lambert);
    }
    save(gfx, dir / "q02_lambert.png");
    for (unsigned i = 0; i < objects.size(); ++i) {
        auto *item = objects[i];
        item->setShader(nullptr);
        item->setReceiveLight(true);
        item->setCastShadow(i == 5 || i == 6);
        item->setReceiveShadow(true);
        item->setMetallic(0);
        item->setRoughness(.8f);
    }
    cam->data()->farZ = 10.f;
    cam->setAmbient(.025f, .025f, .025f);
    auto *sun = Light3D::createLight("dir");
    sun->setDirection(.6f, 1.f, .65f);
    sun->setColor(1, 1, 1, .65f);
    sun->setShadowStrength(1);
    sun->setCastShadow(false);
    rc->enable("gbuffer");
    rc->enable("gbufferAlbedo");
    rc->enable("clustered");
    rc->compile();
    save(gfx, dir / "q03_off.png");
    rc->enable("shadow");
    rc->compile();
    sun->setCastShadow(true);
    save(gfx, dir / "q03_on.png");
    sun->setShadowBias(.005f);
    save(gfx, dir / "q03_bias.png");
    sun->setShadowBias(0);
    sun->setDirection(-.6f, 1.f, .65f);
    save(gfx, dir / "q03_moved.png");
    sun->setCastShadow(false);
    save(gfx, dir / "q03_moved_off.png");
    sun->setDirection(.6f, 1.f, .65f);
    // Keep the ordinary forward path as a separate shadow control.
    rc->disable("clustered");
    rc->disable("gbufferAlbedo");
    rc->disable("gbuffer");
    rc->compile();
    save(gfx, dir / "q03_forward_off.png");
    sun->setCastShadow(true);
    save(gfx, dir / "q03_forward.png");
    sun->setCastShadow(false);
    rc->disable("shadow");
    rc->enable("gbuffer");
    rc->enable("gbufferAlbedo");
    rc->enable("clustered");
    rc->setReflectionQuality("high");
    rc->compile();
    auto *gi = gfx.pipelineGlobalIllumination();
    gi->setQuality("high");
    gi->setIntensity(1.f);
    gi->setRadius(.8f);
    gi->setThickness(.65f);
    gi->setLightDirection(.6f, 1.f, .65f);
    gi->setLightColor(1, 1, 1);
    save(gfx, dir / "q06_off.png");
    rc->enable("rtgi");
    rc->compile();
    if (!rc->isEnabled("rtgi")) throw std::runtime_error("screen-space GI unavailable");
    save(gfx, dir / "q06_on.png", 12);
    objects[0]->setTint(.3f, .3f, .3f);
    objects[1]->setTint(.3f, .3f, .3f);
    rc->disable("rtgi");
    rc->compile();
    save(gfx, dir / "q06_gray_off.png");
    rc->enable("rtgi");
    rc->compile();
    save(gfx, dir / "q06_gray_on.png", 12);
    rc->disable("rtgi");
    rc->disable("gbufferAlbedo");
    rc->disable("gbuffer");
    rc->disable("clustered");
    rc->compile();
    for (auto *item : objects) item->setVisible(false);

    auto *sphere = gfx.newMeshSphere(64, 32);
    if (!sphere) throw std::runtime_error("sphere mesh unavailable");
    std::vector<Renderable3D *> chart;
    cam->setEye(0, 0, 4);
    cam->setTarget(0, 0, 0);
    cam->setAmbient(0, 0, 0);
    for (int row = 0; row < 3; ++row) {
        for (int col = 0; col < 5; ++col) {
            auto *item = Renderable3D::create();
            item->setMesh(sphere);
            item->setTexture(tex);
            item->setPosition((col - 2) * .55f, (1 - row) * .62f, 0.f);
            item->setScale(.25f, .25f, .25f);
            item->setTint(.72f, .36f, .14f);
            item->setRoughness(.1f + col * .2f);
            item->setMetallic(row * .5f);
            chart.push_back(item);
        }
    }
    sun->setDirection(.45f, .6f, 1.f);
    save(gfx, dir / "q04_chart.png");
    for (auto *item : chart) item->setMetallic(0);
    save(gfx, dir / "q04_dielectric.png");
    for (int i = 0; i < 15; ++i) chart[i]->setMetallic((i / 5) * .5f);
    sun->setEnabled(false);
    RenderSystem3D::setDirectionalLight(0, 1, 0, 0, 0, 0);
    save(gfx, dir / "q05_off.png");
    constexpr int        size = 32;
    std::vector<uint8_t> pixels;
    for (const auto &rgb : std::array<std::array<uint8_t, 3>, 6>{
             {{244, 90, 48}, {48, 100, 240}, {240, 245, 255}, {32, 30, 28}, {116, 125, 150}, {36, 56, 68}}}) {
        for (int i = 0; i < size * size; ++i) pixels.insert(pixels.end(), {rgb[0], rgb[1], rgb[2], 255});
    }
    auto *env = gfx.newCubemap(size, pixels.data());
    if (!env) throw std::runtime_error("IBL cubemap unavailable");
    cam->setEnvMap(env);
    cam->setEnvIntensity(.5f);
    save(gfx, dir / "q05_half.png");
    cam->setEnvIntensity(1.f);
    save(gfx, dir / "q05_on.png");
    for (auto *item : chart) item->setMetallic(1);
    save(gfx, dir / "q07_reflection.png");
    for (auto *item : chart) item->setRoughness(.9f);
    save(gfx, dir / "q07_rough.png");
    for (int i = 0; i < 15; ++i) chart[i]->setRoughness(.1f + (i % 5) * .2f);
    cam->setEye(.6f, 0, 4);
    save(gfx, dir / "q07_moved.png");
    cam->setEye(0, 0, 4);
    rc->enable("gbuffer");
    rc->enable("gbufferAlbedo");
    rc->compile();
    for (int mode = 0; mode < 2; ++mode) {
        if (mode) {
            rc->enable("gbuffer");
            rc->enable("taa");
            rc->compile();
            if (!rc->isEnabled("taa")) throw std::runtime_error("TAA unavailable");
        }
        for (int i = 0; i < 16; ++i) {
            float x = i < 4 ? 0.f : (i < 12 ? .004f * (i - 3) : -.22f);
            cam->setEye(x, 0, 4);
            cam->setTarget(x, 0, 0);
            save(gfx, dir / (std::string(mode ? "q08_taa_" : "q08_raw_") + std::to_string(i) + ".png"), i == 0 ? 8 : 1);
            if (mode && !gfx.pipelineAntiAliasing()->getTemporalReadTexture())
                throw std::runtime_error("TAA history unavailable");
        }
    }
}
}  // namespace

int captureCornell(eve::graphics::Graphics &gfx, const char *input, const char *output, bool quality) {
    std::ifstream file(input);
    if (!file) throw std::runtime_error("cannot open scene.json");
    auto data = Poco::JSON::Parser().parse(file).extract<Poco::JSON::Object::Ptr>();
    if (!data || data->getValue<std::string>("protocol") != "cornell-v1" || data->getValue<int>("size") != 384)
        throw std::runtime_error("expected cornell-v1, 384x384");
    auto vertices = data->getArray("vertices");
    auto groups   = data->getArray("groups");
    if (!vertices || !groups || groups->size() != 8 || vertices->size() != 64)
        throw std::runtime_error("unexpected Cornell topology");
    auto  eye = triple(data->getArray("eye"));
    auto *cam = Camera3D::createCamera();
    cam->setEye(eye[0], eye[1], eye[2]);
    cam->setTarget(0, 1, 0);
    cam->setFov(data->getValue<float>("fov"));
    gfx.setBackgroundColor(Color(0, 0, 0, 1));
    gfx.setMsaaSamples(0);
    auto *control = gfx.getRenderControl();
    if (!control || !gfx.setSceneToneMapping(Graphics::SceneToneMapping::None))
        throw std::runtime_error("raw SDR presentation unavailable");
    for (auto name :
         {"msaa", "aa", "ao", "gi", "gbufferAlbedo", "gbuffer", "shadow", "atmosphere", "hair", "clustered"})
        control->disable(name);
    control->compile();
    gfx.setScreenReadbackEnabled(true);

    // Retain the stock mesh vertex shader and depth test. Bypass the PBR
    // hemisphere term for both calibration passes, including object IDs.
    auto              *flat    = gfx.newMeshShader("", R"(#version 450
layout(location=2) in vec4 vTint;
layout(location=0) out vec4 color;
void main() { color = vTint; }
)");
    const std::uint8_t white[] = {255, 255, 255, 255};
    auto              *tex     = gfx.newTexture(1, 1, white);
    if (!flat || !tex) throw std::runtime_error("missing calibration shader or texture");
    std::vector<Renderable3D *> objects;
    std::vector<Triple>         colors;
    for (unsigned i = 0; i < groups->size(); ++i) {
        auto group = groups->getObject(i);
        if (!group) throw std::runtime_error("invalid group");
        auto faces = group->getArray("indices");
        if (!faces || !faces->size() || faces->size() > 30 || faces->size() % 3)
            throw std::runtime_error("invalid triangles");
        std::vector<float>         positions, normals, uv;
        std::vector<std::uint32_t> indices;
        for (unsigned j = 0; j < faces->size(); ++j) {
            auto index = faces->getElement<unsigned>(j);
            if (index >= vertices->size()) throw std::runtime_error("invalid vertex index");
            auto point = triple(vertices->getArray(index));
            positions.insert(positions.end(), point.begin(), point.end());
            normals.insert(normals.end(), {0, 0, 1});
            uv.insert(uv.end(), {0, 0});
            if (j % 3 == 2) indices.insert(indices.end(), {j - 2, j - 1, j, j, j - 1, j - 2});
        }
        // Two-sided fixture, orient each flat normal towards the fixed camera.
        for (size_t k = 0; k < positions.size(); k += 9) {
            auto point  = [&](size_t n) { return glm::vec3(positions[n], positions[n + 1], positions[n + 2]); };
            auto a      = point(k);
            auto normal = glm::normalize(glm::cross(point(k + 3) - a, point(k + 6) - a));
            if (glm::dot(normal, glm::vec3(eye[0], eye[1], eye[2]) - a) < 0) normal = -normal;
            for (size_t j = 0; j < 9; ++j) normals[k + j] = normal[j % 3];
        }
        auto *mesh = gfx.newMeshFromArrays(positions.data(), normals.data(), uv.data(), int(faces->size()),
                                           indices.data(), int(indices.size()));
        if (!mesh) throw std::runtime_error("Cornell upload failed");
        auto *item = Renderable3D::create();
        item->setMesh(mesh);
        item->setTexture(tex);
        item->setReceiveLight(false);
        item->setShader(flat);
        auto kd = triple(group->getArray("Kd"));
        item->setTint(kd[0], kd[1], kd[2]);
        objects.push_back(item);
        colors.push_back(kd);
    }
    const std::filesystem::path dir(output);
    if (!std::filesystem::create_directories(dir)) throw std::runtime_error("use a fresh output directory");
    save(gfx, dir / "evengine.png");
    for (unsigned id = 1; id <= objects.size(); ++id)
        objects[id - 1]->setTint(float(id & 1), float((id >> 1) & 1), linearIdBlue(id));
    save(gfx, dir / "evengine_ids.png");
    if (quality) qualityStages(gfx, cam, tex, dir, objects, colors);
    auto *gpu = eve::cap::query<eve::caps::IGpuInfo>();
    std::cout << "Cornell backend=" << gfx.getBackendName()
              << " GPU=" << (gpu && gpu->gpuReady() ? gpu->gpuName() : "unknown") << '\n';
    return 0;
}
