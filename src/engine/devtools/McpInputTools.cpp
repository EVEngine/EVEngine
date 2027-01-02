#include "devtools/McpInputTools.hpp"
#include "devtools/McpToolFamilies.hpp"

#include "common/FrameCapture.h"
#include "devtools/McpArgs.hpp"
#include "devtools/McpFrameCapture.hpp"
#include "devtools/McpJson.hpp"
#include "devtools/PlayHost.h"

#include "common/Capability.h"
#include "common/InputInjection.h"
#include "common/MouseButtonId.h"
#include "common/RenderCapture.h"
#include "common/Result.h"
#include "common/Status.h"
#include "common/UIAutomation.h"

#include <Poco/Dynamic/Var.h>
#include <Poco/JSON/Array.h>
#include <Poco/JSON/Object.h>
#include <Poco/JSON/Parser.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <limits>
#include <mutex>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace eve::dev {
namespace {

std::string textPayload(Poco::JSON::Object::Ptr object, bool isError = false) {
    return textContentResult(mcpStringify(Poco::Dynamic::Var(object)), isError);
}

std::string errorPayload(const std::string& message, const std::string& hint = {},
                         const std::vector<std::string>& nextTools = {}) {
    return textPayload(mcpFailureObject(message, hint, false, nextTools), true);
}

std::string unavailablePayload(const char* capability) {
    Poco::JSON::Object::Ptr out = mcpFailureObject(
        std::string(capability) + " is not provided by the loaded modules",
        "Load the platform_event (and graphics for capture) modules, or start a live eve run session", false,
        {"eve_status"});
    out->set("unavailable", capability);
    return textPayload(out);
}

struct PendingBatch {
    std::int64_t id            = 0;
    int          framesLeft    = 0;
    bool         wantCapture   = false;
    std::string  capturePath;
    std::string                           observation;
    std::string                           token;
    std::string                           exportJob;
    Poco::JSON::Object::Ptr               expected;
    std::chrono::steady_clock::time_point captureDeadline{};
    Poco::JSON::Array::Ptr  actions;
    unsigned                nextAction    = 0;
    int                     trailer       = 0;
    bool         done          = false;
    Poco::JSON::Object::Ptr result;
};

std::mutex                g_mu;
std::int64_t              g_nextId = 1;
std::vector<PendingBatch> g_pending;
std::vector<Poco::JSON::Object::Ptr> g_receipts;  // completed results keyed by id in object

Poco::JSON::Object::Ptr findReceipt(std::int64_t id) {
    for (auto& receipt : g_receipts) {
        if (receipt && receipt->has("id") && receipt->getValue<Poco::Int64>("id") == id) return receipt;
    }
    return {};
}

std::string diagnosticMessage(const eve::Status& status) {
    const auto* diag = status.primaryDiagnostic();
    if (diag && !diag->message().empty()) return diag->message();
    return std::string(statusCodeName(status.code()));
}

std::string applyOneAction(Poco::JSON::Object::Ptr action, bool validateOnly) {
    if (!action || !action->has("op")) return "action.op is required";
    std::string op;
    try {
        op = action->get("op").convert<std::string>();
    } catch (...) {
        return "action.op must be a string";
    }

    auto* input = eve::cap::query<eve::IInputInjection>();
    auto* ui    = eve::cap::query<eve::IUIAutomation>();

    if (validateOnly) {
        for (const auto* field : {"key", "text", "host", "widget", "op"})
            if (action->has(field) && !action->get(field).isString()) return std::string(field) + " must be a string";
        for (const auto* field : {"down", "repeat"})
            if (action->has(field) && !action->get(field).isBoolean()) return std::string(field) + " must be boolean";
        for (const auto* field : {"x", "y", "dx", "dy"})
            if (action->has(field) && !action->get(field).isNumeric()) return std::string(field) + " must be numeric";
    }
    if (op == "wait") return {};
    if (op == "key") {
        if (!input) return std::string(eve::IInputInjection::capabilityName) + " unavailable";
        const std::string key = getArgString(action, "key");
        const bool        down = getArgBool(action, "down", true);
        const bool        repeat = getArgBool(action, "repeat", false);
        auto              result = validateOnly ? input->validateKey(key) : input->injectKey(key, down, repeat);
        if (!result) return diagnosticMessage(result.status());
        return {};
    }
    if (op == "mouse_move") {
        if (!input) return std::string(eve::IInputInjection::capabilityName) + " unavailable";
        if (validateOnly) return {};
        auto result = input->injectMouseMove(getArgFloat(action, "x"), getArgFloat(action, "y"),
                                             getArgFloat(action, "dx"), getArgFloat(action, "dy"));
        if (!result) return diagnosticMessage(result.status());
        return {};
    }
    if (op == "mouse_button") {
        if (!input) return std::string(eve::IInputInjection::capabilityName) + " unavailable";
        int button = 1;
        if (action->has("button")) {
            const auto value = action->get("button");
            if (value.isString()) {
                const auto* id = eve::input::findMouseButton(value.extract<std::string>());
                if (!id) return "unknown mouse button; expected left, right, middle, x1 or x2";
                button = id->injection;
            } else {
                if (!value.isInteger() || value < 1 || value > 5) return "mouse button index must be 1..5";
                button = value.convert<int>();
            }
        }
        if (validateOnly) return {};
        auto result = input->injectMouseButton(button, getArgBool(action, "down", true), getArgFloat(action, "x"),
                                               getArgFloat(action, "y"));
        if (!result) return diagnosticMessage(result.status());
        return {};
    }
    if (op == "wheel") {
        if (!input) return std::string(eve::IInputInjection::capabilityName) + " unavailable";
        if (validateOnly) return {};
        auto result = input->injectWheel(getArgFloat(action, "x"), getArgFloat(action, "y", -1.f));
        if (!result) return diagnosticMessage(result.status());
        return {};
    }
    if (op == "text") {
        if (!input) return std::string(eve::IInputInjection::capabilityName) + " unavailable";
        const auto text = getArgString(action, "text");
        if (text.empty()) return "text payload is required";
        if (validateOnly) return {};
        auto result = input->injectText(text);
        if (!result) return diagnosticMessage(result.status());
        return {};
    }
    if (op == "ui_text") {
        if (!action->has("text") || !action->get("text").isString())
            return "ui_text requires explicit string text (empty clears)";
        if (!ui) return std::string(eve::IUIAutomation::capabilityName) + " unavailable";
        const auto widget = getArgString(action, "widget");
        if (widget.empty()) return "ui_text requires widget";
        if (validateOnly) return {};
        auto result = ui->setText(getArgString(action, "host"), widget, getArgString(action, "text"));
        if (!result) return diagnosticMessage(result.status());
        return {};
    }
    if (op == "ui_click") {
        if (!ui) return std::string(eve::IUIAutomation::capabilityName) + " unavailable";
        const std::string host   = getArgString(action, "host");
        const std::string widget = getArgString(action, "widget");
        if (widget.empty()) return "ui_click requires widget";
        if (validateOnly) return {};
        const std::string out = ui->click(host, widget);
        if (out.rfind("error:", 0) == 0) return out.substr(6);
        return {};
    }
    return "unknown action.op '" + op + "' (key|mouse_move|mouse_button|wheel|text|ui_click|ui_text|wait)";
}

using Object = Poco::JSON::Object;

// The frame tool owns GPU leases, asynchronous encoding, and atomic PNG publication.
Object::Ptr frameTool(std::string_view name, Object::Ptr args) {
    Poco::JSON::Parser parser;
    auto               envelope = parser.parse(callInputBatchFrameTool(name, args)).extract<Object::Ptr>();
    auto               text     = envelope->getArray("content")->getObject(0)->getValue<std::string>("text");
    auto               response = parser.parse(text).extract<Object::Ptr>();
    if (envelope->optValue<bool>("isError", false) || getArgString(response, "status") == "failed")
        throw std::runtime_error(getArgString(response, "message", text));
    return response;
}

Object::Ptr projectExpected(Object::Ptr state, Object::Ptr expected) {
    Object::Ptr fields = new Object;
    for (const auto& [key, value] : *expected) {
        if (!state || !state->has(key)) throw std::runtime_error("observation is missing field: " + key);
        fields->set(key, state->get(key));
    }
    return fields;
}

void advanceObservedCapture(PendingBatch& batch) {
    auto&       out  = batch.result;
    Object::Ptr args = new Object;
    try {
        if (batch.token.empty()) {
            Poco::JSON::Array::Ptr buffers = new Poco::JSON::Array;
            buffers->add("final");
            args->set("buffers", buffers);
            args->set("observation", batch.observation);
            batch.token           = frameTool("eve_frame_capture", args)->getValue<std::string>("token");
            batch.captureDeadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
            return;
        }
        if (std::chrono::steady_clock::now() >= batch.captureDeadline)
            throw std::runtime_error("timed out waiting for input capture");
        args->set("token", batch.exportJob.empty() ? batch.token : batch.exportJob);
        auto       report = frameTool("eve_frame_capture_status", args);
        const auto status = getArgString(report, "status");
        if (status == "pending" || status == "queued" || status == "recording" || status == "readbackPending") return;
        if (status != "ready") throw std::runtime_error(getArgString(report, "reason", status));
        if (batch.exportJob.empty()) {
            const auto frame = report->getValue<Poco::UInt64>("frameId");
            if (!frame || !report->has("stateFrameId") || frame != report->getValue<Poco::UInt64>("stateFrameId"))
                throw std::runtime_error(getArgString(report, "observationError", "missing same-frame state"));
            auto after = projectExpected(report->getObject("state"), batch.expected);
            out->set("after", after);
            out->set("stateFrameId", frame);
            bool matched = mcpStringify(after) == mcpStringify(batch.expected);
            bool already = mcpStringify(out->getObject("before")) == mcpStringify(batch.expected);
            out->set("gameplayResponse", matched ? (already ? "alreadyMatched" : "matched") : "notMatched");
            out->set("backend", getArgString(report, "backend"));
            out->set("providerGeneration", report->get("providerGeneration"));
            args->set("buffer", "final");
            args->set("encoding", "previewPng");
            args->set("path", batch.capturePath);
            report = frameTool("eve_frame_capture_export", args);
            if (getArgString(report, "status") == "pending") {
                batch.exportJob = report->getValue<std::string>("jobToken");
                return;
            }
        }
        auto frame = report->getValue<Poco::UInt64>("frameId");
        if (frame != out->getValue<Poco::UInt64>("stateFrameId") ||
            frame != report->getObject("buffer")->getValue<Poco::UInt64>("producerFrameId"))
            throw std::runtime_error("export and observed state have different producer frames");
        out->set("frameId", frame);
        out->set("width", report->get("width"));
        out->set("height", report->get("height"));
        out->set("path", report->getValue<std::string>("path"));
        out->set("captured", true);
        out->set("ok", true);
    } catch (const std::exception& error) {
        out->set("ok", false);
        out->set("error", std::string(error.what()));
    }
    if (!batch.token.empty()) {
        Object::Ptr release = new Object;
        release->set("token", batch.token);
        try {
            frameTool("eve_frame_capture_release", release);
        } catch (const std::exception& error) {
            out->set("cleanupError", std::string(error.what()));
            out->set("ok", false);
        }
    }
    out->set("status", "ready");
    out->remove("hint");
    out->remove("nextTools");
    batch.done = true;
}

void finishCapture(PendingBatch& batch) {
    Poco::JSON::Object::Ptr out = batch.result ? batch.result : Poco::JSON::Object::Ptr(new Poco::JSON::Object());
    out->set("id", static_cast<Poco::Int64>(batch.id));
    out->set("status", "ready");
    out->remove("hint");
    out->remove("nextTools");
    if (!batch.wantCapture) {
        out->set("ok", true);
        batch.result = out;
        batch.done   = true;
        return;
    }
    auto* capture = eve::cap::query<eve::IRenderCapture>();
    if (!capture) {
        out->set("ok", false);
        out->set("error", std::string(eve::IRenderCapture::capabilityName) + " unavailable");
        out->set("hint", "Check graphics availability, then request a standalone screenshot");
        Poco::JSON::Array::Ptr next = Poco::JSON::Array::Ptr(new Poco::JSON::Array());
        next->add("eve_render_status");
        next->add("eve_screenshot");
        out->set("nextTools", next);
        batch.result = out;
        batch.done   = true;
        return;
    }
    std::string path = batch.capturePath.empty() ? "mcp_input_capture.png" : batch.capturePath;
    auto        saved = capture->savePng(path);
    if (!saved) {
        const auto& status = saved.status();
        out->set("ok", false);
        out->set("retryable", false);
        out->set("reason", "capture-failed");
        out->set("captureStatus", std::string(statusCodeName(status.code())));
        out->set("error", diagnosticMessage(status));
        out->set("hint",
                 "This receipt is final. Check render status and the destination path, then use eve_screenshot without "
                 "replaying input.");
        Poco::JSON::Array::Ptr next = Poco::JSON::Array::Ptr(new Poco::JSON::Array());
        next->add("eve_render_status");
        next->add("eve_screenshot");
        out->set("nextTools", next);
        batch.result = out;
        batch.done   = true;
        return;
    }
    out->set("ok", true);
    out->set("captured", true);
    out->set("frameId", Poco::Dynamic::Var());
    out->set("path", path);
    out->set("width", saved.value().width);
    out->set("height", saved.value().height);
    batch.result = out;
    batch.done   = true;
}

std::string inputStatus() {
    Poco::JSON::Object::Ptr out = Poco::JSON::Object::Ptr(new Poco::JSON::Object());
    out->set("ok", true);
    out->set("injection", eve::cap::query<eve::IInputInjection>() != nullptr);
    out->set("ui", eve::cap::query<eve::IUIAutomation>() != nullptr);
    out->set("capture", eve::cap::query<eve::IRenderCapture>() != nullptr);
    std::lock_guard lock(g_mu);
    out->set("pending", static_cast<int>(g_pending.size()));
    out->set("completed", static_cast<int>(g_receipts.size()));
    return textPayload(out);
}

std::string inputPoll(Poco::JSON::Object::Ptr args) {
    std::lock_guard lock(g_mu);
    const auto      id = getArgInt64(args, "id", g_nextId - 1);
    if (id > 0) {
        if (auto receipt = findReceipt(id)) return textPayload(receipt);
        for (auto& batch : g_pending) {
            if (batch.id == id) {
                Poco::JSON::Object::Ptr out = Poco::JSON::Object::Ptr(new Poco::JSON::Object());
                out->set("ok", true);
                out->set("status", "pending");
                out->set("id", static_cast<Poco::Int64>(id));
                out->set("framesLeft", batch.framesLeft);
                out->set("hint",
                         "Wait locally with SDK input_receipt.py --port PORT --id ID, or poll this id until ready");
                Poco::JSON::Array::Ptr next = Poco::JSON::Array::Ptr(new Poco::JSON::Array());
                next->add("eve_input_poll");
                out->set("nextTools", next);
                return textPayload(out);
            }
        }
        return errorPayload("unknown input batch id " + std::to_string(id),
                            "Call eve_input_batch first and reuse the returned id", {"eve_input_batch"});
    }
    return errorPayload("no input batch to poll", "Submit actions with eve_input_batch", {"eve_input_batch"});
}

bool validFrames(Poco::JSON::Object::Ptr object, const char* field) {
    if (!object->has(field)) return true;
    const auto value = object->get(field);
    return value.isInteger() && value >= 0 && value <= std::numeric_limits<int>::max();
}

void advanceActions(PendingBatch& batch) {
    auto steps = batch.result->getArray("steps");
    while (batch.nextAction < batch.actions->size()) {
        auto action = batch.actions->getObject(batch.nextAction);
        auto step   = steps->getObject(batch.nextAction++);
        if (getArgString(action, "op") == "wait") {
            step->set("ok", true);
            batch.framesLeft = getArgInt(action, "frames", 1);
            if (batch.framesLeft > 0) return;
            continue;
        }
        const auto error = applyOneAction(action, false);
        step->set("ok", error.empty());
        if (!error.empty()) {
            step->set("error", error);
            batch.result->set("ok", false);
            batch.result->set("error", error);
            batch.result->set("status", "ready");
            batch.result->remove("nextTools");
            batch.result->set("hint", "Inspect the successful steps before retrying the failed action");
            batch.done = true;
            return;
        }
        batch.result->set("injected", batch.result->getValue<int>("injected") + 1);
    }
    batch.framesLeft = std::exchange(batch.trailer, 0);
    if (!batch.framesLeft) {
        if (batch.observation.empty())
            finishCapture(batch);
        else
            advanceObservedCapture(batch);
    }
}

std::string inputBatch(Poco::JSON::Object::Ptr args) {
    if (!args || !args->has("actions")) {
        return errorPayload("actions array is required",
                            "Pass actions:[{op:key|mouse_move|mouse_button|wheel|text|ui_click|wait},...]",
                            {"eve_input_status"});
    }
    Poco::JSON::Array::Ptr actions;
    try {
        actions = args->getArray("actions");
    } catch (...) {
        return errorPayload("actions must be a JSON array");
    }
    if (!actions || actions->size() == 0) return errorPayload("actions must not be empty");
    if (actions->size() > std::numeric_limits<int>::max()) return errorPayload("too many input actions");

    if (!eve::cap::query<eve::IInputInjection>() && !eve::cap::query<eve::IUIAutomation>()) {
        return unavailablePayload(eve::IInputInjection::capabilityName);
    }

    Poco::JSON::Object::Ptr receipt = Poco::JSON::Object::Ptr(new Poco::JSON::Object());
    receipt->set("injected", 0);
    receipt->set("gameplayResponse", "unobserved");
    Poco::JSON::Array::Ptr steps = Poco::JSON::Array::Ptr(new Poco::JSON::Array());
    if (!validFrames(args, "waitFrames")) return errorPayload("waitFrames must be a nonnegative integer");
    if (args->has("capture") && !args->get("capture").isBoolean()) return errorPayload("capture must be boolean");
    if (args->has("capturePath") && !args->get("capturePath").isString())
        return errorPayload("capturePath must be a string");
    PendingBatch batch;
    batch.actions     = actions;
    batch.result      = receipt;
    batch.trailer     = getArgInt(args, "waitFrames", 0);
    batch.wantCapture = getArgBool(args, "capture", false);
    batch.capturePath = getArgString(args, "capturePath", "mcp_input_capture.png");
    Poco::Int64 waits = batch.trailer;
    for (unsigned i = 0; i < actions->size(); ++i) {
        auto       action = actions->isObject(i) ? actions->getObject(i) : Poco::JSON::Object::Ptr{};
        auto       error  = action ? applyOneAction(action, true) : std::string("must be an object");
        const auto op     = getArgString(action, "op");
        if (op == "wait") {
            if (!validFrames(action, "frames"))
                error = "frames must be a nonnegative integer";
            else
                waits += getArgInt(action, "frames", 1);
        }
        Poco::JSON::Object::Ptr step = new Poco::JSON::Object();
        step->set("index", i);
        step->set("op", op);
        steps->add(step);
        if (!error.empty()) {
            step->set("ok", false);
            step->set("error", error);
            if (!receipt->has("error")) receipt->set("error", "actions[" + std::to_string(i) + "]: " + error);
        }
    }
    receipt->set("steps", steps);
    if (receipt->has("error")) {
        receipt->set("ok", false);
        receipt->set("hint", "Correct all flagged steps and resubmit; no actions were queued");
        return textPayload(receipt, true);
    }
    if (args->has("observation") || args->has("expect")) {
        batch.observation = getArgString(args, "observation");
        batch.expected    = args->getObject("expect");
        if (!batch.wantCapture || !args->has("capturePath") || batch.capturePath.empty() || !args->has("observation") ||
            !args->get("observation").isString() || batch.observation.empty() || !batch.expected ||
            batch.expected->size() == 0)
            return errorPayload(
                "observed input requires observation, a nonempty expect object, capture:true and a new capturePath");
        if (!eve::cap::query<eve::IRenderFrameCapture>()) return unavailablePayload("IRenderFrameCapture");
        auto observed = readPlayObservation(batch.observation);
        if (!observed) return errorPayload(observed.status().describe());
        auto json = observed.value().toJson();
        if (!json) return errorPayload(json.status().describe());
        try {
            Poco::JSON::Parser parser;
            receipt->set("before", projectExpected(parser.parse(json.value()).extract<Object::Ptr>(), batch.expected));
        } catch (const std::exception& error) {
            return errorPayload(error.what());
        }
        receipt->set("observation", batch.observation);
        receipt->set("expected", batch.expected);
        if (batch.trailer == 0) {
            batch.trailer = 1;
            ++waits;
        }
    } else if (batch.wantCapture) {
        if (auto* capture = eve::cap::query<eve::IRenderCapture>()) {
            capture->setReadbackEnabled(true);
            if (batch.trailer == 0) {
                batch.trailer = 1;
                ++waits;
            }
        }
    }
    receipt->set("waitFrames", waits);
    receipt->set("capture", batch.wantCapture);
    if (waits || batch.wantCapture) {
        std::lock_guard lock(g_mu);
        batch.id = g_nextId++;
    }
    advanceActions(batch);
    if (batch.done) {
        if (batch.id == 0) {
            receipt->remove("id");
            if (receipt->getValue<bool>("ok")) {
                receipt->set("hint", "Events are queued for the next PlatformEvent::pump");
                Poco::JSON::Array::Ptr next = new Poco::JSON::Array();
                next->add("eve_play");
                next->add("eve_screenshot");
                receipt->set("nextTools", next);
            }
        } else {
            std::lock_guard lock(g_mu);
            g_receipts.push_back(receipt);
            if (g_receipts.size() > 32) g_receipts.erase(g_receipts.begin());
        }
        return textPayload(receipt, !receipt->getValue<bool>("ok") && !batch.wantCapture);
    }
    {
        std::lock_guard lock(g_mu);
        g_pending.push_back(batch);
    }
    receipt->set("ok", true);
    receipt->set("status", "pending");
    receipt->set("id", static_cast<Poco::Int64>(batch.id));
    receipt->set("hint", "Wait locally with SDK input_receipt.py --port PORT --id ID, or poll this id until ready");
    Poco::JSON::Array::Ptr next = Poco::JSON::Array::Ptr(new Poco::JSON::Array());
    next->add("eve_input_poll");
    receipt->set("nextTools", next);
    return textPayload(receipt);
}

}  // namespace

bool isMcpInputTool(std::string_view name) {
    return name == "eve_input_batch" || name == "eve_input_poll" || name == "eve_input_status";
}

std::string callMcpInputTool(std::string_view name, Poco::JSON::Object::Ptr args) {
    if (name == "eve_input_status") return inputStatus();
    if (name == "eve_input_poll") return inputPoll(args);
    if (name == "eve_input_batch") return inputBatch(args);
    return errorPayload("unknown input tool '" + std::string(name) + "'");
}

std::string_view mcpInputToolSchemas() {
    return R"json({"name":"eve_input_status","gameAuthoring":true,"description":"Whether IInputInjection / IUIAutomation / IRenderCapture are available and how many input batches are pending.","inputSchema":{"type":"object","properties":{}}},{"name":"eve_input_batch","gameAuthoring":true,"description":"Inject a playtest action sequence (key/mouse_move/mouse_button/wheel/text/ui_click/ui_text/wait) through IInputInjection + IUIAutomation. An inline wait separates subsequent actions by game-loop frames; top-level waitFrames delays completion after all actions. Optional capture completes across subsequent McpServer::poll ticks — call eve_input_poll until status=ready. For same-frame evidence, pass observation, expect, capture:true and a new capturePath. The ready receipt joins before/after state to the PNG producer frame.","inputSchema":{"type":"object","properties":{"actions":{"type":"array","items":{"type":"object","properties":{"op":{"type":"string","enum":["key","mouse_move","mouse_button","wheel","text","ui_click","ui_text","wait"]},"key":{"type":"string"},"down":{"type":"boolean"},"repeat":{"type":"boolean"},"button":{"oneOf":[{"type":"string","enum":["left","right","middle","x1","x2"]},{"type":"integer","minimum":1,"maximum":5}]},"x":{"type":"number"},"y":{"type":"number"},"dx":{"type":"number"},"dy":{"type":"number"},"text":{"type":"string"},"host":{"type":"string"},"widget":{"type":"string"},"frames":{"type":"integer"}},"required":["op"]}},"waitFrames":{"type":"integer","minimum":0},"capture":{"type":"boolean"},"capturePath":{"type":"string"},"observation":{"type":"string"},"expect":{"type":"object","minProperties":1}},"required":["actions"]}},{"name":"eve_input_poll","gameAuthoring":true,"description":"Poll a pending eve_input_batch wait/capture. Pass id from the batch response (omit to use the latest). Returns status=pending|ready with optional PNG path.","inputSchema":{"type":"object","properties":{"id":{"type":"integer","minimum":1}}}})json";
}

void pollMcpInputBatches() {
    std::vector<PendingBatch> active;
    {
        std::lock_guard lock(g_mu);
        active.swap(g_pending);
    }
    for (auto& batch : active) {
        if (!batch.token.empty())
            advanceObservedCapture(batch);
        else if (--batch.framesLeft == 0)
            advanceActions(batch);
    }
    std::lock_guard lock(g_mu);
    for (auto& batch : active) {
        if (batch.done)
            g_receipts.push_back(batch.result);
        else
            g_pending.push_back(std::move(batch));
    }
    constexpr std::size_t kMaxReceipts = 32;
    if (g_receipts.size() > kMaxReceipts) g_receipts.erase(g_receipts.begin(), g_receipts.end() - kMaxReceipts);
}

void resetMcpInputBatchesForTest() {
    std::lock_guard lock(g_mu);
    g_pending.clear();
    g_receipts.clear();
    g_nextId = 1;
}

}  // namespace eve::dev

namespace eve::dev {
EVE_MCP_TOOL_FAMILY(Input, mcpInputToolSchemas, callMcpInputTool, ContentEnvelope)
}  // namespace eve::dev
