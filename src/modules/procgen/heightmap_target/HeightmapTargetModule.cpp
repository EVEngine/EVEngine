#include "procgen/heightmap_target/HeightmapTargetModule.h"

#include "common/Exception.h"
#include "common/SquirrelBinding.h"
#include "common/SquirrelOwnership.h"
#include "editor/EditorSession.h"
#include "editor/EditorValueJson.h"
#include "graphics/Graphics.h"
#include "graphics/Mesh.h"
#include "procgen/editing/HeightmapBrush.h"
#include "procgen/editing/HeightmapTarget.h"
#include "procgen/graphics_editing/HeightmapMesh.h"
#include "procgen/heightmap_target/TerrainDocumentCodec.h"

#include <simplesquirrel/simplesquirrel.hpp>

#include <cstdint>
#include <exception>
#include <functional>
#include <utility>

namespace eve::heightmap_target {
namespace {

struct ScriptHeightmapTarget {
    explicit ScriptHeightmapTarget(std::unique_ptr<procgen_editing::HeightmapTarget> target)
        : value(std::move(target)) {}

    std::shared_ptr<procgen_editing::HeightmapTarget> value;
};

Diagnostic invalidArgument(std::string message) {
    return Diagnostic::error(DiagnosticCode::InvalidArgument, std::move(message), {}, {}, "heightmap-target");
}

template <class T>
T* scriptInstance(const ssq::Object& object) {
    if (object.getType() != ssq::Type::INSTANCE) return nullptr;
    const auto vm = object.getHandle();
    const struct StackRestore {
        HSQUIRRELVM vm;
        SQInteger   top;
        ~StackRestore() { sq_settop(vm, top); }
    } stack{vm, sq_gettop(vm)};
    sq_pushobject(vm, object.getRaw());
    // Supply the native tag even when this DLL did not register the class.
    const auto    tag      = reinterpret_cast<SQUserPointer>(script::detail::squirrelTypeHash<T*>());
    SQUserPointer instance = nullptr;
    if (SQ_FAILED(sq_getinstanceup(vm, -1, &instance, tag))) return nullptr;
    return static_cast<T*>(instance);
}

ssq::Table projectMesh(HSQUIRRELVM vm, Result<graphics::Mesh*> mesh) {
    auto projected = script::projectStatusResult(vm, mesh.status());
    if (mesh.ok()) {
        projected.set("value", mesh.value());
        script::markResultHasValue(projected);
        projected.set("ownership", std::string("graphics-owned"));
    }
    return projected;
}

}  // namespace

Module_IMPL(HeightmapTargetModule, new HeightmapTargetModule());

std::unique_ptr<procgen_editing::HeightmapTarget> HeightmapTargetModule::newTarget(
    std::string id, procgen::Heightmap* heightmap) const {
    return procgen_editing::createHeightmapTarget(std::move(id), heightmap);
}

Result<void> HeightmapTargetModule::bind(editor::EditorSession*            session,
                                         procgen_editing::HeightmapTarget* target) const {
    if (!session) return Result<void>::failure(invalidArgument("heightmap binding requires an editor session"));
    try {
        session->bindTarget(target);
    } catch (const std::exception& error) {
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::Failed, error.what(), {}, {}, "heightmap-target"));
    }
    return Result<void>::success();
}

Result<int> HeightmapTargetModule::applyBrush(procgen::Heightmap* heightmap, float centerX, float centerY, float radius,
                                              float strength) const {
    return procgen_editing::applyHeightmapBrush(heightmap, centerX, centerY, radius, strength);
}

Result<graphics::Mesh*> HeightmapTargetModule::newMesh(procgen::Heightmap* heightmap, float cellSize,
                                                       float heightScale) const {
    return procgen_graphics_editing::createHeightmapMesh(heightmap, cellSize, heightScale, false);
}

Result<void> HeightmapTargetModule::updateMesh(graphics::Mesh* mesh, graphics::Graphics* graphics,
                                               procgen::Heightmap* heightmap, float cellSize, float heightScale) const {
    return procgen_graphics_editing::updateHeightmapMesh(mesh, graphics, heightmap, cellSize, heightScale, false);
}

Result<graphics::Mesh*> HeightmapTargetModule::newSmoothMesh(procgen::Heightmap* heightmap, float cellSize,
                                                             float heightScale) const {
    return procgen_graphics_editing::createHeightmapMesh(heightmap, cellSize, heightScale, true);
}

Result<void> HeightmapTargetModule::updateSmoothMesh(graphics::Mesh* mesh, graphics::Graphics* graphics,
                                                     procgen::Heightmap* heightmap, float cellSize,
                                                     float heightScale) const {
    return procgen_graphics_editing::updateHeightmapMesh(mesh, graphics, heightmap, cellSize, heightScale, true);
}

Result<std::string> HeightmapTargetModule::encodeDocument(const procgen::Heightmap* heightmap, float spacingX,
                                                          float spacingZ) const {
    if (!heightmap)
        return Result<std::string>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                              "terrain document requires a heightmap", {}, {},
                                                              "heightmap-target.document"));
    auto encoded = encodeTerrainDocument(*heightmap, spacingX, spacingZ);
    if (!encoded) return Result<std::string>::failure(encoded.status());
    return Result<std::string>::success(editor::editorValueToJson(encoded.value()));
}

Result<TerrainDocumentSpacing> HeightmapTargetModule::decodeDocument(const std::string&  json,
                                                                     procgen::Heightmap* heightmap) const {
    if (!heightmap)
        return Result<TerrainDocumentSpacing>::failure(
            invalidArgument("terrain document requires a destination heightmap"));
    // The canonical encoder uses at most 32 bytes per float token with its separator.
    // The fixed header allowance covers field names, dimensions and spacing.
    constexpr std::uint64_t maxDocumentBytes = TerrainDocumentLimits{}.maximumSamples * 32U + 1024U;
    if (json.size() > maxDocumentBytes)
        return Result<TerrainDocumentSpacing>::failure(
            invalidArgument("terrain document exceeds its encoded byte budget"));
    auto parsed = editor::editorValueFromJson(json);
    if (!parsed) return Result<TerrainDocumentSpacing>::failure(parsed.status());
    auto decoded = decodeTerrainDocument(parsed.value());
    if (!decoded) return Result<TerrainDocumentSpacing>::failure(decoded.status());
    auto terrain = std::move(decoded).takeValue();
    *heightmap   = std::move(terrain.heightmap);
    return Result<TerrainDocumentSpacing>::success({terrain.spacingX, terrain.spacingZ});
}

void HeightmapTargetModule::expose(ssq::Table& table) {
    auto target = table.addClass<ScriptHeightmapTarget>(
        "HeightmapTarget", std::function<ScriptHeightmapTarget*()>([]() -> ScriptHeightmapTarget* {
            throw Exception("Use HeightmapTargetModule.create");
        }),
        true);
    target.addFunc("getTargetId", [](ScriptHeightmapTarget* self) { return self->value->targetId().value(); });
    target.addFunc("getRevision",
                   [](ScriptHeightmapTarget* self) { return static_cast<int64_t>(self->value->revision()); });
    target.addFunc("getWidth", [](ScriptHeightmapTarget* self) { return self->value->width(); });
    target.addFunc("getHeight", [](ScriptHeightmapTarget* self) { return self->value->height(); });
    target.addFunc("readScalar",
                   [](ScriptHeightmapTarget* self, int x, int y) { return self->value->readScalar(x, y); });
    target.addFunc("writeScalar", [](ScriptHeightmapTarget* self, int x, int y, float value) {
        return self->value->writeScalar(x, y, value);
    });
    target.addFunc("sampleScalar",
                   [](ScriptHeightmapTarget* self, float x, float y) { return self->value->sampleScalar(x, y); });
    target.addFunc("clearDirtyRegion", [](ScriptHeightmapTarget* self) { self->value->clearDirtyRegion(); });

    auto module = table.addClass(name, HeightmapTargetModule::create, false);
    expose(module);
}

void HeightmapTargetModule::expose(ssq::Class& cls) {
    const auto vm = cls.getHandle();
    cls.addFunc("create", [vm](HeightmapTargetModule* self, const std::string& id, procgen::Heightmap* heightmap) {
        auto owned = script::makeOwnedSquirrelInstance(
            vm, std::make_unique<ScriptHeightmapTarget>(self->newTarget(id, heightmap)));
        if (!owned.ok()) throw Exception("Could not create heightmap target instance");
        return std::move(owned).takeValue();
    });
    cls.addFunc(
        "bind",
        [vm](HeightmapTargetModule*, const ssq::Object& sessionObject, const ssq::Object& targetObject) -> ssq::Table {
            auto* session = scriptInstance<editor::EditorSession>(sessionObject);
            if (!session)
                return script::projectStatusResult(
                    vm, Status::failure(invalidArgument("heightmap binding requires an editor session")));
            if (targetObject.getType() == ssq::Type::NULLPTR)
                return script::projectResult(vm, session->bindOwnedTarget(nullptr));
            auto* target = scriptInstance<ScriptHeightmapTarget>(targetObject);
            if (!target)
                return script::projectStatusResult(
                    vm, Status::failure(invalidArgument("heightmap binding requires a heightmap target")));
            return script::projectResult(vm, session->bindOwnedTarget(target->value));
        });
    cls.addFunc("applyBrush", [vm](HeightmapTargetModule* self, procgen::Heightmap* heightmap, float x, float y,
                                   float radius, float strength) {
        return script::projectResult(vm, self->applyBrush(heightmap, x, y, radius, strength),
                                     [](int changed) { return Value(changed); });
    });
    cls.addFunc("newMesh",
                [vm](HeightmapTargetModule* self, procgen::Heightmap* heightmap, float cellSize, float heightScale)
                    -> ssq::Table { return projectMesh(vm, self->newMesh(heightmap, cellSize, heightScale)); });
    cls.addFunc("updateMesh",
                [vm](HeightmapTargetModule* self, graphics::Mesh* mesh, graphics::Graphics* graphics,
                     procgen::Heightmap* heightmap, float cellSize, float heightScale) -> ssq::Table {
                    return script::projectResult(vm,
                                                 self->updateMesh(mesh, graphics, heightmap, cellSize, heightScale));
                });
    cls.addFunc("newSmoothMesh",
                [vm](HeightmapTargetModule* self, procgen::Heightmap* heightmap, float cellSize, float heightScale)
                    -> ssq::Table { return projectMesh(vm, self->newSmoothMesh(heightmap, cellSize, heightScale)); });
    cls.addFunc("updateSmoothMesh",
                [vm](HeightmapTargetModule* self, graphics::Mesh* mesh, graphics::Graphics* graphics,
                     procgen::Heightmap* heightmap, float cellSize, float heightScale) -> ssq::Table {
                    return script::projectResult(
                        vm, self->updateSmoothMesh(mesh, graphics, heightmap, cellSize, heightScale));
                });
    cls.addFunc("encodeDocument", [vm = cls.getHandle()](HeightmapTargetModule* self, procgen::Heightmap* heightmap,
                                                         float spacingX, float spacingZ) {
        if (!self)
            return eve::script::projectResult(
                vm,
                Result<std::string>::failure(
                    Diagnostic::error(DiagnosticCode::InvalidArgument, "heightmap target module is unavailable")),
                [](std::string json) { return eve::Value(std::move(json)); });
        return eve::script::projectResult(vm, self->encodeDocument(heightmap, spacingX, spacingZ),
                                          [](std::string json) { return eve::Value(std::move(json)); });
    });
    cls.addFunc("decodeDocument", [vm = cls.getHandle()](HeightmapTargetModule* self, const std::string& json,
                                                         procgen::Heightmap* heightmap) {
        if (!self)
            return eve::script::projectResult(
                vm, Result<void>::failure(
                        Diagnostic::error(DiagnosticCode::InvalidArgument, "heightmap target module is unavailable")));
        return eve::script::projectResult(
            vm, self->decodeDocument(json, heightmap), [](TerrainDocumentSpacing spacing) {
                return Value::object({{"spacingX", spacing.spacingX}, {"spacingZ", spacing.spacingZ}});
            });
    });
}

}  // namespace eve::heightmap_target
