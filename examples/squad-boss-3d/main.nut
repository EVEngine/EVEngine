dofile("util.nut");
dofile("behavior.nut");
dofile("skills.nut");
dofile("eqs.nut");
dofile("planner.nut");
dofile("simulation.nut");
dofile("presentation.nut");
dofile("verification.nut");

local simulation = null;
local accumulator = 0.0;

squadObservation <- {
    tick = 0,
    command = "BALANCED",
    auto = true,
    bossHp = 900.0,
    playerHp = 140.0,
    eqs_queries = 0,
    gas_hits = 0,
    heals = 0,
    dodges = 0,
    tests = "not-run"
};

game <- {};
game.reset <- function() {
    if (simulation != null) simulation.close();
    simulation = SquadBossSimulation();
    accumulator = 0.0;
};
game.balanced <- function() { simulation.order("BALANCED"); };
game.focus <- function() { simulation.order("FOCUS"); };
game.protect <- function() { simulation.order("PROTECT"); };
game.retreat <- function() { simulation.order("RETREAT"); };
game.toggleAuto <- function() { simulation.auto = !simulation.auto; };
game.verify <- function() {
    sbVerify();
    squadObservation.tests = "passed";
};

eve_init <- function() {
    sbPresentationInit();
    game.reset();
    print("SQUAD_BOSS_3D_READY eqs=sensing gas=action/combat/attributes/effects ai=npc_ai\n");
};

eve_update <- function(dt) {
    if (key_just_pressed("1")) game.balanced();
    if (key_just_pressed("2")) game.focus();
    if (key_just_pressed("3")) game.protect();
    if (key_just_pressed("4")) game.retreat();
    if (key_just_pressed("p")) game.toggleAuto();
    if (key_just_pressed("r")) game.reset();
    if (key_just_pressed("v")) game.verify();
    if (key_just_pressed("j")) simulation.activatePlayerSkill(0);
    if (key_just_pressed("k")) simulation.activatePlayerSkill(1);
    if (key_just_pressed("l")) simulation.activatePlayerSkill(2);

    local input = { x = 0.0, z = 0.0, attack = false };
    if (keyboard.isDown("a") || keyboard.isDown("left")) input.x -= 1.0;
    if (keyboard.isDown("d") || keyboard.isDown("right")) input.x += 1.0;
    if (keyboard.isDown("w") || keyboard.isDown("up")) input.z -= 1.0;
    if (keyboard.isDown("s") || keyboard.isDown("down")) input.z += 1.0;

    accumulator += dt;
    local steps = 0;
    while (accumulator >= 1.0 / 60.0 && steps < 12) {
        simulation.step(1.0 / 60.0, input);
        accumulator -= 1.0 / 60.0;
        steps += 1;
    }

    squadObservation.tick = simulation.tick;
    squadObservation.command = simulation.command;
    squadObservation.auto = simulation.auto;
    squadObservation.bossHp = simulation.units[simulation.bossId].hp;
    squadObservation.playerHp = simulation.units[0].hp;
    squadObservation.eqs_queries = simulation.stats.eqs_queries;
    squadObservation.gas_hits = simulation.stats.gas_hits;
    squadObservation.heals = simulation.stats.heals;
    squadObservation.dodges = simulation.stats.dodges;
    sbUpdatePresentation(simulation);
};

eve_render <- function() {
    gfx.clear();
    gfx.render3D();
    if (simulation != null) sbRenderHud(simulation);
};
