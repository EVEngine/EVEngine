#include "cmdline/PluginProject.h"
#include "cmdline/cmdline.h"
#include "cmdline/sdk_tools.h"

#include <CLI11.hpp>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>

namespace eve::cmd {
namespace {
struct PluginArgs : Handler {
    std::string project = ".";
    std::string sdk;
    std::string source;
    std::string id;
    std::string configuration;

    void setup(CLI::App& app, std::shared_ptr<CLI::Formatter>) override {
        auto* command = app.add_subcommand("plugin", "Inspect or install explicitly trusted platform plugins");
        command->require_subcommand(1);
        auto common = [&](CLI::App* action) {
            action->add_option("--project", project, "Exact game project directory (no ancestor search)");
            action->add_option("--sdk", sdk, "Target EVEngine SDK with PLUGIN_SDK.json identity");
        };
        auto* add = command->add_subcommand("add", "Install a verified, unpacked local package atomically");
        common(add);
        add->add_option("--from", source, "Explicitly trusted unpacked plugin package directory")->required();
        auto* configure = command->add_subcommand("configure", "Validate and replace a plugin configuration");
        common(configure);
        configure->add_option("id", id, "Installed plugin id")->required();
        configure->add_option("--config", configuration, "Complete UTF-8 plugin configuration JSON file")->required();
        common(command->add_subcommand("doctor", "Verify metadata and files without loading native code"));
    }

    int parse(CLI::App& app, Cmdline&) override {
        const auto* command = app.get_subcommand("plugin");
        if (!command->parsed()) return -1;
        const auto root     = sdk::findSdkRoot(sdk);
        auto       identity = plugin::readSdkIdentity(root);
        if (!identity.ok()) {
            std::cerr << "eve plugin: " << identity.status().describe()
                      << "\nUse --sdk with an SDK containing share/eve/PLUGIN_SDK.json.\n";
            return 2;
        }
        if (command->get_subcommand("configure")->parsed()) {
            std::error_code error;
            const auto      size = std::filesystem::file_size(configuration, error);
            if (error || size > 1024 * 1024) {
                std::cerr << "eve plugin: configuration must be a readable file of at most 1 MiB\n";
                return 2;
            }
            std::ifstream     input(configuration, std::ios::binary);
            const std::string json{std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
            auto              parsed = Value::fromJson(json);
            if (!parsed.ok()) {
                std::cerr << "eve plugin: " << parsed.status().describe() << '\n';
                return 2;
            }
            auto result = plugin::configure(project, id, parsed.value(), identity.value());
            if (!result.ok()) {
                std::cerr << "eve plugin: " << result.status().describe() << '\n';
                return 3;
            }
            std::cout << "Configured " << id << '\n';
            return 0;
        }
        auto result = command->get_subcommand("add")->parsed() ? plugin::install(project, source, identity.value())
                                                               : plugin::inspect(project, identity.value());
        if (!result.ok()) {
            std::cerr << "eve plugin: " << result.status().describe() << '\n';
            return 3;
        }
        auto encoded = result.value().toJson();
        if (!encoded.ok()) {
            std::cerr << "eve plugin: " << encoded.status().describe() << '\n';
            return 3;
        }
        std::cout << encoded.value() << '\n';
        return 0;
    }
};
CMD_REG(PluginArgs);
}  // namespace
}  // namespace eve::cmd
