local state = {};

function checked(result) {
    if (!result.ok) throw result.status.summary;
    return "value" in result ? result.value : null;
}

function makeLeg(anim, prefix, upper, lower) {
    local skeleton = anim.newSkeleton();
    skeleton.addBone(prefix + "Hip", -1);
    skeleton.addBone(prefix + "Knee", 0);
    skeleton.addBone(prefix + "Foot", 1);
    skeleton.setBindPosition(1, 0.0, -upper, 0.0);
    skeleton.setBindPosition(2, 0.0, -lower, 0.0);
    return skeleton;
}

function configureProfile() {
    ui.select("Retarget");
    local chain = eve.AnimRetargetChain();
    chain.sourceRoot = "SourceHip";
    chain.sourceTip = "SourceFoot";
    chain.targetRoot = "TargetHip";
    chain.targetTip = "TargetFoot";
    chain.fkWeight = ui.getValue("fk");
    chain.ikWeight = ui.getValue("ik");
    chain.strideScale = ui.getValue("stride");
    chain.speedPlantThreshold = ui.getValue("plant");
    checked(state.profile.addRetargetChain(chain));
}

function updateReport() {
    local rows = checked(state.editor.getComparisonReports());
    local report = rows[0];
    ui.select("Retarget");
    ui.setText("errors", format("Contact RMS  %.4f to %.4f  |  planted samples %d",
                                report.rmsBefore, report.rmsAfter, report.plantedFrames));
}

eve_init <- function() {
    local anim = eve.Animation();
    state.source <- makeLeg(anim, "Source", 1.0, 1.0);
    state.target <- makeLeg(anim, "Target", 0.95, 1.35);
    state.sourcePose <- anim.newPose(3);
    state.targetPose <- anim.newPose(3);
    state.clip <- anim.newClip("Step");
    state.clip.setDuration(1.0);
    state.clip.setSampleRate(30.0);
    state.clip.setLoop(false);
    state.clip.addPositionKey(0, 0.0, 0.0, 0.0, 0.0);
    state.clip.addPositionKey(0, 1.0, 0.0, 0.0, 0.35);
    state.clip.addRotationKey(1, 0.0, 0.0, 0.0, 0.0, 1.0);
    state.clip.addRotationKey(1, 0.55, 0.55, 0.0, 0.0, 0.8351647);
    state.clip.addRotationKey(1, 1.0, 0.55, 0.0, 0.0, 0.8351647);
    state.profile <- eve.AnimRetargetProfile();
    state.profile.setAutoRootScale(false);
    state.editor <- checked(eve.AnimationEditorModule().createRetargetEditor());
    state.baked <- anim.newClip("Baked step");
    state.previewBake <- false;
    ui.setTheme("dark");
    ui.beginBuild();
    ui.beginWindow("Chain Retarget", "root");
    ui.beginToolbar("commands");
    ui.button("Apply chain settings", "apply");
    ui.button("Bake clip", "bake");
    ui.button("Preview candidate", "candidate");
    ui.end();
    ui.slider("Time", 0.65, 0.0, 1.0, "time");
    ui.slider("FK weight", 1.0, 0.0, 1.0, "fk");
    ui.slider("IK weight", 1.0, 0.0, 1.0, "ik");
    ui.slider("Stride scale", 0.65, 0.0, 1.5, "stride");
    ui.slider("Plant speed threshold", 0.0, 0.0, 0.75, "plant");
    ui.text("Source skeleton (cyan)   |   Target skeleton (orange)", "labels");
    ui.viewport("comparison", 920.0, 310.0);
    ui.text("", "errors");
    ui.text("Candidate preview", "status");
    ui.end();
    ui.mountBuildAs("Retarget");
    ui.select("Retarget");
    ui.setHostPos(12.0, 8.0, 0.0, 0.0);
    ui.setHostSize(1010.0, 629.0);
    ui.setHostMovable(false);
    configureProfile();
    checked(state.editor.prepare(state.source, state.target, state.clip, state.profile));
    updateReport();
    state.proofFrame <- 0;
    state.proofCaptured <- false;
    if (getenv("EVE_IK_RETARGET_PROOF") == "1") {
        ui.setValue("stride", 0.8);
        configureProfile();
        checked(state.editor.setProfile(state.profile));
        checked(state.editor.bakeInto(state.baked));
        checked(state.editor.sampleComparison(0.65, state.sourcePose, state.targetPose));
        local previewZ = state.targetPose.getWorldPositionZ(2);
        state.baked.sample(0.65, state.targetPose, state.target);
        state.targetPose.computeWorld(state.target);
        local deltaZ = state.targetPose.getWorldPositionZ(2) - previewZ;
        if (deltaZ < -0.001 || deltaZ > 0.001)
            throw "Baked pose diverged from retarget preview";
        state.previewBake = true;
        updateReport();
        ui.setText("status", "Baked clip preview");
        print("ANIMATION_RETARGET_EDITOR_PROOF bake=true preview=true\n");
    }
    print("ANIMATION_RETARGET_EDITOR_READY\n");
};

eve_update <- function(dt) {
    ui.select("Retarget");
    for (local event = ui.consumeClick(); event != ""; event = ui.consumeClick()) {
        if (event.find("/apply") != null) {
            configureProfile();
            checked(state.editor.setProfile(state.profile));
            state.previewBake = false;
            updateReport();
            ui.setText("status", "Candidate preview");
        } else if (event.find("/bake") != null) {
            checked(state.editor.bakeInto(state.baked));
            state.previewBake = true;
            ui.setText("status", "Baked clip preview");
        } else if (event.find("/candidate") != null) {
            state.previewBake = false;
            ui.setText("status", "Candidate preview");
        }
    }
    local t = ui.getValue("time");
    checked(state.editor.sampleComparison(t, state.sourcePose, state.targetPose));
    if (state.previewBake) {
        state.baked.sample(t, state.targetPose, state.target);
        state.targetPose.computeWorld(state.target);
    }
};

function drawLeg(pose, center, red, green, blue) {
    local lastX = 0.0, lastY = 0.0;
    for (local bone = 0; bone < 3; ++bone) {
        local x = center + pose.getWorldPositionZ(bone) * 105.0;
        local y = 28.0 - pose.getWorldPositionY(bone) * 105.0;
        if (bone > 0) {
            for (local i = 0; i <= 50; ++i) {
                local amount = i / 50.0;
                gfx.drawSolidRect(lastX + (x - lastX) * amount, lastY + (y - lastY) * amount,
                                  3.0, 3.0, red, green, blue, 1.0);
            }
        }
        gfx.drawSolidRect(x - 4.0, y - 4.0, 9.0, 9.0, red, green, blue, 1.0);
        lastX = x;
        lastY = y;
    }
}

eve_render <- function() {
    gfx.clear();
    ui.select("Retarget");
    local target = ui.viewportCanvas("comparison");
    if (target != null) {
        gfx.setCanvas(target);
        gfx.clear();
        gfx.drawSolidRect(0.0, 0.0, 920.0, 310.0, 0.06, 0.08, 0.11, 1.0);
        gfx.drawSolidRect(460.0, 0.0, 1.0, 310.0, 0.18, 0.22, 0.28, 1.0);
        drawLeg(state.sourcePose, 205.0, 0.28, 0.83, 0.95);
        drawLeg(state.targetPose, 665.0, 0.99, 0.67, 0.31);
        gfx.setCanvas(null);
    }
    ui.beginFrameAndRender();
    if (getenv("EVE_IK_RETARGET_PROOF") == "1" && !state.proofCaptured && ++state.proofFrame >= 12) {
        local path = getenv("EVE_IK_PROOF_OUTPUT");
        if (path == null || path == "") path = "retarget-comparison.png";
        if (gfx.saveFramePng(path)) {
            state.proofCaptured = true;
            print("ANIMATION_RETARGET_EDITOR_CAPTURE " + path + "\n");
        }
    }
};
