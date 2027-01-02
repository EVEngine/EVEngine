// WEATHER LAB 鈥?a small 3D diorama that demonstrates the EVEngine weather
// module: rain, snow, lightning, wind and the storm mood (sky / fog / sun).
//
// Controls:
//   鈥?Panel buttons or keys 1..8  鈥?pick a preset
//   鈥?Space  /  "Cycle" button     鈥?auto-loop through every weather
//   鈥?S      /  "Strike" button    鈥?force a lightning bolt
//   鈥?Sliders tune intensity + wind live
//   鈥?Camera auto-orbits the diorama

persist uiReady = false
persist preset = "rain"
persist camAngle = 0.0
persist autoOrbit = false
persist autoCycle = false
persist cycleTimer = 0.0
persist props = []
persist weatherGround = null
persist puddles = []
persist strikeWasDown = false


presetOrder <- ["clear", "drizzle", "rain", "storm", "snow", "fog", "wind", "blizzard"];

presets <- {
    clear   = { intensity = 0.0,  wind = 1.5, dir = 0.0,  sky = [0.45, 0.53, 0.62], sun = 1.0,  fog = [0.55, 0.58, 0.62], fogD = 0.0015, lightning = false }
    drizzle = { intensity = 0.25, wind = 4.0, dir = 20.0, sky = [0.40, 0.46, 0.55], sun = 0.8, fog = [0.52, 0.54, 0.56], fogD = 0.006,  lightning = false }
    rain    = { intensity = 0.65, wind = 7.0, dir = 35.0, sky = [0.34, 0.39, 0.47], sun = 0.5, fog = [0.45, 0.48, 0.51], fogD = 0.012,  lightning = false }
    storm   = { intensity = 0.9,  wind = 13.0, dir = 55.0, sky = [0.22, 0.26, 0.32], sun = 0.25, fog = [0.30, 0.32, 0.36], fogD = 0.02,   lightning = true }
    snow    = { intensity = 0.75, wind = 1.2,  dir = 10.0, sky = [0.62, 0.68, 0.74], sun = 0.7, fog = [0.72, 0.76, 0.80], fogD = 0.01,   lightning = false }
    wind    = { intensity = 0.7, wind = 9.0, dir = 70.0, sky = [0.52, 0.61, 0.70], sun = 0.85, fog = [0.64, 0.68, 0.70], fogD = 0.004, lightning = false }
    blizzard = { intensity = 1.0, wind = 13.0, dir = 60.0, sky = [0.52, 0.59, 0.66], sun = 0.45, fog = [0.72, 0.77, 0.82], fogD = 0.055, lightning = false }
    fog     = { intensity = 0.0,  wind = 1.0,  dir = 0.0,  sky = [0.45, 0.47, 0.50], sun = 0.4, fog = [0.60, 0.62, 0.65], fogD = 0.05,   lightning = false }
};

camera <- null;
sceneFog <- null;
weatherTime <- 0.0;
lastFrameWasDown <- false;

function buildProp(kind, x, z, meshes) {
    local root = eve.Renderable3D();
    if (kind == "tree") {
        root.setMesh(meshes.trunk);
        root.setPosition(x, 0.6, z);
        root.setScale(0.5, 1.2, 0.5);
        root.setTint(0.30, 0.22, 0.15, 1.0);
        root.setRoughness(0.9);

        local canopy = eve.Renderable3D();
        canopy.setMesh(meshes.canopy);
        canopy.setPosition(x, 2.2, z);
        canopy.setScale(1.4, 1.0, 1.4);
        canopy.setTint(0.20, 0.45, 0.22, 1.0);
        canopy.setRoughness(0.85);
        props.push(canopy);
    } else if (kind == "pillar") {
        root.setMesh(meshes.pillar);
        root.setPosition(x, 1.0, z);
        root.setScale(0.6, 2.0, 0.6);
        root.setTint(0.62, 0.58, 0.54, 1.0);
        root.setRoughness(0.6);
        root.setMetallic(0.05);

        local cap = eve.Renderable3D();
        cap.setMesh(meshes.cap);
        cap.setPosition(x, 2.1, z);
        cap.setScale(0.8, 0.25, 0.8);
        cap.setTint(0.55, 0.52, 0.48, 1.0);
        props.push(cap);
    } else if (kind == "rock") {
        root.setMesh(meshes.rock);
        root.setPosition(x, 0.4, z);
        root.setScale(0.8, 0.8, 0.8);
        root.setTint(0.45, 0.42, 0.38, 1.0);
        root.setRoughness(0.95);
    }
    root.setReceiveShadow(true);
    props.push(root);
}

function buildScene() {
    local ground = eve.Renderable3D();
    weatherGround = ground;
    ground.setMesh(gfx.newMeshCylinder(48, 1, true));
    ground.setPosition(0.0, 0.0, 0.0);
    ground.setScale(30.0, 0.06, 30.0);
    ground.setTint(0.28, 0.34, 0.25, 1.0);
    ground.setRoughness(0.95);
    ground.setReceiveShadow(true);
    props.push(ground);

    local meshes = {trunk=gfx.newMeshCylinder(10, 1, true), canopy=gfx.newMeshSphere(20, 12),
        pillar=gfx.newMeshCylinder(16, 1, true), cap=gfx.newMeshSphere(16, 8), rock=gfx.newMeshSphere(12, 8)};
    buildProp("tree", -7.0, -4.0, meshes);
    buildProp("tree", -6.0, 3.0, meshes);
    buildProp("tree", 8.0, -3.0, meshes);
    buildProp("tree", 5.0, 6.0, meshes);
    buildProp("pillar", 0.0, -8.0, meshes);
    buildProp("pillar", 3.0, 8.0, meshes);
    buildProp("pillar", -9.0, 6.0, meshes);
    buildProp("rock", -3.0, 5.0, meshes);
    buildProp("rock", 7.0, 5.0, meshes);
    buildProp("rock", -1.0, -9.0, meshes);
    local slabMesh=gfx.newMeshCube(1.0);
    for(local i=0;i<7;++i) {
        local slab=eve.Renderable3D();slab.setMesh(slabMesh);
        slab.setPosition(-5.0+i*1.5,0.12,1.0);slab.setScale(1.3,0.15,1.8);
        slab.setTint(0.16,0.18,0.20,1.0);slab.setRoughness(0.5);props.push(slab);
    }
    local puddleMesh=gfx.newMeshSphere(20,8);
    for(local i=0;i<4;++i) {
        local puddle=eve.Renderable3D();puddle.setMesh(puddleMesh);
        puddle.setPosition(-4.0+i*2.8,0.09,-1.8+(i%2)*5.0);puddle.setScale(2.0,0.025,1.2);
        puddle.setTint(0.018,0.07,0.10,1.0);puddle.setRoughness(0.05);puddle.setMetallic(0.3);
        props.push(puddle);puddles.push(puddle);
    }

}

function syncSliders() {
    local p = presets[preset];
    if (!uiReady) return;
    ui.select("panel");
    ui.setValue("intensity", p.intensity);
    ui.setValue("wind", p.wind);
    ui.setValue("winddir", p.dir);
}

function updateHud() {
    if (!uiReady) return;
    local p = presets[preset];
    ui.select("hud");
    ui.setText("hudPreset", "Preset:  " + preset);
    ui.setText("hudIntensity", "Intensity:  " + (p.intensity * 100).tointeger() + "%");
    ui.setText("hudWind", "Wind:  " + p.wind + " m/s @ " + p.dir + "\u00B0");
    ui.setText("hudFx", (p.lightning ? "Lightning:  ON" : "Lightning:  off") +
                        " | Cycle: " + (autoCycle ? "ON" : "off"));
}

function applyPreset() {
    local p = presets[preset];
    weather.setPreset(preset);
    if(weatherGround!=null) {
        local wet=preset=="rain" || preset=="storm" || preset=="drizzle";
        local snowy=preset=="snow" || preset=="blizzard";
        weatherGround.setRoughness(wet?0.14:0.9);
        weatherGround.setTint(snowy?0.6:(wet?0.055:0.12),snowy?0.67:(wet?0.075:0.17),snowy?0.72:(wet?0.085:0.10),1.0);
        foreach(puddle in puddles) puddle.setVisible(wet);
    }
    weather.setIntensity(p.intensity);
    weather.setWindSpeed(p.wind);
    weather.setWindDirection(p.dir);
    weather.setLightningEnabled(p.lightning);
    weather.setSkyColor(p.sky[0], p.sky[1], p.sky[2]);
    weather.setSunIntensity(p.sun);
    weather.setFogColor(p.fog[0], p.fog[1], p.fog[2]);
    weather.setFogDensity(p.fogD);
    syncSliders();
    updateHud();
}

function buildPanel() {
    ui.setTheme("dark");
    ui.setScale(1.2);
    ui.setNavKeyboard(true);

    ui.beginBuild();
    ui.beginWindow("WEATHER LAB", "root");
    ui.text("Presets", "h1");
    ui.button("1  Clear", "pClear");
    ui.setItemSize(100.0, 0.0);
    ui.sameLine("");
    ui.button("2  Drizzle", "pDrizzle");
    ui.button("3  Rain", "pRain");
    ui.setItemSize(100.0, 0.0);
    ui.sameLine("");
    ui.button("4  Storm", "pStorm");
    ui.button("5  Snow", "pSnow");
    ui.setItemSize(100.0, 0.0);
    ui.sameLine("");
    ui.button("6  Fog", "pFog");
    ui.button("7  Wind", "pWind");
    ui.setItemSize(100.0, 0.0);
    ui.sameLine("");
    ui.button("8  Blizzard", "pBlizzard");
    ui.text("Control", "h2");
    ui.slider("Density", presets[preset].intensity, 0.0, 1.0, "intensity");
    ui.slider("Speed", presets[preset].wind, 0.0, 20.0, "wind");
    ui.slider("Dir", presets[preset].dir, 0.0, 360.0, "winddir");
    ui.button("Strike lightning (S)", "strike");
    ui.button("Cycle all (Space)", "cycle");
    ui.text("Space: cycle | S: strike", "hint");
    ui.end();
    if (!ui.mountBuildAs("panel")) throw "Weather panel mount failed";
    ui.select("panel");
    ui.setHostOverlay(true);
    ui.setHostPos(1010.0, 12.0, 0.0, 0.0);
    ui.setHostSize(250.0, 470.0);

    ui.beginBuild();
    ui.beginWindow("Weather", "hudroot");
    ui.text("Preset", "hudPreset");
    ui.text("Intensity", "hudIntensity");
    ui.text("Wind", "hudWind");
    ui.text("FX", "hudFx");
    ui.end();
    if (!ui.mountBuildAs("hud")) throw "Weather HUD mount failed";
    ui.select("hud");
    ui.setHostOverlay(true);
    ui.setHostPos(20.0, 20.0, 0.0, 0.0);
    ui.setHostSize(280.0, 180.0);

    uiReady = true;
}

eve_init = function() {
    gfx.setBackgroundColor(0.35, 0.42, 0.5, 1.0);
    camera = eve.Camera3D();
    camera.setEye(17.0, 7.5, 0.0);
    camera.setTarget(0.0, 1.0, 0.0);
    camera.setFov(55.0);
    camera.setActive(true);
    camera.setAmbient(0.35, 0.4, 0.45);
    gfx.setDirectionalLight(-0.4, 0.75, 0.5, 1.0, 0.95, 0.88);

    sceneFog = gfx.newVolumetric();
    sceneFog.setMode("fog");
    sceneFog.setFogHeight(0.0);
    sceneFog.setFogHeightFalloff(0.04);
    sceneFog.setFogStart(2.0);
    sceneFog.setFogEnd(90.0);
    sceneFog.setFogNoise(0.12);
    gfx.getRenderControl().enable("gbuffer");
    buildScene();
    if (!uiReady) buildPanel();
    applyPreset();
    };

eve_update = function(dt) {
    local cycleWasEnabled = autoCycle;
    if (autoOrbit) {
        camAngle += dt * 0.22;
        local r = 17.0;
        camera.setEye(math.polarX(r, camAngle), 7.5, math.polarY(r, camAngle));
    }

    // Preset hotkeys 1..8.
    local keys = ["1", "2", "3", "4", "5", "6", "7", "8"];
    foreach (k in keys) {
        if (keyboard.isDown(k)) {
            local idx = k.tointeger() - 1;
            if (idx >= 0 && idx < presetOrder.len() && preset != presetOrder[idx]) {
                preset = presetOrder[idx];
                applyPreset();
            }
        }
    }

    // Space toggles the auto-cycle; S strikes a bolt (edge-triggered).
    local space = keyboard.isDown("Space");
    if (space && !lastFrameWasDown) autoCycle = !autoCycle;
    lastFrameWasDown = space;

    if (keyboard.isDown("s") || keyboard.isDown("S")) {
        if (!strikeWasDown) weather.strike();
        strikeWasDown = true;
    } else {
        strikeWasDown = false;
    }

    // Auto-cycle through every weather preset.
    if (autoCycle) {
        cycleTimer -= dt;
        if (cycleTimer <= 0.0) {
            local idx = 0;
            foreach (i, name in presetOrder) {
                if (name == preset) { idx = i; break; }
            }
            preset = presetOrder[(idx + 1) % presetOrder.len()];
            applyPreset();
            cycleTimer = 6.0;
        }
    }

    local clicked = ui.consumeClick();
    local needApply = false;
    while (clicked != "") {
        if (clicked == "panel/pClear") { preset = "clear"; needApply = true; }
        else if (clicked == "panel/pDrizzle") { preset = "drizzle"; needApply = true; }
        else if (clicked == "panel/pRain") { preset = "rain"; needApply = true; }
        else if (clicked == "panel/pStorm") { preset = "storm"; needApply = true; }
        else if (clicked == "panel/pSnow") { preset = "snow"; needApply = true; }
        else if (clicked == "panel/pWind") { preset = "wind"; needApply = true; }
        else if (clicked == "panel/pBlizzard") { preset = "blizzard"; needApply = true; }
        else if (clicked == "panel/pFog") { preset = "fog"; needApply = true; }
        else if (clicked == "panel/strike") weather.strike();
        else if (clicked == "panel/cycle") autoCycle = !autoCycle;
        clicked = ui.consumeClick();
    }
    if (needApply) applyPreset();

    local changed = ui.consumeChange();
    local hadSliderChange = false;
    while (changed != "") {
        ui.select("panel");
        if (changed == "panel/intensity") {
            local value = ui.getValue("intensity");
            weather.setIntensity(value);
            presets[preset].intensity = value;
            hadSliderChange = true;
        } else if (changed == "panel/wind") {
            local value = ui.getValue("wind");
            weather.setWindSpeed(value);
            presets[preset].wind = value;
            hadSliderChange = true;
        } else if (changed == "panel/winddir") {
            local value = ui.getValue("winddir");
            weather.setWindDirection(value);
            presets[preset].dir = value;
            hadSliderChange = true;
        }
        changed = ui.consumeChange();
    }
    if (cycleWasEnabled != autoCycle || hadSliderChange) updateHud();

    weather.update(dt, gfx);
    local ambient = weather.getAmbientBrightness()*0.55;
    camera.setAmbient(ambient, ambient, ambient);

    weatherTime += dt;
    local width = gfx.getWidth(), height = gfx.getHeight();
    if (width > 0 && height > 0) {
        sceneFog.setCamera(camera.getEyeX(), camera.getEyeY(), camera.getEyeZ(),
            camera.getTargetX(), camera.getTargetY(), camera.getTargetZ(), 0.0, 1.0, 0.0,
            camera.getFov(), width.tofloat()/height, camera.getNearClip(), camera.getFarClip());
    }
    sceneFog.setFogColor(weather.getFogColorR(), weather.getFogColorG(), weather.getFogColorB());
    sceneFog.setDensity(weather.getFogDensity());
    sceneFog.setTime(weatherTime);
};

eve_render = function() {
    gfx.clear();
    gfx.render3D();
    sceneFog.applyFog(gfx, gfx.getRenderControl().getGBuffer().getDepthTexture());
    ui.beginFrameAndRender();
};
