#include "hd2d/editing/Hd2dTarget.h"

#if defined(EVE_HD2D_EDITOR_RUNTIME)
#include <exception>
#include <utility>
#include "hd2d/Hd2d.h"
#endif

namespace eve::hd2d_editing {
struct Hd2dDocumentRuntime::Live {
#if defined(EVE_HD2D_EDITOR_RUNTIME)
    std::unique_ptr<hd2d::Sprite3D>  sprite;
    std::unique_ptr<hd2d::TileMap3D> tilemap;
#endif
};

Hd2dDocumentRuntime::Hd2dDocumentRuntime()  = default;
Hd2dDocumentRuntime::~Hd2dDocumentRuntime() = default;
Result<hd2d::Sprite3D*> Hd2dDocumentRuntime::publishSprite([[maybe_unused]] const Hd2dDocumentTarget&   document,
                                                           [[maybe_unused]] hd2d::Hd2D*                 module,
                                                           [[maybe_unused]] graphics::Graphics*         graphics,
                                                           [[maybe_unused]] graphics::Camera3D*         camera,
                                                           [[maybe_unused]] const IHd2dTextureResolver& textures) {
#if defined(EVE_HD2D_EDITOR_RUNTIME)
    const auto v        = document.value();
    const auto revision = document.revision();
    if (v.kind != "sprite" || !module || !graphics)
        return eve::editing::failed<hd2d::Sprite3D*>(
            EditorStatus::Rejected, RuleId("editor.hd2d.sprite"),
            "HD2D sprite publication requires sprite preset, module and Graphics");
    auto texture = textures.texture(v.sourceAsset);
    if (!texture.ok()) return Result<hd2d::Sprite3D*>::failure(texture.status());
    if (document.revision() != revision)
        return eve::editing::failed<hd2d::Sprite3D*>(EditorStatus::Conflict, RuleId("editor.hd2d.stale-source"),
                                                     "HD2D preset changed while resolving its texture");
    if (!texture.value())
        return eve::editing::failed<hd2d::Sprite3D*>(EditorStatus::NotFound, RuleId("editor.hd2d.texture"),
                                                     "HD2D sprite texture resolver returned no texture");
    std::unique_ptr<hd2d::Sprite3D> candidate;
    try {
        candidate.reset(module->newSprite(graphics));
        if (!candidate)
            return eve::editing::failed<hd2d::Sprite3D*>(EditorStatus::Failed, RuleId("editor.hd2d.sprite-create"),
                                                         "HD2D failed to create Sprite3D");
        candidate->setTexture(texture.value());
        candidate->setFrameGrid(v.columns, v.rows);
        candidate->setFlipX(v.flipX);
        candidate->setFlipY(v.flipY);
        candidate->setSize(v.size[0], v.size[1]);
        candidate->setTint(v.tint[0], v.tint[1], v.tint[2], v.tint[3]);
        candidate->setVisible(v.visible);
        candidate->setCamera(camera);
        candidate->play(v.animStart, v.animEnd, v.fps);
        candidate->setFrameIndex(v.frame);
    } catch (const std::exception& e) {
        return eve::editing::failed<hd2d::Sprite3D*>(EditorStatus::Failed, RuleId("editor.hd2d.sprite-build"),
                                                     e.what());
    }
    if (!live_) live_ = std::make_unique<Live>();
    live_->sprite = std::move(candidate);
    live_->tilemap.reset();
    revision_ = revision;
    return eve::editing::applied<hd2d::Sprite3D*>(live_->sprite.get());
#else
    return eve::editing::failed<hd2d::Sprite3D*>(EditorStatus::Unsupported, RuleId("editor.hd2d.provider"),
                                                 "HD2D sprite publication requires the Hd2D provider");
#endif
}
Result<hd2d::TileMap3D*> Hd2dDocumentRuntime::publishTileMap([[maybe_unused]] const Hd2dDocumentTarget& document,
                                                             [[maybe_unused]] hd2d::Hd2D*               module) {
#if defined(EVE_HD2D_EDITOR_RUNTIME)
    if (document.value().kind != "tilemap" || !module)
        return eve::editing::failed<hd2d::TileMap3D*>(EditorStatus::Rejected, RuleId("editor.hd2d.tilemap"),
                                                      "HD2D tilemap publication requires tilemap preset and module");
    std::unique_ptr<hd2d::TileMap3D> candidate;
    try {
        candidate.reset(module->newTileMap3D());
        if (!candidate)
            return eve::editing::failed<hd2d::TileMap3D*>(EditorStatus::Failed, RuleId("editor.hd2d.tilemap-create"),
                                                          "HD2D failed to create TileMap3D");
        const auto& v = document.value();
        candidate->setSideDepth(v.sideDepth);
        candidate->setHeightScale(v.heightScale);
        candidate->setWallUV(v.wallUv[0], v.wallUv[1], v.wallUv[2], v.wallUv[3]);
        candidate->setTint(v.tint[0], v.tint[1], v.tint[2], v.tint[3]);
    } catch (const std::exception& e) {
        return eve::editing::failed<hd2d::TileMap3D*>(EditorStatus::Failed, RuleId("editor.hd2d.tilemap-build"),
                                                      e.what());
    }
    if (!live_) live_ = std::make_unique<Live>();
    live_->tilemap = std::move(candidate);
    live_->sprite.reset();
    revision_ = document.revision();
    return eve::editing::applied<hd2d::TileMap3D*>(live_->tilemap.get());
#else
    return eve::editing::failed<hd2d::TileMap3D*>(EditorStatus::Unsupported, RuleId("editor.hd2d.provider"),
                                                  "HD2D tilemap publication requires the Hd2D provider");
#endif
}
}  // namespace eve::hd2d_editing
