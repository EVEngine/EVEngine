#include "graphics/Graphics.h"
#include "common/Assert.h"
#include "common/Capability.h"
#include "common/FrameCapture.h"
#include "common/Profile.h"
#include "common/SquirrelBinding.h"
#include "common/config.h"
#include "font/FontData.h"
#include "graphics/ArtifactProvider.h"
#include "graphics/Bloom.h"
#include "graphics/ClusteredLight.h"
#include "graphics/DepthOfField.h"
#include "graphics/DepthOfFieldFocus.h"
#include "graphics/DepthPyramid.h"
#include "graphics/Exposure.h"
#include "graphics/FinalScenePlan.h"
#include "graphics/GraphicsCapabilities.h"
#include "graphics/GraphicsMeshBindings.h"
#include "graphics/GraphicsRgb.h"
#include "graphics/Grass.h"
#include "graphics/HairCards.h"
#include "graphics/HairShader.h"
#include "graphics/IRayTracing.h"
#include "graphics/TreeWind.h"
#include "graphics/hair/GroomInstance.h"

#ifdef EVENGINE_WEBGPU
#include "graphics/webgpu/Graphics.h"
#else
#include "graphics/vulkan/Graphics.h"
#endif
#include "graphics/AlphaMask.h"
#include "graphics/AmbientOcclusion.h"
#include "graphics/AntiAliasing.h"
#include "graphics/CanvasScriptBindings.h"
#include "graphics/ContactShadow.h"
#include "graphics/DamageNumbersBindings.h"
#include "graphics/FogVolume.h"
#include "graphics/Font.h"
#include "graphics/GBuffer.h"
#include "graphics/GlobalIllumination.h"
#include "graphics/GrassWind.h"
#include "graphics/Light.h"
#include "graphics/MapFog.h"
#include "graphics/Material.h"
#include "graphics/Mesh.h"
#include "graphics/Outline.h"
#include "graphics/PcgWaterPhotoMode.h"
#include "graphics/PrimitiveScene.h"
#include "graphics/PrimitiveScriptBindings.h"
#include "graphics/Quad.h"
#include "graphics/ReflectionProbeCapture.h"
#include "graphics/ReflectionProbeRegistry.h"
#include "graphics/RenderControl.h"
#include "graphics/RenderSystem.h"
#include "graphics/RenderSystem3D.h"
#include "graphics/Renderable3DBindings.h"
#include "graphics/ScreenSpaceReflection.h"
#include "graphics/ShaderScriptBindings.h"
#include "graphics/ShadowScheme.h"
#include "graphics/Texture.h"
#include "graphics/VegetationScriptBindings.h"
#include "graphics/Volumetric.h"
#include "graphics/Water.h"
#include "graphics/WaterPlanarReflection.h"
#include "graphics/WaterReflectionMasker.h"
#include "graphics/WaterSystem.h"
#include "graphics/WaterUnderwaterEffects.h"
#include "graphics/Waterfall.h"
#include "image/ImageData.h"

#ifndef EVENGINE_WEBGPU
#include "font/FontData.h"
#endif
#include "common/Diagnostic.h"
#include "common/Exception.h"
#include "common/RenderTrace.h"
#include "common/Resource.h"
#include "common/SquirrelBinding.h"
#include "common/SquirrelOwnership.h"
#include "common/StartupTiming.h"
#include "filesystem/Filesystem.h"
#include "image/Image.h"
#include "image/ImageData.h"


#include <simplesquirrel/simplesquirrel.hpp>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <glm/gtc/type_ptr.hpp>
#include <memory>

namespace eve::graphics {

namespace {


bool copyArrayFloats(ssq::Array arr, std::vector<float>& out) {
    const size_t n = arr.size();
    out.resize(n);
    for (size_t i = 0; i < n; ++i) out[i] = arr.get<float>(i);
    return n > 0;
}

bool copyArrayUints(ssq::Array arr, std::vector<uint32_t>& out) {
    const size_t n = arr.size();
    out.resize(n);
    for (size_t i = 0; i < n; ++i) out[i] = static_cast<uint32_t>(arr.get<int>(i));
    return n > 0;
}

Mesh* newMeshFromArraysScript(Graphics* gfx, ssq::Array posArr, ssq::Array nrmArr, ssq::Array uvArr, int vertexCount,
                              ssq::Array idxArr, int indexCount) {
    std::vector<float>    pos, nrm, uv;
    std::vector<uint32_t> idx;
    copyArrayFloats(posArr, pos);
    copyArrayFloats(nrmArr, nrm);
    copyArrayFloats(uvArr, uv);
    copyArrayUints(idxArr, idx);
    return gfx->newMeshFromArrays(pos.data(), nrm.empty() ? nullptr : nrm.data(), uv.empty() ? nullptr : uv.data(),
                                  vertexCount, idx.empty() ? nullptr : idx.data(), indexCount);
}

bool updateMeshVerticesScript(Graphics* gfx, Mesh* mesh, ssq::Array posArr, ssq::Array nrmArr, ssq::Array uvArr,
                              int vertexCount, ssq::Array idxArr, int indexCount) {
    std::vector<float>    pos, nrm, uv;
    std::vector<uint32_t> idx;
    copyArrayFloats(posArr, pos);
    copyArrayFloats(nrmArr, nrm);
    copyArrayFloats(uvArr, uv);
    copyArrayUints(idxArr, idx);
    return gfx->updateMeshVertices(mesh, pos.data(), nrm.empty() ? nullptr : nrm.data(),
                                   uv.empty() ? nullptr : uv.data(), vertexCount, idx.empty() ? nullptr : idx.data(),
                                   indexCount);
}

void setMesh3DViewProjScript(Graphics* gfx, ssq::Array a) {
    if (a.size() != 16) throw eve::Exception("setMesh3DViewProj: expected 16 floats");
    glm::mat4 m(1.f);
    for (size_t i = 0; i < 16; ++i) glm::value_ptr(m)[i] = a.get<float>(i);
    gfx->setMesh3DViewProj(m);
}

void setMesh3DViewScript(Graphics* gfx, ssq::Array a) {
    if (a.size() != 16) throw eve::Exception("setMesh3DView: expected 16 floats");
    glm::mat4 m(1.f);
    for (size_t i = 0; i < 16; ++i) glm::value_ptr(m)[i] = a.get<float>(i);
    gfx->setMesh3DView(m);
}

void setMesh3DCameraPosScript(Graphics* gfx, float x, float y, float z) { gfx->setMesh3DCameraPos(glm::vec3(x, y, z)); }

void setCanvasScript(Graphics* gfx, ssq::Object obj) {
    if (obj.isNull()) {
        gfx->setCanvas(nullptr);
        return;
    }
    gfx->setCanvas(obj.toPtrUnsafe<Canvas*>());
}

void setShaderScript(Graphics* gfx, ssq::Object obj) {
    if (obj.isNull()) {
        gfx->setShader();
        return;
    }
    gfx->setShader(obj.toPtrUnsafe<Shader*>());
}

}  // namespace

Graphics::Graphics()
    : rayTracing_(eve::cap::ProviderRef<IRayTracing>::bind()), frameCaptures_(std::make_unique<FrameCaptureStore>()) {
    primitiveScene_ = std::make_shared<PrimitiveScene>();
    // The window module owns the native window; we own the render surface.
    // Register as its surface host so window never has to include graphics.
    // The query happens after native window creation, so this pointer is valid
    // by the time it is used; see common/WindowSurfaceHost.h.
    eve::cap::provide<IWindowSurfaceHost>(this);
    eve::cap::provide<IFramePresentation>(this);
    eve::cap::provide<IRenderFrameCapture>(frameCaptures_.get());
    registerGraphicsCapabilities();
    registerGraphicsArtifactProvider(this);
}

eve::OptionalRef<IRayTracing> Graphics::rayTracingService() const noexcept {
    if (!rayTracing_) return std::nullopt;
    return std::ref(*rayTracing_);
}

Graphics::~Graphics() {
    eve::cap::revoke<IRenderFrameCapture>(frameCaptures_.get());
    eve::cap::revoke<IFramePresentation>(this);
    retireResourceLifetime();
    // Derived backends detach first, while their virtual releaseMesh boundary
    // is still live. This base path covers host-only Graphics subclasses.
    detachGraphicsArtifactProvider(this);
    // Out-of-line so unique_ptr members of effect classes (Outline, AO, GI, …)
    // are destroyed where the complete types are visible.
}

FrameCaptureStore& Graphics::frameCaptures() { return *frameCaptures_; }

#ifdef EVENGINE_WEBGPU
Module_IMPL(Graphics, new eve::graphics::webgpu::Graphics());
#else
Module_IMPL(Graphics, new vulkan::Graphics());
#endif

void Graphics::retireStreamTextures() {
    for (auto it = streamTextureRetirements_.begin(); it != streamTextureRetirements_.end();) {
        if (!it->owner.expired()) {
            ++it;
            continue;
        }
        if (releaseTexture(it->texture)) {
            delete it->texture;
            it = streamTextureRetirements_.erase(it);
        } else {
            ++it;
        }
    }
}

void Graphics::render3D() {
    ++mesh3dDrawEpoch_;
    pushValidationScope();
    recordingEngine3D_ = true;
    eve::debug::rtFrameBegin();
    RenderSystem3D::render(*this);
    eve::debug::rtFrameEnd();
    recordingEngine3D_ = false;
    popValidationScope();
}

void Graphics::renderScene3DToCanvas(Canvas* canvas, Camera3D* camera) {
    pushValidationScope();
    RenderSystem3D::renderToCanvas(*this, canvas, camera, 0xffffffffu, 1.f, true, true, nullptr, nullptr, 1.f, true);
    popValidationScope();
}

void Graphics::renderScene3DWithShadowsToCanvas(Canvas* canvas, Camera3D* camera) {
    if (!canvas || !camera) return;
    pushValidationScope();
    RenderSystem3D::renderWithShadowsToCanvas(*this, *canvas, *camera);
    popValidationScope();
}

Shader* Graphics::prepareSceneColorResolveShader(Texture* scene) {
    if (!scene) return nullptr;
    AntiAliasing* aa   = pipelineAntiAliasing();
    const bool    doAA = !renderControl_ || renderControl_->isEnabled("aa") || renderControl_->isEnabled("taa");
    aa->setMode("fxaa");
    if (doAA) {
        const std::string requested = renderControl_ ? renderControl_->getPostProcessQuality() : "high";
        const std::string quality   = requested == "ultra" ? "high" : requested;
        if (aa->getQuality() != quality) aa->setQuality(quality);
    } else {
        if (aa->getMode() == "fxaa") {
            aa->setFloat("edgeThreshold", 1.f);
            aa->setFloat("edgeThresholdMin", 1.f);
            aa->setFloat("subpix", 0.f);
        }
    }
    aa->prepareSource(scene);
    return aa->getShader();
}

void Graphics::drawScene3DRGBA(float x, float y, float w, float h, float r, float g, float b, float a) {
    Texture* scene = getSceneColorTexture();
    if (!scene) return;
    // Queue a scene-color blit at this 2D overlay slot so present() owns
    // AA/Bloom/Exposure + ACES. Running prepareFinalSceneTexture here would
    // setCanvas() (ending the still-open scene pass and queueing auto-resolve)
    // then blit the HDR result through the LDR textured pipeline *on top of*
    // the auto ACES composite — two fullscreen 3D quads that strobe.
    drawTexturedRectShaderUV(scene, nullptr, x, y, w, h, 0.f, 0.f, 1.f, 1.f, Color(r, g, b, a), false,
                             BlendMode::Opaque);
}

void Graphics::drawCanvasRGBA(Canvas* canvas, float x, float y, float w, float h, float r, float g, float b, float a) {
    if (!canvas) return;
    Texture* tex = canvas->getTexture();
    if (!tex) return;
    drawTexturedRect(tex, x, y, w, h, Color(r, g, b, a));
}

void Graphics::setDirectionalLight(float dx, float dy, float dz, float r, float g, float b) {
    RenderSystem3D::setDirectionalLight(dx, dy, dz, r, g, b);
}

Material* Graphics::newMaterial() { return new Material(); }

RenderControl* Graphics::getRenderControl() {
    if (!renderControl_) {
        renderControl_ = std::make_unique<RenderControl>();
        renderControl_->attach(this);
        // Phase D: desktop→Hybrid when deferred is available; CI/mobile stay ForwardPlus.
        // Explicit EVENGINE_LIGHTING_MODE overrides the suggested preset.
        auto applied = renderControl_->applySuggestedLightingPreset();
        applied.ignore();
        renderControl_->compile();
    }
    return renderControl_.get();
}

void Graphics::expose(ssq::Table& table) {
    auto cls = table.addClass(name, Graphics::create, false);
    expose(cls);

    exposePrimitiveScriptBindings(table, cls);
    exposeGrassWindBindings(table);
    exposeDepthOfFieldFocusBindings(table);
    auto depthOfField = table.addClass<DepthOfField>(
        "DepthOfField", std::function<DepthOfField*()>([]() -> DepthOfField* { return nullptr; }), true);
    depthOfField.addFunc("apply", &DepthOfField::apply);
    exposeWaterSystemBindings(table);
    exposeWaterPlanarReflectionBindings(table);
    exposeWaterReflectionMaskerBindings(table);
    exposePcgWaterPhotoModeBindings(table);
    exposeWaterUnderwaterEffectsBindings(table);
    exposeShaderScriptBindings(table, cls);
    exposeVegetationScriptBindings(table, cls);
    exposeCanvasScriptBindings(table);

    exposeFontAndDamageNumberBindings(table, cls);

    auto maskCls = table.addClass<AlphaMask>("AlphaMask",
                                             std::function<AlphaMask*()>([]() -> AlphaMask* { return nullptr; }), true);
    maskCls.addFunc("setThreshold", &AlphaMask::setThreshold);
    maskCls.addFunc("getThreshold", &AlphaMask::getThreshold);
    maskCls.addFunc("setSoftness", &AlphaMask::setSoftness);
    maskCls.addFunc("getSoftness", &AlphaMask::getSoftness);
    maskCls.addFunc("setInverted", &AlphaMask::setInverted);
    maskCls.addFunc("getInverted", &AlphaMask::getInverted);
    maskCls.addFunc("draw", &AlphaMask::draw);

    auto mapFogCls =
        table.addClass<MapFog>("MapFog", std::function<MapFog*()>([]() -> MapFog* { return nullptr; }), true);
    mapFogCls.addFunc("update", &MapFog::update);
    mapFogCls.addFunc("setTime", &MapFog::setTime);
    mapFogCls.addFunc("getTime", &MapFog::getTime);
    mapFogCls.addFunc("setCloudTexture", &MapFog::setCloudTexture);
    mapFogCls.addFunc("getCloudTexture", &MapFog::getCloudTexture);
    mapFogCls.addFunc("setMaskTexture", &MapFog::setMaskTexture);
    mapFogCls.addFunc("getMaskTexture", &MapFog::getMaskTexture);
    mapFogCls.addFunc("setCloudTiling", &MapFog::setCloudTiling);
    mapFogCls.addFunc("setCloudSpeed", &MapFog::setCloudSpeed);
    mapFogCls.addFunc("setDistort", &MapFog::setDistort);
    mapFogCls.addFunc("setDistortFix", &MapFog::setDistortFix);
    mapFogCls.addFunc("setFogColor", &MapFog::setFogColor);
    mapFogCls.addFunc("setFogAlpha", &MapFog::setFogAlpha);
    mapFogCls.addFunc("setEdgeSoftness", &MapFog::setEdgeSoftness);
    mapFogCls.addFunc("setShadowEnabled", &MapFog::setShadowEnabled);
    mapFogCls.addFunc("setShadow", &MapFog::setShadow);
    mapFogCls.addFunc("setSelectStrength", &MapFog::setSelectStrength);
    mapFogCls.addFunc("setDissolveScale", &MapFog::setDissolveScale);
    mapFogCls.addFunc("setCloudMix", &MapFog::setCloudMix);
    mapFogCls.addFunc("setCloudDensity", &MapFog::setCloudDensity);
    mapFogCls.addFunc("getCloudTileA", &MapFog::getCloudTileA);
    mapFogCls.addFunc("getCloudTileB", &MapFog::getCloudTileB);
    mapFogCls.addFunc("getFogAlpha", &MapFog::getFogAlpha);
    mapFogCls.addFunc("getShadowEnabled", &MapFog::getShadowEnabled);
    mapFogCls.addFunc("makeCloudTexture", &MapFog::makeCloudTexture);
    mapFogCls.addFunc("draw", &MapFog::draw);

    auto texCls =
        table.addClass<Texture>("Texture", std::function<Texture*()>([]() -> Texture* { return nullptr; }), true);
    texCls.addFunc("setCastOcclusion", &Texture::setCastOcclusion);
    texCls.addFunc("getCastOcclusion", &Texture::getCastOcclusion);
    texCls.addFunc("getWidth", &Texture::getWidth);
    texCls.addFunc("getHeight", &Texture::getHeight);
    texCls.addFunc("getMipmapCount", &Texture::getMipmapCount);
    texCls.addFunc("setAlphaConvention", &Texture::setAlphaConvention);
    texCls.addFunc("getAlphaConvention", &Texture::getAlphaConvention);

    // Texture / Mesh expose occlusion flags used by volumetric light shafts.
    // (create returns null — instances come from Graphics::newTexture / newMesh*)

    exposeGraphicsMeshes(table);

    auto quad = table.addClass<Quad>("Quad", std::function<Quad*()>([]() -> Quad* { return nullptr; }), true);
    quad.addFunc("setViewport", &Quad::setViewport);
    quad.addFunc("getX", &Quad::getX);
    quad.addFunc("getY", &Quad::getY);
    quad.addFunc("getWidth", &Quad::getWidth);
    quad.addFunc("getHeight", &Quad::getHeight);

    auto shader = table.addClass<Shader>("Shader", std::function<Shader*()>([]() -> Shader* { return nullptr; }), true);
    shader.addFunc("setVertexDisplacementBound", [](Shader* self, float radius) {
        auto result = self->setVertexDisplacementBound(radius);
        if (!result) throw Exception("%s", result.error()->message().c_str());
    });
    shader.addFunc("setFragmentInstanceCompatible",
                   [](Shader* self, bool compatible) { self->setFragmentInstanceCompatible(compatible); });
    shader.addFunc("clearVertexDisplacementBound", [](Shader* self) { self->clearVertexDisplacementBound(); });
    shader.addFunc("declareFloat", &Shader::declareFloat);
    shader.addFunc("declareVec2", &Shader::declareVec2);
    shader.addFunc("declareVec3", &Shader::declareVec3);
    shader.addFunc("declareVec4", &Shader::declareVec4);
    shader.addFunc("declareMatrix", &Shader::declareMatrix);
    shader.addFunc("sendFloat", &Shader::sendFloat);
    shader.addFunc("sendVec2", &Shader::sendVec2);
    shader.addFunc("sendVec3", &Shader::sendVec3);
    shader.addFunc("sendVec4", &Shader::sendVec4);
    shader.addFunc("setMeshTexture", [](Shader* self, int slot, Texture* texture) {
        if (slot < 0) throw Exception("Shader.setMeshTexture: slot must be in [0,4)");
        auto result = self->setMeshTexture(static_cast<std::size_t>(slot), texture);
        if (!result) throw Exception("Shader.setMeshTexture: slot must be in [0,4)");
    });
    shader.addFunc("hasUniform", &Shader::hasUniform);
    shader.addFunc("getUniformIndex", &Shader::getUniformIndex);

    // ECS entities live in the registry buffer (not standalone new/delete).
    // Squirrel must not delete them on VM shutdown or close asserts
    // _CrtIsValidHeapPointer.
    auto cam2d = table.addClass<Camera2D>("Camera2D",
                                          std::function<Camera2D*()>([]() { return Camera2D::createCamera(); }), false);
    cam2d.addFunc("setAmbient", &Camera2D::setAmbient);
    cam2d.addFunc("setPosition", &Camera2D::setPosition);
    cam2d.addFunc("getX", &Camera2D::getX);
    cam2d.addFunc("getY", &Camera2D::getY);
    cam2d.addFunc("setZoom", &Camera2D::setZoom);
    cam2d.addFunc("getZoom", &Camera2D::getZoom);
    cam2d.addFunc("setPixelConfig",
                  [vm = table.getHandle()](Camera2D* self, float pixelsPerUnit, int refWidth, int refHeight) {
                      return eve::script::projectResult(vm, self->setPixelConfig(pixelsPerUnit, refWidth, refHeight));
                  });
    cam2d.addFunc("clearPixelConfig", &Camera2D::clearPixelConfig);
    cam2d.addFunc("setPixelPerfect", &Camera2D::setPixelPerfect);
    cam2d.addFunc("getPixelPerfect", &Camera2D::getPixelPerfect);
    cam2d.addFunc("setPixelSnap", &Camera2D::setPixelSnap);
    cam2d.addFunc("getPixelSnap", &Camera2D::getPixelSnap);
    cam2d.addFunc("applyPixelPerfect", [vm = table.getHandle()](Camera2D* self, int viewWidth, int viewHeight) {
        return eve::script::projectResult(vm, self->applyPixelPerfect(viewWidth, viewHeight));
    });
    cam2d.addFunc("getPixelsPerUnit", &Camera2D::getPixelsPerUnit);
    cam2d.addFunc("getPixelRefWidth", &Camera2D::getPixelRefWidth);
    cam2d.addFunc("getPixelRefHeight", &Camera2D::getPixelRefHeight);
    cam2d.addFunc("getPixelScale", &Camera2D::getPixelScale);
    cam2d.addFunc("screenToWorldX", &Camera2D::screenToWorldX);
    cam2d.addFunc("screenToWorldY", &Camera2D::screenToWorldY);
    cam2d.addFunc("worldToScreenX", &Camera2D::worldToScreenX);
    cam2d.addFunc("worldToScreenY", &Camera2D::worldToScreenY);

    auto light = table.addClass<Light2D>(
        "Light2D", std::function<Light2D*()>([]() { return Light2D::createLight("point"); }), false);
    light.addFunc("setType", &Light2D::setType);
    light.addFunc("getType", &Light2D::getType);
    light.addFunc("setPosition", &Light2D::setPosition);
    light.addFunc("getX", &Light2D::getX);
    light.addFunc("getY", &Light2D::getY);
    light.addFunc("setDirection", &Light2D::setDirection);
    light.addFunc("getDirX", &Light2D::getDirX);
    light.addFunc("getDirY", &Light2D::getDirY);
    light.addFunc("setColor", &Light2D::setColor);
    light.addFunc("setRadius", &Light2D::setRadius);
    light.addFunc("getRadius", &Light2D::getRadius);
    light.addFunc("setSpotAngle", &Light2D::setSpotAngle);
    light.addFunc("getSpotAngle", &Light2D::getSpotAngle);
    light.addFunc("setSpotSoftness", &Light2D::setSpotSoftness);
    light.addFunc("getSpotSoftness", &Light2D::getSpotSoftness);
    light.addFunc("setEnabled", &Light2D::setEnabled);
    light.addFunc("isEnabled", &Light2D::isEnabled);
    light.addFunc("setVolumetric", &Light2D::setVolumetric);
    light.addFunc("getVolumetric", &Light2D::getVolumetric);
    light.addFunc("setVolumetricIntensity", &Light2D::setVolumetricIntensity);
    light.addFunc("getVolumetricIntensity", &Light2D::getVolumetricIntensity);
    light.addFunc("setVolumetricOnly", &Light2D::setVolumetricOnly);
    light.addFunc("getVolumetricOnly", &Light2D::getVolumetricOnly);
    light.addFunc("setCanvas", &Light2D::setCanvas);
    table.addFunc("createEmissiveLight2D",
                  std::function<Light2D *(float, float, float, float, float, float, float)>(
                      [](float x, float y, float r, float g, float b, float intensity, float radius) {
                          return Light2D::createEmissiveProxy(x, y, r, g, b, intensity, radius);
                      }));

    auto cam = table.addClass<Camera3D>("Camera3D",
                                        std::function<Camera3D*()>([]() { return Camera3D::createCamera(); }), false);
    cam.addFunc("setEye", &Camera3D::setEye);
    cam.addFunc("getEyeX", &Camera3D::getEyeX);
    cam.addFunc("getEyeY", &Camera3D::getEyeY);
    cam.addFunc("getEyeZ", &Camera3D::getEyeZ);
    cam.addFunc("setTarget", &Camera3D::setTarget);
    cam.addFunc("getTargetX", &Camera3D::getTargetX);
    cam.addFunc("getTargetY", &Camera3D::getTargetY);
    cam.addFunc("getTargetZ", &Camera3D::getTargetZ);
    cam.addFunc("setUp", &Camera3D::setUp);
    cam.addFunc("setFov", &Camera3D::setFov);
    cam.addFunc("getFov", &Camera3D::getFov);
    cam.addFunc("setOrthographic", &Camera3D::setOrthographic);
    cam.addFunc("setPerspective", &Camera3D::setPerspective);
    cam.addFunc("isOrthographic", &Camera3D::isOrthographic);
    cam.addFunc("getOrthoHeight", &Camera3D::getOrthoHeight);
    cam.addFunc("setPixelConfig",
                [vm = table.getHandle()](Camera3D* self, float pixelsPerUnit, int refWidth, int refHeight) {
                    return eve::script::projectResult(vm, self->setPixelConfig(pixelsPerUnit, refWidth, refHeight));
                });
    cam.addFunc("clearPixelConfig", &Camera3D::clearPixelConfig);
    cam.addFunc("hasPixelConfig", &Camera3D::hasPixelConfig);
    cam.addFunc("setPixelSnap", &Camera3D::setPixelSnap);
    cam.addFunc("getPixelSnap", &Camera3D::getPixelSnap);
    cam.addFunc("getPixelsPerUnit", &Camera3D::getPixelsPerUnit);
    cam.addFunc("getPixelRefWidth", &Camera3D::getPixelRefWidth);
    cam.addFunc("getPixelRefHeight", &Camera3D::getPixelRefHeight);
    cam.addFunc("getPixelScale", &Camera3D::getPixelScale);
    cam.addFunc("applyPixelPerfect", [vm = table.getHandle()](Camera3D* self, int viewWidth, int viewHeight) {
        return eve::script::projectResult(vm, self->applyPixelPerfect(viewWidth, viewHeight));
    });
    cam.addFunc("setPixelOrthographic", [vm = table.getHandle()](Camera3D* self, float pixelsPerUnit, int viewWidth,
                                                                 int viewHeight, int refWidth, int refHeight) {
        return eve::script::projectResult(
            vm, self->setPixelOrthographic(pixelsPerUnit, viewWidth, viewHeight, refWidth, refHeight));
    });
    cam.addFunc("snapToPixelGrid", &Camera3D::snapToPixelGrid);
    cam.addFunc("setClipPlanes", &Camera3D::setClipPlanes);
    cam.addFunc("getNearClip", &Camera3D::getNearClip);
    cam.addFunc("getFarClip", &Camera3D::getFarClip);
    cam.addFunc("setPhysicalLens", &Camera3D::setPhysicalLens);
    cam.addFunc("getAperture", &Camera3D::getAperture);
    cam.addFunc("getFocalLength", &Camera3D::getFocalLength);
    cam.addFunc("setLayerCullDistance", &Camera3D::setLayerCullDistance);
    cam.addFunc("getLayerCullDistance", &Camera3D::getLayerCullDistance);
    cam.addFunc("setShadowLayerCullDistance", &Camera3D::setShadowLayerCullDistance);
    cam.addFunc("getShadowLayerCullDistance", &Camera3D::getShadowLayerCullDistance);
    cam.addFunc("setActive", &Camera3D::setActive);
    cam.addFunc("setAmbient", &Camera3D::setAmbient);
    cam.addFunc("setEnvMap", &Camera3D::setEnvMap);
    cam.addFunc("setEnvIntensity", &Camera3D::setEnvIntensity);
    cam.addFunc("setExposure", &Camera3D::setExposure);
    cam.addFunc("getExposure", &Camera3D::getExposure);
    cam.addFunc("setAutoExposure", &Camera3D::setAutoExposure);
    cam.addFunc("isAutoExposure", &Camera3D::isAutoExposure);
    cam.addFunc("setBloom", &Camera3D::setBloom);
    cam.addFunc("getBloomIntensity", &Camera3D::getBloomIntensity);
    cam.addFunc("getBloomThreshold", &Camera3D::getBloomThreshold);
    cam.addFunc("setDepthOfField", &Camera3D::setDepthOfField);
    cam.addFunc("clearDepthOfField", &Camera3D::clearDepthOfField);
    cam.addFunc("getDofFocusDistance", &Camera3D::getDofFocusDistance);
    cam.addFunc("getDofMaxBlur", &Camera3D::getDofMaxBlur);
    cam.addFunc("getDofFocusRange", &Camera3D::getDofFocusRange);
    cam.addFunc("setEnvProbe", &Camera3D::setEnvProbe);
    cam.addFunc("clearEnvProbe", &Camera3D::clearEnvProbe);
    cam.addFunc("hasEnvProbe", &Camera3D::hasEnvProbe);
    cam.addFunc("getEnvProbeCenterX", &Camera3D::getEnvProbeCenterX);
    cam.addFunc("getEnvProbeCenterY", &Camera3D::getEnvProbeCenterY);
    cam.addFunc("getEnvProbeCenterZ", &Camera3D::getEnvProbeCenterZ);
    cam.addFunc("getEnvProbeExtentX", &Camera3D::getEnvProbeExtentX);
    cam.addFunc("getEnvProbeExtentY", &Camera3D::getEnvProbeExtentY);
    cam.addFunc("getEnvProbeExtentZ", &Camera3D::getEnvProbeExtentZ);
    cam.addFunc("setReflectionProbe", &Camera3D::setReflectionProbe);
    cam.addFunc("clearReflectionProbe", &Camera3D::clearReflectionProbe);
    cam.addFunc("getReflectionProbeCount", &Camera3D::getReflectionProbeCount);
    cam.addFunc("screenToRay", &Camera3D::screenToRay);
    cam.addFunc("getScreenRayOriginX", &Camera3D::getScreenRayOriginX);
    cam.addFunc("getScreenRayOriginY", &Camera3D::getScreenRayOriginY);
    cam.addFunc("getScreenRayOriginZ", &Camera3D::getScreenRayOriginZ);
    cam.addFunc("getScreenRayDirX", &Camera3D::getScreenRayDirX);
    cam.addFunc("getScreenRayDirY", &Camera3D::getScreenRayDirY);
    cam.addFunc("getScreenRayDirZ", &Camera3D::getScreenRayDirZ);

    auto light3d = table.addClass<Light3D>(
        "Light3D", std::function<Light3D*()>([]() { return Light3D::createLight("point"); }), false);
    light3d.addFunc("setType", &Light3D::setType);
    light3d.addFunc("getType", &Light3D::getType);
    light3d.addFunc("setPosition", &Light3D::setPosition);
    light3d.addFunc("getX", &Light3D::getX);
    light3d.addFunc("getY", &Light3D::getY);
    light3d.addFunc("getZ", &Light3D::getZ);
    light3d.addFunc("setDirection", &Light3D::setDirection);
    light3d.addFunc("getDirX", &Light3D::getDirX);
    light3d.addFunc("getDirY", &Light3D::getDirY);
    light3d.addFunc("getDirZ", &Light3D::getDirZ);
    light3d.addFunc("setColor", &Light3D::setColor);
    light3d.addFunc("setRadius", &Light3D::setRadius);
    light3d.addFunc("getRadius", &Light3D::getRadius);
    light3d.addFunc("setSpotAngle", &Light3D::setSpotAngle);
    light3d.addFunc("getSpotAngle", &Light3D::getSpotAngle);
    light3d.addFunc("setSpotSoftness", &Light3D::setSpotSoftness);
    light3d.addFunc("getSpotSoftness", &Light3D::getSpotSoftness);
    light3d.addFunc("setEnabled", &Light3D::setEnabled);
    light3d.addFunc("isEnabled", &Light3D::isEnabled);
    light3d.addFunc("setCastShadow", &Light3D::setCastShadow);
    light3d.addFunc("getCastShadow", &Light3D::getCastShadow);
    light3d.addFunc("setShadowMethod", &Light3D::setShadowMethod);
    light3d.addFunc("getShadowMethod", &Light3D::getShadowMethod);
    light3d.addFunc("setShadowBias", &Light3D::setShadowBias);
    light3d.addFunc("getShadowBias", &Light3D::getShadowBias);
    light3d.addFunc("setShadowStrength", &Light3D::setShadowStrength);
    light3d.addFunc("getShadowStrength", &Light3D::getShadowStrength);
    light3d.addFunc("setVolumetric", &Light3D::setVolumetric);
    light3d.addFunc("getVolumetric", &Light3D::getVolumetric);
    light3d.addFunc("setVolumetricIntensity", &Light3D::setVolumetricIntensity);
    light3d.addFunc("getVolumetricIntensity", &Light3D::getVolumetricIntensity);
    light3d.addFunc("setVolumetricOnly", &Light3D::setVolumetricOnly);
    light3d.addFunc("getVolumetricOnly", &Light3D::getVolumetricOnly);
    table.addFunc("createEmissiveLight3D",
                  std::function<Light3D *(float, float, float, float, float, float, float, float)>(
                      [](float x, float y, float z, float r, float g, float b, float intensity,
                         float radius) {
                          return Light3D::createEmissiveProxy(x, y, z, r, g, b, intensity, radius);
                      }));
    detail::exposeRenderable3DBindings(table);

    auto sprite2d = table.addClass<Renderable2D>(
        "Sprite2D", std::function<Renderable2D*()>([]() { return Renderable2D::create(); }), false);
    sprite2d.addFunc("setPosition", &Renderable2D::setPosition);
    sprite2d.addFunc("getX", &Renderable2D::getX);
    sprite2d.addFunc("getY", &Renderable2D::getY);
    sprite2d.addFunc("setRotation", &Renderable2D::setRotation);
    sprite2d.addFunc("getRotation", &Renderable2D::getRotation);
    sprite2d.addFunc("setScale", &Renderable2D::setScale);
    sprite2d.addFunc("getScaleX", &Renderable2D::getScaleX);
    sprite2d.addFunc("getScaleY", &Renderable2D::getScaleY);
    sprite2d.addFunc("setSize", &Renderable2D::setSize);
    sprite2d.addFunc("getWidth", &Renderable2D::getWidth);
    sprite2d.addFunc("getHeight", &Renderable2D::getHeight);
    sprite2d.addFunc("setTexture", &Renderable2D::setTexture);
    sprite2d.addFunc("getTexture", &Renderable2D::getTexture);
    sprite2d.addFunc("setNormalTexture", &Renderable2D::setNormalTexture);
    sprite2d.addFunc("getNormalTexture", &Renderable2D::getNormalTexture);
    sprite2d.addFunc("setQuad", &Renderable2D::setQuad);
    sprite2d.addFunc("getQuad", &Renderable2D::getQuad);
    sprite2d.addFunc("setColor", &Renderable2D::setColor);
    sprite2d.addFunc("setLayer", &Renderable2D::setLayer);
    sprite2d.addFunc("getLayer", &Renderable2D::getLayer);
    sprite2d.addFunc("setVisible", &Renderable2D::setVisible);
    sprite2d.addFunc("getVisible", &Renderable2D::getVisible);
    sprite2d.addFunc("setReceiveLight", &Renderable2D::setReceiveLight);
    sprite2d.addFunc("getReceiveLight", &Renderable2D::getReceiveLight);
    sprite2d.addFunc("setBlend", &Renderable2D::setBlend);
    sprite2d.addFunc("getBlend", &Renderable2D::getBlend);
    sprite2d.addFunc("setAnchor", &Renderable2D::setAnchor);
    sprite2d.addFunc("getAnchorX", &Renderable2D::getAnchorX);
    sprite2d.addFunc("getAnchorY", &Renderable2D::getAnchorY);
    sprite2d.addFunc("setFlip", &Renderable2D::setFlip);
    sprite2d.addFunc("getFlipX", &Renderable2D::getFlipX);
    sprite2d.addFunc("getFlipY", &Renderable2D::getFlipY);
    sprite2d.addFunc("setFrameLayout", &Renderable2D::setFrameLayout);
    sprite2d.addFunc("setCastOcclusion", &Renderable2D::setCastOcclusion);
    sprite2d.addFunc("getCastOcclusion", &Renderable2D::getCastOcclusion);
    sprite2d.addFunc("destroy", [](Renderable2D* self) { self->release(); });

    auto material =
        table.addClass<Material>("Material", std::function<Material*()>([]() -> Material* { return nullptr; }), true);
    material.addFunc("setShadingModel", &Material::setShadingModel);
    material.addFunc("getShadingModel", &Material::getShadingModel);
    material.addFunc(
        "setFoliageTranslucency",
        [vm = table.getHandle()](Material* self, float red, float green, float blue, float intensity, float strength,
                                 float normalDistortion, float scattering, float direct, float ambient, float shadow) {
            return eve::script::projectResult(
                vm, self->setFoliageTranslucency(red, green, blue, intensity, strength, normalDistortion, scattering,
                                                 direct, ambient, shadow));
        });
    material.addFunc("setClearcoat", [vm = table.getHandle()](Material* self, float factor, float roughness) {
        return eve::script::projectResult(vm, self->setClearcoat(factor, roughness));
    });
    material.addFunc("setFoliageWindTime", [vm = table.getHandle()](Material* self, float seconds) {
        return eve::script::projectResult(vm, self->setFoliageWindTime(seconds));
    });
    material.addFunc("setAlbedoTexture", &Material::setAlbedoTexture);
    material.addFunc("getAlbedoTexture", &Material::getAlbedoTexture);
    material.addFunc("setAlbedoUvOffset", [vm = table.getHandle()](Material* self, float u, float v) {
        return eve::script::projectResult(vm, self->setAlbedoUvOffset(u, v));
    });
    material.addFunc("getAlbedoUvOffsetU", &Material::getAlbedoUvOffsetU);
    material.addFunc("getAlbedoUvOffsetV", &Material::getAlbedoUvOffsetV);
    material.addFunc("setAlbedoUvScale", [vm = table.getHandle()](Material* self, float u, float v) {
        return eve::script::projectResult(vm, self->setAlbedoUvScale(u, v));
    });
    material.addFunc("getAlbedoUvScaleU", &Material::getAlbedoUvScaleU);
    material.addFunc("getAlbedoUvScaleV", &Material::getAlbedoUvScaleV);
    material.addFunc("setAlbedoUvRotation", [vm = table.getHandle()](Material* self, float radians) {
        return eve::script::projectResult(vm, self->setAlbedoUvRotation(radians));
    });
    material.addFunc("getAlbedoUvRotation", &Material::getAlbedoUvRotation);
    material.addFunc("setNormalTexture", &Material::setNormalTexture);
    material.addFunc("getNormalTexture", &Material::getNormalTexture);
    material.addFunc("setHeightTexture", &Material::setHeightTexture);
    material.addFunc("getHeightTexture", &Material::getHeightTexture);
    material.addFunc("enableDiskVirtualTexture", [vm = table.getHandle()](Material* self, const std::string& path,
                                                                          int capacity, int batch, int readMiB,
                                                                          int gpuMiB) {
        if (path.empty() || capacity <= 0 || batch <= 0 || readMiB <= 0 || gpuMiB <= 0 || readMiB > 2048 ||
            gpuMiB > 2048)
            return eve::script::projectResult(
                vm, Result<void>::failure(Diagnostic::error(
                        DiagnosticCode::InvalidArgument,
                        "Disk residency/batch and MiB budgets must be positive; budgets must be at most 2048 MiB")));
        VirtualTextureStreamingConfig config{};
        config.blend.diskPackage          = path;
        config.blend.residentPageCapacity = static_cast<std::size_t>(capacity);
        config.maxDecodesPerUpdate        = static_cast<std::size_t>(batch);
        config.diskReadBudgetBytes        = static_cast<std::size_t>(readMiB) * 1024u * 1024u;
        config.diskGpuBudgetBytes         = static_cast<std::size_t>(gpuMiB) * 1024u * 1024u;
        return eve::script::projectResult(vm, self->enableVirtualTexture(config));
    });
    material.addFunc("requestVirtualTexturePage", [vm = table.getHandle()](Material* self, int x, int y) {
        return eve::script::projectResult(vm, self->requestVirtualTexturePage(x, y));
    });
    material.addFunc("prepareDiskVirtualTexture", [vm = table.getHandle()](Material* self) {
        return eve::script::projectResult(vm, self->prepareDiskVirtualTexture(*Graphics::create()));
    });
    material.addFunc("enableVirtualTexture",
                     [](Material* self, int width, int height, int tileSize, int borderSize, int residentCapacity,
                        int maxDecodesPerUpdate) {
                         if (!self) throw eve::Exception("Material.enableVirtualTexture: null self");
                         VirtualTextureStreamingConfig config{};
                         config.blend.width                = width;
                         config.blend.height               = height;
                         config.blend.tileSize             = tileSize;
                         config.blend.borderSize           = borderSize;
                         config.blend.residentPageCapacity = std::size_t(std::max(1, residentCapacity));
                         config.maxDecodesPerUpdate        = std::size_t(std::max(1, maxDecodesPerUpdate));
                         auto result                       = self->enableVirtualTexture(config);
                         if (!result.ok()) throw eve::Exception("%s", result.status().describe().c_str());
                     });
    auto addMaterialVtLayer = [](Material* self, image::ImageData* albedo, image::ImageData* normal,
                                 image::ImageData* weight, float uvScale, float constantWeight, float heightContrast) {
        if (!self) throw eve::Exception("Material.addVirtualTextureLayer: null self");
        if (!albedo) throw eve::Exception("Material.addVirtualTextureLayer: albedo is required");
        VirtualTextureBlendLayer layer{};
        layer.albedo = std::shared_ptr<image::ImageData>(albedo, [](image::ImageData*) {});
        if (normal) layer.normal = std::shared_ptr<image::ImageData>(normal, [](image::ImageData*) {});
        if (weight) layer.weight = std::shared_ptr<image::ImageData>(weight, [](image::ImageData*) {});
        layer.uvScale        = uvScale;
        layer.constantWeight = constantWeight;
        layer.heightContrast = heightContrast;
        auto result          = self->addVirtualTextureLayer(layer);
        if (!result.ok()) throw eve::Exception("%s", result.status().describe().c_str());
        return int(result.value());
    };
    material.addFunc("addVirtualTextureLayer",
                     [addMaterialVtLayer](Material* self, image::ImageData* albedo, image::ImageData* normal,
                                          float uvScale, float constantWeight, float heightContrast) {
                         return addMaterialVtLayer(self, albedo, normal, nullptr, uvScale, constantWeight,
                                                   heightContrast);
                     });
    material.addFunc("addVirtualTextureLayerWeighted",
                     [addMaterialVtLayer](Material* self, image::ImageData* albedo, image::ImageData* normal,
                                          image::ImageData* weight, float uvScale, float constantWeight,
                                          float heightContrast) {
                         return addMaterialVtLayer(self, albedo, normal, weight, uvScale, constantWeight,
                                                   heightContrast);
                     });
    material.addFunc("clearVirtualTexture", &Material::clearVirtualTexture);
    material.addFunc("usesVirtualTexture", [](Material* self) {
        return self->virtualTextureMode() == MaterialVirtualTextureMode::AtlasPageTable;
    });
    material.addFunc("setShader", &Material::setShader);
    material.addFunc("getShader", &Material::getShader);
    // Script adapter for the canonical validated PbrSurface API. Only the descriptor
    // is copied; referenced textures remain borrowed from their Graphics owner.
    material.addFunc("copyPbrSurfaceFrom", [vm = table.getHandle()](Material* self, Material* source) {
        return eve::script::projectResult(vm, self->setPbrSurface(source->pbrSurface()));
    });
    material.addFunc("setTint", &Material::setTint);
    material.addFunc("setMetallic", &Material::setMetallic);
    material.addFunc("getMetallic", &Material::getMetallic);
    material.addFunc("setRoughness", &Material::setRoughness);
    material.addFunc("getRoughness", &Material::getRoughness);
    material.addFunc("setTexCellBomb", &Material::setTexCellBomb);
    material.addFunc("setParallax", &Material::setParallax);
    material.addFunc("setReceiveLight", &Material::setReceiveLight);
    material.addFunc("getReceiveLight", &Material::getReceiveLight);
    material.addFunc("setCastShadow", &Material::setCastShadow);
    material.addFunc("getCastShadow", &Material::getCastShadow);
    material.addFunc("setReceiveShadow", &Material::setReceiveShadow);
    material.addFunc("getReceiveShadow", &Material::getReceiveShadow);
    material.addFunc("setCastOcclusion", &Material::setCastOcclusion);
    material.addFunc("getCastOcclusion", &Material::getCastOcclusion);
    material.addFunc("setHair", &Material::setHair);
    material.addFunc("getHair", &Material::getHair);
    material.addFunc("setSurfaceMode", &Material::setSurfaceMode);
    material.addFunc("getSurfaceMode", &Material::getSurfaceMode);
    material.addFunc("setAlphaCutoff", &Material::setAlphaCutoff);
    material.addFunc("getAlphaCutoff", &Material::getAlphaCutoff);
    material.addFunc("setBlendMode", &Material::setBlendMode);
    material.addFunc("getBlendMode", &Material::getBlendMode);
    material.addFunc("setDepthWrite", &Material::setDepthWrite);
    material.addFunc("getDepthWrite", &Material::getDepthWrite);
    material.addFunc("setDoubleSided", &Material::setDoubleSided);
    material.addFunc("getDoubleSided", &Material::getDoubleSided);
    material.addFunc("setCameraFacing", &Material::setCameraFacing);
    material.addFunc("getCameraFacing", &Material::getCameraFacing);
    material.addFunc("setSortPriority", &Material::setSortPriority);
    material.addFunc("getSortPriority", &Material::getSortPriority);
    material.addFunc("setAlphaTechnique", &Material::setAlphaTechnique);
    material.addFunc("getAlphaTechnique", &Material::getAlphaTechnique);
    material.addFunc("hasParam", &Material::hasParam);
    material.addFunc("setFloat", &Material::setFloat);
    material.addFunc("getFloat", &Material::getFloat);

    auto gbuffer =
        table.addClass<GBuffer>("GBuffer", std::function<GBuffer*()>([]() -> GBuffer* { return nullptr; }), true);
    gbuffer.addFunc("isValid", &GBuffer::isValid);
    gbuffer.addFunc("getWidth", &GBuffer::getWidth);
    gbuffer.addFunc("getHeight", &GBuffer::getHeight);
    gbuffer.addFunc("getDepthTexture", &GBuffer::getDepthTexture);
    gbuffer.addFunc("getHwDepthTexture", &GBuffer::getHwDepthTexture);
    gbuffer.addFunc("getNormalTexture", &GBuffer::getNormalTexture);
    gbuffer.addFunc("getAlbedoTexture", &GBuffer::getAlbedoTexture);
    gbuffer.addFunc("hasBuffer", &GBuffer::hasBuffer);
    gbuffer.addFunc("getBuffer", &GBuffer::getBuffer);

    auto rctrl = table.addClass<RenderControl>(
        "RenderControl", std::function<RenderControl*()>([]() -> RenderControl* { return nullptr; }), true);
    rctrl.addFunc("supports", &RenderControl::supports);
    rctrl.addFunc(
        "requestFeature", [vm = table.getHandle()](RenderControl* rc, const std::string& feature, bool enabled) {
            auto result =
                rc ? rc->requestFeature(feature, enabled)
                   : Result<void>::failure(Diagnostic::error(
                         DiagnosticCode::InvalidArgument, "RenderControl.requestFeature: non-null control required"));
            return eve::script::projectResult(vm, std::move(result));
        });
    rctrl.addFunc("enable", &RenderControl::enable);
    rctrl.addFunc("disable", &RenderControl::disable);
    rctrl.addFunc("isEnabled", &RenderControl::isEnabled);
    rctrl.addFunc("pathTracingDiagnostic", &RenderControl::pathTracingDiagnostic);
    rctrl.addFunc("pathTracingFrameState", [](RenderControl* rc) -> std::string {
        switch (rc->pathTracingFrameState()) {
            case PathTracingFrameState::Active: return "active";
            case PathTracingFrameState::Unavailable: return "unavailable";
            case PathTracingFrameState::SceneRejected: return "sceneRejected";
            default: return "disabled";
        }
    });
    rctrl.addFunc("setLightingMode", [](RenderControl* rc, const std::string& name) -> bool {
        if (!rc) return false;
        return rc->setLightingMode(name).ok();
    });
    rctrl.addFunc("getLightingMode", [](RenderControl* rc) -> std::string {
        return rc && rc->getLightingMode() == LightingMode::Hybrid ? "hybrid" : "forwardPlus";
    });
    rctrl.addFunc("getEffectiveLightingMode", [](RenderControl* rc) -> std::string {
        return rc && rc->getEffectiveLightingMode() == LightingMode::Hybrid ? "hybrid" : "forwardPlus";
    });
    rctrl.addFunc("isDeferredLightingAvailable", &RenderControl::isDeferredLightingAvailable);
    rctrl.addFunc("hasHybridLightingFallback", &RenderControl::hasHybridLightingFallback);
    rctrl.addFunc("applyLightingPreset", [](RenderControl* rc, const std::string& name) -> bool {
        if (!rc) return false;
        return rc->applyLightingPreset(name).ok();
    });
    rctrl.addFunc("applySuggestedLightingPreset", [](RenderControl* rc) -> bool {
        if (!rc) return false;
        return rc->applySuggestedLightingPreset().ok();
    });
    rctrl.addFunc("getLightingPreset", [](RenderControl* rc) -> std::string {
        if (!rc) return "desktop";
        switch (rc->getLightingPreset()) {
            case LightingPreset::Mobile: return "mobile";
            case LightingPreset::Ci: return "ci";
            case LightingPreset::Desktop:
            default: return "desktop";
        }
    });
    rctrl.addFunc("setReflectionQuality", &RenderControl::setReflectionQuality);
    rctrl.addFunc("getReflectionQuality", &RenderControl::getReflectionQuality);
    rctrl.addFunc("setPostProcessQuality", &RenderControl::setPostProcessQuality);
    rctrl.addFunc("getPostProcessQuality", &RenderControl::getPostProcessQuality);
    rctrl.addFunc("compile", &RenderControl::compile);
    rctrl.addFunc("isCompiled", &RenderControl::isCompiled);
    rctrl.addFunc("getPassCount", &RenderControl::getPassCount);
    rctrl.addFunc("getPassName", &RenderControl::getPassName);
    rctrl.addFunc("hasPass", &RenderControl::hasPass);
    rctrl.addFunc("getGBuffer", static_cast<GBuffer* (RenderControl::*)()>(&RenderControl::getGBuffer));

    auto vol = table.addClass<Volumetric>("Volumetric",
                                          std::function<Volumetric*()>([]() -> Volumetric* { return nullptr; }), true);
    vol.addFunc("setQuality", &Volumetric::setQuality);
    vol.addFunc("getQuality", &Volumetric::getQuality);
    vol.addFunc("setMode", &Volumetric::setMode);
    vol.addFunc("getMode", &Volumetric::getMode);
    vol.addFunc("setLightScreenUV", &Volumetric::setLightScreenUV);
    vol.addFunc("getLightScreenU", &Volumetric::getLightScreenU);
    vol.addFunc("getLightScreenV", &Volumetric::getLightScreenV);
    vol.addFunc("setLightScreenPos", &Volumetric::setLightScreenPos);
    vol.addFunc("setLightDirection", &Volumetric::setLightDirection);
    vol.addFunc("setCamera", &Volumetric::setCamera);
    vol.addFunc("setShaftColor", &Volumetric::setShaftColor);
    vol.addFunc("setFogColor", &Volumetric::setFogColor);
    vol.addFunc("setIntensity", &Volumetric::setIntensity);
    vol.addFunc("setTime", &Volumetric::setTime);
    vol.addFunc("setDensity", &Volumetric::setDensity);
    vol.addFunc("setAnisotropy", &Volumetric::setAnisotropy);
    vol.addFunc("getAnisotropy", &Volumetric::getAnisotropy);
    vol.addFunc("hasParam", &Volumetric::hasParam);
    vol.addFunc("setFloat", &Volumetric::setFloat);
    vol.addFunc("getFloat", &Volumetric::getFloat);
    vol.addFunc("getSampleCount", &Volumetric::getSampleCount);
    vol.addFunc("getDownscale", &Volumetric::getDownscale);
    vol.addFunc("resolutionFor", &Volumetric::resolutionFor);
    vol.addFunc("beginOcclusionMap", &Volumetric::beginOcclusionMap);
    vol.addFunc("drawOccluder", &Volumetric::drawOccluder);
    vol.addFunc("drawOccluderSolid", &Volumetric::drawOccluderSolid);
    vol.addFunc("drawOccluderTexture", &Volumetric::drawOccluderTexture);
    vol.addFunc("drawOccluders2D", &Volumetric::drawOccluders2D);
    vol.addFunc("scatter", &Volumetric::scatter);
    vol.addFunc("scatterTo", &Volumetric::scatterTo);
    vol.addFunc("applyFromScene", &Volumetric::applyFromScene);
    vol.addFunc("applyFromSceneTo", &Volumetric::applyFromSceneTo);
    vol.addFunc("rayMarch", &Volumetric::rayMarch);
    vol.addFunc("rayMarchTo", &Volumetric::rayMarchTo);
    vol.addFunc("setFogHeight", &Volumetric::setFogHeight);
    vol.addFunc("setFogHeightFalloff", &Volumetric::setFogHeightFalloff);
    vol.addFunc("setFogStart", &Volumetric::setFogStart);
    vol.addFunc("setFogEnd", &Volumetric::setFogEnd);
    vol.addFunc("setFogNoise", &Volumetric::setFogNoise);
    vol.addFunc("setCloudLayer", &Volumetric::setCloudLayer);
    vol.addFunc("setCloudCoverage", &Volumetric::setCloudCoverage);
    vol.addFunc("setCloudDensity", &Volumetric::setCloudDensity);
    vol.addFunc("setCloudScale", &Volumetric::setCloudScale);
    vol.addFunc("setCloudWind", &Volumetric::setCloudWind);
    vol.addFunc("setCloudLightColor", &Volumetric::setCloudLightColor);
    vol.addFunc("applyFog", &Volumetric::applyFog);
    vol.addFunc("applyFogTo", &Volumetric::applyFogTo);
    vol.addFunc("projectDirectionalCookie",
                [vm = table.getHandle()](Volumetric* value, Graphics* graphics, Texture* depth, Texture* cookie,
                                         float worldSize, float intensity) {
                    auto result = value ? value->projectDirectionalCookie(graphics, depth, cookie, worldSize, intensity)
                                        : Result<void>::failure(Diagnostic::error(
                                              DiagnosticCode::InvalidArgument,
                                              "Volumetric.projectDirectionalCookie: non-null provider required"));
                    return eve::script::projectResult(vm, std::move(result));
                });
    vol.addFunc("renderClouds", &Volumetric::renderClouds);
    vol.addFunc("renderCloudsTo", &Volumetric::renderCloudsTo);
    vol.addFunc("configureFroxelGrid", &Volumetric::configureFroxelGrid);
    vol.addFunc("clearFroxelGrid", &Volumetric::clearFroxelGrid);
    vol.addFunc("injectFroxelHeightFog", &Volumetric::injectFroxelHeightFog);
    vol.addFunc("injectFroxelLocalVolume", &Volumetric::injectFroxelLocalVolume);
    vol.addFunc("integrateFroxel", &Volumetric::integrateFroxel);
    vol.addFunc("driveFromLight3D",
                [vm = table.getHandle()](Volumetric *value, Light3D *light, float viewportW,
                                         float viewportH) {
                    auto result = value ? value->driveFromLight3D(light, viewportW, viewportH)
                                        : Result<void>::failure(Diagnostic::error(
                                              DiagnosticCode::InvalidArgument,
                                              "Volumetric.driveFromLight3D: non-null provider required"));
                    return eve::script::projectResult(vm, std::move(result));
                });
    vol.addFunc("driveFromPrimarySceneLight3D",
                [vm = table.getHandle()](Volumetric *value, float viewportW, float viewportH) {
                    auto result = value ? value->driveFromPrimarySceneLight3D(viewportW, viewportH)
                                        : Result<void>::failure(Diagnostic::error(
                                              DiagnosticCode::InvalidArgument,
                                              "Volumetric.driveFromPrimarySceneLight3D: non-null provider required"));
                    return eve::script::projectResult(vm, std::move(result));
                });
    vol.addFunc("integrateFroxelFromSceneLights",
                [vm = table.getHandle()](Volumetric *value, float ambientR, float ambientG,
                                         float ambientB, float minX, float minY, float minZ,
                                         float maxX, float maxY, float maxZ, int maxLights) {
                    auto result =
                        value ? value->integrateFroxelFromSceneLights(
                                    ambientR, ambientG, ambientB, glm::vec3(minX, minY, minZ),
                                    glm::vec3(maxX, maxY, maxZ), maxLights)
                              : Result<void>::failure(Diagnostic::error(
                                    DiagnosticCode::InvalidArgument,
                                    "Volumetric.integrateFroxelFromSceneLights: non-null provider required"));
                    return eve::script::projectResult(vm, std::move(result));
                });
    vol.addFunc("beginOcclusionMapFromSceneLights2D",
                [vm = table.getHandle()](Volumetric *value, Graphics *graphics, Canvas *canvas,
                                         float defaultRadiusPixels) {
                    auto result =
                        value ? value->beginOcclusionMapFromSceneLights2D(graphics, canvas,
                                                                          defaultRadiusPixels)
                              : Result<int>::failure(Diagnostic::error(
                                    DiagnosticCode::InvalidArgument,
                                    "Volumetric.beginOcclusionMapFromSceneLights2D: non-null provider required"));
                    return eve::script::projectResult(vm, std::move(result),
                                                      [](int count) { return count; });
                });
    vol.addFunc("scatterFromSceneLights2D",
                [vm = table.getHandle()](Volumetric *value, Graphics *graphics, Texture *occlusion,
                                         Canvas *canvas) {
                    auto result = value ? value->scatterFromSceneLights2D(graphics, occlusion, canvas)
                                        : Result<int>::failure(Diagnostic::error(
                                              DiagnosticCode::InvalidArgument,
                                              "Volumetric.scatterFromSceneLights2D: non-null provider required"));
                    return eve::script::projectResult(vm, std::move(result),
                                                      [](int count) { return count; });
                });
    vol.addFunc("injectEmissiveLightProxy",
                [vm = table.getHandle()](Volumetric *value, float x, float y, float z, float r,
                                         float g, float b, float radius, float intensity) {
                    auto result =
                        value ? value->injectEmissiveLightProxy(x, y, z, r, g, b, radius, intensity)
                              : Result<void>::failure(Diagnostic::error(
                                    DiagnosticCode::InvalidArgument,
                                    "Volumetric.injectEmissiveLightProxy: non-null provider required"));
                    return eve::script::projectResult(vm, std::move(result));
                });
    vol.addFunc("uploadFroxel", &Volumetric::uploadFroxel);
    vol.addFunc("applyFroxel", &Volumetric::applyFroxel);
    vol.addFunc("applyFroxelTo", &Volumetric::applyFroxelTo);
    vol.addFunc("getShader", &Volumetric::getShader);
    vol.addFunc("getRayMarchShader", &Volumetric::getRayMarchShader);
    vol.addFunc("getFogShader", &Volumetric::getFogShader);
    vol.addFunc("getCloudShader", &Volumetric::getCloudShader);

    auto fogVolume = table.addClass<FogVolume>("FogVolume");
    fogVolume.addFunc("setShape", &FogVolume::setShape);
    fogVolume.addFunc("getShape", &FogVolume::getShapeName);
    fogVolume.addFunc("setPosition", &FogVolume::setPosition);
    fogVolume.addFunc("setSize", &FogVolume::setSize);
    fogVolume.addFunc("setExtinction", &FogVolume::setExtinction);
    fogVolume.addFunc("getExtinction", &FogVolume::getExtinction);
    fogVolume.addFunc("setAlbedo", &FogVolume::setAlbedo);
    fogVolume.addFunc("setEmissive", &FogVolume::setEmissive);
    fogVolume.addFunc("setAnisotropy", &FogVolume::setAnisotropy);
    fogVolume.addFunc("getAnisotropy", &FogVolume::getAnisotropy);
    fogVolume.addFunc("setEdgeFalloff", &FogVolume::setEdgeFalloff);
    fogVolume.addFunc("getEdgeFalloff", &FogVolume::getEdgeFalloff);
    fogVolume.addFunc("setNoise", &FogVolume::setNoise);
    fogVolume.addFunc("getNoiseAmount", &FogVolume::getNoiseAmount);
    fogVolume.addFunc("getNoiseScale", &FogVolume::getNoiseScale);
    fogVolume.addFunc("getNoiseSeed", &FogVolume::getNoiseSeed);

    auto foliage = table.addClass<grass::GrassFoliageSettings>("GrassFoliageSettings");
    foliage.addVar("baseR", &grass::GrassFoliageSettings::baseR);
    foliage.addVar("baseG", &grass::GrassFoliageSettings::baseG);
    foliage.addVar("baseB", &grass::GrassFoliageSettings::baseB);
    foliage.addVar("alphaCutoff", &grass::GrassFoliageSettings::alphaCutoff);
    foliage.addVar("normalStrength", &grass::GrassFoliageSettings::normalStrength);
    foliage.addVar("renderDistance", &grass::GrassFoliageSettings::renderDistance);
    foliage.addVar("fadeRange", &grass::GrassFoliageSettings::fadeRange);
    foliage.addVar("hardRenderDistance", &grass::GrassFoliageSettings::hardRenderDistance);
    foliage.addVar("density", &grass::GrassFoliageSettings::density);
    foliage.addVar("snowMinimumHeight", &grass::GrassFoliageSettings::snowMinimumHeight);
    foliage.addVar("snowFadeDistance", &grass::GrassFoliageSettings::snowFadeDistance);
    foliage.addVar("snowProgress", &grass::GrassFoliageSettings::snowProgress);
    foliage.addVar("snowR", &grass::GrassFoliageSettings::snowR);
    foliage.addVar("snowG", &grass::GrassFoliageSettings::snowG);
    foliage.addVar("snowB", &grass::GrassFoliageSettings::snowB);
    auto detailOverwrite = table.addClass<grass::TerrainDetailOverwriteSettings>("TerrainDetailOverwriteSettings");
    detailOverwrite.addVar("pcgDetailDistance", &grass::TerrainDetailOverwriteSettings::pcgDetailDistance);
    detailOverwrite.addVar("pcgFadeoutDistance", &grass::TerrainDetailOverwriteSettings::pcgFadeoutDistance);
    detailOverwrite.addVar("unityDetailDistance", &grass::TerrainDetailOverwriteSettings::unityDetailDistance);
    detailOverwrite.addVar("unityDetailDensity", &grass::TerrainDetailOverwriteSettings::unityDetailDensity);
    detailOverwrite.addVar("detailResolutionPerPatch",
                           &grass::TerrainDetailOverwriteSettings::detailResolutionPerPatch);

    auto grassField = table.addClass<GrassField>(
        "GrassField", std::function<GrassField*()>([]() -> GrassField* { return nullptr; }), true);
    grassField.addFunc("bakePlane", static_cast<void (GrassField::*)(float, float, int, int)>(&GrassField::bakePlane));
    grassField.addFunc("update", &GrassField::update);
    grassField.addFunc("setTime", &GrassField::setTime);
    grassField.addFunc("getTime", &GrassField::getTime);
    grassField.addFunc("setFrameDuration", &GrassField::setFrameDuration);
    grassField.addFunc("getFrameDuration", &GrassField::getFrameDuration);
    grassField.addFunc("draw", static_cast<void (GrassField::*)()>(&GrassField::draw));
    grassField.addFunc("setReflectionCaptureEnabled", &GrassField::setReflectionCaptureEnabled);
    grassField.addFunc("getReflectionCaptureEnabled", &GrassField::getReflectionCaptureEnabled);
    grassField.addFunc("setReflectionCaptureMask", &GrassField::setReflectionCaptureMask);
    grassField.addFunc("getReflectionCaptureMask", &GrassField::getReflectionCaptureMask);
    grassField.addFunc("getDenseMesh", &GrassField::getDenseMesh);
    grassField.addFunc("getSparseMesh", &GrassField::getSparseMesh);
    grassField.addFunc("getShader", &GrassField::getShader);
    grassField.addFunc("getAtlas", &GrassField::getAtlas);
    grassField.addFunc("getDenseCount", &GrassField::getDenseCount);
    grassField.addFunc("getSparseCount", &GrassField::getSparseCount);
    grassField.addFunc(
        "setTerrainDetailOverwrite",
        [vm = table.getHandle()](GrassField* field, const grass::TerrainDetailOverwriteSettings& settings) {
            return eve::script::projectResult(vm, field->setTerrainDetailOverwrite(settings),
                                              [](int value) { return value; });
        });
    grassField.addFunc("getTerrainDetailHardDistance",
                       [](const GrassField* field) { return field->getTerrainDetailHardDistance(); });
    grassField.addFunc("getTerrainDetailDensity",
                       [](const GrassField* field) { return field->getTerrainDetailDensity(); });
    grassField.addFunc("setPhotoModeAuthority", &GrassField::setPhotoModeAuthority);
    grassField.addFunc("getPhotoModeDensity", [](const GrassField* field) { return field->getPhotoModeDensity(); });
    grassField.addFunc("getPhotoModeDistance", [](const GrassField* field) { return field->getPhotoModeDistance(); });
    grassField.addFunc("getPhotoModeCellDistance",
                       [](const GrassField* field) { return field->getPhotoModeCellDistance(); });
    grassField.addFunc("getPhotoModeCellSubdivision",
                       [](const GrassField* field) { return field->getPhotoModeCellSubdivision(); });

    auto groomInstance = table.addClass<hair::GroomInstance>(
        "GroomInstance", std::function<hair::GroomInstance*()>([]() -> hair::GroomInstance* { return nullptr; }), true);
    // Fallible bake/rebuild stay C++-only (Result); scripts use factory + draw getters.
    groomInstance.addFunc("draw", static_cast<void (hair::GroomInstance::*)()>(&hair::GroomInstance::draw));
    groomInstance.addFunc("setForcedLod", &hair::GroomInstance::setForcedLod);
    groomInstance.addFunc("getForcedLod", &hair::GroomInstance::getForcedLod);
    groomInstance.addFunc("setScreenSize", &hair::GroomInstance::setScreenSize);
    groomInstance.addFunc("getScreenSize", &hair::GroomInstance::getScreenSize);
    groomInstance.addFunc("setWidthScale", &hair::GroomInstance::setWidthScale);
    groomInstance.addFunc("getWidthScale", &hair::GroomInstance::getWidthScale);
    groomInstance.addFunc("setSideHint", &hair::GroomInstance::setSideHint);
    groomInstance.addFunc("getMesh", &hair::GroomInstance::getMesh);
    groomInstance.addFunc("getShader", &hair::GroomInstance::getShader);
    groomInstance.addFunc("getTexture", &hair::GroomInstance::getTexture);
    groomInstance.addFunc("getCurveCount", &hair::GroomInstance::getCurveCount);
    groomInstance.addFunc("getPointCount", &hair::GroomInstance::getPointCount);
    groomInstance.addFunc("getGroupCount", &hair::GroomInstance::getGroupCount);
    groomInstance.addFunc("setClusterCullingEnabled", &hair::GroomInstance::setClusterCullingEnabled);
    groomInstance.addFunc("isClusterCullingEnabled", &hair::GroomInstance::isClusterCullingEnabled);
    groomInstance.addFunc("getActiveLodIndex", &hair::GroomInstance::getActiveLodIndex);
    groomInstance.addFunc("getActiveRepresentation", &hair::GroomInstance::getActiveRepresentation);
    groomInstance.addFunc("getClusterCount", &hair::GroomInstance::getClusterCount);
    groomInstance.addFunc("getVisibleCurveCount", &hair::GroomInstance::getVisibleCurveCount);
    groomInstance.addFunc("setMarschnerLobes", &hair::GroomInstance::setMarschnerLobes);
    groomInstance.addFunc("getMarschnerR", &hair::GroomInstance::getMarschnerR);
    groomInstance.addFunc("getMarschnerTT", &hair::GroomInstance::getMarschnerTT);
    groomInstance.addFunc("getMarschnerTRT", &hair::GroomInstance::getMarschnerTRT);
    groomInstance.addFunc("setSelfShadow", &hair::GroomInstance::setSelfShadow);
    groomInstance.addFunc("getSelfShadowStrength", &hair::GroomInstance::getSelfShadowStrength);
    groomInstance.addFunc("getSelfShadowBias", &hair::GroomInstance::getSelfShadowBias);
    groomInstance.addFunc("getRootAoStrength", &hair::GroomInstance::getRootAoStrength);
    groomInstance.addFunc("isGuideSimulationEnabled", &hair::GroomInstance::isGuideSimulationEnabled);

    auto waterfall = table.addClass<Waterfall>(
        "Waterfall", std::function<Waterfall*()>([]() -> Waterfall* { return nullptr; }), true);
    waterfall.addFunc("createSheet", &Waterfall::createSheet);
    waterfall.addFunc("createCurvedSheet", &Waterfall::createCurvedSheet);
    waterfall.addFunc("update", &Waterfall::update);
    waterfall.addFunc("setTime", &Waterfall::setTime);
    waterfall.addFunc("getTime", &Waterfall::getTime);
    waterfall.addFunc("setFlowSpeed", &Waterfall::setFlowSpeed);
    waterfall.addFunc("getFlowSpeed", &Waterfall::getFlowSpeed);
    waterfall.addFunc("setTurbulence", &Waterfall::setTurbulence);
    waterfall.addFunc("getTurbulence", &Waterfall::getTurbulence);
    waterfall.addFunc("setStreakCount", &Waterfall::setStreakCount);
    waterfall.addFunc("getStreakCount", &Waterfall::getStreakCount);
    waterfall.addFunc("setStreakScale", &Waterfall::setStreakScale);
    waterfall.addFunc("getStreakScale", &Waterfall::getStreakScale);
    waterfall.addFunc("setTopFoam", &Waterfall::setTopFoam);
    waterfall.addFunc("getTopFoam", &Waterfall::getTopFoam);
    waterfall.addFunc("setBottomFoam", &Waterfall::setBottomFoam);
    waterfall.addFunc("getBottomFoam", &Waterfall::getBottomFoam);
    waterfall.addFunc("setFoamAmount", &Waterfall::setFoamAmount);
    waterfall.addFunc("getFoamAmount", &Waterfall::getFoamAmount);
    waterfall.addFunc("setWaterColor", &Waterfall::setWaterColor);
    waterfall.addFunc("setReflectionIntensity", &Waterfall::setReflectionIntensity);
    waterfall.addFunc("getReflectionIntensity", &Waterfall::getReflectionIntensity);
    waterfall.addFunc("setSunIntensity", &Waterfall::setSunIntensity);
    waterfall.addFunc("getSunIntensity", &Waterfall::getSunIntensity);
    waterfall.addFunc("bindParams", &Waterfall::bindParams);
    waterfall.addFunc("draw", &Waterfall::draw);
    waterfall.addFunc("setReflectionCaptureEnabled", &Waterfall::setReflectionCaptureEnabled);
    waterfall.addFunc("getReflectionCaptureEnabled", &Waterfall::getReflectionCaptureEnabled);
    waterfall.addFunc("setReflectionCaptureMask", &Waterfall::setReflectionCaptureMask);
    waterfall.addFunc("getReflectionCaptureMask", &Waterfall::getReflectionCaptureMask);
    waterfall.addFunc("getShader", &Waterfall::getShader);
    waterfall.addFunc("getMesh", &Waterfall::getMesh);
    auto probeCapture = table.addClass<ReflectionProbeCapture>(
        "ReflectionProbeCapture",
        std::function<ReflectionProbeCapture*()>([]() -> ReflectionProbeCapture* { return nullptr; }), true);
    probeCapture.addFunc("configure", &ReflectionProbeCapture::configure);
    probeCapture.addFunc("requestCapture", &ReflectionProbeCapture::requestCapture);
    probeCapture.addFunc("queueCapture", &ReflectionProbeCapture::queueCapture);
    probeCapture.addFunc("update", &ReflectionProbeCapture::update);
    probeCapture.addFunc("getFaceCanvas", &ReflectionProbeCapture::getFaceCanvas);
    probeCapture.addFunc("isCapturePending", &ReflectionProbeCapture::isCapturePending);
    probeCapture.addFunc("isRecaptureQueued", &ReflectionProbeCapture::isRecaptureQueued);
    probeCapture.addFunc("isCaptureComplete", &ReflectionProbeCapture::isCaptureComplete);
    probeCapture.addFunc("getRevision", &ReflectionProbeCapture::getRevision);
    probeCapture.addFunc("stageCapturedFaces", &ReflectionProbeCapture::stageCapturedFaces);
    probeCapture.addFunc("getStagingCubemap", &ReflectionProbeCapture::getStagingCubemap);
    probeCapture.addFunc("getStagedRevision", &ReflectionProbeCapture::getStagedRevision);
    probeCapture.addFunc("filterAndPublish", &ReflectionProbeCapture::filterAndPublish);
    probeCapture.addFunc("getActiveCubemap", &ReflectionProbeCapture::getActiveCubemap);
    probeCapture.addFunc("getPublishedRevision", &ReflectionProbeCapture::getPublishedRevision);
    probeCapture.addFunc("setUpdateMode", &ReflectionProbeCapture::setUpdateMode);
    probeCapture.addFunc("getUpdateMode", &ReflectionProbeCapture::getUpdateMode);
    probeCapture.addFunc("setRefreshInterval", &ReflectionProbeCapture::setRefreshInterval);
    probeCapture.addFunc("getRefreshInterval", &ReflectionProbeCapture::getRefreshInterval);
    probeCapture.addFunc("setCaptureMask", &ReflectionProbeCapture::setCaptureMask);
    probeCapture.addFunc("getCaptureMask", &ReflectionProbeCapture::getCaptureMask);
    probeCapture.addFunc("setEnvironmentLighting", &ReflectionProbeCapture::setEnvironmentLighting);
    probeCapture.addFunc("getEnvironmentLighting", &ReflectionProbeCapture::getEnvironmentLighting);
    probeCapture.addFunc("getEnvironmentLightingIntensity", &ReflectionProbeCapture::getEnvironmentLightingIntensity);
    probeCapture.addFunc("setSkyColor", &ReflectionProbeCapture::setSkyColor);
    probeCapture.addFunc("setSkyFaceColor", &ReflectionProbeCapture::setSkyFaceColor);
    probeCapture.addFunc("setSkyFaceTexture", &ReflectionProbeCapture::setSkyFaceTexture);
    probeCapture.addFunc("getSkyFaceTexture", &ReflectionProbeCapture::getSkyFaceTexture);
    probeCapture.addFunc("setSkyFaceTextureScale", &ReflectionProbeCapture::setSkyFaceTextureScale);
    probeCapture.addFunc("getSkyFaceTextureScale", &ReflectionProbeCapture::getSkyFaceTextureScale);
    probeCapture.addFunc("getSkyFaceColor", &ReflectionProbeCapture::getSkyFaceColor);
    probeCapture.addFunc("getSkyR", &ReflectionProbeCapture::getSkyR);
    probeCapture.addFunc("getSkyG", &ReflectionProbeCapture::getSkyG);
    probeCapture.addFunc("getSkyB", &ReflectionProbeCapture::getSkyB);
    probeCapture.addFunc("getSkyIntensity", &ReflectionProbeCapture::getSkyIntensity);
    probeCapture.addFunc("getPendingFaceCount", &ReflectionProbeCapture::getPendingFaceCount);
    probeCapture.addFunc("getLastCapturedFaceCount", &ReflectionProbeCapture::getLastCapturedFaceCount);
    probeCapture.addFunc("getTotalCapturedFaceCount", &ReflectionProbeCapture::getTotalCapturedFaceCount);
    probeCapture.addFunc("getLastFilterSampleCount", &ReflectionProbeCapture::getLastFilterSampleCount);
    probeCapture.addFunc("setGpuBudgetMs", &ReflectionProbeCapture::setGpuBudgetMs);
    probeCapture.addFunc("getGpuBudgetMs", &ReflectionProbeCapture::getGpuBudgetMs);
    probeCapture.addFunc("reportGpuDurationMs", &ReflectionProbeCapture::reportGpuDurationMs);
    probeCapture.addFunc("getSmoothedGpuDurationMs", &ReflectionProbeCapture::getSmoothedGpuDurationMs);
    probeCapture.addFunc("getAdaptiveFaceBudget", &ReflectionProbeCapture::getAdaptiveFaceBudget);
    probeCapture.addFunc("getAdaptiveFilterSamples", &ReflectionProbeCapture::getAdaptiveFilterSamples);
    probeCapture.addFunc("tickAdaptive", &ReflectionProbeCapture::tickAdaptive);
    probeCapture.addFunc("tick", &ReflectionProbeCapture::tick);
    probeCapture.addFunc("configureInfluence", &ReflectionProbeCapture::configureInfluence);
    probeCapture.addFunc("getInfluenceExtentX", &ReflectionProbeCapture::getInfluenceExtentX);
    probeCapture.addFunc("getInfluenceExtentY", &ReflectionProbeCapture::getInfluenceExtentY);
    probeCapture.addFunc("getInfluenceExtentZ", &ReflectionProbeCapture::getInfluenceExtentZ);
    probeCapture.addFunc("getInfluenceIntensity", &ReflectionProbeCapture::getInfluenceIntensity);
    probeCapture.addFunc("getInfluenceBlendDistance", &ReflectionProbeCapture::getInfluenceBlendDistance);
    probeCapture.addFunc("getInfluencePriority", &ReflectionProbeCapture::getInfluencePriority);
    probeCapture.addFunc("applyConfiguredToCamera", &ReflectionProbeCapture::applyConfiguredToCamera);
    probeCapture.addFunc("applyToCamera", &ReflectionProbeCapture::applyToCamera);
    probeCapture.addFunc("getResolution", &ReflectionProbeCapture::getResolution);
    probeCapture.addFunc("getCenterX", &ReflectionProbeCapture::getCenterX);
    probeCapture.addFunc("getCenterY", &ReflectionProbeCapture::getCenterY);
    probeCapture.addFunc("getCenterZ", &ReflectionProbeCapture::getCenterZ);
    probeCapture.addFunc("getCaptureFarDistance", &ReflectionProbeCapture::getCaptureFarDistance);
    probeCapture.addFunc("setCaptureLodDistanceScale", &ReflectionProbeCapture::setCaptureLodDistanceScale);
    probeCapture.addFunc("getCaptureLodDistanceScale", &ReflectionProbeCapture::getCaptureLodDistanceScale);
    probeCapture.addFunc("setCaptureTransparent", &ReflectionProbeCapture::setCaptureTransparent);
    probeCapture.addFunc("getCaptureTransparent", &ReflectionProbeCapture::getCaptureTransparent);
    probeCapture.addFunc("setCaptureClusteredLighting", &ReflectionProbeCapture::setCaptureClusteredLighting);
    probeCapture.addFunc("getCaptureClusteredLighting", &ReflectionProbeCapture::getCaptureClusteredLighting);
    auto probeRegistry = table.addClass<ReflectionProbeRegistry>(
        "ReflectionProbeRegistry",
        std::function<ReflectionProbeRegistry*()>([]() -> ReflectionProbeRegistry* { return nullptr; }), true);
    probeRegistry.addFunc("add", &ReflectionProbeRegistry::add);
    probeRegistry.addFunc("remove", &ReflectionProbeRegistry::remove);
    probeRegistry.addFunc("clear", &ReflectionProbeRegistry::clear);
    probeRegistry.addFunc("getCount", &ReflectionProbeRegistry::getCount);
    probeRegistry.addFunc("getLastSelectedCount", &ReflectionProbeRegistry::getLastSelectedCount);
    probeRegistry.addFunc("getLastCapturedFaceCount", &ReflectionProbeRegistry::getLastCapturedFaceCount);
    probeRegistry.addFunc("getLastPublishedCount", &ReflectionProbeRegistry::getLastPublishedCount);
    probeRegistry.addFunc("setSelectionHysteresis", &ReflectionProbeRegistry::setSelectionHysteresis);
    probeRegistry.addFunc("getSelectionHysteresis", &ReflectionProbeRegistry::getSelectionHysteresis);
    probeRegistry.addFunc("getLastCandidateCount", &ReflectionProbeRegistry::getLastCandidateCount);
    probeRegistry.addFunc("setDistanceCullingEnabled", &ReflectionProbeRegistry::setDistanceCullingEnabled);
    probeRegistry.addFunc("getDistanceCullingEnabled", &ReflectionProbeRegistry::getDistanceCullingEnabled);
    probeRegistry.addFunc("setMaxRenderDistance",
                          [vm = table.getHandle()](ReflectionProbeRegistry* self, float distance) {
                              return eve::script::projectResult(vm, self->setMaxRenderDistance(distance));
                          });
    probeRegistry.addFunc("getMaxRenderDistance", &ReflectionProbeRegistry::getMaxRenderDistance);
    probeRegistry.addFunc("getLastDistanceCulledCount", &ReflectionProbeRegistry::getLastDistanceCulledCount);
    probeRegistry.addFunc("queueCapture", &ReflectionProbeRegistry::queueCapture);
    probeRegistry.addFunc("queueCaptureAABB", &ReflectionProbeRegistry::queueCaptureAABB);
    probeRegistry.addFunc("tick", &ReflectionProbeRegistry::tick);
    probeRegistry.addFunc("updateCamera", &ReflectionProbeRegistry::updateCamera);
    auto water = table.addClass<Water>("Water", std::function<Water*()>([]() -> Water* { return nullptr; }), true);
    water.addFunc("createPlane", &Water::createPlane);
    auto waterMeshSettings = table.addClass("WaterMeshSettings", ssq::Class::Ctor<WaterMeshSettings()>());
    waterMeshSettings.addVar("sizeX", &WaterMeshSettings::sizeX);
    waterMeshSettings.addVar("sizeY", &WaterMeshSettings::sizeY);
    waterMeshSettings.addVar("sizeZ", &WaterMeshSettings::sizeZ);
    waterMeshSettings.addVar("densityX", &WaterMeshSettings::densityX);
    waterMeshSettings.addVar("densityY", &WaterMeshSettings::densityY);
    waterMeshSettings.addVar("height", &WaterMeshSettings::height);
    waterMeshSettings.addFunc(
        "setType", [](WaterMeshSettings* value, int type) { value->type = static_cast<WaterMeshType>(type); });
    auto waterGradient = table.addClass("WaterDepthGradient", ssq::Class::Ctor<WaterDepthGradient()>());
    waterGradient.addFunc("addColorStop", [vm = table.getHandle()](WaterDepthGradient* value, float time, float red,
                                                                   float green, float blue) {
        auto result = value ? value->addColorStop(time, red, green, blue)
                            : Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                                      "water.gradient: non-null gradient required"));
        return eve::script::projectResult(vm, std::move(result));
    });
    waterGradient.addFunc("addAlphaStop", [vm = table.getHandle()](WaterDepthGradient* value, float time, float alpha) {
        auto result = value ? value->addAlphaStop(time, alpha)
                            : Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                                      "water.gradient: non-null gradient required"));
        return eve::script::projectResult(vm, std::move(result));
    });
    waterGradient.addFunc("clear", &WaterDepthGradient::clear);
    table.addFunc("calculateWaterMeshTriangles", [vm = table.getHandle()](const WaterMeshSettings* settings) {
        auto result = settings ? calculateWaterMeshTriangles(*settings)
                               : Result<int>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                                        "water.mesh: non-null settings required"));
        return eve::script::projectResult(vm, std::move(result), [](int value) { return value; });
    });
    water.addFunc("createProceduralMesh", [vm = table.getHandle()](Water* value, const WaterMeshSettings* settings) {
        auto result = value && settings
                          ? value->createProceduralMesh(*settings)
                          : Result<int>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                                   "water.mesh: non-null water and settings required"));
        return eve::script::projectResult(vm, std::move(result), [](int count) { return count; });
    });
    water.addFunc(
        "setDepthGradient", [vm = table.getHandle()](Water* value, const WaterDepthGradient* gradient, int resolution) {
            auto result =
                value && gradient
                    ? value->setDepthGradient(*gradient, resolution)
                    : Result<int>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                             "water.gradient: non-null water and gradient required"));
            return eve::script::projectResult(vm, std::move(result), [](int count) { return count; });
        });
    water.addFunc("getDepthGradientTexture", &Water::getDepthGradientTexture);
    water.addFunc("clearDepthGradient", &Water::clearDepthGradient);
    water.addFunc("update", &Water::update);
    water.addFunc("setTime", &Water::setTime);
    water.addFunc("getTime", &Water::getTime);
    water.addFunc("setWaveSpeed", &Water::setWaveSpeed);
    water.addFunc("getWaveSpeed", &Water::getWaveSpeed);
    water.addFunc("setWaveAmplitude", &Water::setWaveAmplitude);
    water.addFunc("getWaveAmplitude", &Water::getWaveAmplitude);
    water.addFunc("setRippleAmplitude", &Water::setRippleAmplitude);
    water.addFunc("getRippleAmplitude", &Water::getRippleAmplitude);
    water.addFunc("setEdgeFalloff", &Water::setEdgeFalloff);
    water.addFunc("getEdgeFalloff", &Water::getEdgeFalloff);
    water.addFunc("setRippleCount", &Water::setRippleCount);
    water.addFunc("getRippleCount", &Water::getRippleCount);
    water.addFunc("setRippleInterval", &Water::setRippleInterval);
    water.addFunc("getRippleInterval", &Water::getRippleInterval);
    water.addFunc("setWaveScale", &Water::setWaveScale);
    water.addFunc("getWaveScale", &Water::getWaveScale);
    water.addFunc("setWaveDirectionAngle", [vm = table.getHandle()](Water* value, float degrees) {
        auto result = value ? value->setWaveDirectionAngle(degrees)
                            : Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                                      "water.direction: non-null water required"));
        return eve::script::projectResult(vm, std::move(result));
    });
    water.addFunc("getWaveDirectionAngle", &Water::getWaveDirectionAngle);
    water.addFunc("setWaterColor", &Water::setWaterColor);
    water.addFunc("setReflectionTint", &Water::setReflectionTint);
    water.addFunc("setReflectionIntensity", &Water::setReflectionIntensity);
    water.addFunc("getReflectionIntensity", &Water::getReflectionIntensity);
    water.addFunc("setSunIntensity", &Water::setSunIntensity);
    water.addFunc("getSunIntensity", &Water::getSunIntensity);
    water.addFunc("setScreenSpaceReflection", &Water::setScreenSpaceReflection);
    water.addFunc("getScreenSpaceReflection", &Water::getScreenSpaceReflection);
    water.addFunc("getScreenSpaceReflectionStrength", &Water::getScreenSpaceReflectionStrength);
    water.addFunc("applyConfigJson", [vm = table.getHandle()](Water* value, const std::string& json) {
        return eve::script::projectResult(vm, value->applyConfigJson(json));
    });
    water.addFunc("configJson", [vm = table.getHandle()](Water* value) {
        return eve::script::projectResult(vm, value->configJson(), [](std::string json) { return json; });
    });
    water.addFunc("setViewport", &Water::setViewport);
    water.addFunc("getViewportWidth", &Water::getViewportWidth);
    water.addFunc("getViewportHeight", &Water::getViewportHeight);
    water.addFunc("bindParams", &Water::bindParams);
    water.addFunc("draw", &Water::draw);
    water.addFunc("setReflectionCaptureEnabled", &Water::setReflectionCaptureEnabled);
    water.addFunc("getReflectionCaptureEnabled", &Water::getReflectionCaptureEnabled);
    water.addFunc("setReflectionCaptureMask", &Water::setReflectionCaptureMask);
    water.addFunc("getReflectionCaptureMask", &Water::getReflectionCaptureMask);
    water.addFunc("getShader", &Water::getShader);
    water.addFunc("getMesh", &Water::getMesh);

    auto ao = table.addClass<AmbientOcclusion>(
        "AmbientOcclusion", std::function<AmbientOcclusion*()>([]() -> AmbientOcclusion* { return nullptr; }), true);
    ao.addFunc("setQuality", &AmbientOcclusion::setQuality);
    ao.addFunc("getQuality", &AmbientOcclusion::getQuality);
    ao.addFunc("setMode", &AmbientOcclusion::setMode);
    ao.addFunc("getMode", &AmbientOcclusion::getMode);
    ao.addFunc("setCamera", &AmbientOcclusion::setCamera);
    ao.addFunc("setRadius", &AmbientOcclusion::setRadius);
    ao.addFunc("setBias", &AmbientOcclusion::setBias);
    ao.addFunc("setIntensity", &AmbientOcclusion::setIntensity);
    ao.addFunc("setPower", &AmbientOcclusion::setPower);
    ao.addFunc("setThickness", &AmbientOcclusion::setThickness);
    ao.addFunc("getRadius", &AmbientOcclusion::getRadius);
    ao.addFunc("getBias", &AmbientOcclusion::getBias);
    ao.addFunc("getIntensity", &AmbientOcclusion::getIntensity);
    ao.addFunc("getPower", &AmbientOcclusion::getPower);
    ao.addFunc("hasParam", &AmbientOcclusion::hasParam);
    ao.addFunc("setFloat", &AmbientOcclusion::setFloat);
    ao.addFunc("getFloat", &AmbientOcclusion::getFloat);
    ao.addFunc("getSampleCount", &AmbientOcclusion::getSampleCount);
    ao.addFunc("getDownscale", &AmbientOcclusion::getDownscale);
    ao.addFunc("resolutionFor", &AmbientOcclusion::resolutionFor);
    ao.addFunc("compute", &AmbientOcclusion::compute);
    ao.addFunc("computeTo", &AmbientOcclusion::computeTo);
    ao.addFunc("blur", &AmbientOcclusion::blur);
    ao.addFunc("blurTo", &AmbientOcclusion::blurTo);
    ao.addFunc("applyOverlay", &AmbientOcclusion::applyOverlay);
    ao.addFunc("applyOverlayTo", &AmbientOcclusion::applyOverlayTo);
    ao.addFunc("applyFromDepth", &AmbientOcclusion::applyFromDepth);
    ao.addFunc("applyFromDepthTo", &AmbientOcclusion::applyFromDepthTo);
    ao.addFunc("applyFromGBuffer", &AmbientOcclusion::applyFromGBuffer);
    ao.addFunc("getShader", &AmbientOcclusion::getShader);
    ao.addFunc("getSsaoShader", &AmbientOcclusion::getSsaoShader);
    ao.addFunc("getHbaoShader", &AmbientOcclusion::getHbaoShader);
    ao.addFunc("getGtaoShader", &AmbientOcclusion::getGtaoShader);
    ao.addFunc("getBlurShader", &AmbientOcclusion::getBlurShader);
    ao.addFunc("getOverlayShader", &AmbientOcclusion::getOverlayShader);
    ao.addFunc("getFromDepthShader", &AmbientOcclusion::getFromDepthShader);

    auto contactShadow = table.addClass<ContactShadow>(
        "ContactShadow", std::function<ContactShadow*()>([]() -> ContactShadow* { return nullptr; }), true);
    contactShadow.addFunc("setQuality", &ContactShadow::setQuality);
    contactShadow.addFunc("getQuality", &ContactShadow::getQuality);
    contactShadow.addFunc("setCamera", &ContactShadow::setCamera);
    contactShadow.addFunc("setLightDirection", &ContactShadow::setLightDirection);
    contactShadow.addFunc("setLength", &ContactShadow::setLength);
    contactShadow.addFunc("setThickness", &ContactShadow::setThickness);
    contactShadow.addFunc("setIntensity", &ContactShadow::setIntensity);
    contactShadow.addFunc("setStartBias", &ContactShadow::setStartBias);
    contactShadow.addFunc("getLength", &ContactShadow::getLength);
    contactShadow.addFunc("getThickness", &ContactShadow::getThickness);
    contactShadow.addFunc("getIntensity", &ContactShadow::getIntensity);
    contactShadow.addFunc("getStartBias", &ContactShadow::getStartBias);
    contactShadow.addFunc("getStepCount", &ContactShadow::getStepCount);
    contactShadow.addFunc("applyFromGBuffer", &ContactShadow::applyFromGBuffer);
    contactShadow.addFunc("getShader", &ContactShadow::getShader);

    auto outline =
        table.addClass<Outline>("Outline", std::function<Outline*()>([]() -> Outline* { return nullptr; }), true);
    outline.addFunc("setColor", &Outline::setColor);
    outline.addFunc("getColorR", &Outline::getColorR);
    outline.addFunc("getColorG", &Outline::getColorG);
    outline.addFunc("getColorB", &Outline::getColorB);
    outline.addFunc("setWidth", &Outline::setWidth);
    outline.addFunc("getWidth", &Outline::getWidth);
    outline.addFunc("setDepthThreshold", &Outline::setDepthThreshold);
    outline.addFunc("getDepthThreshold", &Outline::getDepthThreshold);
    outline.addFunc("setDepthSensitivity", &Outline::setDepthSensitivity);
    outline.addFunc("getDepthSensitivity", &Outline::getDepthSensitivity);
    outline.addFunc("setNormalThreshold", &Outline::setNormalThreshold);
    outline.addFunc("getNormalThreshold", &Outline::getNormalThreshold);
    outline.addFunc("setSoftness", &Outline::setSoftness);
    outline.addFunc("getSoftness", &Outline::getSoftness);
    outline.addFunc("setClip", &Outline::setClip);
    outline.addFunc("hasParam", &Outline::hasParam);
    outline.addFunc("setFloat", &Outline::setFloat);
    outline.addFunc("getFloat", &Outline::getFloat);
    outline.addFunc("apply", &Outline::apply);
    outline.addFunc("applyTo", &Outline::applyTo);
    outline.addFunc("getShader", &Outline::getShader);

    auto gi = table.addClass<GlobalIllumination>(
        "GlobalIllumination", std::function<GlobalIllumination*()>([]() -> GlobalIllumination* { return nullptr; }),
        true);
    gi.addFunc("setQuality", &GlobalIllumination::setQuality);
    gi.addFunc("getQuality", &GlobalIllumination::getQuality);
    gi.addFunc("setCamera", &GlobalIllumination::setCamera);
    gi.addFunc("setRadius", &GlobalIllumination::setRadius);
    gi.addFunc("setIntensity", &GlobalIllumination::setIntensity);
    gi.addFunc("setThickness", &GlobalIllumination::setThickness);
    gi.addFunc("setResolutionScale", &GlobalIllumination::setResolutionScale);
    gi.addFunc("setLightDirection", &GlobalIllumination::setLightDirection);
    gi.addFunc("setLightColor", &GlobalIllumination::setLightColor);
    gi.addFunc("getRadius", &GlobalIllumination::getRadius);
    gi.addFunc("getIntensity", &GlobalIllumination::getIntensity);
    gi.addFunc("getThickness", &GlobalIllumination::getThickness);
    gi.addFunc("getResolutionScale", &GlobalIllumination::getResolutionScale);
    gi.addFunc("hasParam", &GlobalIllumination::hasParam);
    gi.addFunc("setFloat", &GlobalIllumination::setFloat);
    gi.addFunc("getFloat", &GlobalIllumination::getFloat);
    gi.addFunc("getSampleCount", &GlobalIllumination::getSampleCount);
    gi.addFunc("applyFromDepth", &GlobalIllumination::applyFromDepth);
    gi.addFunc("applyFromDepthTo", &GlobalIllumination::applyFromDepthTo);
    gi.addFunc("applyFromScene", &GlobalIllumination::applyFromScene);
    gi.addFunc("getShader", &GlobalIllumination::getShader);

    auto ssr = table.addClass<ScreenSpaceReflection>(
        "ScreenSpaceReflection",
        std::function<ScreenSpaceReflection*()>([]() -> ScreenSpaceReflection* { return nullptr; }), true);
    ssr.addFunc("setCamera", &ScreenSpaceReflection::setCamera);
    ssr.addFunc("setEnabled", &ScreenSpaceReflection::setEnabled);
    ssr.addFunc("getEnabled", &ScreenSpaceReflection::getEnabled);
    ssr.addFunc("setQuality", &ScreenSpaceReflection::setQuality);
    ssr.addFunc("getQuality", &ScreenSpaceReflection::getQuality);
    ssr.addFunc("setMaxDistance", &ScreenSpaceReflection::setMaxDistance);
    ssr.addFunc("setStepLength", &ScreenSpaceReflection::setStepLength);
    ssr.addFunc("setMaxSteps", &ScreenSpaceReflection::setMaxSteps);
    ssr.addFunc("setThickness", &ScreenSpaceReflection::setThickness);
    ssr.addFunc("setStrength", &ScreenSpaceReflection::setStrength);
    ssr.addFunc("setMaxRoughness", &ScreenSpaceReflection::setMaxRoughness);
    ssr.addFunc("setResolutionScale", &ScreenSpaceReflection::setResolutionScale);
    ssr.addFunc("getStrength", &ScreenSpaceReflection::getStrength);
    ssr.addFunc("getMaxRoughness", &ScreenSpaceReflection::getMaxRoughness);
    ssr.addFunc("getResolutionScale", &ScreenSpaceReflection::getResolutionScale);
    ssr.addFunc("hasParam", &ScreenSpaceReflection::hasParam);
    ssr.addFunc("setFloat", &ScreenSpaceReflection::setFloat);
    ssr.addFunc("getFloat", &ScreenSpaceReflection::getFloat);
    ssr.addFunc("applyFromScene", &ScreenSpaceReflection::applyFromScene);
    ssr.addFunc(
        "applyFromSceneTo",
        static_cast<void (ScreenSpaceReflection::*)(Graphics*, Texture*, Texture*, Texture*, Texture*, Canvas*)>(
            &ScreenSpaceReflection::applyFromSceneTo));
    ssr.addFunc("getShader", &ScreenSpaceReflection::getShader);

    auto aa = table.addClass<AntiAliasing>(
        "AntiAliasing", std::function<AntiAliasing*()>([]() -> AntiAliasing* { return nullptr; }), true);
    aa.addFunc("setQuality", &AntiAliasing::setQuality);
    aa.addFunc("getQuality", &AntiAliasing::getQuality);
    aa.addFunc("setMode", &AntiAliasing::setMode);
    aa.addFunc("getMode", &AntiAliasing::getMode);
    aa.addFunc("hasParam", &AntiAliasing::hasParam);
    aa.addFunc("setFloat", &AntiAliasing::setFloat);
    aa.addFunc("getFloat", &AntiAliasing::getFloat);
    aa.addFunc("suggestScale", &AntiAliasing::suggestScale);
    aa.addFunc("resolutionFor", &AntiAliasing::resolutionFor);
    aa.addFunc("apply", &AntiAliasing::apply);
    aa.addFunc("applyTo", &AntiAliasing::applyTo);
    aa.addFunc("applyCanvas", &AntiAliasing::applyCanvas);
    aa.addFunc("applyCanvasTo", &AntiAliasing::applyCanvasTo);
    aa.addFunc("getShader", &AntiAliasing::getShader);
    aa.addFunc("getFxaaShader", &AntiAliasing::getFxaaShader);
    aa.addFunc("getSmaaShader", &AntiAliasing::getSmaaShader);
    aa.addFunc("getSsaaShader", &AntiAliasing::getSsaaShader);
    aa.addFunc("getNfaaShader", &AntiAliasing::getNfaaShader);
}

void Graphics::expose(ssq::Class& cls) {
    cls.addFunc("getName", &Graphics::getName);
    cls.addFunc("reset", &Graphics::reset);
    cls.addFunc("present", &Graphics::present);
    cls.addFunc("clear", &Graphics::clearScreen);
    cls.addFunc("setBackgroundColor", &Graphics::setBackgroundColorRGBA);
    cls.addFunc("drawSolidRect", &Graphics::drawSolidRectRGBA);
    cls.addFunc("drawTexturedRect", &Graphics::drawTexturedRectRGBA);
    cls.addFunc("renderSprites", &Graphics::renderSprites);
    cls.addFunc("newSprite2D", &Graphics::newSprite2D);
    cls.addFunc("drawTexturedRectRotated", &Graphics::drawTexturedRectRotatedRGBA);
    cls.addFunc("newFont", static_cast<Font* (Graphics::*)(font::FontData*, std::string)>(&Graphics::newFont));
    cls.addFunc("setFont", &Graphics::setFont);
    cls.addFunc("getFont", &Graphics::getFont);
    cls.addFunc("drawText", &Graphics::drawTextRGBA);
    cls.addFunc("print", &Graphics::printRGBA);
    cls.addFunc("getMemoryStatsJson", [vm = cls.getHandle()](Graphics* self) {
        return eve::script::projectResult(vm, self->getMemoryStatsJson(), [](std::string json) { return json; });
    });
    cls.addFunc("loadTexture", [](Graphics* self, const std::string& filename) {
        auto loaded = self->loadTexture(filename);
        if (!loaded.ok()) throw eve::Exception("%s", loaded.status().describe().c_str());
        return &loaded.value().get();
    });
    cls.addFunc("newTextureFromFile", &Graphics::newTextureFromFile);
    cls.addFunc("newTexture",
                static_cast<Texture* (Graphics::*)(image::ImageData*, bool, bool)>(&Graphics::newTextureFromImageData));
    cls.addFunc(
        "setRenderableTextureFromImageData",
        [](Graphics* self, Renderable3D* renderable, image::ImageData* data, bool repeatU, bool repeatV) -> Texture* {
            if (!renderable) throw eve::Exception("setRenderableTextureFromImageData: null Renderable3D");
            Texture* texture = self->newTextureFromImageData(data, repeatU, repeatV);
            if (Material* material = renderable->getMaterial())
                material->setAlbedoTexture(texture);
            else
                renderable->setTexture(texture);
            return texture;
        });
    cls.addFunc("updateTextureFromImageData", [](Graphics* self, Texture* texture, image::ImageData* data) {
        auto updated = self->updateTextureFromImageData(texture, data);
        if (!updated.ok()) throw eve::Exception("%s", updated.status().describe().c_str());
    });
    cls.addFunc("newTextureFromFile", &Graphics::newTextureFromFile);
    cls.addFunc("newTextureFromFileRepeated", &Graphics::newTextureFromFileRepeated);
    cls.addFunc("newTextureWithSampler", &Graphics::newTextureWithSampler);
    cls.addFunc("setTextureSampler",
                static_cast<void (Graphics::*)(Texture*, const std::string&, const std::string&, float, float)>(
                    &Graphics::setTextureSampler));
    cls.addFunc("getMaxAnisotropy", &Graphics::getMaxAnisotropy);
    cls.addFunc("newMeshSphere", &Graphics::newMeshSphere);
    cls.addFunc("newMeshCylinder", &Graphics::newMeshCylinder);
    cls.addFunc("newMeshCube", &Graphics::newMeshCube);
    cls.addFunc("newMeshFromArrays",
                std::function<Mesh*(Graphics*, ssq::Array, ssq::Array, ssq::Array, int, ssq::Array, int)>(
                    newMeshFromArraysScript));
    cls.addFunc("updateMeshVertices",
                std::function<bool(Graphics*, Mesh*, ssq::Array, ssq::Array, ssq::Array, int, ssq::Array, int)>(
                    updateMeshVerticesScript));
    cls.addFunc("bakeMeshMorph", &Graphics::bakeMeshMorph);
    cls.addFunc("newShader", static_cast<Shader* (Graphics::*)(const std::string&)>(&Graphics::newShader));
    cls.addFunc("newShaderFromWgsl", &Graphics::newShaderFromWgsl);
    cls.addFunc("newMeshShader", static_cast<Shader* (Graphics::*)(const std::string&)>(&Graphics::newMeshShader));
    cls.addFunc("newMeshShaderVF", &Graphics::newMeshShaderVF);
    cls.addFunc("newHairShader", &Graphics::newHairShader);
    cls.addFunc("newHairCardMesh", &Graphics::newHairCardMesh);
    cls.addFunc("newHairCardMaterial", &Graphics::newHairCardMaterial);
    cls.addFunc("newGrassShader", &Graphics::newGrassShader);
    cls.addFunc("newTreeWindShader", &Graphics::newTreeWindShader);
    cls.addFunc("newGrassField", &Graphics::newGrassField);
    cls.addFunc("newGroomInstance", &Graphics::newGroomInstance);
    cls.addFunc("newWaterfall", &Graphics::newWaterfall);
    cls.addFunc("newReflectionProbeCapture", &Graphics::newReflectionProbeCapture);
    cls.addFunc("newReflectionProbeRegistry", &Graphics::newReflectionProbeRegistry);
    cls.addFunc("newWater", &Graphics::newWater);
    cls.addFunc(
        "configureFoliageWind",
        [vm = cls.getHandle()](Graphics* self, Material* material, float directionX, float directionZ, float strength,
                               float bending, float bendingSpeed, float branch, float branchSpeed, float flutter,
                               float flutterSpeed, float fadeDistance, float bendFactor) {
            return eve::script::projectResult(
                vm, self->configureFoliageWind(material, directionX, directionZ, strength, bending, bendingSpeed,
                                               branch, branchSpeed, flutter, flutterSpeed, fadeDistance, bendFactor));
        });
    cls.addFunc("newShaderFromSpvFile",
                static_cast<Shader* (Graphics::*)(const std::string&)>(&Graphics::newShaderFromSpvFile));
    cls.addFunc("setShader", std::function<void(Graphics*, ssq::Object)>(setShaderScript));
    cls.addFunc("getShader", &Graphics::getShader);
    cls.addFunc("render3D", &Graphics::render3D);
    cls.addFunc("begin3DFrame", &Graphics::begin3DFrame);
    cls.addFunc("setMesh3DViewProj", std::function<void(Graphics*, ssq::Array)>(setMesh3DViewProjScript));
    cls.addFunc("setMesh3DView", std::function<void(Graphics*, ssq::Array)>(setMesh3DViewScript));
    cls.addFunc("setMesh3DCameraPos", std::function<void(Graphics*, float, float, float)>(setMesh3DCameraPosScript));
    cls.addFunc("renderScene3DToCanvas", &Graphics::renderScene3DToCanvas);
    cls.addFunc("renderScene3DWithShadowsToCanvas", &Graphics::renderScene3DWithShadowsToCanvas);
    cls.addFunc("drawScene3DRGBA", &Graphics::drawScene3DRGBA);
    cls.addFunc("saveFramePng", &Graphics::saveFramePng);
    cls.addFunc("drawScene3D", &Graphics::drawScene3D);
    cls.addFunc("drawCanvas", &Graphics::drawCanvas);
    cls.addFunc("newCanvas", &Graphics::newCanvas);
    cls.addFunc("setCanvas", std::function<void(Graphics*, ssq::Object)>(setCanvasScript));
    cls.addFunc("getCanvas", &Graphics::getCanvas);
    cls.addFunc("getWidth", &Graphics::getWidth);
    cls.addFunc("getHeight", &Graphics::getHeight);
    cls.addFunc("setDirectionalLight", &Graphics::setDirectionalLight);
    // Process-wide shadow scheme toggles (dir CSM / spot perspective / point cube).
    cls.addFunc("setShadowSchemeDirectionalEnabled", [](Graphics*, bool enabled) {
        ShadowSchemeSettings::current().enableDirectionalCsm = enabled;
    });
    cls.addFunc("setShadowSchemeSpotEnabled", [](Graphics*, bool enabled) {
        ShadowSchemeSettings::current().enableSpotPerspective = enabled;
    });
    cls.addFunc("setShadowSchemePointEnabled", [](Graphics*, bool enabled) {
        ShadowSchemeSettings::current().enablePointCube = enabled;
    });
    cls.addFunc("setShadowSchemeMaxSpotCasters", [](Graphics*, int count) {
        ShadowSchemeSettings::current().maxSpotShadowCasters = count;
    });
    cls.addFunc("getShadowSchemeMaxSpotCasters",
                [](Graphics*) { return ShadowSchemeSettings::current().maxSpotShadowCasters; });
    cls.addFunc("setShadowSchemePagingEnabled", [](Graphics*, bool enabled) {
        ShadowSchemeSettings::current().enableLocalPaging = enabled;
    });
    cls.addFunc("setShadowSchemeMaxLocalUpdates", [](Graphics*, int count) {
        ShadowSchemeSettings::current().maxLocalUpdatesPerFrame = count;
    });
    cls.addFunc("getShadowSchemeMaxLocalUpdates",
                [](Graphics*) { return ShadowSchemeSettings::current().maxLocalUpdatesPerFrame; });
    cls.addFunc("setShadowSchemeHysteresisBonus", [](Graphics*, float bonus) {
        ShadowSchemeSettings::current().hysteresisBonus = bonus;
    });
    // Dynamic shadow atlas resolution + CSM coverage. GPU recreates on next
    // shadow ensure when atlas size changes (@cost: full depth-array realloc).
    cls.addFunc("setShadowSchemeDirectionalMapSize", [](Graphics*, int size) {
        if (size > 0) setShadowSchemeMapSizes(size, -1).ignore();
    });
    cls.addFunc("getShadowSchemeDirectionalMapSize",
                [](Graphics*) { return ShadowSchemeSettings::current().directionalMapSize; });
    cls.addFunc("setShadowSchemeLocalMapSize", [](Graphics*, int size) {
        if (size > 0) {
            auto& s        = ShadowSchemeSettings::current();
            s.localMapSize = clampShadowMapSize(size);
        }
    });
    cls.addFunc("getShadowSchemeLocalMapSize", [](Graphics*) { return ShadowSchemeSettings::current().localMapSize; });
    cls.addFunc("getShadowSchemeAtlasMapSize",
                [](Graphics*) { return ShadowSchemeSettings::current().resolvedAtlasMapSize(); });
    cls.addFunc("setShadowSchemeDirectionalMaxDistance",
                [](Graphics*, float meters) { setShadowSchemeDirectionalMaxDistance(meters).ignore(); });
    cls.addFunc("getShadowSchemeDirectionalMaxDistance",
                [](Graphics*) { return ShadowSchemeSettings::current().directionalMaxDistance; });
    cls.addFunc("setShadowSchemeAdaptiveCascadeResolution", [](Graphics*, bool enabled) {
        ShadowSchemeSettings::current().enableAdaptiveCascadeResolution = enabled;
    });
    cls.addFunc("getShadowSchemeAdaptiveCascadeResolution",
                [](Graphics*) { return ShadowSchemeSettings::current().enableAdaptiveCascadeResolution; });
    cls.addFunc("setCloudShadows", &Graphics::setCloudShadows);
    cls.addFunc("newMaterial", &Graphics::newMaterial);
    cls.addFunc("getRenderControl", &Graphics::getRenderControl);
    cls.addFunc("setMsaaSamples", &Graphics::setMsaaSamples);
    cls.addFunc("getMsaaSamples", &Graphics::getMsaaSamples);
    cls.addFunc("setVSyncCount", &Graphics::setVSyncCount);
    cls.addFunc("getVSyncCount", [](Graphics* self) { return self->getVSyncCount(); });
    cls.addFunc("getSceneColorTexture", &Graphics::getSceneColorTexture);
    cls.addFunc("newQuad", &Graphics::newQuad);
    cls.addFunc("newVolumetric", &Graphics::newVolumetric);
    cls.addFunc("newDepthOfField", &Graphics::newDepthOfField);
    cls.addFunc("newAmbientOcclusion", &Graphics::newAmbientOcclusion);
    cls.addFunc("newContactShadow", &Graphics::newContactShadow);
    cls.addFunc("newOutline", &Graphics::newOutline);
    cls.addFunc("newAlphaMask", &Graphics::newAlphaMask);
    cls.addFunc("newMapFog", &Graphics::newMapFog);
    cls.addFunc("getOutline", &Graphics::pipelineOutline);
    cls.addFunc("newGlobalIllumination", &Graphics::newGlobalIllumination);
    cls.addFunc("newScreenSpaceReflection", &Graphics::newScreenSpaceReflection);
    cls.addFunc("newAntiAliasing", &Graphics::newAntiAliasing);
    cls.addFunc("drawOcclusionSolid", &Graphics::drawOcclusionSolid);
    cls.addFunc("drawOcclusionTexture", &Graphics::drawOcclusionTexture);
}

void Graphics::reset() {
    currentShader = nullptr;
    currentFont   = nullptr;
}

Renderable2D* Graphics::newSprite2D() { return Renderable2D::create(); }

void Graphics::renderSprites() {
    std::vector<DrawItem2D> items;
    RenderSystem::collectSprites(items);
    RenderSystem::drawItems(*this, items, false);
}

void Graphics::initHeadless(int width, int height) {
    (void)width;
    (void)height;
    throw Exception("Graphics::initHeadless: not supported on this backend");
}

void Graphics::setShader(Shader* shader) { currentShader = shader; }

void Graphics::setShader() { currentShader = nullptr; }

Volumetric* Graphics::newVolumetric() { return new Volumetric(this); }

DepthOfField* Graphics::newDepthOfField() { return new DepthOfField(this); }

AmbientOcclusion* Graphics::newAmbientOcclusion() { return new AmbientOcclusion(this); }

ContactShadow* Graphics::newContactShadow() { return new ContactShadow(this); }

Outline*   Graphics::newOutline() { return new Outline(this); }
AlphaMask* Graphics::newAlphaMask() { return new AlphaMask(this); }

MapFog* Graphics::newMapFog() { return new MapFog(this); }

GlobalIllumination* Graphics::newGlobalIllumination() { return new GlobalIllumination(this); }

ScreenSpaceReflection* Graphics::newScreenSpaceReflection() { return new ScreenSpaceReflection(this); }

AmbientOcclusion* Graphics::pipelineAmbientOcclusion() {
    if (!pipelineAO_) pipelineAO_ = std::make_unique<AmbientOcclusion>(this);
    return pipelineAO_.get();
}

ContactShadow* Graphics::pipelineContactShadow() {
    if (!pipelineContactShadow_) pipelineContactShadow_ = std::make_unique<ContactShadow>(this);
    return pipelineContactShadow_.get();
}

GlobalIllumination* Graphics::pipelineGlobalIllumination() {
    if (!pipelineGI_) pipelineGI_ = std::make_unique<GlobalIllumination>(this);
    return pipelineGI_.get();
}

AntiAliasing* Graphics::pipelineAntiAliasing() {
    if (!pipelineAA_) pipelineAA_ = std::make_unique<AntiAliasing>(this);
    return pipelineAA_.get();
}

Bloom* Graphics::pipelineBloom() {
    if (!pipelineBloom_) pipelineBloom_ = std::make_unique<Bloom>(this);
    return pipelineBloom_.get();
}

DepthOfField* Graphics::pipelineDepthOfField() {
    if (!pipelineDof_) pipelineDof_ = std::make_unique<DepthOfField>(this);
    return pipelineDof_.get();
}

Exposure* Graphics::pipelineExposure() {
    if (!pipelineExposure_) pipelineExposure_ = std::make_unique<Exposure>(this);
    return pipelineExposure_.get();
}

DepthPyramid* Graphics::pipelineDepthPyramid() {
    if (!pipelineDepthPyramid_) pipelineDepthPyramid_ = std::make_unique<DepthPyramid>(this);
    return pipelineDepthPyramid_.get();
}

void Graphics::setSceneDepthOfField(float focusDistance, float maximumBlurPixels, float focusRange, float nearPlane,
                                    float farPlane) {
    sceneDepthOfFieldEnabled_           = maximumBlurPixels > 0.f;
    sceneDepthOfFieldFocusDistance_     = focusDistance;
    sceneDepthOfFieldFocusRange_        = focusRange;
    sceneDepthOfFieldMaximumBlurPixels_ = maximumBlurPixels;
    sceneDepthOfFieldNearPlane_         = nearPlane;
    sceneDepthOfFieldFarPlane_          = farPlane;
}
Texture* Graphics::prepareFinalSceneTexture(Texture* scene, Texture* motion) {
    EV_PROFILE_MODULE("graphics", "PostProcess.Prepare");
    if (!scene) return nullptr;
    AntiAliasing* aa    = pipelineAntiAliasing();
    Texture*      depth = nullptr;
    if (getSceneDofMaxBlur() > 0.f && renderControl_) {
        GBuffer* gb = renderControl_->getGBuffer();
        if (gb && gb->isValid()) depth = getBackendName() == "webgpu" ? gb->getDepthTexture() : gb->getHwDepthTexture();
    }
    const FinalSceneOptions options{.temporal     = renderControl_ && renderControl_->isEnabled("taa"),
                                    .spatial      = !renderControl_ || renderControl_->isEnabled("aa"),
                                    .depthOfField = depth != nullptr,
                                    .bloom        = getSceneBloomIntensity() > 0.f,
                                    .autoExposure = getSceneAutoExposure()};
    const auto              plan      = FinalScenePlan::build(options);
    const std::string       requested = renderControl_ ? renderControl_->getPostProcessQuality() : "high";
    const std::string       quality   = requested == "ultra" ? "high" : requested;
    if (aa->getQuality() != quality) aa->setQuality(quality);
    // Imported and produced textures live only for this synchronous execution.
    // The plan declares dependencies, not a second set of backend image states.
    std::array<Texture*, static_cast<size_t>(FinalSceneResource::Count)> resources{};
    const auto resource = [&](FinalSceneResource id) -> Texture*& { return resources[static_cast<size_t>(id)]; };
    resource(FinalSceneResource::Scene)  = scene;
    resource(FinalSceneResource::Motion) = motion;
    resource(FinalSceneResource::Depth)  = depth;
    if (!options.temporal && !options.spatial) aa->finishTemporalView();
    for (const auto& pass : plan.passes()) {
        Texture* input  = resource(pass.input);
        Texture* result = nullptr;
        EV_ASSERT(input != nullptr, "Final scene pass requires a produced input");
        switch (pass.operation) {
            case FinalSceneOperation::TemporalAA:
                aa->setMode("taa");
                result = aa->resolveTemporal(this, input, resource(pass.auxiliary));
                break;
            case FinalSceneOperation::SpatialAA:
                aa->setMode("fxaa");
                spatialAAResolve_ = &prepareFramePostTarget(FramePostTarget::SpatialAA, std::max(input->getWidth(), 1),
                                                            std::max(input->getHeight(), 1));
                aa->applyTo(this, input, spatialAAResolve_);
                result = spatialAAResolve_->getTexture();
                aa->finishTemporalView();
                break;
            case FinalSceneOperation::DepthOfField:
                result = pipelineDepthOfField()->apply(input, resource(pass.auxiliary), getSceneDofFocusDistance(),
                                                       getSceneDofMaxBlur(), getSceneDofFocusRange(),
                                                       getSceneDofNearZ(), getSceneDofFarZ());
                break;
            case FinalSceneOperation::Bloom:
                result = pipelineBloom()->apply(input, getSceneBloomIntensity(), getSceneBloomThreshold());
                break;
            case FinalSceneOperation::Exposure: {
                const RgbF filter = getSceneColorFilter();
                const RgbF lift   = getSceneLift();
                const RgbF invG   = getSceneInverseGamma();
                const RgbF gain   = getSceneGain();
                result            = pipelineExposure()->apply(
                    input, getSceneExposure(), options.autoExposure, getSceneAutoExposureMinEV(),
                    getSceneAutoExposureMaxEV(), glm::vec3(filter.r, filter.g, filter.b),
                    glm::vec3(lift.r, lift.g, lift.b), glm::vec3(invG.r, invG.g, invG.b),
                    glm::vec3(gain.r, gain.g, gain.b), getSceneTransitionVignette(),
                    getSceneTransitionVignetteSmoothness(), getSceneTransitionLensDistortion(),
                    getSceneTransitionLensScale(), resource(pass.auxiliary));
                break;
            }
        }
        if (!result) throw Exception("Final scene pass did not produce its declared output");
        resource(pass.output) = result;
    }
    return resource(FinalSceneResource::Exposure);
}

Canvas& Graphics::prepareFramePostTarget(FramePostTarget target, int width, int height) {
    auto& canvas = sharedFramePostTargets_[static_cast<size_t>(target)];
    if (!canvas || canvas->getWidth() != width || canvas->getHeight() != height) canvas = newHDRCanvas(width, height);
    if (!canvas) throw Exception("Post-process target allocation failed");
    return *canvas;
}

Canvas* Graphics::pipelineReflectionComposite(int width, int height) {
    width  = std::max(width, 1);
    height = std::max(height, 1);
    if (!reflectionComposite_ || reflectionCompositeWidth_ != width || reflectionCompositeHeight_ != height) {
        reflectionComposite_       = newHDRCanvas(width, height);
        reflectionCompositeWidth_  = width;
        reflectionCompositeHeight_ = height;
    }
    return reflectionComposite_;
}

ScreenSpaceReflection* Graphics::pipelineScreenSpaceReflection() {
    if (!pipelineSSR_) pipelineSSR_ = std::make_unique<ScreenSpaceReflection>(this);
    return pipelineSSR_.get();
}

Outline* Graphics::pipelineOutline() {
    if (!pipelineOutline_) pipelineOutline_ = std::make_unique<Outline>(this);
    return pipelineOutline_.get();
}

AntiAliasing* Graphics::newAntiAliasing() { return new AntiAliasing(this); }

Shader* Graphics::newHairShader() { return hair::createShader(this); }

Mesh* Graphics::newHairCardMesh(float width, float height) { return hair::newCardMesh(this, width, height); }

Material* Graphics::newHairCardMaterial(Texture* albedo) { return hair::makeCardMaterial(this, albedo, nullptr); }

Shader* Graphics::newGrassShader() { return grass::createShader(this); }

Shader* Graphics::newTreeWindShader() { return createTreeWindShader(this); }

GrassField* Graphics::newGrassField() { return new GrassField(this); }

hair::GroomInstance* Graphics::newGroomInstance() { return new hair::GroomInstance(this); }

Waterfall* Graphics::newWaterfall() { return new Waterfall(this); }
Water*     Graphics::newWater() { return new Water(this); }

ReflectionProbeCapture* Graphics::newReflectionProbeCapture() { return new ReflectionProbeCapture(this); }

ReflectionProbeRegistry* Graphics::newReflectionProbeRegistry() { return new ReflectionProbeRegistry(); }

Mesh* Graphics::newMeshCube(float size) {
    const float h = size * 0.5f;
    // 6 faces x 4 corners (per-face normal + full 0..1 UV), outward CCW for RH Y-up.
    const float kFaces[6][4][3] = {
        {{-h, -h, h}, {h, -h, h}, {h, h, h}, {-h, h, h}},      // +Z
        {{h, -h, -h}, {-h, -h, -h}, {-h, h, -h}, {h, h, -h}},  // -Z
        {{h, -h, h}, {h, -h, -h}, {h, h, -h}, {h, h, h}},      // +X
        {{-h, -h, -h}, {-h, -h, h}, {-h, h, h}, {-h, h, -h}},  // -X
        {{-h, h, h}, {h, h, h}, {h, h, -h}, {-h, h, -h}},      // +Y
        {{-h, -h, -h}, {h, -h, -h}, {h, -h, h}, {-h, -h, h}},  // -Y
    };
    const float kN[6][3]  = {{0, 0, 1}, {0, 0, -1}, {1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}};
    const float kUV[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};

    std::vector<float> pos, nrm, uv;
    pos.reserve(6 * 4 * 3);
    nrm.reserve(6 * 4 * 3);
    uv.reserve(6 * 4 * 2);
    std::vector<uint32_t> indices;
    indices.reserve(6 * 6);
    for (int f = 0; f < 6; ++f) {
        const uint32_t base = uint32_t(f * 4);
        for (int c = 0; c < 4; ++c) {
            pos.insert(pos.end(), kFaces[f][c], kFaces[f][c] + 3);
            nrm.insert(nrm.end(), kN[f], kN[f] + 3);
            uv.insert(uv.end(), kUV[c], kUV[c] + 2);
        }
        indices.push_back(base + 0);
        indices.push_back(base + 1);
        indices.push_back(base + 2);
        indices.push_back(base + 0);
        indices.push_back(base + 2);
        indices.push_back(base + 3);
    }
    return newMeshFromArrays(pos.data(), nrm.data(), uv.data(), int(pos.size() / 3), indices.data(),
                             int(indices.size()));
}

Result<void> Graphics::drawGpuDrivenBoundForward(uint32_t, Mesh&, const glm::mat4&, Texture*, const Color&, Shader*) {
    return Result<void>::failure(
        Diagnostic::error(DiagnosticCode::Unsupported, "Material-bound indirect draws unavailable"));
}

bool Graphics::saveFramePng(const std::string& path) {
    if (!screenReadbackEnabled) setScreenReadbackEnabled(true);
    std::unique_ptr<eve::image::ImageData> frame;
    try {
        frame.reset(newImageData());
    } catch (...) {
        return false;  // no presented frame yet
    }
    if (!frame) return false;
    std::unique_ptr<eve::filesystem::FileData> png(
        frame->encode(medialoader::FormatHandler::ENCODED_PNG, path.c_str(), false));
    if (!png) return false;
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(path).parent_path(), ec);
    std::ofstream out(path, std::ios::binary);
    if (!out.good()) return false;
    out.write(static_cast<const char*>(png->getData()), static_cast<std::streamsize>(png->getSize()));
    return out.good();
}

void Graphics::draw(Drawable* drawable, const glm::mat4& m) {
    if (drawable) drawable->draw(this, m);
}

void Graphics::drawOcclusion(Drawable* drawable, const glm::mat4& m) {
    if (drawable && drawable->getCastOcclusion()) drawable->drawOcclusion(this, m);
}

void Graphics::drawOcclusionSolid(float x, float y, float w, float h) {
    drawSolidRect(x, y, w, h, Color(0.f, 0.f, 0.f, 1.f));
}

void Graphics::drawOcclusionTexture(Texture* texture, float x, float y, float w, float h) {
    // Black RGB keeps silhouette; texture alpha cuts soft edges (same idea as shadow masks).
    drawTexturedRect(texture, x, y, w, h, Color(0.f, 0.f, 0.f, 1.f));
}

void Graphics::clearScreen() { clear(std::nullopt, std::nullopt, std::nullopt); }

void Graphics::setBackgroundColorRGBA(float r, float g, float b, float a) { setBackgroundColor(Color(r, g, b, a)); }

void Graphics::drawSolidRectRGBA(float x, float y, float w, float h, float r, float g, float b, float a) {
    drawSolidRect(x, y, w, h, Color(r, g, b, a));
}

void Graphics::drawTexturedRectRGBA(Texture* texture, float x, float y, float w, float h, float r, float g, float b,
                                    float a) {
    drawTexturedRect(texture, x, y, w, h, Color(r, g, b, a));
}

void Graphics::drawTexturedRectRotatedRGBA(Texture* texture, float cx, float cy, float w, float h, float degrees,
                                           float r, float g, float b, float a) {
    drawTexturedRectShaderUVRotated(texture, nullptr, cx, cy, w, h, degrees, 0.f, 0.f, 1.f, 1.f, Color(r, g, b, a),
                                    false, BlendMode::Alpha);
}

void Graphics::drawSolidRect(float x, float y, float w, float h, float r, float g, float b, float a) {
    drawSolidRectRGBA(x, y, w, h, r, g, b, a);
}

void Graphics::drawTexturedRect(Texture* texture, float x, float y, float w, float h, float r, float g, float b,
                                float a) {
    drawTexturedRectRGBA(texture, x, y, w, h, r, g, b, a);
}

Texture* Graphics::newTextureFromImageData(image::ImageData* data, bool repeatU, bool repeatV) {
    if (!data) throw eve::Exception("newTextureFromImageData: null ImageData");
    if (data->getFormat() != "RGBA8") throw eve::Exception("newTextureFromImageData: only RGBA8 supported");
    TextureCreateInfo info;
    info.sampler.repeatU = repeatU;
    info.sampler.repeatV = repeatV;
    return newTexture(data->getWidth(), data->getHeight(), static_cast<const uint8_t*>(data->getData()), info);
}

Texture* Graphics::newTextureFromImageData(image::ImageData* data, const TextureCreateInfo& info) {
    if (!data) throw eve::Exception("newTextureFromImageData: null ImageData");
    if (data->getFormat() != "RGBA8") throw eve::Exception("newTextureFromImageData: only RGBA8 supported");
    return newTexture(data->getWidth(), data->getHeight(), static_cast<const uint8_t*>(data->getData()), info);
}

eve::Result<void> Graphics::updateTextureFromImageData(Texture* texture, image::ImageData* data) {
    ensureFileTexturesReady();
    if (!texture || !data)
        return eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument,
                                                                 "texture and ImageData must be non-null",
                                                                 "graphics.updateTextureFromImageData"));
    if (data->getFormat() != "RGBA8")
        return eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::Unsupported,
                                                                 "only RGBA8 ImageData is supported",
                                                                 "graphics.updateTextureFromImageData.format"));
    if (!updateTexture(texture, data->getWidth(), data->getHeight(), static_cast<const uint8_t*>(data->getData())))
        return eve::Result<void>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::Failed, "texture is not owned by this backend, dimensions differ, or upload failed",
            "graphics.updateTextureFromImageData"));
    return eve::Result<void>::success();
}


bool Graphics::fileTextureSourceExists(const std::string& filename) const {
    auto* fs = eve::filesystem::Filesystem::create();
    if (!fs) return false;
    eve::filesystem::Filesystem::Info info{};
    return fs->getInfo(filename, info);
}


bool Graphics::uploadDeferredFileTexture(Texture* texture, image::ImageData* data) {
    if (!texture || !data) return false;
    if (data->getFormat() != "RGBA8") return false;
    return updateTexture(texture, data->getWidth(), data->getHeight(), static_cast<const uint8_t*>(data->getData()));
}


Texture* Graphics::newTextureWithSampler(image::ImageData* data, bool repeatU, bool repeatV, bool generateMipmaps,
                                         float maxAnisotropy, const std::string& filter, const std::string& mipmap,
                                         float lodBias) {
    TextureCreateInfo info;
    info.generateMipmaps = generateMipmaps;
    info.sampler.min     = TextureSampler::parseFilter(filter.c_str());
    info.sampler.mag     = info.sampler.min;
    info.sampler.mipmap  = TextureSampler::parseMipmap(mipmap.c_str());
    if (generateMipmaps && info.sampler.mipmap == MipmapMode::Disabled) info.sampler.mipmap = MipmapMode::Linear;
    info.sampler.repeatU       = repeatU;
    info.sampler.repeatV       = repeatV;
    info.sampler.maxAnisotropy = maxAnisotropy;
    info.sampler.lodBias       = lodBias;
    return newTextureFromImageData(data, info);
}

void Graphics::setTextureSampler(Texture* texture, const std::string& filter, const std::string& mipmap,
                                 float maxAnisotropy, float lodBias) {
    if (!texture) return;
    // Fail fast on typos instead of silently treating an unknown filter as linear.
    if (filter != "nearest" && filter != "Nearest" && filter != "NEAREST" && filter != "linear" && filter != "Linear" &&
        filter != "LINEAR") {
        throw eve::Exception("Graphics::setTextureSampler: unknown filter '%s'", filter.c_str());
    }
    if (mipmap != "none" && mipmap != "None" && mipmap != "NONE" && mipmap != "nearest" && mipmap != "Nearest" &&
        mipmap != "NEAREST" && mipmap != "linear" && mipmap != "Linear" && mipmap != "LINEAR") {
        throw eve::Exception("Graphics::setTextureSampler: unknown mipmap mode '%s'", mipmap.c_str());
    }
    TextureSampler s = texture->getSampler();
    s.min            = TextureSampler::parseFilter(filter.c_str());
    s.mag            = s.min;
    s.mipmap         = TextureSampler::parseMipmap(mipmap.c_str());
    s.maxAnisotropy  = maxAnisotropy;
    s.lodBias        = lodBias;
    setTextureSampler(texture, s);
}

Quad* Graphics::newQuad(int x, int y, int w, int h) { return new Quad(x, y, w, h); }

Font* Graphics::newFont(font::FontData* data) { return newFont(data, Font::defaultCharset()); }

Font* Graphics::newFont(font::FontData* data, std::string charset) { return new Font(this, data, std::move(charset)); }

void Graphics::print(const std::string& text, float x, float y, const Color& color, float scale) {
    if (currentFont == nullptr) {
        eve::debug::rtDraw("print", "no-font");
        throw eve::Exception("Graphics::print: no font set (call setFont first)");
    }
    drawText(currentFont, text, x, y, color, scale);
}

void Graphics::drawText(Font* font, const std::string& text, float x, float y, const Color& color, float scale) {
    if (font == nullptr) {
        eve::debug::rtDraw("drawText", "no-font");
        throw eve::Exception("Graphics::drawText: font must not be null");
    }
    eve::debug::rtBind("font", "explicit");
    eve::debug::rtDraw("drawText", text.empty() ? "" : "text");

    eve::font::FontData* data          = font->getData();
    float                penX          = x;
    float                baseline      = y + font->getBaseline() * scale;
    int                  prevCodepoint = -1;

    size_t i = 0;
    while (i < text.size()) {
        uint32_t cp = nextCodepointUtf8(text, i);
        if (cp == 0) continue;
        int code = static_cast<int>(cp);

        if (prevCodepoint >= 0) penX += data->getKerning(prevCodepoint, code) * scale;

        if (const Font::Glyph* g = font->findGlyph(code)) {
            if (g->width > 0 && g->height > 0) {
                float gx = penX + static_cast<float>(g->bearingX) * scale;
                float gy = baseline - static_cast<float>(g->bearingY) * scale;
                drawTexturedRectUV(font->getTexture(), gx, gy, static_cast<float>(g->width) * scale,
                                   static_cast<float>(g->height) * scale, g->u0, g->v0, g->u1, g->v1, color);
            }
            penX += static_cast<float>(g->advance) * scale;
        } else {
            // Not pre-rasterized into this Font's atlas — still advance the pen.
            penX += static_cast<float>(data->getGlyphAdvance(code)) * scale;
        }

        prevCodepoint = code;
    }
}

}  // namespace eve::graphics
