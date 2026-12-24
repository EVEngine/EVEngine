// FLOOR LAB — parametric procedural floor textures.
// Combines pbr.floor.wood + pbr.floor.tile recipes into a live gallery:
// wood planks / herringbone / parquet and ceramic tile patterns with full PBR maps.

persist floorLab = {
    camera = null,
    tiles = [],
    preview = null,
    albedo = null,
    normal = null,
    height = null,
    material = null,
    seed = 1847,
    size = 256,
    mode = 0, // 0 wood, 1 tile
    layoutIndex = 0,
    patternIndex = 0,
    toneIndex = 0,
    paletteIndex = 0,
    rows = 6.0,
    cols = 4.0,
    gap = 0.04,
    grain = 8.0,
    wear = 0.25,
    stain = 0.15,
    tilesX = 4.0,
    tilesY = 4.0,
    grout = 0.06,
    glaze = 0.35,
    motif = 0.55,
    speckles = 0.15,
    autoSpin = true,
    yaw = 0.0,
    uiReady = false,
}

persist floorTextureScratch = null

WOOD_LAYOUTS <- ["planks", "staggered", "herringbone", "chevron", "parquet", "basket", "diagonal", "ladder", "versailles"]
WOOD_TONES <- ["oak", "walnut", "pine", "cherry", "ebony", "ash", "maple", "teak"]
TILE_PATTERNS <- ["square", "checker", "diamond", "hex", "subway", "brick", "stack", "mosaic", "basket", "herringbone", "octagon", "fishscale", "pinwheel", "star", "cobble", "arabesque", "terrazzo"]
TILE_PALETTES <- ["ceramic", "terracotta", "slate", "porcelain", "marble", "black", "mosaic", "subway", "encaustic", "jade", "cobalt"]

PRESETS <- [
    { mode = 0, layout = "planks", tone = "oak", rows = 6, cols = 4, gap = 0.04, grain = 8.0, wear = 0.2, stain = 0.1, label = "Oak planks" },
    { mode = 0, layout = "herringbone", tone = "walnut", rows = 8, cols = 8, gap = 0.035, grain = 10.0, wear = 0.3, stain = 0.25, label = "Walnut herringbone" },
    { mode = 0, layout = "parquet", tone = "cherry", rows = 8, cols = 8, gap = 0.045, grain = 7.0, wear = 0.22, stain = 0.18, label = "Cherry parquet" },
    { mode = 0, layout = "staggered", tone = "pine", rows = 5, cols = 3, gap = 0.05, grain = 6.5, wear = 0.35, stain = 0.05, label = "Pine staggered" },
    { mode = 0, layout = "diagonal", tone = "maple", rows = 7, cols = 7, gap = 0.04, grain = 9.0, wear = 0.2, stain = 0.08, label = "Maple diagonal" },
    { mode = 0, layout = "ladder", tone = "teak", rows = 6, cols = 5, gap = 0.035, grain = 8.5, wear = 0.28, stain = 0.2, label = "Teak ladder" },
    { mode = 0, layout = "versailles", tone = "oak", rows = 8, cols = 8, gap = 0.04, grain = 7.5, wear = 0.18, stain = 0.12, label = "Oak Versailles" },
    { mode = 1, pattern = "square", palette = "ceramic", tilesX = 4, tilesY = 4, grout = 0.06, glaze = 0.4, motif = 0.5, speckles = 0.12, label = "Ceramic square" },
    { mode = 1, pattern = "checker", palette = "black", tilesX = 6, tilesY = 6, grout = 0.05, glaze = 0.25, motif = 0.0, speckles = 0.08, label = "Checker marble" },
    { mode = 1, pattern = "diamond", palette = "porcelain", tilesX = 5, tilesY = 5, grout = 0.055, glaze = 0.45, motif = 0.7, speckles = 0.1, label = "Porcelain diamond" },
    { mode = 1, pattern = "hex", palette = "terracotta", tilesX = 6, tilesY = 6, grout = 0.07, glaze = 0.3, motif = 0.2, speckles = 0.2, label = "Terracotta hex" },
    { mode = 1, pattern = "subway", palette = "subway", tilesX = 5, tilesY = 8, grout = 0.045, glaze = 0.5, motif = 0.0, speckles = 0.05, label = "Subway tile" },
    { mode = 1, pattern = "mosaic", palette = "mosaic", tilesX = 7, tilesY = 7, grout = 0.08, glaze = 0.35, motif = 0.4, speckles = 0.25, label = "Stone mosaic" },
    { mode = 1, pattern = "octagon", palette = "encaustic", tilesX = 5, tilesY = 5, grout = 0.05, glaze = 0.4, motif = 0.55, speckles = 0.1, label = "Encaustic octagon" },
    { mode = 1, pattern = "fishscale", palette = "jade", tilesX = 6, tilesY = 6, grout = 0.04, glaze = 0.55, motif = 0.25, speckles = 0.12, label = "Jade fishscale" },
    { mode = 1, pattern = "pinwheel", palette = "cobalt", tilesX = 6, tilesY = 6, grout = 0.05, glaze = 0.35, motif = 0.2, speckles = 0.08, label = "Cobalt pinwheel" },
    { mode = 1, pattern = "star", palette = "encaustic", tilesX = 5, tilesY = 5, grout = 0.045, glaze = 0.4, motif = 0.7, speckles = 0.1, label = "Moroccan star" },
    { mode = 1, pattern = "cobble", palette = "slate", tilesX = 6, tilesY = 6, grout = 0.09, glaze = 0.15, motif = 0.0, speckles = 0.3, label = "Slate cobble" },
    { mode = 1, pattern = "arabesque", palette = "porcelain", tilesX = 5, tilesY = 5, grout = 0.04, glaze = 0.5, motif = 0.65, speckles = 0.08, label = "Porcelain arabesque" },
    { mode = 1, pattern = "terrazzo", palette = "marble", tilesX = 3, tilesY = 3, grout = 0.02, glaze = 0.45, motif = 0.0, speckles = 0.55, label = "Marble terrazzo" },
]

persist presetIndex = 0

function indexOf(list, value) {
    for (local i = 0; i < list.len(); i++) {
        if (list[i] == value) return i
    }
    return 0
}

function recipeId() {
    return floorLab.mode == 0 ? "pbr.floor.wood" : "pbr.floor.tile"
}

function albedoRecipeId() {
    return floorLab.mode == 0 ? "tex.floor.wood" : "tex.floor.tile"
}

function statusLabel() {
    if (floorLab.mode == 0) {
        return "wood / " + WOOD_LAYOUTS[floorLab.layoutIndex] + " / " + WOOD_TONES[floorLab.toneIndex]
    }
    return "tile / " + TILE_PATTERNS[floorLab.patternIndex] + " / " + TILE_PALETTES[floorLab.paletteIndex]
}

function applyParams(p) {
    p.setSeed(floorLab.seed)
    p.setSize(floorLab.size, floorLab.size)
    p.setInt("seamless", 1)
    p.setInt("colors", 10)
    p.setInt("pixelSize", 1)
    if (floorLab.mode == 0) {
        p.setString("layout", WOOD_LAYOUTS[floorLab.layoutIndex])
        p.setString("tone", WOOD_TONES[floorLab.toneIndex])
        p.setInt("rows", floorLab.rows.tointeger())
        p.setInt("cols", floorLab.cols.tointeger())
        p.setFloat("gap", floorLab.gap)
        p.setFloat("grain", floorLab.grain)
        p.setFloat("warp", 1.4)
        p.setFloat("wear", floorLab.wear)
        p.setFloat("stain", floorLab.stain)
        p.setFloat("bevel", 0.08)
        p.setFloat("roughnessLow", 0.70)
        p.setFloat("roughnessHigh", 0.38)
        p.setFloat("metallic", 0.02)
        p.setFloat("normalStrength", 6.0)
        p.setFloat("aoStrength", 1.25)
        p.setFloat("heightStrength", 1.15)
    } else {
        p.setString("pattern", TILE_PATTERNS[floorLab.patternIndex])
        p.setString("palette", TILE_PALETTES[floorLab.paletteIndex])
        p.setInt("tilesX", floorLab.tilesX.tointeger())
        p.setInt("tilesY", floorLab.tilesY.tointeger())
        p.setFloat("grout", floorLab.grout)
        p.setFloat("bevel", 0.10)
        p.setFloat("glaze", floorLab.glaze)
        p.setFloat("wear", floorLab.wear)
        p.setFloat("speckles", floorLab.speckles)
        p.setFloat("motif", floorLab.motif)
        p.setFloat("roughnessLow", 0.78)
        p.setFloat("roughnessHigh", 0.48 - floorLab.glaze * 0.30)
        p.setFloat("metallic", 0.0)
        p.setFloat("normalStrength", 5.5)
        p.setFloat("aoStrength", 1.4)
        p.setFloat("heightStrength", 1.05)
    }
}

function rebuildTextures() {
    local paramsResult = procgen.newParams()
    if (!paramsResult.ok) throw paramsResult.status.summary
    local p = paramsResult.value
    applyParams(p)

    local matResult = procgen.generatePbrMaterial(recipeId(), p)
    if (!matResult.ok) throw matResult.status.summary
    local maps = matResult.value
    local textures = floorTextureScratch
    if (textures == null) {
        // Single-mip textures can update in place without replacing their descriptor sets.
        textures = {
            albedo=gfx.newTextureWithSampler(maps.getAlbedo(), true, true, false, 1.0, "linear", "none", 0.0),
            normal=gfx.newTextureWithSampler(maps.getNormal(), true, true, false, 1.0, "linear", "none", 0.0),
            height=gfx.newTextureWithSampler(maps.getHeight(), true, true, false, 1.0, "linear", "none", 0.0)
        }
    } else {
        gfx.updateTextureFromImageData(textures.albedo,maps.getAlbedo())
        gfx.updateTextureFromImageData(textures.normal,maps.getNormal())
        gfx.updateTextureFromImageData(textures.height,maps.getHeight())
    }
    maps.destroy()

    local metallic = p.getFloat("metallic", 0.0)
    local roughness = (p.getFloat("roughnessLow", 0.5) + p.getFloat("roughnessHigh", 0.8)) * 0.5
    local parallax = p.getFloat("heightStrength", 1.0) * 0.022

    local previous = floorLab.albedo == null ? null :
        {albedo=floorLab.albedo,normal=floorLab.normal,height=floorLab.height}
    floorLab.material.setAlbedoTexture(textures.albedo)
    floorLab.material.setNormalTexture(textures.normal)
    floorLab.material.setHeightTexture(textures.height)
    floorLab.material.setMetallic(metallic)
    floorLab.material.setRoughness(roughness)
    floorLab.material.setParallax(parallax, 8.0, 24.0)
    floorLab.albedo = textures.albedo
    floorLab.normal = textures.normal
    floorLab.height = textures.height
    floorTextureScratch = previous

    if (floorLab.uiReady) {
        ui.select("lab")
        ui.setText("recipe", recipeId())
        ui.setText("status", statusLabel() + "  seed=" + floorLab.seed + "  (" + albedoRecipeId() + ")")
    }
}

function buildGallery() {
    floorLab.material = gfx.newMaterial()
    local mesh = gfx.newMeshCube(1.0)
    local spacing = 2.35
    local startX = -spacing * 1.5
    for (local i = 0; i < 4; i++) {
        local ent = eve.Renderable3D()
        ent.setMesh(mesh)
        ent.setScale(2.0, 0.06, 2.0)
        ent.setPosition(startX + i * spacing, 0.0, 0.0)
        ent.setTint(1.0, 1.0, 1.0, 1.0)
        ent.setMaterial(floorLab.material)
        ent.setCastShadow(true)
        ent.setReceiveShadow(true)
        floorLab.tiles.append(ent)
    }

    floorLab.preview = eve.Renderable3D()
    floorLab.preview.setMesh(mesh)
    floorLab.preview.setScale(3.4, 0.08, 3.4)
    floorLab.preview.setPosition(0.0, 0.0, -3.6)
    floorLab.preview.setTint(1.0, 1.0, 1.0, 1.0)
    floorLab.preview.setMaterial(floorLab.material)
    floorLab.preview.setCastShadow(true)
    floorLab.preview.setReceiveShadow(true)
}

function applyPreset(index) {
    presetIndex = index
    local pr = PRESETS[index]
    floorLab.mode = pr.mode
    if ("wear" in pr) floorLab.wear = pr.wear
    if (pr.mode == 0) {
        floorLab.layoutIndex = indexOf(WOOD_LAYOUTS, pr.layout)
        floorLab.toneIndex = indexOf(WOOD_TONES, pr.tone)
        floorLab.rows = pr.rows.tofloat()
        floorLab.cols = pr.cols.tofloat()
        floorLab.gap = pr.gap
        floorLab.grain = pr.grain
        floorLab.stain = pr.stain
    } else {
        floorLab.patternIndex = indexOf(TILE_PATTERNS, pr.pattern)
        floorLab.paletteIndex = indexOf(TILE_PALETTES, pr.palette)
        floorLab.tilesX = pr.tilesX.tofloat()
        floorLab.tilesY = pr.tilesY.tofloat()
        floorLab.grout = pr.grout
        floorLab.glaze = pr.glaze
        floorLab.motif = pr.motif
        floorLab.speckles = pr.speckles
    }
}

function syncSliders() {
    ui.select("lab")
    ui.setValue("rows", floorLab.rows)
    ui.setValue("cols", floorLab.cols)
    ui.setValue("gap", floorLab.gap)
    ui.setValue("grain", floorLab.grain)
    ui.setValue("wear", floorLab.wear)
    ui.setValue("stain", floorLab.stain)
    ui.setValue("tilesX", floorLab.tilesX)
    ui.setValue("tilesY", floorLab.tilesY)
    ui.setValue("grout", floorLab.grout)
    ui.setValue("glaze", floorLab.glaze)
    ui.setValue("motif", floorLab.motif)
    ui.setValue("speckles", floorLab.speckles)
    ui.setText("modeBtn", floorLab.mode == 0 ? "Mode: Wood floor" : "Mode: Ceramic tile")
    ui.setText("variantBtn", floorLab.mode == 0
        ? ("Layout: " + WOOD_LAYOUTS[floorLab.layoutIndex])
        : ("Pattern: " + TILE_PATTERNS[floorLab.patternIndex]))
    ui.setText("paletteBtn", floorLab.mode == 0
        ? ("Tone: " + WOOD_TONES[floorLab.toneIndex])
        : ("Palette: " + TILE_PALETTES[floorLab.paletteIndex]))
}

function buildPanel() {
    ui.setTheme("dark")
    ui.setNavKeyboard(true)
    ui.beginBuild()
    ui.beginWindow("FLOOR LAB / PROCEDURAL TEXTURES", "root")
    ui.text("Recipe", "eyebrow")
    ui.text(recipeId(), "recipe")
    ui.button("Mode: Wood floor", "modeBtn")
    ui.button("Layout: planks", "variantBtn")
    ui.button("Tone: oak", "paletteBtn")
    ui.text("Wood", "woodLabel")
    ui.slider("Rows", floorLab.rows, 1.0, 16.0, "rows")
    ui.slider("Columns", floorLab.cols, 1.0, 16.0, "cols")
    ui.slider("Groove", floorLab.gap, 0.0, 0.2, "gap")
    ui.slider("Grain", floorLab.grain, 1.0, 24.0, "grain")
    ui.slider("Wear", floorLab.wear, 0.0, 1.0, "wear")
    ui.slider("Stain", floorLab.stain, 0.0, 1.0, "stain")
    ui.text("Tile", "tileLabel")
    ui.slider("Tiles X", floorLab.tilesX, 1.0, 16.0, "tilesX")
    ui.slider("Tiles Y", floorLab.tilesY, 1.0, 16.0, "tilesY")
    ui.slider("Grout", floorLab.grout, 0.0, 0.25, "grout")
    ui.slider("Glaze", floorLab.glaze, 0.0, 1.0, "glaze")
    ui.slider("Motif", floorLab.motif, 0.0, 1.0, "motif")
    ui.slider("Speckles", floorLab.speckles, 0.0, 1.0, "speckles")
    ui.beginRow("actions", 8.0)
    ui.button("New seed", "randomize")
    ui.button("Rebuild", "rebuild")
    ui.end()
    ui.button("Next preset", "nextPreset")
    ui.button("Pause rotation", "spin")
    ui.text("Tab switches wood/tile · R new seed · presets cycle looks", "hint")
    ui.text("Generating…", "status")
    ui.end()
    if (!ui.mountBuildAs("lab")) throw "Could not mount floor lab"
    ui.select("lab")
    ui.setHostOverlay(true)
    ui.setHostPos(860.0, 24.0, 300.0, 680.0)
    floorLab.uiReady = true
    syncSliders()
}

function randomizeSeed() {
    floorLab.seed = (floorLab.seed * 1664525 + 1013904223) & 0x7fffffff
}

eve_init = function() {
    gfx.setBackgroundColor(0.07, 0.075, 0.085, 1.0)
    if (floorLab.camera == null) floorLab.camera = eve.Camera3D()
    floorLab.camera.setEye(0.0, 5.8, 8.2)
    floorLab.camera.setTarget(0.0, 0.0, -1.2)
    floorLab.camera.setFov(40.0)
    floorLab.camera.setAmbient(0.28, 0.28, 0.30)
    floorLab.camera.setActive(true)
    gfx.setDirectionalLight(-0.45, 0.9, 0.25, 1.9, 1.75, 1.55)
    if (floorLab.preview == null) {
        buildGallery()
        applyPreset(0)
    }
    if (!floorLab.uiReady) buildPanel()
    rebuildTextures()
}

eve_update = function(dt) {
    if (floorLab.autoSpin) {
        floorLab.yaw += dt * 0.35
        if (floorLab.preview != null) floorLab.preview.setYaw(floorLab.yaw)
        local i = 0
        foreach (tile in floorLab.tiles) {
            if (tile != null) tile.setYaw(floorLab.yaw * 0.4 + i * 0.15)
            i += 1
        }
    }

    local rebuild = false
    local reseed = key_just_pressed("r", "R")
    local toggleMode = key_just_pressed("tab")
    local clicked = ui.consumeClick()
    while (clicked != "") {
        if (clicked == "lab/randomize") reseed = true
        else if (clicked == "lab/rebuild") rebuild = true
        else if (clicked == "lab/nextPreset") {
            applyPreset((presetIndex + 1) % PRESETS.len())
            rebuild = true
        } else if (clicked == "lab/modeBtn") toggleMode = !toggleMode
        else if (clicked == "lab/variantBtn") {
            if (floorLab.mode == 0) floorLab.layoutIndex = (floorLab.layoutIndex + 1) % WOOD_LAYOUTS.len()
            else floorLab.patternIndex = (floorLab.patternIndex + 1) % TILE_PATTERNS.len()
            rebuild = true
        } else if (clicked == "lab/paletteBtn") {
            if (floorLab.mode == 0) floorLab.toneIndex = (floorLab.toneIndex + 1) % WOOD_TONES.len()
            else floorLab.paletteIndex = (floorLab.paletteIndex + 1) % TILE_PALETTES.len()
            rebuild = true
        } else if (clicked == "lab/spin") {
            floorLab.autoSpin = !floorLab.autoSpin
            ui.select("lab")
            ui.setText("spin", floorLab.autoSpin ? "Pause rotation" : "Resume rotation")
        }
        clicked = ui.consumeClick()
    }
    if (toggleMode) {
        floorLab.mode = floorLab.mode == 0 ? 1 : 0
        rebuild = true
    }
    if (reseed) {
        randomizeSeed()
        rebuild = true
    }

    local changed = ui.consumeChange()
    while (changed != "") {
        ui.select("lab")
        if (changed == "lab/rows") { floorLab.rows = ui.getValue("rows"); rebuild = true }
        else if (changed == "lab/cols") { floorLab.cols = ui.getValue("cols"); rebuild = true }
        else if (changed == "lab/gap") { floorLab.gap = ui.getValue("gap"); rebuild = true }
        else if (changed == "lab/grain") { floorLab.grain = ui.getValue("grain"); rebuild = true }
        else if (changed == "lab/wear") { floorLab.wear = ui.getValue("wear"); rebuild = true }
        else if (changed == "lab/stain") { floorLab.stain = ui.getValue("stain"); rebuild = true }
        else if (changed == "lab/tilesX") { floorLab.tilesX = ui.getValue("tilesX"); rebuild = true }
        else if (changed == "lab/tilesY") { floorLab.tilesY = ui.getValue("tilesY"); rebuild = true }
        else if (changed == "lab/grout") { floorLab.grout = ui.getValue("grout"); rebuild = true }
        else if (changed == "lab/glaze") { floorLab.glaze = ui.getValue("glaze"); rebuild = true }
        else if (changed == "lab/motif") { floorLab.motif = ui.getValue("motif"); rebuild = true }
        else if (changed == "lab/speckles") { floorLab.speckles = ui.getValue("speckles"); rebuild = true }
        changed = ui.consumeChange()
    }
    if (rebuild) {
        syncSliders()
        try {
            rebuildTextures()
        } catch (error) {
            ui.setText("status", "Retained previous material: " + error)
        }
    }
}

eve_render = function() {
    gfx.clear()
    gfx.render3D()
    if (floorLab.albedo != null) {
        gfx.drawTexturedRect(floorLab.albedo, 36.0, 36.0, 160.0, 160.0, 1.0, 1.0, 1.0, 1.0)
    }
    ui.beginFrameAndRender()
}
