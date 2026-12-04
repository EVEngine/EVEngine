// All political meaning lives here. The engine modules only store generic facts.
demoAttributes <- eve.Attributes();
demoSocial <- eve.Social();
demoOrders <- eve.Orders();
demoTags <- eve.Tags();
demoEffects <- eve.Effects();
demoGameEvent <- eve.GameEvent();
demoTransaction <- eve.Transaction();
demoStatePatch <- eve.StatePatch();
demoDefinitions <- eve.Definitions();
demoAuthority <- eve.Authority();
demoProduction <- eve.Production();
demoPolicyRegistry <- eve.PolicyRegistryModule();
demoSensing <- eve.Sensing();
demoMath <- eve.Math();
demoDecision <- eve.Decision();

demoState <- {};

decision_result_ok <- function(result, operation) {
    if (!result.ok) {
        print("decision " + operation + " failed: " + result.status.summary + "\n");
        return false;
    }
    return true;
};

function requireRebellionResult(result) {
    if (!result.ok) throw result.status.summary;
    return result.value;
}

function requireRebellionEdit(result) {
    if (!requireRebellionResult(result)) throw "Ownership batch edit was rejected";
}

reset_demo <- function() {
    demoSocial.clear();
    demoTags.clear();
    local commandQueueResult = demoOrders.newQueueOwned();
    local productionResult = demoProduction.newWorkQueue();
    local statusEffectsResult = demoEffects.newContainer();
    local authoritativeStateResult = demoStatePatch.newStore();
    local authorityResult = demoAuthority.newStore();
    local decisionsResult = demoDecision.newContext();
    local sensingResult = demoSensing.newWorld();
    demoState = {
        ruler = "faction.crown"
        rebelFaction = "faction.frontier"
        general = "general.arden"
        baseId = "base.north"
        armyId = "army.first"
        officer = "officer.vela"
        rebelled = false
        generalStats = demoAttributes.newSet("general.arden")
        baseStats = demoAttributes.newSet("base.north")
        commandQueue = requireRebellionResult(commandQueueResult)
        statusEffects = requireRebellionResult(statusEffectsResult)
        events = demoGameEvent.newLog()
        transactions = demoTransaction.newLedger()
        authoritativeState = requireRebellionResult(authoritativeStateResult)
        definitions = demoDefinitions.newRegistry()
        authority = requireRebellionResult(authorityResult)
        production = requireRebellionResult(productionResult)
        policies = demoPolicyRegistry.newRegistry()
        sensing = requireRebellionResult(sensingResult)
        decisions = requireRebellionResult(decisionsResult)
    };

    demoState.generalStats.setBase("administration", 80.0);
    demoState.generalStats.setBase("loyalty", 48.0);
    demoState.generalStats.setBase("ambition", 82.0);
    demoState.baseStats.setBase("production_speed", 1.0);

    demoSocial.setOwner(demoState.general, demoState.ruler);
    demoSocial.setOwner(demoState.baseId, demoState.ruler);
    demoSocial.setOwner(demoState.armyId, demoState.ruler);
    demoSocial.assign(demoState.general, "governor", demoState.baseId);
    demoSocial.assign(demoState.general, "commander", demoState.armyId);
    demoSocial.assign(demoState.officer, "subordinate", demoState.general);
    demoSocial.setRelation(demoState.officer, demoState.general, "support", 0.8);
    demoTags.add(demoState.general, "character");
    demoTags.add(demoState.general, "commander");
    demoTags.addCapability(demoState.general, "govern_base");
    demoTags.addCapability(demoState.general, "command_army");
    requireRebellionResult(demoState.authority.grant(
        demoState.general, demoState.baseId, "govern_base", "rank.general", 10, 0.0));
    requireRebellionResult(demoState.authority.grant(
        demoState.general, demoState.armyId, "command_army", "rank.general", 10, 0.0));
    requireRebellionResult(demoState.policies.insert(
        "administration", "governor_bonus", 1, 100, true,
        "script", "administration.governor", "{\"owner\":\"simulation.nut\"}"));
    requireRebellionResult(demoState.policies.insert(
        "administration", "no_bonus", 1, 0, true, "builtin", "", "{}"));

    // The game mirrors only the facts its AI query needs; sensing assigns no value.
    requireRebellionResult(demoState.sensing.upsert(demoState.armyId, 0.0, 0.0, demoState.ruler,
                                                   "unit,army", "faction.crown"));
    requireRebellionResult(demoState.sensing.upsert("army.raiders", 30.0, 0.0, demoState.rebelFaction,
                                                   "unit,army", "faction.crown"));
    requireRebellionResult(demoState.sensing.upsert("base.raiders", 20.0, 0.0, demoState.rebelFaction,
                                                   "building,base", "faction.crown"));
    requireRebellionResult(demoState.decisions.setState("defense.ai", "patrol"));
    requireRebellionResult(demoState.decisions.addTransition("defense.ai", "patrol", "enemy_seen", "engage"));
    requireRebellionResult(demoState.decisions.newGrid("threat", 8, 8, 10.0, 0.0, 0.0));
    requireRebellionResult(demoState.decisions.setCell("threat", 3, 0, 0.8));
    requireRebellionResult(demoState.definitions.insert(
        "rank", "rank.general", 1, "{\"authority\":[\"govern_base\",\"command_army\"],\"commandCapacity\":8}"));

    local initialOwners = requireRebellionResult(demoState.authoritativeState.newBatch());
    foreach (subject in [demoState.general, demoState.baseId, demoState.armyId])
        requireRebellionEdit(initialOwners.set(subject, "owner", "\"faction.crown\""));
    requireRebellionResult(demoState.authoritativeState.commit(initialOwners));
};

run_ai_preview <- function() {
    if (demoState.sensing == null) return false;
    local query = demoState.sensing.circle(
        0.0, 0.0, 100.0, "unit", "", "", demoState.ruler,
        "faction.crown", 8);
    if (!query.ok || query.value == 0) return false;
    local target = demoState.sensing.resultAt(0);
    if (!decision_result_ok(demoState.decisions.set(
            "defense.ai", "target", "\"" + target.getId() + "\""), "set")) return false;
    local triggerResult = demoState.decisions.trigger("defense.ai", "enemy_seen");
    if (!decision_result_ok(triggerResult, "trigger") || !triggerResult.value) return false;
    demoState.aiTarget <- target.getId();
    demoState.aiAction <- demoState.decisions.choose(
        "attack=0.9:2,0.8:1;retreat=0.2:2,0.4:1");
    demoState.aiVelocity <- demoMath.steeringArrive2(
        0.0, 0.0, target.getX(), target.getY(), 6.0, 20.0, 2.0);
    demoState.aiThreat <- demoState.decisions.sample("threat", 35.0, 5.0, 0.0);
    return true;
};

refresh_governor_bonus <- function() {
    demoState.baseStats.removeBySource(demoState.general, "");
    if (!demoSocial.isAssigned(demoState.general, "governor", demoState.baseId)) return;
    if (!demoState.authority.can(demoState.general, demoState.baseId, "govern_base")) return;
    local selectedPolicy = demoState.policies.select("administration");
    if (selectedPolicy == null || selectedPolicy.getName() != "governor_bonus") return;
    local administration = demoState.generalStats.getFinal("administration", 0.0);
    demoState.baseStats.addModifier(
        "governor.production", "production_speed", demoState.general,
        "multiply", 1.0 + administration * 0.005, 10);
};

run_mixed_production <- function() {
    requireRebellionResult(demoState.production.setSlotCount(demoState.baseId, 2));
    requireRebellionResult(demoState.production.enqueue(
        demoState.baseId, "build_unit", "tank.medium", "{\"spawn\":\"north_gate\"}", 10.0, 10));
    requireRebellionResult(demoState.production.enqueue(
        demoState.baseId, "issue_decree", "decree.tax_reform", "{\"district\":\"north\"}", 10.0, 10));
    local speed = demoState.baseStats.getFinal("production_speed", 1.0);
    requireRebellionResult(demoState.production.advance(1, 10.0 * speed));
};

apply_unpaid_salary <- function() {
    local effectResult = demoState.statusEffects.apply(
        demoState.general, "salary_unpaid", demoState.ruler,
        20, 0.0, "salary", "replace");
    if (!effectResult.ok) return false;
    local effect = demoState.statusEffects.find(effectResult.value);
    if (effect == null) return false;
    effect.addTag("politics");
    effect.getPayload().setNumber("loyalty_delta", -35.0);
    demoState.generalStats.addModifier(
        "salary.unpaid", "loyalty", demoState.ruler, "add", -35.0, 20);
    return true;
};

evaluate_rebellion <- function() {
    local loyalty = demoState.generalStats.getFinal("loyalty", 0.0);
    local ambition = demoState.generalStats.getFinal("ambition", 0.0);
    local support = demoSocial.relation(
        demoState.officer, demoState.general, "support", 0.0);
    if (loyalty >= 20.0 || ambition <= 75.0 || support <= 0.6) return false;

    local planResult = demoState.transactions.create(
        "rebellion.north", "salary.unpaid",
        "00000000-0000-4000-8000-000000000002");
    if (!planResult.ok) return false;
    local plan = demoState.transactions.find(planResult.value.id);
    if (plan == null) return false;
    local generalOp = plan.stage(
        "set_owner", demoState.general, "{\"owner\":\"faction.frontier\"}",
        "00000000-0000-4000-8000-000000000003");
    local baseOp = plan.stage(
        "set_owner", demoState.baseId, "{\"owner\":\"faction.frontier\"}",
        "00000000-0000-4000-8000-000000000004");
    local armyOp = plan.stage(
        "set_owner", demoState.armyId, "{\"owner\":\"faction.frontier\"}",
        "00000000-0000-4000-8000-000000000005");
    if (!generalOp.ok || !baseOp.ok || !armyOp.ok) return false;
    if (!plan.markValid(generalOp.value).ok ||
        !plan.markValid(baseOp.value).ok ||
        !plan.markValid(armyOp.value).ok) return false;
    if (!plan.validate().ok) return false;

    // The state patch is the atomic source of truth; Social is a query projection.
    local ownership = requireRebellionResult(demoState.authoritativeState.newBatch());
    local subjects = [demoState.general, demoState.baseId, demoState.armyId];
    foreach (subject in subjects)
        requireRebellionEdit(ownership.setExpected(subject, "owner", "\"faction.frontier\"", "\"faction.crown\""));
    local committed = demoState.authoritativeState.commit(ownership);
    if (!committed.ok) {
        requireRebellionResult(plan.fail("ownership_conflict"));
        throw committed.status.summary;
    }

    requireRebellionResult(plan.commit());
    foreach (subject in subjects) {
        if (!demoSocial.setOwner(subject, demoState.rebelFaction))
            throw "Social ownership projection failed: " + subject;
    }
    if (!demoSocial.setRelation(demoState.rebelFaction, demoState.ruler, "hostility", 1.0))
        throw "Social hostility projection failed";
    requireRebellionResult(demoState.commandQueue.append("secure_assets", 100, 0.0));
    demoTags.add(demoState.rebelFaction, "faction");
    requireRebellionResult(demoState.events.append(
        "00000000-0000-4000-8000-000000000001", "rebellion_started",
        demoState.general, demoState.rebelFaction, "", "rebellion.north", 1, 1,
        "{\"formerFaction\":\"faction.crown\"}"));
    demoState.rebelled = true;
    return true;
};

run_rebellion_scenario <- function() {
    reset_demo();
    refresh_governor_bonus();
    run_mixed_production();
    if (!run_ai_preview()) return false;
    if (!apply_unpaid_salary()) return false;
    return evaluate_rebellion();
};
