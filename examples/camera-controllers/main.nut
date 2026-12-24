// 3D 摄像机控制器示例：演示 eve.CameraController 的多种视角行为。
//   - follow      自动追踪"核心玩家"（第三人称跟随）
//   - orbit       自动盘旋
//   - topdown     俯视
//   - firstperson 第一人称
//   - cinematic   过场（一组命名视角之间平滑自动切换）
//   - lockon      两个移动目标的自动取景
// 运行：make run/win32-debug GAME=examples/camera-controllers

persist players = []
persist markers = []
persist ctrl = null
persist cam = null
persist mode = "follow"
persist spin = true
persist uiReady = false
persist animT = 0.0
persist statusWas = ""
persist cameraDebugWas = ""
persist spinWas = false
persist fpYaw = 0.0
persist fpPitch = 0.0

persist timelinePanelVisible = false
persist orbitCutTime = 3.0
persist orbitBlend = 0.8
persist orbitCurve = 0
persist railTangent = false
persist cameraSplitEnabled = false
persist splitCamera = null
persist splitController = null
persist splitLeft = null
persist splitRight = null

local BLEND_CURVES = ["smoothstep", "linear", "easeIn", "easeOut"];

function makeSphere(r, g, b, metallic, roughness) {
    local ent = eve.Renderable3D();
    ent.setMesh(gfx.newMeshSphere(32, 16));
    ent.setTint(r, g, b, 1.0);
    ent.setMetallic(metallic);
    ent.setRoughness(roughness);
    ent.setCastShadow(true);
    ent.setReceiveShadow(true);
    return ent;
}

function buildScene() {
    // 地面
    local ground = makeSphere(0.35, 0.4, 0.45, 0.05, 0.9);
    ground.setScale(1.0, 0.15, 1.0);
    ground.setPosition(0.0, -1.6, 0.0);
    markers.push(ground);

    // 场景标记柱（orbit / cinematic 的观察对象）
    local markerColors = [[0.9, 0.35, 0.3], [0.3, 0.7, 0.9], [0.9, 0.75, 0.3]];
    for (local i = 0; i < 3; i++) {
        local a = i * (6.2832 / 3.0);
        local m = makeSphere(markerColors[i][0], markerColors[i][1], markerColors[i][2], 0.1, 0.4);
        m.setScale(0.8, 2.4, 0.8);
        m.setPosition(cos(a) * 6.0, 0.6, sin(a) * 6.0);
        markers.push(m);
    }

    // "核心玩家"：一个会移动的球，供 follow / firstperson 追踪
    for (local i = 0; i < 5; i++) {
        local p = makeSphere(0.25 + i * 0.1, 0.9, 0.4, 0.3, 0.5);
        p.setScale(0.55, 0.55, 0.55);
        players.push(p);
    }
}

function setupCameraController() {
    cam = eve.Camera3D();
    cam.setEye(0.0, 3.0, 8.0);
    cam.setTarget(0.0, 1.0, 0.0);
    cam.setFov(50.0);
    cam.setAmbient(0.3, 0.32, 0.34);
    gfx.setDirectionalLight(-0.4, 0.9, 0.35, 1.9, 1.6, 1.3);

    ctrl = eve.CameraController();
    ctrl.setCamera(cam);
    ctrl.setMode("follow");
    ctrl.setTarget(0.0, 1.0, 0.0);
    ctrl.setOffset(0.0, 2.6, 6.0);
    ctrl.setSmooth(6.0);
    ctrl.setPositionSmooth(7.0);
    ctrl.setTargetSmooth(10.0);
    ctrl.setComposition(0.08, 0.04);
    ctrl.setDeadZone(0.15);
    ctrl.setFov(50.0);

    // 静态遮挡探针：相机会在盒体前缩进，解除遮挡后平滑恢复。
    ctrl.setCollisionEnabled(true);
    ctrl.setCollisionRadius(0.3);
    ctrl.setCollisionRecovery(4.0);
    ctrl.setOcclusionOffsets(4.0, 3.0);
    ctrl.addCollisionBox(-1.2, -1.6, 1.5, 1.2, 2.5, 2.0);

    // Rig 是可复用的参数快照；Director 按 priority / enabled 选择。
    ctrl.addRig("follow", "follow", 10);
    ctrl.setMode("orbit"); ctrl.setRadius(10.0); ctrl.setElevation(30.0);
    ctrl.addRig("orbit", "orbit", 10);
    ctrl.setMode("topdown"); ctrl.setRadius(12.0);
    ctrl.addRig("topdown", "topdown", 10);
    ctrl.setMode("firstperson"); ctrl.setFov(65.0);
    ctrl.addRig("firstperson", "firstperson", 10);
    ctrl.setMode("cinematic"); ctrl.setFov(48.0);
    ctrl.addRig("cinematic", "cinematic", 10);
    ctrl.setMode("lockon"); ctrl.setFov(35.0);
    ctrl.addRig("lockon", "lockon", 10);
    ctrl.setRigTransition("", "", 0.35, "smoothstep");
    ctrl.setRigTransition("follow", "lockon", 0.55, "easeOut");

    // cinematic 用的一组命名视角
    ctrl.addView("front",  0.0, 3.0, 12.0, 0.0, 1.0, 0.0);
    ctrl.addView("side",   14.0, 3.0, 0.0, 0.0, 1.0, 0.0);
    ctrl.addView("high",   8.0, 9.0, 8.0, 0.0, 1.0, 0.0);
    ctrl.addView("close",  0.0, 2.0, 4.0, 0.0, 1.0, 0.0);

    // Timeline 切换 Rig 并产生可被全局 Event 或 controller 消费的 marker。
    ctrl.setEventSink(platform_event);
    ctrl.addTimelineCut(0.0, "cinematic", 0.0);
    ctrl.addTimelineEvent(1.0, "camera.beat", "front");
    ctrl.addTimelineCutWithCurve(orbitCutTime, "orbit", orbitBlend, BLEND_CURVES[orbitCurve]);
    ctrl.addTimelineEvent(3.0, "camera.beat", "orbit");
    ctrl.addTimelineCut(6.0, "cinematic", 0.8);
    ctrl.setTimelinePose(0.0, 0.0, 3.0, 12.0, 0.0, 1.0, 0.0);
    ctrl.setTimelinePose(2.0, 3.0, 3.5, 11.0, 0.0, 1.0, 0.0);
    ctrl.setTimelinePose(6.8, 8.0, 6.0, 6.0, 0.0, 1.0, 0.0);
    ctrl.setTimelineRail("lookAt", true);

    ctrl.activateRig("follow", 0.0);
    ctrl.snap();
}

function buildPanel() {
    ui.setTheme("dark");
    ui.setNavKeyboard(true);
    ui.beginBuild();
    ui.beginWindow("CAMERA CONTROLLERS", "root");
    ui.text("Choose a camera behavior", "eyebrow");
    ui.text(mode, "mode");
    ui.button("follow (1)", "m_follow");
    ui.button("orbit (2)", "m_orbit");
    ui.button("topdown (3)", "m_topdown");
    ui.button("firstperson (4)", "m_firstperson");
    ui.button("cinematic (5)", "m_cinematic");
    ui.button("lockon (6)", "m_lockon");
    ui.button("Edit timeline", "edit_timeline");
    ui.button("Toggle split view", "split");
    ui.button("FOV -5", "fov_minus");
    ui.button("FOV +5", "fov_plus");
    ui.text("", "camera_debug");
    ui.text("Spin enabled (space)", "spinlab");
    ui.text("Ready.", "status");
    ui.end();
    ui.mountBuildAs("cam");
    ui.select("cam");
    ui.setHostOverlay(true);
    ui.setHostPos(900.0, 30.0, 0.0, 0.0);
    ui.setHostSize(260.0, 620.0);
    uiReady = true;
}

function buildTimelinePanel() {
    ui.beginBuild();
    ui.beginWindow("TIMELINE", "root");
    ui.slider("Playhead", 0.0, 0.0, 6.8, "playhead");
    ui.slider("FOV key at playhead", 48.0, 20.0, 100.0, "key_fov");
    ui.slider("Orbit cut time", orbitCutTime, 0.2, 5.0, "cut_time");
    ui.slider("Orbit blend duration", orbitBlend, 0.0, 1.5, "blend_duration");
    ui.button("Cycle blend curve", "curve");
    ui.button("Play / pause", "play");
    ui.button("Toggle rail orientation", "rail");
    ui.text("smoothstep | lookAt", "curve_status");
    ui.end();
    ui.mountBuildAs("camera_edit");
    ui.select("camera_edit");
    ui.setHostOverlay(true);
    ui.setHostPos(20.0, 30.0, 0.0, 0.0);
    ui.setHostSize(300.0, 390.0);
    ui.setHostVisible(false);
}

function toggleTimelinePanel() {
    timelinePanelVisible = !timelinePanelVisible;
    ui.select("camera_edit");
    ui.setHostVisible(timelinePanelVisible);
    if (timelinePanelVisible) {
        setMode("cinematic");
        ctrl.pauseTimeline();
        ui.select("camera_edit");
        ui.setValue("playhead", ctrl.getTimelineTime());
    }
}

function setOrbitCut(time, blend, curveIndex) {
    if (ctrl.editTimelineCut(orbitCutTime, time, "orbit", blend, BLEND_CURVES[curveIndex])) {
        orbitCutTime = time;
        orbitBlend = blend;
        orbitCurve = curveIndex;
    }
}

function toggleSplit() {
    if (splitController == null) {
        splitCamera = eve.Camera3D();
        splitCamera.setActive(false);
        splitCamera.setAmbient(0.3, 0.32, 0.34);
        splitController = eve.CameraController();
        splitController.setCamera(splitCamera);
        splitController.setOffset(7.0, 3.0, 8.0);
        splitController.setFov(48.0);
        splitController.addRig("overview", "follow", 10);
        splitController.setRadius(14.0);
        splitController.addRig("zone_top", "topdown", 0);
        splitController.setRigZone("east", "zone_top", 10, 1.0, -2.0, -4.0, 4.0, 4.0, 4.0);
        splitController.setZoneExitMargin(0.35);
        splitController.setRigTransition("", "", 0.45, "easeOut");
        local panelWidth = (gfx.getWidth() / 2).tointeger();
        local panelHeight = gfx.getHeight().tointeger();
        splitLeft = gfx.newCanvas(panelWidth, panelHeight);
        splitRight = gfx.newCanvas(panelWidth, panelHeight);
    }
    cameraSplitEnabled = !cameraSplitEnabled;
}

function setMode(m) {
    if (m != "cinematic" && timelinePanelVisible) {
        timelinePanelVisible = false;
        ui.select("camera_edit");
        ui.setHostVisible(false);
    }
    mode = m;
    ctrl.transitionToRig(m);
    if (m == "cinematic") {
        ctrl.seekTimeline(0.0, false);
        ctrl.playTimeline(true);
    } else {
        ctrl.pauseTimeline();
        ctrl.stopSequence();
        ctrl.setTarget(0.0, 1.0, 0.0);
        if (m == "orbit") { ctrl.setRadius(10.0); ctrl.setElevation(30.0); ctrl.setOrbitSpeed(20.0); }
        else if (m == "topdown") { ctrl.setRadius(12.0); }
    }
    if (uiReady) {
        ui.select("cam");
        ui.setText("mode", m);
        ui.setText("status", "Mode: " + m);
    }
}

eve_init = function() {
    gfx.setBackgroundColor(0.05, 0.06, 0.08, 1.0);
    buildScene();
    setupCameraController();
    if (!uiReady) { buildPanel(); buildTimelinePanel(); }
};

eve_update = function(dt) {
    animT += dt;

    // 让"核心玩家"沿圆环移动，便于观察自动追踪 / 盘旋
    local px = cos(animT * 0.6) * 3.0;
    local pz = sin(animT * 0.6) * 3.0;
    local py = 0.7 + sin(animT * 1.3) * 0.6;
    for (local i = 0; i < players.len(); i++) {
        local lead = i * 0.5;
        players[i].setPosition(cos(animT * 0.6 + lead) * 3.0,
                               py,
                               sin(animT * 0.6 + lead) * 3.0);
    }

    if (splitController != null) splitController.setZoneAnchor(px, py, pz);

    // follow / firstperson / lockon 追踪移动的"核心玩家"
    if (mode == "follow" || mode == "firstperson" || mode == "lockon") {
        ctrl.setTarget(px, py, pz);
    }

    if (mode == "lockon") {
        local height = gfx.getHeight();
        if (height > 0) {
            local aspect = cameraSplitEnabled ? 1.0 * splitLeft.getWidth() / splitLeft.getHeight() : 1.0 * gfx.getWidth() / height;
            ctrl.setLockOnFraming(aspect, 0.1, 95.0);
        }
        local lead = 1.5 + sin(animT * 0.8) * 0.5;
        local rivalX = cos(animT * 0.6 + lead) * 3.0;
        local rivalZ = sin(animT * 0.6 + lead) * 3.0;
        local rivalY = py + 1.5 + sin(animT) * 1.0;
        players[4].setPosition(rivalX, rivalY, rivalZ);
        ctrl.setSecondaryTarget(rivalX, rivalY, rivalZ);
    }

    // 空格切换自动盘旋（orbit）
    local space = keyboard.isDown("Space");
    local spinPressed = space && !spinWas;
    spinWas = space;
    if (spinPressed) {
        spin = !spin;
        ctrl.setOrbitSpeed(spin ? 20.0 : 0.0);
    }

    // firstperson：方向键调整朝向
    if (mode == "firstperson") {
        if (keyboard.isDown("left"))  fpYaw = fpYaw - 90.0 * dt;
        if (keyboard.isDown("right")) fpYaw = fpYaw + 90.0 * dt;
        if (keyboard.isDown("up"))    fpPitch = fpPitch + 90.0 * dt;
        if (keyboard.isDown("down"))  fpPitch = fpPitch - 90.0 * dt;
        ctrl.setYaw(fpYaw);
        ctrl.setPitch(fpPitch);
    }

    // UI 交互
    local clicked = ui.consumeClick();
    while (clicked != "") {
        ui.select("cam");
        if (clicked == "cam/m_follow") setMode("follow");
        else if (clicked == "cam/m_orbit") setMode("orbit");
        else if (clicked == "cam/m_topdown") setMode("topdown");
        else if (clicked == "cam/m_firstperson") setMode("firstperson");
        else if (clicked == "cam/m_cinematic") setMode("cinematic");
        else if (clicked == "cam/m_lockon") setMode("lockon");
        else if (clicked == "cam/fov_minus") ctrl.setFov(ctrl.getFov() - 5.0);
        else if (clicked == "cam/fov_plus") ctrl.setFov(ctrl.getFov() + 5.0);
        else if (clicked == "cam/edit_timeline") toggleTimelinePanel();
        else if (clicked == "cam/split") toggleSplit();
        else if (clicked == "camera_edit/play") {
            if (ctrl.isTimelinePlaying()) ctrl.pauseTimeline();
            else ctrl.playTimeline(true);
        } else if (clicked == "camera_edit/curve") {
            setOrbitCut(orbitCutTime, orbitBlend, (orbitCurve + 1) % BLEND_CURVES.len());
        } else if (clicked == "camera_edit/rail") {
            railTangent = !railTangent;
            ctrl.setTimelineRail(railTangent ? "tangent" : "lookAt", true);
        }
        clicked = ui.consumeClick();
    }

    local changed = ui.consumeChange();
    while (changed != "") {
        if (timelinePanelVisible && mode == "cinematic") {
            ui.select("camera_edit");
            if (changed == "camera_edit/playhead") {
                ctrl.pauseTimeline();
                ctrl.seekTimeline(ui.getValue("playhead"), false);
                ctrl.snap();
            } else if (changed == "camera_edit/key_fov") {
                ctrl.pauseTimeline();
                ctrl.setTimelineFloat(ctrl.getTimelineTime(), "fov", ui.getValue("key_fov"));
            } else if (changed == "camera_edit/cut_time") {
                setOrbitCut(ui.getValue("cut_time"), orbitBlend, orbitCurve);
            } else if (changed == "camera_edit/blend_duration") {
                setOrbitCut(orbitCutTime, ui.getValue("blend_duration"), orbitCurve);
            }
        }
        changed = ui.consumeChange();
    }

    // 数字键 1-6 直接切换模式
    local keyModes = [["1", "follow"], ["2", "orbit"], ["3", "topdown"], ["4", "firstperson"], ["5", "cinematic"], ["6", "lockon"]];
    foreach (pair in keyModes) {
        if (key_just_pressed(pair[0]) && mode != pair[1]) { setMode(pair[1]); }
    }
};

eve_camera_update = function(dt) {
    ctrl.update(dt);
    if (cameraSplitEnabled) splitController.update(dt);
    if (timelinePanelVisible) {
        ui.select("camera_edit");
        ui.setText("curve_status", format("%.2fs | %s | %s", ctrl.getTimelineTime(),
                                         BLEND_CURVES[orbitCurve], railTangent ? "tangent" : "lookAt"));
    }

    if (uiReady) {
        local state = ctrl.debugState();
        local hit = state.obstructed ? (state.bodyId < 0 ? "static" : state.bodyId.tostring()) : "clear";
        if (state.occlusionCandidate >= 0) hit = ["right", "left", "up"][state.occlusionCandidate];
        local label = format("%s  %d%%  FOV %.1f\nFrame %.2f, %.2f  Probe %s",
                             state.activeRig, (state.blendWeight * 100).tointeger(), state.fov,
                             state.compositionX, state.compositionY, hit);
        if (label != cameraDebugWas) {
            ui.select("cam");
            ui.setText("camera_debug", label);
            cameraDebugWas = label;
        }
    }

    local marker = ctrl.consumeTimelineEvent();
    if (marker != "" && uiReady) {
        ui.select("cam");
        ui.setText("status", marker + ": " + ctrl.getTimelineEventData());
    }
};

eve_render = function() {
    gfx.clear();
    if (cameraSplitEnabled) camera.renderSplit(gfx, ctrl, splitLeft, splitController, splitRight, true, 0.5);
    else gfx.render3D();
    ui.beginFrameAndRender();
};
