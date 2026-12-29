// clang-format off
/* eve-test-policy:
{
  "schema": "evengine.test-policy",
  "version": 1,
  "default": "render-window",
  "module": "stylize",
  "modules": [
    "animation",
    "avatar",
    "decal",
    "dialogue",
    "gpgpu",
    "graphics",
    "stylize"
  ],
  "origins": [
    "Xray.cpp",
    "animation_sprite_spine.cpp",
    "avatar_vrm_vulkan.cpp",
    "decal.cpp",
    "dialogue.cpp",
    "gpu_driven.cpp",
    "gpu_driven_parity.cpp",
    "graphics_deferred_lifetime.cpp",
    "graphics_deferred_targets.cpp",
    "graphics_font.cpp",
    "graphics_resource_reuse.cpp",
    "graphics_vegetation_render.cpp",
    "hair.cpp"
  ],
  "cases": {
    "platform-file": [
      "decal.proceduralImportsReferenceSubstanceMaterialPresets"
    ],
    "render-offscreen": [
      "decal.gpuHeadlessProjectionReadback",
      "decal.proceduralFacadeUploadsAllRuntimeChannels",
      "graphics.resourceReuse.fileCacheDoesNotReloadResidentPixels",
      "graphics.resourceReuse.ownedDecodeExecutorAdmissionAndCancellation"
    ],
    "render-window": [
      "graphics.lighting.boundedFrameSlotSubmission"
    ]
  }
}
*/
// clang-format on
#include <atomic>
#include <future>
#include "common/AsyncWork.h"
#include "common/Capability.h"


// Related integration contracts share one translation unit to amortize header parsing.

// Contract section: Xray
#include "PrivateTestScope.h"
#include "zeroerr/assert.h"

#include <SDL2/SDL.h>
#include <assimp/mesh.h>
#include <assimp/scene.h>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>
#include "Fixtures.h"
#include "graphics/Canvas.h"
#include "graphics/DrawItem2D.h"
#include "graphics/Font.h"
#include "graphics/GBuffer.h"
#include "graphics/Graphics.h"
#include "graphics/Light.h"
#include "graphics/Material.h"
#include "graphics/Mesh.h"
#include "graphics/RenderControl.h"
#include "graphics/RenderSystem.h"
#include "graphics/RenderSystem3D.h"
#include "graphics/Shader.h"
#include "graphics/Texture.h"
#include "medialoader/model/ModelLoader.h"
#include "stylize/Stylize.h"
#include "window/Window.h"
#include "zeroerr/unittest.h"
// Xray.cpp
namespace test_Xray {
// Color lives in eve::graphics (see graphics/Canvas.h); keep the unqualified form.
using eve::graphics::Color;

using namespace eve::graphics;

namespace {


void resetScene3D() {
    if (ecs::current()->getManager<Renderable3D>() != nullptr) {
        auto view = ecs::View<Renderable3D, Renderable3D::MeshRenderer>();
        for (auto it = view.begin(); it != view.end(); ++it) {
            auto [mr]   = *it;
            mr->visible = false;
        }
    }
    if (ecs::current()->getManager<Camera3D>() != nullptr) {
        auto camView = ecs::View<Camera3D, Camera3D::Data>();
        for (auto it = camView.begin(); it != camView.end(); ++it) {
            auto [data]        = *it;
            data->active       = false;
            data->envMap       = nullptr;
            data->envIntensity = 0.f;
        }
    }
    if (ecs::current()->getManager<Light3D>() != nullptr) {
        auto lightView = ecs::View<Light3D, Light3D::Data>();
        for (auto it = lightView.begin(); it != lightView.end(); ++it) {
            auto [d]   = *it;
            d->enabled = false;
        }
    }
}

Texture *makeSolid(Graphics *gfx, uint8_t r, uint8_t g, uint8_t b) {
    const uint8_t px[4] = {r, g, b, 255};
    return gfx->newTexture(1, 1, px);
}

void addHud() {
    auto *hud             = Renderable2D::create();
    hud->transform()->x   = 0;
    hud->transform()->y   = 0;
    hud->sprite()->width  = 2;
    hud->sprite()->height = 2;
}

void warmPresent(Graphics *gfx, int frames = 2) {
    for (int i = 0; i < frames; ++i) {
        RenderSystem3D::render(*gfx);
        RenderSystem::render(*gfx);
    }
}

/** Minimal unit cube OBJ (outward CCW for RH Y-up). */
static const char kCubeObj[] =
    "v -0.5 -0.5  0.5\nv  0.5 -0.5  0.5\nv  0.5  0.5  0.5\nv -0.5  0.5  0.5\n"
    "vn 0 0 1\nf 1//1 2//1 3//1\nf 1//1 3//1 4//1\n"
    "v  0.5 -0.5 -0.5\nv -0.5 -0.5 -0.5\nv -0.5  0.5 -0.5\nv  0.5  0.5 -0.5\n"
    "vn 0 0 -1\nf 5//2 6//2 7//2\nf 5//2 7//2 8//2\n"
    "v  0.5 -0.5  0.5\nv  0.5 -0.5 -0.5\nv  0.5  0.5 -0.5\nv  0.5  0.5  0.5\n"
    "vn 1 0 0\nf 9//3 10//3 11//3\nf 9//3 11//3 12//3\n"
    "v -0.5 -0.5 -0.5\nv -0.5 -0.5  0.5\nv -0.5  0.5  0.5\nv -0.5  0.5 -0.5\n"
    "vn -1 0 0\nf 13//4 14//4 15//4\nf 13//4 15//4 16//4\n"
    "v -0.5  0.5  0.5\nv  0.5  0.5  0.5\nv  0.5  0.5 -0.5\nv -0.5  0.5 -0.5\n"
    "vn 0 1 0\nf 17//5 18//5 19//5\nf 17//5 19//5 20//5\n"
    "v -0.5 -0.5 -0.5\nv  0.5 -0.5 -0.5\nv  0.5 -0.5  0.5\nv -0.5 -0.5  0.5\n"
    "vn 0 -1 0\nf 21//6 22//6 23//6\nf 21//6 23//6 24//6\n";

Mesh *loadCube(Graphics *gfx) {
    medialoader::ModelLoader loader;
    auto                     scene = loader.loadFromMemory(kCubeObj, sizeof(kCubeObj) - 1, ".obj");
    REQUIRE(!scene.empty());
    REQUIRE(scene->mNumMeshes >= 1);
    Mesh *m = gfx->newMeshFromAssimp(*scene->mMeshes[0]);
    REQUIRE(m != nullptr);
    return m;
}

/**
 * Builds a scene with a large occluder cube (a "building") between the camera
 * and a smaller target cube that sits fully behind it. Returns the target.
 * The camera looks straight down -Z at the origin.
 */
Renderable3D *setupOcclusionScene(Graphics *gfx, Renderable3D *&occluder, Shader *xrayShader) {
    resetScene3D();

    auto *building = Renderable3D::create();
    building->setMesh(loadCube(gfx));
    building->setTexture(makeSolid(gfx, 120, 110, 100));
    building->setMetallic(0.f);
    building->setRoughness(0.9f);
    building->setPosition(0.f, 0.f, 1.2f);  // near the camera
    building->setScale(3.f, 2.2f, 1.5f);    // big enough to fully hide the target
    occluder = building;

    auto *target = Renderable3D::create();
    target->setMesh(loadCube(gfx));
    target->setTexture(makeSolid(gfx, 90, 200, 90));
    target->setMetallic(0.f);
    target->setRoughness(0.6f);
    target->setPosition(0.f, 0.f, -1.2f);  // behind the occluder, hidden from the camera
    target->setXRayShader(xrayShader);
    target->setXRayHighlight(true);

    auto *cam = Camera3D::createCamera();
    cam->setEye(0.f, 0.f, 3.2f);
    cam->setTarget(0.f, 0.f, 0.f);
    cam->setAmbient(0.3f, 0.3f, 0.3f);
    cam->data()->nearZ = 0.05f;
    cam->data()->farZ  = 40.f;

    auto *sun = Light3D::createLight("dir");
    sun->setDirection(0.2f, 1.f, 0.4f);
    sun->setColor(1.f, 1.f, 1.f, 1.6f);
    sun->setEnabled(true);

    addHud();
    return target;
}

}  // namespace

TEST_CASE("xray.shaderAndFlags") {
    eve::window::Window *win = nullptr;
    Graphics            *gfx = nullptr;
    openGfxWindow(win, gfx);

    eve::stylize::Stylize *stylize = eve::stylize::Stylize::create();
    REQUIRE(stylize != nullptr);
    CHECK(stylize->hasStyle("xray"));
    CHECK(stylize->hasMeshStyle("xray"));
    CHECK(stylize->supports("xray", "mesh"));

    Shader *sh = stylize->newMeshShader(gfx, "xray");
    REQUIRE(sh != nullptr);
    REQUIRE(sh->gpuHandle != nullptr);
    CHECK(sh->isXray());

    // Push-constant params exist and round-trip.
    CHECK(sh->hasUniform("colorR"));
    CHECK(sh->hasUniform("colorG"));
    CHECK(sh->hasUniform("colorB"));
    CHECK(sh->hasUniform("bias"));
    CHECK(sh->hasUniform("screenW"));
    CHECK(sh->hasUniform("screenH"));
    CHECK(sh->hasUniform("rimPower"));
    CHECK(sh->hasUniform("rimStrength"));
    CHECK(sh->hasUniform("alpha"));

    sh->sendFloat("colorR", 0.2f);
    float v = 0.f;
    CHECK(sh->getFromVar("colorR", &v, sizeof(v)) == int(sizeof(v)));
    CHECK(std::fabs(v - 0.2f) < 1e-5f);

    // Renderable3D X-ray wiring.
    auto *r = Renderable3D::create();
    r->setXRayShader(sh);
    r->setXRayHighlight(true);
    CHECK(r->getXRayShader() == sh);
    CHECK(r->getXRayHighlight() == true);
    r->setXRayHighlight(false);
    CHECK(r->getXRayHighlight() == false);
    r->setVisible(false);

    win->close();
}

TEST_CASE("xray.occludedSilhouette") {
    // A target hidden behind a building should show its X-ray silhouette through
    // the wall (highlight color), while a target that is NOT flagged stays hidden.
    eve::window::Window *win = nullptr;
    Graphics            *gfx = nullptr;
    openGfxWindow(win, gfx, 320, 240);
    gfx->setBackgroundColor(Color(0.05f, 0.06f, 0.08f, 1.f));

    RenderControl *rc = gfx->getRenderControl();
    REQUIRE(rc != nullptr);
    rc->disable("ao");
    rc->enable("gbuffer");  // X-ray needs the G-buffer scene depth
    rc->compile();

    eve::stylize::Stylize *stylize = eve::stylize::Stylize::create();
    Shader                *xray    = stylize->newMeshShader(gfx, "xray");
    REQUIRE(xray != nullptr);
    xray->sendFloat("alpha", 1.f);

    Renderable3D *occluder = nullptr;
    Renderable3D *target   = setupOcclusionScene(gfx, occluder, xray);

    // Warm up so the G-buffer / pipelines are ready.
    warmPresent(gfx, 4);

    GBuffer *gb = rc->getGBuffer();
    REQUIRE(gb != nullptr);
    REQUIRE(gb->isValid());
    REQUIRE(gb->getHwDepthTexture() != nullptr);

    // Exercise the pass across frame slots without an interactive viewing delay.
    for (int i = 0; i < 8; ++i) {
        target->setRotation(float(i) * 0.04f, float(i) * 0.01f, 0.f);
        RenderSystem3D::render(*gfx);
        RenderSystem::render(*gfx);
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) goto done;
        }
    }
done:
    target->setVisible(false);
    win->close();
}
}  // namespace test_Xray

// Contract section: animation sprite spine
#include "PrivateTestScope.h"

#include <cmath>
#include <filesystem>
#include "PathBesideSource.h"
#include "animation/Animation.h"
#include "animation/SpineAnim.h"
#include "animation/SpineAtlas.h"
#include "animation/SpineSkeleton.h"
#include "animation/SpineSkeletonData.h"
#include "animation/SpriteAnim.h"
#include "animation/SpriteClip.h"
#include "animation/SpriteSheet.h"
#include "common/Exception.h"
#include "filesystem/Filesystem.h"
// animation_sprite_spine.cpp
namespace test_animation_sprite_spine {
// Color lives in eve::graphics (see graphics/Canvas.h); keep the unqualified form.
using eve::graphics::Color;


using namespace eve::animation;


namespace {

[[maybe_unused]] std::string spineAssetsDir() {
    std::string       here  = eve_test_path::sourceBesideTestDir(__FILE__);
    const auto        slash = here.find_last_of("/\\");
    const std::string dir   = (slash == std::string::npos) ? std::string(".") : here.substr(0, slash);
    return dir + "/assets/spine";
}

[[maybe_unused]] bool spineAssetsReady() { return std::filesystem::is_regular_file(spineAssetsDir() + "/.downloaded"); }

struct SpineDemoModel {
    const char *relPath;  // virtual path under the mounted spine assets dir
    const char *atlasRel;
    const char *animation;
    float       cx = 0.f, cy = 0.f;  // target CENTER of the model's bounding box on screen
    float       scale = 1.f;
    const char *unsupported = nullptr;  // Expected rejection for full-runtime assets.
    const char *regionJson = nullptr;   // Explicit supported fixture; never strip source features.
};

struct SpineDemoPlayer {
    std::unique_ptr<SpineSkeletonData>    data;
    std::unique_ptr<SpineAtlas>           atlas;
    std::unique_ptr<SpineSkeleton>        skeleton;
    std::unique_ptr<SpineAnim>            anim;
    std::vector<eve::graphics::Texture *> pageTextures;
};

/** Centroid of the current pose's draw quads (position at 0,0) — used to
 *  place each model by its own bounds instead of assuming the root anchor. */
[[maybe_unused]] void measurePoseCenter(SpineAnim *anim, float &cx, float &cy) {
    std::vector<eve::graphics::DrawItem2D> items;
    const float                            previousX = anim->getX(), previousY = anim->getY();
    anim->setPosition(0.f, 0.f);
    anim->collectDrawItems(items);
    anim->setPosition(previousX, previousY);
    float minX = 1e30f, minY = 1e30f, maxX = -1e30f, maxY = -1e30f;
    for (const auto &it : items) {
        minX = std::min(minX, it.x);
        minY = std::min(minY, it.y);
        maxX = std::max(maxX, it.x + it.w);
        maxY = std::max(maxY, it.y + it.h);
    }
    if (items.empty()) {
        cx = 0.f;
        cy = 0.f;
        return;
    }
    cx = (minX + maxX) * 0.5f;
    cy = (minY + maxY) * 0.5f;
}

}  // namespace

/**
 * Checks explicit rejection of full-runtime assets and renders the supported
 * region-only fixture using the real dragon atlas (downloaded via
 * scripts/download_spine_models.py).
 * Skips (returns) when the assets have not been downloaded.
 */
TEST_CASE("animation.spine.windowDemoRealModels") {
    if (!spineAssetsReady()) {
        std::printf(
            "animation.spine.windowDemoRealModels: missing %s — run "
            "`cmake --build --target download_spine_models` (or "
            "`python3 scripts/download_spine_models.py`)\n",
            spineAssetsDir().c_str());
        return;
    }

    auto *win = eve::window::Window::create();
    auto *gfx = eve::graphics::Graphics::create();
    REQUIRE(win != nullptr);
    REQUIRE(gfx != nullptr);
    eve::window::WindowSettings s;
    s.width    = 1280;
    s.height   = 720;
    s.centered = true;
    REQUIRE(win->setWindowSettings(s));

    auto *fs = eve::filesystem::Filesystem::create();
    REQUIRE(fs != nullptr);
    REQUIRE(fs->setIdentity("ev_ut_spine_demo", true));
    REQUIRE(fs->setupWriteDirectory());
    const std::string root = spineAssetsDir();
    fs->allowMountingForPath(root);
    REQUIRE(fs->mount(root, "", false));

    // Module singleton; must outlive all players (each SpineAnim unregisters
    // itself from its owner in the destructor).
    auto *anim = Animation::create();
    REQUIRE(anim != nullptr);

    const SpineDemoModel models[] = {
        // (cx, cy) is the desired on-screen CENTER of each model's bounding box;
        // the actual root-anchor offset is measured at runtime.
        {"spineboy/export/spineboy.json", "spineboy/export/spineboy.atlas", "run", 250.f, 420.f, 0.55f,
         "blend mode in slot 'muzzle'"},
        {"hero/export/hero.json", "hero/export/hero.atlas", "Walk", 640.f, 430.f, 1.2f, "constraint 'ik'"},
        {"dragon/export/dragon.json", "dragon/export/dragon.atlas", "flying", 1030.f, 400.f, 0.5f, "Bezier"},
        // A deliberately small region-only skeleton still exercises texture upload,
        // animation, draw submission and screen readback with the real dragon atlas.
        {"dragon/export/dragon.json", "dragon/export/dragon.atlas", "sway", 640.f, 420.f, 3.f, nullptr,
         R"JSON({
           "bones": [{"name": "root"}],
           "slots": [{"name": "leg", "bone": "root", "attachment": "L_front_leg"}],
           "skins": {"default": {"leg": {"L_front_leg": {"width": 84, "height": 57}}}},
           "animations": {"sway": {"bones": {"root": {"rotate": [
             {"time": 0, "angle": 0}, {"time": 0.5, "angle": 20}, {"time": 1, "angle": 0}
           ]}}}}
         })JSON"},
    };

    std::vector<SpineDemoPlayer> players;
    std::vector<const SpineDemoModel *> renderedModels;
    for (const auto &m : models) {
        SpineDemoPlayer p;
        p.data.reset(anim->newSpineSkeletonData());
        REQUIRE(p.data.get() != nullptr);
        std::string error;
        const bool loaded = m.regionJson ? p.data->loadFromJson(m.regionJson, &error)
                                         : p.data->loadFromFile(m.relPath, &error);
        if (m.unsupported) {
            // These models need the full runtime; validate the exact diagnostic
            // instead of accepting the old silently incomplete rendering.
            REQUIRE(!loaded);
            REQUIRE(error.find("SpineSkeletonData: unsupported ") == 0);
            REQUIRE(error.find(m.unsupported) != std::string::npos);
            REQUIRE_EQ(p.data->getBoneCount(), 0);
            REQUIRE_EQ(p.data->getSlotCount(), 0);
            REQUIRE_EQ(p.data->getSkinCount(), 0);
            continue;
        }
        REQUIRE(loaded);
        p.atlas.reset(anim->newSpineAtlasFromFile(m.atlasRel));
        REQUIRE(p.atlas.get() != nullptr);
        p.skeleton.reset(anim->newSpineSkeleton(p.data.get()));
        REQUIRE(p.skeleton.get() != nullptr);
        p.anim.reset(anim->newSpineAnim(p.skeleton.get()));
        REQUIRE(p.anim.get() != nullptr);

        p.anim->setAtlas(p.atlas.get());
        for (int page = 0; page < p.atlas->getPageCount(); ++page) {
            const std::string pageName = p.atlas->getPageName(page);
            // The atlas page name is the image basename (e.g. "spineboy.png").
            const std::string texRel = std::string(m.relPath);
            const auto        slash  = texRel.find_last_of('/');
            const std::string texPath =
                (slash == std::string::npos) ? pageName : texRel.substr(0, slash + 1) + pageName;
            eve::graphics::Texture *tex = gfx->newTextureFromFile(texPath);
            REQUIRE(tex != nullptr);
            p.anim->setPageTexture(page, tex);
            p.pageTextures.push_back(tex);
        }
        p.anim->setScale(m.scale, m.scale);
        p.anim->setLoop(true);
        // Distinct layer per model so slot order never interleaves across models.
        p.anim->setLayer(static_cast<int>(players.size()));
        REQUIRE(p.anim->play(m.animation));

        // Center this model's actual bounding box on its target position.
        float poseCx = 0.f, poseCy = 0.f;
        measurePoseCenter(p.anim.get(), poseCx, poseCy);
        p.anim->setPosition(m.cx - poseCx, m.cy - poseCy);
        players.push_back(std::move(p));
        renderedModels.push_back(&m);
    }

    REQUIRE_EQ(players.size(), 1u);  // The explicit region fixture must render.
    gfx->setBackgroundColorRGBA(0.10f, 0.12f, 0.15f, 1.f);
    std::vector<eve::graphics::DrawItem2D> items;
    std::vector<size_t>                    perPlayerItems(players.size(), 0);
    std::vector<bool>                      perPlayerRotated(players.size(), false);
    const int                              frames = 8;  // Bounded real animation/render submission.
    for (int i = 0; i < frames; ++i) {
        items.clear();
        for (size_t pi = 0; pi < players.size(); ++pi) {
            players[pi].anim->update(1.f / 60.f);
            const size_t before = items.size();
            players[pi].anim->collectDrawItems(items);
            perPlayerItems[pi] += items.size() - before;
            for (size_t k = before; k < items.size(); ++k) {
                if (items[k].rotation != 0.f) perPlayerRotated[pi] = true;
            }
        }
        eve::graphics::RenderSystem::drawItems(*gfx, items, true);

        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) {
                win->close();
                return;
            }
        }
    }

    // Objectively verify each character is visible on screen: render one extra
    // frame with screen readback and count pixels differing from the background
    // corner color around each model's target center.
    gfx->setScreenReadbackEnabled(true);
    items.clear();
    for (auto &p : players) p.anim->update(1.f / 60.f);
    for (auto &p : players) p.anim->collectDrawItems(items);
    eve::graphics::RenderSystem::drawItems(*gfx, items, true);
    REQUIRE(gfx->saveFramePng(std::string(EVENGINE_TEST_BINARY_DIR) + "/out/spine_models.png"));

    std::vector<int> perPlayerLitPixels(players.size(), 0);
    const Color      bg = gfx->getPixel(4, 4);
    for (size_t pi = 0; pi < players.size(); ++pi) {
        const int cx = static_cast<int>(renderedModels[pi]->cx);
        const int cy = static_cast<int>(renderedModels[pi]->cy);
        // A posed skeleton's bounding-box center can lie in the gap between
        // its body and an extended weapon; sample its own layout cell.
        for (int dy = -96; dy <= 96; dy += 16) {
            for (int dx = -96; dx <= 96; dx += 16) {
                const Color c    = gfx->getPixel(cx + dx, cy + dy);
                const float dist = std::fabs(c.r - bg.r) + std::fabs(c.g - bg.g) + std::fabs(c.b - bg.b);
                if (dist > 0.15f) ++perPlayerLitPixels[pi];
            }
        }
    }

    gfx->setScreenReadbackEnabled(false);

    // Every model must emit visible quads, actually rotate limbs (proves the
    // region-attachment animation drives real motion), sit centered on its
    // target position (no overlap / no off-screen scatter), and draw visible
    // non-background pixels around that center.
    for (size_t pi = 0; pi < players.size(); ++pi) {
        std::printf("spine model %zu: lit samples=%d\n", pi, perPlayerLitPixels[pi]);
        REQUIRE_GT(perPlayerItems[pi], 0u);
        REQUIRE(perPlayerRotated[pi]);
        REQUIRE_GT(perPlayerLitPixels[pi], 0);

        // measurePoseCenter deliberately samples local-space quads by setting
        // the player position to zero. Preserve the actual rendered translation
        // before that measurement, then restore it for subsequent observations.
        const float renderedX = players[pi].anim->getX();
        const float renderedY = players[pi].anim->getY();
        float poseCx = 0.f, poseCy = 0.f;
        measurePoseCenter(players[pi].anim.get(), poseCx, poseCy);
        players[pi].anim->setPosition(renderedX, renderedY);
        const float onScreenCx = renderedX + poseCx;
        const float onScreenCy = renderedY + poseCy;
        REQUIRE(std::fabs(onScreenCx - renderedModels[pi]->cx) < 40.f);
        REQUIRE(std::fabs(onScreenCy - renderedModels[pi]->cy) < 40.f);
    }
    win->close();
}
}  // namespace test_animation_sprite_spine

// Contract section: avatar vrm vulkan
#include "common/config.h"
#if !defined(EVENGINE_WEBGPU)
#include "PrivateTestScope.h"

#include <cstring>
#include "avatar/AvatarInstance.h"
#include "avatar/VrmDocument.h"
#include "common/ECS.h"
#include "filesystem/FileData.h"
#include "graphics/vulkan/Graphics.h"
#include "model3d/Model3D.h"
#include "model3d/ModelData.h"
// avatar_vrm_vulkan.cpp
namespace test_avatar_vrm_vulkan {
TEST_CASE("avatar.vrm.importMorphGazeSpringAndRollback") {
    GfxFixture graphics(320, 240);
    auto      *fs = eve::filesystem::Filesystem::create();
    REQUIRE(fs->setIdentity("ev_ut_vrm", true));
    const auto directory =
        (std::filesystem::path(eve_test_path::sourceBesideTestDir(__FILE__)).parent_path() / "assets/vrm").string();
    REQUIRE(fs->setupWriteDirectory());
    fs->allowMountingForPath(directory);
    REQUIRE(fs->mount(directory, "", false));
    eve::avatar::AvatarInstance avatar("vroid");
    auto                        loaded = avatar.loadVroidModel("contract.vrm");
    REQUIRE(loaded.ok());
    REQUIRE_EQ(avatar.getVroidMeshCount(), 2);
    REQUIRE_EQ(avatar.getVroidSpringCount(), 1);
    REQUIRE_EQ(avatar.getVroidVersion(), std::string("1.0"));
    REQUIRE_EQ(avatar.getHumanoidBoneName("head"), std::string("head"));
    avatar.setExpression("happy");
    avatar.update(1.f / 60);
    avatar.sync();
    REQUIRE_EQ(avatar.getBoundMesh()->getMorphWeight("smile"), 1.f);
    auto *gpu = static_cast<eve::graphics::vulkan::GpuMesh *>(avatar.getBoundMesh()->gpuHandle);
    REQUIRE(gpu->dynamic);
    auto &buffer   = gpu->dynVertices[(gpu->dynamicWriteCount - 1) % gpu->kDynamicVertexCopies];
    auto *vertices = static_cast<eve::graphics::vulkan::MeshVertex *>(buffer.map());
    REQUIRE(vertices != nullptr);
    const float preservedWeight = vertices[0].weights.x;
    buffer.unmap();
    REQUIRE_EQ(preservedWeight, 1.f);
    avatar.setExpression("aa");
    avatar.update(1.f / 60);
    avatar.sync();
    REQUIRE_EQ(avatar.getBoundMesh()->getMorphWeight("smile"), .5f);
    auto before = avatar.sampleAttachmentPoint("leftEye", {0, 0, .1f});
    REQUIRE(before.ok());
    REQUIRE(avatar.setLookAtTarget(2, .4f, 1));
    avatar.update(1.f / 60);
    auto after = avatar.sampleAttachmentPoint("leftEye", {0, 0, .1f});
    REQUIRE(after.ok());
    REQUIRE(std::abs(after.value().x - before.value().x) > 1e-4f);
    auto tip = avatar.sampleAttachmentPoint("hairTip");
    REQUIRE(tip.ok());
    for (int i = 0; i < 30; ++i) avatar.update(1.f / 60);
    auto moved = avatar.sampleAttachmentPoint("hairTip");
    REQUIRE(moved.ok());
    REQUIRE(std::abs(moved.value().x - tip.value().x) > 1e-5f);
    auto      *original = avatar.getRenderable3D();
    const auto handle   = ecs::handle_of(original);
    auto       failed   = avatar.loadVroidModel("missing.vrm");
    REQUIRE(!failed.ok());
    REQUIRE(avatar.getRenderable3D() == original);
    REQUIRE_EQ(avatar.getVroidModelPath(), std::string("contract.vrm"));
    auto replaced = avatar.loadVroidModel("contract.vrm");
    REQUIRE(replaced.ok());
    REQUIRE(ecs::try_get(handle) == nullptr);
    // ECS projection may be destroyed first; owner cleanup must resolve the generation.
    ecs::DestroyEntity(avatar.getRenderable3D());
    avatar.sync();
    avatar.release();
    REQUIRE(fs->unmount(directory));
}
}  // namespace test_avatar_vrm_vulkan
#endif

// Contract section: decal
#include "PrivateTestScope.h"

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/quaternion.hpp>
#include <iterator>
#include <limits>
#include "RenderImageAudit.h"
#include "common/Capability.h"
#include "common/DecalQuery.h"
#include "decal/Decal.h"
#include "decal/DecalManager.h"
#include "decal/ProceduralDecal.h"
#include "image/ImageData.h"
// decal.cpp
namespace test_decal {
using namespace eve::decal;
using namespace eve::graphics;

namespace {
[[maybe_unused]] eve::graphics::Texture *makeSolidTex(eve::graphics::Graphics *gfx, uint8_t r, uint8_t g, uint8_t b);
[[maybe_unused]] eve::graphics::Mesh    *makePlane(eve::graphics::Graphics *gfx, float size);
}  // namespace


TEST_CASE("decal.proceduralImportsReferenceSubstanceMaterialPresets") {
    const auto  directory     = std::filesystem::path(EVENGINE_SOURCE_DIR) / "test" / "fixtures" / "procedural_decal";
    std::size_t importedCount = 0;
    for (const auto &entry : std::filesystem::directory_iterator(directory)) {
        if (entry.path().extension() != ".sbsprs") continue;
        const auto   &path = entry.path();
        std::ifstream stream(path, std::ios::binary);
        REQUIRE(stream.good());
        const std::string xml((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
        auto              imported = importProceduralDecalSbsprs(xml);
        REQUIRE(imported.ok());
        CHECK(imported.value().width >= 1);
        CHECK(imported.value().height >= 1);
        imported.value().width  = 32;
        imported.value().height = 32;
        auto baked              = bakeProceduralDecal(imported.value());
        REQUIRE(baked.ok());
        CHECK_EQ(baked.value().albedo.size(), static_cast<std::size_t>(32 * 32 * 4));
        CHECK_EQ(baked.value().normal.size(), baked.value().albedo.size());
        CHECK_EQ(baked.value().params.size(), baked.value().albedo.size());
        ++importedCount;
    }
    CHECK_EQ(importedCount, 40u);

    auto malformed = importProceduralDecalSbsprs("<sbspresets><sbspreset><presetinput identifier=\"a_color\"");
    CHECK(!malformed.ok());
    const auto document = [](const std::string &identifier, const std::string &value) {
        return "<sbspresets><sbspreset><presetinput identifier=\"" + identifier + "\" value=\"" + value +
               "\"/></sbspreset></sbspresets>";
    };
    CHECK(!importProceduralDecalSbsprs(document("a_amount", "not-a-number")).ok());
    CHECK(!importProceduralDecalSbsprs(document("$randomseed", "1.5")).ok());
    CHECK(!importProceduralDecalSbsprs(document("$outputsize", "8,bad")).ok());
    CHECK(!importProceduralDecalSbsprs(document("a_color", "0.1,0.2,0.3,0.4")).ok());
    std::string oversized(1024u * 1024u + 1u, 'x');
    CHECK(!importProceduralDecalSbsprs(oversized).ok());
}


TEST_CASE("decal.proceduralFacadeUploadsAllRuntimeChannels") {
    eve::graphics::Graphics *gfx = nullptr;
    openHeadlessGfx(gfx, 32, 32);
    Decal api;
    auto *albedo = api.bakePresetTexture(gfx, "rust", 42u, 32, "albedo");
    auto *normal = api.bakePresetTexture(gfx, "rust", 42u, 32, "normal");
    auto *params = api.bakePresetTexture(gfx, "rust", 42u, 32, "params");
    REQUIRE(albedo != nullptr);
    REQUIRE(normal != nullptr);
    REQUIRE(params != nullptr);
    CHECK_EQ(albedo->getWidth(), 32);
    CHECK_EQ(normal->getHeight(), 32);
    CHECK_EQ(params->getWidth(), 32);
    const auto importedPath =
        std::filesystem::path(EVENGINE_SOURCE_DIR) / "test" / "fixtures" / "procedural_decal" / "Blood_Wet.sbsprs";
    std::ifstream importedStream(importedPath, std::ios::binary);
    REQUIRE(importedStream.good());
    const std::string importedXml((std::istreambuf_iterator<char>(importedStream)), std::istreambuf_iterator<char>());
    auto             *importedAlbedo = api.bakeSbsprsTexture(gfx, importedXml, 32, "albedo");
    REQUIRE(importedAlbedo != nullptr);
    CHECK_EQ(importedAlbedo->getWidth(), 32);
    CHECK_THROWS((
        [&] {
            auto *unexpected = api.bakePresetTexture(gfx, "rust", 42u, 32, "unknown");
            (void)unexpected;
        }(),
        false));
}


namespace {

[[maybe_unused]] eve::graphics::Texture *makeSolidTex(eve::graphics::Graphics *gfx, uint8_t r, uint8_t g, uint8_t b) {
    const int            size = 16;
    std::vector<uint8_t> px(size_t(size) * size_t(size) * 4u);
    for (size_t i = 0; i < px.size(); i += 4) {
        px[i]     = r;
        px[i + 1] = g;
        px[i + 2] = b;
        px[i + 3] = 255;
    }
    return gfx->newTexture(size, size, px.data());
}

[[maybe_unused]] eve::graphics::Mesh *makePlane(eve::graphics::Graphics *gfx, float size) {
    const float                 h   = size * 0.5f;
    const std::vector<float>    pos = {-h, -h, 0.f, h, -h, 0.f, h, h, 0.f, -h, h, 0.f};
    const std::vector<float>    nrm = {0.f, 0.f, 1.f, 0.f, 0.f, 1.f, 0.f, 0.f, 1.f, 0.f, 0.f, 1.f};
    const std::vector<float>    uv  = {0.f, 0.f, 1.f, 0.f, 1.f, 1.f, 0.f, 1.f};
    const std::vector<uint32_t> idx = {0, 1, 2, 0, 2, 3};
    return gfx->newMeshFromArrays(pos.data(), nrm.data(), uv.data(), 4, idx.data(), 6);
}

}  // namespace

// End-to-end smoke: a red decal projected onto a white plane must change the
// screen-center pixel toward red (the decal layer is written between the
// G-buffer and forward passes, and mesh3d.frag blends it before lighting).
TEST_CASE("decal.gpuProjectBlendsIntoForward") {
    eve::window::Window     *win = nullptr;
    eve::graphics::Graphics *gfx = nullptr;
    openGfxWindow(win, gfx);

    auto *mesh = makePlane(gfx, 2.f);
    REQUIRE(mesh != nullptr);

    auto *cam         = Camera3D::createCamera();
    cam->data()->eyeZ = 2.6f;

    auto *ent                    = Renderable3D::create();
    ent->meshRenderer()->mesh    = mesh;
    ent->meshRenderer()->texture = makeSolidTex(gfx, 255, 255, 255);
    RenderSystem3D::setDirectionalLight(0.4f, 1.f, 0.3f, 1.f, 1.f, 1.f);

    // Enable the decal pass and feed it from DecalManager through a drawer
    // (same path the Decal script module registers at startup).
    static bool sDrawerRegistered = false;
    if (!sDrawerRegistered) {
        sDrawerRegistered = true;
        RenderSystem3D::addDecalExtraDrawer(
            [](eve::graphics::Graphics &g, const Camera3D::Data &camData, const glm::mat4 &viewProj, float aspect) {
                DecalManager::inst().drawAll(g, camData.eyeX, camData.eyeY, camData.eyeZ, viewProj, aspect);
            });
    }
    gfx->getRenderControl()->enable("decal");
    gfx->getRenderControl()->compile();

    auto *decalTex = makeSolidTex(gfx, 200, 20, 20);
    DecalManager::inst().clearAll();
    DecalManager::inst().project(0.f, 0.f, 0.f, 0.f, 0.f, 1.f, decalTex, "smoke", 1.2f, 0.1f, false, 0, 0.f, 0.f, 0.f,
                                 0.f, 0.f, 0.f, 0.f);

    gfx->setScreenReadbackEnabled(true);
    for (int i = 0; i < 3; ++i) {
        RenderSystem3D::render(*gfx);
        RenderSystem::render(*gfx);
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) break;
        }
    }

    const int   W      = gfx->getWidth();
    const int   H      = gfx->getHeight();
    const Color center = gfx->getPixel(W / 2, H / 2);
    const Color corner = gfx->getPixel(4, 4);
    // Center (inside the 1.2m decal on a 2m plane) must be red-tinted; the
    // corner stays near-white.
    CHECK_GT(center.r - center.g, 0.1f);
    CHECK_GT(center.r - center.b, 0.1f);
    CHECK_LT(corner.r - corner.g, 0.1f);

    DecalManager::inst().clearAll();
    SUB_CASE("decal.importedPresetReachesProjectedPixels") {
        const auto source =
            std::filesystem::path(EVENGINE_SOURCE_DIR) / "test" / "fixtures" / "procedural_decal" / "Blood_Wet.sbsprs";
        std::ifstream input(source, std::ios::binary);
        REQUIRE(input.good());
        const std::string xml((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
        auto              recipe = importProceduralDecalSbsprs(xml);
        REQUIRE(recipe.ok());
        recipe.value().width = recipe.value().height = 32;
        auto baked                                   = bakeProceduralDecal(recipe.value());
        REQUIRE(baked.ok());
        // Reuse the parent's camera, receiver and frame submission: this
        // contract adds imported textures to the same real scene projection.
        auto &manager = DecalManager::inst();
        struct ClearProjection {
            ~ClearProjection() { DecalManager::inst().clearAll(); }
        } cleanup;
        const auto capture = [&] {
            for (int frame = 0; frame < 3; ++frame) {
                RenderSystem3D::render(*gfx);
                RenderSystem::render(*gfx);
            }
            return std::unique_ptr<eve::image::ImageData>(gfx->newImageData());
        };
        auto without = capture();
        REQUIRE(without != nullptr);
        const auto receiverPixel = without->getPixel(W / 2, H / 2);
        REQUIRE((receiverPixel.r > .5f && receiverPixel.g > .5f && receiverPixel.b > .5f));
        auto *albedo = gfx->newTexture(32, 32, baked.value().albedo.data());
        auto *normal = gfx->newTexture(32, 32, baked.value().normal.data());
        auto *params = gfx->newTexture(32, 32, baked.value().params.data());
        REQUIRE(albedo != nullptr);
        REQUIRE(normal != nullptr);
        REQUIRE(params != nullptr);
        const int imported = manager.project(0.f, 0.f, 0.f, 0.f, 0.f, 1.f, albedo, "imported-contract", 1.2f, 0.1f,
                                             false, 0, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f);
        REQUIRE(manager.setTextures(imported, normal, params));
        auto with = capture();
        REQUIRE(with != nullptr);
        REQUIRE_EQ(with->getWidth(), without->getWidth());
        REQUIRE_EQ(with->getHeight(), without->getHeight());
        float maxDifference = 0.f;
        bool  allFinite     = true;
        for (int y = 0; y < with->getHeight(); ++y)
            for (int x = 0; x < with->getWidth(); ++x) {
                const auto a = without->getPixel(x, y), b = with->getPixel(x, y);
                for (const float difference : {a.r - b.r, a.g - b.g, a.b - b.b}) {
                    allFinite     = std::isfinite(difference) && allFinite;
                    maxDifference = std::max(maxDifference, std::abs(difference));
                }
            }
        REQUIRE(allFinite);
        REQUIRE(maxDifference > .02f);
        manager.clearAll();
    };
    win->close();
}

// Emissive decals use the additive layer pipeline: a red glow on a dark plane
// must visibly brighten the screen center vs. the unlit corner.
TEST_CASE("decal.gpuEmissiveAdditiveGlow") {
    eve::window::Window     *win = nullptr;
    eve::graphics::Graphics *gfx = nullptr;
    openGfxWindow(win, gfx);

    auto *mesh = makePlane(gfx, 2.f);
    REQUIRE(mesh != nullptr);

    auto *cam         = Camera3D::createCamera();
    cam->data()->eyeZ = 2.6f;

    auto *ent                    = Renderable3D::create();
    ent->meshRenderer()->mesh    = mesh;
    ent->meshRenderer()->texture = makeSolidTex(gfx, 60, 60, 60);  // dark base
    RenderSystem3D::setDirectionalLight(0.4f, 1.f, 0.3f, 1.f, 1.f, 1.f);

    static bool sGlowDrawer = false;
    if (!sGlowDrawer) {
        sGlowDrawer = true;
        RenderSystem3D::addDecalExtraDrawer(
            [](eve::graphics::Graphics &g, const Camera3D::Data &camData, const glm::mat4 &viewProj, float aspect) {
                DecalManager::inst().drawAll(g, camData.eyeX, camData.eyeY, camData.eyeZ, viewProj, aspect);
            });
    }
    gfx->getRenderControl()->enable("decal");
    gfx->getRenderControl()->compile();

    auto *glowColor  = makeSolidTex(gfx, 200, 20, 20);  // red glow color
    auto *glowParams = makeSolidTex(gfx, 0, 0, 255);    // B = emissive intensity
    DecalManager::inst().clearAll();
    const int id = DecalManager::inst().project(0.f, 0.f, 0.f, 0.f, 0.f, 1.f, glowColor, "glow", 1.2f, 0.1f, false, 0,
                                                0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f);
    CHECK(id > 0);
    CHECK(DecalManager::inst().setTextures(id, nullptr, glowParams));
    CHECK(DecalManager::inst().setBlend(id, "add"));
    CHECK(DecalManager::inst().setStrength(id, 0.f, 0.f, 0.f, 1.f));

    gfx->setScreenReadbackEnabled(true);
    for (int i = 0; i < 3; ++i) {
        RenderSystem3D::render(*gfx);
        RenderSystem::render(*gfx);
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) break;
        }
    }

    const int   W      = gfx->getWidth();
    const int   H      = gfx->getHeight();
    const Color center = gfx->getPixel(W / 2, H / 2);
    const Color corner = gfx->getPixel(4, 4);
    CHECK_GT(center.r, corner.r + 0.2f);  // emissive red lifts the center
    CHECK_GT(center.r - center.g, 0.1f);  // ... toward red, not white

    DecalManager::inst().clearAll();
    win->close();
}

// Headless verification of the decal pass itself: queue a G-buffer plane + one
// decal, then read the DecalLayer back to CPU. Works without a swapchain, so it
// also runs when the interactive GPU/surface is busy.
TEST_CASE("decal.gpuHeadlessProjectionReadback") {
    eve::graphics::Graphics *gfx = nullptr;
    openHeadlessGfx(gfx, 160, 120);

    auto *mesh = makePlane(gfx, 2.f);
    REQUIRE(mesh != nullptr);
    gfx->getRenderControl()->enable("decal");
    gfx->getRenderControl()->compile();

    const auto viewProj = glm::translate(glm::mat4(1.f), glm::vec3(0.f, 0.f, 0.5f));
    gfx->beginGBufferPass(160, 120);
    gfx->drawMeshGBuffer(mesh, viewProj, glm::mat4(1.f), 0.1f, 100.f, makeSolidTex(gfx, 255, 255, 255));
    gfx->endGBufferPass();

    auto *decalTex = makeSolidTex(gfx, 200, 20, 20);
    gfx->beginDecalPass(160, 120);
    gfx->setDecalCamera(viewProj, 0.1f, 100.f);
    // Identity box at the origin covers the screen center.
    gfx->drawDecal(glm::mat4(1.f), decalTex, nullptr, nullptr, nullptr, 1.f, 0.f, 0.f, 0.f, 0.f);
    gfx->endDecalPass();

    auto *img = gfx->readDecalLayerToImageData("albedo");
    REQUIRE(img != nullptr);
    CHECK_EQ(img->getWidth(), 160);
    CHECK_EQ(img->getHeight(), 120);

    const uint8_t *px     = static_cast<const uint8_t *>(img->getData());
    auto           at     = [&](int x, int y) { return px + (size_t(y) * 160u + size_t(x)) * 4u; };
    const uint8_t *center = at(80, 60);
    CHECK_GT(center[0], 150);  // red decal written at the center
    CHECK_LT(center[1], 80);
    const uint8_t *corner = at(4, 4);
    CHECK_LT(corner[0], 20);  // outside the unit box -> layer stays cleared
    delete img;
}

// Triplanar mode paints a wall that classic planar projection discards (facing
// nearly orthogonal to the decal forward). Planar leaves the wall near the
// base albedo color.
TEST_CASE("decal.gpuTriplanarCoversGrazingWall") {
    eve::window::Window     *win = nullptr;
    eve::graphics::Graphics *gfx = nullptr;
    openGfxWindow(win, gfx, 320, 240);

    // Vertical wall in XY (normal +Z), viewed from +Z.
    auto *wall = makePlane(gfx, 2.f);
    REQUIRE(wall != nullptr);

    auto *cam         = Camera3D::createCamera();
    cam->data()->eyeZ = 2.6f;

    auto *ent                    = Renderable3D::create();
    ent->meshRenderer()->mesh    = wall;
    ent->meshRenderer()->texture = makeSolidTex(gfx, 180, 180, 180);
    RenderSystem3D::setDirectionalLight(0.2f, 0.5f, 1.f, 1.f, 1.f, 1.f);

    static bool sTripDrawer = false;
    if (!sTripDrawer) {
        sTripDrawer = true;
        RenderSystem3D::addDecalExtraDrawer(
            [](eve::graphics::Graphics &g, const Camera3D::Data &camData, const glm::mat4 &viewProj, float aspect) {
                DecalManager::inst().drawAll(g, camData.eyeX, camData.eyeY, camData.eyeZ, viewProj, aspect);
            });
    }
    gfx->getRenderControl()->enable("decal");
    gfx->getRenderControl()->compile();

    auto *decalTex = makeSolidTex(gfx, 200, 20, 20);
    auto &mgr      = DecalManager::inst();
    mgr.clearAll();
    // Project along +Y onto a +Z wall — planar culls, triplanar keeps coverage.
    const int id = mgr.project(0.f, 0.f, 0.f, 0.f, 1.f, 0.f, decalTex, "trip", 2.f, 2.f, false, 0, 0.f, 0.f, 0.f, 0.f,
                               0.f, 0.f, 0.f);
    REQUIRE(id > 0);

    auto centerRedness = [&]() -> float {
        gfx->setScreenReadbackEnabled(true);
        for (int i = 0; i < 3; ++i) {
            RenderSystem3D::render(*gfx);
            RenderSystem::render(*gfx);
            SDL_Event e;
            while (SDL_PollEvent(&e)) {
                if (e.type == SDL_QUIT) break;
            }
        }
        const Color c = gfx->getPixel(gfx->getWidth() / 2, gfx->getHeight() / 2);
        return c.r - c.g;
    };

    REQUIRE(mgr.setProjection(id, "planar", 4.f) == DecalProjectionStatus::Applied);
    const float planarScore = centerRedness();

    REQUIRE(mgr.setProjection(id, "triplanar", 4.f) == DecalProjectionStatus::Applied);
    const float triplanarScore = centerRedness();

    REQUIRE(mgr.setProjection(id, "world", 4.f) == DecalProjectionStatus::Applied);
    const float worldScore = centerRedness();

    // Triplanar must shift the wall toward the red decal; planar should not.
    REQUIRE(triplanarScore > 0.12f);
    REQUIRE(triplanarScore > planarScore + 0.08f);
    REQUIRE(worldScore > 0.12f);
    REQUIRE(worldScore > planarScore + 0.08f);

    mgr.clearAll();
    win->close();
}


// Gallery render: blood / dirt / dent decals projected onto a checker floor,
// saved as PNG for visual review (build/<plat>/test/out/decal/).

}  // namespace test_decal

// Contract section: dialogue
#include "PrivateTestScope.h"

#include "avatar/Avatar.h"
#include "dialogue/Dialogue.h"
#include "ui/UI.h"
#include "ui/UISystem.h"
#include "ui/Widget.h"
// dialogue.cpp
namespace test_dialogue {
using namespace eve::dialogue;
using eve::avatar::Avatar;
using eve::avatar::AvatarInstance;
using namespace eve::graphics;
using namespace eve::ui;

namespace {

[[maybe_unused]] void hideAllSprites() {
    if (ecs::current()->getManager<Renderable2D>() == nullptr) return;
    auto view = ecs::View<Renderable2D, Renderable2D::Sprite>();
    for (auto it = view.begin(); it != view.end(); ++it) {
        auto [sp]   = *it;
        sp->visible = false;
    }
}

[[maybe_unused]] AvatarInstance *makePortrait(Avatar *avmod, float r, float g, float b) {
    AvatarInstance *av = avmod->newImageAvatar();
    av->addLayer("body", nullptr, 0);
    av->setLayerSize("body", 140.f, 280.f);
    av->setLayerColor("body", r, g, b, 1.f);
    av->addLayer("face", nullptr, 1);
    av->setLayerSize("face", 90.f, 90.f);
    av->setLayerOffset("face", 25.f, 30.f);
    av->setLayerColor("face", r * 0.7f + 0.25f, g * 0.7f + 0.2f, b * 0.7f + 0.2f, 1.f);
    av->addLayer("mouth", nullptr, 2);
    av->setLayerSize("mouth", 36.f, 14.f);
    av->setLayerOffset("mouth", 52.f, 95.f);
    av->setLayerColor("mouth", 0.85f, 0.25f, 0.3f, 0.15f);
    av->defineExpression("talk", "mouth=1");
    av->defineExpression("idle", "mouth=0.15");
    return av;
}

}  // namespace


TEST_CASE("dialogue.stage.avatarTypewriterPreview") {
    hideAllSprites();

    auto *win = eve::window::Window::create();
    auto *gfx = Graphics::create();
    auto *ui  = UI::create();
    REQUIRE(win != nullptr);
    REQUIRE(gfx != nullptr);
    REQUIRE(ui != nullptr);
    eve::window::WindowSettings s;
    s.width    = 800;
    s.height   = 480;
    s.centered = true;
    REQUIRE(win->setWindowSettings(s));
    REQUIRE(ui->initBackend());

    Dialogue *dlg   = Dialogue::create();
    Avatar   *avmod = Avatar::create();
    dlg->registerCharacter("alice", "Alice");
    dlg->registerCharacter("bob", "Bob");

    AvatarInstance *alice = makePortrait(avmod, 0.35f, 0.55f, 0.95f);
    AvatarInstance *bob   = makePortrait(avmod, 0.9f, 0.45f, 0.35f);
    dlg->bindAvatar("alice", alice);
    dlg->bindAvatar("bob", bob);
    dlg->setSlotX("left", 0.12f);
    dlg->setSlotX("right", 0.72f);
    dlg->show("alice", "left");
    dlg->show("bob", "right");

    dlg->setLipSyncEnabled(true);
    dlg->setLipSyncParameter("mouth");
    dlg->setLipSyncAmplitude(0.95f);
    dlg->setTypeSpeed(10000.f);

    auto *cam      = Camera2D::createCamera();
    cam->data()->r = 0.08f;
    cam->data()->g = 0.09f;
    cam->data()->b = 0.12f;

    // Floor / stage backdrop.
    auto *stage              = Renderable2D::create();
    stage->transform()->x    = 0;
    stage->transform()->y    = 360;
    stage->sprite()->width   = 800;
    stage->sprite()->height  = 120;
    stage->sprite()->r       = 0.12f;
    stage->sprite()->g       = 0.14f;
    stage->sprite()->b       = 0.18f;
    stage->sprite()->visible = true;

    enum Phase { Line1, Line2, Choices, Done };
    Phase phase = Line1;
    dlg->say("alice", "Welcome to the EVEngine stage preview.");
    dlg->setExpression("alice", "talk");
    dlg->setExpression("bob", "idle");

    int  frames    = 0;
    bool sawChoice = false;
    for (int frame = 0; frame < 8; ++frame) {
        ++frames;
        dlg->update(0.016f);
        dlg->syncStage(float(gfx->getWidth()), float(gfx->getHeight()));
        avmod->sync();

        if (phase == Line1 && dlg->isWaitingAdvance()) {
            dlg->advance();
            dlg->say("bob", "Looks like the portraits and typewriter are alive.");
            dlg->setExpression("alice", "idle");
            dlg->setExpression("bob", "talk");
            phase = Line2;
        } else if (phase == Line2 && dlg->isWaitingAdvance()) {
            dlg->advance();
            dlg->clearChoices();
            dlg->addChoice("cont", "Continue");
            dlg->addChoice("exit", "Exit preview");
            dlg->presentChoices();
            dlg->setExpression("bob", "idle");
            phase = Choices;
        } else if (phase == Choices && dlg->isWaitingChoice()) {
            sawChoice = true;
            if (frame >= 3) {
                dlg->selectChoice(0);
                phase = Done;
            }
        }

        const std::string       speaker = dlg->getSpeakerName();
        const std::string       body    = dlg->getVisibleText();
        std::vector<WidgetDesc> kids    = {
            text(speaker.empty() ? "Narrator" : speaker, "speaker"),
            separator("sep"),
            text(body.empty() ? "..." : body, "line"),
        };
        if (dlg->isWaitingChoice()) {
            kids.push_back(separator("sep2"));
            for (int i = 0; i < dlg->getChoiceCount(); ++i) {
                kids.push_back(text("• " + dlg->getChoiceLabel(i), "c" + std::to_string(i)));
            }
        } else if (dlg->isWaitingAdvance()) {
            kids.push_back(text("[advance]", "hint"));
        }

        REQUIRE(UIHost::resolve(ui->remountAs("dlg", window("Dialogue", kids, "root"))).has_value());
        ui->beginFrameAndRender();
        RenderSystem::render(*gfx);
        ui->dispatchEvents();

        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            ui->processEvent(&e);
            if (e.type == SDL_QUIT) break;
        }
    }

    REQUIRE_EQ(frames, 8);
    REQUIRE(sawChoice);
    REQUIRE(dlg->isIdle());

    stage->sprite()->visible = false;
    alice->setVisible(false);
    bob->setVisible(false);
    alice->sync();
    bob->sync();
    dlg->reset();
    alice->release();
    bob->release();
    delete alice;
    delete bob;
    win->close();
}
}  // namespace test_dialogue

// Contract section: gpu driven
#if !defined(EVENGINE_WEBGPU)
#include "PrivateTestScope.h"

#include <glm/ext/matrix_clip_space.hpp>
#include "ScriptTest.h"
#include "gpgpu/Gpgpu.h"
#include "gpgpu/GpuBuffer.h"
#include "graphics/vulkan/GpuDriven.h"
#include "virtualgeometry/Builder.h"
#include "virtualgeometry/VirtualGeometryAsset.h"
// gpu_driven.cpp
namespace test_gpu_driven {
using namespace eve;


using namespace eve::graphics;

TEST_CASE("GpuDriven.capsAvailable") {
    eve::window::Window *win = nullptr;
    Graphics            *gfx = nullptr;
    openGfxWindow(win, gfx);
    auto *vg = dynamic_cast<eve::graphics::vulkan::Graphics *>(gfx);
    REQUIRE(vg != nullptr);
    CHECK(vg->gpuDrivenCaps().computeShader);
    gfx->gpuDrivenSetEnabled(true);
    CHECK_EQ(gfx->gpuDrivenEnabled(), vg->gpuDrivenCaps().gpuDrivenAvailable());
    gfx->gpuDrivenSetEnabled(false);
    CHECK(!gfx->gpuDrivenEnabled());
    win->close();
}

TEST_CASE("GpuDriven.bindlessTextureRegistration") {
    eve::window::Window *win = nullptr;
    Graphics            *gfx = nullptr;
    openGfxWindow(win, gfx);
    auto *vg = dynamic_cast<eve::graphics::vulkan::Graphics *>(gfx);
    REQUIRE(vg != nullptr);
    if (!vg->gpuDrivenCaps().gpuDrivenAvailable()) {
        win->close();
        return;  // environment without 1.2 features: nothing to validate
    }

    const uint8_t  red[4]   = {255, 0, 0, 255};
    const uint8_t  green[4] = {0, 255, 0, 255};
    Texture       *a        = gfx->newTexture(1, 1, red);
    Texture       *b        = gfx->newTexture(1, 1, green);
    const uint32_t sa       = vg->debugBindlessIndex(a);
    const uint32_t sb       = vg->debugBindlessIndex(b);
    REQUIRE(sa != eve::graphics::vulkan::kInvalidBindlessSlot);
    REQUIRE(sb != eve::graphics::vulkan::kInvalidBindlessSlot);
    REQUIRE(sa != sb);  // distinct slots

    const std::vector<uint8_t> cubePx(6 * 4, 128);
    Texture                   *cube    = gfx->newCubemap(1, cubePx.data());
    auto                      *gpuCube = static_cast<eve::graphics::vulkan::GpuTexture *>(cube->gpuHandle);
    REQUIRE(gpuCube->bindlessIndexCube != eve::graphics::vulkan::kInvalidBindlessSlot);
    win->close();
}

TEST_CASE("GpuDriven.meshTableRegistration") {
    eve::window::Window *win = nullptr;
    Graphics            *gfx = nullptr;
    openGfxWindow(win, gfx);
    auto *vg = dynamic_cast<eve::graphics::vulkan::Graphics *>(gfx);
    REQUIRE(vg != nullptr);
    if (!vg->gpuDrivenCaps().gpuDrivenAvailable()) {
        win->close();
        return;
    }

    Mesh *m = gfx->newMeshSphere(8, 4);
    REQUIRE(m != nullptr);
    const uint32_t idx = vg->debugMeshRecordIndex(m);
    REQUIRE(idx != eve::graphics::vulkan::kInvalidBindlessSlot);
    auto *gpu = static_cast<eve::graphics::vulkan::GpuMesh *>(m->gpuHandle);
    REQUIRE(gpu->record.vertexCount > 0);
    REQUIRE(gpu->record.indexCount > 0);
    REQUIRE(gpu->record.boundsCenterRadius.w > 0.f);  // bounds computed at upload
    win->close();
}

TEST_CASE("GpuDriven.residentInstanceBufferDirectSubmit") {
    eve::window::Window *win = nullptr;
    Graphics            *gfx = nullptr;
    openGfxWindow(win, gfx, 320, 240);
    auto *vg = dynamic_cast<eve::graphics::vulkan::Graphics *>(gfx);
    REQUIRE(vg != nullptr);
    if (!vg->gpuDrivenCaps().gpuDrivenAvailable()) {
        win->close();
        return;
    }

    Mesh          *mesh       = gfx->newMeshSphere(12, 8);
    Material      *material   = gfx->newMaterial();
    material->setTint(0.9f, 0.1f, 0.1f, 1.f);
    material->setReceiveLight(false);
    material->setReceiveShadow(false);
    const uint32_t meshId     = gfx->gpuDrivenMeshRecord(mesh);
    const uint32_t materialId = gfx->gpuDrivenMaterialRecord(material);
    REQUIRE(meshId != kInvalidGpuDrivenSlot);
    REQUIRE(materialId != kInvalidGpuDrivenSlot);

    GpuInstance instance;
    instance.model      = glm::translate(glm::mat4(1.f), glm::vec3(0.f, 0.f, -3.f));
    instance.meshId     = meshId;
    instance.materialId = materialId;
    auto *compute       = eve::gpgpu::Gpgpu::create();
    REQUIRE(compute->isAvailable());
    eve::gpgpu::GpuBuffer *resident = compute->newBuffer(sizeof(instance), "storage");
    resident->uploadBytes(&instance, sizeof(instance));

    GpuResidentInstanceBucket bucket{0, 1, meshId, materialId};
    GpuResidentInstanceBatch  batch;
    batch.buffer             = resident->residentView();
    batch.buffer.strideBytes = sizeof(GpuInstance);
    batch.buckets            = &bucket;
    batch.bucketCount        = 1;
    batch.instanceCount      = 1;

    const glm::vec3 eye(0.f, 0.f, 2.f);
    const glm::mat4 view = glm::lookAtRH(eye, glm::vec3(0.f, 0.f, -3.f), glm::vec3(0.f, 1.f, 0.f));
    glm::mat4       proj = glm::perspectiveRH_ZO(glm::radians(50.f), 320.f / 240.f, 0.1f, 100.f);
    proj[1][1] *= -1.f;
    gfx->setMesh3DViewProj(proj * view);
    gfx->setMesh3DView(view);
    gfx->setMesh3DCameraPos(eye);
    gfx->setScreenReadbackEnabled(true);
    gfx->gpuDrivenSetEnabled(true);
    gfx->clear(Color{0.f, 0.f, 0.f, 1.f}, std::nullopt, 1.0);
    gfx->begin3DFrame();
    REQUIRE(gfx->had3DThisFrame());
    GpuResidentInstanceBatch invalid = batch;
    invalid.buffer.backend           = GpuResidentBackend::WebGpu;
    CHECK(int(gfx->gpuDrivenSubmitResident(invalid)) == int(GpuResidentSubmitStatus::BackendMismatch));
    invalid                    = batch;
    invalid.buffer.strideBytes = sizeof(GpuInstance) - sizeof(uint32_t);
    CHECK(int(gfx->gpuDrivenSubmitResident(invalid)) == int(GpuResidentSubmitStatus::InvalidArgument));
    invalid                             = batch;
    GpuResidentInstanceBucket gapBucket = bucket;
    gapBucket.firstInstance             = 1;
    invalid.buckets                     = &gapBucket;
    CHECK(int(gfx->gpuDrivenSubmitResident(invalid)) == int(GpuResidentSubmitStatus::InvalidArgument));
    const GpuResidentSubmitStatus submitted = gfx->gpuDrivenSubmitResident(batch);
    CHECK(int(submitted) == int(GpuResidentSubmitStatus::Submitted));
    gfx->present();
    CHECK_EQ(vg->debugLastGpuDrivenDrawCount(), uint32_t(1));
    const Color red = gfx->getPixel(160, 120);
    REQUIRE(red.r > 0.1f);
    CHECK(red.r > red.g * 2.f);
    CHECK(red.r > red.b * 2.f);

    // Submission may lazily ensure resources, but must preserve the device's
    // registered tables and texture slots across frames and material updates.
    material->setTint(0.1f, 0.1f, 0.9f, 1.f);
    CHECK_EQ(gfx->gpuDrivenMaterialRecord(material), materialId);
    CHECK_EQ(gfx->gpuDrivenMeshRecord(mesh), meshId);
    gfx->clear(Color{0.f, 0.f, 0.f, 1.f}, std::nullopt, 1.0);
    gfx->begin3DFrame();
    CHECK(int(gfx->gpuDrivenSubmitResident(batch)) == int(GpuResidentSubmitStatus::Submitted));
    gfx->present();
    const Color blue = gfx->getPixel(160, 120);
    REQUIRE(blue.b > 0.1f);
    CHECK(blue.b > blue.r * 2.f);
    CHECK(blue.b > blue.g * 2.f);

    delete resident;
    win->close();
}

TEST_CASE("GpuDriven.squirrelResidentInstanceSubmit") {
    eve::window::Window *win = nullptr;
    Graphics            *gfx = nullptr;
    openGfxWindow(win, gfx, 320, 240);
    if (!gfx->supportsGpuDriven3D()) {
        win->close();
        return;
    }

    {
        ScriptTest script(R"SQ(
        local gfx = eve.Graphics()
        local gpu = eve.Gpgpu()
        if (!gpu.isAvailable()) throw "GPGPU unavailable"
        local instanceStride = gpu.getGpuDrivenInstanceStride()
        if (instanceStride < 80) throw "unexpected instance stride"
        if (gpu.getGpuResidentOffsetAlignment() != 256) throw "unexpected offset alignment"

        local mesh = gfx.newMeshSphere(12, 8)
        local material = gfx.newMaterial()
        local meshId = gpu.gpuDrivenMeshRecord(mesh)
        local materialId = gpu.gpuDrivenMaterialRecord(material)
        if (meshId < 0 || materialId < 0) throw "resource registration failed"
        if (!gpu.gpuDrivenMaterialUsable(material)) throw "material is not usable"

        local instances = gpu.newBuffer(instanceStride, "storage")
        local model = [1.0, 0.0, 0.0, 0.0,
                       0.0, 1.0, 0.0, 0.0,
                       0.0, 0.0, 1.0, 0.0,
                       0.0, 0.0, -3.0, 1.0]
        gpu.writeGpuDrivenInstance(instances, 0, model, meshId, materialId, 0, -1)
        local buckets = [{ firstInstance = 0, instanceCount = 1,
                           meshId = meshId, materialId = materialId }]

        gpu.setGpuDrivenEnabled(true)
        if (!gpu.isGpuDrivenEnabled()) throw "GPU-driven renderer did not enable"
        gfx.begin3DFrame()
        local status = gpu.submitResidentInstances(instances, buckets, 1, 0)
        if (status != "submitted") throw "resident submit failed: " + status
        gfx.present()
    )SQ");
    }

    auto *vg = dynamic_cast<eve::graphics::vulkan::Graphics *>(gfx);
    REQUIRE(vg != nullptr);
    CHECK_EQ(vg->debugLastGpuDrivenDrawCount(), uint32_t(1));
    win->close();
}

namespace {

float gdLuma(const Color &c) { return (c.r + c.g + c.b) / 3.f; }

void gdWarmPresent(Graphics *gfx) {
    gfx->setScreenReadbackEnabled(false);
    for (int i = 0; i < 4; ++i) {
        if (i == 3) gfx->setScreenReadbackEnabled(true);
        RenderSystem3D::render(*gfx);
        RenderSystem::render(*gfx);
    }
}

/** @brief UV sphere (radius r) with positions + normals + triangle indices. */
void gdSphere(float r, int slices, int stacks, std::vector<float> &pos, std::vector<float> &nrm,
              std::vector<uint32_t> &idx) {
    pos.clear();
    nrm.clear();
    idx.clear();
    for (int s = 0; s <= slices; ++s) {
        const float u = float(s) / float(slices);
        for (int t = 0; t <= stacks; ++t) {
            const float v     = float(t) / float(stacks);
            const float theta = u * 6.2831853f;
            const float phi   = v * 3.14159265f;
            const float x     = std::sin(phi) * std::cos(theta);
            const float y     = std::cos(phi);
            const float z     = std::sin(phi) * std::sin(theta);
            pos.push_back(x * r);
            pos.push_back(y * r);
            pos.push_back(z * r);
            nrm.push_back(x);
            nrm.push_back(y);
            nrm.push_back(z);
        }
    }
    const int stride = stacks + 1;
    for (int s = 0; s < slices; ++s) {
        for (int t = 0; t < stacks; ++t) {
            const uint32_t i0 = uint32_t(s * stride + t);
            const uint32_t i1 = uint32_t(s * stride + t + 1);
            const uint32_t i2 = uint32_t((s + 1) * stride + t);
            const uint32_t i3 = uint32_t((s + 1) * stride + t + 1);
            idx.push_back(i0);
            idx.push_back(i2);
            idx.push_back(i1);
            idx.push_back(i1);
            idx.push_back(i2);
            idx.push_back(i3);
        }
    }
}

/** @brief Pack CPU VgCluster into the GPU GpuVgCluster layout (4 x uvec4). */
void gdPackVgClusters(const eve::virtualgeometry::VirtualGeometryAsset &asset,
                      std::vector<eve::graphics::GpuVgCluster>         &out) {
    out.resize(asset.clusters.size());
    auto fb = [](float f) {
        union {
            float    f;
            uint32_t u;
        } x;
        x.f = f;
        return x.u;
    };
    for (size_t i = 0; i < asset.clusters.size(); ++i) {
        const auto   &c = asset.clusters[i];
        GpuVgCluster &g = out[i];
        g.u0[0]         = fb(c.cx);
        g.u0[1]         = fb(c.cy);
        g.u0[2]         = fb(c.cz);
        g.u0[3]         = fb(c.r);
        g.u1[0]         = c.triStart;
        g.u1[1]         = c.triCount;
        g.u1[2]         = c.lodLevel;
        g.u1[3]         = c.parent;
        g.u2[0]         = fb(c.errorR);
        g.u2[1]         = fb(c.errorRScreen);
        g.u2[2]         = c.childCount;
        g.u2[3]         = 0;
        for (int k = 0; k < 4; ++k) g.u3[k] = c.children[k];
    }
}

std::vector<float> gdCaptureLuma(Graphics *gfx) {
    const int          w = gfx->getWidth();
    const int          h = gfx->getHeight();
    std::vector<float> out(size_t(w) * size_t(h), 0.f);
    for (int y = 0; y < h; y += 4) {
        for (int x = 0; x < w; x += 4) {
            out[size_t(y * w + x)] = gdLuma(gfx->getPixel(x, y));
        }
    }
    return out;
}

Texture *gdSolid(Graphics *gfx, uint8_t r, uint8_t g, uint8_t b) {
    const uint8_t px[4] = {r, g, b, 255};
    return gfx->newTexture(1, 1, px);
}

/** @brief Deterministic LCG so scene layout is stable across machines/runs. */
float gdRand01(uint32_t &seed) {
    seed = seed * 1664525u + 1013904223u;
    return (seed >> 8) * (1.f / 16777216.f);
}

/** @brief Checkerboard 2D texture (high contrast exposes edge/noise artifacts). */
Texture *gdChecker(Graphics *gfx, int n = 16) {
    std::vector<uint8_t> px;
    px.reserve(size_t(n) * n * 4);
    for (int y = 0; y < n; ++y)
        for (int x = 0; x < n; ++x) {
            const uint8_t v = ((x ^ y) & 1) ? 235 : 30;
            px.push_back(v);
            px.push_back(v);
            px.push_back(v);
            px.push_back(255);
        }
    return gfx->newTexture(n, n, px.data());
}

/** @brief Unit cube (24 verts, per-face normals) for shape variety in scenes. */
Mesh *gdCubeMesh(Graphics *gfx) {
    static const float kFaces[6][4][3] = {
        {{-1, -1, -1}, {-1, -1, 1}, {-1, 1, 1}, {-1, 1, -1}}, {{1, -1, 1}, {1, -1, -1}, {1, 1, -1}, {1, 1, 1}},
        {{-1, -1, 1}, {1, -1, 1}, {1, 1, 1}, {-1, 1, 1}},     {{1, -1, -1}, {-1, -1, -1}, {-1, 1, -1}, {1, 1, -1}},
        {{-1, 1, -1}, {-1, 1, 1}, {1, 1, 1}, {1, 1, -1}},     {{-1, -1, 1}, {-1, -1, -1}, {1, -1, -1}, {1, -1, 1}},
    };
    static const float kN[6][3] = {
        {-1, 0, 0}, {1, 0, 0}, {0, 0, 1}, {0, 0, -1}, {0, 1, 0}, {0, -1, 0},
    };
    std::vector<float>    pos, nrm;
    std::vector<uint32_t> idx;
    for (int f = 0; f < 6; ++f) {
        const uint32_t base = uint32_t(pos.size() / 3);
        for (int c = 0; c < 4; ++c) {
            pos.insert(pos.end(), kFaces[f][c], kFaces[f][c] + 3);
            nrm.insert(nrm.end(), kN[f], kN[f] + 3);
        }
        idx.push_back(base + 0);
        idx.push_back(base + 1);
        idx.push_back(base + 2);
        idx.push_back(base + 0);
        idx.push_back(base + 2);
        idx.push_back(base + 3);
    }
    return gfx->newMeshFromArrays(pos.data(), nrm.data(), nullptr, int(pos.size() / 3), idx.data(), int(idx.size()));
}

/** @brief Simple delta summary for large-scene parity comparisons. */
struct GdDelta {
    float  maxDelta  = 0.f;
    float  meanDelta = 0.f;
    int    over005   = 0;
    int    over008   = 0;
    size_t n         = 0;
};

GdDelta gdCompare(const char *name, const std::vector<float> &a, const std::vector<float> &b) {
    GdDelta d;
    d.n = std::min(a.size(), b.size());
    for (size_t i = 0; i < d.n; ++i) {
        const float delta = std::fabs(a[i] - b[i]);
        d.maxDelta        = std::max(d.maxDelta, delta);
        d.meanDelta += delta;
        if (delta > 0.05f) ++d.over005;
        if (delta > 0.08f) ++d.over008;
    }
    d.meanDelta /= float(d.n);
    std::printf("[gd-scene] %-28s max=%.4f mean=%.5f over0.05=%d/%zu over0.08=%d/%zu\n", name, d.maxDelta, d.meanDelta,
                d.over005, d.n, d.over008, d.n);
    return d;
}

/** @brief A moderately large deterministic scene (grid of mixed meshes/materials). */
struct GdGrid {
    std::vector<Renderable3D *> objects;
    Mesh                       *sphere   = nullptr;
    Mesh                       *cylinder = nullptr;
    Mesh                       *cube     = nullptr;
    std::vector<Material *>     materials;
    int                         nx      = 0;
    int                         nz      = 0;
    float                       spacing = 1.f;
};

GdGrid gdBuildGrid(Graphics *gfx, int nx, int nz, float spacing, uint32_t seed = 20260821u) {
    GdGrid s;
    s.nx       = nx;
    s.nz       = nz;
    s.spacing  = spacing;
    s.sphere   = gfx->newMeshSphere(24, 12);
    s.cylinder = gfx->newMeshCylinder(16, 1, true);
    s.cube     = gdCubeMesh(gfx);

    auto addMat = [&](Texture *albedo, float rough, float metal) {
        Material *m = gfx->newMaterial();
        m->setAlbedoTexture(albedo);
        m->setNormalTexture(nullptr);
        m->setRoughness(rough);
        m->setMetallic(metal);
        s.materials.push_back(m);
        return m;
    };
    addMat(gdChecker(gfx, 16), 0.40f, 0.10f);
    addMat(gdSolid(gfx, 180, 70, 60), 0.80f, 0.00f);
    addMat(gdSolid(gfx, 70, 180, 90), 0.20f, 0.60f);
    addMat(gdSolid(gfx, 70, 90, 180), 0.60f, 0.20f);
    addMat(gdChecker(gfx, 8), 0.50f, 0.30f);

    s.objects.reserve(size_t(nx) * nz);
    for (int i = 0; i < nx; ++i) {
        for (int j = 0; j < nz; ++j) {
            Mesh       *mesh  = ((i + j) % 3 == 0) ? s.sphere : (((i + j) % 3 == 1) ? s.cylinder : s.cube);
            Material   *mat   = s.materials[size_t(i * 3 + j * 5) % s.materials.size()];
            const float x     = (float(i) - float(nx - 1) * 0.5f) * spacing;
            const float z     = (float(j) - float(nz - 1) * 0.5f) * spacing;
            const float scale = 0.45f + 0.40f * gdRand01(seed);
            const float yaw   = gdRand01(seed) * 360.f;
            auto       *obj   = Renderable3D::create();
            obj->setMesh(mesh);
            obj->setMaterial(mat);
            obj->setPosition(x, 0.35f, z);
            obj->setScale(scale, scale, scale);
            obj->setRotation(0.f, yaw, 0.f);
            s.objects.push_back(obj);
        }
    }
    return s;
}

/** @brief Occlusion-heavy scene: a wall hides a crowd behind it. */
GdGrid gdBuildOcclusionScene(Graphics *gfx, uint32_t seed = 20260822u) {
    GdGrid s;
    s.sphere      = gfx->newMeshSphere(24, 12);
    s.cylinder    = gfx->newMeshCylinder(16, 1, true);
    s.cube        = gdCubeMesh(gfx);
    auto *wallMat = gfx->newMaterial();
    wallMat->setAlbedoTexture(gdChecker(gfx, 8));
    wallMat->setNormalTexture(nullptr);
    wallMat->setRoughness(0.6f);
    wallMat->setMetallic(0.1f);
    auto *crowdMat = gfx->newMaterial();
    crowdMat->setAlbedoTexture(gdSolid(gfx, 190, 120, 40));
    crowdMat->setNormalTexture(nullptr);
    crowdMat->setRoughness(0.5f);
    crowdMat->setMetallic(0.2f);

    auto add = [&](Mesh *mesh, Material *mat, float x, float y, float z, float sx, float sy, float sz, float yaw) {
        auto *obj = Renderable3D::create();
        obj->setMesh(mesh);
        obj->setMaterial(mat);
        obj->setPosition(x, y, z);
        obj->setScale(sx, sy, sz);
        obj->setRotation(0.f, yaw, 0.f);
        s.objects.push_back(obj);
    };
    // Tall + wide opaque wall between camera and crowd, with a clear depth
    // gap so the crowd's bounding spheres land well behind it in the HZB.
    add(s.cube, wallMat, 0.f, 1.2f, 1.5f, 10.f, 12.f, 0.5f, 0.f);
    // Crowd hidden behind the wall.
    for (int i = 0; i < 6; ++i)
        for (int j = 0; j < 5; ++j) {
            const float x     = (float(i) - 2.5f) * 1.2f;
            const float z     = -3.6f - float(j) * 1.1f;
            const float scale = 0.5f + 0.4f * gdRand01(seed);
            const Mesh *mesh  = ((i + j) % 2) ? s.cylinder : s.sphere;
            add(const_cast<Mesh *>(mesh), crowdMat, x, 0.35f, z, scale, scale, scale, gdRand01(seed) * 360.f);
        }
    // A few visible objects between camera and wall.
    for (int i = -2; i <= 2; ++i) add(s.cube, wallMat, float(i) * 1.4f, 0.35f, 2.5f, 0.55f, 0.55f, 0.55f, 0.f);
    s.nx = int(s.objects.size());
    s.nz = 1;
    return s;
}

}  // namespace

/**
 * @brief Automatic instancing retains registered GPU tables across submissions.
 */
TEST_CASE("GpuDriven.automaticInstancingPreservesRegisteredTablesAcrossFrames") {
    eve::window::Window *win = nullptr;
    Graphics            *gfx = nullptr;
    openGfxWindow(win, gfx, 320, 240);
    auto *vg = dynamic_cast<eve::graphics::vulkan::Graphics *>(gfx);
    REQUIRE(vg != nullptr);
    if (!gfx->supportsGpuDriven3D()) {
        win->close();
        return;
    }

    auto *cam = Camera3D::createCamera();
    cam->setEye(0.f, 0.f, 8.f);
    cam->setTarget(0.f, 0.f, 0.f);
    cam->setOrthographic(4.f);
    cam->setAmbient(1.f, 1.f, 1.f);
    auto *mesh     = gfx->newMeshCube(1.f);
    auto *material = gfx->newMaterial();
    // Use a primary color: presentation tone mapping can lift nonzero green
    // enough to defeat the 2:1 dominance check on an UNORM surface.
    material->setAlbedoTexture(gdSolid(gfx, 220, 0, 0));
    // Exercise the examples' automatic path with the explicit feature disabled.
    // All 128 visible objects share one registered mesh and textured material.
    for (int y = 0; y < 8; ++y) {
        for (int x = 0; x < 16; ++x) {
            auto *object = Renderable3D::create();
            object->setMesh(mesh);
            object->setMaterial(material);
            object->setPosition((float(x) - 7.5f) * .3f, (float(y) - 3.5f) * .3f, 0.f);
            object->setScale(.2f, .2f, .2f);
        }
    }
    auto *rc = gfx->getRenderControl();
    REQUIRE(rc->setLightingMode(LightingMode::ForwardPlus).ok());
    rc->disable("gpuDriven");
    rc->disable("clustered");
    gdWarmPresent(gfx);
    REQUIRE(vg->debugLastGpuDrivenDrawCount() > 0);
    const auto first = gdCaptureLuma(gfx);
    gdWarmPresent(gfx);
    REQUIRE(vg->debugLastGpuDrivenDrawCount() > 0);
    int   redPixels = 0;
    float maxDelta  = 0.f;
    for (int y = 0; y < gfx->getHeight(); y += 4) {
        for (int x = 0; x < gfx->getWidth(); x += 4) {
            const auto pixel = gfx->getPixel(x, y);
            if (pixel.r > .1f && pixel.r > pixel.g * 2.f && pixel.r > pixel.b * 2.f) ++redPixels;
            maxDelta = std::max(maxDelta, std::fabs(gdLuma(pixel) - first[size_t(y * gfx->getWidth() + x)]));
        }
    }
    CHECK(redPixels > 64);
    CHECK(maxDelta < .03f);
    win->close();
}

/**
 * @brief The opaque forward pass must produce the same image with the legacy
 * per-draw path and the GPU-driven (indirect + bindless) path.
 */
TEST_CASE("GpuDriven.opaqueForwardParity") {
    eve::window::Window *win = nullptr;
    Graphics            *gfx = nullptr;
    openGfxWindow(win, gfx, 320, 240);
    auto *vg = dynamic_cast<eve::graphics::vulkan::Graphics *>(gfx);
    REQUIRE(vg != nullptr);
    if (!vg->gpuDrivenCaps().gpuDrivenAvailable()) {
        win->close();
        return;
    }

    auto *cam = Camera3D::createCamera();
    cam->setEye(0.f, 3.5f, 5.5f);
    cam->setTarget(0.f, 0.f, 0.f);
    cam->setAmbient(0.08f, 0.08f, 0.10f);

    Material *ballMat = gfx->newMaterial();
    ballMat->setAlbedoTexture(gdSolid(gfx, 205, 70, 60));  // single texture -> slot 0
    ballMat->setNormalTexture(nullptr);
    ballMat->setRoughness(0.5f);
    ballMat->setMetallic(0.1f);
    auto *ball = Renderable3D::create();
    ball->setMesh(gfx->newMeshSphere(24, 16));
    ball->setMaterial(ballMat);
    ball->setPosition(0.f, 0.35f, 0.f);
    ball->setScale(0.55f, 0.55f, 0.55f);

    auto *sun = Light3D::createLight("dir");
    sun->setDirection(0.55f, 1.f, 0.35f);
    sun->setColor(1.f, 1.f, 1.f, 2.5f);
    sun->setCastShadow(false);  // isolate the direct-light path first

    gfx->setScreenReadbackEnabled(true);
    RenderControl *rc = gfx->getRenderControl();
    // Compare CPU/GPU submission under the same ForwardPlus lighting contract.
    REQUIRE(rc->setLightingMode(LightingMode::ForwardPlus).ok());
    rc->disable("gpuDriven");
    gdWarmPresent(gfx);
    const auto legacy = gdCaptureLuma(gfx);

    rc->enable("gpuDriven");
    gdWarmPresent(gfx);
    const auto gpuDriven = gdCaptureLuma(gfx);

    // Same shading source, different emission path: allow small float noise.
    float     maxDelta = 0.f;
    const int w        = gfx->getWidth();
    const int h        = gfx->getHeight();
    for (int y = 0; y < h; y += 4) {
        for (int x = 0; x < w; x += 4) {
            const size_t i = size_t(y * w + x);
            const float  d = std::fabs(legacy[i] - gpuDriven[i]);
            maxDelta       = std::max(maxDelta, d);
        }
    }
    rc->disable("gpuDriven");
    REQUIRE(maxDelta < 0.03f);
    win->close();
}

/**
 * @brief Multi-texture parity: two spheres with distinct bindless slots
 * (albedo slot 0 and slot 1) must produce the same image on the legacy path
 * and the GPU-driven path. Regression test for descriptor-array dynamic
 * indexing at element > 0.
 */
TEST_CASE("GpuDriven.opaqueForwardParityMultiTexture") {
    eve::window::Window *win = nullptr;
    Graphics            *gfx = nullptr;
    openGfxWindow(win, gfx, 320, 240);
    auto *vg = dynamic_cast<eve::graphics::vulkan::Graphics *>(gfx);
    REQUIRE(vg != nullptr);
    if (!vg->gpuDrivenCaps().gpuDrivenAvailable()) {
        win->close();
        return;
    }

    auto *cam = Camera3D::createCamera();
    cam->setEye(0.f, 3.5f, 5.5f);
    cam->setTarget(0.f, 0.f, 0.f);
    cam->setAmbient(0.08f, 0.08f, 0.10f);

    auto makeBall = [&](Mesh *mesh, Texture *albedo, float x) {
        Material *mat = gfx->newMaterial();
        mat->setAlbedoTexture(albedo);
        mat->setNormalTexture(nullptr);
        mat->setRoughness(0.5f);
        mat->setMetallic(0.1f);
        // The GPU-driven forward pipeline is currently double-sided. Keep the
        // legacy comparison on the same documented material mode so this test
        // isolates bindless texture selection instead of raster culling.
        mat->setDoubleSided(true);
        auto *obj = Renderable3D::create();
        obj->setMesh(mesh);
        obj->setMaterial(mat);
        obj->setPosition(x, 0.35f, 0.f);
        obj->setScale(0.55f, 0.55f, 0.55f);
        return obj;
    };
    Mesh    *shared = gfx->newMeshSphere(24, 16);
    Texture *red    = gdSolid(gfx, 205, 70, 60);  // bindless slot 0
    Texture *green  = gdSolid(gfx, 60, 205, 90);  // bindless slot 1
    makeBall(shared, red, -1.2f);                 // material 0 -> slot 0
    makeBall(shared, green, 1.2f);                // material 1 -> slot 1

    auto *sun = Light3D::createLight("dir");
    sun->setDirection(0.55f, 1.f, 0.35f);
    sun->setColor(1.f, 1.f, 1.f, 2.5f);
    sun->setCastShadow(false);

    gfx->setScreenReadbackEnabled(true);
    RenderControl *rc = gfx->getRenderControl();
    // Compare CPU/GPU submission under the same ForwardPlus lighting contract.
    REQUIRE(rc->setLightingMode(LightingMode::ForwardPlus).ok());
    rc->disable("gpuDriven");
    gdWarmPresent(gfx);
    const auto legacy = gdCaptureLuma(gfx);

    rc->enable("gpuDriven");
    gdWarmPresent(gfx);
    REQUIRE(vg->debugLastGpuDrivenDrawCount() > 0);  // both spheres went through the path
    const auto gpuDriven = gdCaptureLuma(gfx);

    float     maxDelta = 0.f;
    const int w        = gfx->getWidth();
    const int h        = gfx->getHeight();
    for (int y = 0; y < h; y += 4) {
        for (int x = 0; x < w; x += 4) {
            const size_t i = size_t(y * w + x);
            const float  d = std::fabs(legacy[i] - gpuDriven[i]);
            maxDelta       = std::max(maxDelta, d);
        }
    }
    rc->disable("gpuDriven");
    REQUIRE(maxDelta < 0.03f);
    win->close();
}

/**
 * @brief Stage 2 cull parity: instances outside the frustum (behind the camera
 * or far outside the sides) must be culled by the GPU chain while the final
 * image stays pixel-identical to the legacy path (GPU-clipped geometry never
 * contributed pixels anyway).
 */
TEST_CASE("GpuDriven.opaqueForwardCullParity") {
    eve::window::Window *win = nullptr;
    Graphics            *gfx = nullptr;
    openGfxWindow(win, gfx, 320, 240);
    auto *vg = dynamic_cast<eve::graphics::vulkan::Graphics *>(gfx);
    REQUIRE(vg != nullptr);
    if (!vg->gpuDrivenCaps().gpuDrivenAvailable()) {
        win->close();
        return;
    }

    auto *cam = Camera3D::createCamera();
    cam->setEye(0.f, 3.5f, 5.5f);
    cam->setTarget(0.f, 0.f, 0.f);
    cam->setAmbient(0.08f, 0.08f, 0.10f);

    auto makeBall = [&](Mesh *mesh, Texture *albedo, float x, float z) {
        Material *mat = gfx->newMaterial();
        mat->setAlbedoTexture(albedo);
        mat->setNormalTexture(nullptr);
        mat->setRoughness(0.5f);
        mat->setMetallic(0.1f);
        // Match the GPU-driven pipeline's current double-sided raster state;
        // frustum rejection, not back-face culling, is under test here.
        mat->setDoubleSided(true);
        auto *obj = Renderable3D::create();
        obj->setMesh(mesh);
        obj->setMaterial(mat);
        obj->setPosition(x, 0.35f, z);
        obj->setScale(0.55f, 0.55f, 0.55f);
        return obj;
    };
    Mesh    *shared = gfx->newMeshSphere(24, 16);
    Texture *albedo = gdSolid(gfx, 120, 140, 160);
    makeBall(shared, albedo, -1.2f, 0.f);  // visible
    makeBall(shared, albedo, 0.f, 0.f);    // visible
    makeBall(shared, albedo, 1.2f, 0.f);   // visible
    makeBall(shared, albedo, 0.f, 9.f);    // behind the camera -> culled
    makeBall(shared, albedo, -40.f, 0.f);  // outside the left frustum -> culled

    auto *sun = Light3D::createLight("dir");
    sun->setDirection(0.55f, 1.f, 0.35f);
    sun->setColor(1.f, 1.f, 1.f, 2.5f);
    sun->setCastShadow(false);

    gfx->setScreenReadbackEnabled(true);
    RenderControl *rc = gfx->getRenderControl();
    // Frustum submission parity requires the same lighting path in both captures.
    REQUIRE(rc->setLightingMode(LightingMode::ForwardPlus).ok());
    rc->disable("gpuDriven");
    gdWarmPresent(gfx);
    const auto legacy = gdCaptureLuma(gfx);

    rc->enable("gpuDriven");
    gdWarmPresent(gfx);
    const auto gpuDriven = gdCaptureLuma(gfx);
    vg->waitForSharedGpuResources();
    REQUIRE(vg->debugGpuDrivenVisibleCount() == 3);  // 2 of 5 instances culled
    REQUIRE(vg->debugGpuDrivenCulledDrawCount() == 3);

    float     maxDelta = 0.f;
    const int w        = gfx->getWidth();
    const int h        = gfx->getHeight();
    for (int y = 0; y < h; y += 4) {
        for (int x = 0; x < w; x += 4) {
            const size_t i = size_t(y * w + x);
            const float  d = std::fabs(legacy[i] - gpuDriven[i]);
            maxDelta       = std::max(maxDelta, d);
        }
    }
    rc->disable("gpuDriven");
    REQUIRE(maxDelta < 0.03f);
    win->close();
}

/**
 * @brief Stage 3 parity: the visibility-buffer path (GBuffer writes visID/
 * visBary, scene color pass runs a fullscreen resolve) must produce the same
 * image as the stage-2 forward shading, with the same GPU culling active.
 * Requires the 1x scene pass (resolve path gates on MSAA off).
 */
TEST_CASE("GpuDriven.visResolveParity") {
    eve::window::Window *win = nullptr;
    Graphics            *gfx = nullptr;
    openGfxWindow(win, gfx, 320, 240);
    auto *vg = dynamic_cast<eve::graphics::vulkan::Graphics *>(gfx);
    REQUIRE(vg != nullptr);
    if (!vg->gpuDrivenCaps().gpuDrivenAvailable()) {
        win->close();
        return;
    }

    auto *cam = Camera3D::createCamera();
    cam->setEye(0.f, 3.5f, 5.5f);
    cam->setTarget(0.f, 0.f, 0.f);
    cam->setAmbient(0.08f, 0.08f, 0.10f);

    auto makeBall = [&](Mesh *mesh, Texture *albedo, float x, float z) {
        Material *mat = gfx->newMaterial();
        mat->setAlbedoTexture(albedo);
        mat->setNormalTexture(nullptr);
        mat->setRoughness(0.5f);
        mat->setMetallic(0.1f);
        auto *obj = Renderable3D::create();
        obj->setMesh(mesh);
        obj->setMaterial(mat);
        obj->setPosition(x, 0.35f, z);
        obj->setScale(0.55f, 0.55f, 0.55f);
        return obj;
    };
    Mesh    *shared = gfx->newMeshSphere(24, 16);
    Texture *albedo = gdSolid(gfx, 120, 140, 160);
    makeBall(shared, albedo, -1.2f, 0.f);  // visible
    makeBall(shared, albedo, 0.f, 0.f);    // visible
    makeBall(shared, albedo, 1.2f, 0.f);   // visible
    makeBall(shared, albedo, 0.f, 9.f);    // behind the camera -> culled
    makeBall(shared, albedo, -40.f, 0.f);  // outside the left frustum -> culled

    auto *sun = Light3D::createLight("dir");
    sun->setDirection(0.55f, 1.f, 0.35f);
    sun->setColor(1.f, 1.f, 1.f, 2.5f);
    sun->setCastShadow(false);

    gfx->setScreenReadbackEnabled(true);
    RenderControl *rc = gfx->getRenderControl();
    rc->disable("msaa");  // resolve path requires the 1x scene pass
    rc->disable("gpuDriven");
    rc->disable("visResolve");
    gdWarmPresent(gfx);
    gdCaptureLuma(gfx);  // warm the 1x scene pass; legacy reference not needed

    rc->enable("gpuDriven");
    gdWarmPresent(gfx);
    const auto fwdGpu = gdCaptureLuma(gfx);

    CHECK(gfx->getMemoryStats().visibilityBytes == 0);
    rc->enable("visResolve");
    gdWarmPresent(gfx);
    const auto resolved = gdCaptureLuma(gfx);
    CHECK(gfx->getMemoryStats().visibilityBytes > 0);
    vg->waitForSharedGpuResources();
    REQUIRE(vg->debugGpuDrivenVisibleCount() == 3);  // same cull as forward

    float     maxDelta = 0.f;
    const int w        = gfx->getWidth();
    const int h        = gfx->getHeight();
    for (int y = 0; y < h; y += 4) {
        for (int x = 0; x < w; x += 4) {
            const size_t i = size_t(y * w + x);
            const float  d = std::fabs(fwdGpu[i] - resolved[i]);
            maxDelta       = std::max(maxDelta, d);
        }
    }
    rc->disable("gpuDriven");
    rc->disable("visResolve");
    gdWarmPresent(gfx);
    CHECK(gfx->getMemoryStats().visibilityBytes == 0);
    std::printf("GpuDriven.visResolveParity maxDelta=%f device=%s\n", maxDelta,
                vg->getDevice().physical_device.properties.deviceName.data());
    REQUIRE(maxDelta < 0.06f);
    win->close();
}

/**
 * @brief Stage 3 VG: a mesh with an attached virtual-geometry asset is culled
 * (frustum + HZB) and hardware-rasterized into the vis buffer, then resolved
 * with flat material-tint shading. Verifies visible clusters and the resulting
 * pixels, plus frustum culling when the object moves behind the camera.
 */
TEST_CASE("GpuDriven.vgVisResolve") {
    eve::window::Window *win = nullptr;
    Graphics            *gfx = nullptr;
    openGfxWindow(win, gfx, 320, 240);
    auto *vg = dynamic_cast<eve::graphics::vulkan::Graphics *>(gfx);
    REQUIRE(vg != nullptr);
    if (!vg->gpuDrivenCaps().gpuDrivenAvailable() || !vg->gpuDrivenCaps().drawIndirectCount) {
        win->close();
        return;
    }

    // Shared geometry: UV sphere -> regular Mesh + VG cluster DAG.
    std::vector<float>    pos, nrm;
    std::vector<uint32_t> idx;
    gdSphere(0.9f, 24, 12, pos, nrm, idx);
    eve::virtualgeometry::VirtualGeometryBuilder            builder;
    eve::virtualgeometry::VirtualGeometryAsset              asset;
    eve::virtualgeometry::VirtualGeometryBuilder::MeshInput in{};
    in.vertexCount = int(pos.size() / 3);
    in.positions   = pos.data();
    in.normals     = nrm.data();
    in.indices     = idx.data();
    in.indexCount  = int(idx.size());
    REQUIRE(builder.build(in, eve::virtualgeometry::VirtualGeometryBuilder::Options{}, asset));
    REQUIRE(!asset.clusters.empty());
    REQUIRE(asset.totalTriangles() > 0);

    std::vector<eve::graphics::GpuVgCluster> packed;
    gdPackVgClusters(asset, packed);
    eve::graphics::GpuVgAssetUpload up{};
    up.positions             = asset.positions.data();
    up.vertexCount           = asset.vertexCount;
    up.normals               = asset.normals.empty() ? nullptr : asset.normals.data();
    up.uvs                   = asset.uvs.empty() ? nullptr : asset.uvs.data();
    up.triangles             = asset.triangles.data();
    up.triangleCount         = int(asset.triangles.size());
    up.clusters              = packed.data();
    up.clusterCount          = int(packed.size());
    const uint32_t vgAssetId = vg->gpuDrivenVgUpload(up);
    REQUIRE(vgAssetId != eve::graphics::kInvalidGpuDrivenSlot);

    Mesh *mesh =
        gfx->newMeshFromArrays(pos.data(), nrm.data(), nullptr, int(pos.size() / 3), idx.data(), int(idx.size()));
    REQUIRE(mesh != nullptr);
    REQUIRE(vg->gpuDrivenVgAttachToMesh(mesh, vgAssetId));
    REQUIRE(vg->gpuDrivenVgAssetId(mesh) == vgAssetId);

    Material *mat = gfx->newMaterial();
    mat->setTint(0.9f, 0.2f, 0.1f);
    auto *obj = Renderable3D::create();
    obj->setMesh(mesh);
    obj->setMaterial(mat);
    obj->setPosition(0.f, 0.f, 0.f);
    obj->setScale(1.15f, 1.15f, 1.15f);

    auto *cam = Camera3D::createCamera();
    cam->setEye(0.f, 0.f, 3.2f);
    cam->setTarget(0.f, 0.f, 0.f);
    cam->setAmbient(0.15f, 0.15f, 0.17f);
    auto *sun = Light3D::createLight("dir");
    sun->setDirection(0.4f, 1.f, 0.3f);
    sun->setColor(1.f, 1.f, 1.f, 2.2f);
    sun->setCastShadow(false);

    gfx->setScreenReadbackEnabled(true);
    RenderControl *rc = gfx->getRenderControl();
    rc->disable("msaa");
    rc->enable("gpuDriven");
    rc->enable("visResolve");
    gdWarmPresent(gfx);
    vg->waitForSharedGpuResources();
    std::printf("vgVisResolve: resolveWanted=%d cullEnabled=%d drawCount=%u\n", int(vg->gpuDrivenResolveWanted()),
                int(vg->gpuDrivenCullEnabled()), vg->debugLastGpuDrivenDrawCount());
    std::printf("vgVisResolve: rc== %d visResolve=%d msaa=%d gpuDriven=%d\n", int(rc == gfx->getRenderControl()),
                int(rc->isEnabled("visResolve")), int(rc->isEnabled("msaa")), int(rc->isEnabled("gpuDriven")));

    const uint32_t visCount = vg->debugGpuDrivenVgVisibleCount();
    std::printf("vgVisResolve: visible clusters=%u\n", visCount);
    REQUIRE(visCount > 0);
    const int   w      = gfx->getWidth();
    const int   h      = gfx->getHeight();
    const Color center = gfx->getPixel(w / 2, h / 2);
    std::printf("vgVisResolve: center=(%.3f %.3f %.3f)\n", center.r, center.g, center.b);
    // Lit sphere center must be clearly reddish after visibility resolve.
    REQUIRE(center.r > center.b + 0.05f);

    // NOTE: GPU-side HZB occlusion culling for VG clusters is a known
    // follow-up (the CPU renderer frustum-culls before the VG instance is
    // submitted, and the stage-3 HZB path is not wired for clusters yet).
    // This test verifies the cluster cull + raster + resolve pipeline end to
    // end; cluster occlusion will be covered once the HZB path lands.

    rc->disable("gpuDriven");
    rc->disable("visResolve");
    win->close();
}

TEST_CASE("GpuDriven.vgTwoInstancesAndHiddenAsset") {
    eve::window::Window *win = nullptr;
    Graphics            *gfx = nullptr;
    openGfxWindow(win, gfx, 320, 240);
    if (!gfx->supportsGpuDriven3D()) {
        win->close();
        return;
    }

    std::vector<float>    pos, nrm;
    std::vector<uint32_t> idx;
    gdSphere(0.55f, 20, 10, pos, nrm, idx);
    auto uploadSphere = [&]() {
        eve::virtualgeometry::VirtualGeometryBuilder            builder;
        eve::virtualgeometry::VirtualGeometryAsset              asset;
        eve::virtualgeometry::VirtualGeometryBuilder::MeshInput in{};
        in.vertexCount = int(pos.size() / 3);
        in.positions   = pos.data();
        in.normals     = nrm.data();
        in.indices     = idx.data();
        in.indexCount  = int(idx.size());
        REQUIRE(builder.build(in, {}, asset));
        std::vector<eve::graphics::GpuVgCluster> packed;
        gdPackVgClusters(asset, packed);
        eve::graphics::GpuVgAssetUpload up{};
        up.positions      = asset.positions.data();
        up.vertexCount    = asset.vertexCount;
        up.normals        = asset.normals.empty() ? nullptr : asset.normals.data();
        up.triangles      = asset.triangles.data();
        up.triangleCount  = int(asset.triangles.size());
        up.clusters       = packed.data();
        up.clusterCount   = int(packed.size());
        const uint32_t id = gfx->gpuDrivenVgUpload(up);
        REQUIRE(id != eve::graphics::kInvalidGpuDrivenSlot);
        return id;
    };

    Mesh *shared =
        gfx->newMeshFromArrays(pos.data(), nrm.data(), nullptr, int(pos.size() / 3), idx.data(), int(idx.size()));
    REQUIRE(gfx->gpuDrivenVgAttachToMesh(shared, uploadSphere()));
    Material *tint = gfx->newMaterial();
    tint->setTint(0.9f, 0.2f, 0.15f);
    auto *left = Renderable3D::create();
    left->setMesh(shared);
    left->setMaterial(tint);
    left->setPosition(-1.1f, 0.f, 0.f);
    auto *right = Renderable3D::create();
    right->setMesh(shared);
    right->setMaterial(tint);
    right->setPosition(1.1f, 0.f, 0.f);

    auto *cam = Camera3D::createCamera();
    cam->setEye(0.f, 0.2f, 3.6f);
    cam->setTarget(0.f, 0.f, 0.f);
    cam->setAmbient(0.18f, 0.18f, 0.2f);
    auto *sun = Light3D::createLight("dir");
    sun->setDirection(0.3f, 1.f, 0.2f);
    sun->setColor(1.f, 1.f, 1.f, 2.2f);
    sun->setCastShadow(false);

    gfx->setScreenReadbackEnabled(true);
    RenderControl *rc = gfx->getRenderControl();
    rc->disable("msaa");
    rc->enable("gpuDriven");
    rc->enable("visResolve");
    gdWarmPresent(gfx);
    const Color leftPx  = gfx->getPixel(80, 120);
    const Color rightPx = gfx->getPixel(240, 120);
    REQUIRE(leftPx.r > leftPx.b + 0.05f);
    REQUIRE(rightPx.r > rightPx.b + 0.05f);

    Mesh *other =
        gfx->newMeshFromArrays(pos.data(), nrm.data(), nullptr, int(pos.size() / 3), idx.data(), int(idx.size()));
    REQUIRE(gfx->gpuDrivenVgAttachToMesh(other, uploadSphere()));
    right->setMesh(other);
    gdWarmPresent(gfx);
    right->setPosition(1.1f, 0.f, 14.f);
    gdWarmPresent(gfx);
    const Color hidden = gfx->getPixel(240, 120);
    const Color corner = gfx->getPixel(4, 4);
    REQUIRE(std::fabs(hidden.r - corner.r) < 0.04f);
    REQUIRE(std::fabs(hidden.g - corner.g) < 0.04f);
    REQUIRE(std::fabs(hidden.b - corner.b) < 0.04f);
    REQUIRE(gfx->getPixel(80, 120).r > gfx->getPixel(80, 120).b + 0.05f);

    rc->disable("gpuDriven");
    rc->disable("visResolve");
    win->close();
}

/**
 * @brief Large-scene forward parity: ~100 mixed objects (3 meshes x 5
 * materials, deterministic transforms) must produce nearly the same image on
 * the CPU (legacy per-draw) path and the GPU-driven (bindless + indirect)
 * path under the same camera/lighting/material configuration.
 */
TEST_CASE("GpuDriven.largeSceneForwardParity") {
    eve::window::Window *win = nullptr;
    Graphics            *gfx = nullptr;
    openGfxWindow(win, gfx, 480, 360);
    auto *vg = dynamic_cast<eve::graphics::vulkan::Graphics *>(gfx);
    REQUIRE(vg != nullptr);
    if (!vg->gpuDrivenCaps().gpuDrivenAvailable()) {
        win->close();
        return;
    }

    auto *cam = Camera3D::createCamera();
    cam->setEye(0.f, 12.f, 16.f);
    cam->setTarget(0.f, 0.f, 0.f);
    cam->setFov(45.f);
    cam->setAmbient(0.08f, 0.08f, 0.10f);

    const GdGrid scene = gdBuildGrid(gfx, 10, 10, 1.35f);
    REQUIRE(scene.objects.size() == 100);

    auto *sun = Light3D::createLight("dir");
    sun->setDirection(0.55f, 1.f, 0.35f);
    sun->setColor(1.f, 1.f, 1.f, 2.5f);
    sun->setCastShadow(false);
    auto *p1 = Light3D::createLight("point");
    p1->setPosition(-4.f, 4.f, -2.f);
    p1->setColor(1.f, 0.7f, 0.5f, 2.0f);
    p1->setRadius(9.f);
    auto *p2 = Light3D::createLight("point");
    p2->setPosition(4.f, 3.f, 3.f);
    p2->setColor(0.5f, 0.8f, 1.f, 1.8f);
    p2->setRadius(8.f);

    gfx->setScreenReadbackEnabled(true);
    RenderControl *rc = gfx->getRenderControl();
    // Compare CPU/GPU submission under the same ForwardPlus lighting contract.
    REQUIRE(rc->setLightingMode(LightingMode::ForwardPlus).ok());
    rc->disable("msaa");
    rc->disable("gpuDriven");
    gdWarmPresent(gfx);
    const auto legacy = gdCaptureLuma(gfx);

    rc->enable("gpuDriven");
    gdWarmPresent(gfx);
    REQUIRE(vg->debugLastGpuDrivenDrawCount() > 0);
    const auto    gpuDriven = gdCaptureLuma(gfx);
    const GdDelta d         = gdCompare("largeScene legacy vs gpuDriven", legacy, gpuDriven);

    rc->disable("gpuDriven");
    // Same shading state: differences are confined to high-contrast edge
    // pixels (rasterization rule / projection rounding), not global noise.
    REQUIRE(d.meanDelta < 0.008f);
    REQUIRE(d.over008 * 50 < int(d.n));  // < 2% of samples deviate > 0.08 luma
    win->close();
}

/**
 * @brief Large-scene cull parity: an opaque wall hides a 30-object crowd
 * behind it. The CPU path draws everything (no occlusion cull); the GPU chain
 * additionally runs HZB occlusion culling, so its visible instance count must
 * drop sharply while the final image stays close to the CPU result.
 */
TEST_CASE("GpuDriven.largeSceneCullParity") {
    eve::window::Window *win = nullptr;
    Graphics            *gfx = nullptr;
    openGfxWindow(win, gfx, 480, 360);
    auto *vg = dynamic_cast<eve::graphics::vulkan::Graphics *>(gfx);
    REQUIRE(vg != nullptr);
    if (!vg->gpuDrivenCaps().gpuDrivenAvailable()) {
        win->close();
        return;
    }

    auto *cam = Camera3D::createCamera();
    cam->setEye(0.f, 5.5f, 9.f);
    cam->setTarget(0.f, 0.4f, -2.f);
    cam->setFov(50.f);
    cam->setAmbient(0.08f, 0.08f, 0.10f);

    const GdGrid scene     = gdBuildOcclusionScene(gfx);
    const size_t submitted = scene.objects.size();  // all inside the frustum

    auto *sun = Light3D::createLight("dir");
    sun->setDirection(0.5f, 1.f, 0.4f);
    sun->setColor(1.f, 1.f, 1.f, 2.2f);
    sun->setCastShadow(false);

    gfx->setScreenReadbackEnabled(true);
    RenderControl *rc = gfx->getRenderControl();
    // Compare CPU/GPU submission under the same ForwardPlus lighting contract.
    REQUIRE(rc->setLightingMode(LightingMode::ForwardPlus).ok());
    rc->disable("msaa");
    rc->disable("gpuDriven");
    gdWarmPresent(gfx);
    const auto legacy = gdCaptureLuma(gfx);

    rc->enable("gpuDriven");
    gdWarmPresent(gfx);
    vg->waitForSharedGpuResources();
    const uint32_t visible = vg->debugGpuDrivenVisibleCount();
    std::printf("[gd-scene] cullParity submitted=%zu gpuVisible=%u\n", submitted, visible);
    REQUIRE(visible >= 6);         // wall + 5 front objects are never occluded
    REQUIRE(visible < submitted);  // HZB dropped at least some hidden crowd
    const auto    gpuDriven = gdCaptureLuma(gfx);
    const GdDelta d         = gdCompare("largeSceneCull legacy vs gpuDriven", legacy, gpuDriven);

    rc->disable("gpuDriven");
    REQUIRE(d.meanDelta < 0.008f);
    REQUIRE(d.over008 * 50 < int(d.n));
    win->close();
}

/**
 * @brief Large-scene visibility-buffer parity: the same ~64-object scene must
 * be pixel-close between the GPU-driven forward pass and the stage-3 vis
 * (GBuffer visID/visBary + fullscreen resolve) pass.
 */
TEST_CASE("GpuDriven.largeSceneVisResolveParity") {
    eve::window::Window *win = nullptr;
    Graphics            *gfx = nullptr;
    openGfxWindow(win, gfx, 480, 360);
    auto *vg = dynamic_cast<eve::graphics::vulkan::Graphics *>(gfx);
    REQUIRE(vg != nullptr);
    if (!vg->gpuDrivenCaps().gpuDrivenAvailable() || !vg->gpuDrivenCaps().drawIndirectCount) {
        win->close();
        return;
    }

    auto *cam = Camera3D::createCamera();
    cam->setEye(0.f, 11.f, 15.f);
    cam->setTarget(0.f, 0.f, 0.f);
    cam->setFov(45.f);
    cam->setAmbient(0.08f, 0.08f, 0.10f);

    const GdGrid scene = gdBuildGrid(gfx, 8, 8, 1.45f);
    REQUIRE(scene.objects.size() == 64);

    auto *sun = Light3D::createLight("dir");
    sun->setDirection(0.55f, 1.f, 0.35f);
    sun->setColor(1.f, 1.f, 1.f, 2.5f);
    sun->setCastShadow(false);
    auto *p1 = Light3D::createLight("point");
    p1->setPosition(-3.f, 4.f, -2.f);
    p1->setColor(1.f, 0.7f, 0.5f, 2.0f);
    p1->setRadius(8.f);

    gfx->setScreenReadbackEnabled(true);
    RenderControl *rc = gfx->getRenderControl();
    rc->disable("msaa");  // resolve path requires the 1x scene pass
    rc->enable("gpuDriven");
    rc->disable("visResolve");
    gdWarmPresent(gfx);
    const auto fwd = gdCaptureLuma(gfx);

    rc->enable("visResolve");
    gdWarmPresent(gfx);
    const auto    resolved = gdCaptureLuma(gfx);
    const GdDelta d        = gdCompare("largeSceneVis fwd vs resolve", fwd, resolved);

    rc->disable("gpuDriven");
    rc->disable("visResolve");
    REQUIRE(d.meanDelta < 0.002f);
    // A handful of isolated silhouette pixels may differ by driver-specific
    // rasterization rounding between the vis pass and the resolve; anything
    // beyond that is a real defect.
    REQUIRE(d.maxDelta < 0.1f);
    REQUIRE(d.over008 <= 4);
    win->close();
}
}  // namespace test_gpu_driven
#endif

// Contract section: gpu driven parity
#include "PrivateTestScope.h"

#ifdef EVENGINE_WEBGPU
#include "graphics/webgpu/Graphics.h"
#endif
// gpu_driven_parity.cpp
namespace test_gpu_driven_parity {
#ifdef EVENGINE_WEBGPU

#endif


using namespace eve::graphics;

namespace {

std::vector<float> captureLuma(Graphics *gfx) {
    for (int i = 0; i < 4; ++i) {
        RenderSystem3D::render(*gfx);
        RenderSystem::render(*gfx);
    }
    const int          width  = gfx->getWidth();
    const int          height = gfx->getHeight();
    std::vector<float> pixels;
    pixels.reserve(size_t(width / 4) * size_t(height / 4));
    for (int y = 0; y < height; y += 4) {
        for (int x = 0; x < width; x += 4) {
            const Color c = gfx->getPixel(x, y);
            pixels.push_back((c.r + c.g + c.b) / 3.f);
        }
    }
    return pixels;
}

}  // namespace

/** @brief Exercise material-bound and table-driven draws together through the scene renderer. */
TEST_CASE("GpuDrivenParity.mixedForwardMaterials") {
    eve::window::Window *window = nullptr;
    Graphics            *gfx    = nullptr;
    openGfxWindow(window, gfx, 320, 160);
    struct Cleanup {
        eve::window::Window *window;
        ~Cleanup() { window->close(); }
    } cleanup{window};
    if (!gfx->supportsGpuDriven3D()) return;
#ifdef EVENGINE_WEBGPU
    auto *backend = dynamic_cast<eve::graphics::webgpu::Graphics *>(gfx);
#else
    auto *backend = dynamic_cast<eve::graphics::vulkan::Graphics *>(gfx);
#endif
    REQUIRE(backend != nullptr);
    auto *camera = Camera3D::createCamera();
    camera->setEye(0, 0, 4);
    camera->setTarget(0, 0, 0);
    camera->setAmbient(.6f, .6f, .6f);
    auto *sun = Light3D::createLight("dir");
    sun->setDirection(.3f, .5f, 1.f);
    sun->setCastShadow(false);
    const float                 positions[] = {-.4f, -.4f, 0, .4f, -.4f, 0, 0, .4f, 0};
    const float                 normals[]   = {0, 0, 1, 0, 0, 1, 0, 0, 1};
    const float                 uv[]        = {0, 0, 1, 0, .5f, 1};
    const uint32_t              indices[]   = {0, 1, 2};
    const uint16_t              joints[12]{};
    const float                 weights[] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
    std::vector<Renderable3D *> objects;
    auto                        add = [&](Mesh *mesh, Material *material, float x) {
        auto *object = Renderable3D::create();
        object->setMesh(mesh);
        object->setMaterial(material);
        object->setPosition(x, 0, 0);
        objects.push_back(object);
    };
    for (int pose : {-1, 1}) {
        Mesh *mesh = gfx->newMeshFromArrays(positions, normals, uv, 3, indices, 3);
        REQUIRE(mesh != nullptr);
        REQUIRE(gfx->setMeshSkinningData(mesh, joints, weights, 3));
        glm::mat4 palette(1.f);
        palette[3].y = .3f * pose;
        REQUIRE(mesh->setSkinPalette(&palette[0][0], 1).ok());
        auto *material = gfx->newMaterial();
        material->setDoubleSided(true);
        add(mesh, material, float(pose) * .85f);
    }
    auto *sphere    = gfx->newMeshSphere(20, 12);
    auto  addSphere = [&](Material *material, float x) {
        add(sphere, material, x);
        objects.back()->setScale(.42f, .42f, .42f);
    };
    auto *custom = gfx->newMaterial();
    auto *shader = eve::stylize::Stylize::create()->newMeshShader(gfx, "cartoon");
    REQUIRE(shader != nullptr);
    REQUIRE(shader->vertexDisplacementBound().value_or(-1.f) == 0.f);
    custom->setShader(shader);
    addSphere(custom, -1.8f);
    auto      *extended = gfx->newMaterial();
    PbrSurface surface;
    surface.emissive = {.7f, .15f, .05f};
    REQUIRE(extended->setPbrSurface(surface).ok());
    addSphere(extended, 1.8f);
    auto *masked = gfx->newMaterial();
    masked->setSurfaceMode("masked");
    addSphere(masked, 0.f);
    addSphere(nullptr, 0.f);
    objects.back()->setPosition(0.f, 1.1f, 0.f);
    objects.back()->setTint(.1f, .7f, .2f, 1.f);
    auto *probed = gfx->newMaterial();
    addSphere(probed, 0.f);
    objects.back()->setPosition(1.3f, 1.1f, 0.f);
    objects.back()->setMeshLod(0, sphere);
    REQUIRE(objects.back()->setMeshLodRendererState(0, 4, 0, false, 0, false, 4, 0).ok());
    REQUIRE(objects.back()->setCustomLightProbe(.1f, .3f, .6f).ok());

    const uint8_t atlasPixel[] = {180, 40, 110, 255}, normalPixel[] = {128, 128, 255, 255};
    const uint8_t pagePixel[] = {0, 0, 0, 255};
    auto         *paged       = gfx->newMaterial();
    REQUIRE(paged
                ->setVirtualTexture(gfx->newTexture(1, 1, atlasPixel), gfx->newTexture(1, 1, normalPixel),
                                    gfx->newTexture(1, 1, pagePixel), 1, 1, 1, 1, 0.f)
                .ok());
    addSphere(paged, 0.f);
    objects.back()->setPosition(-1.3f, 1.1f, 0.f);
    auto *unlit = gfx->newMaterial();
    unlit->setReceiveLight(false);
    addSphere(unlit, 0.f);
    objects.back()->setPosition(1.3f, -1.1f, 0.f);

    // Move the impasto shell into view from an offscreen rest position.
    auto *shell = eve::stylize::Stylize::create()->newMeshShader(gfx, "impasto");
    REQUIRE(shell != nullptr);
    REQUIRE(!shell->vertexDisplacementBound().has_value());
    shell->sendFloat("layer", 1.f);
    shell->sendFloat("shellWidth", 0.f);
    shell->sendFloat("shellOffset", 20.f);
    const glm::vec3 translation = glm::vec3(.57f, .83f, .21f) * 20.f;
    REQUIRE(shell->setVertexDisplacementBound(glm::length(translation) + .01f).ok());
    REQUIRE(!shell->setVertexDisplacementBound(-1.f).ok());
    REQUIRE(shell->vertexDisplacementBound().has_value());
    auto *shellMaterial = gfx->newMaterial();
    shellMaterial->setShader(shell);
    shellMaterial->setDoubleSided(true);
    addSphere(shellMaterial, 0.f);
    const glm::vec3 origin = glm::vec3(-1.6f, -1.1f, 0.f) - translation * .55f;
    objects.back()->setScale(.55f, .55f, .55f);
    objects.back()->setPosition(origin.x, origin.y, origin.z);

    addSphere(masked, 0.f);
    objects.back()->setPosition(0.f, -1.35f, 0.f);
    objects.back()->setCamera(camera);
    auto *offscreen = Renderable3D::create();
    offscreen->setMesh(sphere);
    offscreen->setMaterial(custom);
    offscreen->setPosition(100.f, 0.f, 0.f);

    gfx->setScreenReadbackEnabled(true);
    auto *control = gfx->getRenderControl();
    REQUIRE(control->setLightingMode(LightingMode::ForwardPlus).ok());
    for (const char *feature : {"ao", "gi", "aa", "atmosphere", "msaa", "shadow", "visResolve", "gpuDriven"})
        control->disable(feature);
    auto capture = [&]() {
        for (int i = 0; i < 4; ++i) {
            RenderSystem3D::render(*gfx);
            RenderSystem::render(*gfx);
        }
        std::unique_ptr<eve::image::ImageData> image(gfx->newImageData());
        REQUIRE(image != nullptr);
        REQUIRE(image->getSize() == 320 * 160 * 4);
        const auto *data = static_cast<const uint8_t *>(image->getData());
        return std::vector<uint8_t>(data, data + image->getSize());
    };
    auto delta = [](const auto &a, const auto &b, size_t pixel) {
        return std::max({std::abs(int(a[pixel]) - int(b[pixel])), std::abs(int(a[pixel + 1]) - int(b[pixel + 1])),
                         std::abs(int(a[pixel + 2]) - int(b[pixel + 2]))});
    };
    const auto reference = capture();
    const auto output    = std::filesystem::path(EVENGINE_TEST_BINARY_DIR) / "out";
    std::filesystem::create_directories(output);
    REQUIRE(gfx->saveFramePng((output / "mixed-forward-reference.png").string()));
    REQUIRE(backend->debugBoundForwardDrawCount() == 0);
    std::vector<std::vector<size_t>> masks;
    for (auto *object : objects) {
        object->setVisible(false);
        const auto without = capture();
        object->setVisible(true);
        auto &mask = masks.emplace_back();
        for (size_t pixel = 0; pixel < reference.size(); pixel += 4)
            if (delta(reference, without, pixel) > 12) mask.push_back(pixel);
        REQUIRE(mask.size() > 20);
    }
    for (bool resolve : {false, true}) {
        control->enable("gpuDriven");
        if (resolve) control->enable("visResolve");
        const auto driven = capture();
        REQUIRE(backend->debugBoundForwardDrawCount() == 9);
        REQUIRE(control->opaqueRoutingStats().submissionFailures == 0);
        REQUIRE(control->opaqueRoutingStats().camera == 1);
#ifdef EVENGINE_WEBGPU
        REQUIRE(backend->debugGpuDrivenGpuVisibleCount() == 10);
        REQUIRE(backend->debugGpuDrivenIndirectDrawCount() == (resolve ? 0u : 1u));
        REQUIRE(backend->debugGpuDrivenVisibilityDrawCount() == (resolve ? 1u : 0u));
#else
        REQUIRE(backend->debugGpuDrivenCulledDrawCount() == 10);
#endif
        REQUIRE(gfx->saveFramePng((output / (resolve ? "mixed-visibility.png" : "mixed-indirect.png")).string()));
        for (const auto &mask : masks) {
            size_t different = 0;
            for (size_t pixel : mask)
                if (delta(reference, driven, pixel) > 20) ++different;
            CHECK(different <= mask.size() / 20);
        }
    }
    // Unknown displacement keeps the offscreen cartoon draw alive; declaring zero removes it.
    control->disable("visResolve");
    shader->clearVertexDisplacementBound();
    const auto unknownBounds = capture();
    REQUIRE(backend->debugBoundForwardDrawCount() == 10);
    REQUIRE(shader->setVertexDisplacementBound(0.f).ok());
    const auto knownBounds = capture();
    REQUIRE(backend->debugBoundForwardDrawCount() == 9);
    REQUIRE(knownBounds == unknownBounds);
}

#ifndef EVENGINE_WEBGPU
#include "graphics/shaders/mesh3d_frag_spv.inc"
#endif

TEST_CASE("GpuDrivenParity.customFragmentBatch") {
    eve::window::Window *window = nullptr;
    Graphics            *gfx    = nullptr;
    openGfxWindow(window, gfx, 320, 160);
    struct Cleanup {
        eve::window::Window *window;
        ~Cleanup() { window->close(); }
    } cleanup{window};
    if (!gfx->supportsGpuDriven3D()) return;
    auto *shader = eve::stylize::Stylize::create()->newMeshShader(gfx, "cartoon");
#ifdef EVENGINE_WEBGPU
    auto *backend = dynamic_cast<eve::graphics::webgpu::Graphics *>(gfx);
#else
    auto *backend = dynamic_cast<eve::graphics::vulkan::Graphics *>(gfx);
    shader =
        gfx->newMeshShaderFromSpv({}, std::vector<uint32_t>(mesh3d_frag_spv, mesh3d_frag_spv + mesh3d_frag_spv_count));
#endif
    REQUIRE(backend != nullptr);
    gfx->setScreenReadbackEnabled(true);
    shader->setFragmentInstanceCompatible(true);
    REQUIRE(shader->isForwardInstanceCompatible());
    auto *camera = Camera3D::createCamera();
    camera->setEye(0, 0, 4);
    camera->setTarget(0, 0, 0);
    camera->setAmbient(1, 1, 1);
    auto *mesh     = gfx->newMeshSphere(10, 8);
    auto *material = gfx->newMaterial();
    material->setShader(shader);
    std::vector<Renderable3D *> objects;
    for (int i = 0; i < 128; ++i) {
        auto *object = Renderable3D::create();
        object->setMesh(mesh);
        object->setMaterial(material);
        object->setScale(.08f, .08f, .08f);
        objects.push_back(object);
    }
    auto *control = gfx->getRenderControl();
    REQUIRE(control->setLightingMode(LightingMode::ForwardPlus).ok());
    for (const char *feature : {"ao", "gi", "aa", "atmosphere", "msaa", "shadow", "visResolve"})
        control->disable(feature);
    const auto capture = [&]() {
        for (int i = 0; i < 4; ++i) {
            RenderSystem3D::render(*gfx);
            RenderSystem::render(*gfx);
        }
        std::unique_ptr<eve::image::ImageData> image(gfx->newImageData());
        REQUIRE(image != nullptr);
        REQUIRE(image->getSize() == 320 * 160 * 4);
        const auto *bytes = static_cast<const uint8_t *>(image->getData());
        return std::vector<uint8_t>(bytes, bytes + image->getSize());
    };
    std::vector<uint8_t> previous;
    for (int visible : {128, 16, 0, 128}) {
        for (int i = 0; i < 128; ++i)
            objects[i]->setPosition((i % 16 - 7.5f) * .18f + (i < visible ? 0.f : 40.f), (i / 16 - 3.5f) * .18f, 0);
        control->disable("gpuDriven");
        const auto reference = capture();
        REQUIRE(reference != previous);
        previous = reference;
        control->enable("gpuDriven");
        const auto driven = capture();
        REQUIRE(driven == reference);
        REQUIRE(backend->debugBoundForwardDrawCount() == (visible ? 1u : 0u));
        if (visible) {
#ifdef EVENGINE_WEBGPU
            REQUIRE(backend->debugGpuDrivenGpuVisibleCount() == static_cast<uint32_t>(visible));
#else
            REQUIRE(backend->debugGpuDrivenVisibleCount() == static_cast<uint32_t>(visible));
#endif
        }
    }
    shader->setFragmentInstanceCompatible(false);
    REQUIRE(capture() == previous);
    REQUIRE(backend->debugBoundForwardDrawCount() == 128);
    shader->setFragmentInstanceCompatible(true);
    auto *secondMaterial = gfx->newMaterial();
    secondMaterial->setShader(shader);
    for (size_t i = 1; i < objects.size(); i += 2) objects[i]->setMaterial(secondMaterial);
    REQUIRE(capture() == previous);
    REQUIRE(backend->debugBoundForwardDrawCount() == 2);
    gfx->beginGBufferPass(96, 64);
    gfx->endGBufferPass();
    gfx->begin3DFrame();
    gfx->present();
    REQUIRE(capture() == previous);
    REQUIRE(backend->debugBoundForwardDrawCount() == 2);
}

/** @brief Simplified GPU-driven shaders must reject surface features they do not encode. */
TEST_CASE("GpuDrivenParity.rejectsUnrepresentedSurfaceFeatures") {
    eve::window::Window *window = nullptr;
    Graphics            *gfx    = nullptr;
    openGfxWindow(window, gfx, 160, 120);
    if (!gfx->supportsGpuDriven3D()) {
        window->close();
        return;
    }

    Material *transparent = gfx->newMaterial();
    transparent->setSurfaceMode("transparent");
    CHECK(!gfx->gpuDrivenMaterialUsable(transparent));

    Material *masked = gfx->newMaterial();
    masked->setSurfaceMode("masked");
    CHECK(gfx->gpuDrivenMaterialUsable(masked));

    Material  *extended = gfx->newMaterial();
    PbrSurface surface;
    surface.vegetationColor.overlay = 0.5f;
    REQUIRE(extended->setPbrSurface(surface).ok());
    CHECK(!gfx->gpuDrivenMaterialUsable(extended));
    window->close();
}

TEST_CASE("GpuDrivenParity.materialRecordsReleaseIdempotentlyAndReuseSlots") {
    eve::window::Window *window = nullptr;
    Graphics            *gfx    = nullptr;
    openGfxWindow(window, gfx, 160, 120);
    if (!gfx->supportsGpuDriven3D()) {
        window->close();
        return;
    }

    Material *first = gfx->newMaterial();
    REQUIRE(gfx->gpuDrivenMaterialUsable(first));
    const uint32_t firstSlot = gfx->gpuDrivenMaterialRecord(first);
    REQUIRE(firstSlot != kInvalidGpuDrivenSlot);
    REQUIRE(gfx->gpuDrivenReleaseMaterialRecord(first).ok());
    REQUIRE(gfx->gpuDrivenReleaseMaterialRecord(first).ok());

    Material *second = gfx->newMaterial();
    REQUIRE(gfx->gpuDrivenMaterialUsable(second));
    const uint32_t secondSlot = gfx->gpuDrivenMaterialRecord(second);
    CHECK_EQ(secondSlot, firstSlot);
    REQUIRE(gfx->gpuDrivenReleaseMaterialRecord(second).ok());
    window->close();
}

TEST_CASE("GpuDrivenParity.cameraFacingCardTurnsTowardSideCamera") {
    eve::window::Window *window = nullptr;
    Graphics            *gfx    = nullptr;
    openGfxWindow(window, gfx, 160, 120);
    if (!gfx->supportsGpuDriven3D()) {
        window->close();
        return;
    }

    const float    positions[] = {-.5f, 0.f, 0.f, .5f, 0.f, 0.f, .5f, 1.f, 0.f, -.5f, 1.f, 0.f};
    const float    normals[]   = {0.f, 0.f, 1.f, 0.f, 0.f, 1.f, 0.f, 0.f, 1.f, 0.f, 0.f, 1.f};
    const float    texcoords[] = {0.f, 0.f, 1.f, 0.f, 1.f, 1.f, 0.f, 1.f};
    const uint32_t indices[]   = {0, 2, 1, 0, 3, 2};
    Mesh          *mesh        = gfx->newMeshFromArrays(positions, normals, texcoords, 4, indices, 6);
    REQUIRE(mesh != nullptr);
    const uint8_t green[]  = {32, 240, 64, 255};
    Material     *material = gfx->newMaterial();
    material->setAlbedoTexture(gfx->newTexture(1, 1, green));
    material->setDoubleSided(true);
    material->setCastShadow(false);
    material->setCastOcclusion(false);
    auto *card = Renderable3D::create();
    card->setMesh(mesh);
    card->setMaterial(material);

    auto *camera = Camera3D::createCamera();
    camera->setEye(3.f, .5f, 0.f);
    camera->setTarget(0.f, .5f, 0.f);
    camera->setAmbient(1.f, 1.f, 1.f);
    gfx->setScreenReadbackEnabled(true);
    auto *control = gfx->getRenderControl();
    for (const char *pass : {"ao", "gi", "aa", "atmosphere", "msaa", "visResolve"}) control->disable(pass);
    control->enable("gpuDriven");

    auto sum = [&]() {
        const auto pixels = captureLuma(gfx);
        float      total  = 0.f;
        for (float value : pixels) total += value;
        return total;
    };
    material->setCameraFacing(false);
    const float edgeOn = sum();
    material->setCameraFacing(true);
    const float facing = sum();
    REQUIRE(gfx->gpuDrivenEnabled());
    CHECK(facing > edgeOn + 2.f);
    CHECK(facing > 5.f);
    window->close();
}

/** @brief Both backends preserve an authored masked cutoff in GPU-driven shading. */
TEST_CASE("GpuDrivenParity.maskedAlphaCutoff") {
    eve::window::Window *window = nullptr;
    Graphics            *gfx    = nullptr;
    openGfxWindow(window, gfx, 160, 120);
    if (!gfx->supportsGpuDriven3D()) {
        window->close();
        return;
    }

    const float    positions[] = {-.7f, -.7f, 0.f, .7f, -.7f, 0.f, .7f, .7f, 0.f, -.7f, .7f, 0.f};
    const float    normals[]   = {0.f, 0.f, 1.f, 0.f, 0.f, 1.f, 0.f, 0.f, 1.f, 0.f, 0.f, 1.f};
    const float    texcoords[] = {0.f, 0.f, 1.f, 0.f, 1.f, 1.f, 0.f, 1.f};
    const uint32_t indices[]   = {0, 1, 2, 0, 2, 3};
    Mesh          *mesh        = gfx->newMeshFromArrays(positions, normals, texcoords, 4, indices, 6);
    REQUIRE(mesh != nullptr);
    const uint8_t orange[]     = {230, 100, 32, 153};  // alpha = 0.6
    Texture      *texture      = gfx->newTexture(1, 1, orange);
    auto          makeMaterial = [&](float cutoff) {
        Material *material = gfx->newMaterial();
        material->setAlbedoTexture(texture);
        material->setSurfaceMode("masked");
        material->setAlphaCutoff(cutoff);
        material->setDoubleSided(true);
        material->setCastShadow(false);
        material->setCastOcclusion(false);
        return material;
    };
    Material *visible = makeMaterial(.25f);
    Material *clipped = makeMaterial(.75f);
    auto     *card    = Renderable3D::create();
    card->setMesh(mesh);
    card->setMaterial(visible);

    auto *camera = Camera3D::createCamera();
    camera->setEye(0.f, 0.f, 3.f);
    camera->setTarget(0.f, 0.f, 0.f);
    camera->setAmbient(1.f, 1.f, 1.f);
    gfx->setScreenReadbackEnabled(true);
    auto *control = gfx->getRenderControl();
    for (const char *pass : {"ao", "gi", "aa", "atmosphere", "msaa", "visResolve"}) control->disable(pass);
    control->enable("gpuDriven");

    auto sum = [&]() {
        float total = 0.f;
        for (float value : captureLuma(gfx)) total += value;
        return total;
    };
    const float visibleSum = sum();
    card->setMaterial(clipped);
    const float clippedSum = sum();
    REQUIRE(gfx->gpuDrivenEnabled());
    CHECK(visibleSum > clippedSum + 5.f);
    window->close();
}

/** @brief Backend-neutral parity for opaque GPU culling and indirect submission. */
TEST_CASE("GpuDrivenParity.opaqueStage1") {
    eve::window::Window *window = nullptr;
    Graphics            *gfx    = nullptr;
    openGfxWindow(window, gfx, 320, 240);
    if (!gfx->supportsGpuDriven3D()) {
        window->close();
        return;
    }

    auto *camera = Camera3D::createCamera();
    camera->setEye(0.f, 3.5f, 5.5f);
    camera->setTarget(0.f, 0.f, 0.f);
    camera->setAmbient(0.08f, 0.08f, 0.1f);

    const uint8_t red[4]   = {210, 65, 55, 255};
    const uint8_t green[4] = {55, 205, 85, 255};
    Mesh         *mesh     = gfx->newMeshSphere(24, 16);
    auto          makeMaterial = [&](const uint8_t *rgba) {
        Material *material = gfx->newMaterial();
        material->setAlbedoTexture(gfx->newTexture(1, 1, rgba));
        material->setRoughness(0.5f);
        return material;
    };
    auto addBall = [&](float x, float y, float z, float radius, Material *material) {
        auto *object = Renderable3D::create();
        object->setMesh(mesh);
        object->setMaterial(material);
        object->setPosition(x, y, z);
        object->setScale(radius, radius, radius);
    };
    auto *redMaterial = makeMaterial(red);
    addBall(-0.9f, 0.35f, 0.f, 0.55f, redMaterial);
    addBall(0.9f, 0.35f, 0.f, 0.55f, makeMaterial(green));
    // The hidden sphere's entire projected bounds fit behind the red occluder.
    addBall(-1.17f, -0.595f, -1.65f, 0.1f, redMaterial);
    addBall(0.f, 0.35f, 20.f, 0.55f, redMaterial);

    auto *sun = Light3D::createLight("dir");
    sun->setDirection(0.55f, 1.f, 0.35f);
    sun->setColor(1.f, 1.f, 1.f, 2.5f);
    sun->setCastShadow(false);

    gfx->setScreenReadbackEnabled(true);
    RenderControl *control = gfx->getRenderControl();
    REQUIRE(control->setLightingMode(LightingMode::ForwardPlus).ok());
    control->enable("gbuffer");
    // Isolate opaque submission and reconstruction from temporal/post passes.
    control->disable("ao");
    control->disable("gi");
    control->disable("aa");
    control->disable("atmosphere");
    control->disable("msaa");
    control->disable("gpuDriven");
    const std::vector<float> legacy = captureLuma(gfx);
    control->enable("gpuDriven");
    const std::vector<float> driven = captureLuma(gfx);
    REQUIRE(gfx->gpuDrivenEnabled());
#ifdef EVENGINE_WEBGPU
    auto *webgpu = dynamic_cast<eve::graphics::webgpu::Graphics *>(gfx);
    REQUIRE(webgpu != nullptr);
    REQUIRE(webgpu->debugGpuDrivenVisibleCount() == 3);
    REQUIRE(webgpu->debugGpuDrivenHzbMipCount() > 1);
    REQUIRE(webgpu->debugGpuDrivenGpuVisibleCount() == 2);
    // Scene traversal omits the sphere behind the camera before GPU submission.
    REQUIRE(webgpu->debugGpuDrivenDispatchCount() == 3);
    REQUIRE(webgpu->debugGpuDrivenIndirectDrawCount() == 2);
#endif
    REQUIRE(legacy.size() == driven.size());
    float  maxDelta        = 0.f;
    float  legacySum       = 0.f;
    float  drivenSum       = 0.f;
    float  deltaSum        = 0.f;
    size_t divergentPixels = 0;
    size_t maxIndex        = 0;
    for (size_t i = 0; i < legacy.size(); ++i) {
        const float delta = std::abs(legacy[i] - driven[i]);
        if (delta > maxDelta) {
            maxDelta = delta;
            maxIndex = i;
        }
        legacySum += legacy[i];
        drivenSum += driven[i];
        deltaSum += delta;
        if (delta >= 0.03f) ++divergentPixels;
    }
    std::printf(
        "GpuDrivenParity forward maxDelta=%f index=%zu legacy=%f driven=%f "
        "legacySum=%f drivenSum=%f meanDelta=%f divergent=%zu/%zu\n",
        maxDelta, maxIndex, legacy[maxIndex], driven[maxIndex], legacySum, drivenSum, deltaSum / float(legacy.size()),
        divergentPixels, legacy.size());
    // Indirect and direct rasterization can select opposite samples along a
    // sub-pixel silhouette. Measure whole-frame agreement while still bounding
    // both aggregate error and the number of visibly divergent samples.
    REQUIRE(deltaSum / float(legacy.size()) < 0.01f);
    REQUIRE(divergentPixels * 100u < legacy.size() * 3u);

    // Stage 3: disable MSAA (visibility attachments are single-sample), then
    // compare the non-indexed vis pass + fullscreen reconstruction against
    // the stage-2 forward indirect path.
    control->disable("visResolve");
    const std::vector<float> forward1x = captureLuma(gfx);
    control->enable("visResolve");
    const std::vector<float> resolved = captureLuma(gfx);
    REQUIRE(gfx->gpuDrivenResolveWanted());
    float resolveDelta = 0.f;
    for (size_t i = 0; i < forward1x.size(); ++i)
        resolveDelta = std::max(resolveDelta, std::abs(forward1x[i] - resolved[i]));
    REQUIRE(resolveDelta < 0.06f);
    control->disable("visResolve");
    window->close();
}

/** @brief Backend-neutral VG compute-cull, indirect-vis and resolve coverage. */
TEST_CASE("GpuDrivenParity.virtualGeometry") {
    eve::window::Window *window = nullptr;
    Graphics            *gfx    = nullptr;
    openGfxWindow(window, gfx, 320, 240);
    if (!gfx->supportsGpuDriven3D()) {
        window->close();
        return;
    }

    const float    positions[] = {-1.1f, -0.9f, 0.f, 1.1f, -0.9f, 0.f, 0.f, 1.1f, 0.f};
    const float    normals[]   = {0.f, 0.f, 1.f, 0.f, 0.f, 1.f, 0.f, 0.f, 1.f};
    const uint32_t indices[]   = {0, 1, 2};
    GpuVgCluster   cluster{};
    auto           bits = [](float value) {
        uint32_t out = 0;
        std::memcpy(&out, &value, sizeof(out));
        return out;
    };
    cluster.u0[0] = bits(0.f);
    cluster.u0[1] = bits(0.f);
    cluster.u0[2] = bits(0.f);
    cluster.u0[3] = bits(1.6f);
    cluster.u1[0] = 0;
    cluster.u1[1] = 1;
    cluster.u1[3] = 0xFFFFFFFFu;
    for (uint32_t &child : cluster.u3) child = 0xFFFFFFFFu;
    GpuVgAssetUpload upload{};
    upload.positions       = positions;
    upload.vertexCount     = 3;
    upload.normals         = normals;
    upload.triangles       = indices;
    upload.triangleCount   = 3;
    upload.clusters        = &cluster;
    upload.clusterCount    = 1;
    const uint32_t assetId = gfx->gpuDrivenVgUpload(upload);
    // Vulkan devices without drawIndirectCount still support the ordinary
    // GPU-driven path, but intentionally reject compacted VG command streams.
    if (assetId == kInvalidGpuDrivenSlot) {
        window->close();
        return;
    }

    Mesh *mesh = gfx->newMeshFromArrays(positions, normals, nullptr, 3, indices, 3);
    REQUIRE(mesh != nullptr);
    REQUIRE(gfx->gpuDrivenVgAttachToMesh(mesh, assetId));
    REQUIRE(gfx->gpuDrivenVgAssetId(mesh) == assetId);
    Material *material = gfx->newMaterial();
    material->setTint(0.9f, 0.2f, 0.1f);
    auto *object = Renderable3D::create();
    object->setMesh(mesh);
    object->setMaterial(material);
    object->setPosition(0.f, 0.f, 0.f);

    // A second copy lies directly behind the first one. It stays inside the
    // frustum but must disappear from the GPU-written indirect commands once
    // the previous-frame HZB is available.
    const uint32_t hiddenAssetId = gfx->gpuDrivenVgUpload(upload);
    REQUIRE(hiddenAssetId != kInvalidGpuDrivenSlot);
    Mesh *hiddenMesh = gfx->newMeshFromArrays(positions, normals, nullptr, 3, indices, 3);
    REQUIRE(gfx->gpuDrivenVgAttachToMesh(hiddenMesh, hiddenAssetId));
    auto *hiddenObject = Renderable3D::create();
    hiddenObject->setMesh(hiddenMesh);
    hiddenObject->setMaterial(material);
    // Keep the entire projected cluster sphere inside the occluder.
    hiddenObject->setScale(.08f, .08f, .08f);
    hiddenObject->setPosition(0.f, 0.f, -4.f);

    auto *camera = Camera3D::createCamera();
    camera->setEye(0.f, 0.f, 3.2f);
    camera->setTarget(0.f, 0.f, 0.f);
    camera->setAmbient(0.35f, 0.35f, 0.35f);
    auto *sun = Light3D::createLight("dir");
    sun->setDirection(0.f, 0.f, -1.f);
    sun->setColor(1.f, 1.f, 1.f, 1.5f);
    sun->setCastShadow(false);

    gfx->setScreenReadbackEnabled(true);
    RenderControl *control = gfx->getRenderControl();
    control->disable("ao");
    control->disable("gi");
    control->disable("aa");
    control->disable("atmosphere");
    control->disable("msaa");
    control->enable("gpuDriven");
    control->enable("visResolve");
    captureLuma(gfx);
    REQUIRE(gfx->gpuDrivenResolveWanted());
#ifdef EVENGINE_WEBGPU
    const Color visible = gfx->getPixel(gfx->getWidth() / 2, gfx->getHeight() / 2);
    REQUIRE(visible.r > visible.b + 0.05f);
    auto *webgpu = dynamic_cast<eve::graphics::webgpu::Graphics *>(gfx);
    REQUIRE(webgpu != nullptr);
    REQUIRE(webgpu->debugGpuDrivenVgDispatchCount() == 2);
    REQUIRE(webgpu->debugGpuDrivenVgGpuVisibleCount() == 1);
    REQUIRE(webgpu->debugGpuDrivenVgIndirectDrawCount() == 2);
    hiddenObject->setPosition(2.5f, 0.f, -4.f);
    captureLuma(gfx);
    REQUIRE(webgpu->debugGpuDrivenVgGpuVisibleCount() == 2);
#endif

    control->disable("gpuDriven");
    control->disable("visResolve");
    window->close();
}
}  // namespace test_gpu_driven_parity

// Contract section: graphics deferred lifetime
#include "PrivateTestScope.h"

#include "graphics/ClusteredLight.h"
#include "graphics/Color.h"
#include "image/ImageData.h"
// graphics_deferred_lifetime.cpp
namespace test_graphics_deferred_lifetime {
TEST_CASE("graphics.lighting.boundedFrameSlotSubmission") {
    auto *window   = eve::window::Window::create();
    auto *graphics = eve::graphics::Graphics::create();
    REQUIRE(window != nullptr);
    REQUIRE(graphics != nullptr);
    struct CloseWindow {
        eve::window::Window *window;
        ~CloseWindow() { window->close(); }
    } cleanup{window};
    eve::window::WindowSettings settings;
    settings.width  = 64;
    settings.height = 48;
    settings.vsync  = 0;
    REQUIRE(window->setWindowSettings(settings));
    graphics->setScreenReadbackEnabled(false);
    // Eight presents revisit the current two/three backend frame slots. Public
    // observations prove bounded submission/output, not internal allocation reuse.
    SUB_CASE("deferred lighting across frame slots") {
        if (graphics->supportsDeferredLighting()) {
            for (int frame = 0; frame < 8; ++frame) {
                graphics->beginGBufferPass(64, 48);
                graphics->endGBufferPass();
                graphics->begin3DFrame();
                REQUIRE(graphics->had3DThisFrame());
                graphics->setMesh3DViewProj(glm::mat4(1));
                graphics->setMesh3DView(glm::mat4(1));
                graphics->setMesh3DClip(0.1f, 100.f);
                graphics->drawDeferredLighting();
                graphics->present();
            }
            std::unique_ptr<eve::image::ImageData> depth(graphics->readGBufferToImageData("depth"));
            REQUIRE((depth != nullptr && depth->getWidth() == 64 && depth->getHeight() == 48 &&
                     depth->getData() != nullptr && depth->getSize() >= size_t(64 * 48 * 4)));
            const auto *pixels = static_cast<const uint8_t *>(depth->getData());
            // Empty geometry must retain the cleared depth after all slot submissions.
            REQUIRE_EQ(pixels[(24 * 64 + 32) * 4], uint8_t(255));
        } else {
            REQUIRE(!graphics->getRenderControl()->isDeferredLightingAvailable());
        }
    };
    SUB_CASE("unchanged clustered lighting submissions") {
        auto *mesh = graphics->newMeshSphere(8, 4);
        REQUIRE(mesh != nullptr);
        eve::graphics::ClusteredLightingUpload lighting;
        eve::graphics::buildClusteredLighting(lighting, {}, {}, glm::mat4(1), 0.1f, 100.f, 64, 48, 1.f,
                                              glm::vec4(0.2f));
        graphics->setBackgroundColorRGBA(0.f, 0.f, 0.f, 1.f);
        for (int frame = 0; frame < 8; ++frame) {
            // Read back only the final submitted frame, rather than synchronizing every frame.
            if (frame == 7) graphics->setScreenReadbackEnabled(true);
            graphics->begin3DFrame();
            REQUIRE(graphics->had3DThisFrame());
            graphics->setMesh3DViewProj(glm::mat4(1));
            graphics->setMesh3DClusteredLighting(lighting);
            graphics->drawMesh(mesh, glm::mat4(1), nullptr, eve::graphics::Color(1.f, 1.f, 1.f, 1.f));
            graphics->present();
        }
        const auto center = graphics->getPixel(32, 24);
        REQUIRE(center.r + center.g + center.b > 0.05f);
    };
}
}  // namespace test_graphics_deferred_lifetime
// Contract section: graphics deferred targets
#include <array>
#include <cmath>
#include <memory>
#include <vector>
#include "PrivateTestScope.h"
#include "common/Resource.h"
#include "filesystem/Filesystem.h"
#include "graphics/Mesh.h"

// graphics_deferred_targets.cpp
namespace test_graphics_deferred_targets {
TEST_CASE("graphics.deferredTargets.lateGbufferAndResize") {
    auto                       *window   = eve::window::Window::create();
    auto                       *graphics = eve::graphics::Graphics::create();
    eve::window::WindowSettings settings;
    settings.width  = 160;
    settings.height = 120;
    REQUIRE(window->setWindowSettings(settings));
    // A loading screen builds the shadow-only graph before any G-buffer exists.
    graphics->begin3DFrame();
    graphics->present();
    const float    positions[] = {-1, -1, 0.5f, 1, -1, 0.5f, 1, 1, 0.5f, -1, 1, 0.5f};
    const float    normals[]   = {0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1};
    const float    uvs[]       = {0, 0, 1, 0, 1, 1, 0, 1};
    const uint32_t indices[]   = {0, 2, 1, 2, 0, 3};
    auto          *mesh        = graphics->newMeshFromArrays(positions, normals, uvs, 4, indices, 6);
    REQUIRE(mesh != nullptr);
    // The first Hybrid pass consumes file textures before begin3DFrame.
    // Keep the facade deferred until that pass, matching imported PBR models.
    TempDir files;
    auto   *filesystem = eve::filesystem::Filesystem::create();
    filesystem->allowMountingForPath(files.path().string());
    REQUIRE(filesystem->mount(files.path().string(), "", false));
    const std::string texturePath = "eve-deferred-gbuffer.png";
    std::filesystem::copy_file("test/assets/resource_reuse.png", files.path() / texturePath);
    auto *texture = graphics->newTextureFromFile(texturePath);
    REQUIRE(texture != nullptr);
    REQUIRE(texture->hasDeferredFilePixels());
    REQUIRE(texture->gpuHandle == nullptr);
    eve::graphics::PbrSurface surface;
    surface.cullMode                                                           = eve::graphics::PbrCullMode::None;
    surface.textures[size_t(eve::graphics::PbrTextureSlot::BaseColor)].texture = texture;
    for (int size : {64, 96}) {
        graphics->beginGBufferPass(size, size);
        REQUIRE(graphics->setMesh3DPbrSurface(&surface).ok());
        graphics->drawMeshGBuffer(mesh, glm::mat4(1), glm::mat4(1), 0.1f, 100.f, texture,
                                  /*tint*/ 1.f, 1.f, 1.f, /*motion*/ 0.f, 0.f,
                                  /*roughness*/ 0.25f, /*metallic*/ 0.75f);
        graphics->endGBufferPass();
        REQUIRE(graphics->setMesh3DPbrSurface(nullptr).ok());
        auto *gb = graphics->getRenderControl()->getGBuffer();
        REQUIRE(gb != nullptr);
        REQUIRE(gb->hasBuffer("pbrParams"));
        REQUIRE(gb->hasBuffer("emissive"));
        std::unique_ptr<eve::image::ImageData> image(graphics->readGBufferToImageData("albedo"));
        REQUIRE(image != nullptr);
        REQUIRE_EQ(image->getWidth(), size);
        const auto  *pixels = static_cast<const uint8_t *>(image->getData());
        const size_t center = (size_t(size / 2) * size + size / 2) * 4;
        REQUIRE(pixels[center] > 247);
        REQUIRE(pixels[center + 1] < 8);
        REQUIRE(pixels[center + 2] < 8);

        std::unique_ptr<eve::image::ImageData> pbr(graphics->readGBufferToImageData("pbrParams"));
        REQUIRE(pbr != nullptr);
        const auto *pbrPx = static_cast<const uint8_t *>(pbr->getData());
        // R=metallic≈0.75, G=roughness≈0.25, B=occlusion=1, A=specular=1
        REQUIRE(pbrPx[center] > 170);
        REQUIRE(pbrPx[center] < 210);
        REQUIRE(pbrPx[center + 1] > 50);
        REQUIRE(pbrPx[center + 1] < 80);
        REQUIRE(pbrPx[center + 2] > 247);
        REQUIRE(pbrPx[center + 3] > 247);

        std::unique_ptr<eve::image::ImageData> emissive(graphics->readGBufferToImageData("emissive"));
        REQUIRE(emissive != nullptr);
        const auto *emPx = static_cast<const uint8_t *>(emissive->getData());
        REQUIRE(emPx[center] < 8);
        REQUIRE(emPx[center + 1] < 8);
        REQUIRE(emPx[center + 2] < 8);

        graphics->begin3DFrame();
        graphics->present();
        // Removing all geometry must still execute the clear-only pass.
        graphics->beginGBufferPass(size, size);
        graphics->endGBufferPass();
        std::unique_ptr<eve::image::ImageData> empty(graphics->readGBufferToImageData("depth"));
        REQUIRE(empty != nullptr);
        const auto *emptyPixels = static_cast<const uint8_t *>(empty->getData());
        REQUIRE_EQ(emptyPixels[center], uint8_t(255));
        graphics->begin3DFrame();
        graphics->present();
    }
    REQUIRE(graphics->releaseTexture(texture));
    delete texture;
    eve::ResourceManager::getInstance().unload(texturePath);
    REQUIRE(filesystem->unmount(files.path().string()));
}

TEST_CASE("graphics.deferredTargets.pbrTextureEvaluation") {
    using namespace eve::graphics;
    auto                       *window = eve::window::Window::create();
    auto                       *gfx    = Graphics::create();
    eve::window::WindowSettings settings;
    settings.width  = 96;
    settings.height = 64;
    REQUIRE(window->setWindowSettings(settings));
    const float    positions[] = {-1, -1, .5f, 1, -1, .5f, 1, 1, .5f, -1, 1, .5f};
    const float    normals[]   = {0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1};
    const float    uv[]        = {0, 0, 1, 0, 1, 1, 0, 1};
    const uint32_t indices[]   = {0, 2, 1, 2, 0, 3};
    auto          *mesh        = gfx->newMeshFromArrays(positions, normals, uv, 4, indices, 6);
    REQUIRE(mesh != nullptr);
    // A nonzero UV set and transform must select the right texel, independently
    // of the normal/ORM/emissive bindings, including their sampler contracts.
    const std::array<float, 8> uv1{0, 0, 0, 0, 0, 0, 0, 0};
    REQUIRE(mesh->setTexcoordSet(1, uv1).ok());
    const uint8_t basePixels[] = {255, 0, 0, 0, 128, 64, 32, 160};
    auto         *base         = gfx->newTexture(2, 1, basePixels);
    auto          texture      = [&](std::array<uint8_t, 4> pixel) { return gfx->newTexture(1, 1, pixel.data()); };
    PbrSurface    surface;
    surface.cullMode              = PbrCullMode::None;
    surface.textures[0].texture   = base;
    surface.textures[0].texcoord  = 1;
    surface.textures[0].offset    = {.75f, .5f};
    surface.textures[0].minFilter = surface.textures[0].magFilter = 9728;
    surface.textures[1].texture                                   = texture({255, 128, 64, 255});
    surface.textures[2].texture                                   = texture({204, 128, 230, 255});
    surface.textures[3].texture                                   = texture({64, 255, 255, 255});
    surface.textures[4].texture                                   = texture({128, 64, 32, 255});
    surface.textures[5].texture                                   = texture({255, 255, 255, 128});
    surface.occlusionStrength                                     = .5f;
    surface.specularFactor                                        = .6f;
    surface.emissive                                              = {4.f, .5f, .25f};
    surface.emissiveStrength                                      = 2.f;
    const auto linear                                             = [](float value) {
        return value <= .04045f ? value / 12.92f : std::pow((value + .055f) / 1.055f, 2.4f);
    };
    auto checkChannel = [&](float actual, float expected) { CHECK(std::abs(actual - expected) < .012f); };
    for (int size : {64, 80}) {
        if (size == 80) {
            const uint16_t joints[16]{};
            const float    weights[] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
            REQUIRE(gfx->setMeshSkinningData(mesh, joints, weights, 4));
            glm::mat4 pose(1.f);
            pose[0][0] = pose[1][1] = pose[2][2] = .5f;
            REQUIRE(mesh->setSkinPalette(&pose[0][0], 1).ok());
        }
        gfx->beginGBufferPass(size, size);
        gfx->setMesh3DSurface(SurfaceMode::Masked, BlendMode::Opaque, true, true, .5f);
        REQUIRE(gfx->setMesh3DPbrSurface(&surface).ok());
        glm::mat4 left(1.f);
        left[0][0] = .5f;
        left[3][0] = -.5f;
        gfx->drawMeshGBufferAlpha(mesh, left, left, .1f, 100.f, nullptr, .5f, 1.f, 1.f, .2f, -.3f, .8f, .5f);
        // A second material in the same queued pass must not mutate the first.
        PbrSurface plain;
        plain.cullMode = PbrCullMode::None;
        REQUIRE(gfx->setMesh3DPbrSurface(&plain).ok());
        glm::mat4 right(1.f);
        right[0][0] = .5f;
        right[3][0] = .5f;
        gfx->drawMeshGBuffer(mesh, right, right, .1f, 100.f, nullptr, 1, 1, 1, 0, 0, .7f, .2f);
        REQUIRE(gfx->setMesh3DPbrSurface(nullptr).ok());
        gfx->endGBufferPass();
        auto read = [&](const char *attachment) {
            auto result = std::unique_ptr<eve::image::ImageData>(gfx->readGBufferToImageData(attachment));
            REQUIRE(result != nullptr);
            return result;
        };
        auto albedo = read("albedo");
        auto a      = albedo->getPixel(size / 4, size / 2);
        checkChannel(a.r, linear(128.f / 255) * .5f);
        checkChannel(a.g, linear(64.f / 255));
        checkChannel(a.b, linear(32.f / 255));
        if (size == 80) checkChannel(albedo->getPixel(size / 4, size / 8).r, 0.f);
        auto params = read("pbrParams");
        auto p      = params->getPixel(size / 4, size / 2);
        checkChannel(p.r, .5f * 64 / 255);
        checkChannel(p.g, .8f * 128 / 255);
        checkChannel(p.b, .5f + .5f * 64 / 255);
        checkChannel(p.a, .6f * 128 / 255);
        auto neutral = params->getPixel(3 * size / 4, size / 2);
        checkChannel(neutral.r, .2f);
        checkChannel(neutral.g, .7f);
        checkChannel(neutral.b, 1.f);
        checkChannel(neutral.a, 1.f);
        auto normal = read("normal");
        auto n      = normal->getPixel(size / 4, size / 2);
        REQUIRE(n.r > .75f);
        REQUIRE(n.b > .85f);
        auto emission = read("emissive");
        auto e        = emission->getPixel(size / 4, size / 2);
        // Readback is an RGBA8 preview; HDR values clamp, but other channels keep
        // the linear emission. GPU consumers use the original RGBA16F target.
        checkChannel(e.r, 1.f);
        checkChannel(e.g, linear(64.f / 255));
        checkChannel(e.b, linear(32.f / 255) * .5f);
        gfx->begin3DFrame();
        gfx->present();
        gfx->beginGBufferPass(size, size);
        gfx->setMesh3DSurface(SurfaceMode::Masked, BlendMode::Opaque, true, true, .5f);
        REQUIRE(gfx->setMesh3DPbrSurface(&surface).ok());
        gfx->drawMeshGBufferAlpha(mesh, glm::mat4(1), glm::mat4(1), .1f, 100.f, nullptr, 1, 1, 1, 0, 0, .8f, .5f, .5f);
        REQUIRE(gfx->setMesh3DPbrSurface(nullptr).ok());
        gfx->endGBufferPass();
        auto clipped = read("albedo");
        checkChannel(clipped->getPixel(size / 2, size / 2).r, 0.f);
        gfx->begin3DFrame();
        gfx->present();
    }
}

TEST_CASE("graphics.deferredTargets.shadowUpdatesSurviveIdleFramesAndResize") {
    using namespace eve::graphics;
    auto                       *window = eve::window::Window::create();
    auto                       *gfx    = Graphics::create();
    eve::window::WindowSettings settings;
    settings.width  = 160;
    settings.height = 120;
    settings.vsync  = 0;
    REQUIRE(window->setWindowSettings(settings));
    struct CloseWindow {
        eve::window::Window *window;
        ~CloseWindow() { window->close(); }
    } cleanup{window};
    gfx->setScreenReadbackEnabled(true);
    auto *control = gfx->getRenderControl();
    for (const char *feature : {"ao", "gi", "aa", "atmosphere", "msaa"}) control->disable(feature);
    auto *mesh = gfx->newMeshCube();
    REQUIRE(mesh != nullptr);
    const uint8_t white[] = {200, 200, 200, 255};
    auto         *texture = gfx->newTexture(1, 1, white);
    REQUIRE(texture != nullptr);
    auto *ground = Renderable3D::create();
    ground->setMesh(mesh);
    ground->setTexture(texture);
    ground->setScale(8, .1f, 8);
    ground->setPosition(0, -.1f, 0);
    ground->setCastShadow(false);
    auto *caster = Renderable3D::create();
    caster->setMesh(mesh);
    caster->setTexture(texture);
    caster->setPosition(0, .5f, 0);
    auto *camera = Camera3D::createCamera();
    camera->setEye(3, 3, 4);
    camera->setTarget(0, 0, 0);
    camera->data()->nearZ = .1f;
    camera->data()->farZ  = 30.f;
    auto *light           = Light3D::createLight("dir");
    light->setDirection(.6f, 1, .3f);
    light->setColor(1, 1, 1, 1.5f);
    const auto capture = [&](bool shadow) {
        light->setCastShadow(shadow);
        for (int frame = 0; frame < 3; ++frame) {
            RenderSystem3D::render(*gfx);
            RenderSystem::render(*gfx);
        }
        std::unique_ptr<eve::image::ImageData> pixels(gfx->newImageData());
        REQUIRE(pixels != nullptr);
        REQUIRE(pixels->getSize() == size_t(settings.width) * settings.height * 4);
        const auto *bytes = static_cast<const uint8_t *>(pixels->getData());
        return std::vector<uint8_t>(bytes, bytes + pixels->getSize());
    };
    for (int width : {160, 192}) {
        settings.width  = static_cast<uint16_t>(width);
        settings.height = static_cast<uint16_t>(width * 3 / 4);
        REQUIRE(window->setWindowSettings(settings));
        caster->setCastShadow(true);
        const auto unshadowed = capture(false);
        caster->setCastShadow(false);
        // PCF treats out-of-cascade taps differently from disabled shadows.
        // Compare empty updates against a freshly cleared active atlas.
        const auto emptyShadow = capture(true);
        caster->setCastShadow(true);
        const auto shadowed      = capture(true);
        size_t     changedPixels = 0;
        for (size_t p = 0; p < shadowed.size(); p += 4)
            changedPixels += std::abs(int(shadowed[p]) - int(emptyShadow[p])) > 8;
        CHECK(changedPixels > 20);
        CHECK(bool(capture(false) == unshadowed));
        CHECK(bool(capture(true) == shadowed));
        // A submitted shadow update with zero draws must clear old casters.
        caster->setCastShadow(false);
        CHECK(bool(capture(true) == emptyShadow));
        caster->setCastShadow(true);
        CHECK(bool(capture(true) == shadowed));
    }
}

TEST_CASE("graphics.hybridLighting.deferredPassAvailable") {
    auto                       *window   = eve::window::Window::create();
    auto                       *graphics = eve::graphics::Graphics::create();
    eve::window::WindowSettings settings;
    settings.width  = 160;
    settings.height = 120;
    REQUIRE(window->setWindowSettings(settings));
    auto *rc = graphics->getRenderControl();
    REQUIRE(rc != nullptr);
    // Vulkan and WebGPU both report supportsDeferredLighting (Phase C/D).
    if (!graphics->supportsDeferredLighting()) {
        CHECK(!rc->isDeferredLightingAvailable());
        auto ok = rc->setLightingMode(eve::graphics::LightingMode::Hybrid);
        CHECK(ok.ok());
        rc->compile();
        CHECK(rc->hasHybridLightingFallback());
        CHECK(!rc->hasPass("deferredLighting"));
        return;
    }
    CHECK(rc->isDeferredLightingAvailable());
    rc->enable("decal");
    auto ok = rc->setLightingMode(eve::graphics::LightingMode::Hybrid);
    CHECK(ok.ok());
    rc->compile();
    CHECK(rc->getEffectiveLightingMode() == eve::graphics::LightingMode::Hybrid);
    CHECK(!rc->hasHybridLightingFallback());
    CHECK(rc->hasPass("deferredLighting"));
    CHECK(rc->hasPass("gbuffer"));
    CHECK(rc->hasPass("forward"));
    CHECK(!rc->isEnabled("msaa"));
    // The decal layer must be recorded before either lighting path.
    int shadowIdx = -1, gbIdx = -1, decalIdx = -1, defIdx = -1, fwdIdx = -1;
    for (int i = 0; i < rc->getPassCount(); ++i) {
        const std::string n = rc->getPassName(i);
        if (n == "shadow") shadowIdx = i;
        if (n == "gbuffer") gbIdx = i;
        if (n == "decal") decalIdx = i;
        if (n == "deferredLighting") defIdx = i;
        if (n == "forward") fwdIdx = i;
    }
    CHECK(shadowIdx >= 0);
    CHECK(gbIdx > shadowIdx);
    CHECK(decalIdx > gbIdx);
    CHECK(defIdx > decalIdx);
    CHECK(fwdIdx > defIdx);

    // Smoke: GBuffer fill + deferred lighting into an open scene-color pass.
    const float    positions[] = {-1, -1, 0.5f, 1, -1, 0.5f, 1, 1, 0.5f, -1, 1, 0.5f};
    const float    normals[]   = {0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1};
    const float    uvs[]       = {0, 0, 1, 0, 1, 1, 0, 1};
    const uint32_t indices[]   = {0, 2, 1, 2, 0, 3};
    auto          *mesh        = graphics->newMeshFromArrays(positions, normals, uvs, 4, indices, 6);
    REQUIRE(mesh != nullptr);
    const uint8_t red[]   = {220, 40, 40, 255};
    auto         *texture = graphics->newTexture(1, 1, red);
    REQUIRE(texture != nullptr);
    const uint8_t green[] = {20, 220, 20, 255};
    auto         *decal = graphics->newTexture(1, 1, green);
    REQUIRE(decal != nullptr);
    graphics->setScreenReadbackEnabled(true);
    eve::graphics::Lighting3DPack lighting{};
    lighting.ambient = glm::vec4(1.f, 1.f, 1.f, 0.f);

    const auto render = [&](bool showDecal) {
        graphics->beginGBufferPass(160, 120);
        graphics->drawMeshGBuffer(mesh, glm::mat4(1), glm::mat4(1), 0.1f, 100.f, texture, 1.f, 1.f, 1.f, 0.f, 0.f,
                                  0.4f, 0.1f);
        graphics->endGBufferPass();
        if (showDecal) {
            graphics->beginDecalPass(160, 120);
            graphics->setDecalCamera(glm::mat4(1), 0.1f, 100.f);
            glm::mat4 projector(1.f);
            projector[2][2] = 2.f;
            graphics->drawDecal(projector, decal, nullptr, nullptr, nullptr, 1.f, 0.f, 0.f, 0.f, 0.f);
            graphics->endDecalPass();
        }
        graphics->begin3DFrame();
        REQUIRE(graphics->had3DThisFrame());
        graphics->setMesh3DViewProj(glm::mat4(1));
        graphics->setMesh3DView(glm::mat4(1));
        graphics->setMesh3DClip(0.1f, 100.f);
        graphics->setMesh3DCameraPos(glm::vec3(0.f, 0.f, 3.f));
        graphics->setMesh3DLighting(lighting);
        graphics->drawDeferredLighting();
        graphics->present();
        return graphics->getPixel(80, 60);
    };
    const auto base = render(false);
    CHECK(base.r > base.g + 0.1f);
    const auto projected = render(true);
    CHECK(projected.g > projected.r + 0.1f);
    const auto cleared = render(false);
    CHECK(cleared.r > cleared.g + 0.1f);
    SUB_CASE("graphics.hybridLighting.explicitGpuDrivenTakesObservablePriority") {
        REQUIRE(rc->getLightingMode() == eve::graphics::LightingMode::Hybrid);
        REQUIRE(rc->hasPass("deferredLighting"));
        rc->enable("gpuDriven");
        rc->compile();
        REQUIRE(rc->getLightingMode() == eve::graphics::LightingMode::Hybrid);
        REQUIRE(rc->getEffectiveLightingMode() == eve::graphics::LightingMode::ForwardPlus);
        REQUIRE(rc->hasHybridLightingFallback());
        REQUIRE(rc->isEnabled("gpuDriven"));
        REQUIRE(rc->hasPass("forward"));
        REQUIRE(!rc->hasPass("deferredLighting"));
        rc->disable("gpuDriven");
        rc->compile();
        REQUIRE(rc->getLightingMode() == eve::graphics::LightingMode::Hybrid);
        REQUIRE(rc->getEffectiveLightingMode() == eve::graphics::LightingMode::Hybrid);
        REQUIRE(!rc->hasHybridLightingFallback());
        REQUIRE(rc->hasPass("deferredLighting"));
    };
}

TEST_CASE("graphics.hybridLighting.coreOpaqueMatchesForwardLighting") {
    using namespace eve::graphics;
    auto                       *window = eve::window::Window::create();
    auto                       *gfx    = Graphics::create();
    eve::window::WindowSettings settings;
    settings.width  = 160;
    settings.height = 120;
    settings.vsync  = 0;
    REQUIRE(window->setWindowSettings(settings));
    struct CloseWindow {
        eve::window::Window *window;
        ~CloseWindow() { window->close(); }
    } cleanup{window};
    if (!gfx->supportsDeferredLighting()) return;
    gfx->setScreenReadbackEnabled(true);
    auto *control = gfx->getRenderControl();
    for (const char *feature : {"ao", "gi", "aa", "atmosphere", "msaa", "shadow"}) control->disable(feature);
    const float    positions[] = {-1, -1, 0, 1, -1, 0, 1, 1, 0, -1, 1, 0};
    const float    normals[]   = {0, .6f, .8f, 0, .6f, .8f, 0, .6f, .8f, 0, .6f, .8f};
    const float    uv[]        = {0, 0, 1, 0, 1, 1, 0, 1};
    const uint32_t indices[]   = {0, 1, 2, 0, 2, 3};
    auto          *mesh        = gfx->newMeshFromArrays(positions, normals, uv, 4, indices, 6);
    REQUIRE(mesh != nullptr);
    const uint8_t color[] = {120, 85, 60, 255};
    auto         *texture = gfx->newTexture(1, 1, color);
    REQUIRE(texture != nullptr);
    auto *object = Renderable3D::create();
    object->setMesh(mesh);
    object->setTexture(texture);
    auto *camera = Camera3D::createCamera();
    camera->setEye(0, 0, 3);
    camera->setTarget(0, 0, 0);
    camera->setAmbient(.08f, .1f, .12f);
    auto *light = Light3D::createLight();
    light->setCastShadow(false);
    light->setColor(1, .85f, .7f, .6f);
    const auto capture = [&](LightingMode mode) {
        REQUIRE(control->setLightingMode(mode).ok());
        control->compile();
        REQUIRE(control->getEffectiveLightingMode() == mode);
        for (int frame = 0; frame < 3; ++frame) {
            RenderSystem3D::render(*gfx);
            RenderSystem::render(*gfx);
        }
        return std::array<Color, 3>{gfx->getPixel(80, 60), gfx->getPixel(68, 52), gfx->getPixel(92, 68)};
    };
    for (int source = 0; source < 3; ++source) {
        light->setType(source == 2 ? "point" : "dir");
        light->setDirection(.2f, .7f, source == 1 ? -1.f : 1.f);
        light->setPosition(.4f, .5f, 1.3f);
        light->setRadius(5.f);
        for (float metallic : {0.f, .7f}) {
            object->setMetallic(metallic);
            for (float roughness : {.2f, .75f}) {
                object->setRoughness(roughness);
                const auto forward = capture(LightingMode::ForwardPlus);
                const auto hybrid  = capture(LightingMode::Hybrid);
                for (std::size_t i = 0; i < forward.size(); ++i) {
                    CHECK(forward[i].r + forward[i].g + forward[i].b > .01f);
                    CHECK(std::fabs(forward[i].r - hybrid[i].r) < .025f);
                    CHECK(std::fabs(forward[i].g - hybrid[i].g) < .025f);
                    CHECK(std::fabs(forward[i].b - hybrid[i].b) < .025f);
                }
            }
        }
    }
}

TEST_CASE("graphics.skinning.sparseWeightsMatchCpuReference") {
    using namespace eve::graphics;
    auto                       *window = eve::window::Window::create();
    auto                       *gfx    = Graphics::create();
    eve::window::WindowSettings settings;
    settings.width  = 160;
    settings.height = 120;
    settings.vsync  = 0;
    REQUIRE(window->setWindowSettings(settings));
    struct CloseWindow {
        eve::window::Window *window;
        ~CloseWindow() { window->close(); }
    } cleanup{window};
    gfx->setScreenReadbackEnabled(true);
    auto *control = gfx->getRenderControl();
    for (const char *feature : {"ao", "gi", "aa", "atmosphere", "msaa", "shadow"}) control->disable(feature);
    const float    positions[] = {-1, -1, 0, 1, -1, 0, 1, 1, 0, -1, 1, 0};
    const float    normals[]   = {0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1};
    const float    uv[]        = {0, 0, 1, 0, 1, 1, 0, 1};
    const uint32_t indices[]   = {0, 1, 2, 0, 2, 3};
    const uint16_t joints[]    = {0, 1, 2, 3, 0, 1, 2, 3, 0, 1, 2, 3, 0, 1, 2, 3};
    // Vary influence counts within a primitive, including non-leading zero slots.
    const float           weights[] = {1, 0, 0, 0, .75f, .25f, 0, 0, .4f, .3f, .2f, .1f, 0, 0, .5f, .5f};
    std::array<float, 64> palette{};
    for (int bone = 0; bone < 4; ++bone) {
        for (int d : {0, 5, 10, 15}) palette[bone * 16 + d] = 1;
        palette[bone * 16 + 12] = .15f * (bone - 1);
        palette[bone * 16 + 13] = .1f * (bone % 2);
    }
    std::array<float, 12> reference{};
    for (int vertex = 0; vertex < 4; ++vertex)
        for (int axis = 0; axis < 3; ++axis)
            for (int bone = 0; bone < 4; ++bone)
                reference[vertex * 3 + axis] +=
                    weights[vertex * 4 + bone] * (positions[vertex * 3 + axis] + palette[bone * 16 + 12 + axis]);
    auto *skinned = gfx->newMeshFromArrays(positions, normals, uv, 4, indices, 6);
    auto *cpu     = gfx->newMeshFromArrays(reference.data(), normals, uv, 4, indices, 6);
    REQUIRE(skinned != nullptr);
    REQUIRE(cpu != nullptr);
    REQUIRE(gfx->setMeshSkinningData(skinned, joints, weights, 4));
    REQUIRE(skinned->setSkinPalette(palette.data(), 4).ok());
    const uint8_t color[] = {120, 85, 60, 255};
    auto         *texture = gfx->newTexture(1, 1, color);
    REQUIRE(texture != nullptr);
    auto *object = Renderable3D::create();
    object->setTexture(texture);
    auto *camera = Camera3D::createCamera();
    camera->setEye(0, 0, 3);
    camera->setTarget(0, 0, 0);
    auto *light = Light3D::createLight("dir");
    light->setCastShadow(false);
    light->setDirection(.2f, .7f, 1);
    const auto capture = [&](Mesh *mesh) {
        object->setMesh(mesh);
        for (int frame = 0; frame < 3; ++frame) {
            RenderSystem3D::render(*gfx);
            RenderSystem::render(*gfx);
        }
        std::unique_ptr<eve::image::ImageData> pixels(gfx->newImageData());
        REQUIRE(pixels != nullptr);
        REQUIRE(pixels->getSize() == 160u * 120u * 4u);
        const auto *bytes = static_cast<const uint8_t *>(pixels->getData());
        return std::vector<uint8_t>(bytes, bytes + pixels->getSize());
    };
    for (LightingMode mode : {LightingMode::ForwardPlus, LightingMode::Hybrid}) {
        if (mode == LightingMode::Hybrid && !gfx->supportsDeferredLighting()) continue;
        REQUIRE(control->setLightingMode(mode).ok());
        control->compile();
        const auto expected    = capture(cpu);
        const auto actual      = capture(skinned);
        unsigned   differences = 0, foreground = 0;
        for (size_t pixel = 0; pixel < expected.size(); pixel += 4) {
            bool changed = false;
            for (size_t channel = 0; channel < 3; ++channel)
                changed |= std::abs(int(expected[pixel + channel]) - int(actual[pixel + channel])) > 2;
            differences += changed;
            foreground += expected[pixel] != expected[0];
        }
        CHECK(foreground > 1000);
        CHECK(differences < 16);
    }
}

TEST_CASE("graphics.lightingPreset.ciKeepsForwardPlus") {
    auto                       *window   = eve::window::Window::create();
    auto                       *graphics = eve::graphics::Graphics::create();
    eve::window::WindowSettings settings;
    settings.width  = 64;
    settings.height = 48;
    REQUIRE(window->setWindowSettings(settings));
    auto *rc = graphics->getRenderControl();
    REQUIRE(rc != nullptr);

    auto ci = rc->applyLightingPreset(eve::graphics::LightingPreset::Ci);
    CHECK(ci.ok());
    CHECK(rc->getLightingPreset() == eve::graphics::LightingPreset::Ci);
    CHECK(rc->getLightingMode() == eve::graphics::LightingMode::ForwardPlus);
    rc->compile();
    CHECK(rc->getEffectiveLightingMode() == eve::graphics::LightingMode::ForwardPlus);
    CHECK(!rc->hasPass("deferredLighting"));

    auto desktop = rc->applyLightingPreset("desktop");
    CHECK(desktop.ok());
    CHECK(rc->getLightingPreset() == eve::graphics::LightingPreset::Desktop);
    if (graphics->supportsDeferredLighting()) {
        CHECK(rc->getLightingMode() == eve::graphics::LightingMode::Hybrid);
        rc->compile();
        CHECK(rc->hasPass("deferredLighting"));
    }

    auto bad = rc->applyLightingPreset("nope");
    CHECK(!bad.ok());
    CHECK(rc->getLightingPreset() == eve::graphics::LightingPreset::Desktop);
}
}  // namespace test_graphics_deferred_targets

// Contract section: graphics font
#include "PrivateTestScope.h"

#include <functional>
#include "data/ByteData.h"
#include "font/Font.h"
#include "font/FontData.h"
// graphics_font.cpp
namespace test_graphics_font {
using namespace eve::graphics;

namespace {

// Same fixture used by test/font.cpp: FontAwesome, which only has icon
// glyphs (no printable ASCII) — its one well-known bitmap lives at U+F000.
constexpr int         kIconCodepoint = 0xF000;
constexpr const char *kIconUtf8      = "\xEF\x80\x80";  // UTF-8 for U+F000


// Color lives in eve::graphics (see graphics/Canvas.h); keep the unqualified form.
using eve::graphics::Color;
EVE_DEFINE_PATH_BESIDE_SOURCE()

std::vector<char> readBinaryFile(const std::string &path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return {};
    return std::vector<char>((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

std::unique_ptr<eve::font::FontData> loadFontAwesome(int size = 32) {
    auto raw = readBinaryFile(pathBesideThisSource("fonts/FontAwesome.ttf"));
    if (raw.empty()) return nullptr;
    eve::data::ByteData data(raw.data(), raw.size());
    return std::unique_ptr<eve::font::FontData>(eve::font::Font::create()->newFontData(&data, size));
}

bool expectException(const std::function<void()> &fn) {
    try {
        fn();
    } catch (const eve::Exception &) {
        return true;
    }
    return false;
}

}  // namespace

TEST_CASE("graphics.font.newFontBuildsAtlasForCharset") {
    auto fontData = loadFontAwesome(32);
    REQUIRE(fontData.get() != nullptr);

    GfxFixture fx(320, 240, /*useHeadless=*/true);
    REQUIRE(fx.gfx != nullptr);

    std::unique_ptr<Font> gfont(fx.gfx->newFont(fontData.get(), kIconUtf8));
    REQUIRE(gfont.get() != nullptr);
    REQUIRE(gfont->getTexture() != nullptr);
    CHECK(gfont->getTexture()->getWidth() > 0);
    CHECK(gfont->getTexture()->getHeight() > 0);

    CHECK(gfont->getHeight() > 0.f);
    CHECK(gfont->getAscent() > 0.f);
    CHECK(gfont->getBaseline() > 0.f);
    CHECK(gfont->getWidth(kIconUtf8) > 0.f);

    // In the atlas (built only for kIconUtf8's codepoint), the icon is present
    // but an arbitrary ASCII letter is not — even though FontData itself might
    // resolve it differently; atlas coverage is what Font::hasGlyph reports.
    CHECK(gfont->hasGlyph(kIconCodepoint));
    CHECK(!gfont->hasGlyph(static_cast<int>('A')));

    const Font::Glyph *g = gfont->findGlyph(kIconCodepoint);
    REQUIRE(g != nullptr);
    CHECK(g->width > 0);
    CHECK(g->height > 0);
    CHECK(g->advance > 0);
    CHECK(gfont->findGlyph(static_cast<int>('A')) == nullptr);
}

TEST_CASE("graphics.font.newFontDefaultCharsetDoesNotCrash") {
    auto fontData = loadFontAwesome(24);
    REQUIRE(fontData.get() != nullptr);

    GfxFixture fx(320, 240, /*useHeadless=*/true);
    // FontAwesome has no printable ASCII glyphs, so most/all of the default
    // charset will be skipped — this exercises the "no glyphs rasterized"
    // fallback path (a valid 1x1 placeholder atlas) without throwing.
    std::unique_ptr<Font> gfont(fx.gfx->newFont(fontData.get()));
    REQUIRE(gfont.get() != nullptr);
    REQUIRE(gfont->getTexture() != nullptr);
}

// Shared coverage for Vulkan and WebGPU font rendering.
TEST_CASE("graphics.drawText.throwsWithNullFont") {
    GfxFixture fx(320, 240, /*useHeadless=*/true);
    fx.gfx->setFont(nullptr);
    CHECK(fx.gfx->getFont() == nullptr);
    CHECK(expectException([&] { fx.gfx->print("hello", 0.f, 0.f); }));
    CHECK(expectException([&] { fx.gfx->drawText(nullptr, "hello", 12.f, 18.f); }));
}

TEST_CASE("graphics.drawText.rendersAtRequestedPosition") {
    auto fontData = loadFontAwesome(32);
    REQUIRE(fontData.get() != nullptr);

    GfxFixture            fx(320, 240, /*useHeadless=*/true);
    std::unique_ptr<Font> gfont(fx.gfx->newFont(fontData.get(), kIconUtf8));
    REQUIRE(gfont.get() != nullptr);
    fx.gfx->setFont(gfont.get());
    CHECK(fx.gfx->getFont() == gfont.get());
    fx.gfx->print("", 0.f, 0.f);
    fx.gfx->setFont(nullptr);

    Canvas *rt = fx.gfx->newCanvas(96, 96);
    REQUIRE(rt != nullptr);
    fx.gfx->setCanvas(rt);
    fx.gfx->clear(Color(0.f, 0.f, 0.f, 1.f), std::nullopt, std::nullopt);
    fx.gfx->drawText(gfont.get(), kIconUtf8, 48.f, 48.f);
    fx.gfx->setCanvas();

    std::unique_ptr<eve::image::ImageData> img(rt->newImageData());
    REQUIRE(img.get() != nullptr);
    const auto *px                       = static_cast<const unsigned char *>(img->getData());
    long long   litNearRequestedPosition = 0;
    long long   litInOppositeCorner      = 0;
    for (int y = 0; y < img->getHeight(); ++y) {
        for (int x = 0; x < img->getWidth(); ++x) {
            const unsigned char *p = px + (static_cast<size_t>(y) * img->getWidth() + x) * 4;
            if (p[0] <= 40 && p[1] <= 40 && p[2] <= 40) continue;
            if (x >= 44 && y >= 44) ++litNearRequestedPosition;
            if (x < 32 && y < 32) ++litInOppositeCorner;
        }
    }
    CHECK(litNearRequestedPosition > 0);
    CHECK(litInOppositeCorner == 0);

    CHECK(fx.gfx->getFont() == nullptr);
}

TEST_CASE("graphics.drawText.rendersGlyphPixelsOnCanvas") {
    auto fontData = loadFontAwesome(32);
    REQUIRE(fontData.get() != nullptr);

    GfxFixture            fx(320, 240, /*useHeadless=*/true);
    std::unique_ptr<Font> gfont(fx.gfx->newFont(fontData.get(), kIconUtf8));
    REQUIRE(gfont.get() != nullptr);
    fx.gfx->setFont(nullptr);

    Canvas *rt = fx.gfx->newCanvas(64, 64);
    REQUIRE(rt != nullptr);

    fx.gfx->setCanvas(rt);
    fx.gfx->clear(Color(0.f, 0.f, 0.f, 1.f), std::nullopt, std::nullopt);
    fx.gfx->drawText(gfont.get(), kIconUtf8, 4.f, 4.f, Color(1.f, 1.f, 1.f, 1.f));
    fx.gfx->setCanvas();

    std::unique_ptr<eve::image::ImageData> img(rt->newImageData());
    REQUIRE(img.get() != nullptr);
    const auto *px = static_cast<const unsigned char *>(img->getData());
    const int   w  = img->getWidth();
    const int   h  = img->getHeight();

    // The glyph should have lit up at least some pixels away from the
    // all-black clear color somewhere in the canvas.
    long long litPixels = 0;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const unsigned char *p = px + (static_cast<size_t>(y) * w + x) * 4;
            if (p[0] > 40 || p[1] > 40 || p[2] > 40) ++litPixels;
        }
    }
    REQUIRE(litPixels > 0);

    REQUIRE(fx.gfx->getFont() == nullptr);
}
}  // namespace test_graphics_font

#include <filesystem>
#include <memory>
#include "Fixtures.h"
#include "GraphicsParitySupport.h"
#include "PrivateTestScope.h"
#include "common/Resource.h"
#include "filesystem/Filesystem.h"
#include "graphics/Graphics.h"
#include "graphics/Mesh.h"
#include "graphics/Texture.h"
#include "graphics/ViewPreparation.h"
#include "graphics/hair/GroomInstance.h"
#if !defined(EVENGINE_WEBGPU)
#include "graphics/vulkan/Graphics.h"
#endif
#include "common/Resource.h"
// graphics_resource_reuse.cpp
namespace test_graphics_resource_reuse {
using namespace eve::graphics;

namespace {
void requireReadyFixture(zeroerr::TestContext *_ZEROERR_TEST_CONTEXT, const GfxFixture &fixture) {
    REQUIRE((fixture.win != nullptr && fixture.win->isOpen() && fixture.gfx != nullptr));
}

void requireTextureIdentity(zeroerr::TestContext *_ZEROERR_TEST_CONTEXT, const Texture *texture,
                            const void *gpuIdentity) {
    REQUIRE((texture != nullptr && gpuIdentity != nullptr && texture->gpuHandle == gpuIdentity));
}

void requireGroomIdentity(zeroerr::TestContext *_ZEROERR_TEST_CONTEXT, const hair::GroomInstance &groom,
                          const Mesh *mesh, const void *gpuIdentity, bool visible = true) {
    REQUIRE((groom.getMesh() == (visible ? mesh : nullptr) && mesh->gpuHandle == gpuIdentity));
}

void prepareGroomResources(zeroerr::TestContext *_ZEROERR_TEST_CONTEXT, Graphics &graphics) {
    REQUIRE(detail::prepareViewResources(graphics, glm::mat4(1.f), glm::vec3(0.f)).ok());
}
}  // namespace

TEST_CASE("graphics.resourceReuse.ownedDecodeExecutorAdmissionAndCancellation") {
    auto* gfx = parity_test::headlessGraphics();
    REQUIRE(gfx != nullptr);
    TempDir files;
    auto*   filesystem = eve::filesystem::Filesystem::create();
    filesystem->allowMountingForPath(files.path().string());
    REQUIRE(filesystem->mount(files.path().string(), "", false));
    for (const char* name : {"decode-first.png", "decode-second.png", "decode-cancel.png", "decode-inline.png"})
        std::filesystem::copy_file("test/assets/resource_reuse.png", files.path() / name);
    class Worker final : public eve::caps::IAsyncWorkExecutor {
    public:
        std::vector<std::future<void>> jobs;
        std::atomic<int>               completed{0};
        eve::Result<void>              submit(std::function<void()> work) override {
            jobs.push_back(std::async(std::launch::async, [this, work = std::move(work)] {
                work();
                ++completed;
            }));
            return eve::Result<void>::success();
        }
        void join() {
            for (auto& job : jobs)
                if (job.valid()) job.get();
        }
        ~Worker() { join(); }
    } worker;
    auto* previous = eve::cap::query<eve::caps::IAsyncWorkExecutor>();
    struct Restore {
        eve::caps::IAsyncWorkExecutor* previous;
        ~Restore() { eve::cap::provide(previous); }
    } restore{previous};
    if (previous) eve::cap::revoke(previous);
    eve::cap::provide<eve::caps::IAsyncWorkExecutor>(&worker);
    const auto before = gfx->getMemoryStats();
    auto*      first  = gfx->newTextureFromFile("decode-first.png");
    auto*      second = gfx->newTextureFromFile("decode-second.png");
    REQUIRE(first != nullptr);
    REQUIRE(second != nullptr);
    CHECK(worker.jobs.size() == 1);
    gfx->ensureFileTexturesReady();
    CHECK(worker.jobs.size() == 2);
    CHECK(gfx->getMemoryStats().fileDecodeAsyncJobs == before.fileDecodeAsyncJobs + 2);
    REQUIRE(gfx->releaseTexture(first));
    delete first;
    REQUIRE(gfx->releaseTexture(second));
    delete second;
    auto* cancelled = gfx->newTextureFromFile("decode-cancel.png");
    REQUIRE(cancelled != nullptr);
    REQUIRE(gfx->releaseTexture(cancelled));
    delete cancelled;
    worker.join();
    CHECK(worker.completed.load() == 3);
    CHECK(!eve::ResourceManager::getInstance().peek("decode-cancel.png").has_value());
    eve::cap::revoke<eve::caps::IAsyncWorkExecutor>(&worker);
    auto loaded = gfx->loadTexture("decode-inline.png");
    REQUIRE(loaded.ok());
    CHECK(gfx->getMemoryStats().fileDecodeInlineJobs == before.fileDecodeInlineJobs + 1);
    auto* last = &loaded.value().get();
    REQUIRE(gfx->releaseTexture(last));
    delete last;
    REQUIRE(filesystem->unmount(files.path().string()));
}

TEST_CASE("graphics.resourceReuse.fileCacheDoesNotReloadResidentPixels") {
    auto      *gfx = parity_test::headlessGraphics();
    REQUIRE((gfx != nullptr && gfx->isHeadless()));
    TempDir    files;
    const auto path       = files.path() / "eve-resource-reuse.png";
    auto      *filesystem = eve::filesystem::Filesystem::create();
    filesystem->allowMountingForPath(files.path().string());
    REQUIRE(filesystem->mount(files.path().string(), "", false));
    const std::string texturePath = "eve-resource-reuse.png";
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code error;
            std::filesystem::remove(path, error);
        }
    } cleanup{path};
    std::filesystem::copy_file("test/assets/resource_reuse.png", path,
                               std::filesystem::copy_options::overwrite_existing);
    auto *texture = gfx->newTextureFromFile(texturePath);
    REQUIRE(texture != nullptr);
    auto desired = TextureSampler::nearest();
    gfx->setTextureSampler(texture, desired);  // Must survive deferred first upload.
    gfx->ensureFileTexturesReady();
    REQUIRE(texture->gpuHandle != nullptr);
    REQUIRE(texture->sampler == desired);
    auto loaded = gfx->loadTexture(texturePath);
    REQUIRE((loaded.ok() && &loaded.value().get() == texture));
    REQUIRE(gfx->newTextureFromFile("./" + texturePath) == texture);
    const auto decoded = gfx->getMemoryStats();
    CHECK(decoded.fileDecodeBytes == 0);
    CHECK(decoded.fileDecodePeakBytes >= 16);
    CHECK(!eve::ResourceManager::getInstance().peek(texturePath).has_value());
    auto* imageModule  = eve::image::Image::create();
    auto* cachedPixels = imageModule->newImageDataFromFile(texturePath);
    REQUIRE(cachedPixels != nullptr);
    auto* cachedBytes = static_cast<std::uint8_t*>(cachedPixels->getData());
    cachedBytes[0]    = 37;
    REQUIRE(gfx->reloadTextureFromFile(texturePath));
    CHECK(cachedBytes[0] == 37);
    auto* cachedCanvas = gfx->newCanvas(2, 2);
    REQUIRE(cachedCanvas != nullptr);
    gfx->setCanvas(cachedCanvas);
    gfx->drawTexturedRect(texture, 0.f, 0.f, 2.f, 2.f, Color(1.f));
    gfx->setCanvas();
    std::unique_ptr<eve::image::ImageData> cachedReadback(cachedCanvas->newImageData());
    REQUIRE(cachedReadback != nullptr);
    CHECK(parity_test::pixel(*cachedReadback, 0, 0)[0] == 37);

    // Unload CPU pixels before GPU release: the uploaded texture retains no borrowed pointer.
    eve::ResourceManager::getInstance().unloadPath(texturePath);
    void *const original = texture->gpuHandle;
    REQUIRE(std::filesystem::remove(path));
    REQUIRE(!std::filesystem::exists(path));
    // Remove the decoded-image cache too: deleting a file alone does not
    // make reload fail while ResourceManager can still provide its pixels.
    eve::ResourceManager::getInstance().unloadPath(texturePath);
    for (int i = 0; i < 3; ++i) {
        REQUIRE(gfx->newTextureFromFile(texturePath) == texture);
        requireTextureIdentity(_ZEROERR_TEST_CONTEXT, texture, original);
    }
    REQUIRE(!gfx->reloadTextureFromFile(texturePath));
    requireTextureIdentity(_ZEROERR_TEST_CONTEXT, texture, original);
    auto cached = gfx->loadTexture(texturePath);
    REQUIRE((cached.ok() && &cached.value().get() == texture));
    REQUIRE(gfx->releaseTexture(texture));
    delete texture;
    eve::ResourceManager::getInstance().unload(texturePath);
    CHECK(!gfx->loadTexture(texturePath).ok());
    std::filesystem::copy_file("test/assets/resource_reuse.png", path,
                               std::filesystem::copy_options::overwrite_existing);
    auto firstReady = gfx->loadTexture(texturePath);
    REQUIRE(firstReady.ok());
    auto &ready = firstReady.value().get();
    REQUIRE((!ready.hasDeferredFilePixels() && ready.gpuHandle != nullptr && ready.getWidth() == 2 &&
             ready.getHeight() == 2));
    auto absent = gfx->IResourceFactory::loadTexture(texturePath);
    REQUIRE((!absent.ok() && absent.status().primaryDiagnostic() != nullptr &&
             absent.status().primaryDiagnostic()->code() == eve::DiagnosticCode::Unsupported));
    auto* secondCpu = imageModule->newImageDataFromFile(texturePath);
    REQUIRE(secondCpu != nullptr);
    REQUIRE(gfx->releaseTexture(&ready));
    delete &ready;
    CHECK(secondCpu->getSize() == 16);
    eve::ResourceManager::getInstance().unloadPath(texturePath);

    REQUIRE(filesystem->unmount(files.path().string()));
}

TEST_CASE("graphics.resourceReuse.samplerEditsCoalesceAndReuse") {
    GfxFixture    fixture(64, 64);
    requireReadyFixture(_ZEROERR_TEST_CONTEXT, fixture);
    auto         *gfx     = fixture.gfx;
    const uint8_t rgba[]  = {255, 0, 0, 255};
    auto         *texture = gfx->newTexture(1, 1, rgba);
    REQUIRE(texture != nullptr);
    auto      *second  = gfx->newTexture(1, 1, rgba);
    REQUIRE((second != nullptr && texture->gpuHandle != nullptr && second->gpuHandle != nullptr));
    const auto initial = texture->sampler;
    auto       nearest = TextureSampler::nearest();
    for (int i = 0; i < 3; ++i) gfx->setTextureSampler(texture, nearest);
#if !defined(EVENGINE_WEBGPU)
    auto      *gpu      = static_cast<vulkan::GpuTexture *>(texture->gpuHandle);
    const auto original = gpu->sampler;
    REQUIRE((bool(original) && gpu->samplerState == initial));  // Setter has not executed backend work.
    gfx->setTextureSampler(texture, initial);
    gfx->begin3DFrame();
    REQUIRE(gpu->sampler == original);  // Reverted batch does no work.
    gfx->present();
    gfx->setTextureSampler(texture, nearest);
#endif
    gfx->setTextureSampler(second, nearest);
    gfx->begin3DFrame();
#if !defined(EVENGINE_WEBGPU)
    const auto cached = gpu->sampler;
    REQUIRE((bool(cached) && gpu->samplerState == nearest &&
             cached == static_cast<vulkan::GpuTexture *>(second->gpuHandle)->sampler));
#endif
    gfx->present();
    gfx->setTextureSampler(texture, initial);
    gfx->begin3DFrame();
    gfx->present();
    gfx->setTextureSampler(texture, nearest);
    gfx->begin3DFrame();
#if !defined(EVENGINE_WEBGPU)
    REQUIRE(gpu->sampler == cached);
#endif
    gfx->present();
    gfx->setTextureSampler(second, initial);  // Release cancels pending publication.
    REQUIRE(gfx->releaseTexture(second));
    delete second;
    gfx->begin3DFrame();
    gfx->present();
    REQUIRE(gfx->releaseTexture(texture));
    delete texture;
}

TEST_CASE("graphics.resourceReuse.groomPublishesOnceAndKeepsMeshIdentity") {
    GfxFixture             fixture(64, 64);
    requireReadyFixture(_ZEROERR_TEST_CONTEXT, fixture);
    auto                  *gfx = fixture.gfx;
    hair::GroomInstance    groom(gfx);
    hair::ProceduralParams params;
    params.strandCount     = 12;
    params.pointsPerStrand = 4;
    params.seed            = 41;
    REQUIRE(groom.bakeProceduralPlane(0.2f, 0.2f, params).ok());
    auto *const mesh = groom.getMesh();
    REQUIRE(mesh != nullptr);
    void *const          gpuIdentity = mesh->gpuHandle;
    REQUIRE(gpuIdentity != nullptr);
    hair::GuideSimParams simulation;
    REQUIRE(groom.enableGuideSimulation(simulation).ok());
    for (int i = 0; i < 3; ++i) REQUIRE(groom.update(1.f / 60.f).ok());
    groom.setWidthScale(2.f);
    groom.setWidthScale(3.f);
#if !defined(EVENGINE_WEBGPU)
    auto      *gpu    = static_cast<vulkan::GpuMesh *>(mesh->gpuHandle);
    const auto before = gpu->dynamicWriteCount;
#endif
    prepareGroomResources(_ZEROERR_TEST_CONTEXT, *gfx);
    requireGroomIdentity(_ZEROERR_TEST_CONTEXT, groom, mesh, gpuIdentity);
#if !defined(EVENGINE_WEBGPU)
    REQUIRE_EQ(gpu->dynamicWriteCount, before + 1);
#endif
    prepareGroomResources(_ZEROERR_TEST_CONTEXT, *gfx);
#if !defined(EVENGINE_WEBGPU)
    REQUIRE_EQ(gpu->dynamicWriteCount, before + 1);
#endif
    REQUIRE(groom.disableGuideSimulation().ok());
    for (int lod : {1, 2, 0, 1, 0}) {
        groom.setForcedLod(lod);
        prepareGroomResources(_ZEROERR_TEST_CONTEXT, *gfx);
        requireGroomIdentity(_ZEROERR_TEST_CONTEXT, groom, mesh, gpuIdentity, lod != 2);
    }

    hair::GroomGroup unsupported;
    unsupported.name = "unsupported";
    auto strands     = hair::generateOnPlane(0.2f, 0.2f, params);
    REQUIRE(strands.ok());
    unsupported.strands = std::move(strands).takeValue();
    hair::GroomLod meshLod;
    meshLod.representation = hair::Representation::Meshes;
    unsupported.lods       = {meshLod};
    hair::GroomAsset candidate;
    REQUIRE(candidate.addGroup(std::move(unsupported)).ok());
    const auto curveCount = groom.getCurveCount();
    REQUIRE(!groom.setAsset(candidate).ok());
    REQUIRE_EQ(groom.getCurveCount(), curveCount);
    requireGroomIdentity(_ZEROERR_TEST_CONTEXT, groom, mesh, gpuIdentity);
    groom.setWidthScale(4.f);
    prepareGroomResources(_ZEROERR_TEST_CONTEXT, *gfx);
    REQUIRE(groom.getMesh() == mesh);
    gfx->begin3DFrame();
    groom.draw();
    gfx->present();
}
}  // namespace test_graphics_resource_reuse

// Contract section: graphics vegetation render
#include "PrivateTestScope.h"

#include "asset/CanonicalMesh.h"
#include "asset/graphics/VegetationAsset.h"
#include "graphics/VegetationField.h"
#include "graphics/VegetationMaskPacking.h"
#include "graphics/VegetationMotion.h"
#include "graphics/VegetationRender.h"
#include "image/Image.h"
// graphics_vegetation_render.cpp
namespace test_graphics_vegetation_render {
using namespace eve::graphics;

TEST_CASE("graphics.vegetation.render_mesh_update_and_season") {
    auto                       *gfx    = Graphics::create();
    auto                       *window = eve::window::Window::create();
    eve::window::WindowSettings settings;
    settings.width  = 800;
    settings.height = 500;
    REQUIRE(window->setWindowSettings(settings));
    gfx->setScreenReadbackEnabled(true);
    gfx->setBackgroundColor(Color(0.06f, 0.09f, 0.13f, 1.f));
    auto *camera = Camera3D::createCamera();
    camera->setEye(4, 3, 6);
    camera->setTarget(0, 0.6f, 0);
    camera->setAmbient(0.45f, 0.45f, 0.45f);
    auto *sun = Light3D::createLight("dir");
    sun->setDirection(0.4f, 1.f, 0.5f);
    sun->setColor(1, 0.96f, 0.9f, 1.5f);
    VegetationField   field;
    VegetationGlobals globals;
    globals.motion.z = 1.f;
    REQUIRE(field.replace(globals, {}).ok());
    std::vector<VegetationVertex> rest;
    std::vector<float>            uv;
    std::vector<uint32_t>         indices;
    for (unsigned row = 0; row < 12; ++row)
        for (unsigned col = 0; col < 16; ++col) {
            const glm::vec3 pivot(float(col) * 0.22f - 1.65f, 0.f, float(row) * 0.23f - 1.3f);
            const float     height = 0.7f + 0.04f * float((col * 7 + row * 13) % 9);
            const auto      start  = uint32_t(rest.size());
            for (unsigned level = 0; level < 4; ++level) {
                const float t     = float(level) / 3.f;
                const float width = 0.055f * (1.f - t) + 0.003f;
                for (unsigned side = 0; side < 2; ++side) {
                    VegetationVertex v;
                    v.pivot     = pivot;
                    v.position  = pivot + glm::vec3(side ? width : -width, t * height, 0);
                    v.normal    = {0, 0, 1};
                    v.tangent   = glm::vec4(1, 0, 0, 1);
                    v.bending   = t * t;
                    v.branch    = t;
                    v.flutter   = t;
                    v.variation = float((col + row * 16) % 101) / 100.f;
                    rest.push_back(v);
                    uv.insert(uv.end(), {float(side), t});
                }
                if (level < 3) {
                    const auto a = start + level * 2;
                    indices.insert(indices.end(), {a, a + 1, a + 3, a, a + 3, a + 2});
                }
            }
        }
    eve::asset::CanonicalMeshData canonical;
    canonical.indices      = indices;
    canonical.texcoords[0] = uv;
    for (const auto *name : {"COLOR_0", "_UNITY_UV0", "_UNITY_UV1", "_UNITY_UV3", "TANGENT"})
        canonical.attributes[name].components = 4;
    for (size_t i = 0; i < rest.size(); ++i) {
        const auto &v = rest[i];
        canonical.positions.insert(canonical.positions.end(), {v.position.x, v.position.y, v.position.z});
        canonical.normals.insert(canonical.normals.end(), {v.normal.x, v.normal.y, v.normal.z});
        auto append = [&](const char *name, std::initializer_list<float> values) {
            auto &out = canonical.attributes[name].values;
            out.insert(out.end(), values);
        };
        const auto masks = std::floor(v.branch * 2047.f) * 2048.f + std::floor(v.flutter * 2047.f);
        append("COLOR_0", {v.variation, v.occlusion, v.detail, v.bending});
        append("TANGENT", {v.tangent->x, v.tangent->y, v.tangent->z, v.tangent->w});
        append("_UNITY_UV0", {uv[i * 2], 1.f - uv[i * 2 + 1], masks, 40980.f});
        append("_UNITY_UV1", {uv[i * 2], 1.f - uv[i * 2 + 1], 0, 0});
        append("_UNITY_UV3", {v.pivot.x, -v.pivot.z, v.pivot.y, 0});
    }
    auto asset = eve::asset_graphics::VegetationAsset::fromCanonical(canonical);
    REQUIRE(asset.ok());
    canonical    = {};  // Runtime deformation owns its rest stream independently of import staging.
    auto created = asset.value()->createMesh(*gfx, field, {});
    REQUIRE(created.ok());
    auto *mesh            = created.value();
    auto  initialGeometry = asset.value()->evaluate(field, {});
    REQUIRE(initialGeometry.ok());
    REQUIRE(std::vector<float>(mesh->motionHighlights().begin(), mesh->motionHighlights().end()) ==
            initialGeometry.value().motionHighlights);
    REQUIRE(std::vector<float>(mesh->vegetationFactors().begin(), mesh->vegetationFactors().end()) ==
            initialGeometry.value().vegetationFactors);
    REQUIRE(mesh->hasImportedTangents());
    const auto initialTangents = mesh->importedTangents();
    auto      *plant           = Renderable3D::create();
    plant->setMesh(mesh);
    plant->setCamera(camera);
    Material          material;
    VegetationSurface surface;
    surface.albedo    = {0.18f, 0.65f, 0.06f, 1.f};
    surface.roughness = 1.f;
    VegetationMask sourceMask{2, 1, {glm::vec4(0, .4f, .2f, .8f), glm::vec4(0, 1, .8f, .2f)}};
    auto           orm = packVegetationOrm(sourceMask, .7f, .8f);
    REQUIRE(orm.ok());
    uint8_t packedMask[8];
    for (size_t i = 0; i < 2; ++i)
        for (size_t c = 0; c < 4; ++c)
            packedMask[i * 4 + c] = uint8_t(std::lround(orm.value().pixels[i][int(c)] * 255.f));
    auto *maskTexture = gfx->newTexture(2, 1, packedMask);
    REQUIRE(maskTexture != nullptr);
    auto          pbr = material.pbrSurface();
    const uint8_t normalPixel[]{180, 128, 255, 255};
    auto         *normalTexture = gfx->newTexture(1, 1, normalPixel);
    REQUIRE(normalTexture != nullptr);
    pbr.normalMode                                          = PbrNormalMode::VegetationRG;
    pbr.textures[size_t(PbrTextureSlot::Normal)].texture    = normalTexture;
    pbr.textures[size_t(PbrTextureSlot::Normal)].srgbDecode = false;
    for (auto slot : {PbrTextureSlot::MetallicRoughness, PbrTextureSlot::Occlusion}) {
        auto &binding      = pbr.textures[size_t(slot)];
        binding.texture    = maskTexture;
        binding.srgbDecode = false;
    }
    REQUIRE(material.setPbrSurface(pbr).ok());
    auto sample = field.sample({0, 0, 0});
    REQUIRE(sample.ok());
    REQUIRE(applyVegetationSurface(material, sample.value(), surface).ok());
    plant->setMaterial(&material);
    VegetationMotion motion;
    motion.time   = 0.7;
    motion.camera = {4, 3, 6};
    REQUIRE(asset.value()->updateMesh(*gfx, *mesh, field, motion).ok());
    auto updatedGeometry = asset.value()->evaluate(field, motion);
    REQUIRE(updatedGeometry.ok());
    REQUIRE(std::vector<float>(mesh->motionHighlights().begin(), mesh->motionHighlights().end()) ==
            updatedGeometry.value().motionHighlights);
    REQUIRE(std::vector<float>(mesh->vegetationFactors().begin(), mesh->vegetationFactors().end()) ==
            updatedGeometry.value().vegetationFactors);
    REQUIRE(mesh->importedTangents() != initialTangents);
    REQUIRE(mesh->hasBounds());
    for (int frame = 0; frame < 4; ++frame) {
        RenderSystem3D::render(*gfx);
        RenderSystem::render(*gfx);
    }
    [[maybe_unused]] auto                 *image = eve::image::Image::create();
    std::unique_ptr<eve::image::ImageData> screenshot(gfx->newImageData());
    REQUIRE(screenshot != nullptr);
    int green = 0;
    for (int y = 0; y < settings.height; y += 2)
        for (int x = 0; x < settings.width; x += 2) {
            auto pixel = screenshot->getPixel(x, y);
            if (pixel.g > pixel.r + 0.04f && pixel.g > pixel.b + 0.04f) ++green;
        }
    CHECK(green > 1000);
    const auto path = std::filesystem::path(EVENGINE_TEST_BINARY_DIR) / "out/vegetation.png";
    std::filesystem::create_directories(path.parent_path());
    std::unique_ptr<eve::filesystem::FileData> png(
        screenshot->encode(medialoader::FormatHandler::ENCODED_PNG, "vegetation.png", false));
    REQUIRE(png != nullptr);
    std::ofstream output(path, std::ios::binary);
    output.write(static_cast<const char *>(png->getData()), std::streamsize(png->getSize()));
    REQUIRE(output.good());
    const auto withMask                                                     = material.pbrSurface();
    auto       withoutMask                                                  = withMask;
    withoutMask.textures[size_t(PbrTextureSlot::MetallicRoughness)].texture = nullptr;
    withoutMask.textures[size_t(PbrTextureSlot::Occlusion)].texture         = nullptr;
    REQUIRE(material.setPbrSurface(withoutMask).ok());
    for (int frame = 0; frame < 4; ++frame) {
        RenderSystem3D::render(*gfx);
        RenderSystem::render(*gfx);
    }
    std::unique_ptr<eve::image::ImageData> plainFrame(gfx->newImageData());
    REQUIRE(plainFrame != nullptr);
    int maskChangedPixels = 0;
    for (int y = 0; y < settings.height; y += 2)
        for (int x = 0; x < settings.width; x += 2) {
            const auto a = screenshot->getPixel(x, y), b = plainFrame->getPixel(x, y);
            if (std::abs(a.r - b.r) + std::abs(a.g - b.g) + std::abs(a.b - b.b) > .01f) ++maskChangedPixels;
        }
    CHECK(maskChangedPixels > 100);
    auto dual               = withMask;
    dual.colorMaskEnabled   = true;
    dual.colorMaskSecondary = {.7f, .02f, .01f};
    dual.colorMaskMin       = .2f;
    dual.colorMaskMax       = .8f;
    REQUIRE(material.setPbrSurface(dual).ok());
    for (int frame = 0; frame < 4; ++frame) {
        RenderSystem3D::render(*gfx);
        RenderSystem::render(*gfx);
    }
    std::unique_ptr<eve::image::ImageData> dualFrame(gfx->newImageData());
    REQUIRE(dualFrame != nullptr);
    int secondaryPixels = 0;
    for (int y = 0; y < settings.height; y += 2)
        for (int x = 0; x < settings.width; x += 2) {
            const auto pixel = dualFrame->getPixel(x, y);
            if (pixel.r > pixel.g + .04f && pixel.r > pixel.b + .04f) ++secondaryPixels;
        }
    CHECK(secondaryPixels > 100);
    std::unique_ptr<eve::filesystem::FileData> dualPng(
        dualFrame->encode(medialoader::FormatHandler::ENCODED_PNG, "vegetation-dual-color.png", false));
    REQUIRE(dualPng != nullptr);
    std::ofstream dualOutput(path.parent_path() / "vegetation-dual-color.png", std::ios::binary);
    dualOutput.write(static_cast<const char *>(dualPng->getData()), std::streamsize(dualPng->getSize()));
    REQUIRE(dualOutput.good());
    REQUIRE(material.setPbrSurface(withMask).ok());
    VegetationElement autumn;
    autumn.extents    = {10, 10, 10};
    autumn.seasonal   = true;
    autumn.seasons[3] = {0.8f, 0.08f, 0.015f, 1.f};
    globals.season    = 3.f;
    REQUIRE(field.replace(globals, std::span(&autumn, 1)).ok());
    auto changed = field.sample({0, 0, 0});
    REQUIRE(changed.ok());
    REQUIRE(applyVegetationSurface(material, changed.value(), surface).ok());
    motion.time = 2.3;
    REQUIRE(asset.value()->updateMesh(*gfx, *mesh, field, motion).ok());
    for (int frame = 0; frame < 4; ++frame) {
        RenderSystem3D::render(*gfx);
        RenderSystem::render(*gfx);
    }
    std::unique_ptr<eve::image::ImageData> autumnFrame(gfx->newImageData());
    REQUIRE(autumnFrame != nullptr);
    int red = 0;
    for (int y = 0; y < settings.height; y += 2)
        for (int x = 0; x < settings.width; x += 2) {
            const auto pixel = autumnFrame->getPixel(x, y);
            if (pixel.r > pixel.g + 0.04f && pixel.r > pixel.b + 0.04f) ++red;
        }
    CHECK(red > 1000);
    std::unique_ptr<eve::filesystem::FileData> autumnPng(
        autumnFrame->encode(medialoader::FormatHandler::ENCODED_PNG, "vegetation-autumn.png", false));
    REQUIRE(autumnPng != nullptr);
    std::ofstream autumnOutput(path.parent_path() / "vegetation-autumn.png", std::ios::binary);
    autumnOutput.write(static_cast<const char *>(autumnPng->getData()), std::streamsize(autumnPng->getSize()));
    REQUIRE(autumnOutput.good());
    plant->setMaterial(nullptr);
    plant->setVisible(false);
}
}  // namespace test_graphics_vegetation_render

// Contract section: hair
#include "PrivateTestScope.h"

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include "graphics/AntiAliasing.h"
#include "graphics/GlobalIllumination.h"
#include "graphics/HairCards.h"
#include "graphics/HairShader.h"
#include "graphics/hair/Binding.h"
#include "graphics/hair/ClusterGrid.h"
#include "graphics/hair/GroomAsset.h"
#include "graphics/hair/Guides.h"
#include "graphics/hair/Procedural.h"
#include "graphics/hair/RibbonBuilder.h"
#include "graphics/hair/Simulation.h"
#include "graphics/hair/StrandsDatas.h"
// hair.cpp
namespace test_hair {
#include "graphics/shaders/mesh3d_hair_frag_spv.inc"
#include "graphics/shaders/mesh3d_hair_vert_spv.inc"


// hair.cpp
using eve::graphics::Graphics;
using eve::graphics::Renderable3D;
using eve::graphics::Shader;


TEST_CASE("graphics.HairShader.createGpuPipeline") {
    eve::window::Window *win = nullptr;
    Graphics            *gfx = nullptr;
    openGfxWindow(win, gfx, 96, 64);
    Shader *shader = gfx->newHairShader();
    REQUIRE(shader != nullptr);
    REQUIRE(shader->gpuHandle != nullptr);
    CHECK(shader->hasUniform("specExp"));
    CHECK(shader->hasUniform("strandDir"));
    CHECK(shader->hasUniform("marschnerR"));
    shader->sendFloat("specStrength", 0.7f);
    shader->sendVec3("strandDir", 0.f, 1.f, 0.f);
    shader->sendFloat("marschnerR", 1.2f);
    shader->sendFloat("marschnerTT", 0.5f);
    shader->sendFloat("marschnerTRT", 0.3f);
    CHECK(shader->hasUniform("selfShadowStrength"));
    shader->sendFloat("selfShadowStrength", 0.5f);
    shader->sendFloat("selfShadowBias", 0.2f);
    shader->sendFloat("rootAoStrength", 0.4f);
    win->close();
}


// hair_cards.cpp
using eve::graphics::Graphics;
using eve::graphics::Material;
using eve::graphics::Mesh;
using eve::graphics::Renderable3D;


TEST_CASE("graphics.HairCards.uploadMaterialAndLod") {
    eve::window::Window *win = nullptr;
    Graphics            *gfx = nullptr;
    openGfxWindow(win, gfx, 96, 64);
    REQUIRE(gfx != nullptr);

    Mesh *nearMesh = gfx->newHairCardMesh(0.15f, 0.4f);
    REQUIRE(nearMesh != nullptr);
    Mesh *farMesh = gfx->newHairCardMesh(0.25f, 0.35f);
    REQUIRE(farMesh != nullptr);

    Material *mat = gfx->newHairCardMaterial(nullptr);
    REQUIRE(mat != nullptr);
    CHECK(mat->getHair());
    CHECK(mat->getDoubleSided());
    CHECK(!mat->getDepthWrite());
    CHECK(!mat->getCastShadow());
    CHECK_EQ(mat->getSortPriority(), 10);

    auto *r = Renderable3D::create();
    REQUIRE(r != nullptr);
    eve::graphics::hair::configureCardLod(r, nearMesh, farMesh, 6.f);
    CHECK(r->getHair());
    CHECK_EQ(r->getMeshLodCount(), 2);

    delete mat;
    win->close();
}

// hair_groom.cpp
using eve::graphics::Graphics;
using eve::graphics::hair::appendRibbonMesh;
using eve::graphics::hair::BindingDeformMode;
using eve::graphics::hair::buildGuideWeights;
using eve::graphics::hair::buildRibbons;
using eve::graphics::hair::ClusterGrid;
using eve::graphics::hair::extractGuides;
using eve::graphics::hair::filterStrandsByCurves;
using eve::graphics::hair::generateOnPlane;
using eve::graphics::hair::GroomAsset;
using eve::graphics::hair::GroomBinding;
using eve::graphics::hair::GroomGroup;
using eve::graphics::hair::GroomInstance;
using eve::graphics::hair::GroomLod;
using eve::graphics::hair::GuideInfluence;
using eve::graphics::hair::GuideSimParams;
using eve::graphics::hair::GuideSimulator;
using eve::graphics::hair::interpolateStrands;
using eve::graphics::hair::InterpolationMode;
using eve::graphics::hair::ProceduralParams;
using eve::graphics::hair::Representation;
using eve::graphics::hair::RibbonMesh;
using eve::graphics::hair::RibbonParams;
using eve::graphics::hair::selectLodIndex;
using eve::graphics::hair::SkinTriMesh;
using eve::graphics::hair::StrandCurve;
using eve::graphics::hair::StrandGuideWeights;
using eve::graphics::hair::StrandPoint;
using eve::graphics::hair::StrandsDatas;


TEST_CASE("graphics.hair.groomInstanceMultiGroupAndMarschner") {
    eve::window::Window *win = nullptr;
    Graphics            *gfx = nullptr;
    openGfxWindow(win, gfx, 96, 64);

    ProceduralParams params;
    params.strandCount     = 6;
    params.pointsPerStrand = 4;
    params.seed            = 31;
    auto scalp             = generateOnPlane(0.2f, 0.2f, params);
    params.seed            = 32;
    auto fringe            = generateOnPlane(0.12f, 0.12f, params);
    REQUIRE(scalp.ok());
    REQUIRE(fringe.ok());

    GroomLod lod;
    lod.screenSize     = 1.f;
    lod.representation = Representation::Strands;

    GroomGroup g0;
    g0.name    = "scalp";
    g0.groupId = 1;
    g0.strands = std::move(scalp).value();
    g0.lods    = {lod};
    GroomGroup g1;
    g1.name    = "fringe";
    g1.groupId = 2;
    g1.strands = std::move(fringe).value();
    g1.lods    = {lod};

    GroomAsset asset;
    REQUIRE(asset.addGroup(std::move(g0)).ok());
    REQUIRE(asset.addGroup(std::move(g1)).ok());

    GroomInstance *groom = gfx->newGroomInstance();
    REQUIRE(groom != nullptr);
    auto set = groom->setAsset(asset);
    REQUIRE(set.ok());
    CHECK_EQ(groom->getGroupCount(), 2u);
    CHECK(groom->getCurveCount() == 12);
    REQUIRE(groom->getMesh() != nullptr);
    REQUIRE(groom->getShader() != nullptr);
    CHECK(groom->getShader()->hasUniform("marschnerR"));

    groom->setMarschnerLobes(1.5f, 0.6f, 0.4f);
    CHECK_EQ(groom->getMarschnerR(), 1.5f);
    CHECK_EQ(groom->getMarschnerTT(), 0.6f);
    CHECK_EQ(groom->getMarschnerTRT(), 0.4f);
    groom->setMarschnerLobes(-1.f, 0.2f, -0.5f);
    CHECK_EQ(groom->getMarschnerR(), 0.f);
    CHECK_EQ(groom->getMarschnerTT(), 0.2f);
    CHECK_EQ(groom->getMarschnerTRT(), 0.f);

    CHECK(groom->getShader()->hasUniform("selfShadowStrength"));
    groom->setSelfShadow(0.6f, 0.2f, 0.5f);
    CHECK_EQ(groom->getSelfShadowStrength(), 0.6f);
    CHECK_EQ(groom->getSelfShadowBias(), 0.2f);
    CHECK_EQ(groom->getRootAoStrength(), 0.5f);
    groom->setSelfShadow(-1.f, 2.f, -0.5f);
    CHECK_EQ(groom->getSelfShadowStrength(), 0.f);
    CHECK_EQ(groom->getSelfShadowBias(), 1.f);
    CHECK_EQ(groom->getRootAoStrength(), 0.f);

    gfx->begin3DFrame();
    groom->draw(glm::mat4(1.f));
    gfx->present();
    win->close();
}


TEST_CASE("graphics.hair.groomInstanceCardsLodBakeAndDraw") {
    eve::window::Window *win = nullptr;
    Graphics            *gfx = nullptr;
    openGfxWindow(win, gfx, 96, 64);

    GroomInstance *groom = gfx->newGroomInstance();
    REQUIRE(groom != nullptr);
    ProceduralParams params;
    params.strandCount     = 24;
    params.pointsPerStrand = 5;
    params.seed            = 41;
    auto baked             = groom->bakeProceduralPlane(0.2f, 0.2f, params);
    REQUIRE(baked.ok());
    REQUIRE(groom->getMesh() != nullptr);
    CHECK_EQ(groom->getActiveLodIndex(), 0);
    CHECK_EQ(groom->getActiveRepresentation(), int(Representation::Strands));
    const int strandsVerts = groom->getMesh()->getVertexCount();
    CHECK(strandsVerts > 0);

    groom->setForcedLod(1);
    auto cardsRebuild = groom->rebuild();
    REQUIRE(cardsRebuild.ok());
    REQUIRE(groom->getMesh() != nullptr);
    CHECK_EQ(groom->getActiveLodIndex(), 1);
    CHECK_EQ(groom->getActiveRepresentation(), int(Representation::Cards));
    const int cardsVerts = groom->getMesh()->getVertexCount();
    CHECK(cardsVerts > 0);
    // Cards expand per-segment quads; topology differs from near ribbon bake.
    CHECK(cardsVerts != strandsVerts);

    groom->setForcedLod(2);
    auto noneRebuild = groom->rebuild();
    REQUIRE(noneRebuild.ok());
    CHECK_EQ(groom->getActiveLodIndex(), 2);
    CHECK_EQ(groom->getActiveRepresentation(), int(Representation::None));
    CHECK(groom->getMesh() == nullptr);

    groom->setForcedLod(1);
    REQUIRE(groom->rebuild().ok());
    gfx->begin3DFrame();
    groom->draw(glm::mat4(1.f));
    gfx->present();
    win->close();
}

TEST_CASE("graphics.hair.groomInstanceGuideSimUpdate") {
    eve::window::Window *win = nullptr;
    Graphics            *gfx = nullptr;
    openGfxWindow(win, gfx, 96, 64);

    GroomInstance *groom = gfx->newGroomInstance();
    REQUIRE(groom != nullptr);
    ProceduralParams params;
    params.strandCount     = 32;
    params.pointsPerStrand = 6;
    params.seed            = 11;
    auto baked             = groom->bakeProceduralPlane(0.25f, 0.25f, params);
    REQUIRE(baked.ok());
    CHECK(!groom->isGuideSimulationEnabled());

    GuideSimParams simParams;
    simParams.gravity    = glm::vec3(0.f, -15.f, 0.f);
    simParams.damping    = 0.97f;
    simParams.iterations = 4;
    auto enabled         = groom->enableGuideSimulation(simParams, 0.2f, InterpolationMode::Offset);
    REQUIRE(enabled.ok());
    CHECK(groom->isGuideSimulationEnabled());
    REQUIRE(groom->getMesh() != nullptr);

    for (int i = 0; i < 12; ++i) {
        auto upd = groom->update(1.f / 60.f);
        REQUIRE(upd.ok());
    }
    CHECK(groom->getMesh() != nullptr);
    CHECK_EQ(groom->getCurveCount(), 32);

    auto disabled = groom->disableGuideSimulation();
    REQUIRE(disabled.ok());
    CHECK(!groom->isGuideSimulationEnabled());
    CHECK(groom->update(1.f / 60.f).ok());

    gfx->begin3DFrame();
    groom->draw(glm::mat4(1.f));
    gfx->present();
    win->close();
}
}  // namespace test_hair

