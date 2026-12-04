// UE-PCG-style runtime biome: spatial composition -> point processing ->
// hierarchical cell scheduling -> reconciled scene instance batches.

persist biomeRuntime = null
persist biomeCells = {}
persist sourceX = 320.0
persist sourceZ = 220.0
persist coarseBiome = null
persist detailBiome = null

gfx.setBackgroundColor(0.035, 0.055, 0.045, 1.0);

function cellKey(request) {
    return "L" + request.getLevel() + "/" + request.getX() + "/" + request.getZ();
}

function checked(result) {
    if (!result.ok) throw result.status.summary;
    return result.value;
}

function buildBiomeCell(request) {
    local domainResult = procgen.boxVolume(request.getMinX(), 0.0, request.getMinZ(),
                                           request.getMaxX(), 0.0, request.getMaxZ());
    if (!domainResult.ok) throw domainResult.status.summary;
    local domain = domainResult.value;
    local spacing = request.getLevel() == 0 ? 56.0 : 18.0;
    local rules = request.getLevel() == 0 ? coarseBiome : detailBiome;
    local attributed = rules.generate(domain, spacing, request.getSeed(), 0.72);
    if (attributed == null) throw rules.getError();
    local graphResult = procgen.newPointGraph();
    if (!graphResult.ok) throw graphResult.status.summary;
    local graph = graphResult.value;
    if (!graph.addNode("biome", "input") || !graph.setNodePoints("biome", attributed) ||
        !graph.addNode("prune", "self.prune") ||
        !graph.setNodeFloat("prune", "radius", request.getLevel() == 0 ? 38.0 : 10.0) ||
        !graph.connect("biome", "prune")) throw graph.getError();
    local result = graph.executeResult("prune");
    if (!result.ok) throw result.status.summary;
    return result.value;
}

function pumpRuntime() {
    biomeRuntime.updateSource(sourceX, sourceZ, 1.0, 0.15);
    biomeRuntime.beginFrame();
    for (local request = biomeRuntime.nextGenerate(); request != null;
         request = biomeRuntime.nextGenerate()) {
        try {
            local points = buildBiomeCell(request);
            local publishResult = procgen.publishCellInstances(
                "biome", request, points, "asset", "unknown");
            if (!publishResult.ok) throw publishResult.status.summary;
            if (!biomeRuntime.completeGeneration(request, points))
                throw "stale cell generation request";
            biomeCells[cellKey(request)] <- points;
        } catch (error) {
            if (!biomeRuntime.failGeneration(request)) throw error;
            print("pcg-biome generation failed: " + error + "\n");
        }
    }
    for (local request = biomeRuntime.nextCleanup(); request != null;
         request = biomeRuntime.nextCleanup()) {
        checked(procgen.completeCellCleanupAtomic("biome", [biomeRuntime], [request]));
        local key = cellKey(request);
        if (key in biomeCells) delete biomeCells[key];
    }
}

function resetBiome() {
    local runtime = checked(procgen.newRuntimeGeneration(42017));
    if (runtime.addLevel(256.0, 430.0, 1.35) < 0 || runtime.addLevel(64.0, 150.0, 1.65) < 0)
        throw "biome levels rejected";
    runtime.setDirectionWeight(0.3);
    runtime.setFrustumCulling(true, 75.0, 96.0);
    runtime.setMaxGenerating(3);
    runtime.setFrameTimeBudget(3.0);

    local road = checked(procgen.newPointSet());
    if (road.add(-100.0, 0.0, 80.0) < 0 || road.add(260.0, 0.0, 210.0) < 0 ||
        road.add(680.0, 0.0, 260.0) < 0 || road.add(1100.0, 0.0, 500.0) < 0)
        throw "biome road control point rejected";
    local roadSpatial = checked(procgen.splineData(road, 30.0));
    local world = checked(procgen.boxVolume(-2048.0, 0.0, -2048.0, 2048.0, 0.0, 2048.0));
    local coarse = checked(procgen.newBiomeRules());
    if (!coarse.addLayer("forest", world, 10, 0.72) ||
        !coarse.addAsset("forest", "oak", 4.0, 0.8, 1.2, true) ||
        !coarse.addAsset("forest", "pine", 1.0, 0.9, 1.3, true) ||
        !coarse.addExclusion(roadSpatial)) throw coarse.getError();

    local detail = checked(procgen.newBiomeRules());
    if (!detail.addLayer("undergrowth", world, 10, 0.52) ||
        !detail.addAsset("undergrowth", "grass", 3.0, 0.7, 1.15, true) ||
        !detail.addAsset("undergrowth", "rock", 1.0, 0.65, 1.4, true) ||
        !detail.addExclusion(roadSpatial)) throw detail.getError();

    foreach (key in biomeCells.keys()) {
        checked(procgen.removeInstances("biome/" + key));
        delete biomeCells[key];
    }
    biomeRuntime = runtime;
    coarseBiome = coarse;
    detailBiome = detail;
    pumpRuntime();
}

eve_init <- function() { resetBiome(); };
eve_reload <- function() { resetBiome(); };

eve_update <- function(dt) {
    local moved = false;
    if (key_just_pressed("A")) { sourceX -= 96.0; moved = true; }
    if (key_just_pressed("D")) { sourceX += 96.0; moved = true; }
    if (key_just_pressed("W")) { sourceZ -= 96.0; moved = true; }
    if (key_just_pressed("S")) { sourceZ += 96.0; moved = true; }
    if (moved || biomeRuntime.getPendingGenerateCount() > 0 ||
        biomeRuntime.getPendingCleanupCount() > 0) pumpRuntime();
};

eve_render <- function() {
    gfx.clear();
    local viewX = 90.0;
    local viewZ = 80.0;
    local scale = 0.55;
    foreach (key, points in biomeCells) {
        for (local i = 0; i < points.getCount(); ++i) {
            local asset = points.getStringAttribute(i, "asset", "");
            local r = asset == "rock" ? 0.55 : (asset == "grass" ? 0.28 : 0.12);
            local g = asset == "rock" ? 0.52 : (asset == "grass" ? 0.62 : 0.42);
            local b = asset == "rock" ? 0.48 : (asset == "grass" ? 0.22 : 0.16);
            local size = asset == "oak" || asset == "pine" ? 7.0 : 3.0;
            gfx.drawSolidRect(viewX + points.getX(i) * scale,
                              viewZ + points.getZ(i) * scale, size, size, r, g, b, 1.0);
        }
    }
    gfx.drawSolidRect(viewX + sourceX * scale - 5.0, viewZ + sourceZ * scale - 5.0,
                      10.0, 10.0, 0.95, 0.72, 0.18, 1.0);
};
