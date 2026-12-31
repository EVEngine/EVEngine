// clang-format off
/* eve-test-policy:
{
  "schema": "evengine.test-policy",
  "version": 1,
  "origins": [
    "dnut_interpreter.cpp"
  ]
}
*/
// clang-format on

#include "dnut_interpreter/DnutBlockScanner.h"
#include "dnut_interpreter/DnutCompiler.h"
#include "dnut_interpreter/DnutLexer.h"
#include "dnut_interpreter/SequenceRuntime.h"
#include "dnut_interpreter/StepKindRegistry.h"
#include "zeroerr/assert.h"
#include "zeroerr/unittest.h"

#include <algorithm>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace eve::dnut;

namespace {

StepKindRegistry vocabulary(std::vector<std::string>* observed = nullptr) {
    StepKindRegistry registry;
    registry.registerStep({"mark", "Mark", "test", StepShape::Instant, {StepField{"id", StepFieldType::String, true}}})
        .expect("mark descriptor");
    registry
        .registerHandler("mark",
                         [observed](const SequenceNode& node, const StepContext&) -> StepOutcome {
                             if (observed) observed->push_back(node.payload.find("id")->asString());
                             return {};
                         })
        .expect("mark handler");
    registry
        .registerStep(
            {"message", "Message", "test", StepShape::Await, {StepField{"text", StepFieldType::String, true}}})
        .expect("message descriptor");
    registry
        .registerStep(
            {"move",
             "Move",
             "test",
             StepShape::Await,
             {StepField{"x", StepFieldType::Number, true}, StepField{"duration", StepFieldType::Number, false}}})
        .expect("move descriptor");
    return registry;
}

const SequenceNode& node(const SequenceAsset& asset, const std::string& id) {
    auto* found = asset.findNode(id);
    REQUIRE(found != nullptr);
    return *found;
}

}  // namespace

// Source -> token stream -> block inventory: delimiters inside quoted text remain data.
TEST_CASE("dnut.language.scansMultipleDialectsAndQuotedBraces") {
    const std::string source =
        "schema \"eve.dnut\"\nversion 1\n"
        "pool greetings { guide: \"brace { is text\" }\n"
        "conversation intro entry=end { node end end }\n"
        "story arrival { end }\n";
    auto tokens = lexDnut(source, "mixed.dnut");
    REQUIRE(tokens.ok());
    auto blocks = scanDnutBlocks(tokens.value(), "mixed.dnut");
    REQUIRE(blocks.ok());
    REQUIRE_EQ(blocks.value().size(), std::size_t{3});
    CHECK_EQ(blocks.value()[0].kind, std::string("pool"));
    CHECK_EQ(blocks.value()[1].kind, std::string("conversation"));
    CHECK_EQ(blocks.value()[2].kind, std::string("story"));
}

TEST_CASE("dnut.language.retains_terminal_comment_location_and_legacy_escapes") {
    auto tokens = lexDnut(R"("\n\q\{" // tail)", "anchors.dnut");
    REQUIRE(tokens.ok());
    REQUIRE_EQ(tokens.value().size(), 2U);
    CHECK_EQ(tokens.value().front().text, std::string("\nq{"));
    CHECK_EQ(tokens.value().back().line, 1);
    CHECK_EQ(tokens.value().back().column, 17);
}

TEST_CASE("dnut.compiler.rejects_partial_numbers_and_keeps_other_story_assets") {
    auto registry = vocabulary();
    auto output   = compileDnut(R"(
story malformed {
    wait 1.2.3
}
story versioned version=4294967297 { end }
story valid { move x="bad" }
story valid {
    move x=-9223372036854775808 duration=.5
}
)",
                                "numbers.dnut", registry);
    REQUIRE(output.hasErrors());
    REQUIRE_EQ(output.assets.size(), 1U);
    CHECK_EQ(output.assets.front().id, "valid");
    const auto& nodes = output.assets.front().nodes;
    const auto  move  = std::find_if(nodes.begin(), nodes.end(), [](const auto& n) { return n.type == "move"; });
    REQUIRE(move != nodes.end());
    CHECK_EQ(move->payload.find("x")->asInt(), (-9223372036854775807LL - 1));
    CHECK_EQ(move->payload.find("duration")->asDouble(), .5);
    const auto conversation = compileDnutConversations("schema \"eve.dnut\"\nversion 1.5", "version.dnut", registry);
    CHECK(conversation.hasErrors());
}

TEST_CASE("dnut.runtime.rejects_loop_counts_outside_native_range") {
    auto registry = vocabulary();
    auto output   = compileDnut(R"(
story large {
    loop times=4294967297 { wait 1 }
}
)",
                                "loop-count.dnut", registry);
    REQUIRE(!output.hasErrors());
    REQUIRE_EQ(output.assets.size(), 1U);
    SequenceRuntime runtime;
    auto            started = runtime.start(&output.assets.front());
    CHECK(!started.ok());
    CHECK(!runtime.isActive());
}

// A compiled asset is a graph; assert the graph shape and payload, not generated node ids.
TEST_CASE("dnut.compiler.lowersSequenceBranchChoiceCallWaitAndEnd") {
    auto registry = vocabulary();
    auto output   = compileDnut(R"(
story forest.arrival repeatable version=2 {
    mark id=entered
    if switch.gate == true {
        mark id=open
    } else {
        mark id=closed
    }
    choice {
        option "Accept" when variable.gold >= 10 { mark id=accepted }
        option "Decline" { mark id=declined }
    }
    call forest.end
    wait 0.5
    end
}
)",
                                "story.dnut", registry);
    REQUIRE(!output.hasErrors());
    REQUIRE_EQ(output.assets.size(), std::size_t{1});
    const auto& asset = output.assets.front();
    REQUIRE(asset.validate().ok());
    CHECK_EQ(asset.id, std::string("forest.arrival"));
    CHECK_EQ(asset.version, 2);
    CHECK(asset.repeatable);
    const auto& entry = node(asset, asset.entry);
    CHECK_EQ(entry.type, std::string("mark"));
    CHECK_EQ(entry.payload.find("id")->asString(), std::string("entered"));
    const auto& branch = node(asset, entry.next);
    REQUIRE_EQ(branch.routes.size(), std::size_t{1});
    CHECK_EQ(branch.type, std::string("branch"));
    CHECK(!branch.routes[0].condition.isNull());
    const auto& open   = node(asset, branch.routes[0].target);
    const auto& closed = node(asset, branch.next);
    CHECK_EQ(open.payload.find("id")->asString(), std::string("open"));
    CHECK_EQ(closed.payload.find("id")->asString(), std::string("closed"));
    CHECK_EQ(open.next, closed.next);
    const auto& choice = node(asset, open.next);
    REQUIRE_EQ(choice.routes.size(), std::size_t{2});
    CHECK_EQ(choice.routes[0].label, std::string("Accept"));
    CHECK(!choice.routes[0].condition.isNull());
    CHECK_EQ(choice.routes[1].label, std::string("Decline"));
    CHECK(choice.routes[1].condition.isNull());
    CHECK_EQ(node(asset, choice.routes[0].target).next, choice.next);
    CHECK_EQ(node(asset, choice.routes[1].target).next, choice.next);
    const auto& call = node(asset, choice.next);
    CHECK_EQ(call.type, std::string("call"));
    CHECK_EQ(call.payload.find("target")->asString(), std::string("forest.end"));
    const auto& wait = node(asset, call.next);
    CHECK_EQ(wait.type, std::string("wait"));
    CHECK_EQ(wait.payload.find("duration")->asDouble(), 0.5);
    CHECK_EQ(node(asset, wait.next).type, std::string("end"));
}

TEST_CASE("dnut.compiler.nestedConditionsPreservePrecedenceAndOperandOwnership") {
    auto registry = vocabulary();
    auto output   = compileDnut(R"(
story condition.ownership {
    if (switch.a == true || switch.b == false) && variable.gold >= 10 && variable.level > 2 {
        end
    } else {
        end
    }
}
)",
                                "conditions.dnut", registry);
    REQUIRE(!output.hasErrors());
    REQUIRE_EQ(output.assets.size(), size_t{1});
    const auto& asset  = output.assets.front();
    const auto& branch = node(asset, asset.entry);
    REQUIRE_EQ(branch.routes.size(), size_t{1});
    auto expected = eve::Value::fromJson(R"({"all":[
        {"any":[{"var":"switch.a","op":"eq","value":true},
                {"var":"switch.b","op":"eq","value":false}]},
        {"var":"variable.gold","op":"ge","value":10},
        {"var":"variable.level","op":"gt","value":2}
    ]})");
    REQUIRE(expected.ok());
    CHECK(branch.routes.front().condition == expected.value());
    REQUIRE(asset.validate().ok());
}

TEST_CASE("dnut.compiler.rejectsUnknownMissingWrongAndExtraStepFields") {
    auto registry = vocabulary();
    const struct {
        const char* statement;
        const char* diagnostic;
    } cases[] = {
        {"teleport actor=hero", "teleport"},
        {"mark", "requires field 'id'"},
        {"mark id=ok extra=1", "does not accept field 'extra'"},
        {"move x=wrong", "x"},
    };
    for (const auto& test : cases) {
        auto output = compileDnut(std::string("story broken {\n") + test.statement + "\n}\n", "broken.dnut", registry);
        CHECK(output.hasErrors());
        CHECK(output.assets.empty());
        REQUIRE(!output.diagnostics.empty());
        CHECK_EQ(output.diagnostics.front().path, std::string("broken.dnut"));
        CHECK(output.diagnostics.front().message.find(test.diagnostic) != std::string::npos);
    }
}

// Runtime actions form a host protocol: instant steps execute, await steps suspend.
TEST_CASE("dnut.runtime.startsExecutesAndAcknowledgesAwaitSteps") {
    std::vector<std::string> marks;
    auto                     registry = vocabulary(&marks);
    auto output = compileDnut("story run {\n mark id=first\n message text=hi\n mark id=second\n move x=2\n}\n",
                              "run.dnut", registry);
    REQUIRE(!output.hasErrors());
    SequenceRuntime runtime;
    runtime.setStepRegistry(&registry);
    REQUIRE(runtime.start(&output.assets.front()).ok());
    REQUIRE_EQ(marks.size(), std::size_t{1});
    CHECK_EQ(marks[0], std::string("first"));
    CHECK(runtime.isActive());
    CHECK(runtime.isBlocked());
    CHECK_EQ(runtime.currentNode()->type, std::string("message"));
    REQUIRE(runtime.advance().ok());
    REQUIRE_EQ(marks.size(), std::size_t{2});
    CHECK_EQ(marks[1], std::string("second"));
    CHECK_EQ(runtime.currentNode()->type, std::string("move"));
    REQUIRE(runtime.advance().ok());
    CHECK(!runtime.isActive());
    CHECK(!runtime.isBlocked());
}

TEST_CASE("dnut.runtime.choiceRejectsUnknownOrFalseRouteWithoutMovingCursor") {
    auto registry = vocabulary();
    auto output   = compileDnut(R"(
story choose {
    choice {
        option "Yes" when switch.ok == true { mark id=yes }
        option "No" { mark id=no }
    }
}
)",
                                "choice.dnut", registry);
    REQUIRE(!output.hasErrors());
    SequenceRuntime runtime;
    runtime.setStepRegistry(&registry);
    runtime.setConditionEvaluator([](const eve::Value&) { return SequenceConditionOutcome{false, "value-mismatch"}; });
    REQUIRE(runtime.start(&output.assets.front()).ok());
    CHECK(runtime.isBlocked());
    CHECK_EQ(runtime.currentNode()->type, std::string("choice"));
    CHECK(!runtime.advance().ok());
    CHECK(!runtime.select("missing").ok());
    CHECK(!runtime.select("Yes").ok());
    CHECK(runtime.isBlocked());
    CHECK_EQ(runtime.currentNode()->type, std::string("choice"));
    REQUIRE(runtime.select("No").ok());
    CHECK(!runtime.isActive());
}

TEST_CASE("dnut.runtime.callUsesResolverAndReturnsToCaller") {
    std::vector<std::string> marks;
    auto                     registry = vocabulary(&marks);
    auto                     output   = compileDnut(
        "story outer {\n mark id=before\n call inner\n mark id=after\n}\n"
                              "story inner {\n mark id=inside\n}\n",
        "call.dnut", registry);
    REQUIRE(!output.hasErrors());
    REQUIRE_EQ(output.assets.size(), std::size_t{2});
    std::map<std::string, const SequenceAsset*> byId;
    for (const auto& asset : output.assets) byId.emplace(asset.id, &asset);
    SequenceRuntime runtime;
    runtime.setStepRegistry(&registry);
    runtime.setAssetResolver([&](const std::string& id) -> const SequenceAsset* {
        auto it = byId.find(id);
        return it == byId.end() ? nullptr : it->second;
    });
    REQUIRE(runtime.start(byId.at("outer")).ok());
    REQUIRE_EQ(marks.size(), std::size_t{3});
    CHECK_EQ(marks[0], std::string("before"));
    CHECK_EQ(marks[1], std::string("inside"));
    CHECK_EQ(marks[2], std::string("after"));
    CHECK(!runtime.isActive());
}

TEST_CASE("dnut.runtime.captureRestoreAndVersionMismatchAreTransactional") {
    auto registry = vocabulary();
    auto output   = compileDnut("story save {\n message text=hi\n mark id=after\n}\n", "save.dnut", registry);
    REQUIRE(!output.hasErrors());
    auto*           asset = &output.assets.front();
    SequenceRuntime source;
    source.setStepRegistry(&registry);
    REQUIRE(source.start(asset).ok());
    eve::Value snapshot;
    REQUIRE(source.captureState(snapshot).ok());
    CHECK_EQ(snapshot.find("schemaVersion")->asInt(), SequenceRuntime::SaveVersion);
    SequenceRuntime restored;
    restored.setStepRegistry(&registry);
    restored.setAssetResolver(
        [asset](const std::string& id) -> const SequenceAsset* { return id == asset->id ? asset : nullptr; });
    REQUIRE(restored.restoreState(snapshot).ok());
    CHECK(restored.isBlocked());
    CHECK_EQ(restored.currentNode()->type, std::string("message"));
    REQUIRE(restored.advance().ok());
    CHECK(!restored.isActive());

    SequenceAsset changed = *asset;
    changed.version += 1;
    SequenceRuntime rejected;
    rejected.setStepRegistry(&registry);
    rejected.setAssetResolver(
        [&](const std::string& id) -> const SequenceAsset* { return id == changed.id ? &changed : nullptr; });
    CHECK(!rejected.restoreState(snapshot).ok());
    CHECK(!rejected.isActive());
}

TEST_CASE("dnut.registry.activeCallbacksSurviveSelfRemoval") {
    StepKindRegistry registry;
    SequenceNode     node;
    node.id                                       = "one";
    node.type                                     = "test.step";
    auto                     validatorOwner       = std::make_shared<int>(1);
    const std::weak_ptr<int> validatorWitness     = validatorOwner;
    bool                     validatorStayedAlive = false;
    StepKindDescriptor       descriptor;
    descriptor.type     = node.type;
    descriptor.shape    = StepShape::Await;
    descriptor.validate = [&, owned = std::move(validatorOwner)](const SequenceNode&) {
        const auto* witness     = &validatorWitness;
        auto*       stayedAlive = &validatorStayedAlive;
        (void)owned;
        registry.unregisterStep("test.step");
        *stayedAlive = !witness->expired();
        return eve::Result<void>::success();
    };
    REQUIRE(registry.registerStep(std::move(descriptor)).ok());
    REQUIRE(registry.validate(node).ok());
    CHECK(validatorStayedAlive);
    CHECK(validatorWitness.expired());
    CHECK(!registry.contains(node.type));

    REQUIRE(registry.registerStep({node.type, "", "", StepShape::Instant, {}}).ok());
    auto                     handlerOwner       = std::make_shared<int>(0);
    const std::weak_ptr<int> handlerWitness     = handlerOwner;
    bool                     handlerStayedAlive = false;
    REQUIRE(registry
                .registerHandler(
                    node.type,
                    [&, owned = std::move(handlerOwner), count = 0](const SequenceNode&, const StepContext&) mutable {
                        auto*       stayedAlive = &handlerStayedAlive;
                        const auto* witness     = &handlerWitness;
                        const int   result      = ++count;
                        (void)owned;
                        if (result == 2) registry.unregisterStep("test.step");
                        *stayedAlive = !witness->expired();
                        return StepOutcome{StepStatus::Completed, {}, eve::Value(result)};
                    })
                .ok());
    CHECK_EQ(registry.dispatch(node, {}).value.asInt(), 1);
    CHECK_EQ(registry.dispatch(node, {}).value.asInt(), 2);
    CHECK(handlerStayedAlive);
    CHECK(handlerWitness.expired());
    CHECK(!registry.hasHandler(node.type));

    const StepField duplicate{"amount", StepFieldType::Integer, true};
    REQUIRE(!registry.registerStep({node.type, "", "", StepShape::Await, {duplicate, duplicate}}).ok());
    CHECK(!registry.contains(node.type));
}

TEST_CASE("dnut.runtime.restoreValidatesPendingCommandBeforeReplacingExecution") {
    SequenceAsset asset;
    asset.id    = "restore-command";
    asset.entry = "command";
    SequenceNode command;
    command.id   = "command";
    command.type = "command";
    command.next = "wait";
    command.payload.set("name", "hold");
    SequenceNode wait;
    wait.id     = "wait";
    wait.type   = "wait";
    asset.nodes = {std::move(command), std::move(wait)};
    SequenceRuntime runtime;
    runtime.setAssetResolver([&](const std::string& id) { return id == asset.id ? &asset : nullptr; });
    int dispatches = 0;
    runtime.registerCommand("hold", [&](const SequenceCommandRequest&) {
        ++dispatches;
        return SequenceCommandResponse{SequenceCommandResponse::Status::Blocked, {}, {}};
    });
    REQUIRE(runtime.start(&asset).ok());
    REQUIRE(runtime.lastCommandRequest() != nullptr);
    const std::string requestId = runtime.lastCommandRequest()->requestId;
    eve::Value        saved;
    REQUIRE(runtime.captureState(saved).ok());
    REQUIRE(runtime.resumeCommand(requestId, eve::Value(7)).ok());
    REQUIRE(runtime.isBlocked());
    REQUIRE_EQ(runtime.lastStepResult().asInt(), 7);
    eve::Value before;
    REQUIRE(runtime.captureState(before).ok());

    auto badFlags = saved;
    badFlags.set("blocked", false);
    REQUIRE(!runtime.restoreState(badFlags).ok());
    auto badIdentity = saved;
    badIdentity.set("pendingCommandRequestId", "another-request");
    REQUIRE(!runtime.restoreState(badIdentity).ok());
    eve::Value after;
    REQUIRE(runtime.captureState(after).ok());
    CHECK(before == after);
    CHECK_EQ(runtime.lastStepResult().asInt(), 7);

    saved.set("schemaVersion", SequenceRuntime::MinSaveVersion);
    REQUIRE(runtime.restoreState(saved).ok());
    REQUIRE(runtime.lastCommandRequest() != nullptr);
    CHECK_EQ(runtime.lastCommandRequest()->requestId, requestId);
    CHECK(runtime.lastStepResult().isNull());
    CHECK(runtime.lastConditionResult() == nullptr);
    CHECK_EQ(dispatches, 1);
    REQUIRE(runtime.resumeCommand(requestId, eve::Value(9)).ok());
    CHECK_EQ(runtime.lastStepResult().asInt(), 9);
}

TEST_CASE("dnut.runtime.commandsRetainTheirCallableThroughSelfRemoval") {
    SequenceAsset asset;
    asset.id    = "callback-retirement";
    asset.entry = "command";
    SequenceNode command;
    command.id   = "command";
    command.type = "command";
    command.next = "wait";
    command.payload.set("name", "remove");
    SequenceNode wait;
    wait.id     = "wait";
    wait.type   = "wait";
    asset.nodes = {command, wait};

    SequenceRuntime          runtime;
    auto                     named        = std::make_shared<int>(17);
    const std::weak_ptr<int> namedWitness = named;
    runtime.registerCommand("remove", [&, owned = std::move(named)](const SequenceCommandRequest&) {
        const auto* witness = &namedWitness;
        const auto  value   = *owned;
        runtime.unregisterCommand("remove");
        return SequenceCommandResponse{
            SequenceCommandResponse::Status::Completed, eve::Value(witness->expired() ? -1 : value), {}};
    });
    REQUIRE(runtime.start(&asset).ok());
    CHECK_EQ(runtime.lastStepResult().asInt(), 17);
    CHECK(namedWitness.expired());

    auto                     fallback        = std::make_shared<int>(23);
    const std::weak_ptr<int> fallbackWitness = fallback;
    runtime.setCommandDispatcher([&, owned = std::move(fallback)](const SequenceCommandRequest&) {
        const auto* witness = &fallbackWitness;
        const auto  value   = *owned;
        runtime.clearCommandDispatcher();
        return SequenceCommandResponse{
            SequenceCommandResponse::Status::Completed, eve::Value(witness->expired() ? -1 : value), {}};
    });
    REQUIRE(runtime.start(&asset).ok());
    CHECK_EQ(runtime.lastStepResult().asInt(), 23);
    CHECK(fallbackWitness.expired());
    REQUIRE(!runtime.start(&asset).ok());
}

TEST_CASE("dnut.compiler.andRuntime.supportLoopBreakContinueLabelJump") {
    std::vector<std::string> marks;
    auto                     registry = vocabulary(&marks);
    auto                     output   = compileDnut(R"(
story control {
    mark id=start
    loop times=2 {
        mark id=tick
    }
    label retry
    mark id=ask
    choice {
        option "Again" { jump retry }
        option "Done" { mark id=done }
    }
    loop {
        mark id=spin
        break
        mark id=unreachable
    }
    mark id=after
}
)",
                                "control.dnut", registry);
    REQUIRE(!output.hasErrors());
    REQUIRE_EQ(output.assets.size(), std::size_t{1});
    const auto& asset = output.assets.front();
    REQUIRE(asset.validate().ok());

    SequenceRuntime runtime;
    runtime.setStepRegistry(&registry);
    runtime.setConditionEvaluator([](const eve::Value&) { return SequenceConditionOutcome{true, {}}; });
    REQUIRE(runtime.start(&asset).ok());
    REQUIRE_EQ(marks.size(), std::size_t{4});  // start + tick + tick + ask
    CHECK_EQ(marks[0], std::string("start"));
    CHECK_EQ(marks[1], std::string("tick"));
    CHECK_EQ(marks[2], std::string("tick"));
    CHECK_EQ(marks[3], std::string("ask"));
    CHECK(runtime.isBlocked());
    CHECK_EQ(runtime.currentNode()->type, std::string("choice"));
    REQUIRE(runtime.select("Again").ok());
    REQUIRE_EQ(marks.size(), std::size_t{5});  // jump retry lands on ask again
    CHECK_EQ(marks[4], std::string("ask"));
    CHECK_EQ(runtime.currentNode()->type, std::string("choice"));
    REQUIRE(runtime.select("Done").ok());
    REQUIRE_EQ(marks.size(), std::size_t{8});  // done + spin + after
    CHECK_EQ(marks[5], std::string("done"));
    CHECK_EQ(marks[6], std::string("spin"));
    CHECK_EQ(marks[7], std::string("after"));
    CHECK(!runtime.isActive());
}

TEST_CASE("dnut.runtime.loopWhileStopsWhenConditionFails") {
    std::vector<std::string> marks;
    auto                     registry = vocabulary(&marks);
    int                      gold     = 0;
    auto                     output   = compileDnut(R"(
story while.loop {
    loop while variable.gold < 2 {
        mark id=body
    }
    mark id=done
}
)",
                                "while.dnut", registry);
    REQUIRE(!output.hasErrors());
    SequenceRuntime runtime;
    runtime.setStepRegistry(&registry);
    runtime.setConditionEvaluator([&](const eve::Value& condition) {
        (void)condition;
        SequenceConditionOutcome outcome{gold < 2, {}};
        if (outcome.passed) gold += 1;  // trip after two successful entries
        return outcome;
    });
    REQUIRE(runtime.start(&output.assets.front()).ok());
    REQUIRE_EQ(marks.size(), std::size_t{3});
    CHECK_EQ(marks[0], std::string("body"));
    CHECK_EQ(marks[1], std::string("body"));
    CHECK_EQ(marks[2], std::string("done"));
    CHECK(!runtime.isActive());
}

TEST_CASE("dnut.runtime.loopContinueSkipsRemainderAndRechecks") {
    std::vector<std::string> marks;
    auto                     registry = vocabulary(&marks);
    int                      trips    = 0;
    auto                     output   = compileDnut(R"(
story while.continue {
    loop while variable.trips < 2 {
        mark id=before
        continue
        mark id=skip
    }
    mark id=done
}
)",
                                "while-continue.dnut", registry);
    REQUIRE(!output.hasErrors());
    SequenceRuntime runtime;
    runtime.setStepRegistry(&registry);
    runtime.setConditionEvaluator([&](const eve::Value&) {
        SequenceConditionOutcome outcome{trips < 2, {}};
        if (outcome.passed) trips += 1;
        return outcome;
    });
    REQUIRE(runtime.start(&output.assets.front()).ok());
    REQUIRE_EQ(marks.size(), std::size_t{3});
    CHECK_EQ(marks[0], std::string("before"));
    CHECK_EQ(marks[1], std::string("before"));
    CHECK_EQ(marks[2], std::string("done"));
    CHECK(std::find(marks.begin(), marks.end(), "skip") == marks.end());
    CHECK(!runtime.isActive());
}

TEST_CASE("dnut.runtime.parallelJoinsInstantLanesAndHostWaits") {
    std::vector<std::string> marks;
    auto                     registry = vocabulary(&marks);
    auto                     output   = compileDnut(R"(
story sides {
    parallel {
        lane {
            mark id=left
            wait 0.1
            mark id=left.done
        }
        lane {
            mark id=right
        }
    }
    mark id=joined
}
)",
                                "parallel.dnut", registry);
    REQUIRE(!output.hasErrors());
    SequenceRuntime runtime;
    runtime.setStepRegistry(&registry);
    runtime.setAssetResolver(
        [&](const std::string& id) { return id == output.assets.front().id ? &output.assets.front() : nullptr; });
    REQUIRE(runtime.start(&output.assets.front()).ok());
    REQUIRE(runtime.isBlocked());
    CHECK_EQ(runtime.currentNode()->type, std::string("wait"));
    CHECK(std::find(marks.begin(), marks.end(), "left") != marks.end());
    CHECK(std::find(marks.begin(), marks.end(), "right") != marks.end());
    eve::Value snapshot;
    REQUIRE(runtime.captureState(snapshot).ok());
    auto  malformed = snapshot;
    auto* stack     = malformed.getIf<eve::Value::Object>()->at("parallelStack").getIf<eve::Value::Array>();
    REQUIRE(stack != nullptr);
    REQUIRE_EQ(stack->size(), 1u);
    stack->front().set("activeLane", eve::Value(-1));
    REQUIRE(!runtime.restoreState(malformed).ok());
    REQUIRE(runtime.restoreState(snapshot).ok());
    REQUIRE(runtime.advance().ok());
    REQUIRE_EQ(marks.back(), std::string("joined"));
    CHECK(std::find(marks.begin(), marks.end(), "left.done") != marks.end());
    CHECK(!runtime.isActive());
}

TEST_CASE("dnut.compiler.commonBlocksAreCallableLikeStories") {
    std::vector<std::string> marks;
    auto                     registry = vocabulary(&marks);
    auto                     output   = compileDnut(R"(
common shared.heal {
    mark id=heal
}
story caster {
    mark id=before
    common shared.heal
    mark id=after
}
)",
                                "common.dnut", registry);
    REQUIRE(!output.hasErrors());
    REQUIRE_EQ(output.assets.size(), std::size_t{2});
    std::map<std::string, const SequenceAsset*> byId;
    for (const auto& asset : output.assets) byId.emplace(asset.id, &asset);
    CHECK(byId.at("shared.heal")->repeatable);
    SequenceRuntime runtime;
    runtime.setStepRegistry(&registry);
    runtime.setAssetResolver([&](const std::string& id) -> const SequenceAsset* {
        auto it = byId.find(id);
        return it == byId.end() ? nullptr : it->second;
    });
    REQUIRE(runtime.start(byId.at("caster")).ok());
    REQUIRE_EQ(marks.size(), std::size_t{3});
    CHECK_EQ(marks[0], std::string("before"));
    CHECK_EQ(marks[1], std::string("heal"));
    CHECK_EQ(marks[2], std::string("after"));
    CHECK(!runtime.isActive());
}

TEST_CASE("dnut.compiler.rejectsBreakOutsideLoopAndUnknownJump") {
    auto registry = vocabulary();
    auto brokenBreak = compileDnut("story bad {\n break\n}\n", "bad-break.dnut", registry);
    REQUIRE(brokenBreak.hasErrors());
    auto brokenJump = compileDnut("story bad {\n jump missing\n}\n", "bad-jump.dnut", registry);
    REQUIRE(brokenJump.hasErrors());
    auto brokenParallel = compileDnut("story bad {\n parallel {\n lane { mark id=a }\n }\n}\n", "bad-parallel.dnut",
                                      registry);
    REQUIRE(brokenParallel.hasErrors());
}
