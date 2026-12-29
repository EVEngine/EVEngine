#include "McpSupervisor.h"
#include "cmdline.h"
#include "sdk_tools.h"

#include "common/Capability.h"
#include "common/EditorHost.h"
#include "common/Module.h"
#include "common/Runtime.h"
#include "common/config.h"
#include "filesystem/Filesystem.h"
#include "filesystem/HotReload.h"
#include "filesystem/physfs/FileApi.h"
#include "scripts.h"

#if EVENGINE_CMDLINE_DEVTOOLS && !defined(EVENGINE_ANDROID) && !defined(EVENGINE_IOS) && !defined(EVENGINE_WEBGPU)
#include "devtools/DevTool.hpp"
#include "devtools/McpJson.hpp"
#include "devtools/McpServer.hpp"
#endif

#include <simplesquirrel/simplesquirrel.hpp>
#include <CLI11.hpp>
#include <squirrel.h>

#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <filesystem>
#include <iostream>
#include <map>
#include <string>
#include <thread>

namespace eve::cmd {
namespace {

/** Route Squirrel print() to stderr so stdio MCP stdout stays JSON-RPC-only. */
void hostPrintFunc(HSQUIRRELVM, const SQChar* s, ...) {
    char buf[4096];
    va_list args;
    va_start(args, s);
    vsnprintf(buf, sizeof(buf), s, args);
    va_end(args);
    fputs(buf, stderr);
}

bool endsWith(const std::string& value, const std::string& suffix) {
    return value.size() >= suffix.size() &&
           value.compare(value.size() - suffix.size(), suffix.size(), suffix) == 0;
}

bool isEditorHostResource(const std::string& path) {
    if (path == "mcp.nut") return true;
    if (path.rfind("mcp/", 0) == 0 && endsWith(path, ".nut")) return true;
    if (path.rfind("editors/", 0) != 0) return false;
    return endsWith(path, ".vm.nut") || endsWith(path, ".editor.json");
}

}  // namespace

struct McpArgs : Handler {
    std::string root_path;
    int         port = 0;
    int         timeoutMs = 2000;
    bool        worker    = false;

    std::string mcpProfile;

    void setup(CLI::App& app, std::shared_ptr<CLI::Formatter> formatter) override {
        auto mcp = app.add_subcommand(
            "mcp", "Run a headless MCP host for AI agents (stdio by default; --port for TCP)");
        mcp->allow_extras()->formatter(formatter);
        mcp->add_option("--mcp-profile", mcpProfile, "MCP tool discovery profile")
            ->check(CLI::IsMember({"full", "game-authoring"}));
        mcp->add_option("--timeout-ms", timeoutMs, "Worker response budget in milliseconds (stdio)")
            ->check(CLI::Range(1, 3600000));
        mcp->add_flag("--worker", worker, "Internal unsupervised worker")->group("");
        mcp->add_option("--port", port,
                        "Listen on this TCP port instead of stdio (Codex uses stdio)");
        mcp->add_option("-r,--root", root_path, "Project root directory (default: current dir)");
    }

    int parse(CLI::App& app, Cmdline& cmd) override {
        auto mcp = app.get_subcommand("mcp");
        if (mcp->parsed()) {
            if (!mcpProfile.empty()) sdk::setEnv("EVE_MCP_PROFILE", mcpProfile);
            std::string current_path = cmd.get_remaining(mcp);
            if (!root_path.empty()) current_path = root_path;
#if !defined(EVENGINE_ANDROID) && !defined(EVENGINE_IOS) && !defined(EVENGINE_WEBGPU)
            if (port == 0 && !worker) return detail::runMcpSupervisor(current_path, timeoutMs);
#endif
            return cmd.McpHost(current_path, port);
        }
        return -1;
    }
};

CMD_REG(McpArgs);

int Cmdline::McpHost(std::string path, int port) {
#if !EVENGINE_CMDLINE_DEVTOOLS || defined(EVENGINE_ANDROID) || defined(EVENGINE_IOS) || defined(EVENGINE_WEBGPU)
    (void)path;
    (void)port;
    std::cerr << "eve mcp: headless MCP host requires a desktop build with the devtools module" << std::endl;
    return 4;
#else
    bool       transportReady = false;
    const auto hostFailure    = [&](std::string message, int code) {
        std::cerr << message << std::endl;
        if (port == 0 && !transportReady)
            std::cout << "{\"workerStartupError\":\"" << eve::dev::mcpJsonEscape(message) << "\"}" << std::endl;
        return code;
    };
    try {
        std::string gameDir = path;
        {
            std::error_code ec;
            if (path.empty() || path == ".")
                gameDir = std::filesystem::current_path(ec).string();
            else
                gameDir = std::filesystem::absolute(path, ec).string();
            if (ec) gameDir = path;
        }

        if (!gameDir.empty() && gameDir != ".") {
            std::error_code ec;
            std::filesystem::current_path(gameDir, ec);
            if (ec) {
                return hostFailure("Cannot chdir to project path '" + gameDir + "': " + ec.message(), 2);
            }
        }

        Runtime runtime(2048, ssq::Libs::ALL);
        runtime.initialize();
        runtime.vm().setPrintFunc(&hostPrintFunc, &hostPrintFunc);

        // Mount the project for PhysFS so script file APIs / editors/ resolve.
        // Optional for the headless host: keep running when the environment
        // cannot initialize PhysFS (sandboxed/CI shells), scripts just lose
        // the PhysFS-backed file API.
        eve::filesystem::Filesystem* projectFs = nullptr;
        try {
            projectFs = eve::filesystem::Filesystem::create();
            if (projectFs) {
                std::error_code ec;
                auto            cwd = std::filesystem::current_path(ec);
                if (!ec) {
                    try {
                        projectFs->setSource(cwd.string());
                    } catch (...) {
                    }
                }
            }
            eve::filesystem::physfs::installScriptFileApi(runtime.vm());
        } catch (const std::exception& e) {
            std::cerr << "eve mcp: filesystem mount skipped (" << e.what() << ")" << std::endl;
        }

        // DevTools: attach the VM so eve_eval / eve_run_script / snapshot work;
        // expose eve.dev. No statement-level local sampling (host is a service).
        auto& dt = eve::dev::DevTool::instance();
        dt.attach(runtime, /*sampleLocals=*/false);
        dt.exposeScriptApi(runtime.vm());

        // Match load.nut's manifest order: requireAll() alone iterates an
        // unordered registry and can construct editor consumers before their
        // command/capability providers. Reuse the existing generated script
        // manifest instead of maintaining a second native dependency list.
        const auto moduleBootstrap = runtime.compileSource(std::string(module_list_content) + R"(
                if (eve._bindAllNativeClasses() < 0)
                    throw "failed to bind native module classes";
                foreach (entry in eve_modules) eve[entry.cls]();
            )",
                                                           "mcp_modules.nut");
        runtime.execute(moduleBootstrap);
        // Registered native-only modules have no script slot in the manifest.

        eve::ModuleManager::requireAll();

        // Editor host: JSON Views <-> Squirrel ViewModel binding + window/render.
        auto* host = eve::cap::query<eve::IEditorHost>();
        if (host) {
            host->start(runtime.vm(), gameDir, /*allowWindow=*/true);
            host->exposeScriptApi(runtime.vm());
        } else {
            return hostFailure("eve mcp: editor host unavailable (ui module missing)", 3);
        }

        // Unlike `eve run`, the MCP host does not execute load.nut. Start the
        // same project watcher here and route editor/host scripts through the
        // EditorHost while other assets keep using the shared asset reloaders.
        auto* hot = eve::ModuleManager::getInstance<eve::filesystem::HotReload>("HotReload");
        const int watchCount = projectFs && hot ? hot->watchTree(".") : 0;
        host->setHotReloadWatchCount(watchCount);
        if (std::filesystem::is_regular_file(std::filesystem::path(gameDir) / "mcp.nut")) {
            const std::string initial = host->reloadResource("mcp.nut");
            if (initial.rfind("error:", 0) == 0)
                std::cerr << "MCP host script load failed: " << initial << std::endl;
        }
        std::cerr << "MCP hot-reload: watching " << watchCount << " path(s)" << std::endl;

        auto& mcp = dt.mcp();
        mcp.setGameRoot(gameDir);

        if (port > 0) {
            const int bound = dt.startMcp(static_cast<uint16_t>(port));
            if (bound <= 0) {
                std::cerr << "Failed to start MCP server on port " << port << std::endl;
                return 3;
            }
            std::cerr << "MCP listening on 127.0.0.1:" << bound
                      << " (newline JSON-RPC; use tools/eve-mcp for Cursor stdio)" << std::endl;
        } else {
            if (!mcp.listenStdio()) {
                return hostFailure("Failed to start stdio MCP transport", 3);
            }
            std::cerr << "MCP stdio transport ready (headless editor host; project=" << gameDir
                      << ")" << std::endl;
        }

        transportReady = true;
        std::map<std::string, std::chrono::steady_clock::time_point> pendingReloads;
        constexpr auto reloadDebounce = std::chrono::milliseconds(100);
        while (!host->exitRequested()) {
            dt.poll();  // drains MCP requests on the main thread
            if (projectFs) {
                while (true) {
                    const std::string kind = projectFs->pollWatch();
                    if (kind.empty()) break;
                    if (kind != "modified" && kind != "added" && kind != "movedTo") continue;
                    std::string changed = projectFs->getLastWatchPath();
                    changed = eve::filesystem::HotReload::normalizePath(std::move(changed));
                    if (!changed.empty()) pendingReloads[changed] = std::chrono::steady_clock::now();
                }
            }
            const auto now = std::chrono::steady_clock::now();
            for (auto it = pendingReloads.begin(); it != pendingReloads.end();) {
                if (now - it->second < reloadDebounce) {
                    ++it;
                    continue;
                }
                const std::string changed = it->first;
                if (isEditorHostResource(changed)) {
                    const std::string result = host->reloadResource(changed);
                    std::cerr << "MCP hot-reload: " << changed << ": " << result << std::endl;
                } else if (hot && hot->tryReload(changed)) {
                    std::cerr << "MCP hot-reload asset: " << changed << std::endl;
                }
                it = pendingReloads.erase(it);
            }
            host->frame();
            if (mcp.transport() == eve::dev::McpServer::Transport::Stdio &&
                mcp.stdinClosed()) {
                std::cerr << "MCP stdio closed; host exiting" << std::endl;
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }

        host->stop();
        dt.detach();
        return 0;
    } catch (const std::exception& e) {
        return hostFailure(std::string("eve mcp failed: ") + e.what(), 3);
    }
#endif
}

}  // namespace eve::cmd
