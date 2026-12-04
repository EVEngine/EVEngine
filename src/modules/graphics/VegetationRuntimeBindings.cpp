#include <functional>
#include <simplesquirrel/simplesquirrel.hpp>
#include "common/Exception.h"
#include "common/SquirrelBinding.h"
#include "common/SquirrelOwnership.h"
#include "graphics/Graphics.h"
#include "graphics/Material.h"
#include "graphics/Mesh.h"
#include "graphics/VegetationField.h"
#include "graphics/VegetationRuntime.h"
#include "graphics/VegetationScriptBindings.h"
#include "graphics/VegetationWind.h"

namespace eve::graphics {
namespace {
template <class T>
T& required(T* object) {
    if (!object) throw Exception("vegetation runtime requires a non-null typed object");
    return *object;
}
}  // namespace

void exposeVegetationRuntimeBindings(ssq::Table& table, ssq::Class& graphicsClass) {
    const auto vm = table.getHandle();
    table.addClass<VegetationInteractorHandle>(
        "VegetationInteractorHandle", std::function<VegetationInteractorHandle*()>([] { return nullptr; }), false);
    auto source = table.addClass("VegetationInteractor", ssq::Class::Ctor<VegetationInteractor()>());
    source.addVar("radius", &VegetationInteractor::radius);
    source.addVar("height", &VegetationInteractor::height);
    source.addVar("strength", &VegetationInteractor::strength);
    source.addVar("layers", &VegetationInteractor::layers);
    source.addFunc("setPosition",
                   [](VegetationInteractor* self, float x, float y, float z) { required(self).position = {x, y, z}; });
    source.addFunc("setVelocity",
                   [](VegetationInteractor* self, float x, float y, float z) { required(self).velocity = {x, y, z}; });
    auto runtime = table.addClass<VegetationRuntime>(
        "VegetationRuntime", std::function<VegetationRuntime*()>([] { return nullptr; }), false);
    graphicsClass.addFunc("newVegetationRuntime", [vm](Graphics*) {
        auto owned = script::makeOwnedSquirrelInstance(vm, std::make_unique<VegetationRuntime>());
        if (!owned.ok()) return script::projectStatusResult(vm, owned.status());
        return script::projectStatusResult(vm, Status::success(), std::move(owned).takeValue());
    });
    runtime.addFunc("setWind", [vm](VegetationRuntime* self, float x, float z, float strength) {
        return script::projectResult(vm, required(self).setWind({x, 0, z}, strength));
    });
    runtime.addFunc("setWeatherWind", [vm](VegetationRuntime* self, float speed, float degrees) {
        return script::projectResult(vm, required(self).setWeatherWind(speed, degrees));
    });
    runtime.addFunc("isWeatherWind", [](const VegetationRuntime* self) { return required(self).isWeatherWind(); });
    runtime.addFunc("getTime", [](const VegetationRuntime* self) { return float(required(self).time()); });
    runtime.addFunc("getWind", [vm](VegetationRuntime* self) {
        auto owned =
            script::makeOwnedSquirrelInstance(vm, std::make_unique<VegetationWindState>(required(self).wind()));
        if (!owned.ok()) return script::projectStatusResult(vm, owned.status());
        return script::projectStatusResult(vm, Status::success(), std::move(owned).takeValue());
    });
    runtime.addFunc("configure", [vm](VegetationRuntime* self, float x, float y, float z, float ex, float ey, float ez,
                                      int w, int h) {
        return script::projectResult(vm, required(self).configure({x, y, z}, {ex, ey, ez}, uint32_t(w), uint32_t(h)));
    });
    runtime.addFunc("registerInteractor", [vm](VegetationRuntime* self, const VegetationInteractor* input) {
        auto registered = required(self).registerInteractor(required(input));
        if (!registered.ok()) return script::projectStatusResult(vm, registered.status());
        auto owned =
            script::makeOwnedSquirrelInstance(vm, std::make_unique<VegetationInteractorHandle>(registered.value()));
        if (!owned.ok()) {
            auto rollback = required(self).withdrawInteractor(registered.value());
            rollback.ignore("rollback of script handle allocation failure");
            return script::projectStatusResult(vm, owned.status());
        }
        return script::projectStatusResult(vm, Status::success(), std::move(owned).takeValue());
    });
    runtime.addFunc("updateInteractor", [vm](VegetationRuntime* self, const VegetationInteractorHandle* handle,
                                             const VegetationInteractor* input) {
        return script::projectResult(vm, required(self).updateInteractor(required(handle), required(input)));
    });
    runtime.addFunc("withdrawInteractor", [vm](VegetationRuntime* self, const VegetationInteractorHandle* handle) {
        return script::projectResult(vm, required(self).withdrawInteractor(required(handle)));
    });
    runtime.addFunc("advance", [vm](VegetationRuntime* self, float dt) {
        return script::projectResult(vm, required(self).advance(dt));
    });
    runtime.addFunc("release",
                    [vm](VegetationRuntime* self) { return script::projectResult(vm, required(self).release()); });
    runtime.addFunc("restoreField", [vm](VegetationRuntime* self, ssq::Object document) {
        auto input = script::valueFromSquirrel(document);
        if (!input.ok()) return script::projectResult(vm, Result<void>::failure(input.status()));
        return script::projectResult(vm, required(self).restoreField(input.value()));
    });
    runtime.addFunc("sample", [vm](VegetationRuntime* self, float x, float z, int layer) {
        if (layer < 0 || layer > 8)
            return script::projectResult(vm, Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                                                     "layer must be in [0,8]")));
        return script::projectResult(
            vm, required(self).field().sample({x, 0, z}, {0, 0, uint8_t(layer), 0}),
            [](auto value) { return Value::array({value.motion.x, value.motion.y, value.motion.z, value.motion.w}); });
    });
    runtime.addFunc("prepareFrame", [vm](VegetationRuntime* self, Graphics* graphics, Material* material) {
        auto surface  = required(material).pbrSurface();
        auto prepared = required(self).prepareFrame(required(graphics), surface);
        if (!prepared.ok()) return script::projectResult(vm, std::move(prepared));
        return script::projectResult(vm, required(material).setPbrSurface(surface));
    });
    graphicsClass.addFunc("setVegetationMeshFactors", [vm](Graphics*, Mesh* mesh, ssq::Array factors) {
        std::vector<float> values(factors.size());
        for (size_t i = 0; i < values.size(); ++i) values[i] = factors.get<float>(int(i));
        return script::projectResult(vm, required(mesh).adoptVegetationDeformationFactors(std::move(values)));
    });
}
}  // namespace eve::graphics
