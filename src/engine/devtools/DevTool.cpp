#include "devtools/DevTool.hpp"
#include "common/StringMapInstances.h"
#include "devtools/McpFrameCapture.hpp"

#include "devtools/AiPanel.hpp"
#include "devtools/ConsolePanel.hpp"
#include "devtools/FrameStatsPanel.hpp"
#include "devtools/GameWorldContext.hpp"
#include "devtools/McpDevBridge.hpp"
#include "devtools/McpScriptTools.hpp"
#include "devtools/McpServer.hpp"
#include "devtools/ReloadSession.h"
#include "devtools/RenderVision.hpp"
#include "devtools/ScenarioRecorder.h"
#include "devtools/SoftRestart.hpp"

#include "common/Diagnostic.h"
#include "common/Module.h"
#include "common/GameplayControlJson.h"
#include "common/RenderTrace.h"
#include "common/Runtime.h"
#include "common/ScriptError.h"
#include "common/Status.h"
#include "common/SquirrelBinding.h"
#include "common/Value.h"
#include "platform_event/PlatformEvent.h"

#include <Poco/JSON/Parser.h>
#include <simplesquirrel/simplesquirrel.hpp>
#include <squirrel.h>

#include <algorithm>
#include <cstring>
#include <sstream>
#include <string>
#include <vector>

namespace eve::dev {
namespace {

thread_local DevTool* g_active = nullptr;

std::string describeSqValue(HSQUIRRELVM vm, SQInteger idx) {
    const SQObjectType t = sq_gettype(vm, idx);
    switch (t) {
        case OT_NULL:
            return "null";
        case OT_INTEGER: {
            SQInteger v = 0;
            sq_getinteger(vm, idx, &v);
            return "i:" + std::to_string(static_cast<long long>(v));
        }
        case OT_FLOAT: {
            SQFloat v = 0;
            sq_getfloat(vm, idx, &v);
            return "f:" + std::to_string(static_cast<double>(v));
        }
        case OT_BOOL: {
            SQBool v = SQFalse;
            sq_getbool(vm, idx, &v);
            return v ? "b:1" : "b:0";
        }
        case OT_STRING: {
            const SQChar* s = nullptr;
            sq_getstring(vm, idx, &s);
            return std::string("s:") + (s ? s : "");
        }
        case OT_TABLE:
            return "table";
        case OT_ARRAY:
            return "array";
        case OT_USERDATA:
            return "userdata";
        case OT_CLOSURE:
            return "closure";
        case OT_NATIVECLOSURE:
            return "native";
        case OT_GENERATOR:
            return "generator";
        case OT_USERPOINTER:
            return "userpointer";
        case OT_THREAD:
            return "thread";
        case OT_CLASS:
            return "class";
        case OT_INSTANCE:
            return "instance";
        case OT_WEAKREF:
            return "weakref";
        default:
            return "other";
    }
}

void nativeDebugHook(HSQUIRRELVM v, SQInteger type, const SQChar* sourcename, SQInteger line,
                     const SQChar* funcname) {
    if (!g_active) return;
    g_active->handleDebugEvent(v, static_cast<int>(type), sourcename ? sourcename : "",
                               static_cast<int>(line), funcname ? funcname : "");
}

/** Runtime error handler: captures the live stack; notifies DevTool when needed. */
SQInteger runtimeErrorHook(HSQUIRRELVM v) {
    if (!g_active) return 0;
    // Capture while the throw-site stack is still intact (including caught
    // throws when sq_notifyallexceptions is on).
    eve::script::ScriptErrorContext ctx = eve::script::captureScriptError(v);
    // When attached through Runtime, uncaught errors are reported by the
    // Runtime error sink after unwind. Notifying here as well would treat
    // expected catches (file_exists, migrate_instance) as debugger errors.
    if (g_active->isRuntimeBound()) {
        eve::script::setLastScriptError(v, std::move(ctx));
        return 0;
    }
    const std::string msg = ctx.empty() ? std::string("script error")
                                        : eve::script::formatScriptError(ctx);
    try {
        g_active->notifyError(msg);
    } catch (...) {
    }
    ctx.reported = true;
    eve::script::setLastScriptError(v, std::move(ctx));
    return 0;
}

SourceLoc stackTopLoc(HSQUIRRELVM vm) {
    SourceLoc loc;
    SQStackInfos si;
    if (SQ_SUCCEEDED(sq_stackinfos(vm, 1, &si))) {
        if (si.source) loc.source = si.source;
        loc.line = static_cast<int>(si.line);
        if (si.funcname) loc.function = si.funcname;
    }
    return loc;
}

}  // namespace

DevTool& DevTool::instance() {
    static DevTool inst;
    return inst;
}

void DevTool::attach(ssq::VM& vm, bool sampleLocals) { attach(vm.getHandle(), sampleLocals); }

void DevTool::attach(eve::Runtime& runtime, bool sampleLocals) {
    attach(runtime.vm(), sampleLocals);
    runtime_ = &runtime;
    // Capture throw-site stacks for try/catch so reportError / lastScriptError
    // can surface the original site (load.nut pattern). Safe here because the
    // Runtime-bound error hook only stashes context and does not notify/pause.
    sq_notifyallexceptions(runtime.handle(), SQTrue);
    // Route Runtime-boundary errors into the slicer/report. The VM error hook
    // only captures the stack when this Runtime sink is bound; this handler
    // reports compile / reflect / unload failures and uncaught execute errors
    // exactly once.
    runtime.setErrorHandler([this](const eve::ScriptException& error) {
        if (error.reported()) return;
        try {
            notifyError(error.what());
        } catch (...) {
        }
    });
}

void DevTool::installRenderTracer() {
    renderFlow_.clear();
    eve::debug::setRenderTracer(&renderFlow_);
    renderTraceEnabled_ = true;
}

void DevTool::uninstallRenderTracer() {
    if (eve::debug::renderTracer() == &renderFlow_) eve::debug::setRenderTracer(nullptr);
    renderTraceEnabled_ = false;
}

void DevTool::enableRenderTrace(bool on) {
    if (on)
        installRenderTracer();
    else
        uninstallRenderTracer();
}

void DevTool::attach(HSQUIRRELVM vm, bool sampleLocals) {
    if (!vm) return;
    // Drop script tools registered against another VM *before* touching it: if
    // that VM went away without detach(), its memory is freed and sq_release
    // into it would corrupt the heap. Passing the incoming VM as the owner means
    // nothing is released here, only discarded.
    clearScriptTools(vm);
    detach();
    vm_           = vm;
    sampleLocals_ = sampleLocals;
    graph_.clear();
    localSnap_.clear();
    lastReport_.clear();
    lastError_.clear();
    lastSlice_ = {};

    Debugger::instance().attach(vm);
    Debugger::instance().setCallGraph(&graph_);
    Debugger::instance().setPump([this]() { pumpWhilePaused(); });

    sq_enabledebuginfo(vm_, SQTrue);
    // Do not enable sq_notifyallexceptions here. With notify-all + break-on-error,
    // this hook would pause on every caught throw before script catch/reportError
    // runs (double pause → hung script thread → flaky teardown SEGFAULT in
    // devtools.dap.caughtErrorPausesAtReportSite). Runtime::installErrorHandler
    // already turns notify-all on for production VMs; attach(Runtime&) keeps it.
    sq_setnativedebughook(vm_, nativeDebugHook);
    // Route uncaught script errors into the debugger (break-on-error aware).
    sq_newclosure(vm_, runtimeErrorHook, 0);
    sq_seterrorhandler(vm_);
    g_active = this;
    installRenderTracer();

    ConsolePanel::instance().attach(vm_);
    ConsolePanel::instance().addLog("info", "DevTools attached");
}

void DevTool::detach() {
    ScenarioRecorder::instance().cancel();
    // Handlers registered by project scripts live in this VM; drop them while it
    // is still valid so the references are released, not leaked.
    clearScriptTools(vm_);
    if (runtime_) {
        runtime_->setErrorHandler({});
        runtime_ = nullptr;
    }
    stopDap();
    stopMcp();
    Debugger::instance().setCallGraph(nullptr);
    Debugger::instance().detach();
    if (vm_) {
        sq_setnativedebughook(vm_, nullptr);
        // Leave debuginfo enabled; harmless for subsequent runs on same VM.
    }
    if (g_active == this) g_active = nullptr;
    ConsolePanel::instance().detach();
    vm_ = nullptr;
    localSnap_.clear();
    lastReport_.clear();
    lastError_.clear();
    lastSlice_ = {};
    uninstallRenderTracer();
}

int DevTool::startDap(uint16_t port) { return DebugAdapter::instance().listen(port); }

void DevTool::stopDap() { DebugAdapter::instance().stop(); }

int DevTool::startMcp(uint16_t port) { return McpServer::instance().listen(port); }

void DevTool::stopMcp() { McpServer::instance().stop(); }

McpServer& DevTool::mcp() { return McpServer::instance(); }

AiPanel& DevTool::ai() { return AiPanel::instance(); }

ConsolePanel& DevTool::console() { return ConsolePanel::instance(); }

FrameStatsPanel& DevTool::frameStats() { return FrameStatsPanel::instance(); }

void DevTool::poll() {
    DebugAdapter::instance().poll();
    McpServer::instance().poll();
}

void DevTool::drawAiPanel() { AiPanel::instance().drawImGui(); }

void DevTool::drawConsolePanel() { ConsolePanel::instance().drawImGui(); }

void DevTool::drawFrameStatsPanel() { FrameStatsPanel::instance().drawImGui(); }

void DevTool::exposeScriptApi(ssq::VM& vm) {
    try {
        ssq::Table eveTbl = vm.find("eve").toTable();
        ssq::Table dev    = eveTbl.addTable("dev");
        // Project-script MCP export surface (eve.mcp.tool/remove/tools/clear).
        exposeMcpScriptApi(vm);

        dev.addFunc("pause", [this]() {
            debugger().pause(PauseReason::PauseKey);
            dap().notifyStopped(PauseReason::PauseKey, debugger().pauseLocation());
        });
        // Note: Squirrel reserves `resume` (generators) and `continue` (loops),
        // so the script binding cannot be named either of those.
        dev.addFunc("continueRun", [this]() {
            debugger().resume();
            dap().notifyContinued();
        });
        dev.addFunc("togglePause", [this]() {
            if (debugger().isPaused()) {
                debugger().resume();
                dap().notifyContinued();
            } else {
                debugger().pause(PauseReason::PauseKey);
                dap().notifyStopped(PauseReason::PauseKey, debugger().pauseLocation());
            }
        });
        dev.addFunc("isPaused", [this]() { return debugger().isPaused(); });
        dev.addFunc("stepFrame", [this]() {
            debugger().stepFrame();
            dap().notifyContinued();
        });
        // stepInto / stepOver / stepOut — primary script stepping (DAP F11 / F10 / Shift+F11).
        dev.addFunc("stepInto", [this]() {
            debugger().stepInto();
            dap().notifyContinued();
        });
        dev.addFunc("stepOver", [this]() {
            debugger().stepOver();
            dap().notifyContinued();
        });
        dev.addFunc("stepOut", [this]() {
            debugger().stepOut();
            dap().notifyContinued();
        });
        // Historical alias for stepInto.
        dev.addFunc("stepLine", [this]() {
            debugger().stepLine();
            dap().notifyContinued();
        });
        // Convenience: stepOver when mid-script, else one frame.
        dev.addFunc("step", [this]() {
            debugger().step();
            dap().notifyContinued();
        });
        dev.addFunc("shouldRunUpdate", [this]() { return debugger().shouldRunUpdate(); });
        dev.addFunc("notifyFrameDone", [this]() {
            const bool wasStep = debugger().mode() == RunMode::StepFrame;
            debugger().notifyFrameDone();
            if (wasStep || debugger().isPaused())
                dap().notifyStopped(debugger().lastPauseReason(), debugger().pauseLocation());
        });
        dev.addFunc("samplePresentedCapture", &samplePresentedCaptureObservation);
        dev.addFunc("poll", [this]() { poll(); });

        dev.addFunc("setBreakpoint", [this](std::string source, int line, std::string condition) {
            return debugger().setBreakpoint(std::move(source), line, true, std::move(condition));
        });
        dev.addFunc("clearBreakpoint", [this](std::string source, int line) {
            return debugger().clearBreakpoint(std::move(source), line);
        });
        dev.addFunc("clearBreakpoints", [this]() { debugger().clearBreakpoints(); });

        dev.addFunc("addWatch", [this](std::string expr) { debugger().addWatch(std::move(expr)); });
        dev.addFunc("removeWatch", [this](std::string expr) { return debugger().removeWatch(expr); });
        dev.addFunc("clearWatches", [this]() { debugger().clearWatches(); });
        dev.addFunc("eval", [this](std::string expr) {
            auto info = debugger().evaluate(expr);
            return info.value;
        });
        dev.addFunc("reportError", [this](std::string msg) {
            return notifyError(msg.empty() ? std::string("script error") : std::move(msg));
        });
        dev.addFunc("setBreakOnError", [this](bool on) { debugger().setBreakOnError(on); });
        dev.addFunc("breakOnError", [this]() { return debugger().breakOnError(); });
        dev.addFunc("setBreakpointsEnabled", [this](bool on) {
            debugger().setBreakpointsEnabled(on);
        });
        dev.addFunc("breakpointsEnabled", [this]() { return debugger().breakpointsEnabled(); });
        dev.addFunc("lastError", [this]() { return lastError(); });
        dev.addFunc("profileReport", [this]() { return formatProfileReport(); });
        dev.addFunc("profileClear", [this]() { profileClear(); });
        dev.addFunc("registerSource", [this](std::string name, std::string content) {
            dap().registerSource(std::move(name), std::move(content));
        });

        dev.addFunc("markStateRoot",
                    [](std::string name) { Snapshot::instance().markRoot(std::move(name)); });
        dev.addFunc("unmarkStateRoot",
                    [](std::string name) { Snapshot::instance().unmarkRoot(name); });
        dev.addFunc("markTransientStateRoot",
                    [](std::string name) { Snapshot::instance().markTransientRoot(std::move(name)); });
        dev.addFunc("unmarkTransientStateRoot",
                    [](std::string name) { Snapshot::instance().unmarkTransientRoot(name); });
        dev.addFunc("clearStateRoots", []() { Snapshot::instance().clearRoots(); });
        dev.addFunc("stateRoots", [this]() { return snapshot().rootsFor(vm_); });
        dev.addFunc("transientStateRoots", []() { return Snapshot::instance().transientRoots(); });
        // After scripts initialize configured game systems, publish a runtime
        // world brief so MCP Discover can report what is live (not on-disk prose).
        const HSQUIRRELVM handle = vm.getHandle();
        dev.addFunc("publishWorldContext", [handle](ssq::Object world) {
            auto value = script::valueFromSquirrel(world);
            if (!value) return script::projectStatusResult(handle, value.status());
            return script::projectResult(handle, publishWorldContext(std::move(value).takeValue()));
        });
        dev.addFunc("clearWorldContext", []() { clearWorldContext(); });
        dev.addFunc("hasWorldContext", []() { return hasWorldContext(); });
        dev.addFunc("worldContext", [handle]() {
            const Value* world = runtimeWorldContext();
            if (!world)
                return script::projectStatusResult(
                    handle, Status::failure(Diagnostic::error(DiagnosticCode::NotFound, "no runtime world context",
                                                              "worldContext")));
            return script::projectStatusResult(handle, Status::success(), *world);
        });
        dev.addFunc("gameWorldSnapshot", [handle]() {
            return script::projectResult(handle, liveGameWorldSnapshot(), [](Value value) { return value; });
        });
        auto markSnapshotPause = [this]() {
            if (!debugger().isPaused()) return;
            debugger().pauseAt(PauseReason::Snapshot, debugger().pauseLocation());
            debugger().refreshWatches();
            dap().notifyStopped(PauseReason::Snapshot, debugger().pauseLocation(),
                                "snapshot restored");
        };
        dev.addFunc("saveSnapshot", [this](std::string path) {
            std::string err;
            const bool  ok = snapshot().saveFile(vm_, path, &err);
            if (!ok) return std::string("error:") + err;
            return std::string("ok");
        });
        dev.addFunc("loadSnapshot", [this, markSnapshotPause](std::string path) {
            std::string err;
            const bool  ok = snapshot().loadFile(vm_, path, &err);
            if (!ok) return std::string("error:") + err;
            markSnapshotPause();
            return std::string("ok");
        });
        dev.addFunc("captureSnapshot", [this]() {
            std::string err;
            return snapshot().capture(vm_, &err);
        });
        dev.addFunc("restoreSnapshot", [this, markSnapshotPause](std::string json) {
            std::string err;
            const bool  ok = snapshot().restore(vm_, json, &err);
            if (!ok) return std::string("error:") + err;
            markSnapshotPause();
            return std::string("ok");
        });
        dev.addFunc("beginStateReload", [this]() {
            std::string err;
            if (!ReloadSession::instance().begin(vm_, &err)) return std::string("error:") + err;
            return std::string("");
        });
        dev.addFunc("commitStateReload", [this]() {
            std::string err;
            if (!ReloadSession::instance().commit(vm_, &err)) return std::string("error:") + err;
            return std::string("");
        });
        dev.addFunc("abortStateReload", [this]() {
            std::string err;
            if (!ReloadSession::instance().abort(vm_, &err)) return std::string("error:") + err;
            return std::string("");
        });
        // Soft restart: reset native providers / re-run init without dropping
        // ResourceManager. MCP eve_restart is the agent-facing entry; scripts
        // can also call these helpers from eve_before_restart hooks.
        dev.addFunc("resetNativeState", []() {
            return static_cast<int>(resetNativeStateProviders());
        });
        dev.addFunc("resourceCacheCount", []() {
            return static_cast<int>(resourceCacheCount());
        });
        // Parameter must not be named args*/argN — binding-contract codegen
        // treats those as unresolved placeholders and fails the build.
        dev.addFunc("softRestart", [this](std::string requestJson, bool reloadScripts) {
            SoftRestartRequest request;
            request.reloadScripts = reloadScripts;
            if (!requestJson.empty()) {
                try {
                    Poco::JSON::Parser parser;
                    auto               parsed = parser.parse(requestJson);
                    request.args              = parsed.extract<Poco::JSON::Object::Ptr>();
                } catch (const std::exception& e) {
                    return std::string("error: invalid request JSON: ") + e.what();
                } catch (...) {
                    return std::string("error: invalid request JSON");
                }
            }
            auto result = executeSoftRestart(vm_, std::move(request));
            if (!result) {
                const auto& status = result.status();
                const auto* diag   = status.primaryDiagnostic();
                return std::string("error:") +
                       (diag && !diag->message().empty() ? diag->message()
                                                         : std::string(statusCodeName(status.code())));
            }
            const SoftRestartReport& report = result.value();
            return std::string("ok:resources=") + std::to_string(report.resourceCountAfter) +
                   ":scripts=" + (report.scriptsReloaded ? "1" : "0");
        });

        // ---- state-driven bug reproduction (baseline snapshot + step replay) ----
        dev.addFunc("beginScenario", [this]() {
            std::string err;
            if (!ScenarioRecorder::instance().begin(vm_, &err))
                return std::string("error:") + err;
            return std::string("ok");
        });
        dev.addFunc("scenarioFrame", []() { ScenarioRecorder::instance().markFrame(); });
        dev.addFunc("scenarioRecording",
                    []() { return ScenarioRecorder::instance().recording(); });
        dev.addFunc("endScenario", [](std::string path) {
            std::string err;
            if (!ScenarioRecorder::instance().end(path, &err))
                return std::string("error:") + err;
            return std::string("ok");
        });
        dev.addFunc("cancelScenario", []() { ScenarioRecorder::instance().cancel(); });
        dev.addFunc("beginReplay", [this](std::string path) {
            std::string err;
            if (!ScenarioRecorder::instance().beginReplay(vm_, path, &err))
                return std::string("error:") + err;
            return std::string("ok");
        });
        dev.addFunc("replayFrame", []() { return ScenarioRecorder::instance().stageFrame(); });
        dev.addFunc("replayRemaining",
                    []() { return ScenarioRecorder::instance().framesRemaining(); });
        dev.addFunc("replayErrorReport",
                    []() { return ScenarioRecorder::instance().errorReport(); });
        dev.addFunc("gameplay", [](const std::string& requestJson) {
            auto result = eve::executeGameplayControlJson(requestJson);
            return result ? std::move(result).takeValue()
                          : std::string("error:") + result.status().describe();
        });

        // AI / MCP surface (DevTools panel + agent session log).
        ssq::Table ai = dev.addTable("ai");
        ai.addFunc("status", []() { return AiPanel::instance().statusLine(); });
        ai.addFunc("isVisible", []() { return AiPanel::instance().isVisible(); });
        ai.addFunc("setVisible", [](bool on) { AiPanel::instance().setVisible(on); });
        ai.addFunc("toggleVisible", []() { AiPanel::instance().toggleVisible(); });
        ai.addFunc("note", [](std::string text) {
            AiPanel::instance().addNote(std::move(text));
            return std::string("ok");
        });
        ai.addFunc("log", []() { return AiPanel::instance().formatLog(64); });
        ai.addFunc("clearLog", []() { AiPanel::instance().clearLog(); });
        ai.addFunc("mcpPort", []() { return AiPanel::instance().mcpPort(); });
        ai.addFunc("mcpConnected", []() { return AiPanel::instance().mcpConnected(); });
        ai.addFunc("draw", [this]() { drawAiPanel(); });

        // Runtime console / log / REPL surface.
        ssq::Table consoleTbl = dev.addTable("console");
        consoleTbl.addFunc("log", [](std::string text) {
            ConsolePanel::instance().addLog("info", std::move(text));
            return std::string("ok");
        });
        consoleTbl.addFunc("info", [](std::string text) {
            ConsolePanel::instance().addInfo(std::move(text));
            return std::string("ok");
        });
        consoleTbl.addFunc("warn", [](std::string text) {
            ConsolePanel::instance().addWarn(std::move(text));
            return std::string("ok");
        });
        consoleTbl.addFunc("error", [](std::string text) {
            ConsolePanel::instance().addError(std::move(text));
            return std::string("ok");
        });
        consoleTbl.addFunc("debug", [](std::string text) {
            ConsolePanel::instance().addLog("debug", std::move(text));
            return std::string("ok");
        });
        consoleTbl.addFunc("eval", [this](std::string expr) { return console().eval(std::move(expr)); });
        consoleTbl.addFunc("clear", []() {
            ConsolePanel::instance().clear();
            return std::string("ok");
        });
        consoleTbl.addFunc("recent", [](int n) {
            const auto lines = ConsolePanel::instance().recent(
                static_cast<size_t>(n > 0 ? n : 64));
            std::vector<std::string> out;
            out.reserve(lines.size());
            for (const auto& l : lines) out.push_back("[" + l.timestamp + "] " + l.level + " | " + l.text);
            return out;
        });
        consoleTbl.addFunc("format", [](int n) {
            return ConsolePanel::instance().format(static_cast<size_t>(n > 0 ? n : 64));
        });
        consoleTbl.addFunc("isVisible", []() { return ConsolePanel::instance().isVisible(); });
        consoleTbl.addFunc("setVisible", [](bool on) { ConsolePanel::instance().setVisible(on); });
        consoleTbl.addFunc("toggleVisible", []() { ConsolePanel::instance().toggleVisible(); });
        consoleTbl.addFunc("draw", [this]() { drawConsolePanel(); });

        // FPS / frame-time overlay (sampled from load.nut each frame).
        ssq::Table statsTbl = dev.addTable("stats");
        statsTbl.addFunc("sample", [](float dt) {
            FrameStatsPanel::instance().sample(dt);
            return std::string("ok");
        });
        statsTbl.addFunc("setEntityCount", [](int n) {
            FrameStatsPanel::instance().setEntityCount(n);
            return std::string("ok");
        });
        statsTbl.addFunc("clearEntityCount", []() {
            FrameStatsPanel::instance().clearEntityCount();
            return std::string("ok");
        });
        statsTbl.addFunc("fps", []() { return FrameStatsPanel::instance().fps(); });
        statsTbl.addFunc("frameMs", []() { return FrameStatsPanel::instance().frameMs(); });
        statsTbl.addFunc("entityCount", []() { return FrameStatsPanel::instance().entityCount(); });
        statsTbl.addFunc("hasEntityCount", []() { return FrameStatsPanel::instance().hasEntityCount(); });
        statsTbl.addFunc("format", []() { return FrameStatsPanel::instance().format(); });
        statsTbl.addFunc("isVisible", []() { return FrameStatsPanel::instance().isVisible(); });
        statsTbl.addFunc("setVisible", [](bool on) { FrameStatsPanel::instance().setVisible(on); });
        statsTbl.addFunc("toggleVisible", []() { FrameStatsPanel::instance().toggleVisible(); });
        statsTbl.addFunc("draw", [this]() { drawFrameStatsPanel(); });

        // Native binding is arity-3; keep `setBreakpoint(file, line)` working.
        ssq::Script bpWrap = vm.compileSource(
            "local _setBreakpoint = eve.dev.setBreakpoint\n"
            "eve.dev.setBreakpoint = function(source, line, condition = \"\") {\n"
            "    return _setBreakpoint(source, line, condition)\n"
            "}\n");
        vm.run(bpWrap);
    } catch (...) {
        // If eve table missing, skip — attach still useful for C++/DAP/MCP.
    }
}

void DevTool::handleDebugEvent(HSQUIRRELVM vm, int type, const char* source, int line,
                               const char* funcname) {
    SourceLoc loc;
    loc.source   = source ? source : "";
    loc.line     = line;
    loc.function = funcname ? funcname : "";

    // Squirrel passes 'l' / 'c' / 'r' as event type characters.
    switch (type) {
        case 'c':
            loc.function = Debugger::instance().onCall(loc);
            localSnap_.erase(static_cast<int>(graph_.currentStack().size()));
            profileCall(loc.function);
            break;
        case 'r':
            Debugger::instance().onReturn(loc);
            // Drop snapshot for the frame that just returned.
            localSnap_.erase(static_cast<int>(graph_.currentStack().size()) + 1);
            profileReturn();
            break;
        case 'l':
            graph_.onLine(loc);
            profileLine(loc.function);
            if (sampleLocals_) sampleFrameLocals(vm, loc);
            if (Debugger::instance().onScriptLine(loc)) {
                dap().notifyStopped(Debugger::instance().lastPauseReason(), loc);
                Debugger::instance().refreshWatches();
                Debugger::instance().waitWhilePaused([this]() { pumpWhilePaused(); });
            }
            break;
        default:
            break;
    }
}

void DevTool::handleDebugHotkey(const std::string& key) {
    if (key.empty()) return;
    Debugger& dbg = debugger();
    if (key == "F5") {
        if (!dbg.isPaused()) return;
        dbg.resume();
        dap().notifyContinued();
        return;
    }
    if (key == "F10") {
        if (!dbg.isPaused()) return;
        dbg.stepOver();
        dap().notifyContinued();
        return;
    }
    if (key == "F11") {
        if (!dbg.isPaused()) return;
        dbg.stepInto();
        dap().notifyContinued();
        return;
    }
    if (key == "F8") {
        if (!dbg.isPaused()) return;
        dbg.stepFrame();
        dap().notifyContinued();
        return;
    }
    if (key == "Pause") {
        // Already inside a script pause — Pause resumes (toggle).
        if (!dbg.isPaused()) return;
        dbg.resume();
        dap().notifyContinued();
    }
}

void DevTool::pumpWhilePaused() {
    poll();  // DAP continue / next / pause

    auto* ev = eve::ModuleManager::getInstance<eve::platform_event::PlatformEvent>("PlatformEvent");
    if (!ev) return;
    ev->pump();

    // Consume debug hotkeys so F5/F8/F10/F11 work while blocked in the line hook;
    // re-queue everything else for the main loop after resume.
    std::vector<std::unique_ptr<eve::platform_event::Message>> keep;
    while (auto msg = ev->pollOwned()) {
        bool handled = false;
        if (msg->name == "keypressed" && !msg->args.empty() &&
            msg->args[0].type == eve::platform_event::Variant::Type::String) {
            const std::string& key = msg->args[0].s;
            if (key == "F5" || key == "F8" || key == "F10" || key == "F11" || key == "Pause") {
                handleDebugHotkey(key);
                handled = true;
            }
        }
        if (!handled) keep.push_back(std::move(msg));
    }
    for (auto& msg : keep) ev->push(std::move(msg));
}

void DevTool::sampleFrameLocals(HSQUIRRELVM vm, const SourceLoc& loc) {
    if (!vm) return;
    const int depth = static_cast<int>(graph_.currentStack().size());
    auto&     prev  = localSnap_[depth];
    std::unordered_map<std::string, std::string> cur;

    // Level 0 = current script frame. The native debug hook is invoked as a
    // direct C call (no CallInfo pushed), so the top of the Squirrel call
    // stack is the script frame that triggered the line event.
    const SQUnsignedInteger level = 0;
    for (SQUnsignedInteger n = 0;; ++n) {
        const SQInteger top = sq_gettop(vm);
        const SQChar*   name = sq_getlocal(vm, level, n);
        if (!name) {
            sq_settop(vm, top);
            break;
        }
        const std::string key(name);
        // Skip temporaries / this binding noise if desired; keep "this" for OO flow.
        const std::string val = describeSqValue(vm, -1);
        sq_settop(vm, top);

        cur[key] = val;
        auto it  = prev.find(key);
        if (it == prev.end() || it->second != val) {
            // First sighting or value change ⇒ definition for the data-flow graph.
            graph_.onDef(loc, key);
        }
    }
    prev.swap(cur);
}

SliceResult DevTool::analyzeError(const std::string& errorMessage,
                                  const std::vector<std::string>& hintVars) const {
    SliceCriterion c;
    c.variables = hintVars;

    if (vm_) {
        SQStackInfos si;
        if (SQ_SUCCEEDED(sq_stackinfos(vm_, 1, &si))) {
            if (si.source) c.loc.source = si.source;
            c.loc.line = static_cast<int>(si.line);
            if (si.funcname) c.loc.function = si.funcname;
        } else {
            c.loc = stackTopLoc(vm_);
        }
    }

    // Prefer last recorded line if stackinfos unavailable.
    if (c.loc.empty() && !graph_.events().empty()) {
        const auto ev = graph_.events();
        for (size_t i = ev.size(); i-- > 0;) {
            if (ev[i].kind == TraceKind::Line || ev[i].kind == TraceKind::Use ||
                ev[i].kind == TraceKind::Def) {
                c.loc = ev[i].loc;
                break;
            }
        }
    }

    (void)errorMessage;
    return graph_.sliceBackward(c);
}

std::string DevTool::formatError(const std::string& errorMessage,
                                 const std::vector<std::string>& hintVars) const {
    SliceCriterion c;
    c.variables = hintVars;
    if (vm_) {
        SQStackInfos si;
        if (SQ_SUCCEEDED(sq_stackinfos(vm_, 1, &si))) {
            if (si.source) c.loc.source = si.source;
            c.loc.line = static_cast<int>(si.line);
            if (si.funcname) c.loc.function = si.funcname;
        }
    }
    if (c.loc.empty() && !graph_.events().empty()) {
        const auto ev = graph_.events();
        for (size_t i = ev.size(); i-- > 0;) {
            if (!ev[i].loc.empty()) {
                c.loc = ev[i].loc;
                break;
            }
        }
    }
    return graph_.formatErrorReport(errorMessage, c);
}

void DevTool::markErrorUses(const SourceLoc& loc,
                            const std::vector<std::string>& hintVars) {
    if (!vm_) return;
    SourceLoc site = loc;
    if (site.empty()) {
        SQStackInfos si;
        if (SQ_SUCCEEDED(sq_stackinfos(vm_, 1, &si))) {
            if (si.source) site.source = si.source;
            site.line = static_cast<int>(si.line);
            if (si.funcname) site.function = si.funcname;
        }
    }
    graph_.onLine(site);

    const SQUnsignedInteger level = 0;
    for (SQUnsignedInteger n = 0;; ++n) {
        const SQInteger top  = sq_gettop(vm_);
        const SQChar*   name = sq_getlocal(vm_, level, n);
        if (!name) {
            sq_settop(vm_, top);
            break;
        }
        const std::string key(name);
        sq_settop(vm_, top);
        if (!hintVars.empty()) {
            bool wanted = false;
            for (const auto& h : hintVars) {
                if (h == key) {
                    wanted = true;
                    break;
                }
            }
            if (!wanted) continue;
        }
        graph_.onUse(site, key);
    }
}

std::string DevTool::notifyError(const std::string& errorMessage,
                                 const std::vector<std::string>& hintVars) {
    SourceLoc site;
    if (vm_) {
        // Prefer the stack captured at throw time. reportError runs from a
        // script catch, so sq_stackinfos(level 1) is the catch site (load.nut)
        // rather than the original throw in main.nut.
        if (const auto* ctx = eve::script::peekLastScriptError(vm_)) {
            if (!ctx->stack.empty() &&
                (errorMessage.find(ctx->message) != std::string::npos ||
                 ctx->message.find(errorMessage) != std::string::npos)) {
                site.source = ctx->source;
                site.line = ctx->line;
                site.function = ctx->function;
            }
        }
        if (site.empty()) {
            SQStackInfos si;
            if (SQ_SUCCEEDED(sq_stackinfos(vm_, 1, &si))) {
                if (si.source) site.source = si.source;
                site.line = static_cast<int>(si.line);
                if (si.funcname) site.function = si.funcname;
            }
        }
    }
    markErrorUses(site, hintVars);
    // Ensure the error is marked on the render flow even if Exception ctor
    // already did (idempotent append of another Error node is fine).
    if (renderTraceEnabled_) renderFlow_.error(errorMessage.c_str());

    std::string report;
    if (vm_ || !graph_.events().empty()) report += formatError(errorMessage, hintVars);
    if (renderTraceEnabled_ && !renderFlow_.events().empty()) {
        if (!report.empty()) report += "\n";
        report += renderFlow_.formatErrorReport(errorMessage);
    }
    if (report.empty()) report = std::string("Error: ") + errorMessage + "\n";
    lastReport_ = report;
    lastError_  = errorMessage;
    lastSlice_  = analyzeError(errorMessage, hintVars);

    // If a scenario is being recorded, pair the failure report + site with it so
    // the dumped scenario becomes a reproducible baseline + input sequence.
    ScenarioRecorder::instance().setErrorInfo(report, site.source + ":" + std::to_string(site.line));

    RenderVision::instance().notifyPending("error", site.source, site.line);
    if (debugger().breakOnError()) {
        // Godot "Break on Error": stop at the reported site. Block inside the
        // hook so the IDE sees a stable frame instead of the next executed line.
        debugger().pauseAt(PauseReason::Exception, site);
        dap().notifyStopped(PauseReason::Exception, site, errorMessage);
        debugger().waitWhilePaused([this]() { pumpWhilePaused(); });
    }

    return lastReport_;
}

bool mcpDevAttached() { return DevTool::instance().isAttached(); }

std::size_t mcpCallgraphEvents() { return DevTool::instance().graph().events().size(); }

std::size_t mcpCallgraphStackDepth() {
    return DevTool::instance().graph().currentStack().size();
}

void DevTool::recordMcpSnippetError(std::string report) {
    lastError_  = report;
    lastReport_ = std::move(report);
    lastSlice_  = {};
}

void mcpRecordSnippetError(std::string report) { DevTool::instance().recordMcpSnippetError(std::move(report)); }

const std::string& mcpLastReport() { return DevTool::instance().lastReport(); }

std::string mcpFormatError(const std::string& message) {
    return DevTool::instance().formatError(message);
}

void DevTool::profileCall(const std::string& func) {
    profStack_.emplace_back(func, std::chrono::steady_clock::now());
}

void DevTool::profileLine(const std::string& func) {
    const auto now = std::chrono::steady_clock::now();
    if (!profStack_.empty()) {
        auto& top = profStack_.back();
        profile_[top.first].ns +=
            std::chrono::duration_cast<std::chrono::nanoseconds>(now - top.second).count();
        top.second = now;
    }
    if (!func.empty()) ++profile_[func].lines;
}

void DevTool::profileReturn() {
    const auto now = std::chrono::steady_clock::now();
    if (profStack_.empty()) return;
    auto& top = profStack_.back();
    profile_[top.first].ns +=
        std::chrono::duration_cast<std::chrono::nanoseconds>(now - top.second).count();
    ++profile_[top.first].calls;
    profStack_.pop_back();
}

std::string DevTool::formatProfileReport() const {
    std::ostringstream oss;
    oss << "function, calls, lines, time_ms\n";
    std::vector<std::pair<std::string, ProfileEntry>> rows(profile_.begin(), profile_.end());
    std::sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) {
        return a.second.ns > b.second.ns;
    });
    for (const auto& [name, e] : rows) {
        oss << name << ", " << e.calls << ", " << e.lines << ", "
            << (static_cast<double>(e.ns) / 1e6) << "\n";
    }
    return oss.str();
}

}  // namespace eve::dev
