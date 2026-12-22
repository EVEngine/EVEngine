// clang-format off
/* eve-test-policy:
{
  "schema": "evengine.test-policy",
  "version": 1,
  "origins": [
    "settlement_replay.cpp",
    "settlement_rules.cpp"
  ]
}
*/
// clang-format on

#include <algorithm>
#include <array>
#include <chrono>
#include <clocale>
#include <cstdint>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include "settlement/Settlement.h"
#include "settlement/SettlementRules.h"
#include "zeroerr/unittest.h"

namespace test_settlement_contract {
eve::SnapshotHashProvider testHashProvider() {
    return [](std::string_view input) -> eve::Result<eve::ContentId> {
        eve::ContentId::Bytes bytes{};
        std::uint64_t         hash = 14695981039346656037ull;
        for (const unsigned char byte : input) {
            hash ^= byte;
            hash *= 1099511628211ull;
        }
        for (std::size_t index = 0; index < bytes.size(); ++index)
            bytes[index] = static_cast<std::uint8_t>(hash >> ((index % 8) * 8));
        return eve::Result<eve::ContentId>::success(eve::ContentId(bytes));
    };
}

eve::settlement::SettlementResult sampleResult() {
    eve::settlement::SettlementResult result;
    result.requested   = 20.0;
    result.applied     = 15.0;
    result.resisted    = 5.0;
    result.disposition = eve::settlement::SettlementDisposition::PartiallyApplied;
    result.tick        = eve::SimulationTick(42);
    result.stages.push_back({eve::settlement::StageKind::TargetMitigation, "armor", eve::StatusCode::Applied, 20.0,
                             15.0, eve::Value::Object{{"rule", "heavy_armor"}}});
    eve::game_event::GameEvent event;
    event.type     = "settlement.damage";
    event.source   = "attacker";
    event.subject  = "target";
    event.tick     = result.tick;
    event.payload  = "{\"applied\":15}";
    event.eventId  = eve::EventId::parse("018f0f4e-6b3c-7ab1-8def-0123456789ab").value();
    event.sequence = eve::EventSequence(7);
    result.event   = event;
    return result;
}

eve::ContentId contentId(std::uint8_t suffix) {
    eve::ContentId::Bytes bytes{};
    bytes[15] = suffix;
    return eve::ContentId(bytes);
}

eve::SubjectRef subject(std::uint8_t suffix) {
    eve::PersistentId::Bytes bytes{};
    bytes[15] = suffix;
    return eve::SubjectRef::fromPersistentId(eve::PersistentId(bytes));
}

eve::settlement::SettlementRequest sampleRequest() {
    eve::settlement::SettlementRequest request;
    request.source    = subject(1);
    request.target    = subject(2);
    request.kind      = "damage";
    request.resource  = "hp";
    request.magnitude = 20.0;
    request.tags      = {"physical", "melee"};
    request.context   = eve::Value::Object{{"distance", 1.5}};
    request.tick      = eve::SimulationTick(42);
    request.decisions.push_back({*eve::LogicalId::parse("rng:combat"), 4, 0.2, 0.5, true});
    return request;
}

class HealthPolicy : public eve::settlement::ISettlementPolicy {
public:
    explicit HealthPolicy(double& health, double maximum = 100.0) : health_(health), maximum_(maximum) {}

    eve::Result<void> validate(eve::settlement::SettlementContext&) override {
        return health_ >= 0.0 && health_ <= maximum_
                   ? eve::Result<void>::success()
                   : eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvariantViolation,
                                                                       "health is outside bounds", "health"));
    }
    eve::Result<void> sourceModifiers(eve::settlement::SettlementContext&) override {
        return eve::Result<void>::success();
    }
    eve::Result<void> targetMitigation(eve::settlement::SettlementContext&) override {
        return eve::Result<void>::success();
    }
    eve::Result<void> armorShield(eve::settlement::SettlementContext&) override { return eve::Result<void>::success(); }
    eve::Result<void> clamp(eve::settlement::SettlementContext& context) override {
        return context.setClampMax(context.request().kind == "heal" ? maximum_ - health_ : health_);
    }
    eve::Result<eve::settlement::PreparedApply> prepareApply(
        const eve::settlement::SettlementContext& context) override {
        const double before = health_;
        const double after =
            context.request().kind == "heal" ? before + context.magnitude() : before - context.magnitude();
        return eve::Result<eve::settlement::PreparedApply>::success(eve::settlement::PreparedApply(
            [this, after]() {
                health_ = after;
                return eve::Result<void>::success();
            },
            [this, before]() { health_ = before; }));
    }

private:
    double& health_;
    double  maximum_;
};

class ResourcePolicy final : public eve::settlement::ISettlementPolicy {
public:
    ResourcePolicy(double& value, double maximum, bool failPrepare = false, bool failCommit = false)
        : value_(value), maximum_(maximum), failPrepare_(failPrepare), failCommit_(failCommit) {}

    eve::Result<void> validate(eve::settlement::SettlementContext&) override {
        if (failPrepare_)
            return eve::Result<void>::failure(
                eve::Diagnostic::error(eve::DiagnosticCode::Conflict, "injected resource prepare failure"));
        return eve::Result<void>::success();
    }
    eve::Result<void> sourceModifiers(eve::settlement::SettlementContext&) override {
        return eve::Result<void>::success();
    }
    eve::Result<void> targetMitigation(eve::settlement::SettlementContext&) override {
        return eve::Result<void>::success();
    }
    eve::Result<void> armorShield(eve::settlement::SettlementContext&) override { return eve::Result<void>::success(); }
    eve::Result<void> clamp(eve::settlement::SettlementContext& context) override {
        return context.setClampMax(context.request().kind == "gain" ? maximum_ - value_ : value_);
    }
    eve::Result<eve::settlement::PreparedApply> prepareApply(
        const eve::settlement::SettlementContext& context) override {
        const double before = value_;
        const double after =
            context.request().kind == "gain" ? before + context.magnitude() : before - context.magnitude();
        return eve::Result<eve::settlement::PreparedApply>::success(eve::settlement::PreparedApply(
            [this, after]() {
                if (failCommit_)
                    return eve::Result<void>::failure(
                        eve::Diagnostic::error(eve::DiagnosticCode::Failed, "injected resource commit failure"));
                value_ = after;
                return eve::Result<void>::success();
            },
            [this, before]() { value_ = before; }));
    }

private:
    double& value_;
    double  maximum_;
    bool    failPrepare_;
    bool    failCommit_;
};

class OrderedSourcePolicy final : public HealthPolicy {
public:
    explicit OrderedSourcePolicy(double& health) : HealthPolicy(health) {}

    eve::Result<void> sourceModifiers(eve::settlement::SettlementContext& context) override {
        return context.setMagnitude(context.magnitude() * 2.0);
    }
};

eve::settlement::SettlementRule rule(std::string id, eve::settlement::StageKind stage,
                                     eve::settlement::RuleOperation operation, double value,
                                     std::vector<std::string> kinds = {}) {
    eve::settlement::SettlementRule result;
    result.id           = std::move(id);
    result.source       = "effect:test";
    result.stage        = stage;
    result.operation    = operation;
    result.value        = value;
    result.filter.kinds = std::move(kinds);
    return result;
}

eve::SnapshotHashProvider ruleHashProvider() {
    return [](std::string_view input) -> eve::Result<eve::ContentId> {
        eve::ContentId::Bytes bytes{};
        std::uint64_t         hash = 14695981039346656037ull;
        for (const unsigned char byte : input) {
            hash ^= byte;
            hash *= 1099511628211ull;
        }
        for (std::size_t index = 0; index < bytes.size(); ++index)
            bytes[index] = static_cast<std::uint8_t>(hash >> ((index % 8) * 8));
        return eve::Result<eve::ContentId>::success(eve::ContentId(bytes));
    };
}

#if !defined(EVE_TEST_FILTER_ORIGINS) || defined(EVE_TEST_ORIGIN_settlement_replay)
TEST_CASE("settlement replay digest: transport event identity is ignored but payload differences are located") {
    auto expected          = sampleResult();
    auto actual            = expected;
    actual.event->eventId  = eve::EventId::parse("018f0f4e-6b3c-7ab1-8def-0123456789ac").value();
    actual.event->sequence = eve::EventSequence(99);
    auto same              = eve::settlement::verifySettlementResult(expected, actual);
    REQUIRE(same.ok());
    CHECK(same.value().empty());
    actual.applied           = 14.0;
    actual.stages[0].details = eve::Value::Object{{"rule", "light_armor"}};
    auto changed             = eve::settlement::verifySettlementResult(expected, actual);
    REQUIRE(changed.ok());
    REQUIRE_EQ(changed.value().size(), 2u);
    CHECK_EQ(changed.value()[0], std::string("applied"));
    CHECK_EQ(changed.value()[1], std::string("stages[0].details"));
    auto firstDigest  = eve::settlement::settlementResultDigest(expected, testHashProvider());
    auto secondDigest = eve::settlement::settlementResultDigest(actual, testHashProvider());
    REQUIRE(firstDigest.ok());
    REQUIRE(secondDigest.ok());
    CHECK(firstDigest.value() != secondDigest.value());
}

TEST_CASE("settlement replay record: request round trip and tampering is rejected") {
    auto request = sampleRequest();
    auto result  = sampleResult();
    auto record  = eve::settlement::createSettlementReplayRecord(request, contentId(7), result, testHashProvider());
    REQUIRE(record.ok());
    auto decoded = eve::settlement::settlementReplayRequest(record.value());
    REQUIRE(decoded.ok());
    CHECK_EQ(decoded.value().source, request.source);
    CHECK_EQ(decoded.value().target, request.target);
    CHECK_EQ(decoded.value().magnitude, 20.0);
    REQUIRE_EQ(decoded.value().decisions.size(), 1u);
    CHECK_EQ(decoded.value().decisions[0].sequence, 4u);

    auto changed              = result;
    changed.stages[0].details = eve::Value::Object{{"rule", "different"}};
    auto differences =
        eve::settlement::verifySettlementReplayRecord(record.value(), contentId(8), changed, testHashProvider());
    REQUIRE(differences.ok());
    REQUIRE_EQ(differences.value().size(), 2u);
    CHECK_EQ(differences.value()[0], std::string("ruleDigest"));
    CHECK_EQ(differences.value()[1], std::string("result.payload.stages[0].details.rule"));
}

TEST_CASE("settlement replay wide event: preserves v1 and migrates legacy signed fields after digest verification") {
    auto                                request = sampleRequest();
    eve::settlement::SettlementPipeline pipeline;
    double                              health = 100.0;
    HealthPolicy                        policy(health);
    auto                                ordinary = pipeline.settle(request, policy);
    REQUIRE(ordinary.ok());
    REQUIRE(ordinary.value().event.has_value());
    REQUIRE_EQ(ordinary.value().event->schemaVersion.value(), 1u);
    auto ordinaryPayload = eve::Value::fromJson(ordinary.value().event->payload);
    REQUIRE(ordinaryPayload.ok());
    REQUIRE_EQ(ordinaryPayload.value().find("tick")->asInt(), 42);
    REQUIRE_EQ(ordinaryPayload.value().find("decisions")->getIf<eve::Value::Array>()->front().find("sequence")->asInt(),
               4);

    request.tick  = eve::SimulationTick(std::numeric_limits<std::uint64_t>::max());
    auto wideTick = pipeline.settle(request, policy);
    REQUIRE(wideTick.ok());
    REQUIRE(wideTick.value().event.has_value());
    REQUIRE_EQ(wideTick.value().event->schemaVersion.value(), 2u);
    auto wideTickPayload = eve::Value::fromJson(wideTick.value().event->payload);
    REQUIRE(wideTickPayload.ok());
    REQUIRE_EQ(wideTickPayload.value().find("tick")->asString(), std::string("18446744073709551615"));

    request.tick                       = eve::SimulationTick(42);
    request.decisions.front().sequence = std::numeric_limits<std::uint64_t>::max() - 1;
    auto wideSequence                  = pipeline.settle(request, policy);
    REQUIRE(wideSequence.ok());
    REQUIRE(wideSequence.value().event.has_value());
    REQUIRE_EQ(wideSequence.value().event->schemaVersion.value(), 2u);

    request.tick = eve::SimulationTick(std::numeric_limits<std::uint64_t>::max());
    auto wide    = pipeline.settle(request, policy);
    REQUIRE(wide.ok());
    const auto& result = wide.value();
    REQUIRE(result.event.has_value());
    auto eventPayload = eve::Value::fromJson(result.event->payload);
    REQUIRE(eventPayload.ok());
    auto* tick     = eventPayload.value().find("tick");
    auto* sequence = eventPayload.value().find("decisions")->getIf<eve::Value::Array>()->front().find("sequence");
    REQUIRE_EQ(tick->asString(), std::string("18446744073709551615"));
    REQUIRE_EQ(sequence->asString(), std::string("18446744073709551614"));

    const auto digest        = contentId(7);
    const auto hash          = testHashProvider();
    auto       currentRecord = eve::settlement::createSettlementReplayRecord(request, digest, result, hash);
    REQUIRE(currentRecord.ok());
    auto currentVerification =
        eve::settlement::verifySettlementReplayRecord(currentRecord.value(), digest, result, hash);
    REQUIRE(currentVerification.ok());
    REQUIRE(currentVerification.value().empty());

    auto legacy                 = result;
    legacy.event->schemaVersion = eve::SchemaVersion(1);
    *tick                       = std::int64_t{-1};
    *sequence                   = std::int64_t{-2};
    auto legacyPayload          = eventPayload.value().toJson();
    REQUIRE(legacyPayload.ok());
    legacy.event->payload = legacyPayload.value();
    auto oldRecord        = eve::settlement::createSettlementReplayRecord(request, digest, legacy, hash);
    REQUIRE(oldRecord.ok());
    auto migrated = eve::settlement::verifySettlementReplayRecord(oldRecord.value(), digest, result, hash);
    REQUIRE(migrated.ok());
    REQUIRE(migrated.value().empty());

    auto       tampered       = oldRecord.value();
    const auto storedSequence = tampered.find("\"sequence\":-2");
    REQUIRE(storedSequence != std::string::npos);
    tampered[storedSequence + std::string_view("\"sequence\":-").size()] = '3';
    auto rejected = eve::settlement::verifySettlementReplayRecord(tampered, digest, result, hash);
    REQUIRE(!rejected.ok());
    REQUIRE(rejected.error() != nullptr);
    REQUIRE_EQ(rejected.error()->path(), std::string("record.resultDigest"));

    auto different = result;
    different.applied += 1;
    auto differences = eve::settlement::verifySettlementReplayRecord(oldRecord.value(), digest, different, hash);
    REQUIRE(differences.ok());
    REQUIRE_EQ(differences.value(), std::vector<std::string>{"result.payload.applied"});

    *sequence               = std::int64_t{-3};
    auto wrongLegacyPayload = eventPayload.value().toJson();
    REQUIRE(wrongLegacyPayload.ok());
    legacy.event->payload = wrongLegacyPayload.value();
    auto mismatchedRecord = eve::settlement::createSettlementReplayRecord(request, digest, legacy, hash);
    REQUIRE(mismatchedRecord.ok());
    auto mismatch = eve::settlement::verifySettlementReplayRecord(mismatchedRecord.value(), digest, result, hash);
    REQUIRE(mismatch.ok());
    REQUIRE(std::find(mismatch.value().begin(), mismatch.value().end(),
                      "result.payload.event.payload.decisions[0].sequence") != mismatch.value().end());
}

TEST_CASE("settlement standalone request round trip preserves executable chain and rejects incomplete templates") {
    using namespace eve;
    using namespace eve::settlement;
    auto request = sampleRequest();
    request.tick = SimulationTick(std::numeric_limits<std::uint64_t>::max());
    request.causation =
        game_event::CausationRef::fromCommandId(*game_event::CommandId::parse("01900000-0000-7000-8000-000000000d31"));
    request.correlation =
        game_event::CorrelationId::fromEventId(*game_event::EventId::parse("01900000-0000-7000-8000-000000000d32"));
    request.context.set("text", "exact\ncontext");
    request.trigger            = "followup";
    request.chain.depth        = 1;
    request.chain.emittedCount = 1;
    request.chain.triggerPath  = {request.trigger};
    const auto text            = settlementRequestCanonicalJson(request).takeValue();
    auto       decoded         = settlementRequestFromJson(text).takeValue();
    REQUIRE_EQ(settlementRequestCanonicalJson(decoded).takeValue(), text);
    REQUIRE_EQ(decoded.tick, request.tick);
    REQUIRE_EQ(decoded.causation, request.causation);
    REQUIRE_EQ(decoded.correlation, request.correlation);
    REQUIRE_EQ(decoded.decisions[0].sample, request.decisions[0].sample);
    const auto original = Value::fromJson(text).takeValue();
    auto       changed  = original;
    changed.set("version", 2);
    REQUIRE(!settlementRequestFromJson(changed.toJson().takeValue()).ok());
    changed = original;
    changed.set("unknown", true);
    REQUIRE(!settlementRequestFromJson(changed.toJson().takeValue()).ok());
    changed = original;
    changed.find("payload")->set("unknown", true);
    REQUIRE(!settlementRequestFromJson(changed.toJson().takeValue()).ok());
    changed = original;
    changed.find("payload")->find("chain")->set("depth", 0);
    REQUIRE(!settlementRequestFromJson(changed.toJson().takeValue()).ok());
    request.chain.depth = 0;
    REQUIRE(!settlementRequestCanonicalJson(request).ok());
    request.chain.depth = 1;
    request.trace       = static_cast<SettlementTraceLevel>(99);
    REQUIRE(!settlementRequestCanonicalJson(request).ok());
    REQUIRE(!settlementRequestFromJson("null").ok());
    REQUIRE(settlementRequestFromJson(text).ok());
}

TEST_CASE("settlement result semantic decode preserves audit and derived inputs without transport metadata") {
    using namespace eve;
    using namespace eve::settlement;
    auto expected                 = sampleResult();
    expected.absorbed             = 2;
    expected.clamped              = 3;
    expected.critical             = true;
    expected.tick                 = SimulationTick(std::numeric_limits<std::uint64_t>::max());
    auto derived                  = sampleRequest();
    derived.tick                  = expected.tick;
    derived.decisions[0].sequence = static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());
    REQUIRE(validateSettlementRequest(derived).ok());
    expected.derived.push_back(derived);
    expected.event->schemaId      = *LogicalId::parse("audit:damage");
    expected.event->schemaVersion = SchemaVersion(std::numeric_limits<std::uint64_t>::max());
    expected.event->tick          = expected.tick;
    expected.event->flags         = std::numeric_limits<std::uint32_t>::max();
    expected.event->correlation   = game_event::CorrelationId::fromEventId(expected.event->eventId);
    for (int causal = 0; causal <= 2; ++causal) {
        expected.event->causation = causal == 0 ? game_event::CausationRef{}
                                    : causal == 1
                                        ? game_event::CausationRef::fromEventId(expected.event->eventId)
                                        : game_event::CausationRef::fromCommandId(
                                              *game_event::CommandId::parse(expected.event->eventId.format()));
        for (int disposition = 0; disposition <= int(SettlementDisposition::InvalidTarget); ++disposition) {
            expected.disposition = static_cast<SettlementDisposition>(disposition);
            expected.stages.clear();
            for (int kind = 0; kind <= int(StageKind::Event); ++kind)
                expected.stages.push_back({static_cast<StageKind>(kind), "audit", StatusCode::Applied, 20, 15,
                                           Value::object({{"explanation", "exact\ntrace"}})});
            auto text    = settlementResultCanonicalJson(expected).takeValue();
            auto decoded = settlementResultFromJson(text).expect("complete semantic audit decode");
            REQUIRE_EQ(settlementResultCanonicalJson(decoded).takeValue(), text);
            REQUIRE_EQ(decoded.derived[0].decisions[0].sequence,
                       static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()));
            REQUIRE_EQ(decoded.tick.value(), std::numeric_limits<std::uint64_t>::max());
            REQUIRE(decoded.event);
            REQUIRE(decoded.event->eventId.isNil());
            REQUIRE_EQ(decoded.event->sequence.value(), std::uint64_t(0));
            REQUIRE_EQ(decoded.event->flags, std::numeric_limits<std::uint32_t>::max());
        }
    }
}
TEST_CASE("settlement result semantic decode rejects malformed identities ranges and unknown fields") {
    using namespace eve;
    using namespace eve::settlement;
    const auto text    = settlementResultCanonicalJson(sampleResult()).takeValue();
    const auto value   = Value::fromJson(text).takeValue();
    auto       changed = value;
    changed.set("version", 2);
    REQUIRE(!settlementResultFromJson(changed.toJson().takeValue()).ok());
    changed = value;
    changed.set("unknown", true);
    REQUIRE(!settlementResultFromJson(changed.toJson().takeValue()).ok());
    for (const auto* field : {"requested", "critical", "tick", "derived", "stages"}) {
        changed = value;
        changed.find("payload")->set(field, Value{});
        REQUIRE(!settlementResultFromJson(changed.toJson().takeValue()).ok());
    }
    for (const auto* field : {"causation", "correlation", "schema"}) {
        changed     = value;
        auto* event = changed.find("payload")->find("event");
        event->set(field, "invalid identity");
        if (std::string_view(field) == "causation") event->set("causationKind", 1);
        if (std::string_view(field) == "correlation") event->set("correlationKind", 1);
        REQUIRE(!settlementResultFromJson(changed.toJson().takeValue()).ok());
    }
    changed = value;
    changed.find("payload")->find("event")->set("flags", std::int64_t(4294967296LL));
    REQUIRE(!settlementResultFromJson(changed.toJson().takeValue()).ok());
    auto invalidDerived = sampleResult();
    invalidDerived.derived.push_back(sampleRequest());
    invalidDerived.derived[0].decisions[0].sequence = std::numeric_limits<std::uint64_t>::max();
    const auto wideDerived                          = settlementResultCanonicalJson(invalidDerived).takeValue();
    REQUIRE(settlementResultFromJson(wideDerived).ok());
    auto outOfRange = Value::fromJson(wideDerived).takeValue();
    outOfRange.find("payload")->find("derived")->at(0).find("decisions")->at(0).set("sequence", "18446744073709551616");
    REQUIRE(!settlementResultFromJson(outOfRange.toJson().takeValue()).ok());
    REQUIRE(!settlementResultFromJson("null").ok());
    REQUIRE(settlementResultFromJson(text).ok());
}

TEST_CASE("settlement replay decode observes malformed sibling fields before returning") {
    auto record =
        eve::settlement::createSettlementReplayRecord(sampleRequest(), contentId(7), sampleResult(), testHashProvider())
            .takeValue();
    const auto original = eve::Value::fromJson(record).takeValue();
    for (const auto* field : {"source", "target", "kind", "resource", "trigger", "tick", "magnitude", "trace",
                              "causation", "causationKind", "correlation", "correlationKind"}) {
        auto changed = original;
        changed.find("request")->set(field, eve::Value{});
        REQUIRE(!eve::settlement::settlementReplayRequest(changed.toJson().takeValue()).ok());
    }
    for (const auto* field : {"depth", "emittedCount"}) {
        auto changed = original;
        changed.find("request")->find("chain")->set(field, eve::Value{});
        REQUIRE(!eve::settlement::settlementReplayRequest(changed.toJson().takeValue()).ok());
    }
    for (const auto* field : {"kind", "name", "status", "before", "after"}) {
        auto changed = original;
        changed.find("result")->find("payload")->find("stages")->at(0).set(field, eve::Value{});
        REQUIRE(!eve::settlement::settlementReplayRequest(changed.toJson().takeValue()).ok());
    }
    REQUIRE(eve::settlement::settlementReplayRequest(record).ok());
}

TEST_CASE("settlement replay decode: invalid version and fields have located errors") {
    auto record = eve::settlement::createSettlementReplayRecord(sampleRequest(), contentId(7), sampleResult(),
                                                                testHashProvider());
    REQUIRE(record.ok());
    const std::string serialized = record.value();
    SUB_CASE("future version is rejected") {
        auto parsed = eve::Value::fromJson(serialized);
        REQUIRE(parsed.ok());
        auto value = parsed.value();
        value.set("version", 2);
        auto json = value.toJson();
        REQUIRE(json.ok());
        CHECK(!eve::settlement::settlementReplayRequest(json.value()).ok());
    };
    SUB_CASE("unknown root field is rejected") {
        auto parsed = eve::Value::fromJson(serialized);
        REQUIRE(parsed.ok());
        auto value = parsed.value();
        value.set("unexpected", true);
        auto json = value.toJson();
        REQUIRE(json.ok());
        CHECK(!eve::settlement::settlementReplayRequest(json.value()).ok());
    };
    SUB_CASE("negative magnitude identifies request field") {
        auto parsed = eve::Value::fromJson(serialized);
        REQUIRE(parsed.ok());
        auto value = parsed.value();
        value.find("request")->set("magnitude", -1.0);
        auto json = value.toJson();
        REQUIRE(json.ok());
        auto rejected = eve::settlement::settlementReplayRequest(json.value());
        REQUIRE(!rejected.ok());
        REQUIRE(rejected.error() != nullptr);
        CHECK_EQ(rejected.error()->path(), std::string("record.request.magnitude"));
    };
    SUB_CASE("wrong field types report the first malformed field") {
        auto parsed = eve::Value::fromJson(serialized);
        REQUIRE(parsed.ok());
        auto value = std::move(parsed).takeValue();
        value.find("request")->set("source", false);
        value.find("request")->set("target", false);
        auto json = value.toJson();
        REQUIRE(json.ok());
        auto badRequest = eve::settlement::settlementReplayRequest(json.value());
        REQUIRE(!badRequest.ok());
        REQUIRE(badRequest.error() != nullptr);
        CHECK_EQ(badRequest.error()->path(), std::string("record.request.source"));

        value.set("schema", false);
        json = value.toJson();
        REQUIRE(json.ok());
        auto badSchema = eve::settlement::verifySettlementReplayRecord(json.value(), contentId(7), sampleResult(),
                                                                       testHashProvider());
        REQUIRE(!badSchema.ok());
        REQUIRE(badSchema.error() != nullptr);
        CHECK_EQ(badSchema.error()->path(), std::string("record.schema"));
    };
}

#endif

#if !defined(EVE_TEST_FILTER_ORIGINS) || defined(EVE_TEST_ORIGIN_settlement_rules)
TEST_CASE("settlement SettlementRuleSet configure/install: ordered modifiers produce the final applied amount") {
    eve::settlement::SettlementRuleSet rules;
    REQUIRE(rules
                .configure({rule("attack-buff", eve::settlement::StageKind::SourceModifiers,
                                 eve::settlement::RuleOperation::Multiply, 1.5, {"damage"}),
                            rule("high-ground", eve::settlement::StageKind::SourceModifiers,
                                 eve::settlement::RuleOperation::Add, 4.0, {"damage"}),
                            rule("fortification", eve::settlement::StageKind::TargetMitigation,
                                 eve::settlement::RuleOperation::ResistPercent, 0.25, {"damage"}),
                            rule("barrier", eve::settlement::StageKind::ArmorShield,
                                 eve::settlement::RuleOperation::AbsorbFlat, 5.0, {"damage"})})
                .ok());
    eve::settlement::SettlementPipeline pipeline;
    REQUIRE(rules.install(pipeline).ok());
    double                             health = 100.0;
    HealthPolicy                       policy(health);
    eve::settlement::SettlementRequest request;
    request.target    = subject(2);
    request.kind      = "damage";
    request.magnitude = 20.0;
    auto settled      = pipeline.settle(request, policy);
    REQUIRE(settled.ok());
    CHECK_EQ(settled.value().applied, 20.5);
    CHECK_EQ(settled.value().resisted, 8.5);
    CHECK_EQ(settled.value().absorbed, 5.0);
    CHECK_EQ(health, 79.5);
}

TEST_CASE("settlement SettlementPipeline decision: immunity is terminal and invalid randomness leaves state intact") {
    auto immune = rule("fire-immunity", eve::settlement::StageKind::Decision, eve::settlement::RuleOperation::Immune,
                       0.0, {"damage"});
    immune.filter.requiredTags = {"element:fire"};
    auto bonus = rule("bonus", eve::settlement::StageKind::SourceModifiers, eve::settlement::RuleOperation::Add, 40.0,
                      {"damage"});
    eve::settlement::SettlementRuleSet rules;
    REQUIRE(rules.configure({immune, bonus}).ok());
    eve::settlement::SettlementPipeline pipeline;
    REQUIRE(rules.install(pipeline).ok());
    double                             health = 100.0;
    HealthPolicy                       policy(health);
    eve::settlement::SettlementRequest request;
    request.target    = subject(3);
    request.kind      = "damage";
    request.tags      = {"element:fire"};
    request.magnitude = 25.0;
    auto settled      = pipeline.settle(request, policy);
    REQUIRE(settled.ok());
    CHECK_EQ(settled.value().disposition, eve::settlement::SettlementDisposition::Immune);
    CHECK_EQ(settled.value().applied, 0.0);
    CHECK_EQ(health, 100.0);
    request.decisions.push_back({*eve::LogicalId::parse("combat:hit"), 1, 1.5, 0.75, false});
    CHECK(!pipeline.settle(request, policy).ok());
    CHECK_EQ(health, 100.0);
}

TEST_CASE("settlement rule condition: typed expression gates rule and compile errors keep old rules") {
    auto conditional = rule("conditional", eve::settlement::StageKind::SourceModifiers,
                            eve::settlement::RuleOperation::Add, 5.0, {"damage"});
    conditional.when =
        "kind == \"damage\" && magnitude + context.bonus * 2 >= .875e1 + 0x1.5p2 && has_tag(\")\") && "
        "context.punctuation == \"-\"";
    eve::settlement::SettlementRuleSet rules;
    {
        // CTest runs this case in its own process. Exercise a comma decimal locale when installed.
        struct RestoreNumericLocale {
            std::string previous = std::setlocale(LC_NUMERIC, nullptr);
            ~RestoreNumericLocale() { std::setlocale(LC_NUMERIC, previous.c_str()); }
        } restore;
        for (const auto* name : {"fr-FR", "French_France.1252", "fr_FR.UTF-8"})
            if (std::setlocale(LC_NUMERIC, name)) break;
        REQUIRE(rules.configure({conditional}).ok());
    }
    auto outOfRange = conditional;
    outOfRange.when = "magnitude > 1e999";
    REQUIRE(!rules.configure({outOfRange}).ok());
    auto invalid  = conditional;
    invalid.id    = "invalid";
    invalid.when  = "kind && magnitude";
    auto rejected = rules.configure({invalid});
    REQUIRE(!rejected.ok());
    CHECK_EQ(rules.size(), 1u);
    eve::settlement::SettlementPipeline pipeline;
    REQUIRE(rules.install(pipeline).ok());
    double                             health = 50.0;
    HealthPolicy                       policy(health, 50.0);
    eve::settlement::SettlementRequest request;
    request.target    = subject(5);
    request.kind      = "damage";
    request.magnitude = 10.0;
    request.tags      = {")"};
    request.context   = eve::Value::Object{{"bonus", 2.0}, {"punctuation", "-"}};
    auto settled      = pipeline.settle(request, policy);
    REQUIRE(settled.ok());
    CHECK_EQ(settled.value().applied, 15.0);
    CHECK_EQ(health, 35.0);
}

TEST_CASE("settlement rule condition: constant and runtime division by zero reject before mutation") {
    auto candidate = rule("division", eve::settlement::StageKind::SourceModifiers, eve::settlement::RuleOperation::Add,
                          1.0, {"damage"});
    eve::settlement::SettlementRuleSet rules;
    candidate.when = "magnitude / 0 > 1";
    CHECK(!rules.configure({candidate}).ok());
    candidate.when = "magnitude / context.divisor > 1";
    REQUIRE(rules.configure({candidate}).ok());
    eve::settlement::SettlementPipeline pipeline;
    REQUIRE(rules.install(pipeline).ok());
    double                             health = 20.0;
    HealthPolicy                       policy(health, 20.0);
    eve::settlement::SettlementRequest request;
    request.target    = subject(8);
    request.kind      = "damage";
    request.magnitude = 5.0;
    request.context   = eve::Value::Object{{"divisor", eve::Value(0.0)}};
    CHECK(!pipeline.settle(request, policy).ok());
    CHECK_EQ(health, 20.0);
}

TEST_CASE("settlement settleAtomic: distinct resources commit together and later failure restores both") {
    auto requests = [] {
        std::array<eve::settlement::SettlementRequest, 2> entries;
        entries[0].target    = subject(20);
        entries[0].kind      = "damage";
        entries[0].resource  = "hp";
        entries[0].magnitude = 25.0;
        entries[1].target    = subject(20);
        entries[1].kind      = "spend";
        entries[1].resource  = "mana";
        entries[1].magnitude = 15.0;
        return entries;
    };
    SUB_CASE("both channels commit") {
        eve::settlement::SettlementPipeline                pipeline;
        double                                             health = 100.0, mana = 40.0;
        ResourcePolicy                                     hp(health, 100.0), mp(mana, 40.0);
        std::array<eve::settlement::ISettlementPolicy*, 2> policies{&hp, &mp};
        auto                                               entries = requests();
        auto                                               result  = pipeline.settleAtomic(entries, policies);
        REQUIRE(result.ok());
        REQUIRE_EQ(result.value().size(), 2u);
        CHECK_EQ(health, 75.0);
        CHECK_EQ(mana, 25.0);
    };
    SUB_CASE("second commit fails and first channel rolls back") {
        eve::settlement::SettlementPipeline                pipeline;
        double                                             health = 100.0, mana = 40.0;
        ResourcePolicy                                     hp(health, 100.0), mp(mana, 40.0, false, true);
        std::array<eve::settlement::ISettlementPolicy*, 2> policies{&hp, &mp};
        auto                                               entries = requests();
        CHECK(!pipeline.settleAtomic(entries, policies).ok());
        CHECK_EQ(health, 100.0);
        CHECK_EQ(mana, 40.0);
    };
    SUB_CASE("event publication failure preserves the earlier log and its readers") {
        eve::game_event::GameEventLog log(
            [](std::span<std::uint8_t> bytes) {
                std::fill(bytes.begin(), bytes.end(), 42);
                return true;
            },
            [] { return std::chrono::system_clock::time_point{std::chrono::seconds{1}}; });
        auto retained          = *sampleResult().event;
        retained.schemaId      = *eve::game_event::SchemaId::parse("settlement:result");
        retained.schemaVersion = eve::game_event::SchemaVersion(1);
        REQUIRE(log.append(std::move(retained)).ok());
        auto* cursor = log.newConsumer(1);
        REQUIRE_EQ(cursor->read(1), 1);
        REQUIRE_EQ(log.queryType("settlement.damage"), 1);
        const auto  before   = log.snapshotJson();
        const auto* recorded = log.find(1);

        eve::settlement::SettlementPipeline                pipeline;
        double                                             health = 100.0, mana = 40.0;
        ResourcePolicy                                     hp(health, 100.0), mp(mana, 40.0);
        std::array<eve::settlement::ISettlementPolicy*, 2> policies{&hp, &mp};
        auto                                               entries = requests();
        auto                                               result  = pipeline.settleAtomic(entries, policies, &log);
        REQUIRE(!result.ok());
        REQUIRE(result.error() != nullptr);
        CHECK(result.error()->code() == eve::DiagnosticCode::Conflict);
        CHECK_EQ(health, 100.0);
        CHECK_EQ(mana, 40.0);
        CHECK_EQ(log.snapshotJson(), before);
        CHECK_EQ(cursor->position().value(), 2u);
        CHECK_EQ(cursor->batchCount(), 1);
        CHECK(cursor->batchAt(0) == recorded);
        CHECK(log.queryAt(0) == recorded);
        CHECK(log.find(1) == recorded);
    };
    SUB_CASE("a throwing second stage restores the first channel") {
        eve::settlement::SettlementPipeline pipeline;
        REQUIRE(pipeline
                    .addStage(eve::settlement::StageKind::SourceModifiers, "throw-on-mana", 0,
                              [](eve::settlement::SettlementContext& context) {
                                  if (context.request().resource == "mana") throw std::runtime_error("stage failure");
                                  return eve::Result<void>::success();
                              })
                    .ok());
        double                                             health = 100.0, mana = 40.0;
        ResourcePolicy                                     hp(health, 100.0), mp(mana, 40.0);
        std::array<eve::settlement::ISettlementPolicy*, 2> policies{&hp, &mp};
        auto                                               entries = requests();
        CHECK(!pipeline.settleAtomic(entries, policies).ok());
        CHECK_EQ(health, 100.0);
        CHECK_EQ(mana, 40.0);
    };
}

TEST_CASE("settlement settleIndependent: one failed target does not suppress another success") {
    eve::settlement::SettlementPipeline               pipeline;
    double                                            first = 100.0, second = 100.0;
    ResourcePolicy                                    good(first, 100.0), bad(second, 100.0, true);
    std::array<eve::settlement::SettlementRequest, 2> requests;
    requests[0].target    = subject(24);
    requests[0].kind      = "damage";
    requests[0].resource  = "hp";
    requests[0].magnitude = 15.0;
    requests[1]           = requests[0];
    requests[1].target    = subject(25);
    std::array<eve::settlement::ISettlementPolicy*, 2> policies{&good, &bad};
    auto                                               result = pipeline.settleIndependent(requests, policies);
    REQUIRE(result.ok());
    REQUIRE_EQ(result.value().size(), 2u);
    CHECK(result.value()[0].status.isSuccess());
    CHECK(!result.value()[1].status.isSuccess());
    CHECK_EQ(first, 85.0);
    CHECK_EQ(second, 100.0);
}

TEST_CASE(
    "settlement RuleSet canonicalJson/digest: serialization is stable and invalid input does not replace "
    "configuration") {
    auto armor = rule("armor", eve::settlement::StageKind::TargetMitigation, eve::settlement::RuleOperation::ResistFlat,
                      3.0, {"damage", "damage"});
    armor.filter.requiredTags = {"physical", "weapon"};
    eve::settlement::SettlementRuleSet rules;
    REQUIRE(rules.configure({armor}).ok());
    auto json = rules.canonicalJson();
    REQUIRE(json.ok());
    auto restored = eve::settlement::SettlementRuleSet::fromJson(json.value());
    REQUIRE(restored.ok());
    auto canonical = restored.value().canonicalJson();
    REQUIRE(canonical.ok());
    CHECK_EQ(canonical.value(), json.value());
    auto digest = rules.digest(ruleHashProvider());
    REQUIRE(digest.ok());
    auto same = restored.value().digest(ruleHashProvider());
    REQUIRE(same.ok());
    CHECK_EQ(same.value(), digest.value());
    auto invalid = eve::Value::fromJson(json.value());
    REQUIRE(invalid.ok());
    invalid.value().set("unexpected", true);
    auto invalidJson = invalid.value().toJson();
    REQUIRE(invalidJson.ok());
    CHECK(!rules.configureJson(invalidJson.value()).ok());
    CHECK_EQ(rules.size(), 1u);
}

TEST_CASE("settlement RuleSet decoding checks malformed scalar and filter results without replacing live rules") {
    eve::settlement::SettlementRule base;
    base.id    = "original.rule";
    base.value = 1;
    eve::settlement::SettlementRuleSet rules;
    rules.configure({base}).expect("actual live configuration");
    const auto before = rules.canonicalJson().takeValue();
    auto       verify = [&](const eve::Value& candidate) {
        auto rejected = rules.configureJson(candidate.toJson().takeValue());
        REQUIRE(!rejected.ok());
        REQUIRE_EQ(rules.canonicalJson().takeValue(), before);
    };
    for (const auto* field : {"schema", "version", "conditionLanguageVersion"}) {
        auto candidate = eve::Value::fromJson(before).takeValue();
        candidate.set(field, eve::Value::object({}));
        verify(candidate);
    }
    for (const auto* field : {"id", "source", "stage", "operation", "when"}) {
        auto  candidate = eve::Value::fromJson(before).takeValue();
        auto& rule      = candidate.find("rules")->getIf<eve::Value::Array>()->front();
        rule.set(field, eve::Value(42));
        verify(candidate);
    }
    for (const auto* field : {"priority", "stacks", "value", "valuePerExtraStack"}) {
        auto  candidate = eve::Value::fromJson(before).takeValue();
        auto& rule      = candidate.find("rules")->getIf<eve::Value::Array>()->front();
        rule.set(field, eve::Value("invalid"));
        verify(candidate);
    }
    for (const auto* field : {"excludedTags", "kinds", "requiredTags"}) {
        auto  candidate = eve::Value::fromJson(before).takeValue();
        auto& rule      = candidate.find("rules")->getIf<eve::Value::Array>()->front();
        rule.find("filter")->set(field, eve::Value(42));
        verify(candidate);
    }
}

#endif
}  // namespace test_settlement_contract
