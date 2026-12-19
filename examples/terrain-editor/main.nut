// Terrain editor demo: UI Viewport widget embedding a live 3D render target.
//
//   - heightmap (procgen::Heightmap) -> flat-shaded terrain mesh
//   - orbit camera driven by viewport drag / wheel
//   - raise/lower brush paints the heightmap, mesh updates in place
//   - versioned terrain document is atomically saved and restored across runs
//
// Run: make run/win32-debug GAME=examples/terrain-editor

persist hm = null
persist terrainMesh = null
persist terrainEnt = null
persist cam = null
persist vpCanvas = null
persist yaw = 0.75
persist pitch = 0.45
persist dist = 26.0
persist tool = "raise"
persist brushR = 4.0
persist strength = 0.06
persist orbitDragging = false
persist orbitMouseX = 0.0
persist orbitMouseY = 0.0
persist editStatus = "ready"
persist meshDirty = false
persist meshCooldown = 0.0
persist terrainLayers = null
persist analysisText = "not analyzed"
persist saveFs = null

heightmapTargets <- eve.HeightmapTargetModule()

const W = 64;
const H = 64;
const CELL = 0.5;      // world units per heightmap cell
const HSCALE = 3.2;    // world units per unit of height
const DOCUMENT_PATH = "terrain-editor-document-v1.json";

function saveTerrainDocument() {
    local encoded = heightmapTargets.encodeDocument(hm, CELL, CELL);
    if (!encoded.ok) {
        editStatus = "save rejected: " + encoded.status.summary;
        return;
    }
    local browser = os.getPlatform() == "Emscripten";
    local saved = browser ? saveFs.writeText(DOCUMENT_PATH, encoded.value)
                          : saveFs.writeTextAtomic(DOCUMENT_PATH, encoded.value) != 0;
    if (!saved) {
        editStatus = "save failed: app-data directory is not writable";
        return;
    }
    editStatus = browser ? "saved for this browser session" : "saved versioned terrain document";
}

function loadTerrainDocument() {
    local json = saveFs.readText(DOCUMENT_PATH);
    if (json == "") {
        editStatus = "no saved terrain document";
        return false;
    }
    local candidate = procgen.newHeightmap(2, 2);
    if (!candidate.ok) { editStatus = candidate.status.summary; return false; }
    local decoded = heightmapTargets.decodeDocument(json, candidate.value);
    if (!decoded.ok) {
        editStatus = "load rejected: " + decoded.status.summary;
        return false;
    }
    if (candidate.value.getWidth() != W || candidate.value.getHeight() != H ||
        decoded.value.spacingX != CELL || decoded.value.spacingZ != CELL) {
        editStatus = "load rejected: terrain document does not match this editor's fixed grid";
        return false;
    }
    if (!rebuildMesh(candidate.value)) return false;
    hm = candidate.value;
    analyzeTerrainLayers();
    editStatus = "restored versioned terrain document";
    return true;
}

function regenTerrain() {
    local paramsResult = procgen.newParams();
    if (!paramsResult.ok) return;
    local p = paramsResult.value;
    p.setSize(W, H);
    p.setSeed(20260819);
    p.setFloat("frequency", 1.0 / 22.0);
    p.setInt("octaves", 5);
    local generatedResult = procgen.generateHeightmap(p);
    if (generatedResult.ok) {
        hm = generatedResult.value;
    } else {
        if (hm == null) {
            local fallbackResult = procgen.newHeightmap(W, H);
            if (!fallbackResult.ok) return;
            hm = fallbackResult.value;
        }
        for (local y = 0; y < H; y++) {
            for (local x = 0; x < W; x++) {
                hm.setHeight(x, y, 0.5 + 0.22 * sin(x * 0.18) * cos(y * 0.18));
            }
        }
    }
    analyzeTerrainLayers();
    rebuildMesh();
}

function analyzeTerrainLayers() {
    if (hm == null) return;
    terrainLayers = procgen.analyzeTerrain(hm, 48.0, 0.25, 0.65);
    if (terrainLayers != null) {
        local cx = W / 2;
        local cy = H / 2;
        analysisText = "center biome=" + terrainLayers.getBiomeName(cx, cy) +
                       "  flow=" + terrainLayers.getFlowAccumulation(cx, cy);
    }
}

function rebuildMesh(source = null) {
    if (source == null) source = hm;
    if (source == null) return false;
    if (terrainMesh == null) {
        local built = heightmapTargets.newSmoothMesh(source, CELL, HSCALE);
        if (!built.ok) { editStatus = built.status.summary; return false; }
        terrainMesh = built.value;
        terrainEnt = eve.Renderable3D();
        terrainEnt.setMesh(terrainMesh);
        terrainEnt.setTint(0.28, 0.40, 0.22, 1.0);
        terrainEnt.setMetallic(0.0);
        terrainEnt.setRoughness(0.9);
        terrainEnt.setPosition(0.0, 0.0, 0.0);
        terrainEnt.setVisible(true);
    } else {
        local updated = heightmapTargets.updateSmoothMesh(terrainMesh, gfx, source, CELL, HSCALE);
        if (!updated.ok) { editStatus = updated.status.summary; return false; }
    }
    return true;
}

function setupCamera() {
    cam = eve.Camera3D();
    cam.setFov(50.0);
    cam.setAmbient(0.12, 0.15, 0.18);
    cam.setActive(true);
    gfx.setBackgroundColor(0.10, 0.14, 0.19, 1.0);
    gfx.setDirectionalLight(-0.45, 0.9, 0.35, 0.95, 0.98, 1.0);
}

function surfaceHeight(wx, wz) {
    local gx = clampf((wx / CELL).tofloat(), 0.0, (W - 1).tofloat()).tointeger();
    local gz = clampf((wz / CELL).tofloat(), 0.0, (H - 1).tofloat()).tointeger();
    return hm.height(gx, gz) * HSCALE;
}

function terrainFromScreen(mx, my) {
    cam.screenToRay(mx, my, gfx.getWidth().tofloat(), gfx.getHeight().tofloat());
    local ox = cam.getScreenRayOriginX();
    local oy = cam.getScreenRayOriginY();
    local oz = cam.getScreenRayOriginZ();
    local dx = cam.getScreenRayDirX();
    local dy = cam.getScreenRayDirY();
    local dz = cam.getScreenRayDirZ();
    if (dy >= -0.0001) return null;

    // Start at the middle of the height range, then converge onto the sampled
    // height field. This keeps the brush under the cursor on hills and valleys.
    local t = (HSCALE * 0.5 - oy) / dy;
    if (t < 0.0) return null;
    local wx = ox + dx * t;
    local wz = oz + dz * t;
    for (local i = 0; i < 3; i++) {
        t = (surfaceHeight(wx, wz) - oy) / dy;
        wx = ox + dx * t;
        wz = oz + dz * t;
    }
    if (wx < 0.0 || wz < 0.0 || wx > (W - 1) * CELL || wz > (H - 1) * CELL)
        return null;
    return [wx / CELL, wz / CELL];
}

eve_init = function() {
    ui.setTheme("dark");
    ui.setNavKeyboard(true);
    saveFs = eve.Filesystem();
    saveFs.setIdentity("terrain-editor", true);
    saveFs.setupWriteDirectory();
    regenTerrain();
    loadTerrainDocument();
    setupCamera();

    ui.beginBuild();
    ui.beginWindow("Terrain Editor", "root");
    ui.beginRow("body", 8.0);
    ui.beginColumn("tools", 6.0);
    ui.setItemSize(190.0, 0.0);
    ui.text("Tool", "lbl_tool");
    ui.button("Raise (1)", "raise");
    ui.button("Lower (2)", "lower");
    ui.button("Regenerate (R)", "reset");
    ui.button("Save terrain", "save");
    ui.button("Reload saved terrain", "load");
    ui.button("Thermal erosion", "thermal");
    ui.button("Hydraulic erosion", "hydraulic");
    ui.button("Analyze rivers/biomes", "analyze");
    ui.separator("sep");
    ui.text("Brush radius", "lbl_brush");
    ui.slider("Radius", brushR, 1.0, 12.0, "brush");
    ui.text("Scene: LMB sculpt", "help");
    ui.text("Scene: RMB orbit", "orbit_help");
    ui.text("", "status");
    ui.end();
    ui.end();
    ui.end();
    ui.mountBuildAs("ed");
    ui.setHostPos(12.0, 12.0, 0.0, 0.0);
    ui.setHostSize(230.0, 350.0);
};

eve_update = function(dt) {
    // DevTools and other overlays may select their own host between frames.
    ui.select("ed");
    // Right drag orbits; left drag is reserved for sculpting.
    local orbitDown = mouse.isDown(2);
    if (orbitDown && !ui.wantCaptureMouse()) {
        local mx = mouse.getX();
        local my = mouse.getY();
        if (orbitDragging) {
            yaw -= (mx - orbitMouseX) * 0.008;
            pitch += (my - orbitMouseY) * 0.008;
            pitch = clampf(pitch, 0.05, 1.45);
        }
        orbitMouseX = mx;
        orbitMouseY = my;
        orbitDragging = true;
    } else {
        orbitDragging = false;
    }
    local cx = (W - 1) * CELL * 0.5;
    local cz = (H - 1) * CELL * 0.5;
    cam.setEye(cx + dist * cos(pitch) * sin(yaw),
               dist * sin(pitch) + 1.2,
               cz + dist * cos(pitch) * cos(yaw));
    cam.setTarget(cx, 0.8, cz);

    // Brush painting (hold left button over the 3D scene, outside the toolbar).
    if (mouse.isDown(1) && !ui.wantCaptureMouse()) {
        local mx = mouse.getX();
        local my = mouse.getY();
        if (cam != null && (tool == "raise" || tool == "lower")) {
            local hit = terrainFromScreen(mx, my);
            if (hit != null) {
                local cellX = hit[0];
                local cellZ = hit[1];
                local dir = tool == "raise" ? 1.0 : -1.0;
                local centerX = cellX.tointeger();
                local centerZ = cellZ.tointeger();
                local before = hm.height(centerX, centerZ);
                local brush = heightmapTargets.applyBrush(
                    hm, cellX, cellZ, brushR, dir * strength * clampf(dt * 60.0, 0.0, 2.0));
                if (!brush.ok) {
                    editStatus = brush.status.summary;
                } else if (brush.value > 0) {
                    meshDirty = true;
                    editStatus = tool + " (" + centerX + "," + centerZ + ") " + before +
                                 " -> " + hm.height(centerX, centerZ) + "  cells=" + brush.value;
                }
            }
        }
    }

    // Height edits remain responsive while expensive mesh generation/upload is
    // capped at 30 Hz. The latest accumulated heightmap is uploaded each flush.
    meshCooldown -= dt;
    if (meshDirty && meshCooldown <= 0.0) {
        meshDirty = !rebuildMesh();
        meshCooldown = 1.0 / 30.0;
    }

    // Toolbar interactions.
    local c = ui.consumeClick();
    while (c != "") {
        if (c == "ed/raise") {
            tool = "raise";
        } else if (c == "ed/lower") {
            tool = "lower";
        } else if (c == "ed/reset") {
            regenTerrain();
            editStatus = "regenerated (not saved)";
        } else if (c == "ed/save") {
            saveTerrainDocument();
        } else if (c == "ed/load") {
            loadTerrainDocument();
        } else if (c == "ed/thermal") {
            if (procgen.erodeTerrainThermal(hm, 20, 0.018, 0.32)) {
                analyzeTerrainLayers();
                rebuildMesh();
            }
        } else if (c == "ed/hydraulic") {
            if (procgen.erodeTerrainHydraulic(hm, 40, 0.01, 0.08, 2.0, 0.16, 0.12)) {
                analyzeTerrainLayers();
                rebuildMesh();
            }
        } else if (c == "ed/analyze") {
            analyzeTerrainLayers();
        }
        c = ui.consumeClick();
    }
    local ch = ui.consumeChange();
    while (ch != "") {
        if (ch == "ed/brush") brushR = ui.getValue("brush");
        ch = ui.consumeChange();
    }
    ui.setText("status", editStatus + "  tool=" + tool + "  radius=" + brushR + "\n" + analysisText);
};

eve_render = function() {
    gfx.clear();
    gfx.render3D();
    ui.select("ed");
    ui.beginFrameAndRender();
};
