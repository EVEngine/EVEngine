#include "plugins/Plugins.h"

#include "common/Exception.h"
#include "common/NativePlugin.h"
#include "common/SquirrelBinding.h"

#include <simplesquirrel/simplesquirrel.hpp>

namespace eve::plugins {
Module_IMPL(Plugins, new Plugins());
Plugins::Plugins() = default;
Plugins::~Plugins() = default;

Result<void> Plugins::install(const std::string& path, bool replace) {
    return loadNativePlugin(path, replace ? NativePluginLoad::Reload : NativePluginLoad::Load);
}
Result<void> Plugins::loadPlugin(const std::string& path) { return install(path, false); }
Result<void> Plugins::reload(const std::string& path) { return install(path, true); }
bool Plugins::load(const std::string& path) {
    auto result = loadPlugin(path);
    if (!result.ok()) throw Exception("plugins.load: %s", result.status().describe().c_str());
    return true;
}
bool Plugins::unload(const std::string& path) {
    (void)path;
    return false;
}
bool Plugins::isLoaded(const std::string& path) const { return isNativePluginLoaded(path); }

void Plugins::expose(ssq::Table& table) {
    auto cls = table.addClass(name, Plugins::create, false);
    expose(cls);
}

void Plugins::expose(ssq::Class& cls) {
    cls.addFunc("getName", &Plugins::getName);
    cls.addFunc("load", &Plugins::load);
    cls.addFunc("loadPlugin", [vm = cls.getHandle()](Plugins* self, const std::string& path) {
        return script::projectResult(vm, self->loadPlugin(path));
    });
    cls.addFunc("reload", [vm = cls.getHandle()](Plugins* self, const std::string& path) {
        return script::projectResult(vm, self->reload(path));
    });
    cls.addFunc("unload", &Plugins::unload);
    cls.addFunc("isLoaded", &Plugins::isLoaded);
}

}  // namespace eve::plugins
