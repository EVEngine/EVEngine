// Simple iron chain bridge composed from procgen recipes:
//   mesh.chain + pbr.chain.iron  — side suspension chains
//   mesh.rope  + pbr.rope.hemp   — handrail / hangers
//   mesh.bridge                 — wooden deck run
// Run: make run/<platform>-debug GAME=examples/iron-chain-bridge

persist bridge = {
    parts = [],
    segments = 10,
    seed = 2026,
    autoSpin = true,
    yaw = 0.35,
    camera = null,
    uiReady = false,
}
persist bridgeHangers = []
persist bridgeSurface = null
persist bridgePostMesh = null

function checked(result) {
    if (!result.ok) throw result.status.summary
    return result.value
}

function makePbrMaterial(recipeId, strands, twist, metallic, roughness) {
    local tp = checked(procgen.newParams())
    tp.setSeed(bridge.seed)
    tp.setSize(256, 256)
    tp.setInt("seamless", 1)
    tp.setInt("strands", strands)
    tp.setFloat("twist", twist)
    tp.setFloat("gap", 0.12)
    tp.setFloat("wear", 0.3)
    tp.setFloat("rust", 0.4)
    tp.setFloat("fiber", 0.7)
    local maps = checked(procgen.generatePbrMaterial(recipeId, tp))
    local albedo = gfx.newTexture(maps.getAlbedo(), true, true)
    local normal = gfx.newTexture(maps.getNormal(), true, true)
    local height = gfx.newTexture(maps.getHeight(), true, true)
    maps.destroy()
    if (albedo == null || normal == null || height == null) throw "texture upload failed: " + recipeId
    local mat = gfx.newMaterial()
    mat.setAlbedoTexture(albedo)
    mat.setNormalTexture(normal)
    mat.setHeightTexture(height)
    mat.setMetallic(metallic)
    mat.setRoughness(roughness)
    mat.setParallax(0.016, 8.0, 18.0)
    return mat
}

function makeMesh(recipe, segments, length, configure) {
    local params = checked(procgen.newParams())
    params.setInt("segments", segments)
    params.setFloat("segLength", length)
    configure(params)
    return checked(procgen.generateMesh(recipe, params, gfx))
}

function partAt(parts, index, r, g, b) {
    if (index == parts.len()) {
        local part = eve.Renderable3D()
        part.setTint(r, g, b, 1.0)
        part.setCastShadow(true)
        part.setReceiveShadow(true)
        parts.append(part)
    }
    return parts[index]
}

function placePart(part, mesh, x, y, z) {
    part.setMesh(mesh)
    part.setPosition(x, y, z)
    return part
}

function rebuild() {
    local half = bridge.segments * 0.55 * 0.5
    local chainY = 1.15
    local deckY = 0.55
    local railZ = 0.55

    // The two sides share generated mesh and material resources.
    local chain = makeMesh("mesh.chain", bridge.segments, 0.55, function(p) {
        p.setFloat("radius", 0.11)
        p.setFloat("thickness", 0.032)
        p.setInt("majorSegs", 18)
        p.setInt("minorSegs", 7)
        p.setFloat("uvRepeat", 1.5)
    })
    local deck = makeMesh("mesh.bridge", bridge.segments, 0.55, function(p) {
        p.setFloat("height", 0.35)
        p.setFloat("depth", 1.0)
        p.setFloat("thickness", 0.08)
        p.setFloat("uvRepeat", 2.0)
    })
    local rail = makeMesh("mesh.rope", bridge.segments, 0.55, function(p) {
        p.setFloat("radius", 0.04)
        p.setFloat("thickness", 0.018)
        p.setInt("strands", 3)
        p.setInt("twists", 1)
        p.setInt("lengthSegs", 14)
        p.setInt("radialSegs", 7)
        p.setFloat("uvRepeat", 2.5)
    })
    local hanger = makeMesh("mesh.rope", 1, chainY - deckY, function(p) {
        p.setFloat("radius", 0.025)
        p.setFloat("thickness", 0.012)
        p.setInt("strands", 3)
        p.setInt("twists", 1)
        p.setInt("lengthSegs", 8)
        p.setInt("radialSegs", 6)
    })
    if (bridgeSurface == null || bridgeSurface.seed != bridge.seed) {
        local iron = makePbrMaterial("pbr.chain.iron", 4, 1.5, 0.78, 0.48)
        local hemp = makePbrMaterial("pbr.rope.hemp", 3, 2.5, 0.02, 0.72)
        bridgeSurface = {seed = bridge.seed, iron = iron, hemp = hemp}
    }
    if (bridgePostMesh == null) bridgePostMesh = gfx.newMeshCube(1.0)

    // Publish only after every required mesh and material is available.
    local nextPart = 0
    foreach (side in [-railZ, railZ]) {
        local chainPart = partAt(bridge.parts, nextPart++, 0.70, 0.68, 0.64)
        placePart(chainPart, chain, -half, chainY, side).setMaterial(bridgeSurface.iron)
        local railPart = partAt(bridge.parts, nextPart++, 0.78, 0.62, 0.38)
        placePart(railPart, rail, -half, deckY + 0.55, side).setMaterial(bridgeSurface.hemp)
    }
    placePart(partAt(bridge.parts, nextPart++, 0.55, 0.38, 0.22), deck, -half, deckY, 0.0)

    local hangers = 0
    for (local i = 1; i < bridge.segments; i += 2) {
        local x = -half + i * 0.55
        foreach (side in [-railZ, railZ]) {
            local part = partAt(bridgeHangers, hangers++, 0.78, 0.62, 0.38)
            placePart(part, hanger, x, deckY, side)
            part.setRotation(0.0, 0.0, -3.14159265 * 0.5)
            part.setMaterial(bridgeSurface.hemp)
            part.setVisible(true)
        }
    }
    for (local i = hangers; i < bridgeHangers.len(); ++i)
        bridgeHangers[i].setVisible(false)

    foreach (side in [-1.0, 1.0]) {
        foreach (zSide in [-railZ, railZ]) {
            local post = partAt(bridge.parts, nextPart++, 0.35, 0.34, 0.32)
            placePart(post, bridgePostMesh, side * (half + 0.15), 0.8, zSide)
            post.setScale(0.22, 1.6, 0.22)
            post.setMetallic(0.55)
            post.setRoughness(0.55)
        }
    }

    local ground = partAt(bridge.parts, nextPart, 0.28, 0.32, 0.26)
    placePart(ground, bridgePostMesh, 0.0, -0.04, 0.0)
    ground.setScale(18.0, 0.08, 10.0)
    ground.setCastShadow(false)
    ground.setMetallic(0.02)
    ground.setRoughness(0.9)

    print("IRON_CHAIN_BRIDGE_PASS chains=2 planks=1 ropes=2 hangers=" + hangers + " segs=" + bridge.segments + "\n")
    ui.select("lab")
    ui.setText("status", "铁锁桥  segs=" + bridge.segments + "  seed=" + bridge.seed)
}

function rebuildPreview() {
    try {
        rebuild()
    } catch (error) {
        ui.select("lab")
        ui.setText("status", "Build rejected: " + error)
        if (bridge.parts.len() == 0) throw error
    }
}

function buildPanel() {
    ui.setTheme("dark")
    ui.setNavKeyboard(true)
    ui.beginBuild()
    ui.beginWindow("IRON CHAIN BRIDGE", "root")
    ui.text("铁锁桥 / PROCGEN COMPOSITION", "eyebrow")
    ui.text("mesh.chain + mesh.rope + mesh.bridge", "recipe")
    ui.slider("Chain segments", bridge.segments.tofloat(), 4.0, 20.0, "segments")
    ui.button("New seed", "randomize")
    ui.button("Rebuild", "rebuild")
    ui.button("Pause orbit", "spin")
    ui.text("+/- density · R reseed", "hint")
    ui.text("Ready.", "status")
    ui.end()
    ui.mountBuildAs("lab")
    ui.select("lab")
    ui.setHostOverlay(true)
    ui.setHostPos(900.0, 30.0, 340.0, 360.0)
    bridge.uiReady = true
}

eve_init = function() {
    gfx.setBackgroundColor(0.45, 0.62, 0.78, 1.0)
    bridge.camera = eve.Camera3D()
    bridge.camera.setEye(6.5, 3.2, 7.5)
    bridge.camera.setTarget(0.0, 0.8, 0.0)
    bridge.camera.setFov(48.0)
    bridge.camera.setAmbient(0.38, 0.40, 0.44)
    bridge.camera.setActive(true)
    gfx.setDirectionalLight(-0.35, 0.85, 0.25, 1.9, 1.75, 1.5)
    if (!bridge.uiReady) buildPanel()
    rebuildPreview()
}

eve_update = function(dt) {
    if (bridge.autoSpin) {
        bridge.yaw += dt * 0.28
        local ex = math.polarX(8.5, bridge.yaw)
        local ez = math.polarY(8.5, bridge.yaw)
        bridge.camera.setEye(ex, 3.2, ez)
    }

    local dirty = false
    local reseed = key_just_pressed("r", "R")
    ui.select("lab")
    local changed = ui.consumeChange()
    while (changed != "") {
        if (changed == "lab/segments") {
            bridge.segments = ui.getValue("segments").tointeger()
            dirty = true
        }
        changed = ui.consumeChange()
    }
    local previousSegments = bridge.segments
    if (key_just_pressed("plus", "equals") && bridge.segments < 20) bridge.segments++
    if (key_just_pressed("minus") && bridge.segments > 4) bridge.segments--
    if (previousSegments != bridge.segments) {
        ui.setValue("segments", bridge.segments.tofloat())
        dirty = true
    }

    local clicked = ui.consumeClick()
    while (clicked != "") {
        if (clicked == "lab/rebuild") dirty = true
        else if (clicked == "lab/randomize") reseed = true
        else if (clicked == "lab/spin") {
            bridge.autoSpin = !bridge.autoSpin
            ui.setText("spin", bridge.autoSpin ? "Pause orbit" : "Resume orbit")
        }
        clicked = ui.consumeClick()
    }
    if (reseed) bridge.seed = (bridge.seed * 1664525 + 1013904223) & 0x7fffffff
    if (dirty || reseed) rebuildPreview()
}

eve_render = function() {
    gfx.clear()
    gfx.render3D()
    ui.beginFrameAndRender()
}
