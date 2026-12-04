// Urban Lab — interactive showcase of the "mesh.urban" / "urban.parcels" procgen
// algorithms, a conversion of the Eurographics 2024 paper
// "Hierarchical Co-generation of Parcels and Streets in Urban Modeling"
// (Chen, Song, Ortner — CGF 43(2), 10.1111/cgf.15053).
//
// The pipeline: hierarchical binary partitioning with streamline candidates
// (cross field + hyperstreamline tracing), the quality metric of Eq. (2),
// short-edge removal, reachability-driven street generation (I/L-shaped access +
// turn-aware Dijkstra) and a global geometric optimization (Eq. (3)).
//
// Controls:
//   R        new random seed
//   1..4     land preset: rect / triangle / ellipse / L
//   P        street pattern: default / loop / culdesac / tree
//   O        toggle geometric optimization
//   [ / ]    target parcel count -/+ 32
//   - / =    min parcel area -/+ 1
//   E        toggle flat plan / detailed buildings
//   L        toggle overhead parcel plan view

persist urbanSeed = 20260823
persist landPreset = "rect"
persist streetPattern = "default"
persist doOptimize = true
persist targetParcels = 68
persist minParcelArea = 4.0
persist extrude = 7.5
persist cityMesh = null
persist cityObject = null
persist cityCamera = null
persist cityYaw = 55.0
persist cityOrbit = false
persist cityDist = 135.0
persist cityUiReady = false
persist cityGround = null
persist showGrid = false
persist patterns = ["default", "loop", "culdesac", "tree"]
persist patternIndex = 0

function checked(result, operation) {
    if (!result.ok) throw "urban: " + operation + ": " + result.status.summary;
    return result.value;
}

function regenerate() {
    local p = checked(procgen.newParams(), "parameters");
    checked(p.setSeed(urbanSeed), "parameter");
    checked(p.setString("land", landPreset), "parameter");
    checked(p.setFloat("landWidth", 100.0), "parameter");
    checked(p.setFloat("landHeight", 60.0), "parameter");
    checked(p.setFloat("minParcelArea", minParcelArea), "parameter");
    checked(p.setInt("targetParcels", targetParcels), "parameter");
    checked(p.setString("streetPattern", streetPattern), "parameter");
    checked(p.setInt("optimize", doOptimize ? 1 : 0), "parameter");
    checked(p.setFloat("streetWidth", 2.8), "parameter");
    checked(p.setFloat("extrude", extrude), "parameter");
    checked(p.setFloat("parcelInset", 2.0), "parameter");
    checked(p.setBool("presentationDetails", true), "parameter");
    checked(p.setFloat("heightVariation", 0.65), "parameter");
    checked(p.setBool("vertexColors", true), "parameter");

    local meshResult = procgen.generateMesh("mesh.urban", p, gfx);
    checked(meshResult, "city mesh");
    // Use the actual land parcel footprint, including non-rectangular presets.
    checked(p.setBool("presentationDetails", false), "parameter");
    checked(p.setFloat("extrude", 0.0), "parameter");
    checked(p.setFloat("parcelInset", 0.0), "parameter");
    checked(p.setFloat("heightVariation", 0.0), "parameter");
    checked(p.setBool("vertexColors", false), "parameter");
    local groundResult = procgen.generateMesh("mesh.urban", p, gfx);
    if (!groundResult.ok) throw "urban ground: " + groundResult.status.summary;
    cityMesh = meshResult.value;
    if (cityObject == null) {
        cityObject = eve.Renderable3D();
        cityObject.setPosition(0.0, 0.0, 0.0);
        cityObject.setTint(1.0, 1.0, 1.0, 1.0);
        cityObject.setRoughness(0.72);
        cityObject.setCastShadow(true);
    }
    cityObject.setMesh(cityMesh);

    if (cityGround == null) cityGround = eve.Renderable3D();
    cityGround.setMesh(groundResult.value);
    cityGround.setPosition(0.0,-0.05,0.0);
    cityGround.setTint(0.025,0.035,0.045,1.0);
    cityGround.setCastShadow(false);
    cityGround.setRoughness(0.95);


    if(cityUiReady) ui.setText("stats", "Seed " + urbanSeed + " / " + landPreset + " / " + streetPattern);
}

if (cityCamera == null) {
    cityCamera = eve.Camera3D();
    cityCamera.setEye(0.0, 40.0, 150.0);
    cityCamera.setTarget(50.0, 0.0, 30.0);
    cityCamera.setUp(0.0, 1.0, 0.0);
    cityCamera.setFov(42.0);
    // The orbit is 150 units away; the default far plane is only 100.
    cityCamera.setClipPlanes(0.1, 500.0);
    cityCamera.setAmbient(0.18, 0.22, 0.26);
    cityCamera.setActive(true);
    gfx.setDirectionalLight(-0.5, 0.9, 0.45, 1.05, 0.97, 0.82);
}
if (cityMesh == null) regenerate();
gfx.setBackgroundColor(0.028, 0.045, 0.055, 1.0);

function eve_update(dt) {
    if(cityOrbit) cityYaw += dt * 6.0;
    if(key_just_pressed("space")) cityOrbit = !cityOrbit;
    if (key_just_pressed("r")) { urbanSeed = procgen.randomSeed(); regenerate(); }
    if (key_just_pressed("1")) { landPreset = "rect"; regenerate(); }
    if (key_just_pressed("2")) { landPreset = "triangle"; regenerate(); }
    if (key_just_pressed("3")) { landPreset = "ellipse"; regenerate(); }
    if (key_just_pressed("4")) { landPreset = "l"; regenerate(); }
    if (key_just_pressed("p")) {
        patternIndex = (patternIndex + 1) % patterns.len();
        streetPattern = patterns[patternIndex];
        regenerate();
    }
    if (key_just_pressed("o")) { doOptimize = !doOptimize; regenerate(); }
    if (key_just_pressed("leftbracket")) { targetParcels = clampf(targetParcels - 32, 4, 1024); regenerate(); }
    if (key_just_pressed("rightbracket")) { targetParcels = clampf(targetParcels + 32, 4, 1024); regenerate(); }
    if (key_just_pressed("-")) { minParcelArea = clampf(minParcelArea - 1.0, 0.5, 24.0); regenerate(); }
    if (key_just_pressed("=", "plus")) { minParcelArea = clampf(minParcelArea + 1.0, 0.5, 24.0); regenerate(); }
    if (key_just_pressed("e")) { extrude = extrude > 0.0 ? 0.0 : 7.5; regenerate(); }
    if (key_just_pressed("l")) {
        showGrid = !showGrid;

    }

    const cy = 0.53;  // fixed elevation angle
    local radius = cityDist;
    local ex = 50.0 + radius * cos(cityYaw * 0.01745) * cos(cy);
    local ez = 30.0 + radius * sin(cityYaw * 0.01745) * cos(cy);
    local ey = 10.0 + radius * sin(cy);
    if(showGrid) {
        cityCamera.setEye(50.0, 140.0, 20.01);
        cityCamera.setUp(0.0, 0.0, -1.0);
    } else {
        cityCamera.setEye(ex, ey, ez);
        cityCamera.setUp(0.0, 1.0, 0.0);
    }
    cityCamera.setTarget(50.0, 0.0, showGrid ? 20.0 : 30.0);
}

function eve_render() {
    gfx.clear();
    gfx.render3D();
    ui.beginFrameAndRender();
}

function eve_init() {
    ui.beginBuild();
    ui.beginWindow("Urban generator", "root");
    ui.text("URBAN GARDENS / PROCEDURAL CITY", "title");
    ui.text("Seed " + urbanSeed + " / " + landPreset + " / " + streetPattern, "stats");
    ui.text("R: regenerate   1-4: footprint   P: streets", "keys");
    ui.text("L: plan   Space: orbit   E: massing / plan", "keys2");
    ui.end();
    ui.mountBuildAs("city-hud"); ui.select("city-hud");
    ui.setHostOverlay(true); ui.setHostPos(18.0,16.0,0.0,0.0); ui.setHostSize(450.0,176.0);
    cityUiReady = true;
}
