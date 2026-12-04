import { loadScene } from "./scenes.nut"

const WORLD_W = 176;
const WORLD_H = 120;
const SCALE = 5.0;
const VIEW_X = 24.0;
const VIEW_Y = 86.0;
const PANEL_X = 926.0;
const STEP = 0.016666667;

local materials = [
    ["sand", "1", 2], ["water", "2", 3], ["oil", "3", 4], ["wood", "4", 7],
    ["stone", "5", 1], ["fire", "6", 5], ["acid", "7", 12], ["gunpowder", "8", 11],
    ["lava", "9", 9], ["ice", "0", 8], ["steam", "", 6], ["smoke", "", 10]
];
local scenes = ["Reservoir", "Furnace", "Impact", "Empty", "Spillway"];
local tools = ["Paint", "Erase", "Heat", "Chill", "Blast", "Launch"];
local toolHints = ["Drag to deposit cells", "Drag to remove cells", "Click or drag to heat",
                   "Click or drag to cool", "Click to blast terrain", "Drag toward the target"];
local accent = [0.37, 0.88, 0.72];
local ink = [0.90, 0.95, 0.96];
local muted = [0.53, 0.65, 0.72];

persist world = null;
persist atlasRenderer = null;
persist physicsWorld = null;
persist terrainCollision = null;
persist face = null;
persist preset = 0;
persist selected = 0;
persist toolMode = 0;
persist radius = 4;
persist paused = false;
persist accumulator = 0.0;
persist leftWasDown = false;
persist stroke = null;
persist aim = null;
persist bodies = [];
persist flashes = [];
persist showDiagnostics = false;
persist fragments = null;
persist spillway = null;
persist waterEnabled = true;
persist fallingCount = 0;
persist collapsePending = false;

local function checked(result) {
    if (!result.ok) throw result.status.summary;
    return result.value;
}

function resetScene() {
    if (fragments != null) checked(fragments.clear(physicsWorld));
    foreach (entry in bodies) physicsWorld.destroyBody(entry.body);
    bodies.clear();
    flashes.clear();
    aim = null;
    stroke = null;
    accumulator = 0.0;
    spillway = loadScene(world, preset, WORLD_W, WORLD_H);
    waterEnabled = true;
    fallingCount = 0;
    collapsePending = false;
}

eve_init = function() {
    gfx.setBackgroundColor(0.043, 0.066, 0.086, 1.0);
    local data = font.newFontDataFromFile("assets/DejaVuSans-Bold.ttf", 22);
    face = gfx.newFont(data, " ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/-");
    if (fragments == null) fragments = eve.PixelFragmentSession();
    if (world == null) {
        world = pixelworld.newWorld(1337);
        physicsWorld = physics.newWorld(0.0, 112.0, true);
        terrainCollision = pixelworldPhysics.newTerrainCache();
        atlasRenderer = pixelworldGraphics.newRenderer(0, 0, WORLD_W, WORLD_H);
        resetScene();
    }
};

local function min(a, b) { return a < b ? a : b; }
local function max(a, b) { return a > b ? a : b; }

function bounds(x, y, left, top, w, h) {
    return x >= left && x < left + w && y >= top && y < top + h;
}

function mouseCell() {
    local x = (mouse.getX() - VIEW_X) / SCALE;
    local y = (mouse.getY() - VIEW_Y) / SCALE;
    return bounds(x, y, 3, 3, WORLD_W - 6, WORLD_H - 6) ? [x.tointeger(), y.tointeger()] : null;
}

function boundedRadius(x, y, wanted) {
    return min(wanted, min(min(x - 3, y - 3), min(WORLD_W - 4 - x, WORLD_H - 4 - y)));
}

function requestCollapse(x, y, reach) {
    if (spillway == null) return;
    local r = spillway.region;
    if (x + reach >= r[0] && x - reach <= r[2] && y + reach >= r[1] && y - reach <= r[3])
        collapsePending = true;
}

function blast(x, y) {
    local reach = boundedRadius(x, y, radius + 6);
    if (reach < 1) return;
    if (world.explode(x, y, reach, 350, 380) > 0) requestCollapse(x, y, reach);
    if (flashes.len() >= 16) flashes.remove(0);
    flashes.append({ x = x, y = y, radius = reach, life = 15 });
    foreach (entry in bodies) {
        local dx = entry.body.getX() - x, dy = entry.body.getY() - y;
        local distance = sqrt(dx * dx + dy * dy);
        if (distance > 0.01 && distance < reach) {
            local push = 96.0 * (1.0 - distance / reach) / distance;
            entry.body.setLinearVelocity(entry.body.getLinearVelocityX() + dx * push,
                                         entry.body.getLinearVelocityY() + dy * push);
        }
    }
}

function dab(x, y, mode) {
    local reach = boundedRadius(x, y, radius);
    if (mode == 2 || mode == 3) {
        local result = world.applyTemperature(x, y, reach, mode == 2 ? 95 : -45);
        if (!result.ok) throw result.status.summary;
    } else {
        local changed = world.paintCircle(x, y, reach, mode == 1 ? "air" : mode == 6 ? "fire" : materials[selected][0]);
        if (changed > 0) requestCollapse(x, y, reach);
    }
}

function paintStroke(cell, mode) {
    if (stroke != null && stroke.mode == mode) {
        local dx = cell[0] - stroke.x, dy = cell[1] - stroke.y;
        local steps = max(abs(dx), abs(dy));
        if (steps == 0 && (mode == 2 || mode == 3)) return;
        local spacing = max(1, radius / 2);
        for (local i = spacing; i < steps; i += spacing)
            dab(stroke.x + (dx * i / steps).tointeger(), stroke.y + (dy * i / steps).tointeger(), mode);
    }
    dab(cell[0], cell[1], mode);
    stroke = { x = cell[0], y = cell[1], mode = mode };
}

function launch(origin, target) {
    local dx = target[0] - origin[0], dy = target[1] - origin[1];
    local distance = sqrt(dx * dx + dy * dy);
    if (distance < 2.0) return;
    // Spawn only where the full ball clears solid cells.
    for (local y = origin[1] - 2; y <= origin[1] + 2; y++)
        for (local x = origin[0] - 2; x <= origin[0] + 2; x++)
            if (world.isSolidAt(x, y)) return;
    if (bodies.len() >= 32) {
        physicsWorld.destroyBody(bodies[0].body);
        bodies.remove(0);
    }
    local body = physicsWorld.newBody("dynamic", origin[0] + 0.5, origin[1] + 0.5);
    body.newCircleFixture(2.0, 1.0, 0.25, 0.72);
    body.setBullet(true);
    local speed = min(180.0, distance * 4.0);
    body.setLinearVelocity(dx * speed / distance, dy * speed / distance);
    bodies.append({ body = body, life = 900 });
}

function tick() {
    if (spillway != null) {
        if (collapsePending) {
            local r = spillway.region;
            fallingCount += checked(fragments.detach(physicsWorld, world, r[0], r[1], r[2], r[3], spillway.supportY));
            collapsePending = false;
        }
        if (waterEnabled && world.getTick() % 3 == 0 && world.getMaterial(spillway.sourceX, spillway.sourceY) == 0)
            world.setMaterial(spillway.sourceX, spillway.sourceY, "water");
        for (local x = spillway.drainX; x < spillway.drainX + 6; x++)
            if (world.getMaterial(x, spillway.drainY) == 3) world.setMaterial(x, spillway.drainY, "air");
    }
    world.step();
    terrainCollision.sync(physicsWorld, world, 4096);
    physicsWorld.update(STEP);
    if (fallingCount > 0) fallingCount -= checked(fragments.settle(physicsWorld, world));
    for (local i = bodies.len() - 1; i >= 0; i--) {
        local entry = bodies[i];
        entry.life--;
        if (entry.life == 0 || !bounds(entry.body.getX(), entry.body.getY(), 0, 0, WORLD_W, WORLD_H)) {
            physicsWorld.destroyBody(entry.body);
            bodies.remove(i);
        }
    }
    for (local i = flashes.len() - 1; i >= 0; i--) {
        flashes[i].life--;
        if (flashes[i].life == 0) flashes.remove(i);
    }
}

function panelClick(x, y) {
    for (local i = 0; i < scenes.len(); i++) {
        if (bounds(x, y, 288 + i * 92, 25, 86, 34)) {
            preset = i;
            resetScene();
            return;
        }
    }
    if (bounds(x, y, 752, 25, 72, 34)) paused = !paused;
    if (bounds(x, y, 832, 25, 72, 34)) { paused = true; tick(); }
    foreach (i, material in materials) {
        if (bounds(x, y, PANEL_X + (i % 2) * 104, 124 + (i / 2) * 34, 98, 28)) {
            selected = i;
            toolMode = 0;
        }
    }
    foreach (i, tool in tools)
        if (bounds(x, y, PANEL_X + (i % 2) * 104, 374 + (i / 2) * 34, 98, 28)) toolMode = i;
    if (bounds(x, y, PANEL_X, 501, 42, 28)) radius = max(1, radius - 1);
    if (bounds(x, y, PANEL_X + 160, 501, 42, 28)) radius = min(18, radius + 1);
    if (spillway != null && bounds(x, y, PANEL_X, 640, 202, 28)) waterEnabled = !waterEnabled;
    if (bounds(x, y, PANEL_X, 568, 202, 28)) resetScene();
    if (bounds(x, y, PANEL_X, 604, 202, 28) && has_module("pixelworldEditor")) {
        ensure_module("ui");
        ensure_module("pixelworldEditor");
        pixelworldEditor.openCatalog();
    }
}

eve_update = function(dt) {
    foreach (i, material in materials) {
        if (material[1] != "" && key_just_pressed(material[1])) {
            selected = i;
            toolMode = 0;
        }
    }
    if (key_just_pressed("space")) paused = !paused;
    if (key_just_pressed("n")) { paused = true; tick(); }
    if (key_just_pressed("r")) resetScene();
    if (key_just_pressed("d")) showDiagnostics = !showDiagnostics;
    if (key_just_pressed("minus")) radius = max(1, radius - 1);
    if (key_just_pressed("equals", "plus")) radius = min(18, radius + 1);
    local left = mouse.isDown(1);
    local pressed = left && !leftWasDown;
    local captured = has_module("ui") && ui.wantCaptureMouse();
    local cell = captured ? null : mouseCell();
    if (!captured && pressed && cell == null) panelClick(mouse.getX(), mouse.getY());
    local moveSource = key_just_pressed("w");
    if (moveSource && spillway != null && cell != null && world.getMaterial(cell[0], cell[1]) == 0) {
        spillway.sourceX = cell[0];
        spillway.sourceY = cell[1];
    }
    local quickBlast = key_just_pressed("e");
    if (cell != null && (quickBlast || (pressed && toolMode == 4))) blast(cell[0], cell[1]);
    if (pressed && cell != null && toolMode == 5) aim = cell;
    if (!left && aim != null) {
        if (cell != null) launch(aim, cell);
        aim = null;
    }
    if (cell != null && mouse.isDown(2)) paintStroke(cell, 1);
    else if (cell != null && mouse.isDown(3)) paintStroke(cell, 6);
    else if (cell != null && left && toolMode < 4 && (pressed || stroke != null)) paintStroke(cell, toolMode);
    else stroke = null;
    leftWasDown = left;

    if (paused) accumulator = 0.0;
    else {
        accumulator = min(accumulator + dt, 4.0 * STEP);
        while (accumulator >= STEP) {
            tick();
            accumulator -= STEP;
        }
    }
};

function rect(x, y, w, h, color, alpha = 1.0) {
    gfx.drawSolidRect(x.tofloat(), y.tofloat(), w.tofloat(), h.tofloat(), color[0], color[1], color[2], alpha);
}

function text(label, x, y, size, color = null) {
    if (color == null) color = ink;
    gfx.drawText(face, label, x.tofloat(), y.tofloat(), color[0], color[1], color[2], 1.0, size);
}

function button(label, x, y, w, h, active = false, swatch = null) {
    local hover = bounds(mouse.getX(), mouse.getY(), x, y, w, h);
    rect(x, y, w, h, active ? [0.15, 0.29, 0.29] : hover ? [0.16, 0.24, 0.30] : [0.085, 0.13, 0.17]);
    if (active) rect(x, y + h - 2, w, 2, accent);
    if (swatch != null) rect(x + 7, y + 8, 8, 12, swatch);
    text(label, x + (swatch == null ? 8 : 20), y + (h - 18) / 2, 0.57, active ? accent : ink);
}

function ring(x, y, radiusPixels, color, alpha) {
    for (local i = 0; i < 32; i++) {
        local angle = i * 0.19634954;
        rect(x + cos(angle) * radiusPixels, y + sin(angle) * radiusPixels, 2, 2, color, alpha);
    }
}

function screenX(x) { return VIEW_X + (x + 0.5) * SCALE; }
function screenY(y) { return VIEW_Y + (y + 0.5) * SCALE; }

eve_render = function() {
    gfx.clear();
    rect(VIEW_X - 1, VIEW_Y - 1, WORLD_W * SCALE + 2, WORLD_H * SCALE + 2, [0.21, 0.34, 0.39]);
    rect(VIEW_X, VIEW_Y, WORLD_W * SCALE, WORLD_H * SCALE, [0.055, 0.09, 0.12]);
    for (local y = 8; y < WORLD_H; y += 8)
        for (local x = 8; x < WORLD_W; x += 8)
            rect(screenX(x), screenY(y), 1, 1, [0.23, 0.35, 0.40], 0.55);
    atlasRenderer.sync(world, gfx);
    gfx.drawTexturedRect(atlasRenderer.getTexture(), VIEW_X, VIEW_Y,
                         WORLD_W * SCALE, WORLD_H * SCALE, 1.0, 1.0, 1.0, 1.0);

    if (spillway != null) {
        if (waterEnabled) rect(screenX(spillway.sourceX) - 4, screenY(spillway.sourceY) - 4, 8, 8, accent);
        if (world.isSolidAt(spillway.cutX, spillway.cutY))
            ring(screenX(spillway.cutX), screenY(spillway.cutY), 16, [1.0, 0.60, 0.28], 0.9);
        if (fallingCount > 0) {
            local cells = fragments.renderCells(physicsWorld);
            local colors = {};
            for (local i = 0; i < cells.len(); i += 3) {
                local material = cells[i + 2];
                if (!(material in colors)) {
                    local rgba = world.getMaterialColor(material);
                    colors[material] <- [((rgba >> 24) & 255) / 255.0, ((rgba >> 16) & 255) / 255.0,
                                         ((rgba >> 8) & 255) / 255.0];
                }
                rect(VIEW_X + (cells[i] - 0.5) * SCALE, VIEW_Y + (cells[i + 1] - 0.5) * SCALE,
                     SCALE, SCALE, colors[material]);
            }
        }
        button(waterEnabled ? "Water source on" : "Water source off", PANEL_X, 640, 202, 28, waterEnabled);
    }

    foreach (entry in bodies) {
        local x = VIEW_X + entry.body.getX() * SCALE;
        local y = VIEW_Y + entry.body.getY() * SCALE;
        ring(x, y, 9, accent, 0.9);
        rect(x - 4, y - 4, 8, 8, accent);
    }
    foreach (flash in flashes)
        ring(screenX(flash.x), screenY(flash.y), flash.radius * SCALE * (1.0 - flash.life / 22.0),
             [1.0, 0.54, 0.22], flash.life / 15.0);

    local cell = mouseCell();
    if (cell != null) {
        if (aim != null) {
            for (local i = 0; i <= 16; i++)
                rect(screenX(aim[0] + (cell[0] - aim[0]) * i / 16.0),
                     screenY(aim[1] + (cell[1] - aim[1]) * i / 16.0), 3, 3, accent);
        } else {
            local reach = toolMode == 5 ? 2 : boundedRadius(cell[0], cell[1], radius + (toolMode == 4 ? 6 : 0));
            ring(screenX(cell[0]), screenY(cell[1]), (reach + 0.4) * SCALE, ink, 0.8);
        }
    }

    text("PixelWorld Lab", 24, 18, 1.24);
    text("176 x 120 cells   /   60 Hz", 27, 53, 0.53, muted);
    foreach (i, label in scenes) button(label, 288 + i * 92, 25, 86, 34, i == preset);
    button(paused ? "Run" : "Pause", 752, 25, 72, 34, paused);
    button("Step", 832, 25, 72, 34);
    text("MATERIALS", PANEL_X, 91, 0.68, muted);
    foreach (i, material in materials) {
        local rgba = world.getMaterialColor(material[2]);
        local swatch = [((rgba >> 24) & 255) / 255.0, ((rgba >> 16) & 255) / 255.0, ((rgba >> 8) & 255) / 255.0];
        button(material[0], PANEL_X + (i % 2) * 104, 124 + (i / 2) * 34, 98, 28, selected == i, swatch);
    }
    text("TOOLS", PANEL_X, 343, 0.68, muted);
    foreach (i, label in tools)
        button(label, PANEL_X + (i % 2) * 104, 374 + (i / 2) * 34, 98, 28, toolMode == i);
    button("-", PANEL_X, 501, 42, 28);
    text("Radius " + radius, PANEL_X + 54, 504, 0.64);
    button("+", PANEL_X + 160, 501, 42, 28);
    text(toolHints[toolMode], PANEL_X, 539, 0.54, muted);
    button("Reset experiment", PANEL_X, 568, 202, 28);
    if (has_module("pixelworldEditor")) button("Material catalog", PANEL_X, 604, 202, 28);
    local inspect = cell == null ? "" : "   /   " + world.getMaterialNameAt(cell[0], cell[1]) +
                                      "   " + world.getTemperature(cell[0], cell[1]) + " C";
    text("Tick " + world.getTick() + "   /   Bodies " + (bodies.len() + fallingCount) + inspect, 24, 700, 0.62, accent);
    text(spillway == null ? "Drag to paint   /   Right erase   /   E blast" : "E blast the marked pier   /   W move source", 533, 700, 0.55, muted);
    if (showDiagnostics)
        text("Active chunks " + world.getActiveChunkCount() + " / " + world.getChunkCount(), PANEL_X, 680, 0.54, muted);
    if (has_module("ui")) ui.beginFrameAndRender();
};
