#include "map/level/editor/LevelEditorModule.h"

#include "common/SquirrelOwnership.h"
#include "editor/EditorSession.h"
#include "map/level/editing/Brush.h"
#include "map/level/editing/EditorHistory.h"
#include "map/level/editing/FieldTargets.h"
#include "map/level/editing/TileBuffer.h"
#include "map/level/editor/LevelEditorScriptObjects.h"

#include <simplesquirrel/simplesquirrel.hpp>

#include <cstdint>
#include <functional>
#include <stdexcept>
#include <utility>

namespace eve::level_editor {
namespace {
using detail::ScriptTileBuffer;
using detail::ScriptTileTarget;

template <class Wrapper, class T, class R, class... Args>
auto sharedMethod(R (T::*method)(Args...)) {
    return [method](Wrapper* self, Args... args) -> R {
        return (self->value.get()->*method)(std::forward<Args>(args)...);
    };
}

template <class Wrapper, class T, class R, class... Args>
auto sharedMethod(R (T::*method)(Args...) const) {
    return [method](Wrapper* self, Args... args) -> R {
        return (self->value.get()->*method)(std::forward<Args>(args)...);
    };
}

template <class T, class R, class... Args>
auto bufferMethod(R (T::*method)(level_editing::TileBuffer*, Args...)) {
    return [method](T* self, ScriptTileBuffer* buffer, Args... args) -> R {
        return (self->*method)(buffer ? buffer->value.get() : nullptr, std::forward<Args>(args)...);
    };
}

template <class T>
ssq::Object ownInstance(HSQUIRRELVM vm, std::unique_ptr<T> instance) {
    auto owned = script::makeOwnedSquirrelInstance(vm, std::move(instance));
    if (!owned.ok()) throw std::runtime_error("Could not create owned level editor instance");
    return std::move(owned).takeValue();
}
}  // namespace


Module_IMPL(LevelEditorModule, new LevelEditorModule());

std::unique_ptr<level_editing::TileBuffer> LevelEditorModule::newTileBuffer(int width, int height) const {
    return std::make_unique<level_editing::TileBuffer>(width, height);
}

std::unique_ptr<level_editing::Brush> LevelEditorModule::newBrush() const {
    return std::make_unique<level_editing::Brush>();
}

std::unique_ptr<level_editing::EditorHistory> LevelEditorModule::newHistory() const {
    return std::make_unique<level_editing::EditorHistory>();
}

std::unique_ptr<level_editing::TileBufferTarget> LevelEditorModule::newTarget(std::string                id,
                                                                              level_editing::TileBuffer* buffer) const {
    return std::make_unique<level_editing::TileBufferTarget>(std::move(id), buffer);
}

void LevelEditorModule::bind(editor::EditorSession* session, level_editing::TileBufferTarget* target) const {
    if (session) session->bindTarget(target);
}

void LevelEditorModule::expose(ssq::Table& table) {
    auto buffer =
        table.addClass<ScriptTileBuffer>("TileBuffer", std::function<ScriptTileBuffer*()>([]() -> ScriptTileBuffer* {
                                             throw std::runtime_error("Use LevelEditorModule.newTileBuffer");
                                         }),
                                         true);
    buffer.addFunc("getWidth", sharedMethod<ScriptTileBuffer>(&level_editing::TileBuffer::getWidth));
    buffer.addFunc("getHeight", sharedMethod<ScriptTileBuffer>(&level_editing::TileBuffer::getHeight));
    buffer.addFunc("resize", sharedMethod<ScriptTileBuffer>(&level_editing::TileBuffer::resize));
    buffer.addFunc("clear", sharedMethod<ScriptTileBuffer>(&level_editing::TileBuffer::clear));
    buffer.addFunc("fill", sharedMethod<ScriptTileBuffer>(&level_editing::TileBuffer::fill));
    buffer.addFunc("setGid", sharedMethod<ScriptTileBuffer>(&level_editing::TileBuffer::setGid));
    buffer.addFunc("getGid", sharedMethod<ScriptTileBuffer>(&level_editing::TileBuffer::getGid));
    buffer.addFunc("inBounds", sharedMethod<ScriptTileBuffer>(&level_editing::TileBuffer::containsCell));

    auto brush = table.addClass<level_editing::Brush>(
        "Brush", std::function<level_editing::Brush*()>([]() -> level_editing::Brush* {
            throw std::runtime_error("Use LevelEditorModule.newBrush");
        }),
        true);
    brush.addFunc("setTool", &level_editing::Brush::setTool);
    brush.addFunc("getTool", &level_editing::Brush::getTool);
    brush.addFunc("setSize", &level_editing::Brush::setSize);
    brush.addFunc("getSize", &level_editing::Brush::getSize);
    brush.addFunc("setShape", &level_editing::Brush::setShape);
    brush.addFunc("getShape", &level_editing::Brush::getShape);
    brush.addFunc("setTile", &level_editing::Brush::setTile);
    brush.addFunc("getTile", &level_editing::Brush::getTile);
    brush.addFunc("setEraseTile", &level_editing::Brush::setEraseTile);
    brush.addFunc("getEraseTile", &level_editing::Brush::getEraseTile);
    brush.addFunc("setStampSize", &level_editing::Brush::setStampSize);
    brush.addFunc("getStampWidth", &level_editing::Brush::getStampWidth);
    brush.addFunc("getStampHeight", &level_editing::Brush::getStampHeight);
    brush.addFunc("setStampTile", &level_editing::Brush::setStampTile);
    brush.addFunc("getStampTile", &level_editing::Brush::getStampTile);
    brush.addFunc("clearStamp", &level_editing::Brush::clearStamp);
    brush.addFunc("paintAt", bufferMethod(&level_editing::Brush::paintAt));
    brush.addFunc("eraseAt", bufferMethod(&level_editing::Brush::eraseAt));
    brush.addFunc("floodFill", bufferMethod(&level_editing::Brush::floodFill));
    brush.addFunc("paintLine", bufferMethod(&level_editing::Brush::paintLine));
    brush.addFunc("paintRect", bufferMethod(&level_editing::Brush::paintRect));
    brush.addFunc("previewAt", bufferMethod(&level_editing::Brush::previewAt));
    brush.addFunc("previewLine", bufferMethod(&level_editing::Brush::previewLine));
    brush.addFunc("previewRect", bufferMethod(&level_editing::Brush::previewRect));
    brush.addFunc("getPreviewCount", &level_editing::Brush::getPreviewCount);
    brush.addFunc("getPreviewX", &level_editing::Brush::getPreviewX);
    brush.addFunc("getPreviewY", &level_editing::Brush::getPreviewY);
    brush.addFunc("getPreviewGid", &level_editing::Brush::getPreviewGid);
    brush.addFunc("getChangeCount", &level_editing::Brush::getChangeCount);
    brush.addFunc("getChangeX", &level_editing::Brush::getChangeX);
    brush.addFunc("getChangeY", &level_editing::Brush::getChangeY);
    brush.addFunc("getChangeOldGid", &level_editing::Brush::getChangeOldGid);
    brush.addFunc("getChangeNewGid", &level_editing::Brush::getChangeNewGid);

    auto history = table.addClass<level_editing::EditorHistory>(
        "EditorHistory", std::function<level_editing::EditorHistory*()>([]() -> level_editing::EditorHistory* {
            throw std::runtime_error("Use LevelEditorModule.newHistory");
        }),
        true);
    history.addFunc("clear", &level_editing::EditorHistory::clear);
    history.addFunc("push", &level_editing::EditorHistory::push);
    history.addFunc("beginGroup", &level_editing::EditorHistory::beginGroup);
    history.addFunc("recordTile", &level_editing::EditorHistory::recordTile);
    history.addFunc("endGroup", &level_editing::EditorHistory::endGroup);
    history.addFunc("isGrouping", &level_editing::EditorHistory::isGrouping);
    history.addFunc("canUndo", &level_editing::EditorHistory::canUndo);
    history.addFunc("canRedo", &level_editing::EditorHistory::canRedo);
    history.addFunc("getUndoCount", &level_editing::EditorHistory::getUndoCount);
    history.addFunc("getRedoCount", &level_editing::EditorHistory::getRedoCount);
    history.addFunc("undo", &level_editing::EditorHistory::undo);
    history.addFunc("redo", &level_editing::EditorHistory::redo);
    history.addFunc("applyLastToBuffer", bufferMethod(&level_editing::EditorHistory::applyLastToBuffer));
    history.addFunc("getLastActionName", &level_editing::EditorHistory::getLastActionName);
    history.addFunc("getLastActionKind", &level_editing::EditorHistory::getLastActionKind);
    history.addFunc("getLastPayload", &level_editing::EditorHistory::getLastPayload);
    history.addFunc("getLastTileCount", &level_editing::EditorHistory::getLastTileCount);
    history.addFunc("getLastTileX", &level_editing::EditorHistory::getLastTileX);
    history.addFunc("getLastTileY", &level_editing::EditorHistory::getLastTileY);
    history.addFunc("getLastTileOldGid", &level_editing::EditorHistory::getLastTileOldGid);
    history.addFunc("getLastTileNewGid", &level_editing::EditorHistory::getLastTileNewGid);

    auto target = table.addClass<ScriptTileTarget>("TileBufferTarget",
                                                   std::function<ScriptTileTarget*()>([]() -> ScriptTileTarget* {
                                                       throw std::runtime_error("Use LevelEditorModule.createTarget");
                                                   }),
                                                   true);
    target.addFunc("getTargetId", [](ScriptTileTarget* self) { return self->value->targetId().value(); });
    target.addFunc("getRevision",
                   [](ScriptTileTarget* self) { return static_cast<std::int64_t>(self->value->revision()); });
    target.addFunc("getWidth", sharedMethod<ScriptTileTarget>(&level_editing::TileBufferTarget::width));
    target.addFunc("getHeight", sharedMethod<ScriptTileTarget>(&level_editing::TileBufferTarget::height));
    target.addFunc("readInt", sharedMethod<ScriptTileTarget>(&level_editing::TileBufferTarget::readInt));
    target.addFunc("writeInt", sharedMethod<ScriptTileTarget>(&level_editing::TileBufferTarget::writeInt));
    target.addFunc("clearDirtyRegion",
                   sharedMethod<ScriptTileTarget>(&level_editing::TileBufferTarget::clearDirtyRegion));

    auto module = table.addClass(name, LevelEditorModule::create, false);
    expose(module);
}

void LevelEditorModule::expose(ssq::Class& cls) {
    const auto vm = cls.getHandle();
    cls.addFunc("newTileBuffer", [vm](LevelEditorModule* self, int width, int height) {
        auto buffer   = std::make_unique<ScriptTileBuffer>();
        buffer->value = self->newTileBuffer(width, height);
        return ownInstance(vm, std::move(buffer));
    });
    cls.addFunc("newBrush", [vm](LevelEditorModule* self) { return ownInstance(vm, self->newBrush()); });
    cls.addFunc("newHistory", [vm](LevelEditorModule* self) { return ownInstance(vm, self->newHistory()); });
    cls.addFunc("createTarget", [vm](LevelEditorModule*, const std::string& id, ScriptTileBuffer* buffer) {
        return ownInstance(vm, std::make_unique<ScriptTileTarget>(id, buffer ? buffer->value : nullptr));
    });
    cls.addFunc("bind", [](LevelEditorModule*, editor::EditorSession* session, ScriptTileTarget* target) {
        if (!session) return;
        auto bound = session->bindOwnedTarget(target ? target->value : nullptr);
        if (!bound.ok()) throw std::runtime_error("Cannot bind level target: previous preview rollback failed");
    });
}

}  // namespace eve::level_editor
