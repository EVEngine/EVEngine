// clang-format off
/* eve-test-policy:
{
  "schema": "evengine.test-policy",
  "version": 1,
  "module": "cmdline",
  "default": "platform-file"
}
*/
// clang-format on

#include "cmdline/PlatformPluginRuntime.h"
#include "cmdline/PluginProject.h"
#include "cmdline/zip_writer.h"
#include "common/Assert.h"
#include "zeroerr/unittest.h"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <string>
#include <type_traits>

namespace {
namespace fs = std::filesystem;
using eve::Value;
using namespace eve::cmd::plugin;
static_assert(!std::is_default_constructible_v<RuntimePluginPlan>);
static_assert(!std::is_copy_constructible_v<RuntimePluginPlan>);
static_assert(std::is_const_v<
              std::remove_reference_t<decltype(std::declval<const RuntimePluginPlan&>().participants().front())>>);
const SdkIdentity sdk{"test-exact-sdk-build", "windows", "x86_64", "Release"};

std::string readText(const fs::path& path) {
    std::ifstream input(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

void writeText(const fs::path& path, const std::string& text) {
    std::ofstream output(path, std::ios::binary);
    output << text;
    if (!output) throw std::runtime_error("Cannot write fixture");
}

std::string json(const Value& value) {
    auto encoded = value.toJson();
    if (!encoded.ok()) throw std::runtime_error(encoded.status().describe());
    return encoded.value();
}

Value decoded(const fs::path& path) {
    auto parsed = Value::fromJson(readText(path));
    if (!parsed.ok()) throw std::runtime_error(parsed.status().describe());
    return std::move(parsed).takeValue();
}

class Fixture {
public:
    fs::path root;
    fs::path game;
    fs::path package;
    fs::path sdkRoot;
    Value    manifest;

    Fixture() {
        static std::atomic<unsigned> sequence{0};
        root = fs::temp_directory_path() /
               ("eve-plugin-test-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + "-" +
                std::to_string(sequence++));
        game    = root / "game";
        package = root / "package";
        fs::create_directories(game);
        fs::create_directory(package);
        writeText(package / "runtime.bin", "abc");
        manifest = Value::object(
            {{"schema", "eve.plugin.package"},
             {"version", 1},
             {"id", "test-provider"},
             {"packageVersion", "1.0.0"},
             {"sdk", Value::object({{"build", sdk.build},
                                    {"os", sdk.os},
                                    {"architecture", sdk.architecture},
                                    {"configuration", sdk.configuration}})},
             {"entry", "runtime.bin"},
             {"files",
              Value::object({{"runtime.bin", "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"}})},
             {"configContract",
              Value::object(
                  {{"schema", "eve.plugin.config-contract"},
                   {"version", 1},
                   {"configSchema", "test.provider.config"},
                   {"configVersion", 1},
                   {"fields",
                    Value::object(
                        {{"application", Value::object({{"type", "integer"},
                                                        {"required", true},
                                                        {"minimum", 1},
                                                        {"maximum", std::int64_t{4294967295}}})},
                         {"availability", Value::object({{"type", "string"},
                                                         {"required", true},
                                                         {"choices", Value::array({"optional", "required"})}})}})}})},
             {"defaultConfig", Value::object({{"schema", "test.provider.config"},
                                              {"version", 1},
                                              {"application", 123},
                                              {"availability", "optional"}})}});
        save();
        sdkRoot = root / "sdk";
        fs::create_directories(sdkRoot / "share/eve");
        fs::create_directories(sdkRoot / "bin");
        auto identity = *manifest.find("sdk");
        identity.set("schema", "eve.plugin.sdk");
        identity.set("version", 1);
        writeText(sdkRoot / "share/eve/PLUGIN_SDK.json", json(identity));
        writeText(sdkRoot / "bin/eve.exe", "test-host-bytes");
    }
    ~Fixture() {
        std::error_code error;
        fs::remove_all(root, error);
    }
    void     save() { writeText(package / "plugin.json", json(manifest)); }
    fs::path installed() {
        const auto lock = decoded(game / "eve-plugins.lock");
        return game / ".eve" / "plugins" / lock.find("plugins")->find("test-provider")->find("sha256")->asString();
    }
};
}  // namespace

TEST_CASE("cmdline.plugin: local install locks verified content and doctor never executes its entry") {
    Fixture fixture;
    auto    result = install(fixture.game, fixture.package, sdk);
    REQUIRE(result.ok());
    CHECK_EQ(result.value().find("source")->asString(), "explicit-local-package");
    CHECK_EQ(readText(fixture.installed() / "runtime.bin"), "abc");
    auto report = inspect(fixture.game, sdk);
    REQUIRE(report.ok());
    const auto& plugin = report.value().find("plugins")->at(0);
    CHECK_EQ(plugin.find("state")->asString(), "verified");
    CHECK_EQ(plugin.find("runtime")->asString(), "not-initialized");
    const auto declaration = readText(fixture.game / "eve-project.json");
    const auto locked      = readText(fixture.game / "eve-plugins.lock");
    CHECK(declaration.find(fixture.root.string()) == std::string::npos);
    CHECK(locked.find(fixture.root.string()) == std::string::npos);
    auto again = install(fixture.game, fixture.package, sdk);
    REQUIRE(again.ok());
    CHECK_EQ(declaration, readText(fixture.game / "eve-project.json"));
    CHECK_EQ(locked, readText(fixture.game / "eve-plugins.lock"));
}

TEST_CASE("cmdline.plugin: unavailable optional service does not excuse corrupt package files") {
    Fixture fixture;
    auto    initial = install(fixture.game, fixture.package, sdk);
    REQUIRE(initial.ok());
    writeText(fixture.installed() / "runtime.bin", "corrupt");
    auto report = inspect(fixture.game, sdk);
    REQUIRE(!report.ok());
    CHECK(report.status().diagnostics().front().code() == eve::DiagnosticCode::HashMismatch);
}

TEST_CASE("cmdline.plugin: installation containment uses a separator boundary and preserves metadata") {
    Fixture fixture;
    auto    installed = install(fixture.game, fixture.package, sdk);
    REQUIRE(installed.ok());
    const auto destination = fixture.installed();
    const auto declaration = readText(fixture.game / "eve-project.json");
    const auto lock        = readText(fixture.game / "eve-plugins.lock");

    auto self = install(fixture.game, destination, sdk);
    REQUIRE(!self.ok());
    CHECK(self.status().diagnostics().front().code() == eve::DiagnosticCode::InvalidArgument);
    CHECK_EQ(self.status().diagnostics().front().message(), "Source must not be inside its installation");

    auto sibling = destination;
    sibling += "-source";
    fs::copy(fixture.package, sibling, fs::copy_options::recursive);
    auto allowed = install(fixture.game, sibling, sdk);
    REQUIRE(allowed.ok());

    const auto nested = destination / "nested-source";
    fs::copy(fixture.package, nested, fs::copy_options::recursive);
    auto rejected = install(fixture.game, nested, sdk);
    REQUIRE(!rejected.ok());
    CHECK(rejected.status().diagnostics().front().code() == eve::DiagnosticCode::InvalidArgument);
    CHECK_EQ(rejected.status().diagnostics().front().message(), "Source must not be inside its installation");
    CHECK_EQ(declaration, readText(fixture.game / "eve-project.json"));
    CHECK_EQ(lock, readText(fixture.game / "eve-plugins.lock"));
    CHECK_EQ(readText(nested / "runtime.bin"), "abc");
}

TEST_CASE("cmdline.plugin: failed install leaves the previous metadata pair untouched") {
    Fixture fixture;
    auto    initial = install(fixture.game, fixture.package, sdk);
    REQUIRE(initial.ok());
    const auto declaration = readText(fixture.game / "eve-project.json");
    const auto lock        = readText(fixture.game / "eve-plugins.lock");
    fixture.manifest.set("packageVersion", "2.0.0");
    fixture.save();
    writeText(fixture.package / "runtime.bin", "different");
    auto failed = install(fixture.game, fixture.package, sdk);
    REQUIRE(!failed.ok());
    CHECK_EQ(declaration, readText(fixture.game / "eve-project.json"));
    CHECK_EQ(lock, readText(fixture.game / "eve-plugins.lock"));
    auto report = inspect(fixture.game, sdk);
    REQUIRE(report.ok());
}

TEST_CASE("cmdline.plugin: target SDK architecture and build identity must both match") {
    Fixture fixture;
    auto    identity       = sdk;
    identity.architecture  = "arm64";
    auto wrongArchitecture = install(fixture.game, fixture.package, identity);
    REQUIRE(!wrongArchitecture.ok());
    CHECK(wrongArchitecture.status().diagnostics().front().code() == eve::DiagnosticCode::Conflict);
    identity        = sdk;
    identity.build  = "another-build-with-same-version";
    auto wrongBuild = install(fixture.game, fixture.package, identity);
    REQUIRE(!wrongBuild.ok());
    CHECK(!fs::exists(fixture.game / "eve-project.json"));
    CHECK(!fs::exists(fixture.game / "eve-plugins.lock"));
}

TEST_CASE("cmdline.plugin: configuration checks type range choices and unknown fields transactionally") {
    Fixture fixture;
    auto    initial = install(fixture.game, fixture.package, sdk);
    REQUIRE(initial.ok());
    const auto original = readText(fixture.game / "eve-project.json");
    auto       value    = *fixture.manifest.find("defaultConfig");
    value.set("application", "123");
    auto wrongType = configure(fixture.game, "test-provider", value, sdk);
    REQUIRE(!wrongType.ok());
    value.set("application", 0);
    auto wrongRange = configure(fixture.game, "test-provider", value, sdk);
    REQUIRE(!wrongRange.ok());
    value.set("application", 123);
    value.set("availability", "silent-success");
    auto wrongChoice = configure(fixture.game, "test-provider", value, sdk);
    REQUIRE(!wrongChoice.ok());
    value.set("availability", "required");
    value.set("typo", true);
    auto unknown = configure(fixture.game, "test-provider", value, sdk);
    REQUIRE(!unknown.ok());
    CHECK_EQ(original, readText(fixture.game / "eve-project.json"));
    value = *fixture.manifest.find("defaultConfig");
    value.set("availability", "required");
    auto valid = configure(fixture.game, "test-provider", value, sdk);
    REQUIRE(valid.ok());
    auto report = inspect(fixture.game, sdk);
    REQUIRE(report.ok());
}

TEST_CASE("cmdline.plugin: interrupted paired metadata publication restores the previous complete state") {
    Fixture fixture;
    auto    initial = install(fixture.game, fixture.package, sdk);
    REQUIRE(initial.ok());
    const auto declaration = readText(fixture.game / "eve-project.json");
    const auto lock        = readText(fixture.game / "eve-plugins.lock");
    const auto journal     = Value::object(
        {{"schema", "eve.plugin.install-transaction"}, {"version", 1}, {"project", declaration}, {"lock", lock}});
    writeText(fixture.game / ".eve/plugin-transaction.json", json(journal));
    writeText(fixture.game / "eve-project.json", "interrupted new project");
    auto recovered = inspect(fixture.game, sdk);
    REQUIRE(recovered.ok());
    CHECK_EQ(readText(fixture.game / "eve-project.json"), declaration);
    CHECK_EQ(readText(fixture.game / "eve-plugins.lock"), lock);
    CHECK(!fs::exists(fixture.game / ".eve/plugin-transaction.json"));
}

TEST_CASE("cmdline.plugin: unknown schemas versions and undeclared files fail before publication") {
    Fixture fixture;
    fixture.manifest.set("version", 2);
    fixture.save();
    auto future = install(fixture.game, fixture.package, sdk);
    REQUIRE(!future.ok());
    CHECK(future.status().diagnostics().front().code() == eve::DiagnosticCode::UnknownVersion);
    fixture.manifest.set("version", 1);
    fixture.manifest.set("unexpected", true);
    fixture.save();
    auto unknown = install(fixture.game, fixture.package, sdk);
    REQUIRE(!unknown.ok());
    fixture.manifest.getIf<Value::Object>()->erase("unexpected");
    fixture.save();
    writeText(fixture.package / "secret.txt", "must not be installed");
    auto extra = install(fixture.game, fixture.package, sdk);
    REQUIRE(!extra.ok());
    CHECK(!fs::exists(fixture.game / "eve-project.json"));
}

TEST_CASE("cmdline.plugin: traversal and portable path collisions are rejected") {
    Fixture fixture;
    fixture.manifest.set("entry", "../escape");
    fixture.save();
    auto traversal = install(fixture.game, fixture.package, sdk);
    REQUIRE(!traversal.ok());
    fixture.manifest.set("entry", "runtime.bin");
    fixture.manifest.find("files")->set("RUNTIME.bin", *fixture.manifest.find("files")->find("runtime.bin"));
    fixture.save();
    auto collision = install(fixture.game, fixture.package, sdk);
    REQUIRE(!collision.ok());
    CHECK(!fs::exists(fixture.game / "eve-project.json"));
}

#if !defined(_WIN32)
TEST_CASE("cmdline.plugin: linked package files and linked project caches are not followed") {
    Fixture fixture;
    fs::remove(fixture.package / "runtime.bin");
    writeText(fixture.root / "outside", "abc");
    fs::create_symlink(fixture.root / "outside", fixture.package / "runtime.bin");
    auto linked = install(fixture.game, fixture.package, sdk);
    REQUIRE(!linked.ok());
    fs::remove(fixture.package / "runtime.bin");
    writeText(fixture.package / "runtime.bin", "abc");
    fs::remove_all(fixture.game / ".eve");
    fs::create_directory(fixture.root / "outside-cache");
    fs::create_directory_symlink(fixture.root / "outside-cache", fixture.game / ".eve");
    auto cache = install(fixture.game, fixture.package, sdk);
    REQUIRE(!cache.ok());
    CHECK(fs::is_empty(fixture.root / "outside-cache"));
}
#endif

TEST_CASE("cmdline.plugin: legacy games need no declaration and malformed target references are rejected") {
    Fixture fixture;
    auto    legacy = inspect(fixture.game, sdk);
    REQUIRE(legacy.ok());
    CHECK_EQ(legacy.value().find("plugins")->arraySize(), 0U);
    CHECK(!fs::exists(fixture.game / "eve-project.json"));
    auto declaration = Value::object(
        {{"schema", "eve.project"},
         {"version", 1},
         {"plugins", Value::Object{}},
         {"targets", Value::object({{"steam-windows", Value::object({{"os", "windows"},
                                                                     {"architecture", "x86_64"},
                                                                     {"configuration", "Release"},
                                                                     {"plugins", Value::array({"missing"})}})}})}});
    auto invalid = validateProject(declaration);
    REQUIRE(!invalid.ok());
}

TEST_CASE("cmdline.plugin: modified lock identities are detected and foreign lock entries are rejected") {
    Fixture fixture;
    auto    initial = install(fixture.game, fixture.package, sdk);
    REQUIRE(initial.ok());
    auto lock = decoded(fixture.game / "eve-plugins.lock");
    lock.find("plugins")->find("test-provider")->set("sha256", "../../outside");
    writeText(fixture.game / "eve-plugins.lock", json(lock));
    auto corrupt = inspect(fixture.game, sdk);
    REQUIRE(!corrupt.ok());
    CHECK(corrupt.status().diagnostics().front().code() == eve::DiagnosticCode::InvalidArgument);
}

TEST_CASE("cmdline.plugin: runtime preparation verifies every declaration without executing native code") {
    Fixture fixture;
    auto    legacy = prepareRuntimePlugins(fixture.game, {});
    REQUIRE(legacy.ok());
    CHECK(legacy.value().participants().empty());
    auto installed = install(fixture.game, fixture.package, sdk);
    REQUIRE(installed.ok());
    auto plan = prepareRuntimePlugins(fixture.game, fixture.sdkRoot);
    REQUIRE(plan.ok());
    REQUIRE_EQ(plan.value().participants().size(), 1U);
    CHECK_EQ(plan.value().participants().front().id, "test-provider");
    CHECK(plan.value().participants().front().kind == RuntimePlugin::Kind::Registration);
    auto mismatched = prepareRuntimePlugins(fixture.game, fixture.root / "missing-sdk");
    REQUIRE(!mismatched.ok());
}

TEST_CASE("cmdline.plugin: recovery accepts a journal containing two bounded metadata backups") {
    Fixture fixture;
    auto    initial = install(fixture.game, fixture.package, sdk);
    REQUIRE(initial.ok());
    const auto declaration = readText(fixture.game / "eve-project.json") + std::string(600000, ' ');
    const auto lock        = readText(fixture.game / "eve-plugins.lock") + std::string(600000, ' ');
    const auto journal     = Value::object(
        {{"schema", "eve.plugin.install-transaction"}, {"version", 1}, {"project", declaration}, {"lock", lock}});
    writeText(fixture.game / ".eve/plugin-transaction.json", json(journal));
    writeText(fixture.game / "eve-project.json", "partial");
    auto recovered = inspect(fixture.game, sdk);
    REQUIRE(recovered.ok());
    CHECK_EQ(declaration, readText(fixture.game / "eve-project.json"));
    CHECK_EQ(lock, readText(fixture.game / "eve-plugins.lock"));
}

TEST_CASE("cmdline.plugin: game archives exclude local plugin state and have stable file ordering") {
    Fixture    fixture;
    const auto second = fixture.root / "second-game";
    fs::create_directories(second);
    writeText(fixture.game / "z.nut", "last");
    writeText(fixture.game / "a.nut", "first");
    writeText(second / "a.nut", "first");
    writeText(second / "z.nut", "last");
    fs::create_directories(fixture.game / ".eve/plugins");
    writeText(fixture.game / ".eve/plugins/secret.bin", "local-only");
    writeText(fixture.game / "eve-project.json", "local project");
    writeText(fixture.game / "eve-plugins.lock", "local lock");
    writeText(fixture.game / "steam_appid.txt", "480");
    const auto                                             firstArchive  = fixture.root / "first.eve";
    const auto                                             secondArchive = fixture.root / "second.eve";
    const std::vector<std::pair<std::string, std::string>> generated{{".eve/script-modules.manifest", "version=1"}};
    REQUIRE(eve::cmdline::createGameArchive(fixture.game, firstArchive, generated));
    REQUIRE(eve::cmdline::createGameArchive(second, secondArchive, generated));
    const auto archive = readText(firstArchive);
    CHECK_EQ(archive, readText(secondArchive));
    CHECK(archive.find("secret.bin") == std::string::npos);
    CHECK(archive.find("eve-project.json") == std::string::npos);
    CHECK(archive.find("eve-plugins.lock") == std::string::npos);
    CHECK(archive.find("steam_appid.txt") == std::string::npos);
    CHECK(archive.find(".eve/script-modules.manifest") != std::string::npos);
}

TEST_CASE("cmdline.plugin: invalid recovery backup cannot partially overwrite current metadata") {
    Fixture fixture;
    auto    initial = install(fixture.game, fixture.package, sdk);
    REQUIRE(initial.ok());
    const auto declaration = readText(fixture.game / "eve-project.json");
    const auto lock        = readText(fixture.game / "eve-plugins.lock");
    const auto journal     = Value::object({{"schema", "eve.plugin.install-transaction"},
                                            {"version", 1},
                                            {"project", "invalid backup"},
                                            {"lock", Value()}});
    writeText(fixture.game / ".eve/plugin-transaction.json", json(journal));
    auto invalid = inspect(fixture.game, sdk);
    REQUIRE(!invalid.ok());
    CHECK_EQ(declaration, readText(fixture.game / "eve-project.json"));
    CHECK_EQ(lock, readText(fixture.game / "eve-plugins.lock"));
    CHECK(fs::exists(fixture.game / ".eve/plugin-transaction.json"));
}

TEST_CASE("cmdline.plugin: staged runtime plans bind native packages to the exact copied host") {
    Fixture fixture;
    auto    installed = install(fixture.game, fixture.package, sdk);
    REQUIRE(installed.ok());
    auto plan = prepareRuntimePlugins(fixture.game, fixture.sdkRoot);
    REQUIRE(plan.ok());
    const auto candidate = fixture.root / "candidate";
    fs::create_directory(candidate);
    writeText(candidate / "eve.exe", "test-host-bytes");
    auto staged = stageRuntimePlugins(plan.value(), candidate, candidate / "eve.exe");
    REQUIRE(staged.ok());
    CHECK(!fs::exists(candidate / "eve-project.json"));
    auto restored = prepareRuntimePlugins(candidate, {});
    REQUIRE(restored.ok());
    REQUIRE_EQ(restored.value().participants().size(), 1U);
    CHECK_EQ(restored.value().participants().front().id, "test-provider");
    CHECK_EQ(restored.value().participants().front().configuration, plan.value().participants().front().configuration);
    writeText(candidate / "eve.exe", "changed-host");
    auto tampered = prepareRuntimePlugins(candidate, {});
    REQUIRE(!tampered.ok());
    CHECK(tampered.status().diagnostics().front().code() == eve::DiagnosticCode::HashMismatch);
}

TEST_CASE("cmdline.plugin: package staging refuses sources modified after validation") {
    Fixture fixture;
    auto    installed = install(fixture.game, fixture.package, sdk);
    REQUIRE(installed.ok());
    auto plan = prepareRuntimePlugins(fixture.game, fixture.sdkRoot);
    REQUIRE(plan.ok());
    writeText(fixture.installed() / "runtime.bin", "changed");
    const auto candidate = fixture.root / "candidate";
    fs::create_directory(candidate);
    writeText(candidate / "eve.exe", "test-host-bytes");
    auto staged = stageRuntimePlugins(plan.value(), candidate, candidate / "eve.exe");
    REQUIRE(!staged.ok());
    CHECK(!fs::exists(candidate / "runtime-plan.json"));
}

namespace {
class LifecycleProbe final : public eve::IPlatformPluginSession {
public:
    std::string                id;
    std::vector<std::string>&  trace;
    eve::PlatformPluginStartup startup = eve::PlatformPluginStartup::Ready;
    std::string                fail;
    std::function<void()>      onPump;
    LifecycleProbe(std::string name, std::vector<std::string>& events) : id(std::move(name)), trace(events) {}
    eve::Result<void> phase(const std::string& name) {
        trace.push_back(id + "." + name);
        if (fail == name)
            return eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::Failed, "injected " + name));
        return eve::Result<void>::success();
    }
    eve::Result<eve::PlatformPluginStartup> start(const Value&, eve::PlatformPluginLaunch) override {
        auto result = phase("start");
        if (!result.ok()) return eve::Result<eve::PlatformPluginStartup>::failure(result.status());
        return eve::Result<eve::PlatformPluginStartup>::success(startup);
    }
    eve::Result<void> attach(eve::Runtime&, eve::PlatformPluginVm) override { return phase("attach"); }
    eve::Result<void> pump() override {
        if (onPump) onPump();
        return phase("pump");
    }
    eve::Result<void> beginStop() override { return phase("stop"); }
    eve::Result<void> detach(eve::PlatformPluginVm) override { return phase("detach"); }
    eve::Result<void> shutdown() override { return phase("shutdown"); }
};
PlatformPluginParticipant participant(const std::string& id, std::vector<std::string>& trace,
                                      eve::PlatformPluginStartup startup = eve::PlatformPluginStartup::Ready,
                                      const std::string&         fail    = "") {
    auto probe     = std::make_unique<LifecycleProbe>(id, trace);
    probe->startup = startup;
    probe->fail    = fail;
    return {id, Value::Object{}, RuntimePlugin::Availability::Required, std::move(probe)};
}
}  // namespace

TEST_CASE("cmdline.plugin: lifecycle pumps ready sessions and stops and shuts down exactly once") {
    std::vector<std::string>               trace;
    std::vector<PlatformPluginParticipant> participants;
    participants.push_back(participant("a", trace));
    participants.push_back(participant("b", trace));
    auto started = PlatformPluginRuntime::start(std::move(participants), eve::PlatformPluginLaunch::Game);
    REQUIRE(started.ok());
    auto& host   = *started.value();
    auto  pumped = host.pump();
    REQUIRE(pumped.ok());
    auto stopped = host.beginStop();
    REQUIRE(stopped.ok());
    auto stoppedAgain = host.beginStop();
    REQUIRE(stoppedAgain.ok());
    auto afterStop = host.pump();
    REQUIRE(!afterStop.ok());
    auto closed = host.shutdown();
    REQUIRE(closed.ok());
    auto closedAgain = host.shutdown();
    REQUIRE(closedAgain.ok());
    CHECK_EQ(trace, (std::vector<std::string>{"a.start", "b.start", "a.pump", "b.pump", "b.stop", "a.stop",
                                              "b.shutdown", "a.shutdown"}));
    CHECK(!PlatformPluginRuntime::hasActiveProcessSession());
}

TEST_CASE("cmdline.plugin: failed startup cleans partial sessions in reverse and never starts later ones") {
    std::vector<std::string>               trace;
    std::vector<PlatformPluginParticipant> participants;
    participants.push_back(participant("a", trace));
    participants.push_back(participant("b", trace, eve::PlatformPluginStartup::Ready, "start"));
    participants.push_back(participant("c", trace));
    auto started = PlatformPluginRuntime::start(std::move(participants), eve::PlatformPluginLaunch::Game);
    REQUIRE(!started.ok());
    CHECK_EQ(trace, (std::vector<std::string>{"a.start", "b.start", "b.stop", "a.stop", "b.shutdown", "a.shutdown"}));
    CHECK(!PlatformPluginRuntime::hasActiveProcessSession());
}

TEST_CASE("cmdline.plugin: explicit optional service absence is observable and is not pumped") {
    std::vector<std::string>               trace;
    std::vector<PlatformPluginParticipant> participants;
    auto input         = participant("optional", trace, eve::PlatformPluginStartup::Unavailable);
    input.availability = RuntimePlugin::Availability::Optional;
    participants.push_back(std::move(input));
    auto started = PlatformPluginRuntime::start(std::move(participants), eve::PlatformPluginLaunch::Game);
    REQUIRE(started.ok());
    auto pumped = started.value()->pump();
    REQUIRE(pumped.ok());
    const auto snapshot = started.value()->snapshot();
    CHECK_EQ(snapshot.find("plugins")->at(0).find("state")->asString(), "unavailable");
    auto closed = started.value()->shutdown();
    REQUIRE(closed.ok());
    CHECK_EQ(trace, (std::vector<std::string>{"optional.start", "optional.stop", "optional.shutdown"}));
}

TEST_CASE("cmdline.plugin: required service absence fails and leaves no process session owner") {
    std::vector<std::string>               trace;
    std::vector<PlatformPluginParticipant> participants;
    participants.push_back(participant("required", trace, eve::PlatformPluginStartup::Unavailable));
    auto started = PlatformPluginRuntime::start(std::move(participants), eve::PlatformPluginLaunch::Game);
    REQUIRE(!started.ok());
    CHECK(!PlatformPluginRuntime::hasActiveProcessSession());
}

TEST_CASE("cmdline.plugin: restart is a clean startup result but acceptance forbids it") {
    std::vector<std::string>               trace;
    std::vector<PlatformPluginParticipant> participants;
    participants.push_back(participant("restart", trace, eve::PlatformPluginStartup::RestartRequested));
    auto started = PlatformPluginRuntime::start(std::move(participants), eve::PlatformPluginLaunch::Game);
    REQUIRE(started.ok());
    CHECK(started.value()->isRestartRequested());
    CHECK(!PlatformPluginRuntime::hasActiveProcessSession());
    participants.push_back(participant("restart", trace, eve::PlatformPluginStartup::RestartRequested));
    auto acceptance = PlatformPluginRuntime::start(std::move(participants), eve::PlatformPluginLaunch::Acceptance);
    REQUIRE(!acceptance.ok());
    CHECK(!PlatformPluginRuntime::hasActiveProcessSession());
}

TEST_CASE("cmdline.plugin: lifecycle rejects recursive pumping and overlapping process owners") {
    std::vector<std::string>               trace;
    std::vector<PlatformPluginParticipant> participants;
    auto                                   input = participant("a", trace);
    auto&                                  probe = static_cast<LifecycleProbe&>(*input.session);
    participants.push_back(std::move(input));
    auto started = PlatformPluginRuntime::start(std::move(participants), eve::PlatformPluginLaunch::Game);
    REQUIRE(started.ok());
    bool rejected = false;
    probe.onPump  = [&] {
        auto result = started.value()->pump();
        rejected    = !result.ok();
    };
    auto pumped = started.value()->pump();
    REQUIRE(pumped.ok());
    CHECK(rejected);
    participants.clear();
    participants.push_back(participant("b", trace));
    auto overlapping = PlatformPluginRuntime::start(std::move(participants), eve::PlatformPluginLaunch::Game);
    REQUIRE(!overlapping.ok());
    CHECK(std::find(trace.begin(), trace.end(), "b.start") == trace.end());
    auto closed = started.value()->shutdown();
    REQUIRE(closed.ok());
}

TEST_CASE("cmdline.plugin: invalid native startup outcomes fail before attachment or pumping") {
    std::vector<std::string>               trace;
    std::vector<PlatformPluginParticipant> participants;
    participants.push_back(participant("invalid", trace, static_cast<eve::PlatformPluginStartup>(255)));
    auto started = PlatformPluginRuntime::start(std::move(participants), eve::PlatformPluginLaunch::Game);
    REQUIRE(!started.ok());
    CHECK_EQ(trace, (std::vector<std::string>{"invalid.start", "invalid.stop", "invalid.shutdown"}));
    CHECK(!PlatformPluginRuntime::hasActiveProcessSession());
}
