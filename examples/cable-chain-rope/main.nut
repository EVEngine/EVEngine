// Steel cable / iron chain / hemp rope gallery.
// Mesh recipes: mesh.cable | mesh.chain | mesh.rope
// PBR recipes:  pbr.cable.steel | pbr.chain.iron | pbr.rope.hemp
// Run: make run/<platform>-debug GAME=examples/cable-chain-rope

persist lab = {
    items = [],
    supports = [],
    active = 0,
    segments = 4,
    segLength = 1.0,
    seed = 1847,
    autoSpin = false,
    yaw = 0.0,
    camera = null,
    uiReady = false,
    rWasDown = false,
    tabWas = false,
    plusWas = false,
    minusWas = false,
}

local RECIPES = [
    {
        mesh = "mesh.cable",
        pbr = "pbr.cable.steel",
        label = "Steel Cable",
        radius = 0.08,
        thickness = 0.022,
        strands = 6,
        twists = 1,
        metallic = 0.92,
        roughness = 0.32,
        tint = { r = 0.85, g = 0.87, b = 0.90 },
    },
    {
        mesh = "mesh.chain",
        pbr = "pbr.chain.iron",
        label = "Iron Chain",
        radius = 0.12,
        thickness = 0.035,
        strands = 2,
        twists = 1,
        metallic = 0.78,
        roughness = 0.45,
        tint = { r = 0.72, g = 0.70, b = 0.66 },
    },
    {
        mesh = "mesh.rope",
        pbr = "pbr.rope.hemp",
        label = "Hemp Rope",
        radius = 0.10,
        thickness = 0.045,
        strands = 3,
        twists = 1,
        metallic = 0.02,
        roughness = 0.72,
        tint = { r = 0.78, g = 0.62, b = 0.38 },
    },
]

function fixtureValue(result, operation) {
    if (!result.ok) throw operation + ": " + result.status.summary
    return result.value
}

function buildOne(spec, segments, segLength, seed) {
    local p = fixtureValue(procgen.newParams(), "Mesh parameters")
    fixtureValue(p.setInt("segments", segments), "Set fixture parameter")
    fixtureValue(p.setFloat("segLength", segLength), "Set fixture parameter")
    fixtureValue(p.setFloat("radius", spec.radius), "Set fixture parameter")
    fixtureValue(p.setFloat("thickness", spec.thickness), "Set fixture parameter")
    fixtureValue(p.setInt("strands", spec.strands), "Set fixture parameter")
    fixtureValue(p.setInt("twists", spec.twists), "Set fixture parameter")
    fixtureValue(p.setFloat("uvRepeat", 2.0), "Set fixture parameter")
    fixtureValue(p.setInt("lengthSegs", 20), "Set fixture parameter")
    fixtureValue(p.setInt("radialSegs", 8), "Set fixture parameter")
    fixtureValue(p.setInt("majorSegs", 20), "Set fixture parameter")
    fixtureValue(p.setInt("minorSegs", 8), "Set fixture parameter")

    local mesh = fixtureValue(procgen.generateMesh(spec.mesh, p, gfx), spec.mesh)

    local tp = fixtureValue(procgen.newParams(), "Material parameters")
    fixtureValue(tp.setSeed(seed), "Material seed")
    fixtureValue(tp.setSize(256, 256), "Material texture size")
    fixtureValue(tp.setInt("seamless", 1), "Set fixture parameter")
    fixtureValue(tp.setInt("strands", spec.strands), "Set fixture parameter")
    fixtureValue(tp.setFloat("twist", 2.5), "Set fixture parameter")
    fixtureValue(tp.setFloat("gap", 0.12), "Set fixture parameter")
    fixtureValue(tp.setFloat("wear", 0.25), "Set fixture parameter")
    local maps = fixtureValue(procgen.generatePbrMaterial(spec.pbr, tp), spec.pbr)
    local albedo = gfx.newTexture(maps.getAlbedo(), true, true)
    local normal = gfx.newTexture(maps.getNormal(), true, true)
    local height = gfx.newTexture(maps.getHeight(), true, true)
    maps.destroy()

    local mat = gfx.newMaterial()
    mat.setAlbedoTexture(albedo)
    mat.setNormalTexture(normal)
    mat.setHeightTexture(height)
    mat.setMetallic(spec.metallic)
    mat.setRoughness(spec.roughness)
    mat.setParallax(0.018, 8.0, 20.0)

    local ent = eve.Renderable3D()
    ent.setVisible(false)
    ent.setMesh(mesh)
    ent.setMaterial(mat)
    ent.setTexture(albedo)
    ent.setNormalTexture(normal)
    ent.setHeightTexture(height)
    ent.setTint(spec.tint.r, spec.tint.g, spec.tint.b, 1.0)
    ent.setMetallic(spec.metallic)
    ent.setRoughness(spec.roughness)
    ent.setCastShadow(true)
    ent.setReceiveShadow(true)
    return { ent = ent }
}

function refreshFixtureSelection() {
    if (lab.uiReady) {
        local cur = RECIPES[lab.active]
        ui.select("lab")
        ui.setValue("segments",lab.segments.tofloat())
        ui.setValue("segLength",lab.segLength)
        ui.setText("status", cur.label + "  segs=" + lab.segments + "  seed=" + lab.seed)
        ui.setText("recipe", cur.mesh + " + " + cur.pbr)
    }
    fitFixtureGallery()
}

function rebuild(segments, segLength, seed) {
    local candidates = []
    try {
        foreach (i, spec in RECIPES) {
            local item = buildOne(spec, segments, segLength, seed)
            item.ent.setPosition(-segments * segLength * 0.5, 0.0, (i - 1) * 1.1)
            candidates.push(item)
        }
    } catch (error) {
        if (lab.items.len() == 0) throw error
        refreshFixtureSelection()
        ui.setText("status", error.tostring())
        return
    }
    foreach (item in lab.items) if (item != null) item.ent.setVisible(false)
    lab.items = candidates
    lab.segments = segments
    lab.segLength = segLength
    lab.seed = seed
    foreach (item in candidates) item.ent.setVisible(true)
    refreshFixtureSelection()
    print("CABLE_CHAIN_ROPE_PASS active=" + lab.active + " segments=" + lab.segments)
}

function buildPanel() {
    ui.setTheme("dark")
    ui.setNavKeyboard(true)
    ui.beginBuild()
    ui.beginWindow("CABLE / CHAIN / ROPE", "root")
    ui.textWrapped("Steel / iron / hemp : back to front",300.0,"eyebrow")
    ui.textWrapped("mesh.cable + pbr.cable.steel",300.0,"recipe")
    ui.slider("Units", lab.segments.tofloat(), 1.0, 24.0, "segments")
    ui.slider("Length", lab.segLength, 0.4, 3.0, "segLength")
    ui.button("Next fixture", "next")
    ui.button("New seed", "randomize")
    ui.button("Rebuild", "rebuild")
    ui.button("Pause rotation", "spin")
    ui.textWrapped("Tab select | +/- segments | R reseed",300.0,"hint")
    ui.textWrapped("Ready.",300.0,"status")
    ui.end()
    ui.mountBuildAs("lab")
    ui.select("lab")
    ui.setHostOverlay(true)
    ui.setHostPos(config.width-18.0, 20.0, 1.0, 0.0)
    ui.setHostSize(340.0,570.0)
    lab.uiReady = true
}

eve_init = function() {
    gfx.setBackgroundColor(0.08, 0.09, 0.10, 1.0)
    lab.camera = eve.Camera3D()
    lab.camera.setEye(0.0, 1.1, 3.4)
    lab.camera.setTarget(0.0, 0.0, 0.0)
    lab.camera.setFov(48.0)
    lab.camera.setAmbient(0.32, 0.33, 0.35)
    gfx.setDirectionalLight(-0.45, 0.9, 0.3, 1.85, 1.7, 1.5)
    if (!lab.uiReady) buildPanel()
    rebuild(lab.segments, lab.segLength, lab.seed)
}

eve_update = function(dt) {
    if (lab.autoSpin) {
        lab.yaw += dt * 0.45
        local distance=fixtureMax(6.0,lab.segments*lab.segLength*1.45)
        local ex = sin(lab.yaw)*distance
        local ez = cos(lab.yaw)*distance
        lab.camera.setEye(ex, 3.0, ez)
        lab.camera.setTarget(0.0, 0.0, 0.0)
    }

    local changed = ui.consumeChange()
    while (changed != "") {
        ui.select("lab")
        if (changed == "lab/segments") {
            local segments = ui.getValue("segments").tointeger()
            if (segments != lab.segments) rebuild(segments, lab.segLength, lab.seed)
        } else if (changed == "lab/segLength") {
            local length = ui.getValue("segLength")
            if (length != lab.segLength) rebuild(lab.segments, length, lab.seed)
        }
        changed = ui.consumeChange()
    }

    local clicked = ui.consumeClick()
    while (clicked != "") {
        if (clicked == "lab/next") {
            lab.active = (lab.active + 1) % RECIPES.len()
            refreshFixtureSelection()
        } else if (clicked == "lab/rebuild") {
            rebuild(lab.segments, lab.segLength, lab.seed)
        } else if (clicked == "lab/randomize") {
            rebuild(lab.segments, lab.segLength, (lab.seed * 1664525 + 1013904223) & 0x7fffffff)
        } else if (clicked == "lab/spin") {
            lab.autoSpin = !lab.autoSpin
        }
        clicked = ui.consumeClick()
    }

    local tabDown = keyboard.isDown("tab")
    local tabPressed = tabDown && !lab.tabWas
    lab.tabWas = tabDown
    if (tabPressed) {
        lab.active = (lab.active + 1) % RECIPES.len()
        refreshFixtureSelection()
    }

    local plus = keyboard.isDown("plus") || keyboard.isDown("equals")
    local wasPlus = lab.plusWas
    lab.plusWas = plus
    if (plus && !wasPlus && lab.segments < 24) rebuild(lab.segments + 1, lab.segLength, lab.seed)

    local minus = keyboard.isDown("minus")
    local wasMinus = lab.minusWas
    lab.minusWas = minus
    if (minus && !wasMinus && lab.segments > 1) {
        rebuild(lab.segments - 1, lab.segLength, lab.seed)
    }

    local rDown = keyboard.isDown("r") || keyboard.isDown("R")
    local rPressed = rDown && !lab.rWasDown
    lab.rWasDown = rDown
    if (rPressed) {
        rebuild(lab.segments, lab.segLength, (lab.seed * 1664525 + 1013904223) & 0x7fffffff)
    }
}

eve_render = function() {
    gfx.clear()
    gfx.render3D()
    ui.beginFrameAndRender()
}

function fitFixtureGallery() {
    local half=lab.segments*lab.segLength*0.5;
    lab.camera.setClipPlanes(0.05,500.0);
    lab.camera.setEye(0.5,fixtureMax(3.2,half*0.75),fixtureMax(6.0,half*3.1));
    lab.camera.setTarget(0.65,-0.1,0.0);
    if(lab.supports.len()==0) {
        local mesh=gfx.newMeshCube(1.0);
        for(local i=0;i<7;i++) {
            local e=eve.Renderable3D();e.setMesh(mesh);e.setRoughness(0.85);
            e.setTint(0.18,0.23,0.25,1.0);lab.supports.push(e);
        }
    }
    local i=0;
    for(local row=-1;row<=1;row++)for(local side=-1;side<=1;side+=2) {
        local e=lab.supports[i++];e.setPosition(side*half,-0.25,row*1.1);
        e.setScale(0.20,0.55,0.42);
        e.setTint(row==lab.active-1?0.48:0.18,row==lab.active-1?0.33:0.23,0.18,1.0);
    }
    lab.supports[6].setPosition(0.0,-0.59,0.0);lab.supports[6].setScale(half*2+1.0,0.15,3.5);
}

function fixtureMax(a,b) {return a>b?a:b;}
