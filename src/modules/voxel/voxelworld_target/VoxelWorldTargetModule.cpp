#include "voxel/voxelworld_target/VoxelWorldTargetModule.h"

#include "common/Exception.h"
#include "common/SquirrelOwnership.h"
#include "editor/EditorSession.h"
#include "voxel/editing/VoxelWorldTarget.h"

#include <simplesquirrel/simplesquirrel.hpp>

#include <cstdint>
#include <functional>
#include <utility>

namespace eve::voxelworld_target {
namespace {

struct ScriptVoxelWorldTarget {
    explicit ScriptVoxelWorldTarget(std::unique_ptr<voxel_editing::VoxelWorldTarget> target)
        : value(std::move(target)) {}

    std::shared_ptr<voxel_editing::VoxelWorldTarget> value;
};

}  // namespace

Module_IMPL(VoxelWorldTargetModule, new VoxelWorldTargetModule());

std::unique_ptr<voxel_editing::VoxelWorldTarget> VoxelWorldTargetModule::newTarget(
    std::string id, voxel::VoxelWorld* world) const {
    return voxel_editing::createVoxelWorldTarget(std::move(id), world);
}

void VoxelWorldTargetModule::bind(editor::EditorSession* session,
                                  voxel_editing::VoxelWorldTarget* target) const {
    if (session) session->bindTarget(target);
}

void VoxelWorldTargetModule::expose(ssq::Table& table) {
    auto target = table.addClass<ScriptVoxelWorldTarget>(
        "VoxelWorldTarget", std::function<ScriptVoxelWorldTarget*()>([]() -> ScriptVoxelWorldTarget* {
            throw Exception("Use VoxelWorldTargetModule.create");
        }),
        true);
    target.addFunc("getTargetId", [](ScriptVoxelWorldTarget* self) { return self->value->targetId().value(); });
    target.addFunc("getRevision",
                   [](ScriptVoxelWorldTarget* self) { return static_cast<int64_t>(self->value->revision()); });
    target.addFunc("readInt3",
                   [](ScriptVoxelWorldTarget* self, int x, int y, int z) { return self->value->readInt3(x, y, z); });
    target.addFunc("writeInt3", [](ScriptVoxelWorldTarget* self, int x, int y, int z, int value) {
        return self->value->writeInt3(x, y, z, value) == editing::FieldWriteStatus::Applied;
    });
    target.addFunc("clearDirtyVolume", [](ScriptVoxelWorldTarget* self) { self->value->clearDirtyVolume(); });
    target.addFunc("getDirtyMinX", [](ScriptVoxelWorldTarget* self) { return self->value->dirtyVolume().minX; });
    target.addFunc("getDirtyMinY", [](ScriptVoxelWorldTarget* self) { return self->value->dirtyVolume().minY; });
    target.addFunc("getDirtyMinZ", [](ScriptVoxelWorldTarget* self) { return self->value->dirtyVolume().minZ; });
    target.addFunc("getDirtyMaxX", [](ScriptVoxelWorldTarget* self) { return self->value->dirtyVolume().maxX; });
    target.addFunc("getDirtyMaxY", [](ScriptVoxelWorldTarget* self) { return self->value->dirtyVolume().maxY; });
    target.addFunc("getDirtyMaxZ", [](ScriptVoxelWorldTarget* self) { return self->value->dirtyVolume().maxZ; });

    auto module = table.addClass(name, VoxelWorldTargetModule::create, false);
    expose(module);
}

void VoxelWorldTargetModule::expose(ssq::Class& cls) {
    const auto vm = cls.getHandle();
    cls.addFunc("create", [vm](VoxelWorldTargetModule* self, const std::string& id, voxel::VoxelWorld* world) {
        auto owned =
            script::makeOwnedSquirrelInstance(vm, std::make_unique<ScriptVoxelWorldTarget>(self->newTarget(id, world)));
        if (!owned.ok()) throw Exception("Could not create voxel world target instance");
        return std::move(owned).takeValue();
    });
    cls.addFunc("bind", [](VoxelWorldTargetModule*, editor::EditorSession* session, ScriptVoxelWorldTarget* target) {
        if (!session) return;
        auto bound = session->bindOwnedTarget(target ? target->value : nullptr);
        if (!bound.ok()) throw Exception("Could not bind voxel world target");
    });
}

}  // namespace eve::voxelworld_target
