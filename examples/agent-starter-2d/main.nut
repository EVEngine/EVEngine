// Hold an arrow to move. Passing the beacon lights it; return home to reset.
local font = null, chinese = false;
gameState <- { position = 0.0, lit = false };

function resetStation() {
    gameState.position = 0.0;
    gameState.lit = false;
}

eve_init = function() {
    resetStation();
    gfx.setBackgroundColor(0.04, 0.08, 0.12, 1.0);
    local data = eve.Font().newFontDataFromFile("assets/fonts/StationHUD.otf", 24);
    font = gfx.newFont(data, " ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789%灯标已点亮前往信号站向右移动左返程回车复位语言减震切换英中");
};

eve_update = function(dt) {
    if (keyboard.pressCount("L") % 2 == 1) chinese = !chinese;
    if (keyboard.pressCount("Return") > 0) resetStation();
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
};

eve_render = function() {
    gfx.clear();
    local span = config.width - 120.0;
    local y = config.height * 0.55;
    gfx.drawSolidRect(50.0, y, span, 3.0, 0.34, 0.49, 0.56, 1.0);
    gfx.drawSolidRect(50.0 + span, y - 42.0, 20.0, 45.0, 0.9, gameState.lit ? 0.86 : 0.42, 0.08, 1.0);
    gfx.drawSolidRect(50.0 + span * gameState.position, y - 24.0, 22.0, 24.0, 0.18, 0.72, 0.85, 1.0);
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
