// Autonomous 3D IK spider — lit Renderable3D meshes + Skeleton3D FABRIK.
dofile("spider3d.nut");

persist spider = null
persist ikMod = null
persist spiderCamera = null
persist keyLight = null
persist fillLight = null
persist rimLight = null
persist spiderReadyPrinted = false
persist spiderCaptureAttempted = false
persist spiderFrame = 0
persist paused = false
persist orbit = 0.85

function spiderRebuild() {
    if (ikMod == null) ikMod = eve.IK();
    local candidate = s3Make(ikMod, 0.0, 0.0);
    s3PickWaypoint(candidate);
    s3SolveIK(candidate);
    s3BuildVisuals(candidate, spider);
    if (spider != null) s3DestroyVisuals(spider);
    spider = candidate;
    spiderCaptureAttempted = false;
    spiderFrame = 0;
}

function spiderUpdateCamera(dt) {
    if (spiderCamera == null || spider == null) return;
    orbit += dt * 0.32;
    // Three-quarter view so radial legs + cast shadows both read clearly.
    local radius = 4.6;
    local height = 2.35;
    local cx = spider.x + cos(orbit) * radius;
    local cz = spider.z + sin(orbit) * radius;
    spiderCamera.setEye(cx, height, cz);
    spiderCamera.setTarget(spider.x, 0.22, spider.z);
}

eve_init <- function() {
    gfx.setBackgroundColor(0.028, 0.034, 0.048, 1.0);
    // Global dir for the default lit path; Light3D below owns the shadow caster.
    gfx.setDirectionalLight(-0.60, -1.0, -0.35, 1.70, 1.45, 1.15);

    if (keyLight == null) {
        keyLight = eve.Light3D();
        keyLight.setType("dir");
        keyLight.setDirection(-0.55, 1.0, -0.35);
        keyLight.setColor(1.0, 0.95, 0.84, 2.8);
        keyLight.setCastShadow(true);
    }
    if (fillLight == null) {
        fillLight = eve.Light3D();
        fillLight.setType("dir");
        fillLight.setDirection(0.70, 0.35, 0.55);
        fillLight.setColor(0.38, 0.50, 0.78, 0.85);
        fillLight.setCastShadow(false);
    }
    if (rimLight == null) {
        rimLight = eve.Light3D();
        rimLight.setType("dir");
        rimLight.setDirection(0.15, 0.25, -0.95);
        rimLight.setColor(0.55, 0.70, 0.95, 0.55);
        rimLight.setCastShadow(false);
    }

    if (spiderCamera == null) {
        spiderCamera = eve.Camera3D();
        spiderCamera.setFov(40.0);
        spiderCamera.setUp(0.0, 1.0, 0.0);
        spiderCamera.setAmbient(0.07, 0.08, 0.11);
        spiderCamera.setClipPlanes(0.05, 80.0);
        spiderCamera.setActive(true);
    }

    if (spider == null) spiderRebuild();
    spiderUpdateCamera(0.0);

    if (!spiderReadyPrinted) {
        spiderReadyPrinted = true;
        print("IK_SPIDER3D_READY legs=8 meshes=lit+shadow gait=tetrapod seed=worldPose space=pause r=reseed\n");
    }
};

eve_update <- function(dt) {
    if (spider == null) return;

    if (key_just_pressed("space")) paused = !paused;
    if (key_just_pressed("r", "R")) spiderRebuild();

    if (!paused) {
        s3Update(spider, dt);
        s3SyncVisuals(spider);
    }
    spiderUpdateCamera(dt);
    spiderFrame += 1;

    if (spiderFrame == 1) gfx.saveFramePng("ik-spider-3d-capture.png");
    if (!spiderCaptureAttempted && spider.age > 2.8 && spider.steps >= 12) {
        spiderCaptureAttempted = true;
        if (gfx.saveFramePng("ik-spider-3d-capture.png")) {
            print("IK_SPIDER3D_SHOT steps=" + spider.steps + " age=" + spider.age + "\n");
        } else print("ik-spider-3d: capture unavailable\n");
    }
};

eve_render <- function() {
    gfx.clear();
    gfx.render3D();
};

eve_reload <- function() {
    spiderReadyPrinted = false;
    spiderRebuild();
    eve_init();
};
