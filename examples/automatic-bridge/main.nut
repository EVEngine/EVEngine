persist bridgeParts = []
persist bridgeCamera = null
persist bridgeKeys = {}
persist bridgeReady = false
persist bridgeCache = {}
persist bridgeTypes = ["beam", "slab", "arch", "tiedArch", "throughTruss", "deckTruss",
                       "suspension", "cableStayed", "cantilever", "trestle"]
persist bridgeIndex = 0
persist bridgeFrame = 0
persist bridgeGallery = false
persist bridgeSingleCapture = false
persist bridgeCaptured = false
persist bridgeSun = null

function bridgeRequire(result, context) {
    if (!result.ok) throw context + ": " + result.status.summary;
    return "value" in result ? result.value : null;
}

dofile("materials.nut");
dofile("environment.nut");

function bridgeBuild(index) {
    local type = bridgeTypes[index];
    if (!(type in bridgeCache)) {
        local params = bridgeRequire(procgen.newParams(), "bridge parameters");
        bridgeRequire(params.setString("bridgeType", type), "choose bridge preset");
        // The selected preset is the single authority for dimensions and structural rules.
        // Explicit setFloat/setInt overrides may be placed before this call.
        bridgeRequire(procgen.applyMeshRecipeDefaults("mesh.autoBridge", params), "selected bridge defaults");
        local cpu = bridgeRequire(procgen.buildMesh("mesh.autoBridge", params), "generate " + type);
        local candidate = [];
        for (local i = 0; i < cpu.getGroupCount(); ++i) {
            local group = cpu.copyGroup(i);
            if (group == null || group.empty()) continue;
            local name = cpu.getGroupName(i);
            local at = name.find("@");
            if (at == null) throw "Missing bridge surface classification: " + name;
            local uploaded = bridgeRequire(procgen.uploadMesh(group, gfx), "upload " + name);
            candidate.append({ mesh = uploaded, material = bridgeMaterial(name.slice(at + 1)), name = name });
        }
        local span = params.getFloat("endX", 0.0) - params.getFloat("startX", 0.0);
        local height = params.getFloat("startY", 0.0);
        bridgeCache[type] <- { parts = candidate, span = span, height = height,
            tower = (type == "suspension" || type == "cableStayed") ? params.getFloat("towerHeight", 0.0) :
                    (type == "cantilever" ? params.getFloat("trussHeight", 0.0) :
                    (type == "tiedArch" ? params.getFloat("archRise", 0.0) : 0.0)) };
        print("AUTO_BRIDGE_GENERATED type=" + type + " vertices=" + cpu.getVertexCount() +
              " groups=" + cpu.getGroupCount() + "\n");
    }
    local built = bridgeCache[type];
    while (bridgeParts.len() < built.parts.len()) bridgeParts.append(eve.Renderable3D());
    for (local i = built.parts.len(); i < bridgeParts.len(); ++i) bridgeParts[i].setVisible(false);
    foreach (i, asset in built.parts) {
        local part = bridgeParts[i];
        part.setMesh(asset.mesh); part.setMaterial(asset.material); part.setCamera(bridgeCamera);
        part.setCastShadow(asset.name.find("marking") != 0); part.setReceiveShadow(true); part.setVisible(true);
    }
    local span = built.span, height = built.height;
    bridgeCamera.setEye(-span * 0.30, height + span * 0.27 + built.tower * 0.20, span * 0.93);
    bridgeCamera.setTarget(0.0, height * 0.57 + built.tower * 0.20, 0.0);
    bridgeCamera.setClipPlanes(0.2, span * 5.0);
    bridgeBuildEnvironment(span, height);
    bridgeIndex = index; bridgeFrame = 0; bridgeCaptured = false;
}

if (!bridgeReady) {
    if (bridgeCamera == null) bridgeCamera = eve.Camera3D();
    bridgeCamera.setUp(0.0, 1.0, 0.0);
    bridgeCamera.setFov(40.0);
    bridgeCamera.setExposure(0.65);
    bridgeCamera.setAmbient(0.14, 0.16, 0.18);
    bridgeCamera.setActive(true);
    gfx.setDirectionalLight(-0.35, 1.0, 0.45, 0.55, 0.53, 0.50);
    if (bridgeSun == null) bridgeSun = eve.Light3D();
    bridgeSun.setType("dir"); bridgeSun.setDirection(-0.35, 1.0, 0.45);
    bridgeSun.setColor(0.55, 0.53, 0.50, 1.0);
    bridgeSun.setCastShadow(true); bridgeSun.setShadowMethod("csm");
    bridgeSun.setShadowStrength(0.75); bridgeSun.setShadowBias(0.0005);
    local rendering = gfx.getRenderControl();
    rendering.enable("forward"); rendering.enable("depthTest"); rendering.enable("shadow");

    bridgeRequire(gfx.setSceneToneMapping("aces"), "scene tone mapping");
    gfx.setMsaaSamples(4);
    gfx.setShadowSchemeDirectionalEnabled(true);
    gfx.setBackgroundColor(0.12, 0.20, 0.25, 1.0);
    local initial = 0;
    if (file_exists("capture.txt")) {
        local input = file("capture.txt", "r");
        local command = input.read().tostring(); input.close();
        local end = command.find("\n"); if (end != null) command = command.slice(0, end);
        end = command.find("\r"); if (end != null) command = command.slice(0, end);
        if (command == "gallery") {
            bridgeGallery = true;
            bridgeSingleCapture = false;
        }
        foreach (i, type in bridgeTypes) {
            if (command == type) {
                initial = i;
                bridgeGallery = true;
                bridgeSingleCapture = true;
                break;
            }
        }
    }
    bridgeBuild(initial);
    bridgeReady = true;
}

function eve_update(dt) {
    bridgeFrame += 1;
    foreach (key in ["1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "g"]) {
        local down = keyboard.isDown(key);
        local wasDown = key in bridgeKeys ? bridgeKeys[key] : false;
        bridgeKeys[key] <- down;
        if (down && !wasDown) {
            if (key == "g") {
                bridgeGallery = !bridgeGallery;
                if (bridgeGallery) {
                    bridgeSingleCapture = false;
                    bridgeBuild(0);
                }
            }
            else { bridgeGallery = false; bridgeBuild(key == "0" ? 9 : key.tointeger() - 1); }
        }
    }
    if (bridgeGallery && !bridgeCaptured && bridgeFrame > 24) {
        local path = "gallery/" + bridgeTypes[bridgeIndex] + ".png";
        if (gfx.saveFramePng(path)) {
            bridgeCaptured = true;
            print("AUTO_BRIDGE_CAPTURED type=" + bridgeTypes[bridgeIndex] + " path=" + path + "\n");
        }
    }
    if (bridgeGallery && bridgeCaptured && bridgeFrame > 32) {
        if (!bridgeSingleCapture && bridgeIndex + 1 < bridgeTypes.len()) bridgeBuild(bridgeIndex + 1);
        else {
            bridgeGallery = false;
            if (bridgeSingleCapture) print("AUTO_BRIDGE_CAPTURE_COMPLETE type=" + bridgeTypes[bridgeIndex] + "\n");
            else print("AUTO_BRIDGE_GALLERY_COMPLETE count=" + bridgeTypes.len() + "\n");
        }
    }
}
function eve_reload() { bridgeCache = {}; bridgeReady = false; }
persist bridgeFontOwner=null
persist bridgeFont=null
if(bridgeFont==null) {
    bridgeFontOwner=eve.Font();local data=bridgeFontOwner.newFontDataFromFile("assets/DejaVuSans-Bold.ttf",22);
    bridgeFont=gfx.newFont(data," ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789/-");
}
function eve_render() {
    gfx.clear(); gfx.render3D();
    gfx.drawSolidRect(24.0,24.0,570.0,76.0,0.025,0.05,0.065,0.94);
    gfx.drawText(bridgeFont,"AUTO BRIDGE / "+bridgeTypes[bridgeIndex],40.0,35.0,0.9,0.94,0.90,1.0,1.0);
    gfx.drawText(bridgeFont,"1-9 / 0 bridge type - G gallery",40.0,68.0,0.66,0.81,0.78,1.0,0.72);
}
