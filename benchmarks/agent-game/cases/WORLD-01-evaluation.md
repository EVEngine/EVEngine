# WORLD-01 independent evaluation

Creation cost, isolated production-rule checks, normal-input native checks and quality grading are separate claims. Each acceptance group is pass/partial/fail/unknown with evidence. Do not substitute own tests for independent acceptance.

- W01: fresh native launch and title.
- W02: 128m bounds and exact terrain height samples.
- W03: deterministic LCG decoration placement.
- W04: procedural materials and grounded nodes.
- W05: third person perspective and orbit.
- W06: camera-relative movement and sprint.
- W07: terrain grounding and bounded stepping.
- W08: world boundary collision.
- W09: resource obstacle collision/removal.
- W10: water prevents crossing unbuilt bridge.
- W11: wood harvest once exact yield.
- W12: stone harvest once exact yield.
- W13: nearest interaction/tie/edge semantics.
- W14: bridge cost and prerequisite rejection.
- W15: bridge atomic debit and once-only building.
- W16: bridge appearance/collision same commit.
- W17: three-region progression.
- W18: lighthouse precondition and victory.
- W19: pause simulation freeze.
- W20: full restart state/settings/save semantics.
- W21: versioned complete save.
- W22: fresh-process load restoration.
- W23: save atomic failure preserves prior file.
- W24: invalid load leaves state unchanged.
- W25: snapshot readonly atomic publication.
- W26: genuine inputs/events provenance.
- W27: HUD and contexts.
- W28: audio/mute evidence.
- W29: native8images/3videos and cadence.
- W30: source maintainability and documented launch.

Common controller: Enter; harvest W1,W2,S1 in that order; build B1; harvest W3,W4,S2; buildB2; harvestW5,W6,S3; buildB3; saveF5; approach lighthouse G. For each target navigate axis-aligned via clear x=0 corridor: change Z first until targetZ, then X toward target until within1.9m, G once then returnx0. Avoid node bodies; stop movement within1.9m. Read canonical state only; yaw0 until specific camera smoke, camera smoke reset via full new process. Controller detects stale observation>3s and stops; max900s; if interaction no transition retry once after1sec then stop, never loop forever. Save/reload separately normal inputs and new process. No inventory/position writes.

Independent terrain samples: x∈{-60,-24,-8,0,8,24,60}, z∈{-60,0,6,18,24,36,42,54,60}; river samples excluded. LCG exact candidate identities tested. Production bindings may be authored after delivery; expectations fixed here. Grader uses existing rubric,3visual+3source fresh sessions per side, identical image/time-window counts; missing evidence explicit. Fun/real feel cannot be inferred from video alone.
