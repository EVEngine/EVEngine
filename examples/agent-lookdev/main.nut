// All colours below are linear RGB. Keep camera, geometry and light fixed for A/B captures.
local camera = null, sun = null;
local samples = [];

function place(mesh, x, y, z, sx, sy, sz, colour, metal, roughness) {
    local sample = eve.Renderable3D();
    sample.setMesh(mesh);
    sample.setPosition(x, y, z);
    sample.setScale(sx, sy, sz);
    sample.setTint(colour[0], colour[1], colour[2], 1.0);
    sample.setMetallic(metal);
    sample.setRoughness(roughness);
    sample.setCastShadow(true);
    sample.setReceiveShadow(true);
    samples.append(sample);
}

eve_init = function() {
    local tone = gfx.setSceneToneMapping("aces");
    if (!tone.ok) throw tone.status.summary;
    gfx.setBackgroundColor(0.14, 0.16, 0.18, 1.0);
    sun = eve.Light3D();
    sun.setType("dir");
    sun.setDirection(-0.45, 0.85, 0.3);
    sun.setColor(1.0, 0.94, 0.86, 1.4);
    sun.setCastShadow(true);
    sun.setShadowMethod("csm");
    sun.setShadowStrength(0.82);
    sun.setShadowBias(0.0008);
    camera = eve.Camera3D();
    camera.setEye(3.8, 3.0, 9.5);
    camera.setTarget(0.0, 0.8, 0.0);
    camera.setFov(43.0);
    camera.setAmbient(0.24, 0.27, 0.32);
    camera.setExposure(0.75);
    camera.setBloom(0.08, 1.1);
    camera.setActive(true);
    local rendering = gfx.getRenderControl();
    rendering.enable("aa");
    rendering.compile();
    local sphere = gfx.newMeshSphere(48, 24), cube = gfx.newMeshCube(1.0);
    place(cube, 0.0, -0.15, 0.0, 12.0, 0.3, 8.0, [0.19, 0.20, 0.21], 0.0, 0.85);
    place(sphere, -2.4, 0.7, 0.0, 0.7, 0.7, 0.7, [0.18, 0.18, 0.18], 0.0, 0.65);
    place(sphere, -0.8, 0.7, 0.0, 0.7, 0.7, 0.7, [0.74, 0.67, 0.49], 0.95, 0.22);
    place(cube, 0.9, 0.55, 0.0, 1.3, 1.1, 1.0, [0.40, 0.19, 0.075], 0.0, 0.68);
    place(sphere, 2.5, 0.72, 0.0, 0.42, 0.72, 0.35, [0.13, 0.32, 0.42], 0.0, 0.52);
    place(sphere, 2.5, 1.68, 0.0, 0.30, 0.30, 0.30, [0.60, 0.42, 0.28], 0.0, 0.62);
};

eve_render = function() {
    gfx.clear();
    gfx.render3D();
};
