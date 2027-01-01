#include "procgen/physics/ProcgenPhysics.h"

#include "common/Exception.h"
#include "common/SquirrelBinding.h"
#include "common/SquirrelOwnership.h"
#include "physics/Body3D.h"
#include "physics/PhysicsLink.h"
#include "physics/World3D.h"
#include "procgen/GtsTerrainLod.h"
#include "procgen/physics/GtsTerrainColliderRuntime.h"

#include <functional>
#include <memory>
#include <simplesquirrel/simplesquirrel.hpp>

namespace eve::procgen_physics {
namespace {

struct GtsColliderBodyRef {
    physics::PhysicsLink link;

    const physics::Body3D* resolve() const {
        auto* world = physics::World3D::findWorld(link.world);
        if (!world) return nullptr;
        auto body = link.resolve(*world);
        return body ? body.value() : nullptr;
    }

    const physics::Body3D& requireLive() const {
        const auto* body = resolve();
        if (!body) throw Exception("GTS terrain collider body is stale");
        return *body;
    }
};

}  // namespace

Module_IMPL(ProcgenPhysics,new ProcgenPhysics());
GtsTerrainColliderRuntime* ProcgenPhysics::newGtsTerrainColliderRuntime(){return new GtsTerrainColliderRuntime();}
void ProcgenPhysics::expose(ssq::Table& table){
    auto module=table.addClass(name,ProcgenPhysics::create,false); expose(module);
    auto bodyRef = table.addClass<GtsColliderBodyRef>("GtsColliderBodyRef",
                                                                            std::function<GtsColliderBodyRef*()>([]() -> GtsColliderBodyRef* {
                                                          throw Exception("Use GtsTerrainColliderRuntime.getBody");
                                                      }),
                                                                            true);
    bodyRef.addFunc("isValid", [](GtsColliderBodyRef* self) { return self->resolve() != nullptr; });
    bodyRef.addFunc("getId", [](GtsColliderBodyRef* self) { return self->requireLive().getId(); });
    bodyRef.addFunc("getX", [](GtsColliderBodyRef* self) { return self->requireLive().getX(); });
    bodyRef.addFunc("getY", [](GtsColliderBodyRef* self) { return self->requireLive().getY(); });
    bodyRef.addFunc("getZ", [](GtsColliderBodyRef* self) { return self->requireLive().getZ(); });
    auto runtime=table.addClass<GtsTerrainColliderRuntime>("GtsTerrainColliderRuntime",
        std::function<GtsTerrainColliderRuntime*()>([](){return new GtsTerrainColliderRuntime();}),true);
    runtime.addFunc("replace",[vm=table.getHandle()](GtsTerrainColliderRuntime* self,const procgen::GtsTerrainLodSet* lods,
        physics::World3D* world,int level,float x,float y,float z){
        auto result=(!self||!lods||!world)
            ? Result<std::uint64_t>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,"GTS collider replace requires runtime, LOD set and world","procgen.physics.gtsTerrainCollider"))
            : self->replace(*lods,*world,level,x,y,z);
        return eve::script::projectResult(vm,std::move(result),[](std::uint64_t value){return Value(static_cast<std::int64_t>(value));});});
    runtime.addFunc("clear",[vm=table.getHandle()](GtsTerrainColliderRuntime* self){
        auto result=self?self->clear():Result<int>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,"GTS collider runtime is null","procgen.physics.gtsTerrainCollider"));
        return eve::script::projectResult(vm,std::move(result),[](int value){return Value(static_cast<std::int64_t>(value));});});
    runtime.addFunc("getBody", [vm = table.getHandle()](GtsTerrainColliderRuntime* self, int tileIndex) {
        const auto* body = self ? self->getBody(tileIndex) : nullptr;
        if (!body) return ssq::Object(vm);
        auto link = physics::PhysicsLink::fromBody(*body);
        if (!link) throw Exception("%s", link.status().describe().c_str());
        auto observation = std::make_unique<GtsColliderBodyRef>(GtsColliderBodyRef{link.value()});
        auto projected   = eve::script::makeOwnedSquirrelInstance(vm, std::move(observation));
        if (!projected) throw Exception("%s", projected.status().describe().c_str());
        return std::move(projected).takeValue();
    });
    runtime.addFunc("getTileCount",&GtsTerrainColliderRuntime::getTileCount);
    runtime.addFunc("getRevision",&GtsTerrainColliderRuntime::getRevision);
}
void ProcgenPhysics::expose(ssq::Class& cls) {
    cls.addFunc("newGtsTerrainColliderRuntime", [vm = cls.getHandle()](ProcgenPhysics* self) {
        if (!self) throw Exception("ProcgenPhysics is unavailable");
        auto runtime = std::unique_ptr<GtsTerrainColliderRuntime>(self->newGtsTerrainColliderRuntime());
        auto owned   = script::makeOwnedSquirrelInstance(vm, std::move(runtime));
        if (!owned) throw Exception("Could not create GTS terrain collider: %s", owned.status().describe().c_str());
        return std::move(owned).takeValue();
    });
}
}  // namespace eve::procgen_physics
