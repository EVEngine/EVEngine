// Procedural bushes crossing global height fog and three analytic local fog volumes.
// 1/2/3/4 select fixed camera checks; V cycles views; F toggles all fog.

persist bfCamera = null
persist bfFog = null
persist bfAtmosphereFog = null
persist bfObjects = []
persist bfVolumes = []
persist bfView = 0
persist bfFogEnabled = true
persist bfTexture = null
persist bfCaptureName = null

bfViews <- [
    { ex = 10.5, ey = 5.6, ez = 13.5, tx = 0.0, ty = 1.0, tz = -3.0 },
    { ex = -12.0, ey = 4.2, ez = 8.0, tx = 0.5, ty = 1.0, tz = -4.0 },
    { ex = 8.0, ey = 3.0, ez = -16.0, tx = 0.0, ty = 0.9, tz = -3.5 },
    { ex = 0.0, ey = 10.5, ez = 10.0, tx = 0.0, ty = 0.0, tz = -4.0 }
];

function bfMaterial() {
    local mat = gfx.newMaterial();
    mat.setAlbedoTexture(bfTexture);
    mat.setTint(1.0, 1.0, 1.0, 1.0);
    mat.setRoughness(0.88);
    mat.setDoubleSided(true);
    // Foliage must write depth. Whole-bush alpha blending exposes every
    // overlapping leaf shell and produces a soft, doubled silhouette in fog.
    mat.setSurfaceMode("masked");
    mat.setAlphaCutoff(0.35);
    mat.setAlphaTechnique("coverage");
    return mat;
}

function bfRequire(result, operation) {
    if (!result.ok) throw operation + ": " + result.status.summary;
    return result.value;
}

function bfBush(material, seed, x, z, scale) {
    local p = bfRequire(procgen.newParams(), "Create bush parameters");
    bfRequire(p.setSeed(seed), "Set bush seed");
    bfRequire(p.setString("style", "mound"), "Set bush parameter");
    bfRequire(p.setString("leafMode", "mixed"), "Set bush parameter");
    bfRequire(p.setFloat("leafDensity", 0.78), "Set bush parameter");
    bfRequire(p.setFloat("lobeScale", 0.72), "Set bush parameter");
    bfRequire(p.setFloat("irregularity", 0.76), "Set bush parameter");
    bfRequire(p.setFloat("height", 1.9), "Set bush parameter");
    bfRequire(p.setFloat("width", 2.8), "Set bush parameter");
    bfRequire(p.setInt("blobs", 13), "Set bush parameter");
    bfRequire(p.setInt("rings", 5), "Set bush parameter");
    bfRequire(p.setInt("radialSegments", 12), "Set bush parameter");
    bfRequire(p.setFloat("leafSize", 0.34), "Set bush parameter");
    bfRequire(p.setInt("twigs", 7), "Set bush parameter");
    local mesh = bfRequire(procgen.generateMesh("mesh.bush", p, gfx), "Generate bush");
    local object = eve.Renderable3D();
    object.setMesh(mesh);
    object.setPosition(x, 0.0, z);
    object.setScale(scale, scale, scale);
    object.setYaw((seed % 11) * 0.31);
    object.setMaterial(material);
    object.setCastShadow(true);
    object.setReceiveShadow(true);
    bfObjects.push(object);
}

function bfSolid(mesh, x, y, z, sx, sy, sz, r, g, b) {
    local object = eve.Renderable3D();
    object.setMesh(mesh);
    object.setPosition(x, y, z);
    object.setScale(sx, sy, sz);
    object.setTint(r, g, b, 1.0);
    object.setRoughness(0.92);
    object.setCastShadow(true);
    object.setReceiveShadow(true);
    bfObjects.push(object);
}

function bfMakeVolume(shape, x, y, z, sx, sy, sz, extinction, r, g, b, noiseSeed) {
    local volume = eve.FogVolume();
    volume.setShape(shape);
    volume.setPosition(x, y, z);
    volume.setSize(sx, sy, sz);
    volume.setExtinction(extinction);
    volume.setAlbedo(r, g, b);
    volume.setAnisotropy(0.10);
    volume.setEdgeFalloff(0.82);
    volume.setNoise(0.88, 0.48, noiseSeed);
    bfVolumes.push(volume);
}

function bfRebuildFog() {
    local v = bfViews[bfView];
    bfFog.setCamera(v.ex, v.ey, v.ez, v.tx, v.ty, v.tz,
                    0.0, 1.0, 0.0, 48.0, 1.7777778, 0.1, 38.0);
    bfAtmosphereFog.setCamera(v.ex, v.ey, v.ez, v.tx, v.ty, v.tz,
                              0.0, 1.0, 0.0, 48.0, 1.7777778, 0.1, 38.0);
    bfFog.clearFroxelGrid();
    // Thin ground haze establishes depth without washing the whole image.
    // Height is reconstructed in world space, so the layer remains horizontal
    // through every fixed camera check.
    bfFog.injectFroxelHeightFog(0.00035, 0.68, 0.76, 0.78, -0.35, 0.58, -1.0, 7.0);
    foreach (volume in bfVolumes) bfFog.injectFroxelLocalVolume(volume);
    bfFog.integrateFroxel(1.10, 1.16, 1.08, 0.92);
    bfFog.uploadFroxel(gfx);
}

function bfSetView(index) {
    bfView = index;
    local v = bfViews[bfView];
    bfCamera.setEye(v.ex, v.ey, v.ez);
    bfCamera.setTarget(v.tx, v.ty, v.tz);
    bfRebuildFog();
    print("Bush fog camera " + (bfView + 1) + "/4\n");
}

eve_init = function() {
    gfx.setBackgroundColor(0.030, 0.050, 0.064, 1.0);
    gfx.setDirectionalLight(-0.45, -1.0, -0.30, 1.12, 1.06, 0.94);
    bfTexture = gfx.newTextureFromFile("assets/bush_atlas.png");

    bfCamera = eve.Camera3D();
    bfCamera.setUp(0.0, 1.0, 0.0);
    bfCamera.setFov(48.0);
    // Keep the G-buffer's linear-depth encoding identical to both fog passes.
    bfCamera.setClipPlanes(0.1, 38.0);
    bfCamera.setAmbient(0.19, 0.24, 0.22);
    bfCamera.setActive(true);

    local cube = gfx.newMeshCube(1.0);
    bfSolid(cube, 0.0, -0.30, -4.0, 16.0, 0.5, 20.0, 0.16, 0.20, 0.17);
    bfSolid(cube, -5.8, 1.0, -7.5, 0.55, 2.6, 0.55, 0.48, 0.31, 0.20);
    bfSolid(cube, 5.6, 1.4, -10.5, 0.65, 3.4, 0.65, 0.35, 0.43, 0.47);

    local material = bfMaterial();
    bfBush(material, 20260821, -4.7, 1.0, 0.95);
    bfBush(material, 20260822, -1.8, -1.8, 1.12);
    bfBush(material, 20260823, 1.3, -4.5, 1.00);
    bfBush(material, 20260824, 4.1, -7.0, 1.18);
    bfBush(material, 20260825, -3.0, -10.5, 1.20);
    bfBush(material, 20260826, 2.2, -13.0, 1.28);

    // Three overlapping banks sit between the camera and the vegetation. Their
    // broad falloff and distinct noise seeds avoid exposing analytic boundaries.
    bfMakeVolume("sphere", -2.0, 0.45, 4.2, 10.0, 2.8, 8.0,
                 0.14, 0.61, 0.68, 0.70, 17);
    bfMakeVolume("sphere", 2.2, 0.55, -2.4, 9.0, 3.0, 9.0,
                 0.12, 0.58, 0.68, 0.72, 43);
    bfMakeVolume("cylinder", -1.0, 0.65, -9.0, 11.0, 3.2, 10.0,
                 0.10, 0.56, 0.66, 0.70, 71);

    local rc = gfx.getRenderControl();
    bfRequire(rc.requestFeature("volumetricFog", true), "Enable volumetric fog");
    rc.compile();
    bfFog = gfx.newVolumetric();
    bfFog.setMode("froxel");
    bfFog.setQuality("medium");
    bfFog.configureFroxelGrid(160, 90, 64, 0.1, 38.0);
    // A continuous ray-marched layer supplies fine wisps between froxels. The
    // froxel pass remains responsible for the three bounded, depth-aware banks.
    bfAtmosphereFog = gfx.newVolumetric();
    bfAtmosphereFog.setMode("fog");
    bfAtmosphereFog.setQuality("high");
    bfAtmosphereFog.setFogColor(0.55, 0.66, 0.70);
    bfAtmosphereFog.setDensity(0.040);
    bfAtmosphereFog.setIntensity(0.72);
    bfAtmosphereFog.setFogHeight(0.75);
    bfAtmosphereFog.setFogHeightFalloff(0.72);
    bfAtmosphereFog.setFogStart(1.2);
    bfAtmosphereFog.setFogEnd(24.0);
    bfAtmosphereFog.setFogNoise(1.10);
    bfSetView(0);
    print("Bush fog volumes: 1-4 camera, V cycle, F fog toggle\n");
};

eve_update = function(dt) {
    for (local i = 0; i < 4; ++i)
        if (key_just_pressed((i + 1).tostring())) bfSetView(i);
    if (key_just_pressed("v")) bfSetView((bfView + 1) % 4);
    if (key_just_pressed("f")) bfFogEnabled = !bfFogEnabled;
    if (key_just_pressed("p")) {
        bfCaptureName = "bush-fog-view-" + (bfView + 1) + ".png";
    }
};

eve_render = function() {
    // saveFramePng enables readback on its first call and succeeds on a later
    // presented frame, so keep retrying after P until the view is saved.
    if (bfCaptureName != null && gfx.saveFramePng(bfCaptureName)) {
        print("Saved " + bfCaptureName + "\n");
        bfCaptureName = null;
    }
    gfx.clear();
    gfx.render3D();
    if (bfFogEnabled) {
        local depth = gfx.getRenderControl().getGBuffer().getDepthTexture();
        bfAtmosphereFog.applyFog(gfx, depth);
        bfFog.applyFroxel(gfx, depth);
    }
};
