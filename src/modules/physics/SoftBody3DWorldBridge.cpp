#include "physics/softbody/SoftBody3D.h"

#include "physics/Body3D.h"
#include "physics/World3D.h"

#include <memory>
#include <utility>

namespace eve::physics {

namespace {

class World3DSoftBodyAdapter final : public softbody::ISoftBodyCollisionWorld {
public:
    explicit World3DSoftBodyAdapter(World3D& world) : world_(&world), lifetime_(world.lifetimeToken()) {}

    [[nodiscard]] World3D* liveWorld() const noexcept { return lifetime_.expired() ? nullptr : world_; }

    [[nodiscard]] bool softBodyCollisionAvailable() const noexcept override {
        const auto* world = liveWorld();
        return world && world->isValid();
    }

    [[nodiscard]] softbody::SoftBodyContactState probeSoftBodyParticle(
        float x, float y, float z, float radius, softbody::SoftBodyContact& contact) const override {
        contact   = {};
        lastBody_   = PhysicsBodyHandle::invalid();
        auto* world = liveWorld();
        if (!world) return softbody::SoftBodyContactState::None;

        ClothContact3D rigidContact;
        if (!world->pointProbe(x, y, z, radius, &rigidContact) || !rigidContact.hit || !rigidContact.body ||
            !rigidContact.body->isValid())
            return softbody::SoftBodyContactState::None;

        lastBody_           = rigidContact.body->runtimeHandle();
        contact.hit         = true;
        contact.nx          = rigidContact.nx;
        contact.ny          = rigidContact.ny;
        contact.nz          = rigidContact.nz;
        contact.depth       = rigidContact.depth;
        contact.bodyId      = rigidContact.body->getId();
        contact.dynamicBody = rigidContact.body->getType() == "dynamic";
        return softbody::SoftBodyContactState::Hit;
    }

    void applySoftBodyImpulse(int bodyId, float x, float y, float z) override {
        const auto handle = std::exchange(lastBody_, PhysicsBodyHandle::invalid());
        auto*      world  = liveWorld();
        auto*      body   = world ? world->findBody(handle) : nullptr;
        if (body && body->getId() == bodyId && body->getType() == "dynamic") body->applyLinearImpulse(x, y, z);
    }

private:
    World3D*                  world_;
    std::weak_ptr<const void> lifetime_;
    mutable PhysicsBodyHandle lastBody_ = PhysicsBodyHandle::invalid();
};

}  // namespace

// SoftBody3D is exported from the backends group (its module is physics_softbody)
// while these two members are defined here, in the physics module's World-layer
// bridge, because they take a World3D. MSVC therefore reports C4273 "inconsistent
// dll linkage" for the definitions below: this translation unit sees the class as
// dllimport and then defines a member of it. The split is deliberate (see
// docs/dev/superpowers/specs/2026-08-18-test-suite-optimization.md section 7.16)
// and no other link unit imports these two symbols, so the warning is scoped to
// them rather than disabled for the build.
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4273)
#endif

void SoftBody3D::setCollideWorld(World3D* world) {
    ownedCollisionWorld_ = world ? std::make_unique<World3DSoftBodyAdapter>(*world) : nullptr;
    collisionWorld_      = ownedCollisionWorld_.get();
}

World3D* SoftBody3D::getCollideWorld() const {
    const auto* adapter = static_cast<const World3DSoftBodyAdapter*>(ownedCollisionWorld_.get());
    return adapter ? adapter->liveWorld() : nullptr;
}

#ifdef _MSC_VER
#pragma warning(pop)
#endif

}  // namespace eve::physics
