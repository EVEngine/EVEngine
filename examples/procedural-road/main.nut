// Procedural Road Lab — common road and junction regression scenes.
// Keys 1-0 plus R switch scenes. Headless: write scene name into scene.txt.

persist roadParts = []
persist roadGround = null
persist roadCamera = null
persist roadFrame = 0
persist roadCaptureAttempted = false
persist roadReady = false
persist roadMaterials = {}
persist roadSceneName = "straight"
persist roadSceneList = ["straight", "curve", "bridge", "cross", "tee", "y", "fork", "skew", "t-junction",
                         "y-junction", "sloped-t", "curve-uphill", "tight-turn", "roundabout", "interchange"]
persist roadTypeName = "highway"
persist roadGalleryMode = false
persist roadGalleryIndex = 0

local roadShortcuts = [
    ["1","straight"], ["2","curve"], ["3","bridge"], ["4","cross"], ["5","t-junction"],
    ["6","y-junction"], ["7","sloped-t"], ["8","curve-uphill"], ["9","tight-turn"], ["0","interchange"],
    ["r","roundabout"], ["t","tee"], ["y","y"], ["f","fork"], ["k","skew"]
];

function roadRequire(result, context) {
    if (!result.ok) throw context + ": " + result.status.summary;
    return result;
}

function roadStyleForGroup(name, railway) {
    if (railway) {
        if (name == "asphalt") return [0.42, 0.38, 0.32, 0.96, 0.0, true]; // ballast top
        if (name == "curb") return [0.55, 0.58, 0.62, 0.35, 0.85, true];   // rails
        if (name == "deck") return [0.35, 0.28, 0.20, 0.92, 0.0, true];    // ballast toe / sleepers
    }
    if (name == "asphalt") return [0.20, 0.20, 0.22, 0.95, 0.0, true];
    if (name == "curb") return [0.62, 0.62, 0.60, 0.55, 0.02, true];
    if (name == "sidewalk") return [0.90, 0.90, 0.88, 0.72, 0.0, true];
    if (name == "deck") return [0.40, 0.40, 0.38, 0.88, 0.0, true];
    if (name == "pier") return [0.74, 0.72, 0.68, 0.62, 0.0, true];
    if (name == "marking") return [0.98, 0.98, 0.96, 0.30, 0.0, false];
    if (name == "markingYellow") return [0.98, 0.82, 0.08, 0.35, 0.0, false];
    if (name == "nav") return [0.05, 0.95, 1.0, 0.18, 0.0, false];
    return [0.55, 0.55, 0.52, 0.75, 0.0, true];
}

function roadBuildAsphaltMaterial(style) {
    local params = roadRequire(procgen.newParams(), "new asphalt params").value;
    roadRequire(params.setSeed(23), "asphalt seed");
    roadRequire(params.setSize(256, 256), "asphalt size");
    local generated = roadRequire(procgen.generatePbrMaterial("pbr.asphalt", params), "generate asphalt PBR").value;
    local material = gfx.newMaterial();
    material.setTint(1.0, 1.0, 1.0, 1.0);
    material.setAlbedoTexture(gfx.newTexture(generated.getAlbedo(), true, true));
    material.setNormalTexture(gfx.newTexture(generated.getNormal(), true, true));
    material.setHeightTexture(gfx.newTexture(generated.getHeight(), true, true));
    material.setRoughness(style[3]);
    material.setMetallic(style[4]);
    material.setReceiveLight(style[5]);
    material.setTexCellBomb(3.0, 0.32, 0.30);
    material.setParallax(0.012, 8.0, 18.0);
    generated.destroy();
    return material;
}

function roadCameraForScene(name) {
    if (name == "straight") {
        roadCamera.setEye(22.0, 16.0, 18.0);
        roadCamera.setTarget(0.0, 0.5, 0.0);
    } else if (name == "curve") {
        roadCamera.setEye(16.0, 18.0, 8.0);
        roadCamera.setTarget(-4.0, 0.5, 6.0);
    } else if (name == "bridge") {
        roadCamera.setEye(20.0, 12.0, 18.0);
        roadCamera.setTarget(0.0, 2.5, 0.0);
    } else if (name == "cross") {
        roadCamera.setEye(0.0, 28.0, 18.0);
        roadCamera.setTarget(0.0, 0.3, 0.0);
    } else if (name == "tee" || name == "y" || name == "fork" || name == "skew" || name == "t-junction" ||
               name == "y-junction") {
        roadCamera.setEye(25.0, 27.0, 28.0);
        roadCamera.setTarget(0.0, 0.4, 0.0);
    } else if (name == "sloped-t" || name == "curve-uphill") {
        roadCamera.setEye(28.0, 22.0, 29.0);
        roadCamera.setTarget(-1.0, 3.3, 0.0);
    } else if (name == "tight-turn") {
        roadCamera.setEye(-2.0, 14.0, 12.0);
        roadCamera.setTarget(-4.2, 0.15, 0.0);
    } else if (name == "roundabout") {
        roadCamera.setEye(33.0, 34.0, 31.0);
        roadCamera.setTarget(0.0, 0.5, 0.0);
    } else {
        // interchange — overview showing ground cross, diagonal deck, and ramps
        roadCamera.setEye(56.0, 48.0, 52.0);
        roadCamera.setTarget(0.0, 4.0, 0.0);
    }
}

function roadBuildScene(name, roadType) {
    local railway = roadType == "railway";
    local params = roadRequire(procgen.newParams(), "new params").value;
    roadRequire(params.setSeed(1), "seed");
    roadRequire(params.setString("scene", name), "scene");
    roadRequire(params.setString("roadType", roadType), "roadType");
    roadRequire(params.setFloat("span", (name == "interchange" || name == "roundabout") ? 48.0 :
                            (name == "cross" || name == "tee" || name == "y" || name == "fork" || name == "skew" ?
                                 28.0 : 32.0)), "span");
    roadRequire(params.setFloat("bridgeHeight", name == "interchange" ? 8.0 : 6.0), "bridgeHeight");
    roadRequire(params.setInt("lanes", railway ? 1 : (name == "tight-turn" ? 1 : 2)), "lanes");
    local segs = 28;
    if (name == "curve" || name == "bridge" || name == "curve-uphill") segs = 48;
    if (name == "interchange") segs = 20;
    if (name == "roundabout") segs = 32;
    roadRequire(params.setInt("pathSegments", segs), "pathSegments");
    roadRequire(params.setBool("piers", true), "piers");
    roadRequire(params.setBool("markings", !railway), "markings");
    // The tight-turn scene exists specifically to inspect the generated turn ribbon.
    roadRequire(params.setBool("navigation", name == "tight-turn"), "navigation");
    roadRequire(params.setBool("junctions", name != "straight" && name != "curve" && name != "bridge"), "junctions");

    local cpu = roadRequire(procgen.buildMesh("mesh.roadNetwork", params), "buildMesh").value;
    print("PROCEDURAL_ROAD_BAKE_DONE scene=" + name + " roadType=" + roadType +
          " verts=" + cpu.getVertexCount() + " groups=" + cpu.getGroupCount() + "\n");
    local groupSummary = "";
    local components = [];
    for (local i = 0; i < cpu.getGroupCount(); ++i) {
        local component = cpu.copyGroup(i);
        if (component == null || component.empty()) continue;
        local mesh = roadRequire(procgen.uploadMesh(component, gfx), "upload " + name + " " + i).value;
        local gname = cpu.getGroupName(i);
        local key = roadType + "/" + gname;
        if (!(key in roadMaterials)) {
            local style = roadStyleForGroup(gname, railway);
            local material = (!railway && gname == "asphalt") ? roadBuildAsphaltMaterial(style) : gfx.newMaterial();
            if (railway || gname != "asphalt") {
                material.setTint(style[0], style[1], style[2], 1.0);
                material.setRoughness(style[3]);
                material.setMetallic(style[4]);
                material.setReceiveLight(style[5]);
                if (!style[5]) material.setShadingModel("unlit");
            }
            roadMaterials[key] <- material;
        }
        components.append({mesh = mesh, group = gname, material = roadMaterials[key]});
        groupSummary += gname + ":" + component.getVertexCount() + " ";
    }
    if (components.len() == 0) throw "road scene has no renderable groups";
    foreach (i, component in components) {
        if (i == roadParts.len()) roadParts.append(eve.Renderable3D());
        local part = roadParts[i];
        local group = component.group;
        part.setMesh(component.mesh);
        part.setMaterial(component.material);
        part.setCastShadow(group != "nav" && group != "marking" && group != "markingYellow");
        part.setReceiveShadow(group == "asphalt" || group == "sidewalk" || group == "deck" || group == "curb");
        part.setVisible(true);
    }
    for (local i = components.len(); i < roadParts.len(); ++i) roadParts[i].setVisible(false);
    roadSceneName = name;
    roadTypeName = roadType;
    roadFrame = 0;
    roadCaptureAttempted = false;

    // Interchange needs a larger ground plate.
    if (roadGround != null) {
        local gscale = name == "interchange" ? 110.0 : 70.0;
        roadGround.setScale(gscale, 0.4, gscale);
    }

    roadCameraForScene(name);
    print("PROCEDURAL_ROAD_SCENE scene=" + name + " roadType=" + roadTypeName +
          " verts=" + cpu.getVertexCount() +
          " groups=" + cpu.getGroupCount() + " parts=" + components.len() + " [" + groupSummary + "]\n");
    roadReady = true;
}

if (roadCamera == null) {
    roadCamera = eve.Camera3D();
    roadCamera.setUp(0.0, 1.0, 0.0);
    roadCamera.setFov(42.0);
    roadCamera.setClipPlanes(0.5, 280.0);
    roadCamera.setAmbient(0.42, 0.44, 0.48);
    roadCamera.setActive(true);
    gfx.setDirectionalLight(-0.40, -1.0, -0.30, 1.55, 1.48, 1.35);
    gfx.setBackgroundColor(0.55, 0.18, 0.14, 1.0);
}

if (roadGround == null) {
    roadGround = eve.Renderable3D();
    roadGround.setMesh(gfx.newMeshCube(1.0));
    roadGround.setPosition(0.0, -0.55, 0.0);
    roadGround.setScale(70.0, 0.4, 70.0);
    local groundMat = gfx.newMaterial();
    groundMat.setTint(0.78, 0.16, 0.12, 1.0);
    groundMat.setRoughness(0.98);
    roadGround.setMaterial(groundMat);
    roadGround.setCastShadow(false);
    roadGround.setReceiveShadow(true);
}

if (!roadReady) {
    local boot = "straight";
    local content = fs.readText("scene.txt");
    local end = 0;
    while (end < content.len() && content[end] != '\n' &&
           content[end] != '\r' && content[end] != ' ') ++end;
    local selection = content.slice(0, end);
    if (selection == "railway" || selection == "highway") {
        roadTypeName = selection;
    } else if (selection == "gallery") {
        roadGalleryMode = true;
        roadGalleryIndex = 0;
        boot = roadSceneList[0];
    } else if (roadSceneList.find(selection) != null) {
        boot = selection;
    }
    roadBuildScene(boot, roadTypeName);
}

function eve_update(dt) {
    if (!roadReady) return;
    roadFrame += 1;

    local nextScene = roadSceneName;
    local nextType = roadTypeName;
    foreach (binding in roadShortcuts) {
        if (key_just_pressed(binding[0])) nextScene = binding[1];
    }
    if (key_just_pressed("g")) nextType = roadTypeName == "railway" ? "highway" : "railway";
    if (nextScene != roadSceneName || nextType != roadTypeName) {
        try {
            roadBuildScene(nextScene, nextType);
        } catch (error) {
            print("procedural-road rejected preview: " + error + "\n");
        }
    }

    if (!roadCaptureAttempted && roadFrame > 24) {
        roadCaptureAttempted = true;
        local capturePath = "procedural-road-" + roadTypeName + "-" + roadSceneName + ".png";
        if (!gfx.saveFramePng(capturePath)) {
            print("procedural-road: could not save " + capturePath + "\n");
            return;
        }
        print("procedural-road: screenshot " + capturePath + "\n");
        if (roadGalleryMode && roadGalleryIndex + 1 < roadSceneList.len()) {
            roadGalleryIndex += 1;
            roadBuildScene(roadSceneList[roadGalleryIndex], roadTypeName);
        }
    }
}

function eve_render() { gfx.clear(); gfx.render3D(); }
