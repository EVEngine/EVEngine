// Linear, tileable procedural structures demo (Phase C: mesh recipes).
// Builds six procgen mesh recipes — wooden fence, stone wall, bridge, Great Wall,
// hedge, cheval de frise — each repeated from a single tileable unit segment.
// Textures are CC0 images bundled under assets/ (see ATTRIBUTION.md).
// Run: make run/win32-debug GAME=examples/linear-structures

persist structures = []
persist active = 0
persist segments = 6
persist segLength = 2.0
persist autoSpin = true
persist camYaw = 0.0
persist uiReady = false
persist structureCamera = null

local STRUCT_RECIPES = [
    { id = "mesh.fence",       file = "assets/wood.jpg",  tex = "tex.soil",  tint = { r=1.0, g=0.92, b=0.78 } },
    { id = "mesh.stonewall",   file = "assets/stonewall.jpg", tex = "tex.stone", tint = { r=0.88, g=0.86, b=0.80 } },
    { id = "mesh.bridge",      file = "assets/brick.jpg", tex = "tex.stone", tint = { r=0.95, g=0.88, b=0.74 } },
    { id = "mesh.greatwall",   file = "assets/brick.jpg", tex = "tex.marble", tint = { r=0.92, g=0.85, b=0.70 } },
    { id = "mesh.hedge",       file = "assets/hedge.jpg", tex = "tex.soil",  tint = { r=0.62, g=0.86, b=0.45 } },
    { id = "mesh.chevaldefrise", file = "assets/wood.jpg", tex = "tex.soil", tint = { r=0.94, g=0.78, b=0.55 } },
];

function loadStructureTexture(spec) {
    local path = spec.file;
    try {
        local texture = gfx.newTextureFromFileRepeated(path, true, true);
        if (texture != null) return texture;
    } catch (error) {
        print("linear-structures: using " + spec.tex + " for " + path + ": " + error + "\n");
    }
    local tp = checked(procgen.newParams());
    tp.setSeed(7);
    tp.setSize(128, 128);
    tp.setFloat("scale", 4.0);
    tp.setInt("octaves", 4);
    tp.setInt("colors", 6);
    tp.setInt("pixelSize", 2);
    tp.setInt("seamless", 1);
    return checked(procgen.generateTexture(spec.tex, tp, gfx));
}

function checked(result) {
    if (!result.ok) throw result.status.summary;
    return result.value;
}

function createStructures() {
    local entries = [];
    foreach (spec in STRUCT_RECIPES) entries.append(loadStructureTexture(spec));
    foreach (i, texture in entries) {
        local spec = STRUCT_RECIPES[i];
        local ent = eve.Renderable3D();
        ent.setTexture(texture);
        ent.setTint(spec.tint.r, spec.tint.g, spec.tint.b, 1.0);
        ent.setRoughness(0.85);
        ent.setMetallic(0.03);
        ent.setCastShadow(true);
        ent.setReceiveShadow(true);
        structures.append(ent);
    }
}

function refreshPanel() {
    ui.select("lab");
    ui.setText("sample", STRUCT_RECIPES[active].id);
}

function rebuild() {
    local meshes = [];
    try {
        local params = checked(procgen.newParams());
        params.setInt("segments", segments);
        params.setFloat("segLength", segLength);
        params.setFloat("uvRepeat", 2.0);
        foreach (spec in STRUCT_RECIPES)
            meshes.append(checked(procgen.generateMesh(spec.id, params, gfx)));
    } catch (error) {
        ui.select("lab");
        ui.setText("status", "Build rejected: " + error);
        if (structures.len() == 0) throw error;
        return;
    }
    if (structures.len() == 0) createStructures();
    local stride = segments * segLength + 3.0;
    local center = (STRUCT_RECIPES.len() - 1) * 0.5;
    foreach (i, mesh in meshes) {
        structures[i].setMesh(mesh);
        structures[i].setPosition((i - center) * stride, 0.0, 0.0);
    }
    ui.select("lab");
    ui.setText("status", "Ready / segments=" + segments);
}

function setupCamera() {
    structureCamera = eve.Camera3D();
    structureCamera.setEye(0.0, 6.5, 16.0);
    structureCamera.setTarget(0.0, 1.2, 0.0);
    structureCamera.setFov(50.0);
    structureCamera.setAmbient(0.30, 0.30, 0.28);
    structureCamera.setActive(true);
    gfx.setDirectionalLight(-0.5, 0.9, 0.4, 1.9, 1.6, 1.3);
}

function buildPanel() {
    ui.setTheme("dark");
    ui.setNavKeyboard(true);
    ui.beginBuild();
    ui.beginWindow("LINEAR STRUCTURES", "root");
    ui.text("TILEABLE PROCEDURAL PROPS", "eyebrow");
    ui.text(STRUCT_RECIPES[active].id, "sample");
    ui.slider("Segments", segments.tofloat(), 1.0, 24.0, "segments");
    ui.slider("Unit length", segLength, 0.5, 6.0, "segLength");
    ui.button("Next structure", "next");
    ui.button("Rebuild", "rebuild");
    ui.button(autoSpin ? "Pause rotation" : "Resume rotation", "spin");
    ui.text("Cycle structures with Tab • +/- adjust segments", "hint");
    ui.text("Ready.", "status");
    ui.end();
    ui.mountBuildAs("lab");
    ui.select("lab");
    ui.setHostOverlay(true);
    ui.setHostPos(900.0, 30.0, 340.0, 420.0);
    uiReady = true;
}

eve_init = function() {
    gfx.setBackgroundColor(0.05, 0.06, 0.07, 1.0);
    if (structureCamera == null) setupCamera();
    if (!uiReady) buildPanel();
    rebuild();
};

eve_update = function(dt) {
    if (autoSpin) {
        camYaw += dt * 0.5;
        local ex = math.polarX(16.0, camYaw);
        local ez = math.polarY(16.0, camYaw);
        structureCamera.setEye(ex, 6.5, ez);
    }

    local dirty = false;
    ui.select("lab");
    local changed = ui.consumeChange();
    while (changed != "") {
        if (changed == "lab/segments") { segments = ui.getValue("segments").tointeger(); dirty = true; }
        else if (changed == "lab/segLength") { segLength = ui.getValue("segLength"); dirty = true; }
        changed = ui.consumeChange();
    }

    local previousActive = active;
    if (key_just_pressed("tab")) active = (active + 1) % STRUCT_RECIPES.len();
    local previousSegments = segments;
    if (key_just_pressed("plus", "equals") && segments < 24) segments++;
    if (key_just_pressed("minus") && segments > 1) segments--;
    if (previousSegments != segments) {
        ui.setValue("segments", segments.tofloat());
        dirty = true;
    }

    local clicked = ui.consumeClick();
    while (clicked != "") {
        if (clicked == "lab/next") active = (active + 1) % STRUCT_RECIPES.len();
        else if (clicked == "lab/rebuild") dirty = true;
        else if (clicked == "lab/spin") {
            autoSpin = !autoSpin;
            ui.setText("spin", autoSpin ? "Pause rotation" : "Resume rotation");
        }
        clicked = ui.consumeClick();
    }
    if (previousActive != active) refreshPanel();
    if (dirty) rebuild();
};

eve_render = function() {
    gfx.clear();
    gfx.render3D();
    ui.beginFrameAndRender();
};
