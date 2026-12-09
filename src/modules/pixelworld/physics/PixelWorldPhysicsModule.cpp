#include "pixelworld/physics/PixelWorldPhysicsModule.h"

#include "common/SquirrelBinding.h"
#include "physics/Body.h"
#include "physics/World.h"
#include "pixelworld/physics/PixelWorldPhysics.h"

#include <simplesquirrel/simplesquirrel.hpp>

#include <cmath>
#include <functional>
#include <stdexcept>

namespace eve::pixelworld_physics {

namespace {

using physics::World;
using pixelworld::MaterialId;
using pixelworld::PixelRegion;
using pixelworld::PixelWorld;

Status missingFragmentWorlds() {
    return Status::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                             "fragment session requires live physics and pixel worlds", "world", {},
                                             "pixelworld_physics"));
}

class FragmentSession {
public:
    Result<int> detach(World& physics, PixelWorld& pixels, PixelRegion region, int supportY) {
        if (!matches(physics, pixels)) return wrongWorld();
        active_.reserve(32);
        const auto width  = std::int64_t(region.maxX) - region.minX + 1;
        const auto height = std::int64_t(region.maxY) - region.minY + 1;
        if (width < 1 || height < 1 || width > 128 || height > 128)
            return Result<int>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                          "fragment region sides must be between 1 and 128", "region",
                                                          {}, "pixelworld_physics"));
        auto extracted = pixels.extractUnsupportedFragments(region, supportY, 4);
        if (!extracted) return Result<int>::failure(extracted.status());
        auto fragments = std::move(extracted).takeValue();
        int  created   = 0;
        for (const auto& fragment : fragments) {
            if (active_.size() < 32 && cells_ + fragment.solidCellCount <= 4096) {
                auto body = PixelFragmentBody::create(physics, fragment);
                if (body.ok()) {
                    cells_ += fragment.solidCellCount;
                    active_.push_back(std::move(body).takeValue());
                    ++created;
                    continue;
                }
            }
            // No simulation or callbacks run between extraction and this rollback.
            pixels.rasterizeFragment(fragment, fragment.originX, fragment.originY)
                .expect("failed to restore a fragment to its original cells");
        }
        return Result<int>::success(created);
    }

    Result<int> settle(World& physics, PixelWorld& pixels) {
        if (!matches(physics, pixels)) return wrongWorld();
        int settled = 0;
        for (auto it = active_.begin(); it != active_.end();) {
            auto result = (*it)->settleIfSleeping(physics, pixels);
            if (!result) {
                if (result.status().code() != StatusCode::Conflict) return Result<int>::failure(result.status());
                ++it;
                continue;
            }
            if (result.value().disposition == FragmentSettleDisposition::Rasterized) {
                cells_ -= (*it)->fragment().solidCellCount;
                it = active_.erase(it);
                ++settled;
            } else {
                ++it;
            }
        }
        return Result<int>::success(settled);
    }

    Result<void> clear(World& physics) {
        while (!active_.empty()) {
            auto released = active_.back()->releasePhysics(physics);
            if (!released) return released;
            cells_ -= active_.back()->fragment().solidCellCount;
            active_.pop_back();
        }
        return Result<void>::success();
    }

    ssq::Array renderCells(HSQUIRRELVM vm, World& physics) const {
        ssq::Array cells(vm);
        for (const auto& entry : active_) {
            const auto resolved = entry->physicsLink().resolve(physics);
            if (!resolved) continue;
            const auto* body     = resolved.value();
            const auto& fragment = entry->fragment();
            const float centerX = body->getX(), centerY = body->getY();
            const float cosine = std::cos(body->getAngle());
            const float sine   = std::sin(body->getAngle());
            for (int y = 0; y < fragment.height; ++y)
                for (int x = 0; x < fragment.width; ++x) {
                    const auto material = fragment.cells[std::size_t(y) * fragment.width + x].material;
                    if (material == MaterialId::Air) continue;
                    const float dx = float(x) + 0.5f - float(fragment.width) * 0.5f;
                    const float dy = float(y) + 0.5f - float(fragment.height) * 0.5f;
                    cells.push(centerX + dx * cosine - dy * sine);
                    cells.push(centerY + dx * sine + dy * cosine);
                    cells.push(int(material));
                }
        }
        return cells;
    }

private:
    bool matches(const World& physics, const PixelWorld& pixels) const noexcept {
        return active_.empty() || (active_.front()->physicsLink().world == physics.runtimeHandle() &&
                                   active_.front()->fragment().source == pixels.worldLink());
    }

    static Result<int> wrongWorld() {
        return Result<int>::failure(Diagnostic::error(DiagnosticCode::StaleHandle,
                                                      "active fragments belong to another physics world or pixel epoch",
                                                      "world", {}, "pixelworld_physics"));
    }

    std::vector<std::unique_ptr<PixelFragmentBody>> active_;
    std::uint32_t                                   cells_ = 0;
};

}  // namespace

Module_IMPL(PixelWorldPhysics, new PixelWorldPhysics());

PixelTerrainCollisionCache* PixelWorldPhysics::newTerrainCache() {
    return new PixelTerrainCollisionCache();
}

void PixelWorldPhysics::expose(ssq::Table& table) {
    auto module = table.addClass(name, PixelWorldPhysics::create, false);
    expose(module);

    const auto vm        = table.getHandle();
    auto       fragments = table.addClass<FragmentSession>(
        "PixelFragmentSession", std::function<FragmentSession*()>([] { return new FragmentSession(); }), true);
    const auto count = [](int value) { return Value(std::int64_t(value)); };
    fragments.addFunc("detach", [vm, count](FragmentSession* self, World* physics, PixelWorld* pixels, int minX,
                                            int minY, int maxX, int maxY, int supportY) {
        if (!physics || !pixels) return script::projectStatusResult(vm, missingFragmentWorlds());
        return script::projectResult(vm, self->detach(*physics, *pixels, {minX, minY, maxX, maxY}, supportY), count);
    });
    fragments.addFunc("settle", [vm, count](FragmentSession* self, World* physics, PixelWorld* pixels) {
        if (!physics || !pixels) return script::projectStatusResult(vm, missingFragmentWorlds());
        return script::projectResult(vm, self->settle(*physics, *pixels), count);
    });
    fragments.addFunc("clear", [vm](FragmentSession* self, World* physics) {
        if (!physics) return script::projectStatusResult(vm, missingFragmentWorlds());
        return script::projectResult(vm, self->clear(*physics));
    });
    fragments.addFunc("renderCells", [vm](FragmentSession* self, World* physics) {
        if (!physics) throw std::runtime_error("renderCells requires a live physics world");
        return self->renderCells(vm, *physics);
    });

    auto cache = table.addClass<PixelTerrainCollisionCache>(
        "PixelTerrainCollisionCache",
        std::function<PixelTerrainCollisionCache*()>([]() -> PixelTerrainCollisionCache* { return nullptr; }), true);
    cache.addFunc("sync", [](PixelTerrainCollisionCache* self, eve::physics::World* physics,
                             eve::pixelworld::PixelWorld* pixels, int maximumFixtures) {
        if (!self || !physics || !pixels) throw std::runtime_error("terrain sync requires cache and live worlds");
        if (maximumFixtures <= 0) throw std::runtime_error("maximumFixtures must be positive");
        auto result = self->sync(*physics, *pixels, static_cast<std::uint32_t>(maximumFixtures));
        if (!result) throw std::runtime_error(result.status().describe());
        return int(result.value().fixturesCreated);
    });
    cache.addFunc("clear", [](PixelTerrainCollisionCache* self, eve::physics::World* physics) {
        if (!self || !physics) throw std::runtime_error("terrain clear requires cache and live physics world");
        auto result = self->clearPhysics(*physics);
        if (!result) throw std::runtime_error(result.status().describe());
    });
    cache.addFunc("getSourceRevision", [](PixelTerrainCollisionCache* self) {
        return std::int64_t(self ? self->sourceRevision() : 0);
    });
    cache.addFunc("getBodyCount", [](PixelTerrainCollisionCache* self) {
        return int(self ? self->bodyCount() : 0);
    });
}

void PixelWorldPhysics::expose(ssq::Class& cls) {
    cls.addFunc("newTerrainCache", &PixelWorldPhysics::newTerrainCache);
}

}  // namespace eve::pixelworld_physics
