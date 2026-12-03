#include "pixelworld/PixelWorldModule.h"

#include "common/SquirrelBinding.h"
#include "common/SquirrelOwnership.h"
#include "pixelworld/PixelMaterialCatalogCodec.h"

#include <simplesquirrel/simplesquirrel.hpp>

#include <algorithm>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <string>
#include <utility>

namespace eve::pixelworld {

void registerPixelWorldAutomation();
void unregisterPixelWorldAutomation();

Module_IMPL(PixelWorldModule, new PixelWorldModule());

PixelWorldModule::PixelWorldModule() { registerPixelWorldAutomation(); }
PixelWorldModule::~PixelWorldModule() { unregisterPixelWorldAutomation(); }

PixelWorld* PixelWorldModule::newWorld(std::uint64_t seed) { return new PixelWorld(seed); }

void PixelWorldModule::expose(ssq::Table& table) {
    auto module = table.addClass(name, PixelWorldModule::create, false);
    expose(module);

    auto world = table.addClass<PixelWorld>(
        "PixelWorld", std::function<PixelWorld*()>([]() -> PixelWorld* { return nullptr; }), true);
    world.addFunc("getMaterial", [](PixelWorld* self, int x, int y) { return self->getMaterial(x, y); });
    world.addFunc("getMaterialNameAt", &PixelWorld::materialNameAt);
    world.addFunc("getTemperature",
                  [](PixelWorld* self, int x, int y) { return int(self->getCell(x, y).temperature); });
    world.addFunc("isSolidAt",
                  [](PixelWorld* self, int x, int y) { return self->isSolidMaterial(self->getCell(x, y).material); });
    world.addFunc("getMaterialColor", [](PixelWorld* self, int id) {
        const auto material =
            id < 0 || id > std::numeric_limits<std::uint16_t>::max() ? MaterialId::Air : MaterialId(id);
        return std::int64_t(self->materialDisplayRgba(material));
    });
    world.addFunc("applyTemperature", [vm = table.getHandle()](PixelWorld* self, int x, int y, int radius, int delta) {
        PixelEditCommand command{};
        command.kind             = PixelEditKind::HeatCircle;
        command.sequence         = self->lastEditSequence() + 1;
        command.centerX          = x;
        command.centerY          = y;
        command.radius           = radius;
        command.temperatureDelta = std::int16_t(std::clamp(delta, -32768, 32767));
        return eve::script::projectResult(vm, self->applyEdit(command), [](PixelEditReceipt receipt) {
            return eve::Value(std::int64_t(receipt.cellsHeated));
        });
    });
    world.addFunc("setMaterial", [](PixelWorld* self, int x, int y, const std::string& material) {
        self->setMaterial(x, y, material);
    });
    world.addFunc("paintCircle", [](PixelWorld* self, int x, int y, int radius, const std::string& material) {
        return int(self->paintCircle(x, y, radius, material));
    });
    world.addFunc("step", [](PixelWorld* self) {
        return int(self->step().cellsMoved);
    });
    world.addFunc("clear", [](PixelWorld* self) { self->clear(); });
    world.addFunc("getSeed", [](PixelWorld* self) { return std::int64_t(self->seed()); });
    world.addFunc("getRevision", [](PixelWorld* self) { return std::int64_t(self->revision()); });
    world.addFunc("getTick", [](PixelWorld* self) { return std::int64_t(self->tickValue()); });
    world.addFunc("getLastEditSequence", [](PixelWorld* self) {
        return std::int64_t(self->lastEditSequence());
    });
    world.addFunc("getChunkCount", [](PixelWorld* self) { return self->chunkCount(); });
    world.addFunc("getActiveChunkCount", [](PixelWorld* self) { return self->activeChunkCount(); });
    world.addFunc("getChangedChunkCountSince", [](PixelWorld* self, int revision) {
        return int(self->snapshotChangedChunks(revision < 0 ? 0U : std::uint64_t(revision)).size());
    });
    world.addFunc("explode", [](PixelWorld* self, int x, int y, int radius, int strength, int heat) {
        return int(self->explode(x, y, radius, strength,
                                 std::int16_t(std::clamp(heat, -32768, 32767))).cellsRemoved);
    });
}

void PixelWorldModule::expose(ssq::Class& cls) {
    cls.addFunc("newWorld", [](PixelWorldModule* self, int seed) {
        return self->newWorld(std::uint64_t(std::uint32_t(seed)));
    });
    cls.addFunc("newWorldFromCatalog", [vm = cls.getHandle()](PixelWorldModule*, int seed, const std::string& json) {
        auto catalog = decodeMaterialCatalogJson(json);
        if (!catalog) return eve::script::projectStatusResult(vm, catalog.status());
        auto pixels = std::make_unique<PixelWorld>(std::uint64_t(std::uint32_t(seed)), std::move(catalog).takeValue());
        auto instance = eve::script::makeOwnedSquirrelInstance(vm, std::move(pixels));
        if (!instance) return eve::script::projectStatusResult(vm, instance.status());
        return eve::script::projectStatusResult(vm, eve::Status::success(), std::move(instance).takeValue());
    });
}

}  // namespace eve::pixelworld
