dofile("visuals.nut");
// Castle Forge — interactive mesh.castle showcase.
// R seed, 1/2 wall rings, 3/4 keep floors, D detail level.

persist castleSeed = 20260826
persist castleParts = []
persist castleCamera = null
persist rings = 2
persist floors = 4
persist detail = 2
persist castleYaw = 0.0
function castleParameter(result) {
    if (!result.ok) throw "Castle parameters: " + result.status.summary;
}

function rebuildCastle(seed, ringCount, keepFloors, quality) {
    local paramsResult = procgen.newParams();
    if (!paramsResult.ok) { castleBuildFailure(paramsResult.status.summary); return; }
    local p = paramsResult.value;
    local seeded = p.setSeed(seed);
    if (!seeded.ok) { castleBuildFailure(seeded.status.summary); return; }
    castleParameter(p.setFloat("width", 48.0));
    castleParameter(p.setFloat("depth", 40.0));
    castleParameter(p.setInt("rings", ringCount));
    castleParameter(p.setFloat("wallHeight", 6.0));
    castleParameter(p.setFloat("wallThickness", 1.8));
    castleParameter(p.setFloat("towerRadius", 3.2));
    castleParameter(p.setFloat("towerHeight", 9.0));
    castleParameter(p.setInt("towerSides", 12));
    castleParameter(p.setFloat("towerSpacing", 15.0));
    castleParameter(p.setFloat("gateWidth", 5.0));
    castleParameter(p.setInt("keepFloors", keepFloors));
    castleParameter(p.setFloat("stairWidth", 2.0));
    castleParameter(p.setFloat("stepHeight", 0.28));
    castleParameter(p.setInt("detail", quality));
    local buildResult = procgen.buildMesh("mesh.castle", p);
    if (!buildResult.ok) { castleBuildFailure(buildResult.status.summary); return; }
    local build = buildResult.value;
    local tints = {
        walls=[0.32,0.34,0.30], battlements=[0.43,0.44,0.39],
        towers=[0.29,0.32,0.29], gatehouses=[0.25,0.28,0.25],
        stairs=[0.28,0.27,0.23], keep=[0.37,0.35,0.30], courtyard=[0.38,0.30,0.22]
    };
    local candidate = [];
    for (local i = 0; i < build.getGroupCount(); ++i) {
        local component = build.copyGroup(i);
        if (component == null) continue;
        local meshResult = procgen.uploadMesh(component, gfx);
        if (!meshResult.ok) { castleBuildFailure(meshResult.status.summary); return; }
        candidate.append({ mesh = meshResult.value, name = build.getGroupName(i) });
    }
    foreach (i, asset in candidate) {
        while (castleParts.len() <= i) castleParts.append(eve.Renderable3D());
        local part = castleParts[i];
        local tint = asset.name in tints ? tints[asset.name] : [0.68,0.64,0.55];
        part.setVisible(true);
        part.setMesh(asset.mesh);
        part.setTint(tint[0], tint[1], tint[2], 1.0);
        part.setRoughness(0.92);
        part.setMetallic(0.01);
        part.setCastShadow(true);
        part.setReceiveShadow(true);
    }
    for (local i = candidate.len(); i < castleParts.len(); ++i) castleParts[i].setVisible(false);
    castleSeed = seed; rings = ringCount; floors = keepFloors; detail = quality;
    castleUpdateRoof();
}

function castleBuildFailure(message) {
    if (castleParts.len() == 0) throw "Castle generation: " + message;
    print("Castle generation preserved the previous mesh: " + message + "\n");
}

if (castleCamera == null) {
    castleCamera = eve.Camera3D();
    castleCamera.setActive(true);
}
// Default far plane is 100 m; a rotating keep with outer rings sits past that.
castleCamera.setEye(61.0, 44.0, -72.0);
castleCamera.setTarget(0.0, 7.0, 0.0);
castleCamera.setUp(0.0, 1.0, 0.0);
castleCamera.setFov(38.0);
castleCamera.setClipPlanes(0.5, 2000.0);
castleCamera.setAmbient(0.23, 0.25, 0.29);
castleCamera.setExposure(-0.3);
gfx.setDirectionalLight(-0.55, 1.0, -0.35, 1.0, 0.95, 0.84);
if (castleParts.len() == 0) {rebuildCastle(castleSeed, rings, floors, detail);castleBuildLandscape();}
gfx.setBackgroundColor(0.10, 0.14, 0.20, 1.0);
ui.beginBuild();ui.beginWindow("CASTLE FORGE","root");
ui.text("CASTLE FORGE / STONE & SLATE","title");ui.text("","stats");
ui.text("R reseed | 1/2 rings | 3/4 floors | D detail","help");
ui.text("Hold O to orbit","orbit");ui.end();ui.mountBuildAs("castle-hud");ui.select("castle-hud");
ui.setHostOverlay(true);ui.setHostPos(16.0,16.0,0.0,0.0);ui.setHostSize(470.0,150.0);


function eve_update(dt) {
    ui.select("castle-hud");ui.setText("stats","Seed "+castleSeed+" / rings "+rings+" / keep floors "+floors);
    // Keep the castle and its environment in one coordinate frame.
    if (keyboard.isDown("o")) castleYaw += dt*0.3;
    castleCamera.setEye(sin(2.44+castleYaw)*94.0,44.0,cos(2.44+castleYaw)*94.0);
    local seed = key_just_pressed("r") ? castleSeed + 1 : castleSeed;
    local ringCount = rings, keepFloors = floors;
    if (key_just_pressed("1") && ringCount > 1) --ringCount;
    if (key_just_pressed("2") && ringCount < 4) ++ringCount;
    if (key_just_pressed("3") && keepFloors > 1) --keepFloors;
    if (key_just_pressed("4") && keepFloors < 8) ++keepFloors;
    local quality = key_just_pressed("d") ? (detail + 1) % 3 : detail;
    if (seed != castleSeed || ringCount != rings || keepFloors != floors || quality != detail)
        rebuildCastle(seed, ringCount, keepFloors, quality);
}

function eve_render() { gfx.clear(); gfx.render3D(); ui.beginFrameAndRender(); }
