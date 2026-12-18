// TrueType glyph atlases are built once; all glow passes render the same text.
local neonTime = 0.0;
local neonShader = null;
local titleWidth = 0.0;
local fontModule = null;
local titleData = null;
local captionData = null;
local titleFont = null;
local captionFont = null;
local glowSamples = [];
local titleScale = 1.0;
local titleX = 0.0;
local captionX = 0.0;

function glowingText(font, text, x, y, scale) {
    // The custom fragment shader samples the real font atlas for every pass.
    gfx.setFont(font);
    foreach (s in glowSamples) {
        gfx.print(text, x + s.x, y + s.y, 1.0, 1.0, 1.0, s.alpha, scale);
    }
    gfx.print(text, x, y, 1.0, 1.0, 1.0, 1.0, scale);
}

eve_init = function() {
    neonTime = 0.0;
    gfx.setBackgroundColor(0.012, 0.016, 0.029, 1.0);
    fontModule = eve.Font();
    titleData = fontModule.newFontDataFromFile(config.fontPath, 144);
    captionData = fontModule.newFontDataFromFile(config.fontPath, 28);
    assert(titleData != null && captionData != null, "Neon font must load");
    assert(titleData.hasGlyphs(config.neonText), "Font is missing a neonText glyph");
    assert(captionData.hasGlyphs(config.neonCaption), "Font is missing a neonCaption glyph");
    titleFont = gfx.newFont(titleData, config.neonText);
    captionFont = gfx.newFont(captionData, config.neonCaption);
    assert(titleFont != null && captionFont != null, "Neon glyph atlases must load");
    // Measure the string with the font; long titles shrink to fit the sign.
    titleWidth = titleData.getWidth(config.neonText);
    titleScale = titleWidth > 620.0 ? 620.0 / titleWidth : 1.0;
    titleX = (960.0 - titleData.getWidth(config.neonText) * titleScale) * 0.5;
    captionX = (960.0 - captionData.getWidth(config.neonCaption)) * 0.5;
    neonShader = gfx.newShaderFromSpvFile("shaders/neon.frag.spv");
    assert(neonShader != null, "Neon fragment shader must load");
    foreach (name in ["time", "textLeft", "textWidth"]) neonShader.declareFloat(name);
    neonShader.sendFloat("textLeft", titleX);
    neonShader.sendFloat("textWidth", titleWidth * titleScale);
    glowSamples.clear();
    foreach (ring in [[4.0, 12, 0.08], [9.0, 20, 0.035],
                     [16.0, 28, 0.016], [26.0, 36, 0.008]]) {
        for (local i = 0; i < ring[1]; ++i) {
            local angle = i * 6.28318530718 / ring[1];
            glowSamples.append({x = cos(angle) * ring[0], y = sin(angle) * ring[0], alpha = ring[2]});
        }
    }
    if ("dev" in eve) {
        eve.dev.ai.setVisible(false);
        eve.dev.console.setVisible(false);
    }
    print("NEON ready: TrueType font + cyan/pink gradient, light sweep and electrical shimmer\n");
};

eve_update = function(dt) {
    neonTime += dt;
};

eve_render = function() {
    gfx.setShader(null);
    gfx.clear();
    for (local row = 0; row < 12; ++row) {
        for (local col = -1; col < 9; ++col) {
            gfx.drawSolidRect(col * 128.0 + (row % 2) * 64.0, row * 52.0,
                124.0, 48.0, 0.026, 0.032, 0.049, 1.0);
        }
    }
    gfx.drawSolidRect(120.0, 148.0, 720.0, 300.0, 0.009, 0.013, 0.023, 0.94);
    // Set uniforms once: both font batches share this shader and coordinate space.
    neonShader.sendFloat("time", neonTime);
    gfx.setShader(neonShader);
    glowingText(titleFont, config.neonText, titleX, 202.0, titleScale);
    glowingText(captionFont, config.neonCaption, captionX, 365.0, 1.0);
    gfx.setShader(null);
    // The host draws debug overlays after eve_render; start their UI frame here.
    ui.beginFrameAndRender();
};
