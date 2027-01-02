#include "zeroerr/assert.h"
#include "zeroerr/unittest.h"

#include "PrivateTestScope.h"
#include "roster/Roster.h"

namespace test_roster {

TEST_CASE("roster.postAssignReleaseEmitsVacancy") {
    eve::roster::Roster roster;
    REQUIRE(roster.registerPost("gate", 2, "sentry").ok());
    REQUIRE(roster.assignPost("gate", "guard:a", "").ok());
    REQUIRE(roster.assignPost("gate", "guard:b", "heavy").ok());
    CHECK_EQ(roster.postOccupancy("gate").value(), 2);
    CHECK(!roster.assignPost("gate", "guard:c", "").ok());
    REQUIRE(roster.releasePost("gate", "guard:a", 10).ok());
    REQUIRE_EQ(roster.vacancyCount(), 1);
    auto vacancy = roster.vacancyAt(0);
    REQUIRE(vacancy.ok());
    CHECK_EQ(vacancy.value().kind, "post");
    CHECK_EQ(vacancy.value().targetId, "gate");
    CHECK_EQ(vacancy.value().role, "sentry");
    CHECK_EQ(vacancy.value().lostSubject, "guard:a");
}

TEST_CASE("roster.squadIntentAndMemberLoss") {
    eve::roster::Roster roster;
    REQUIRE(roster.createSquad("patrol-north", 3, "idle").ok());
    REQUIRE(roster.setIntent("patrol-north", "patrol").ok());
    CHECK_EQ(roster.intent("patrol-north").value(), "patrol");
    REQUIRE(roster.addMember("patrol-north", "unit:2", "lead").ok());
    REQUIRE(roster.addMember("patrol-north", "unit:1", "support").ok());
    CHECK_EQ(roster.memberCount("patrol-north").value(), 2);
    CHECK_EQ(roster.memberAt("patrol-north", 0).value(), "unit:1");
    REQUIRE(roster.removeMember("patrol-north", "unit:2", 4).ok());
    REQUIRE_EQ(roster.vacancyCount(), 1);
    CHECK_EQ(roster.vacancyAt(0).value().kind, "squad");
    CHECK_EQ(roster.vacancyAt(0).value().lostSubject, "unit:2");
}

TEST_CASE("roster.reinforcePolicyDelayFallbackAndBudget") {
    eve::roster::Roster roster;
    REQUIRE(roster.registerPost("tower", 1, "sentry").ok());
    REQUIRE(roster.assignPost("tower", "guard:old", "sentry").ok());
    REQUIRE(roster.setPolicy("tower-refill", "unit.sentry", /*delay*/ 2, /*budget*/ 2, "tower", "", "sentry").ok());
    REQUIRE(roster.setFallback("tower-refill", "unit.sentry", "unit.militia").ok());

    REQUIRE(roster.releaseSubject("guard:old", 10).ok());
    REQUIRE_EQ(roster.vacancyCount(), 1);
    REQUIRE(roster.step(11).ok());
    CHECK_EQ(roster.spawnRequestCount(), 0);
    REQUIRE_EQ(roster.vacancyCount(), 1);

    auto stepped = roster.step(12);
    REQUIRE(stepped.ok());
    CHECK_EQ(stepped.value(), 1);
    CHECK_EQ(roster.spawnRequestCount(), 1);
    auto request = roster.spawnRequestAt(0);
    REQUIRE(request.ok());
    CHECK_EQ(request.value().preferredDef, "unit.sentry");
    CHECK_EQ(request.value().postId, "tower");

    REQUIRE(roster.failSpawnRequest(request.value().requestId, 13).ok());
    CHECK_EQ(roster.spawnRequestCount(), 1);
    CHECK_EQ(roster.spawnRequestAt(0).value().preferredDef, "unit.militia");
    REQUIRE(roster.ackSpawnRequest(roster.spawnRequestAt(0).value().requestId).ok());
    CHECK_EQ(roster.spawnRequestCount(), 0);
    REQUIRE(roster.assignPost("tower", "guard:new", "sentry").ok());
    CHECK_EQ(roster.postOccupancy("tower").value(), 1);
}

TEST_CASE("roster.fallbackEndsWithoutAnImplicitEmptyDefinition") {
    eve::roster::Roster roster;
    REQUIRE(roster.registerPost("gate", 1).ok());
    REQUIRE(roster.assignPost("gate", "guard").ok());
    REQUIRE(roster.setPolicy("refill", "sentry", 0, 0, "gate").ok());
    REQUIRE(roster.setFallback("refill", "sentry", "militia").ok());
    REQUIRE(roster.setFallback("refill", "elite", "sentry").ok());
    auto cycle = roster.setFallback("refill", "militia", "elite");
    REQUIRE(!cycle.ok());
    REQUIRE(cycle.error() != nullptr);
    REQUIRE_EQ(cycle.error()->code(), eve::DiagnosticCode::Conflict);
    REQUIRE(roster.releaseSubject("guard", 0).ok());
    REQUIRE(roster.step(0).ok());
    REQUIRE_EQ(roster.spawnRequestCount(), 1);
    const auto first = roster.spawnRequestAt(0);
    REQUIRE(first.ok());
    REQUIRE(roster.failSpawnRequest(first.value().requestId, 1).ok());
    REQUIRE_EQ(roster.spawnRequestCount(), 1);
    const auto last = roster.spawnRequestAt(0);
    REQUIRE(last.ok());
    REQUIRE_EQ(last.value().preferredDef, "militia");
    REQUIRE(roster.failSpawnRequest(last.value().requestId, 2).ok());
    REQUIRE_EQ(roster.spawnRequestCount(), 0);
}

TEST_CASE("roster.releaseSubjectClearsPostAndSquad") {
    eve::roster::Roster roster;
    REQUIRE(roster.registerPost("wall", 1, "guard").ok());
    REQUIRE(roster.createSquad("alpha", 2, "patrol").ok());
    REQUIRE(roster.assignPost("wall", "npc:1", "").ok());
    REQUIRE(roster.addMember("alpha", "npc:1", "scout").ok());
    auto released = roster.releaseSubject("npc:1", 7);
    REQUIRE(released.ok());
    CHECK_EQ(released.value(), 2);
    CHECK_EQ(roster.postOccupancy("wall").value(), 0);
    CHECK_EQ(roster.memberCount("alpha").value(), 0);
    CHECK_EQ(roster.vacancyCount(), 2);
}

TEST_CASE("roster.pendingRequestsReserveBudgetAndFailureReleasesReservation") {
    eve::roster::Roster roster;
    REQUIRE(roster.registerPost("gate", 3).ok());
    for (const auto* subject : {"one", "two", "three"}) {
        REQUIRE(roster.assignPost("gate", subject).ok());
        REQUIRE(roster.releaseSubject(subject, 0).ok());
    }
    REQUIRE(roster.setPolicy("refill", "guard", 0, 1, "gate").ok());
    REQUIRE_EQ(roster.step(0).value(), 1);
    REQUIRE_EQ(roster.spawnRequestCount(), 1);
    REQUIRE_EQ(roster.vacancyCount(), 2);
    REQUIRE_EQ(roster.step(1).value(), 0);
    REQUIRE_EQ(roster.vacancyCount(), 2);
    REQUIRE(roster.failSpawnRequest(roster.spawnRequestAt(0).value().requestId, 2).ok());
    REQUIRE_EQ(roster.step(2).value(), 1);
    REQUIRE_EQ(roster.spawnRequestCount(), 1);
    REQUIRE_EQ(roster.vacancyCount(), 1);
    REQUIRE(roster.ackSpawnRequest(roster.spawnRequestAt(0).value().requestId).ok());
    REQUIRE_EQ(roster.step(3).value(), 0);
    REQUIRE_EQ(roster.spawnRequestCount(), 0);
}

TEST_CASE("roster.policyUpsertCannotDiscardCompletedOrReservedBudget") {
    eve::roster::Roster roster;
    REQUIRE(roster.registerPost("gate", 2).ok());
    for (const auto* subject : {"one", "two"}) {
        REQUIRE(roster.assignPost("gate", subject).ok());
        REQUIRE(roster.releaseSubject(subject, 0).ok());
    }
    REQUIRE(roster.setPolicy("refill", "guard", 0, 0, "gate").ok());
    REQUIRE_EQ(roster.step(0).value(), 2);
    auto rejected = roster.setPolicy("refill", "other", 0, 1, "gate");
    REQUIRE(!rejected.ok());
    REQUIRE_EQ(roster.spawnRequestCount(), 2);
    REQUIRE(roster.ackSpawnRequest(roster.spawnRequestAt(0).value().requestId).ok());
    REQUIRE(!roster.setPolicy("refill", "other", 0, 1, "gate").ok());
    REQUIRE(roster.ackSpawnRequest(roster.spawnRequestAt(0).value().requestId).ok());
    REQUIRE(!roster.setPolicy("refill", "other", 0, 1, "gate").ok());
    REQUIRE(roster.setPolicy("refill", "guard", 0, 2, "gate").ok());
    REQUIRE(roster.assignPost("gate", "three").ok());
    REQUIRE(roster.releaseSubject("three", 1).ok());
    REQUIRE_EQ(roster.step(1).value(), 0);
}

TEST_CASE("roster.clearDoesNotLetStaleAcknowledgementConsumeANewRequest") {
    eve::roster::Roster roster;
    const auto          enqueue = [&] {
        REQUIRE(roster.registerPost("gate", 1).ok());
        REQUIRE(roster.assignPost("gate", "guard").ok());
        REQUIRE(roster.releaseSubject("guard", 0).ok());
        REQUIRE(roster.setPolicy("refill", "guard", 0, 1, "gate").ok());
        REQUIRE_EQ(roster.step(0).value(), 1);
        return roster.spawnRequestAt(0).value().requestId;
    };
    const auto oldRequest = enqueue();
    roster.clear();
    const auto newRequest = enqueue();
    REQUIRE(oldRequest != newRequest);
    auto stale = roster.ackSpawnRequest(oldRequest);
    REQUIRE(!stale.ok());
    REQUIRE_EQ(roster.spawnRequestCount(), 1);
    REQUIRE(roster.ackSpawnRequest(newRequest).ok());
}

TEST_CASE("roster.removedPolicyIdRemainsReservedUntilOldRequestsSettle") {
    eve::roster::Roster roster;
    REQUIRE(roster.registerPost("gate", 2).ok());
    for (const auto* subject : {"one", "two"}) {
        REQUIRE(roster.assignPost("gate", subject).ok());
        REQUIRE(roster.releaseSubject(subject, 0).ok());
    }
    REQUIRE(roster.setPolicy("refill", "old", 0, 2, "gate").ok());
    REQUIRE(roster.setFallback("refill", "old", "fallback").ok());
    REQUIRE_EQ(roster.step(0).value(), 2);
    const auto acknowledged = roster.spawnRequestAt(0).value().requestId;
    const auto failed       = roster.spawnRequestAt(1).value().requestId;
    REQUIRE(roster.clearPolicy("refill").ok());
    auto rejected = roster.setPolicy("refill", "new", 0, 0, "gate");
    REQUIRE(!rejected.ok());
    REQUIRE_EQ(rejected.error()->code(), eve::DiagnosticCode::Conflict);
    REQUIRE_EQ(roster.spawnRequestCount(), 2);
    REQUIRE(roster.ackSpawnRequest(acknowledged).ok());
    REQUIRE(!roster.setPolicy("refill", "new", 0, 1, "gate").ok());
    REQUIRE(roster.failSpawnRequest(failed, 1).ok());
    REQUIRE_EQ(roster.spawnRequestCount(), 0);
    REQUIRE(roster.setPolicy("refill", "new", 0, 1, "gate").ok());
    REQUIRE(roster.assignPost("gate", "three").ok());
    REQUIRE(roster.releaseSubject("three", 2).ok());
    REQUIRE_EQ(roster.step(2).value(), 1);
    REQUIRE_EQ(roster.spawnRequestAt(0).value().preferredDef, "new");
    REQUIRE(!roster.ackSpawnRequest(acknowledged).ok());
    REQUIRE(!roster.failSpawnRequest(failed, 3).ok());
    REQUIRE_EQ(roster.spawnRequestCount(), 1);
    REQUIRE(roster.ackSpawnRequest(roster.spawnRequestAt(0).value().requestId).ok());
}

}  // namespace test_roster
