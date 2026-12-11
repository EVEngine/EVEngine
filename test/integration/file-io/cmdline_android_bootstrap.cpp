// clang-format off
/* eve-test-policy:
{
  "schema": "evengine.test-policy",
  "version": 1,
  "default": "platform-file",
  "module": "cmdline"
}
*/
// clang-format on

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <vector>
#include "cmdline/cmdline.h"
#include "common/Module.h"
#include "zeroerr/assert.h"
#include "zeroerr/unittest.h"

namespace {
namespace fs = std::filesystem;

void setEnvironment(const std::string& key, const std::string& value) {
#ifdef _WIN32
    REQUIRE(_putenv_s(key.c_str(), value.c_str()) == 0);
#else
    REQUIRE(setenv(key.c_str(), value.c_str(), 1) == 0);
#endif
}

struct Environment {
    std::string key;
    std::string previous;
    Environment(std::string name, const std::string& value) : key(std::move(name)) {
        if (const auto* old = std::getenv(key.c_str())) previous = old;
        setEnvironment(key, value);
    }
    ~Environment() {
#ifdef _WIN32
        _putenv_s(key.c_str(), previous.c_str());
#else
        if (previous.empty())
            unsetenv(key.c_str());
        else
            setenv(key.c_str(), previous.c_str(), 1);
#endif
    }
};

void write(const fs::path& path, const std::string& contents) {
    fs::create_directories(path.parent_path());
    std::ofstream file(path, std::ios::binary);
    file << contents;
    REQUIRE(file.good());
}

struct Fixture {
    fs::path root =
        fs::temp_directory_path() /
        ("eve_android_bootstrap_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    ~Fixture() {
        std::error_code ignored;
        fs::remove_all(root, ignored);
    }
};

void installFixture(bool macBundle, bool malformed, bool freshTools) {
    Fixture    fixture;
    const auto tools = fixture.root / "tools";
    const auto sdk   = fixture.root / "installed";
    write(sdk / "android/share/eve/VERSION", "9.8.7\n");
#ifdef _WIN32
    write(tools / "cmdline-tools/latest/bin/sdkmanager.bat", "@echo off\r\nexit /b 0\r\n");
    write(tools / "gradle-8.5/bin/gradle.bat", "@echo off\r\nexit /b 0\r\n");
    const char* java = "java.exe";
#else
    const auto manager = tools / "cmdline-tools/latest/bin/sdkmanager";
    write(manager, "#!/bin/sh\nexit 0\n");
    fs::permissions(manager, fs::perms::owner_exec, fs::perm_options::add);
    write(tools / "gradle-8.5/bin/gradle", "#!/bin/sh\nexit 0\n");
    const char* java = "java";
#endif
    const auto toolsArchive = fixture.root / "cmdline-tools.zip";
    if (freshTools) {
        const auto source = fixture.root / "tools-source";
        fs::create_directories(source);
        fs::rename(tools / "cmdline-tools/latest", source / "cmdline-tools");
        fs::remove(tools / "cmdline-tools");
        const auto command = "cmake -E chdir \"" + source.generic_string() + "\" cmake -E tar cf \"" +
                             toolsArchive.generic_string() + "\" --format=zip cmdline-tools";
        REQUIRE(std::system(command.c_str()) == 0);
        REQUIRE(!fs::exists(tools / "cmdline-tools"));
    }
    const auto archive = fixture.root / "jdk.tar.gz";
    if (malformed) {
        write(archive, std::string("\x1f\x8b", 2) + "truncated");
    } else {
        const auto source = fixture.root / "source";
        auto       home   = source / "jdk-17-fixture";
        if (macBundle) home /= "Contents/Home";
        write(home / "bin" / java, "fixture Java executable\n");
        const auto command =
            "tar -czf - -C \"" + source.generic_string() + "\" jdk-17-fixture > \"" + archive.string() + "\"";
        REQUIRE(std::system(command.c_str()) == 0);
    }
    auto url = fs::absolute(archive).generic_string();
    if (url.front() != '/') url.insert(url.begin(), '/');
    Environment              tag("EVE_SDK_TAG", "v9.8.7");
    Environment              install("EVE_SDK_INSTALL_ROOT", sdk.string());
    Environment              android("EVENGINE_ANDROID_SDK", tools.string());
    Environment              javaHome("JAVA_HOME", "");
    Environment              download("EVE_JDK17_URL", "file://" + url);
    auto                     toolsUrl = fs::absolute(toolsArchive).generic_string();
    if (toolsUrl.front() != '/') toolsUrl.insert(toolsUrl.begin(), '/');
    Environment              toolsDownload("EVE_ANDROID_CMDLINE_TOOLS_URL", "file://" + toolsUrl);
    std::vector<std::string> words{"eve", "get", "android"};
    std::vector<char*>       args;
    for (auto& word : words) args.push_back(word.data());
    auto*     cli    = eve::ModuleManager::requireInstance<eve::cmd::Cmdline>("Cmdline");
    const int result = cli->runArgs(static_cast<unsigned>(args.size()), args.data());
    if (malformed) {
        REQUIRE(result != 0);
        REQUIRE(!fs::exists(tools / "jdk17"));
        REQUIRE(!fs::exists(tools / "eve-android.env"));
        return;
    }
    REQUIRE(result == 0);
    REQUIRE(fs::is_regular_file(tools / "cmdline-tools/latest/bin" /
#ifdef _WIN32
                                "sdkmanager.bat"
#else
                                "sdkmanager"
#endif
                                ));
    REQUIRE(fs::is_regular_file(tools / "jdk17/bin" / java));
    std::ifstream environment(tools / "eve-android.env");
    REQUIRE(environment.good());
    std::string line;
    bool        found = false;
    while (std::getline(environment, line))
        if (line == "JAVA_HOME=" + (tools / "jdk17").string()) found = true;
    REQUIRE(found);
}
}  // namespace

TEST_CASE("cmdline.androidBootstrapInstallsTarGzipJdk") { installFixture(false, false, false); }
TEST_CASE("cmdline.androidBootstrapNormalizesMacJdkBundle") { installFixture(true, false, false); }
TEST_CASE("cmdline.androidBootstrapRejectsTruncatedJdkBeforePublishing") { installFixture(false, true, false); }
TEST_CASE("cmdline.androidBootstrapInstallsCommandLineToolsIntoFreshRoot") { installFixture(false, false, true); }
