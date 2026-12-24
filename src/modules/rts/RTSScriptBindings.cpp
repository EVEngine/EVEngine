#include "common/BorrowedRef.h"
#include "common/SquirrelBinding.h"
#include "rts/RTS.h"
#include "rts/RTSMission.h"
#include "rts/RTSScriptInternal.h"

#include <simplesquirrel/simplesquirrel.hpp>

#include <cmath>
#include <utility>

namespace eve::rts {
namespace {
using script_internal::fanOutValue;
using script_internal::parseScriptSubject;
using script_internal::parseScriptSubjects;

Result<LogicalId> parseScriptDefinition(std::string_view text) {
    if (text.empty()) return Result<LogicalId>::success(LogicalId{});
    const auto parsed = LogicalId::parse(text);
    if (!parsed)
        return Result<LogicalId>::failure(Diagnostic::error(
            DiagnosticCode::InvalidArgument, "RTS script definition must be a canonical logical id", "definition"));
    return Result<LogicalId>::success(*parsed);
}

// Borrow only for this synchronous binding invocation; RTS remains the owner.
ResultRef<Match> resolveScriptMatch(RTS& rts, std::string_view text) {
    auto subject = parseScriptSubject(text, "match");
    if (!subject) return ResultRef<Match>::failure(subject.status());
    auto* match = rts.findMatch(subject.value());
    if (match == nullptr)
        return ResultRef<Match>::failure(
            Diagnostic::error(DiagnosticCode::NotFound, "RTS match identity was not found", "match"));
    return ResultRef<Match>::success(std::ref(*match));
}

}  // namespace

void RTS::expose(ssq::Table& table) {
    auto cls = table.addClass(name, ssq::Class::Ctor<RTS()>(), true);
    expose(cls);
}

void RTS::expose(ssq::Class& cls) {
    cls.addFunc("getName", &RTS::getName);
    // simplesquirrel's member-function binder predates noexcept member
    // pointers; keep the C++ query APIs noexcept and adapt them at the script
    // boundary with the same object-pointer convention used by other modules.
    cls.addFunc("unitCount", [](RTS* self) { return self->unitCount(); });
    cls.addFunc("buildingCount", [](RTS* self) { return self->buildingCount(); });
    cls.addFunc("resourceNodeCount", [](RTS* self) { return self->resourceNodeCount(); });
    cls.addFunc("playerCount", [](RTS* self) { return self->playerCount(); });
    cls.addFunc("factionCount", [](RTS* self) { return self->factionCount(); });
    cls.addFunc("matchCount", [](RTS* self) { return self->matchCount(); });
    cls.addFunc("scriptTick", [](RTS* self) { return static_cast<std::int64_t>(self->scriptTick()); });
    const auto vm = cls.getHandle();
    cls.addFunc("configureSettlementRulesJson", [vm](RTS* self, const std::string& json) -> ssq::Table {
        if (self == nullptr)
            return script::projectStatusResult(
                vm, Status::failure(
                        Diagnostic::error(DiagnosticCode::InvalidArgument, "RTS receiver must not be null", "rts")));
        auto rules = settlement::SettlementRuleSet::fromJson(json);
        if (!rules) return script::projectStatusResult(vm, rules.status());
        return script::projectResult(vm, self->configureSettlementRules(rules.value()));
    });
    cls.addFunc("removeSubject", [vm](RTS* self, const std::string& subjectText) -> ssq::Table {
        auto subject = parseScriptSubject(subjectText, "subject");
        if (!subject) return script::projectStatusResult(vm, subject.status());
        return script::projectResult(vm, self->remove(std::move(subject).takeValue()));
    });
    cls.addFunc("newFaction", [vm](RTS* self, const std::string& subjectText) -> ssq::Table {
        auto subject = parseScriptSubject(subjectText, "subject");
        if (!subject) return script::projectStatusResult(vm, subject.status());
        return script::projectResult(vm, self->newFaction(std::move(subject).takeValue()),
                                     [](Faction* faction) { return Value(faction->identity()->subject.format()); });
    });
    cls.addFunc("newMatch", [vm](RTS* self, const std::string& subjectText) -> ssq::Table {
        auto subjectValue = parseScriptSubject(subjectText, "subject");
        if (!subjectValue) return script::projectStatusResult(vm, subjectValue.status());
        return script::projectResult(vm, self->newMatch(std::move(subjectValue).takeValue()),
                                     [](Match* match) { return Value(match->identity()->subject.format()); });
    });
    cls.addFunc("configureMatch",
                [vm](RTS* self, const std::string& matchText, const std::string& ruleText, const std::string& archetype,
                     float targetValue) -> ssq::Table {
                    auto resolvedMatch = resolveScriptMatch(*self, matchText);
                    if (!resolvedMatch) return script::projectStatusResult(vm, resolvedMatch.status());
                    Match*      match = &resolvedMatch.value().get();
                    VictoryRule rule;
                    if (ruleText == "annihilation")
                        rule = VictoryRule::Annihilation;
                    else if (ruleText == "headquarters")
                        rule = VictoryRule::DestroyHeadquarters;
                    else if (ruleText == "resource")
                        rule = VictoryRule::ResourceTarget;
                    else if (ruleText == "score")
                        rule = VictoryRule::ScoreTarget;
                    else if (ruleText == "mission")
                        rule = VictoryRule::Mission;
                    else
                        return script::projectStatusResult(
                            vm, Status::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                                  "RTS victory rule is invalid", "rule")));
                    return script::projectResult(
                        vm, self->configureMatch(*match, rule, archetype, static_cast<double>(targetValue)));
                });
    cls.addFunc("configureMatchTiming",
                [vm](RTS* self, const std::string& matchText, float timeLimitSeconds, bool suddenDeath) -> ssq::Table {
                    auto resolvedMatch = resolveScriptMatch(*self, matchText);
                    if (!resolvedMatch) return script::projectStatusResult(vm, resolvedMatch.status());
                    Match* match    = &resolvedMatch.value().get();
                    auto   duration = Duration::fromSeconds(static_cast<double>(timeLimitSeconds));
                    if (!duration) return script::projectStatusResult(vm, duration.status());
                    return script::projectResult(
                        vm, self->configureMatchTiming(*match, std::move(duration).takeValue(), suddenDeath));
                });
    cls.addFunc(
        "addMatchParticipant",
        [vm](RTS* self, const std::string& matchText, const std::string& factionText, int team) -> ssq::Table {
            auto matchSubject = parseScriptSubject(matchText, "match");
            if (!matchSubject) return script::projectStatusResult(vm, matchSubject.status());
            auto factionSubject = parseScriptSubject(factionText, "faction");
            if (!factionSubject) return script::projectStatusResult(vm, factionSubject.status());
            Match*   match   = self->findMatch(matchSubject.value());
            Faction* faction = self->findFaction(factionSubject.value());
            if (match == nullptr || faction == nullptr)
                return script::projectStatusResult(
                    vm, Status::failure(Diagnostic::error(
                            DiagnosticCode::NotFound, "RTS match participant identity was not found", "participant")));
            return script::projectResult(vm, self->addMatchParticipant(*match, *faction, team));
        });
    cls.addFunc(
        "addMatchObjectiveJson", [vm](RTS* self, const std::string& matchText, const std::string& json) -> ssq::Table {
            auto resolvedMatch = resolveScriptMatch(*self, matchText);
            if (!resolvedMatch) return script::projectStatusResult(vm, resolvedMatch.status());
            Match* match  = &resolvedMatch.value().get();
            auto   parsed = Value::fromJson(json);
            if (!parsed) return script::projectStatusResult(vm, parsed.status());
            const auto* object = parsed.value().getIf<Value::Object>();
            if (object == nullptr)
                return script::projectStatusResult(
                    vm,
                    Status::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                      "RTS mission objective JSON must be an object", "objective")));
            auto requireString = [&](const char* key) -> Result<std::string> {
                const auto found = object->find(key);
                if (found == object->end() || found->second.getIf<std::string>() == nullptr)
                    return Result<std::string>::failure(
                        Diagnostic::error(DiagnosticCode::InvalidArgument, "RTS mission objective field missing", key));
                return Result<std::string>::success(*found->second.getIf<std::string>());
            };
            auto optionalString = [&](const char* key) -> std::string {
                const auto found = object->find(key);
                if (found == object->end() || found->second.getIf<std::string>() == nullptr) return {};
                return *found->second.getIf<std::string>();
            };
            auto optionalBool = [&](const char* key, bool fallback) {
                const auto found = object->find(key);
                if (found == object->end() || found->second.getIf<bool>() == nullptr) return fallback;
                return *found->second.getIf<bool>();
            };
            auto optionalNumber = [&](const char* key, double fallback) {
                const auto found = object->find(key);
                if (found == object->end()) return fallback;
                if (const auto* asDouble = found->second.getIf<double>()) return *asDouble;
                if (const auto* asInt = found->second.getIf<std::int64_t>()) return static_cast<double>(*asInt);
                return fallback;
            };
            auto id = requireString("id");
            if (!id) return script::projectStatusResult(vm, id.status());
            auto kindText = requireString("kind");
            if (!kindText) return script::projectStatusResult(vm, kindText.status());
            MissionObjectiveSpec objective;
            objective.id    = std::move(id).takeValue();
            const auto kind = kindText.value();
            if (kind == "eliminate")
                objective.kind = MissionObjectiveKind::EliminateFaction;
            else if (kind == "destroy_building")
                objective.kind = MissionObjectiveKind::DestroyBuilding;
            else if (kind == "survive")
                objective.kind = MissionObjectiveKind::SurviveDuration;
            else if (kind == "protect")
                objective.kind = MissionObjectiveKind::ProtectSubjects;
            else if (kind == "occupy")
                objective.kind = MissionObjectiveKind::OccupyBuildings;
            else if (kind == "reach_score")
                objective.kind = MissionObjectiveKind::ReachScore;
            else if (kind == "reach_resource")
                objective.kind = MissionObjectiveKind::ReachResource;
            else
                return script::projectStatusResult(
                    vm, Status::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                          "RTS mission objective kind is invalid", "kind")));
            objective.beneficiaryTeam = static_cast<int>(optionalNumber("beneficiaryTeam", 0.0));
            objective.archetype       = optionalString("archetype");
            objective.resourceType    = optionalString("resourceType");
            objective.targetValue     = optionalNumber("targetValue", 0.0);
            objective.endsMatch       = optionalBool("endsMatch", true);
            objective.failsMatch      = optionalBool("failsMatch", true);
            if (const auto targetFaction = optionalString("targetFaction"); !targetFaction.empty()) {
                auto subject = parseScriptSubject(targetFaction, "targetFaction");
                if (!subject) return script::projectStatusResult(vm, subject.status());
                objective.targetFaction = std::move(subject).takeValue();
            }
            if (const auto targetSubject = optionalString("targetSubject"); !targetSubject.empty()) {
                auto subject = parseScriptSubject(targetSubject, "targetSubject");
                if (!subject) return script::projectStatusResult(vm, subject.status());
                objective.targetSubject = std::move(subject).takeValue();
            }
            const double durationSeconds = optionalNumber("requiredDuration", 0.0);
            if (durationSeconds != 0.0) {
                auto duration = Duration::fromSeconds(durationSeconds);
                if (!duration) return script::projectStatusResult(vm, duration.status());
                objective.requiredDuration = std::move(duration).takeValue();
            }
            const auto subjectsFound = object->find("requiredSubjects");
            if (subjectsFound != object->end()) {
                const auto* subjects = subjectsFound->second.getIf<Value::Array>();
                if (subjects == nullptr)
                    return script::projectStatusResult(
                        vm, Status::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                              "RTS requiredSubjects must be an array",
                                                              "requiredSubjects")));
                for (const auto& entry : *subjects) {
                    const auto* text = entry.getIf<std::string>();
                    if (text == nullptr)
                        return script::projectStatusResult(
                            vm, Status::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                                  "RTS requiredSubjects entries must be strings",
                                                                  "requiredSubjects")));
                    auto subject = parseScriptSubject(*text, "requiredSubjects");
                    if (!subject) return script::projectStatusResult(vm, subject.status());
                    objective.requiredSubjects.push_back(std::move(subject).takeValue());
                }
            }
            return script::projectResult(vm, self->addMatchObjective(*match, std::move(objective)));
        });
    cls.addFunc("addMatchTriggerJson",
                [vm](RTS* self, const std::string& matchText, const std::string& json) -> ssq::Table {
                    auto resolvedMatch = resolveScriptMatch(*self, matchText);
                    if (!resolvedMatch) return script::projectStatusResult(vm, resolvedMatch.status());
                    Match* match   = &resolvedMatch.value().get();
                    auto   trigger = MissionScriptSystem::parseTriggerJson(json);
                    if (!trigger) return script::projectStatusResult(vm, trigger.status());
                    return script::projectResult(vm, self->addMatchTrigger(*match, std::move(trigger).takeValue()));
                });
    cls.addFunc("addMatchMonitorJson",
                [vm](RTS* self, const std::string& matchText, const std::string& json) -> ssq::Table {
                    auto resolvedMatch = resolveScriptMatch(*self, matchText);
                    if (!resolvedMatch) return script::projectStatusResult(vm, resolvedMatch.status());
                    Match* match   = &resolvedMatch.value().get();
                    auto   monitor = MissionScriptSystem::parseMonitorJson(json);
                    if (!monitor) return script::projectStatusResult(vm, monitor.status());
                    return script::projectResult(vm, self->addMatchMonitor(*match, std::move(monitor).takeValue()));
                });
    cls.addFunc("addMatchTimer",
                [vm](RTS* self, const std::string& matchText, const std::string& id, float seconds, bool repeating,
                     bool start) -> ssq::Table {
                    auto resolvedMatch = resolveScriptMatch(*self, matchText);
                    if (!resolvedMatch) return script::projectStatusResult(vm, resolvedMatch.status());
                    Match* match    = &resolvedMatch.value().get();
                    auto   duration = Duration::fromSeconds(static_cast<double>(seconds));
                    if (!duration) return script::projectStatusResult(vm, duration.status());
                    MissionTimer timer;
                    timer.id        = id;
                    timer.duration  = std::move(duration).takeValue();
                    timer.repeating = repeating;
                    timer.running   = start;
                    return script::projectResult(vm, self->addMatchTimer(*match, std::move(timer)));
                });
    cls.addFunc("setMatchVariable",
                [vm](RTS* self, const std::string& matchText, const std::string& id, float value) -> ssq::Table {
                    auto resolvedMatch = resolveScriptMatch(*self, matchText);
                    if (!resolvedMatch) return script::projectStatusResult(vm, resolvedMatch.status());
                    Match* match = &resolvedMatch.value().get();
                    return script::projectResult(vm, self->setMatchVariable(*match, id, static_cast<double>(value)));
                });
    cls.addFunc("pushMatchCampaignEvent",
                [vm](RTS* self, const std::string& matchText, const std::string& kindText,
                     const std::string& id) -> ssq::Table {
                    auto resolvedMatch = resolveScriptMatch(*self, matchText);
                    if (!resolvedMatch) return script::projectStatusResult(vm, resolvedMatch.status());
                    Match*              match = &resolvedMatch.value().get();
                    MissionPendingEvent event;
                    event.id = id;
                    if (kindText == "custom")
                        event.kind = MissionTriggerEventKind::Custom;
                    else if (kindText == "timer_elapsed")
                        event.kind = MissionTriggerEventKind::TimerElapsed;
                    else if (kindText == "region_entered")
                        event.kind = MissionTriggerEventKind::RegionEntered;
                    else if (kindText == "region_exited")
                        event.kind = MissionTriggerEventKind::RegionExited;
                    else if (kindText == "unit_died")
                        event.kind = MissionTriggerEventKind::UnitDied;
                    else if (kindText == "building_destroyed")
                        event.kind = MissionTriggerEventKind::BuildingDestroyed;
                    else if (kindText == "objective_completed")
                        event.kind = MissionTriggerEventKind::ObjectiveCompleted;
                    else if (kindText == "objective_failed")
                        event.kind = MissionTriggerEventKind::ObjectiveFailed;
                    else if (kindText == "match_started")
                        event.kind = MissionTriggerEventKind::MatchStarted;
                    else if (kindText == "match_finished")
                        event.kind = MissionTriggerEventKind::MatchFinished;
                    else
                        return script::projectStatusResult(
                            vm, Status::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                                  "RTS campaign event kind is invalid", "kind")));
                    return script::projectResult(vm, self->pushMatchCampaignEvent(*match, std::move(event)));
                });
    cls.addFunc("clearMatchCampaignActions", [vm](RTS* self, const std::string& matchText) -> ssq::Table {
        auto resolvedMatch = resolveScriptMatch(*self, matchText);
        if (!resolvedMatch) return script::projectStatusResult(vm, resolvedMatch.status());
        Match* match = &resolvedMatch.value().get();
        return script::projectResult(vm, self->clearMatchCampaignActions(*match));
    });
    cls.addFunc("startMatch", [vm](RTS* self, const std::string& matchText) -> ssq::Table {
        auto resolvedMatch = resolveScriptMatch(*self, matchText);
        if (!resolvedMatch) return script::projectStatusResult(vm, resolvedMatch.status());
        Match* match = &resolvedMatch.value().get();
        return script::projectResult(vm, self->startMatch(*match));
    });
    cls.addFunc(
        "surrenderMatch", [vm](RTS* self, const std::string& matchText, const std::string& factionText) -> ssq::Table {
            auto matchSubject = parseScriptSubject(matchText, "match");
            if (!matchSubject) return script::projectStatusResult(vm, matchSubject.status());
            auto factionSubject = parseScriptSubject(factionText, "faction");
            if (!factionSubject) return script::projectStatusResult(vm, factionSubject.status());
            Match*   match   = self->findMatch(matchSubject.value());
            Faction* faction = self->findFaction(factionSubject.value());
            if (match == nullptr || faction == nullptr)
                return script::projectStatusResult(
                    vm, Status::failure(Diagnostic::error(
                            DiagnosticCode::NotFound, "RTS match participant identity was not found", "participant")));
            return script::projectResult(vm, self->surrenderMatch(*match, *faction));
        });
    cls.addFunc("creditMatchScore",
                [vm](RTS* self, const std::string& matchText, int team, float amount) -> ssq::Table {
                    auto resolvedMatch = resolveScriptMatch(*self, matchText);
                    if (!resolvedMatch) return script::projectStatusResult(vm, resolvedMatch.status());
                    Match* match = &resolvedMatch.value().get();
                    return script::projectResult(vm, self->creditMatchScore(*match, team, static_cast<double>(amount)));
                });
    cls.addFunc("inspectMatch", [vm](RTS* self, const std::string& matchText) -> ssq::Table {
        auto resolvedMatch = resolveScriptMatch(*self, matchText);
        if (!resolvedMatch) return script::projectStatusResult(vm, resolvedMatch.status());
        Match* match = &resolvedMatch.value().get();
        return script::projectResult(vm, self->inspectMatch(*match), [](Value value) { return value; });
    });
    cls.addFunc("newUnit",
                [vm](RTS* self, const std::string& subjectText, const std::string& definitionText,
                     const std::string& factionText, float x, float y) -> ssq::Table {
                    auto subject = parseScriptSubject(subjectText, "subject");
                    if (!subject) return script::projectStatusResult(vm, subject.status());
                    auto definition = parseScriptDefinition(definitionText);
                    if (!definition) return script::projectStatusResult(vm, definition.status());
                    auto factionSubject = parseScriptSubject(factionText, "faction");
                    if (!factionSubject) return script::projectStatusResult(vm, factionSubject.status());
                    Faction* faction = self->findFaction(std::move(factionSubject).takeValue());
                    if (faction == nullptr)
                        return script::projectStatusResult(
                            vm, Status::failure(Diagnostic::error(DiagnosticCode::NotFound,
                                                                  "RTS script faction was not found", "faction")));
                    auto created = self->newFactionUnit(*faction, std::move(subject).takeValue(),
                                                        std::move(definition).takeValue());
                    if (!created) return script::projectStatusResult(vm, created.status());
                    Unit* unit        = std::move(created).takeValue();
                    unit->motion()->x = x;
                    unit->motion()->y = y;
                    return script::projectStatusResult(vm, Status::success(StatusCode::Applied),
                                                       Value(unit->identity()->subject.format()));
                });
    cls.addFunc("newBuilding",
                [vm](RTS* self, const std::string& subjectText, const std::string& definitionText,
                     const std::string& factionText, float x, float y) -> ssq::Table {
                    auto subject = parseScriptSubject(subjectText, "subject");
                    if (!subject) return script::projectStatusResult(vm, subject.status());
                    auto definition = parseScriptDefinition(definitionText);
                    if (!definition) return script::projectStatusResult(vm, definition.status());
                    auto factionSubject = parseScriptSubject(factionText, "faction");
                    if (!factionSubject) return script::projectStatusResult(vm, factionSubject.status());
                    Faction* faction = self->findFaction(std::move(factionSubject).takeValue());
                    if (faction == nullptr)
                        return script::projectStatusResult(
                            vm, Status::failure(Diagnostic::error(DiagnosticCode::NotFound,
                                                                  "RTS script faction was not found", "faction")));
                    auto created = self->newFactionBuilding(*faction, std::move(subject).takeValue(),
                                                            std::move(definition).takeValue());
                    if (!created) return script::projectStatusResult(vm, created.status());
                    Building* building            = std::move(created).takeValue();
                    building->placement()->worldX = x;
                    building->placement()->worldY = y;
                    return script::projectStatusResult(vm, Status::success(StatusCode::Applied),
                                                       Value(building->identity()->subject.format()));
                });
    cls.addFunc(
        "newResourceNode",
        [vm](RTS* self, const std::string& subjectText, const std::string& resource, float amount, float x, float y,
             int capacity) -> ssq::Table {
            auto subject = parseScriptSubject(subjectText, "subject");
            if (!subject) return script::projectStatusResult(vm, subject.status());
            if (capacity <= 0)
                return script::projectStatusResult(
                    vm,
                    Status::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                      "RTS script resource capacity must be positive", "capacity")));
            return script::projectResult(vm,
                                         self->newResourceNode(std::move(subject).takeValue(), resource, amount, {x, y},
                                                               static_cast<std::size_t>(capacity)),
                                         [](ResourceNode* node) { return Value(node->identity()->subject.format()); });
        });
    cls.addFunc("inspectState", [vm](RTS* self) -> ssq::Table {
        return script::projectStatusResult(vm, Status::success(), self->inspectState());
    });
    cls.addFunc("inspectFrameEvents", [vm](RTS* self) -> ssq::Table {
        return script::projectStatusResult(vm, Status::success(), self->inspectFrameEvents());
    });
    cls.addFunc("stepScript", [vm](RTS* self, float seconds) -> ssq::Table {
        return script::projectResult(vm, self->stepScript(static_cast<double>(seconds)),
                                     [](std::size_t processed) { return Value(static_cast<std::int64_t>(processed)); });
    });
    cls.addFunc("configureScriptWorld",
                [vm](RTS* self, int width, int height, float cellSize, float originX, float originY) -> ssq::Table {
                    return script::projectResult(vm,
                                                 self->configureScriptWorld(width, height, cellSize, originX, originY));
                });
    cls.addFunc("captureScriptCheckpoint", [vm](RTS* self, const std::string& name) -> ssq::Table {
        return script::projectResult(vm, self->captureScriptCheckpoint(name));
    });
    cls.addFunc("restoreScriptCheckpoint", [vm](RTS* self, const std::string& name) -> ssq::Table {
        return script::projectResult(vm, self->restoreScriptCheckpoint(name));
    });
    cls.addFunc("removeScriptCheckpoint", [vm](RTS* self, const std::string& name) -> ssq::Table {
        return script::projectResult(vm, self->removeScriptCheckpoint(name));
    });
    cls.addFunc("loadScriptContent", [vm](RTS* self, const std::string& json) -> ssq::Table {
        return script::projectResult(vm, self->loadScriptContent(json), [](ContentImportReceipt receipt) {
            return Value(Value::Object{{"inserted", static_cast<std::int64_t>(receipt.inserted)},
                                       {"replaced", static_cast<std::int64_t>(receipt.replaced)}});
        });
    });
    cls.addFunc("setScriptNavigationBlocked", [vm](RTS* self, int x, int y, bool blocked) -> ssq::Table {
        return script::projectResult(vm, self->setScriptNavigationBlocked(x, y, blocked));
    });
    cls.addFunc("setScriptNavigationCost", [vm](RTS* self, int x, int y, float cost) -> ssq::Table {
        return script::projectResult(vm, self->setScriptNavigationCost(x, y, cost));
    });
    cls.addFunc("setScriptTerrainElevation", [vm](RTS* self, int x, int y, float elevation) -> ssq::Table {
        return script::projectResult(vm, self->setScriptTerrainElevation(x, y, elevation));
    });
    cls.addFunc("scriptTerrainElevation", [vm](RTS* self, int x, int y) -> ssq::Table {
        return script::projectResult(vm, self->scriptTerrainElevation(x, y),
                                     [](float elevation) { return Value(static_cast<double>(elevation)); });
    });
    cls.addFunc("scriptCellVisible", [vm](RTS* self, const std::string& factionText, int x, int y) -> ssq::Table {
        auto subjectValue = parseScriptSubject(factionText, "faction");
        if (!subjectValue) return script::projectStatusResult(vm, subjectValue.status());
        Faction* faction = self->findFaction(subjectValue.value());
        if (faction == nullptr)
            return script::projectStatusResult(
                vm, Status::failure(Diagnostic::error(DiagnosticCode::NotFound,
                                                      "RTS fog faction identity was not found", "faction")));
        return script::projectResult(vm, self->scriptCellVisible(*faction, x, y),
                                     [](bool visible) { return Value(visible); });
    });
    cls.addFunc("scriptCellExplored", [vm](RTS* self, const std::string& factionText, int x, int y) -> ssq::Table {
        auto subjectValue = parseScriptSubject(factionText, "faction");
        if (!subjectValue) return script::projectStatusResult(vm, subjectValue.status());
        Faction* faction = self->findFaction(subjectValue.value());
        if (faction == nullptr)
            return script::projectStatusResult(
                vm, Status::failure(Diagnostic::error(DiagnosticCode::NotFound,
                                                      "RTS fog faction identity was not found", "faction")));
        return script::projectResult(vm, self->scriptCellExplored(*faction, x, y),
                                     [](bool explored) { return Value(explored); });
    });
    cls.addFunc("scriptContact",
                [vm](RTS* self, const std::string& factionText, const std::string& targetText) -> ssq::Table {
                    auto factionSubject = parseScriptSubject(factionText, "faction");
                    if (!factionSubject) return script::projectStatusResult(vm, factionSubject.status());
                    auto targetSubject = parseScriptSubject(targetText, "target");
                    if (!targetSubject) return script::projectStatusResult(vm, targetSubject.status());
                    Faction* faction = self->findFaction(factionSubject.value());
                    if (faction == nullptr)
                        return script::projectStatusResult(
                            vm, Status::failure(Diagnostic::error(
                                    DiagnosticCode::NotFound, "RTS fog faction identity was not found", "faction")));
                    return script::projectResult(vm, self->scriptContact(*faction, targetSubject.value()),
                                                 [](Value value) { return value; });
                });
    cls.addFunc("addScriptResource",
                [vm](RTS* self, const std::string& factionText, const std::string& resource,
                     std::int64_t amount) -> ssq::Table {
                    auto factionSubject = parseScriptSubject(factionText, "faction");
                    if (!factionSubject) return script::projectStatusResult(vm, factionSubject.status());
                    Faction* faction = self->findFaction(std::move(factionSubject).takeValue());
                    if (faction == nullptr)
                        return script::projectStatusResult(
                            vm, Status::failure(Diagnostic::error(DiagnosticCode::NotFound,
                                                                  "RTS script faction was not found", "faction")));
                    return script::projectResult(vm, self->addScriptResource(*faction, resource, amount));
                });
    cls.addFunc("scriptResource",
                [vm](RTS* self, const std::string& factionText, const std::string& resource) -> ssq::Table {
                    auto factionSubject = parseScriptSubject(factionText, "faction");
                    if (!factionSubject) return script::projectStatusResult(vm, factionSubject.status());
                    Faction* faction = self->findFaction(std::move(factionSubject).takeValue());
                    if (faction == nullptr)
                        return script::projectStatusResult(
                            vm, Status::failure(Diagnostic::error(DiagnosticCode::NotFound,
                                                                  "RTS script faction was not found", "faction")));
                    return script::projectResult(vm, self->scriptResource(*faction, resource),
                                                 [](std::int64_t amount) { return Value(amount); });
                });
    cls.addFunc("configureScriptAI",
                [vm](RTS* self, const std::string& factionText, const std::string& workerText,
                     const std::string& armyText, const std::string& targetBuildingText, int desiredWorkers,
                     int attackThreshold, float thinkInterval, float formationSpacing, bool enabled) -> ssq::Table {
                    auto factionSubject = parseScriptSubject(factionText, "faction");
                    if (!factionSubject) return script::projectStatusResult(vm, factionSubject.status());
                    auto worker = parseScriptDefinition(workerText);
                    if (!worker) return script::projectStatusResult(vm, worker.status());
                    auto army = parseScriptDefinition(armyText);
                    if (!army) return script::projectStatusResult(vm, army.status());
                    auto target = parseScriptDefinition(targetBuildingText);
                    if (!target) return script::projectStatusResult(vm, target.status());
                    Faction* faction = self->findFaction(factionSubject.value());
                    if (faction == nullptr)
                        return script::projectStatusResult(
                            vm, Status::failure(Diagnostic::error(DiagnosticCode::NotFound,
                                                                  "RTS script AI faction was not found", "faction")));
                    return script::projectResult(
                        vm,
                        self->configureScriptAI(*faction, worker.value(), army.value(), target.value(), desiredWorkers,
                                                attackThreshold, thinkInterval, formationSpacing, enabled));
                });
    cls.addFunc("queueScriptUnit",
                [vm](RTS* self, const std::string& producerText, const std::string& unitSubjectText,
                     const std::string& definitionText, int priority) -> ssq::Table {
                    auto producerSubject = parseScriptSubject(producerText, "producer");
                    if (!producerSubject) return script::projectStatusResult(vm, producerSubject.status());
                    Building* producer = self->findBuilding(producerSubject.value());
                    if (producer == nullptr)
                        return script::projectStatusResult(
                            vm, Status::failure(Diagnostic::error(DiagnosticCode::NotFound,
                                                                  "RTS script producer was not found", "producer")));
                    auto unitSubject = parseScriptSubject(unitSubjectText, "unitSubject");
                    if (!unitSubject) return script::projectStatusResult(vm, unitSubject.status());
                    auto definition = parseScriptDefinition(definitionText);
                    if (!definition) return script::projectStatusResult(vm, definition.status());
                    return script::projectResult(
                        vm, self->queueScriptUnit(*producer, unitSubject.value(), definition.value(), priority),
                        [](RTSBuildReceipt receipt) {
                            return Value(Value::Object{{"productionTaskId", std::move(receipt.productionTaskId)},
                                                       {"orderId", std::move(receipt.orderId)}});
                        });
                });
    cls.addFunc(
        "queueScriptReinforcement",
        [vm](RTS* self, const std::string& producerText, const std::string& unitSubjectText,
             const std::string& definitionText, int priority) -> ssq::Table {
            auto producerSubject = parseScriptSubject(producerText, "producer");
            if (!producerSubject) return script::projectStatusResult(vm, producerSubject.status());
            auto unitSubject = parseScriptSubject(unitSubjectText, "unitSubject");
            if (!unitSubject) return script::projectStatusResult(vm, unitSubject.status());
            auto definition = parseScriptDefinition(definitionText);
            if (!definition) return script::projectStatusResult(vm, definition.status());
            Building* producer = self->findBuilding(producerSubject.value());
            if (producer == nullptr)
                return script::projectStatusResult(
                    vm, Status::failure(Diagnostic::error(
                            DiagnosticCode::NotFound, "RTS script reinforcement producer was not found", "producer")));
            return script::projectResult(
                vm, self->queueScriptReinforcement(*producer, unitSubject.value(), definition.value(), priority),
                [](ReinforcementRequestReceipt receipt) {
                    return Value(Value::Object{{"requestedProduct", std::move(receipt.requestedProduct)},
                                               {"queuedProduct", std::move(receipt.queuedProduct)},
                                               {"productionTaskId", std::move(receipt.taskId)}});
                });
        });
    cls.addFunc(
        "startScriptConstruction",
        [vm](RTS* self, const std::string& factionText, const std::string& buildingSubjectText,
             const std::string& definitionText, float x, float y, const std::string& builderText) -> ssq::Table {
            auto factionSubject = parseScriptSubject(factionText, "faction");
            if (!factionSubject) return script::projectStatusResult(vm, factionSubject.status());
            auto buildingSubject = parseScriptSubject(buildingSubjectText, "buildingSubject");
            if (!buildingSubject) return script::projectStatusResult(vm, buildingSubject.status());
            auto definition = parseScriptDefinition(definitionText);
            if (!definition) return script::projectStatusResult(vm, definition.status());
            auto builderSubject = parseScriptSubject(builderText, "builder");
            if (!builderSubject) return script::projectStatusResult(vm, builderSubject.status());
            Faction* faction = self->findFaction(factionSubject.value());
            Unit*    builder = self->findUnit(builderSubject.value());
            if (faction == nullptr || builder == nullptr)
                return script::projectStatusResult(
                    vm, Status::failure(Diagnostic::error(DiagnosticCode::NotFound,
                                                          "RTS script construction faction or builder was not found",
                                                          "construction")));
            return script::projectResult(
                vm,
                self->startScriptConstruction(*faction, buildingSubject.value(), definition.value(), {x, y}, *builder),
                [](Building* building) { return Value(building->identity()->subject.format()); });
        });
    const auto buildingLifecycle = [vm](RTS* self, const std::string& buildingText, bool sell) -> ssq::Table {
        auto subjectValue = parseScriptSubject(buildingText, "building");
        if (!subjectValue) return script::projectStatusResult(vm, subjectValue.status());
        Building* building = self->findBuilding(subjectValue.value());
        if (building == nullptr)
            return script::projectStatusResult(
                vm, Status::failure(
                        Diagnostic::error(DiagnosticCode::NotFound, "RTS script building was not found", "building")));
        auto result = sell ? self->sellScriptBuilding(*building) : self->cancelScriptConstruction(*building);
        return script::projectResult(vm, std::move(result), [](resource::Receipt) { return Value(true); });
    };
    cls.addFunc("cancelScriptConstruction",
                [buildingLifecycle](RTS* self, const std::string& buildingText) -> ssq::Table {
                    return buildingLifecycle(self, buildingText, false);
                });
    cls.addFunc("sellScriptBuilding", [buildingLifecycle](RTS* self, const std::string& buildingText) -> ssq::Table {
        return buildingLifecycle(self, buildingText, true);
    });
    cls.addFunc(
        "queueScriptResearch",
        [vm](RTS* self, const std::string& producerText, const std::string& upgrade, int priority) -> ssq::Table {
            auto producerSubject = parseScriptSubject(producerText, "producer");
            if (!producerSubject) return script::projectStatusResult(vm, producerSubject.status());
            Building* producer = self->findBuilding(producerSubject.value());
            if (producer == nullptr)
                return script::projectStatusResult(
                    vm, Status::failure(Diagnostic::error(DiagnosticCode::NotFound,
                                                          "RTS script research producer was not found", "producer")));
            return script::projectResult(
                vm, self->queueScriptResearch(*producer, upgrade, priority), [](RTSBuildReceipt receipt) {
                    return Value(Value::Object{{"productionTaskId", std::move(receipt.productionTaskId)},
                                               {"orderId", std::move(receipt.orderId)}});
                });
        });
    cls.addFunc(
        "cancelScriptProduction", [vm](RTS* self, const std::string& producerText, int queueIndex) -> ssq::Table {
            auto producerSubject = parseScriptSubject(producerText, "producer");
            if (!producerSubject) return script::projectStatusResult(vm, producerSubject.status());
            Building* producer = self->findBuilding(producerSubject.value());
            if (producer == nullptr)
                return script::projectStatusResult(
                    vm, Status::failure(Diagnostic::error(DiagnosticCode::NotFound, "RTS script producer was not found",
                                                          "producer")));
            return script::projectResult(
                vm, self->cancelScriptProduction(*producer, queueIndex), [](RTSCancelProductionReceipt receipt) {
                    return Value(Value::Object{{"productionTaskId", std::move(receipt.productionTaskId)},
                                               {"orderId", std::move(receipt.orderId)}});
                });
        });
    cls.addFunc("castScriptAbility",
                [vm](RTS* self, const std::string& casterText, const std::string& ability,
                     const std::string& targetText, float x, float y) -> ssq::Table {
                    auto casterSubject = parseScriptSubject(casterText, "caster");
                    if (!casterSubject) return script::projectStatusResult(vm, casterSubject.status());
                    Unit* caster = self->findUnit(casterSubject.value());
                    if (caster == nullptr)
                        return script::projectStatusResult(
                            vm, Status::failure(Diagnostic::error(
                                    DiagnosticCode::NotFound, "RTS script ability caster was not found", "caster")));
                    SubjectRef target;
                    if (!targetText.empty()) {
                        auto parsed = parseScriptSubject(targetText, "target");
                        if (!parsed) return script::projectStatusResult(vm, parsed.status());
                        target = parsed.value();
                    }
                    return script::projectResult(vm, self->castScriptAbility(*caster, ability, target, {x, y}));
                });
    cls.addFunc("cancelScriptAbility", [vm](RTS* self, const std::string& casterText) -> ssq::Table {
        auto casterSubject = parseScriptSubject(casterText, "caster");
        if (!casterSubject) return script::projectStatusResult(vm, casterSubject.status());
        Unit* caster = self->findUnit(casterSubject.value());
        if (caster == nullptr)
            return script::projectStatusResult(
                vm, Status::failure(Diagnostic::error(DiagnosticCode::NotFound,
                                                      "RTS script ability caster was not found", "caster")));
        return script::projectResult(vm, self->cancelScriptAbility(*caster));
    });
    cls.addFunc("setBuildingRally",
                [vm](RTS* self, const std::string& producerText, float x, float y, bool attackMove,
                     bool groupedReinforcements) -> ssq::Table {
                    auto producerSubject = parseScriptSubject(producerText, "producer");
                    if (!producerSubject) return script::projectStatusResult(vm, producerSubject.status());
                    Building* producer = self->findBuilding(producerSubject.value());
                    if (producer == nullptr)
                        return script::projectStatusResult(
                            vm, Status::failure(Diagnostic::error(DiagnosticCode::NotFound,
                                                                  "RTS rally producer was not found", "producer")));
                    CommandSpec command;
                    command.kind   = attackMove ? OrderKind::AttackMove : OrderKind::Move;
                    command.target = {x, y};
                    return script::projectResult(vm, self->setBuildingRally(*producer, command, groupedReinforcements));
                });
    cls.addFunc("linkBuildingRally",
                [vm](RTS* self, const std::string& producerText, const std::string& sourceText) -> ssq::Table {
                    auto producerSubject = parseScriptSubject(producerText, "producer");
                    if (!producerSubject) return script::projectStatusResult(vm, producerSubject.status());
                    auto sourceSubject = parseScriptSubject(sourceText, "source");
                    if (!sourceSubject) return script::projectStatusResult(vm, sourceSubject.status());
                    Building* producer = self->findBuilding(producerSubject.value());
                    Building* source   = self->findBuilding(sourceSubject.value());
                    if (producer == nullptr || source == nullptr)
                        return script::projectStatusResult(
                            vm,
                            Status::failure(Diagnostic::error(
                                DiagnosticCode::NotFound, "RTS rally producer or source was not found", "building")));
                    return script::projectResult(vm, self->linkBuildingRally(*producer, *source));
                });
    cls.addFunc("clearBuildingRally", [vm](RTS* self, const std::string& producerText) -> ssq::Table {
        auto producerSubject = parseScriptSubject(producerText, "producer");
        if (!producerSubject) return script::projectStatusResult(vm, producerSubject.status());
        Building* producer = self->findBuilding(producerSubject.value());
        if (producer == nullptr)
            return script::projectStatusResult(
                vm, Status::failure(
                        Diagnostic::error(DiagnosticCode::NotFound, "RTS rally producer was not found", "producer")));
        return script::projectResult(vm, self->clearBuildingRally(*producer));
    });
    cls.addFunc(
        "setReinforcementLimit", [vm](RTS* self, const std::string& producerText, std::int64_t maximum) -> ssq::Table {
            if (maximum < 0)
                return script::projectStatusResult(
                    vm, Status::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                          "RTS reinforcement limit must be non-negative", "maximum")));
            auto producerSubject = parseScriptSubject(producerText, "producer");
            if (!producerSubject) return script::projectStatusResult(vm, producerSubject.status());
            Building* producer = self->findBuilding(producerSubject.value());
            if (producer == nullptr)
                return script::projectStatusResult(
                    vm, Status::failure(Diagnostic::error(DiagnosticCode::NotFound,
                                                          "RTS reinforcement producer was not found", "producer")));
            return script::projectResult(vm, self->setReinforcementLimit(*producer, static_cast<std::size_t>(maximum)));
        });
    cls.addFunc("setReinforcementTypeLimit",
                [vm](RTS* self, const std::string& producerText, const std::string& unitType,
                     std::int64_t maximum) -> ssq::Table {
                    if (maximum < 0)
                        return script::projectStatusResult(
                            vm, Status::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                                  "RTS reinforcement type limit must be non-negative",
                                                                  "maximum")));
                    auto producerSubject = parseScriptSubject(producerText, "producer");
                    if (!producerSubject) return script::projectStatusResult(vm, producerSubject.status());
                    Building* producer = self->findBuilding(producerSubject.value());
                    if (producer == nullptr)
                        return script::projectStatusResult(
                            vm, Status::failure(Diagnostic::error(
                                    DiagnosticCode::NotFound, "RTS reinforcement producer was not found", "producer")));
                    return script::projectResult(
                        vm, self->setReinforcementTypeLimit(*producer, unitType, static_cast<std::size_t>(maximum)));
                });
    cls.addFunc(
        "setReinforcementTypePriority",
        [vm](RTS* self, const std::string& producerText, const std::string& unitType, int priority) -> ssq::Table {
            auto producerSubject = parseScriptSubject(producerText, "producer");
            if (!producerSubject) return script::projectStatusResult(vm, producerSubject.status());
            Building* producer = self->findBuilding(producerSubject.value());
            if (producer == nullptr)
                return script::projectStatusResult(
                    vm, Status::failure(Diagnostic::error(DiagnosticCode::NotFound,
                                                          "RTS reinforcement producer was not found", "producer")));
            return script::projectResult(vm, self->setReinforcementTypePriority(*producer, unitType, priority));
        });
    cls.addFunc("setReinforcementFallback",
                [vm](RTS* self, const std::string& producerText, const std::string& preferred,
                     const std::string& fallback) -> ssq::Table {
                    auto producerSubject = parseScriptSubject(producerText, "producer");
                    if (!producerSubject) return script::projectStatusResult(vm, producerSubject.status());
                    Building* producer = self->findBuilding(producerSubject.value());
                    if (producer == nullptr)
                        return script::projectStatusResult(
                            vm, Status::failure(Diagnostic::error(
                                    DiagnosticCode::NotFound, "RTS reinforcement producer was not found", "producer")));
                    return script::projectResult(vm, self->setReinforcementFallback(*producer, preferred, fallback));
                });
    cls.addFunc("setReinforcementAutoCancel",
                [vm](RTS* self, const std::string& producerText, float seconds) -> ssq::Table {
                    auto producerSubject = parseScriptSubject(producerText, "producer");
                    if (!producerSubject) return script::projectStatusResult(vm, producerSubject.status());
                    Building* producer = self->findBuilding(producerSubject.value());
                    if (producer == nullptr)
                        return script::projectStatusResult(
                            vm, Status::failure(Diagnostic::error(
                                    DiagnosticCode::NotFound, "RTS reinforcement producer was not found", "producer")));
                    return script::projectResult(vm, self->setReinforcementAutoCancel(*producer, seconds));
                });
    cls.addFunc(
        "setReinforcementTransport",
        [vm](RTS* self, const std::string& producerText, const std::string& transportText,
             std::int64_t minimumLoad) -> ssq::Table {
            if (minimumLoad < 0)
                return script::projectStatusResult(
                    vm, Status::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                          "RTS reinforcement minimum load must be non-negative",
                                                          "minimumLoad")));
            auto producerSubject = parseScriptSubject(producerText, "producer");
            if (!producerSubject) return script::projectStatusResult(vm, producerSubject.status());
            Building* producer = self->findBuilding(producerSubject.value());
            if (producer == nullptr)
                return script::projectStatusResult(
                    vm, Status::failure(Diagnostic::error(DiagnosticCode::NotFound,
                                                          "RTS reinforcement producer was not found", "producer")));
            Unit* transport = nullptr;
            if (!transportText.empty()) {
                auto transportSubject = parseScriptSubject(transportText, "transport");
                if (!transportSubject) return script::projectStatusResult(vm, transportSubject.status());
                transport = self->findUnit(transportSubject.value());
                if (transport == nullptr)
                    return script::projectStatusResult(
                        vm, Status::failure(Diagnostic::error(
                                DiagnosticCode::NotFound, "RTS reinforcement transport was not found", "transport")));
            }
            return script::projectResult(
                vm, self->setReinforcementTransport(*producer, transport, static_cast<std::size_t>(minimumLoad)));
        });
    cls.addFunc("exportScriptCommandLog", [vm](RTS* self) -> ssq::Table {
        return script::projectResult(vm, self->exportScriptCommandLog(),
                                     [](std::string value) { return Value(std::move(value)); });
    });
    cls.addFunc("importScriptCommandLog", [vm](RTS* self, const std::string& text, bool clearExisting) -> ssq::Table {
        return script::projectResult(vm, self->importScriptCommandLog(text, clearExisting));
    });
    cls.addFunc("queueScriptConstructionCommand",
                [vm](RTS* self, std::int64_t tick, const std::string& factionText, const std::string& builderText,
                     const std::string& buildingSubjectText, const std::string& definitionText, float x,
                     float y) -> ssq::Table {
                    if (tick < 0)
                        return script::projectStatusResult(
                            vm, Status::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                                  "RTS replay tick must be non-negative", "tick")));
                    auto faction = parseScriptSubject(factionText, "faction");
                    if (!faction) return script::projectStatusResult(vm, faction.status());
                    auto builder = parseScriptSubject(builderText, "builder");
                    if (!builder) return script::projectStatusResult(vm, builder.status());
                    auto result = parseScriptSubject(buildingSubjectText, "buildingSubject");
                    if (!result) return script::projectStatusResult(vm, result.status());
                    auto definition = parseScriptDefinition(definitionText);
                    if (!definition) return script::projectStatusResult(vm, definition.status());
                    RTSReplayCommand replay;
                    replay.tick          = SimulationTick{static_cast<std::uint64_t>(tick)};
                    replay.operation     = RTSReplayOperation::Construction;
                    replay.units         = {builder.value()};
                    replay.faction       = faction.value();
                    replay.resultSubject = result.value();
                    replay.definition    = definition.value();
                    replay.point         = {x, y};
                    return script::projectResult(vm, self->queueScriptCommand(std::move(replay)));
                });
    cls.addFunc("queueScriptProductionCommand",
                [vm](RTS* self, std::int64_t tick, const std::string& producerText, const std::string& unitSubjectText,
                     const std::string& definitionText, int priority) -> ssq::Table {
                    if (tick < 0)
                        return script::projectStatusResult(
                            vm, Status::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                                  "RTS replay tick must be non-negative", "tick")));
                    auto producer = parseScriptSubject(producerText, "producer");
                    if (!producer) return script::projectStatusResult(vm, producer.status());
                    auto result = parseScriptSubject(unitSubjectText, "unitSubject");
                    if (!result) return script::projectStatusResult(vm, result.status());
                    auto definition = parseScriptDefinition(definitionText);
                    if (!definition) return script::projectStatusResult(vm, definition.status());
                    RTSReplayCommand replay;
                    replay.tick          = SimulationTick{static_cast<std::uint64_t>(tick)};
                    replay.operation     = RTSReplayOperation::Production;
                    replay.producer      = producer.value();
                    replay.resultSubject = result.value();
                    replay.definition    = definition.value();
                    replay.priority      = priority;
                    return script::projectResult(vm, self->queueScriptCommand(std::move(replay)));
                });
    cls.addFunc("queueScriptReinforcementCommand",
                [vm](RTS* self, std::int64_t tick, const std::string& producerText, const std::string& unitSubjectText,
                     const std::string& definitionText, int priority) -> ssq::Table {
                    if (tick < 0)
                        return script::projectStatusResult(
                            vm, Status::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                                  "RTS replay tick must be non-negative", "tick")));
                    auto producer = parseScriptSubject(producerText, "producer");
                    if (!producer) return script::projectStatusResult(vm, producer.status());
                    auto result = parseScriptSubject(unitSubjectText, "unitSubject");
                    if (!result) return script::projectStatusResult(vm, result.status());
                    auto definition = parseScriptDefinition(definitionText);
                    if (!definition) return script::projectStatusResult(vm, definition.status());
                    RTSReplayCommand replay;
                    replay.tick          = SimulationTick{static_cast<std::uint64_t>(tick)};
                    replay.operation     = RTSReplayOperation::ReinforcementProduction;
                    replay.producer      = producer.value();
                    replay.resultSubject = result.value();
                    replay.definition    = definition.value();
                    replay.priority      = priority;
                    return script::projectResult(vm, self->queueScriptCommand(std::move(replay)));
                });
    cls.addFunc("queueScriptResearchCommand",
                [vm](RTS* self, std::int64_t tick, const std::string& producerText, const std::string& upgrade,
                     int priority) -> ssq::Table {
                    if (tick < 0)
                        return script::projectStatusResult(
                            vm, Status::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                                  "RTS replay tick must be non-negative", "tick")));
                    auto producer = parseScriptSubject(producerText, "producer");
                    if (!producer) return script::projectStatusResult(vm, producer.status());
                    RTSReplayCommand replay;
                    replay.tick      = SimulationTick{static_cast<std::uint64_t>(tick)};
                    replay.operation = RTSReplayOperation::Research;
                    replay.producer  = producer.value();
                    replay.value     = upgrade;
                    replay.priority  = priority;
                    return script::projectResult(vm, self->queueScriptCommand(std::move(replay)));
                });
    cls.addFunc("queueScriptAbilityCommand",
                [vm](RTS* self, std::int64_t tick, const std::string& casterText, const std::string& ability,
                     const std::string& targetText, float x, float y) -> ssq::Table {
                    if (tick < 0)
                        return script::projectStatusResult(
                            vm, Status::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                                  "RTS replay tick must be non-negative", "tick")));
                    auto caster = parseScriptSubject(casterText, "caster");
                    if (!caster) return script::projectStatusResult(vm, caster.status());
                    SubjectRef target;
                    if (!targetText.empty()) {
                        auto parsed = parseScriptSubject(targetText, "target");
                        if (!parsed) return script::projectStatusResult(vm, parsed.status());
                        target = parsed.value();
                    }
                    RTSReplayCommand replay;
                    replay.tick         = SimulationTick{static_cast<std::uint64_t>(tick)};
                    replay.operation    = RTSReplayOperation::Ability;
                    replay.units        = {caster.value()};
                    replay.value        = ability;
                    replay.targetEntity = target;
                    replay.point        = {x, y};
                    return script::projectResult(vm, self->queueScriptCommand(std::move(replay)));
                });
    cls.addFunc("queueScriptCancelProductionCommand",
                [vm](RTS* self, std::int64_t tick, const std::string& producerText, int queueIndex) -> ssq::Table {
                    if (tick < 0)
                        return script::projectStatusResult(
                            vm, Status::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                                  "RTS replay tick must be non-negative", "tick")));
                    auto producer = parseScriptSubject(producerText, "producer");
                    if (!producer) return script::projectStatusResult(vm, producer.status());
                    RTSReplayCommand replay;
                    replay.tick      = SimulationTick{static_cast<std::uint64_t>(tick)};
                    replay.operation = RTSReplayOperation::CancelProduction;
                    replay.producer  = producer.value();
                    replay.priority  = queueIndex;
                    return script::projectResult(vm, self->queueScriptCommand(std::move(replay)));
                });
    cls.addFunc("queueScriptCancelAbilityCommand",
                [vm](RTS* self, std::int64_t tick, const std::vector<std::string>& subjectTexts) -> ssq::Table {
                    if (tick < 0)
                        return script::projectStatusResult(
                            vm, Status::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                                  "RTS replay tick must be non-negative", "tick")));
                    auto subjects = parseScriptSubjects(subjectTexts);
                    if (!subjects) return script::projectStatusResult(vm, subjects.status());
                    RTSReplayCommand replay;
                    replay.tick      = SimulationTick{static_cast<std::uint64_t>(tick)};
                    replay.operation = RTSReplayOperation::CancelAbility;
                    replay.units     = std::move(subjects).takeValue();
                    return script::projectResult(vm, self->queueScriptCommand(std::move(replay)));
                });
    cls.addFunc("queueScriptFireSupportCommand",
                [vm](RTS* self, std::int64_t tick, const std::string& requesterText, float x, float y, float radius,
                     int shotsPerResponder, int maxResponders) -> ssq::Table {
                    if (tick < 0 || maxResponders < 0)
                        return script::projectStatusResult(
                            vm, Status::failure(Diagnostic::error(
                                    DiagnosticCode::InvalidArgument,
                                    "RTS fire-support tick and responder limit must be non-negative", "fireSupport")));
                    auto requester = parseScriptSubject(requesterText, "requester");
                    if (!requester) return script::projectStatusResult(vm, requester.status());
                    RTSReplayCommand replay;
                    replay.tick           = SimulationTick{static_cast<std::uint64_t>(tick)};
                    replay.operation      = RTSReplayOperation::RequestFireSupport;
                    replay.producer       = requester.value();
                    replay.point          = {x, y};
                    replay.command.radius = radius;
                    replay.priority       = shotsPerResponder;
                    replay.limit          = static_cast<std::size_t>(maxResponders);
                    return script::projectResult(vm, self->queueScriptCommand(std::move(replay)));
                });
    cls.addFunc("queueScriptCancelFireSupportCommand",
                [vm](RTS* self, std::int64_t tick, const std::string& requesterText) -> ssq::Table {
                    if (tick < 0)
                        return script::projectStatusResult(
                            vm, Status::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                                  "RTS replay tick must be non-negative", "tick")));
                    auto requester = parseScriptSubject(requesterText, "requester");
                    if (!requester) return script::projectStatusResult(vm, requester.status());
                    RTSReplayCommand replay;
                    replay.tick      = SimulationTick{static_cast<std::uint64_t>(tick)};
                    replay.operation = RTSReplayOperation::CancelFireSupport;
                    replay.producer  = requester.value();
                    return script::projectResult(vm, self->queueScriptCommand(std::move(replay)));
                });
    const auto queueBuildingLifecycle = [vm](RTS* self, std::int64_t tick, const std::string& buildingText,
                                             RTSReplayOperation operation) -> ssq::Table {
        if (tick < 0)
            return script::projectStatusResult(
                vm, Status::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                      "RTS replay tick must be non-negative", "tick")));
        auto building = parseScriptSubject(buildingText, "building");
        if (!building) return script::projectStatusResult(vm, building.status());
        RTSReplayCommand replay;
        replay.tick      = SimulationTick{static_cast<std::uint64_t>(tick)};
        replay.operation = operation;
        replay.producer  = building.value();
        return script::projectResult(vm, self->queueScriptCommand(std::move(replay)));
    };
    cls.addFunc("queueScriptCancelConstructionCommand",
                [queueBuildingLifecycle](RTS* self, std::int64_t tick, const std::string& buildingText) -> ssq::Table {
                    return queueBuildingLifecycle(self, tick, buildingText, RTSReplayOperation::CancelConstruction);
                });
    cls.addFunc("queueScriptSellBuildingCommand",
                [queueBuildingLifecycle](RTS* self, std::int64_t tick, const std::string& buildingText) -> ssq::Table {
                    return queueBuildingLifecycle(self, tick, buildingText, RTSReplayOperation::SellBuilding);
                });
    cls.addFunc("queueScriptMove",
                [vm](RTS* self, std::int64_t tick, const std::vector<std::string>& subjectTexts, float x,
                     float y) -> ssq::Table {
                    if (tick < 0)
                        return script::projectStatusResult(
                            vm, Status::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                                  "RTS replay tick must be non-negative", "tick")));
                    auto subjects = parseScriptSubjects(subjectTexts);
                    if (!subjects) return script::projectStatusResult(vm, subjects.status());
                    RTSReplayCommand replay;
                    replay.tick              = SimulationTick{static_cast<std::uint64_t>(tick)};
                    replay.units             = std::move(subjects).takeValue();
                    replay.command.kind      = OrderKind::Move;
                    replay.command.target    = {x, y};
                    replay.formation.kind    = FormationKind::Grid;
                    replay.formation.spacing = 1.0f;
                    return script::projectResult(vm, self->queueScriptCommand(std::move(replay)));
                });
    cls.addFunc("queueScriptAttackMove",
                [vm](RTS* self, std::int64_t tick, const std::vector<std::string>& subjectTexts, float x,
                     float y) -> ssq::Table {
                    if (tick < 0)
                        return script::projectStatusResult(
                            vm, Status::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                                  "RTS replay tick must be non-negative", "tick")));
                    auto subjects = parseScriptSubjects(subjectTexts);
                    if (!subjects) return script::projectStatusResult(vm, subjects.status());
                    RTSReplayCommand replay;
                    replay.tick              = SimulationTick{static_cast<std::uint64_t>(tick)};
                    replay.units             = std::move(subjects).takeValue();
                    replay.command.kind      = OrderKind::AttackMove;
                    replay.command.target    = {x, y};
                    replay.formation.kind    = FormationKind::Grid;
                    replay.formation.spacing = 1.0f;
                    return script::projectResult(vm, self->queueScriptCommand(std::move(replay)));
                });
    cls.addFunc("queueScriptAttack",
                [vm](RTS* self, std::int64_t tick, const std::vector<std::string>& subjectTexts,
                     const std::string& targetText) -> ssq::Table {
                    if (tick < 0)
                        return script::projectStatusResult(
                            vm, Status::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                                  "RTS replay tick must be non-negative", "tick")));
                    auto subjects = parseScriptSubjects(subjectTexts);
                    if (!subjects) return script::projectStatusResult(vm, subjects.status());
                    auto targetSubject = parseScriptSubject(targetText, "target");
                    if (!targetSubject) return script::projectStatusResult(vm, targetSubject.status());
                    ecs::Entity* target = self->findUnit(targetSubject.value());
                    if (target == nullptr) target = self->findBuilding(targetSubject.value());
                    if (target == nullptr)
                        return script::projectStatusResult(
                            vm, Status::failure(Diagnostic::error(
                                    DiagnosticCode::NotFound, "RTS replay target identity was not found", "target")));
                    RTSReplayCommand replay;
                    replay.tick                 = SimulationTick{static_cast<std::uint64_t>(tick)};
                    replay.units                = std::move(subjects).takeValue();
                    replay.command.kind         = OrderKind::Attack;
                    replay.command.targetEntity = ecs::handle_of(target);
                    replay.targetEntity         = targetSubject.value();
                    return script::projectResult(vm, self->queueScriptCommand(std::move(replay)));
                });
    cls.addFunc("queueScriptSuppressAreaCommand",
                [vm](RTS* self, std::int64_t tick, const std::vector<std::string>& subjectTexts, float startX,
                     float startY, float endX, float endY, float width, int shotsPerUnit) -> ssq::Table {
                    if (tick < 0)
                        return script::projectStatusResult(
                            vm, Status::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                                  "RTS replay tick must be non-negative", "tick")));
                    auto subjects = parseScriptSubjects(subjectTexts);
                    if (!subjects) return script::projectStatusResult(vm, subjects.status());
                    RTSReplayCommand replay;
                    replay.tick                    = SimulationTick{static_cast<std::uint64_t>(tick)};
                    replay.operation               = RTSReplayOperation::SuppressArea;
                    replay.units                   = std::move(subjects).takeValue();
                    replay.command.kind            = OrderKind::SuppressArea;
                    replay.command.target          = {startX, startY};
                    replay.command.secondaryTarget = {endX, endY};
                    replay.command.radius          = width;
                    replay.priority                = shotsPerUnit;
                    return script::projectResult(vm, self->queueScriptCommand(std::move(replay)));
                });
    cls.addFunc("queueScriptEscortCommand",
                [vm](RTS* self, std::int64_t tick, const std::vector<std::string>& subjectTexts,
                     const std::string& targetText, float guardRadius, float spacing) -> ssq::Table {
                    if (tick < 0)
                        return script::projectStatusResult(
                            vm, Status::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                                  "RTS replay tick must be non-negative", "tick")));
                    auto subjects = parseScriptSubjects(subjectTexts);
                    if (!subjects) return script::projectStatusResult(vm, subjects.status());
                    auto target = parseScriptSubject(targetText, "target");
                    if (!target) return script::projectStatusResult(vm, target.status());
                    RTSReplayCommand replay;
                    replay.tick              = SimulationTick{static_cast<std::uint64_t>(tick)};
                    replay.operation         = RTSReplayOperation::Escort;
                    replay.units             = std::move(subjects).takeValue();
                    replay.targetEntity      = target.value();
                    replay.command.kind      = OrderKind::Escort;
                    replay.command.radius    = guardRadius;
                    replay.formation.spacing = spacing;
                    return script::projectResult(vm, self->queueScriptCommand(std::move(replay)));
                });
    const auto queueUnitOrder = [vm](RTS* self, std::int64_t tick, const std::vector<std::string>& subjectTexts,
                                     OrderKind kind, WorldPosition point, SubjectRef target, bool append,
                                     float formationSpacing) -> ssq::Table {
        if (tick < 0)
            return script::projectStatusResult(
                vm, Status::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                      "RTS replay tick must be non-negative", "tick")));
        if (formationSpacing == 0.0f || !std::isfinite(formationSpacing))
            return script::projectStatusResult(
                vm, Status::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                      "RTS replay formation spacing must be positive", "spacing")));
        auto subjects = parseScriptSubjects(subjectTexts);
        if (!subjects) return script::projectStatusResult(vm, subjects.status());
        RTSReplayCommand replay;
        replay.tick           = SimulationTick{static_cast<std::uint64_t>(tick)};
        replay.units          = std::move(subjects).takeValue();
        replay.command.kind   = kind;
        replay.command.target = point;
        replay.command.append = append;
        replay.targetEntity   = target;
        if (formationSpacing > 0.0f) {
            replay.formation.kind    = FormationKind::Grid;
            replay.formation.spacing = formationSpacing;
        }
        return script::projectResult(vm, self->queueScriptCommand(std::move(replay)));
    };
    cls.addFunc("queueScriptStopCommand",
                [queueUnitOrder](RTS* self, std::int64_t tick, const std::vector<std::string>& subjects) -> ssq::Table {
                    return queueUnitOrder(self, tick, subjects, OrderKind::Stop, {}, {}, false, -1.0f);
                });
    cls.addFunc("queueScriptHoldCommand",
                [queueUnitOrder](RTS* self, std::int64_t tick, const std::vector<std::string>& subjects) -> ssq::Table {
                    return queueUnitOrder(self, tick, subjects, OrderKind::HoldPosition, {}, {}, false, -1.0f);
                });
    cls.addFunc("queueScriptPatrolCommand",
                [queueUnitOrder](RTS* self, std::int64_t tick, const std::vector<std::string>& subjects, float x,
                                 float y) -> ssq::Table {
                    return queueUnitOrder(self, tick, subjects, OrderKind::Patrol, {x, y}, {}, false, -1.0f);
                });
    cls.addFunc("queueScriptAttackGroundCommand",
                [queueUnitOrder](RTS* self, std::int64_t tick, const std::vector<std::string>& subjects, float x,
                                 float y, bool append) -> ssq::Table {
                    return queueUnitOrder(self, tick, subjects, OrderKind::AttackGround, {x, y}, {}, append, -1.0f);
                });
    cls.addFunc(
        "queueScriptAppendMoveCommand",
        [vm, queueUnitOrder](RTS* self, std::int64_t tick, const std::vector<std::string>& subjects, float x, float y,
                             float spacing) -> ssq::Table {
            if (!std::isfinite(spacing) || spacing <= 0.0f)
                return script::projectStatusResult(
                    vm, Status::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                          "RTS replay formation spacing must be positive", "spacing")));
            return queueUnitOrder(self, tick, subjects, OrderKind::Move, {x, y}, {}, true, spacing);
        });
    cls.addFunc(
        "queueScriptAppendAttackMoveCommand",
        [vm, queueUnitOrder](RTS* self, std::int64_t tick, const std::vector<std::string>& subjects, float x, float y,
                             float spacing) -> ssq::Table {
            if (!std::isfinite(spacing) || spacing <= 0.0f)
                return script::projectStatusResult(
                    vm, Status::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                          "RTS replay formation spacing must be positive", "spacing")));
            return queueUnitOrder(self, tick, subjects, OrderKind::AttackMove, {x, y}, {}, true, spacing);
        });
    const auto queueEntityOrder = [vm, queueUnitOrder](RTS* self, std::int64_t tick,
                                                       const std::vector<std::string>& subjects,
                                                       const std::string& targetText, OrderKind kind) -> ssq::Table {
        auto target = parseScriptSubject(targetText, "target");
        if (!target) return script::projectStatusResult(vm, target.status());
        return queueUnitOrder(self, tick, subjects, kind, {}, target.value(), false, -1.0f);
    };
    cls.addFunc("queueScriptRepairCommand",
                [queueEntityOrder](RTS* self, std::int64_t tick, const std::vector<std::string>& subjects,
                                   const std::string& target) -> ssq::Table {
                    return queueEntityOrder(self, tick, subjects, target, OrderKind::Repair);
                });
    cls.addFunc("queueScriptCaptureCommand",
                [queueEntityOrder](RTS* self, std::int64_t tick, const std::vector<std::string>& subjects,
                                   const std::string& target) -> ssq::Table {
                    return queueEntityOrder(self, tick, subjects, target, OrderKind::Capture);
                });
    cls.addFunc("queueScriptGarrisonCommand",
                [queueEntityOrder](RTS* self, std::int64_t tick, const std::vector<std::string>& subjects,
                                   const std::string& target) -> ssq::Table {
                    return queueEntityOrder(self, tick, subjects, target, OrderKind::Garrison);
                });
    cls.addFunc("queueScriptBoardTransportCommand",
                [queueEntityOrder](RTS* self, std::int64_t tick, const std::vector<std::string>& subjects,
                                   const std::string& target) -> ssq::Table {
                    return queueEntityOrder(self, tick, subjects, target, OrderKind::BoardTransport);
                });
    script_internal::exposeFormationBindings(cls);
    script_internal::exposeCrowdSurfaceBindings(cls);
    script_internal::exposeEconomyBindings(cls);
    script_internal::exposeStageBindings(cls);
    cls.addFunc("attackUnits",
                [vm](RTS* self, const std::vector<std::string>& subjectTexts, const std::string& targetText,
                     bool append) -> ssq::Table {
                    auto subjects = parseScriptSubjects(subjectTexts);
                    if (!subjects) return script::projectStatusResult(vm, subjects.status());
                    auto targetSubject = parseScriptSubject(targetText, "target");
                    if (!targetSubject) return script::projectStatusResult(vm, targetSubject.status());
                    ecs::Entity* target = self->findUnit(targetSubject.value());
                    if (target == nullptr) target = self->findBuilding(targetSubject.value());
                    if (target == nullptr)
                        return script::projectStatusResult(
                            vm, Status::failure(Diagnostic::error(
                                    DiagnosticCode::NotFound, "RTS attack target identity was not found", "target")));
                    CommandSpec command;
                    command.kind         = OrderKind::Attack;
                    command.targetEntity = ecs::handle_of(target);
                    command.append       = append;
                    return script::projectResult(vm, self->commandUnits(std::move(subjects).takeValue(), command),
                                                 fanOutValue);
                });
    cls.addFunc(
        "attackGroundUnits",
        [vm](RTS* self, const std::vector<std::string>& subjectTexts, float x, float y, bool append) -> ssq::Table {
            auto subjects = parseScriptSubjects(subjectTexts);
            if (!subjects) return script::projectStatusResult(vm, subjects.status());
            CommandSpec command;
            command.kind   = OrderKind::AttackGround;
            command.target = {x, y};
            command.append = append;
            return script::projectResult(vm, self->commandUnits(std::move(subjects).takeValue(), command), fanOutValue);
        });
    cls.addFunc("suppressAreaUnits",
                [vm](RTS* self, const std::vector<std::string>& subjectTexts, float startX, float startY, float endX,
                     float endY, float width, int shotsPerUnit) -> ssq::Table {
                    auto subjects = parseScriptSubjects(subjectTexts);
                    if (!subjects) return script::projectStatusResult(vm, subjects.status());
                    return script::projectResult(vm,
                                                 self->suppressArea(std::move(subjects).takeValue(), {startX, startY},
                                                                    {endX, endY}, width, shotsPerUnit),
                                                 fanOutValue);
                });
    cls.addFunc("escortUnits",
                [vm](RTS* self, const std::vector<std::string>& subjectTexts, const std::string& targetText,
                     float guardRadius, float spacing) -> ssq::Table {
                    auto subjects = parseScriptSubjects(subjectTexts);
                    if (!subjects) return script::projectStatusResult(vm, subjects.status());
                    auto target = parseScriptSubject(targetText, "target");
                    if (!target) return script::projectStatusResult(vm, target.status());
                    return script::projectResult(
                        vm, self->escortUnits(std::move(subjects).takeValue(), target.value(), guardRadius, spacing),
                        fanOutValue);
                });
    cls.addFunc("setUnitMovementPriority",
                [vm](RTS* self, const std::vector<std::string>& subjectTexts, int priority) -> ssq::Table {
                    auto subjects = parseScriptSubjects(subjectTexts);
                    if (!subjects) return script::projectStatusResult(vm, subjects.status());
                    return script::projectResult(
                        vm, self->setUnitMovementPriority(std::move(subjects).takeValue(), priority));
                });
    cls.addFunc("assignWorker",
                [vm](RTS* self, const std::string& workerText, const std::string& nodeText,
                     const std::string& dropoffText) -> ssq::Table {
                    auto workerSubject = parseScriptSubject(workerText, "worker");
                    if (!workerSubject) return script::projectStatusResult(vm, workerSubject.status());
                    auto nodeSubject = parseScriptSubject(nodeText, "node");
                    if (!nodeSubject) return script::projectStatusResult(vm, nodeSubject.status());
                    auto dropoffSubject = parseScriptSubject(dropoffText, "dropoff");
                    if (!dropoffSubject) return script::projectStatusResult(vm, dropoffSubject.status());
                    auto* worker  = self->findUnit(workerSubject.value());
                    auto* node    = self->findResourceNode(nodeSubject.value());
                    auto* dropoff = self->findBuilding(dropoffSubject.value());
                    if (worker == nullptr || node == nullptr || dropoff == nullptr)
                        return script::projectStatusResult(
                            vm,
                            Status::failure(Diagnostic::error(
                                DiagnosticCode::NotFound, "RTS worker assignment root was not found", "assignment")));
                    return script::projectResult(vm, self->assignWorker(*worker, *node, *dropoff));
                });
    cls.addFunc("setWorkerAutoAssignment",
                [vm](RTS* self, const std::vector<std::string>& subjectTexts, bool enabled) -> ssq::Table {
                    auto subjects = parseScriptSubjects(subjectTexts);
                    if (!subjects) return script::projectStatusResult(vm, subjects.status());
                    return script::projectResult(
                        vm, self->setWorkerAutoAssignment(std::move(subjects).takeValue(), enabled));
                });
    cls.addFunc("configureAutoConstruction",
                [vm](RTS* self, const std::string& factionText, bool enabled, int maxBuildersPerSite,
                     int reserveWorkers) -> ssq::Table {
                    auto subject = parseScriptSubject(factionText, "faction");
                    if (!subject) return script::projectStatusResult(vm, subject.status());
                    auto* faction = self->findFaction(subject.value());
                    if (faction == nullptr)
                        return script::projectStatusResult(
                            vm, Status::failure(Diagnostic::error(DiagnosticCode::NotFound,
                                                                  "RTS workforce faction was not found", "faction")));
                    const auto workforce = faction->workforce();
                    return script::projectResult(
                        vm,
                        self->configureWorkforce(*faction, enabled, maxBuildersPerSite, workforce->autoRepair,
                                                 static_cast<int>(workforce->maxRepairersPerBuilding), reserveWorkers));
                });
    cls.addFunc("configureAutoRepair",
                [vm](RTS* self, const std::string& factionText, bool enabled, int maxRepairersPerBuilding,
                     int reserveWorkers) -> ssq::Table {
                    auto subject = parseScriptSubject(factionText, "faction");
                    if (!subject) return script::projectStatusResult(vm, subject.status());
                    auto* faction = self->findFaction(subject.value());
                    if (faction == nullptr)
                        return script::projectStatusResult(
                            vm, Status::failure(Diagnostic::error(DiagnosticCode::NotFound,
                                                                  "RTS workforce faction was not found", "faction")));
                    const auto workforce = faction->workforce();
                    return script::projectResult(
                        vm, self->configureWorkforce(*faction, workforce->autoConstruction,
                                                     static_cast<int>(workforce->maxBuildersPerSite), enabled,
                                                     maxRepairersPerBuilding, reserveWorkers));
                });
    cls.addFunc(
        "assignBuilder", [vm](RTS* self, const std::string& workerText, const std::string& buildingText) -> ssq::Table {
            auto workerSubject = parseScriptSubject(workerText, "worker");
            if (!workerSubject) return script::projectStatusResult(vm, workerSubject.status());
            auto buildingSubject = parseScriptSubject(buildingText, "building");
            if (!buildingSubject) return script::projectStatusResult(vm, buildingSubject.status());
            auto* worker   = self->findUnit(workerSubject.value());
            auto* building = self->findBuilding(buildingSubject.value());
            if (worker == nullptr || building == nullptr)
                return script::projectStatusResult(
                    vm, Status::failure(Diagnostic::error(DiagnosticCode::NotFound,
                                                          "RTS builder assignment root was not found", "assignment")));
            return script::projectResult(vm, self->assignBuilder(*worker, *building),
                                         [](std::string id) { return Value(std::move(id)); });
        });
    cls.addFunc("addUnitReserveAmmo", [vm](RTS* self, const std::string& subjectText, int rounds) -> ssq::Table {
        auto subject = parseScriptSubject(subjectText, "unit");
        if (!subject) return script::projectStatusResult(vm, subject.status());
        auto* unit = self->findUnit(subject.value());
        if (unit == nullptr)
            return script::projectStatusResult(
                vm, Status::failure(Diagnostic::error(DiagnosticCode::NotFound,
                                                      "RTS reserve-ammunition unit was not found", "unit")));
        return script::projectResult(vm, self->addUnitReserveAmmo(*unit, rounds),
                                     [](int value) { return Value(static_cast<std::int64_t>(value)); });
    });
    cls.addFunc("addUnitAmmoSupply", [vm](RTS* self, const std::string& subjectText, float rounds) -> ssq::Table {
        auto subject = parseScriptSubject(subjectText, "unit");
        if (!subject) return script::projectStatusResult(vm, subject.status());
        auto* unit = self->findUnit(subject.value());
        if (unit == nullptr)
            return script::projectStatusResult(
                vm, Status::failure(Diagnostic::error(DiagnosticCode::NotFound,
                                                      "RTS ammunition-supply unit was not found", "unit")));
        return script::projectResult(vm, self->addUnitAmmoSupply(*unit, rounds),
                                     [](float value) { return Value(static_cast<double>(value)); });
    });
    cls.addFunc("addBuildingAmmoSupply", [vm](RTS* self, const std::string& subjectText, float rounds) -> ssq::Table {
        auto subject = parseScriptSubject(subjectText, "building");
        if (!subject) return script::projectStatusResult(vm, subject.status());
        auto* building = self->findBuilding(subject.value());
        if (building == nullptr)
            return script::projectStatusResult(
                vm, Status::failure(Diagnostic::error(DiagnosticCode::NotFound,
                                                      "RTS ammunition-supply building was not found", "building")));
        return script::projectResult(vm, self->addBuildingAmmoSupply(*building, rounds),
                                     [](float value) { return Value(static_cast<double>(value)); });
    });
    cls.addFunc("setUnitAutoResupply", [vm](RTS* self, const std::string& subjectText, bool enabled) -> ssq::Table {
        auto subject = parseScriptSubject(subjectText, "unit");
        if (!subject) return script::projectStatusResult(vm, subject.status());
        auto* unit = self->findUnit(subject.value());
        if (unit == nullptr)
            return script::projectStatusResult(
                vm, Status::failure(Diagnostic::error(DiagnosticCode::NotFound,
                                                      "RTS automatic-resupply unit was not found", "unit")));
        return script::projectResult(vm, self->setUnitAutoResupply(*unit, enabled));
    });
    cls.addFunc(
        "heal",
        [vm](RTS* self, const std::string& sourceText, const std::string& targetText, float amount) -> ssq::Table {
            auto source = parseScriptSubject(sourceText, "source");
            if (!source) return script::projectStatusResult(vm, source.status());
            auto target = parseScriptSubject(targetText, "target");
            if (!target) return script::projectStatusResult(vm, target.status());
            return script::projectResult(vm, self->heal(source.value(), target.value(), static_cast<double>(amount)),
                                         [](double applied) { return Value(applied); });
        });
    cls.addFunc(
        "applyStatusEffect",
        [vm](RTS* self, const std::string& sourceText, const std::string& targetText, const std::string& effect,
             float durationOverride) -> ssq::Table {
            auto source = parseScriptSubject(sourceText, "source");
            if (!source) return script::projectStatusResult(vm, source.status());
            auto target = parseScriptSubject(targetText, "target");
            if (!target) return script::projectStatusResult(vm, target.status());
            return script::projectResult(
                vm,
                self->applyStatusEffect(source.value(), target.value(), effect, static_cast<double>(durationOverride)),
                [](effects::EffectHandle handle) {
                    return Value(Value::Object{{"instanceId", std::move(handle.instanceId)},
                                               {"generation", static_cast<std::int64_t>(handle.containerGeneration)}});
                });
        });
    cls.addFunc(
        "requestFireSupport",
        [vm](RTS* self, const std::string& requesterText, float x, float y, float radius, int shotsPerResponder,
             int maxResponders) -> ssq::Table {
            if (maxResponders < 0)
                return script::projectStatusResult(
                    vm, Status::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                          "RTS fire-support responder limit must be non-negative",
                                                          "maxResponders")));
            auto requesterSubject = parseScriptSubject(requesterText, "requester");
            if (!requesterSubject) return script::projectStatusResult(vm, requesterSubject.status());
            auto* requester = self->findUnit(requesterSubject.value());
            if (requester == nullptr)
                return script::projectStatusResult(
                    vm, Status::failure(Diagnostic::error(DiagnosticCode::NotFound,
                                                          "RTS fire-support requester was not found", "requester")));
            return script::projectResult(vm,
                                         self->requestFireSupport(*requester, {x, y}, radius, shotsPerResponder,
                                                                  static_cast<std::size_t>(maxResponders)),
                                         [](std::size_t count) { return Value(static_cast<std::int64_t>(count)); });
        });
    cls.addFunc("cancelFireSupport", [vm](RTS* self, const std::string& requesterText) -> ssq::Table {
        auto requesterSubject = parseScriptSubject(requesterText, "requester");
        if (!requesterSubject) return script::projectStatusResult(vm, requesterSubject.status());
        auto* requester = self->findUnit(requesterSubject.value());
        if (requester == nullptr)
            return script::projectStatusResult(
                vm, Status::failure(Diagnostic::error(DiagnosticCode::NotFound,
                                                      "RTS fire-support requester was not found", "requester")));
        return script::projectResult(vm, self->cancelFireSupport(*requester),
                                     [](std::size_t count) { return Value(static_cast<std::int64_t>(count)); });
    });
    cls.addFunc(
        "patrolUnits",
        [vm](RTS* self, const std::vector<std::string>& subjectTexts, float x, float y, float spacing) -> ssq::Table {
            auto subjects = parseScriptSubjects(subjectTexts);
            if (!subjects) return script::projectStatusResult(vm, subjects.status());
            CommandSpec command;
            command.kind   = OrderKind::Patrol;
            command.target = {x, y};
            FormationSpec formation;
            formation.kind    = FormationKind::Grid;
            formation.spacing = spacing;
            return script::projectResult(vm, self->commandUnits(std::move(subjects).takeValue(), command, formation),
                                         fanOutValue);
        });
    cls.addFunc(
        "repairUnits",
        [vm](RTS* self, const std::vector<std::string>& subjectTexts, const std::string& buildingText,
             bool append) -> ssq::Table {
            auto subjects = parseScriptSubjects(subjectTexts);
            if (!subjects) return script::projectStatusResult(vm, subjects.status());
            auto targetSubject = parseScriptSubject(buildingText, "building");
            if (!targetSubject) return script::projectStatusResult(vm, targetSubject.status());
            Building* building = self->findBuilding(targetSubject.value());
            if (building == nullptr)
                return script::projectStatusResult(
                    vm, Status::failure(Diagnostic::error(DiagnosticCode::NotFound,
                                                          "RTS repair building identity was not found", "building")));
            CommandSpec command;
            command.kind         = OrderKind::Repair;
            command.targetEntity = ecs::handle_of(building);
            command.target       = {building->placement()->worldX, building->placement()->worldY};
            command.append       = append;
            return script::projectResult(vm, self->commandUnits(std::move(subjects).takeValue(), command), fanOutValue);
        });
    cls.addFunc(
        "captureUnits",
        [vm](RTS* self, const std::vector<std::string>& subjectTexts, const std::string& buildingText,
             bool append) -> ssq::Table {
            auto subjects = parseScriptSubjects(subjectTexts);
            if (!subjects) return script::projectStatusResult(vm, subjects.status());
            auto targetSubject = parseScriptSubject(buildingText, "building");
            if (!targetSubject) return script::projectStatusResult(vm, targetSubject.status());
            Building* building = self->findBuilding(targetSubject.value());
            if (building == nullptr)
                return script::projectStatusResult(
                    vm, Status::failure(Diagnostic::error(DiagnosticCode::NotFound,
                                                          "RTS capture building identity was not found", "building")));
            CommandSpec command;
            command.kind         = OrderKind::Capture;
            command.targetEntity = ecs::handle_of(building);
            command.target       = {building->placement()->worldX, building->placement()->worldY};
            command.append       = append;
            return script::projectResult(vm, self->commandUnits(std::move(subjects).takeValue(), command), fanOutValue);
        });
    cls.addFunc(
        "garrisonUnits",
        [vm](RTS* self, const std::vector<std::string>& subjectTexts, const std::string& buildingText,
             bool append) -> ssq::Table {
            auto subjects = parseScriptSubjects(subjectTexts);
            if (!subjects) return script::projectStatusResult(vm, subjects.status());
            auto targetSubject = parseScriptSubject(buildingText, "building");
            if (!targetSubject) return script::projectStatusResult(vm, targetSubject.status());
            Building* building = self->findBuilding(targetSubject.value());
            if (building == nullptr)
                return script::projectStatusResult(
                    vm, Status::failure(Diagnostic::error(DiagnosticCode::NotFound,
                                                          "RTS garrison building identity was not found", "building")));
            CommandSpec command;
            command.kind         = OrderKind::Garrison;
            command.targetEntity = ecs::handle_of(building);
            command.target       = {building->placement()->worldX, building->placement()->worldY};
            command.append       = append;
            return script::projectResult(vm, self->commandUnits(std::move(subjects).takeValue(), command), fanOutValue);
        });
    cls.addFunc("boardTransportUnits",
                [vm](RTS* self, const std::vector<std::string>& subjectTexts, const std::string& transportText,
                     bool append) -> ssq::Table {
                    auto subjects = parseScriptSubjects(subjectTexts);
                    if (!subjects) return script::projectStatusResult(vm, subjects.status());
                    auto targetSubject = parseScriptSubject(transportText, "transport");
                    if (!targetSubject) return script::projectStatusResult(vm, targetSubject.status());
                    Unit* transport = self->findUnit(targetSubject.value());
                    if (transport == nullptr)
                        return script::projectStatusResult(
                            vm, Status::failure(Diagnostic::error(
                                    DiagnosticCode::NotFound, "RTS transport identity was not found", "transport")));
                    CommandSpec command;
                    command.kind         = OrderKind::BoardTransport;
                    command.targetEntity = ecs::handle_of(transport);
                    command.target       = {transport->motion()->x, transport->motion()->y};
                    command.append       = append;
                    return script::projectResult(vm, self->commandUnits(std::move(subjects).takeValue(), command),
                                                 fanOutValue);
                });
    cls.addFunc("unloadTransport", [vm](RTS* self, const std::string& transportText, float x, float y) -> ssq::Table {
        auto subjectValue = parseScriptSubject(transportText, "transport");
        if (!subjectValue) return script::projectStatusResult(vm, subjectValue.status());
        Unit* transport = self->findUnit(subjectValue.value());
        if (transport == nullptr)
            return script::projectStatusResult(
                vm, Status::failure(Diagnostic::error(DiagnosticCode::NotFound, "RTS transport identity was not found",
                                                      "transport")));
        return script::projectResult(vm, self->unloadTransport(*transport, {x, y}),
                                     [](std::size_t released) { return Value(static_cast<std::int64_t>(released)); });
    });
    cls.addFunc("evacuateBuilding", [vm](RTS* self, const std::string& buildingText, float x, float y) -> ssq::Table {
        auto subjectValue = parseScriptSubject(buildingText, "building");
        if (!subjectValue) return script::projectStatusResult(vm, subjectValue.status());
        Building* building = self->findBuilding(subjectValue.value());
        if (building == nullptr)
            return script::projectStatusResult(
                vm, Status::failure(Diagnostic::error(DiagnosticCode::NotFound, "RTS building identity was not found",
                                                      "building")));
        return script::projectResult(vm, self->evacuateBuilding(*building, {x, y}),
                                     [](std::size_t released) { return Value(static_cast<std::int64_t>(released)); });
    });
    cls.addFunc("setUnitCloaked", [vm](RTS* self, const std::string& unitText, bool cloaked) -> ssq::Table {
        auto subjectValue = parseScriptSubject(unitText, "unit");
        if (!subjectValue) return script::projectStatusResult(vm, subjectValue.status());
        Unit* unit = self->findUnit(subjectValue.value());
        if (unit == nullptr)
            return script::projectStatusResult(
                vm, Status::failure(
                        Diagnostic::error(DiagnosticCode::NotFound, "RTS unit identity was not found", "unit")));
        return script::projectResult(vm, self->setUnitCloaked(*unit, cloaked));
    });
    cls.addFunc("stopUnits", [vm](RTS* self, const std::vector<std::string>& subjectTexts) -> ssq::Table {
        auto subjects = parseScriptSubjects(subjectTexts);
        if (!subjects) return script::projectStatusResult(vm, subjects.status());
        CommandSpec command;
        command.kind = OrderKind::Stop;
        return script::projectResult(vm, self->commandUnits(std::move(subjects).takeValue(), command), fanOutValue);
    });
    cls.addFunc("holdUnits", [vm](RTS* self, const std::vector<std::string>& subjectTexts) -> ssq::Table {
        auto subjects = parseScriptSubjects(subjectTexts);
        if (!subjects) return script::projectStatusResult(vm, subjects.status());
        CommandSpec command;
        command.kind = OrderKind::HoldPosition;
        return script::projectResult(vm, self->commandUnits(std::move(subjects).takeValue(), command), fanOutValue);
    });
}

}  // namespace eve::rts
