#include "map/tilelayer_target/TileLayerTargetModule.h"

#include "common/Exception.h"
#include "common/SquirrelOwnership.h"
#include "editor/EditorSession.h"
#include "map/editing/TileLayerTarget.h"

#include <simplesquirrel/simplesquirrel.hpp>

#include <cstdint>
#include <functional>
#include <utility>

namespace eve::tilelayer_target {
namespace {

struct ScriptTileLayerTarget {
    explicit ScriptTileLayerTarget(std::unique_ptr<map_editing::TileLayerTarget> target) : value(std::move(target)) {}

    std::shared_ptr<map_editing::TileLayerTarget> value;
};

}  // namespace

Module_IMPL(TileLayerTargetModule, new TileLayerTargetModule());

std::unique_ptr<map_editing::TileLayerTarget> TileLayerTargetModule::newTarget(std::string     id,
                                                                               map::TileLayer* layer) const {
    return map_editing::createTileLayerTarget(std::move(id), layer);
}

void TileLayerTargetModule::bind(editor::EditorSession* session, map_editing::TileLayerTarget* target) const {
    if (session) session->bindTarget(target);
}

void TileLayerTargetModule::expose(ssq::Table& table) {
    auto target = table.addClass<ScriptTileLayerTarget>(
        "TileLayerTarget", std::function<ScriptTileLayerTarget*()>([]() -> ScriptTileLayerTarget* {
            throw Exception("Use TileLayerTargetModule.create");
        }),
        true);
    target.addFunc("getTargetId", [](ScriptTileLayerTarget* self) { return self->value->targetId().value(); });
    target.addFunc("getRevision",
                   [](ScriptTileLayerTarget* self) { return static_cast<int64_t>(self->value->revision()); });
    target.addFunc("getWidth", [](ScriptTileLayerTarget* self) { return self->value->width(); });
    target.addFunc("getHeight", [](ScriptTileLayerTarget* self) { return self->value->height(); });
    target.addFunc("readInt", [](ScriptTileLayerTarget* self, int x, int y) { return self->value->readInt(x, y); });
    target.addFunc("writeInt", [](ScriptTileLayerTarget* self, int x, int y, int value) {
        return self->value->writeInt(x, y, value);
    });
    target.addFunc("clearDirtyRegion", [](ScriptTileLayerTarget* self) { self->value->clearDirtyRegion(); });

    auto module = table.addClass(name, TileLayerTargetModule::create, false);
    expose(module);
}

void TileLayerTargetModule::expose(ssq::Class& cls) {
    const auto vm = cls.getHandle();
    cls.addFunc("create", [vm](TileLayerTargetModule* self, const std::string& id, map::TileLayer* layer) {
        auto owned =
            script::makeOwnedSquirrelInstance(vm, std::make_unique<ScriptTileLayerTarget>(self->newTarget(id, layer)));
        if (!owned.ok()) throw Exception("Could not create tile layer target instance");
        return std::move(owned).takeValue();
    });
    cls.addFunc("bind", [](TileLayerTargetModule*, editor::EditorSession* session, ScriptTileLayerTarget* target) {
        if (!session) return;
        auto bound = session->bindOwnedTarget(target ? target->value : nullptr);
        if (!bound.ok()) throw Exception("Could not bind tile layer target");
    });
}

}  // namespace eve::tilelayer_target
