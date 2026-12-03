// eve-test-policy: {"schema":"evengine.test-policy","version":1,"module":"plugins","default":"module-composition"}
#include "common/NativePlugin.h"
#include "common/Runtime.h"
#include "fixtures/PluginReloadChecks.h"
#include "plugins/Plugins.h"
#include "zeroerr/assert.h"
#include "zeroerr/unittest.h"

#if !defined(EVENGINE_ANDROID) && !defined(EVENGINE_IOS)
TEST_CASE("plugins.reload.replacesCodeAndPreservesCapturedGenerations") {
    eve::Runtime runtime(512, ssq::Libs::ALL);
    runtime.initialize();
    REQUIRE((plugin_reload_checks::replacement(runtime.vm()), true));
}

TEST_CASE("plugins.reload.failedCandidatesPreserveOldBindings") {
    eve::Runtime runtime(512, ssq::Libs::ALL);
    runtime.initialize();
    REQUIRE((plugin_reload_checks::failedReplacement(runtime.vm()), true));
}

TEST_CASE("plugins.reload.repeatedReplacementUsesFreshInstances") {
    eve::Runtime runtime(512, ssq::Libs::ALL);
    runtime.initialize();
    REQUIRE((plugin_reload_checks::repeatedReplacement(runtime.vm()), true));
}

TEST_CASE("plugins.load.failedCandidateCanBeRetried") {
    eve::Runtime runtime(512, ssq::Libs::ALL);
    runtime.initialize();
    REQUIRE((plugin_reload_checks::failedInitialLoad(runtime.vm()), true));
}
TEST_CASE("plugins.resident.registersBeforeVmAndRejectsCodeReplacement") {
    const auto path = std::filesystem::path(EVENGINE_TEST_BINARY_DIR) /
                      ("reload_test_plugin_v1" + std::string(EVENGINE_TEST_SHARED_LIBRARY_SUFFIX));
    REQUIRE(eve::ModuleManager::vm() == nullptr);
    auto loaded = eve::loadNativePlugin(path.string(), eve::NativePluginLoad::Resident);
    REQUIRE(loaded.ok());
    eve::Runtime runtime(512, ssq::Libs::ALL);
    runtime.initialize();
    runtime.runSource("assert(eve.ReloadTestPlugin().version()==1);", "resident-before-vm");
    auto reloaded = eve::loadNativePlugin(path.string(), eve::NativePluginLoad::Reload);
    REQUIRE(!reloaded.ok());
    CHECK(reloaded.status().diagnostics().front().code() == eve::DiagnosticCode::Conflict);
}
#endif
