// Hold an arrow to move. Passing the beacon lights it; return home to reset.
local font = null, chinese = false;
gameState <- { position = 0.0, lit = false };

function resetStation() {
    gameState.position = 0.0;
    gameState.lit = false;
}

local reducedMotion = false;
local camera = null, controller = null, player = null, beacon = null, ground = null;

function makeMarker(r, g, b, metal, roughness) {
    local object = eve.Renderable3D();
    object.setMesh(gfx.newMeshSphere(32, 16));
    object.setTint(r, g, b, 1.0);
    object.setMetallic(metal);
    object.setRoughness(roughness);
    object.setCastShadow(true);
    object.setReceiveShadow(true);
    return object;
}

eve_init = function() {
    resetStation();
    gfx.setBackgroundColor(0.04, 0.08, 0.12, 1.0);
    local data = eve.Font().newFontDataFromFile("assets/fonts/StationHUD.otf", 24);
    font = gfx.newFont(data, " ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789%灯标已点亮前往信号站向右移动左返程回车复位语言减震切换英中");
    local mapping = gfx.setSceneToneMapping("aces");
    if (!mapping.ok) throw mapping.status.summary;
    gfx.setDirectionalLight(-0.4, 0.9, 0.3, 1.0, 0.95, 0.85);
    camera = eve.Camera3D();
    camera.setAmbient(0.23, 0.27, 0.32);
    camera.setExposure(0.75);
    camera.setBloom(0.08, 1.1);
    camera.setActive(true);
    controller = eve.CameraController();
    controller.setCamera(camera);
    controller.setMode("lockon");
    if (!controller.setLockOnFraming(1.0 * gfx.getWidth() / gfx.getHeight(), 0.25, 118.0))
        throw "Invalid third-person framing";
    if (!controller.setOcclusionOffsets(4.0, 3.0)) throw "Invalid camera obstruction offsets";
    controller.setTarget(0.0, 0.65, 0.0);
    controller.setSecondaryTarget(0.0, 1.2, 0.0);
    controller.setOffset(0.0, 3.0, 8.0);
    controller.setFov(52.0);
    controller.setSmooth(7.0);
    controller.setComposition(0.05, 0.04);
    controller.setCollisionEnabled(true);
    controller.setCollisionRadius(0.28);
    controller.setCollisionRecovery(6.0);
    ground = makeMarker(0.23, 0.28, 0.32, 0.05, 0.85);
    ground.setScale(8.0, 0.25, 3.0);
    player = makeMarker(0.18, 0.72, 0.85, 0.15, 0.42);
    player.setScale(0.45, 0.65, 0.45);
    beacon = makeMarker(0.9, 0.42, 0.08, 0.7, 0.3);
    beacon.setScale(0.35, 1.0, 0.35);
    beacon.setPosition(4.0, 0.8, 0.0);
};

eve_update = function(dt) {
    if (keyboard.pressCount("L") % 2 == 1) chinese = !chinese;
    if (keyboard.pressCount("Return") > 0) resetStation();
    if (keyboard.pressCount("M") % 2 == 1) reducedMotion = !reducedMotion;
    local wasLit = gameState.lit;
    local dx = 0.0;
    if (keyboard.isDown("Right")) dx += 1.0;
    if (keyboard.isDown("Left")) dx -= 1.0;
    gameState.position += dx * dt * 0.6;
    if (gameState.position >= 1.0) {
        gameState.position = 1.0;
        gameState.lit = true;
    } else if (gameState.position <= 0.0) {
        resetStation();
    }
    local x = gameState.position * 4.0;
    player.setPosition(x, 0.65, 0.0);
    controller.setTarget(x, 0.65, 0.0);
    controller.setSecondaryTarget(x, 1.2, 0.0);
    if (gameState.lit && !wasLit && !reducedMotion) {
        controller.addImpulse(0.04, 0.2, 0.16, 1);
        controller.addFovImpulse(0.8, 0.18);
    }
    controller.update(dt);
    beacon.setTint(0.9, gameState.lit ? 0.86 : 0.42, 0.08, 1.0);
};

eve_render = function() {
    gfx.clear();
    gfx.render3D();
    local title = chinese ? (gameState.lit ? "灯标已点亮" : "前往信号站") :
                            (gameState.lit ? "Beacon active" : "Reach the beacon");
    local progress = format("%d%%", (100.0 * gameState.position).tointeger());
    local move = chinese ? "向右移动   向左返程" : "Right to move   Left to return";
    local reset = chinese ? "回车复位   L 语言" : "Enter to reset   L Language";
    local width = font.getWidth(title) + font.getWidth("   " + progress);
    local hintWidth = font.getWidth(move) * 0.8;
    if (width < hintWidth) width = hintWidth;
    hintWidth = font.getWidth(reset) * 0.8;
    if (width < hintWidth) width = hintWidth;
    gfx.drawSolidRect(12.0, 12.0, width + 32.0, 112.0, 0.03, 0.06, 0.09, 1.0);
    gfx.drawText(font, title + "   " + progress, 26.0, 18.0, 1.0, 1.0, 1.0, 1.0, 1.0);
    gfx.drawText(font, move, 26.0, 57.0, 0.85, 0.93, 0.96, 1.0, 0.8);
    gfx.drawText(font, reset, 26.0, 87.0, 0.85, 0.93, 0.96, 1.0, 0.8);
};
