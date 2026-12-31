// DAY / NIGHT CYCLE — demonstrates the EVEngine DayNight module: a solar orbit
// that drives the sun direction, a procedural skybox (IBL env) that rotates
// with the sun, and switchable night lighting systems (moonlight, starlight,
// fire, fireflies).
//
// Controls
//   Space   : pause / resume time
//   F       : toggle fireflies
//   L       : toggle moonlight
//   M       : toggle fire
//   Up/Down : speed up / slow down the clock
//   Left    : reset to solar noon

persist uiReady = false
persist camAngle = 0.0
persist autoOrbit = false
persist props = []
persist clouds = null

// Firefly spawn ring around the campfire.
fireflies <- [];
for (local i = 0; i < 6; ++i) {
    local a = i * 0.5236;  // ~30° apart
    fireflies.push([math.polarX(3.0, a), 0.8 + (i % 2) * 0.5, math.polarY(3.0, a)]);
}

function buildProp(meshes, kind, x, z) {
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
        canopy.setTint(0.035, 0.18, 0.065, 1.0);
        canopy.setRoughness(0.85);
        props.push(canopy);
    } else if (kind == "pillar") {
        root.setMesh(meshes.pillar);
        root.setPosition(x, 1.0, z);
        root.setScale(0.6, 2.0, 0.6);
        root.setTint(0.24, 0.21, 0.17, 1.0);
        root.setRoughness(0.6);
        root.setMetallic(0.05);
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
    local meshes = {
        trunk = gfx.newMeshCylinder(10, 1, true),
        canopy = gfx.newMeshSphere(20, 12),
        pillar = gfx.newMeshCylinder(16, 1, true),
        rock = gfx.newMeshSphere(12, 8)
    };
    local ground = eve.Renderable3D();
    ground.setMesh(gfx.newMeshCylinder(48, 1, true));
    ground.setPosition(0.0, 0.0, 0.0);
    ground.setScale(30.0, 0.06, 30.0);
    ground.setTint(0.055, 0.095, 0.045, 1.0);
    ground.setRoughness(0.95);
    ground.setReceiveShadow(true);
    props.push(ground);

    buildProp(meshes, "tree", -7.0, -4.0);
    buildProp(meshes, "tree", -6.0, 3.0);
    buildProp(meshes, "tree", 8.0, -3.0);
    buildProp(meshes, "tree", 5.0, 6.0);
    buildProp(meshes, "pillar", 0.0, -8.0);
    buildProp(meshes, "pillar", 3.0, 8.0);
    buildProp(meshes, "pillar", -9.0, 6.0);
    buildProp(meshes, "rock", -3.0, 5.0);
    buildProp(meshes, "rock", 7.0, 5.0);
    buildProp(meshes, "rock", -1.0, -9.0);
    for(local i=0;i<12;++i) {
        local a=i*0.523599;
        buildProp(meshes, "rock",math.polarX(1.8,a),math.polarY(1.8,a));
        local stone=props[props.len()-1];stone.setScale(0.45,0.35,0.55);
    }
    local logMesh = gfx.newMeshCylinder(8, 1, true);
    for(local i=0;i<4;++i) {
        local log=eve.Renderable3D();log.setMesh(logMesh);
        log.setPosition((i%2)*0.5-0.25,0.25,(i/2)*0.5-0.25);
        log.setScale(0.25,0.5,0.25);log.setTint(0.08,0.035,0.018,1.0);props.push(log);
    }

}

function buildPanel() {
    ui.setTheme("dark");
    ui.setNavKeyboard(true);
    ui.beginBuild();
    ui.beginWindow("DAY / NIGHT", "root");
    ui.text("Time of day", "h1");
    ui.text("", "clock");
    ui.text("", "sunElev");
    ui.text("Night lighting", "h1");
    ui.text("Moonlight (L)", "moon");
    ui.text("Fireflies (F)", "flies");
    ui.text("Fire (M)", "fire");
    ui.text("Starlight", "stars");
    ui.text("Space: pause • Up/Down: speed", "hint");
    ui.end();
    if (!ui.mountBuildAs("panel") || !ui.select("panel")) throw "Day/night panel mount failed";
    ui.setHostOverlay(true);
    ui.setHostPos(18.0, 18.0, 0.0, 0.0);
    ui.setHostSize(300.0, 400.0);
    uiReady = true;
}

eve_init = function() {
    cycleCamera <- eve.Camera3D();
    cycleCamera.setEye(12.0, 9.0, 18.0);
    cycleCamera.setTarget(0.0, 2.5, 0.0);
    cycleCamera.setFov(55.0);
    cycleCamera.setClipPlanes(0.1,500.0);
    cycleCamera.setExposure(-0.7);

    buildScene();
    if (!uiReady) buildPanel();

    // Configure the cycle.
    daynight.init(gfx);
    daynight.setTimeOfDay(17.0);         // golden hour showcases warm cloud scattering
    daynight.setSpeed(0.35);
    daynight.setPaused(true);
    daynight.setFirePosition(0.0, 0.6, 0.0);
    foreach (f in fireflies) {
        daynight.addFirefly(f[0], f[1], f[2]);
    }
    daynight.setNightLight("moonlight", true);
    daynight.setNightLight("starlight", true);
    daynight.setNightLight("fire", true);
    daynight.setNightLight("fireflies", true);
    daynight.setSkyboxEnabled(true);

    // Render a bounded cloud deck from the same sun direction/color as DayNight.
    local rc = gfx.getRenderControl();
    local enabled = rc.requestFeature("gbuffer", true);
    if (!enabled.ok) throw enabled.status.summary;
    rc.compile();
    clouds = gfx.newVolumetric();
    clouds.setMode("cloud");
    clouds.setQuality("high");
    clouds.setCloudLayer(30.0, 80.0);
    clouds.setCloudCoverage(0.46);
    clouds.setCloudDensity(0.12);
    clouds.setCloudScale(28.0);
    clouds.setCloudWind(0.7, 0.22);
};

eve_update = function(dt) {
    if (key_just_pressed("o")) autoOrbit = !autoOrbit;
    if (autoOrbit) camAngle += dt * 0.18;
    local eyeX = autoOrbit ? math.polarX(17.0, camAngle) : 12.0;
    local eyeY = autoOrbit ? 5.0 : 9.0;
    local eyeZ = autoOrbit ? math.polarY(17.0, camAngle) : 18.0;
    cycleCamera.setEye(eyeX, eyeY, eyeZ);

    // Hotkeys.
    if (key_just_pressed("space")) daynight.setPaused(!daynight.isPaused());
    if (key_just_pressed("l")) daynight.setNightLight("moonlight", !daynight.isNightLight("moonlight"));
    if (key_just_pressed("f")) daynight.setNightLight("fireflies", !daynight.isNightLight("fireflies"));
    if (key_just_pressed("m")) daynight.setNightLight("fire", !daynight.isNightLight("fire"));
    if (keyboard.isDown("up")) daynight.setSpeed(daynight.getSpeed() + dt * 2.0);
    if (keyboard.isDown("down")) {
        local slower = daynight.getSpeed() - dt * 2.0;
        daynight.setSpeed(slower > 0.0 ? slower : 0.0);
    }
    if (key_just_pressed("left")) daynight.setTimeOfDay(12.0);

    daynight.update(dt, gfx);

    clouds.setCamera(eyeX, eyeY, eyeZ,
        0.0, 2.5, 0.0, 0.0, 1.0, 0.0, 55.0, config.width.tofloat() / config.height, 0.1, 500.0);
    clouds.setLightDirection(daynight.getSunDirX(), daynight.getSunDirY(), daynight.getSunDirZ());
    clouds.setCloudLightColor(daynight.getSunR()*0.35, daynight.getSunG()*0.35, daynight.getSunB()*0.35);
    clouds.setTime(daynight.getTimeOfDay() * 12.0);

    // Feed the module's ambient / sky into the camera each frame.
    cycleCamera.setAmbient(daynight.getAmbientR(), daynight.getAmbientG(), daynight.getAmbientB());

    // Refresh the status panel.
    if (uiReady) {
        ui.select("panel");
        ui.setText("clock", "Clock: " + format("%.1f h", daynight.getTimeOfDay())
            + (daynight.isPaused() ? " (paused)" : ""));
        ui.setText("sunElev", "Sun elev: " + format("%.0f°", daynight.getSunElevation())
            + (daynight.isNight() ? "  NIGHT" : ""));
        ui.setText("moon", "Moonlight: " + (daynight.isNightLight("moonlight") ? "ON" : "off"));
        ui.setText("flies", "Fireflies: " + (daynight.isNightLight("fireflies") ? "ON" : "off"));
        ui.setText("fire", "Fire: " + (daynight.isNightLight("fire") ? "ON" : "off"));
        ui.setText("stars", "Starlight: " + (daynight.isNightLight("starlight") ? "ON" : "off"));
    }
};

eve_render = function() {
    gfx.clear();
    gfx.render3D();
    local gbuffer = gfx.getRenderControl().getGBuffer();
    if (gbuffer.isValid()) clouds.renderClouds(gfx, gbuffer.getDepthTexture());
    ui.beginFrameAndRender();
};
