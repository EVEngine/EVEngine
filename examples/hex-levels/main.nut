// ============================================================================
// EVEngine 六边形关卡测试套件 —— Hex Levels
//
// 用程序化生成的六边形地牢，串联验证引擎能力：
//   1 程序化 hex tilemap + A* 寻路
//   2 2D 动态视野（FOV / 战争迷雾）
//   3 2D 动态点光源（火把跟随 + 环境光）
//   4 空间哈希拾取碰撞 + Inventory
//   5 粒子（火把 / 拾取爆发）
//   6 Flow Field 群体寻路可视化
//   7 格子代价绕路
//   8 多观察者 + 感知检测
//   9 FoW 遮罩强度 / 算法切换
//
// 关卡可独立切换；数字键 1–9 / 0 快速选关，N/B 或 ]/[ 循环全部 catalog 关卡。
// 操作：WASD / 方向键移动  E 拾取  R 重生成  N 下一关  B 上一关  T 切换 FOV 算法
// 运行： make run/<platform>-debug GAME=examples/hex-levels
// ============================================================================

persist layer = null
persist pf = null
persist fov = null
persist revealerId = -1
persist path = null
persist hash = null
persist inv = null
persist bag = null
persist torchLight = null
persist cam = null
persist torchFx = null
persist sparkFx = null
persist level = 1
persist seed = 42
persist algo = "dungeon.bsp"
persist playerTx = 0
persist playerTy = 0
persist exitTx = 0
persist exitTy = 0
persist spawnTx = 0
persist spawnTy = 0
persist moveCd = 0.0
persist status = ""
persist logLines = []
persist loot = []
persist uiBuilt = false
persist pathLen = 0
persist visibleCount = 0
persist exploredCount = 0
persist flowPaths = []
persist fovAlgo = "shadowcast"
persist torchRevealerId = -1
persist mudCells = []
persist levelCatalog = null
persist levelIds = []
persist lootTables = null
persist activeLootTable = "starter"
persist lastCatalogLevel = -1
persist levelCfg = null
persist featureOn = {}
persist fovRadius = 6
persist heroPerception = 0.0
persist perceptionScale = 0.0
persist torchFovRadius = 3
persist cellCostValue = 8.0
persist cellCostStrip = 4
persist swarmStarts = 4
persist facingDeg = 0.0
persist facingHalf = 0.0
persist cornerPeekOn = false
persist camZoom = 1.0

TILE_W <- 55.0;
TILE_H <- 57.0;
HEX_SIDE <- 28.5;
MAP_W <- 36;
MAP_H <- 26;
WALL_GID <- 1;
FLOOR_GID <- 2;
DOOR_GID <- 3;
PICK_R <- 18.0;

function pushLog(text) {
    logLines.push(text);
    while (logLines.len() > 6)
        logLines.remove(0);
}

function requireHexResult(result, context) {
    if (!result.ok) throw context + ": " + result.status.summary;
    return "value" in result ? result.value : null;
}

function readHexFixture(path) {
    return requireHexResult(eve.json.decode(fs.readText(path)), path);
}

function ensureFixtures() {
    if (levelCatalog != null) return;
    local catalog = readHexFixture("data/catalog.json");
    local drops = readHexFixture("data/loot_tables.json");
    if (catalog.version != 1 || drops.version != 1) throw "不支持的关卡数据版本";
    local byId = {}, ids = [];
    foreach (entry in catalog.levels) {
        if (entry.id in byId) throw "重复的关卡编号 " + entry.id;
        if (!(entry.lootTable in drops.tables)) throw "缺少掉落表 " + entry.lootTable;
        byId[entry.id] <- entry;
        ids.append(entry.id);
    }
    lootTables = drops.tables;
    levelIds = ids;
    levelCatalog = byId;
}

function featureEnabled(name, fallback = false) {
    if (name in featureOn) return featureOn[name];
    return fallback;
}

function applyLevelBootConfig() {
    featureOn = {};
    levelCfg = null;
    fovRadius = 6;
    heroPerception = 0.0;
    perceptionScale = 0.0;
    torchFovRadius = 3;
    cellCostValue = 8.0;
    cellCostStrip = 4;
    swarmStarts = 4;
    facingDeg = 0.0;
    facingHalf = 0.0;
    cornerPeekOn = false;
    camZoom = 1.0;
    activeLootTable = "starter";

    local meta = levelCatalog[level];
    levelCfg = meta;
    local changedLevel = lastCatalogLevel != level;
    if (changedLevel) {
        seed = meta.seed;
        algo = meta.algorithm;
        fovAlgo = "shadowcast";
        lastCatalogLevel = level;
    }
    MAP_W = meta.width;
    MAP_H = meta.height;
    activeLootTable = meta.lootTable;

    if ("enable" in meta) {
        foreach (k, v in meta.enable)
            featureOn[k] <- v;
    }
    if ("fov" in meta) {
        local f = meta.fov;
        if (changedLevel && "algorithm" in f) fovAlgo = f.algorithm;
        if ("radius" in f) fovRadius = f.radius;
        if ("heroRadius" in f) fovRadius = f.heroRadius;
        if ("heroPerception" in f) heroPerception = f.heroPerception;
        if ("torchRadius" in f) torchFovRadius = f.torchRadius;
        if ("perceptionScale" in f) perceptionScale = f.perceptionScale;
        if ("facingDeg" in f) facingDeg = f.facingDeg;
        if ("halfAngle" in f) facingHalf = f.halfAngle;
        if ("cornerPeek" in f) cornerPeekOn = f.cornerPeek;
        if (("enabled" in f) && !f.enabled)
            featureOn.fov <- false;
    }
    if ("camera" in meta && ("zoom" in meta.camera)) {
        camZoom = meta.camera.zoom;
        if (cam != null) cam.setZoom(camZoom);
    } else if (cam != null) {
        cam.setZoom(1.0);
        camZoom = 1.0;
    }
    if (torchLight != null) {
        // Reset every boot so a prior spot level cannot leak into the next.
        torchLight.setType("point");
        torchLight.setColor(1.0, 0.78, 0.45, 2.0);
        torchLight.setRadius(160.0);
        torchLight.setSpotAngle(30.0);
        torchLight.setSpotSoftness(0.35);
        torchLight.setDirection(1.0, 0.0);
        if ("light" in meta) {
            local L = meta.light;
            if ("radius" in L) torchLight.setRadius(L.radius);
            if ("color" in L && L.color.len() >= 4)
                torchLight.setColor(L.color[0], L.color[1], L.color[2], L.color[3]);
            if ("type" in L) {
                if (L.type == "spot" || L.type == "point" || L.type == "dir")
                    torchLight.setType(L.type);
            }
            if ("spotAngle" in L) torchLight.setSpotAngle(L.spotAngle);
            if ("spotSoftness" in L) torchLight.setSpotSoftness(L.spotSoftness);
            if ("dir" in L && L.dir.len() >= 2)
                torchLight.setDirection(L.dir[0], L.dir[1]);
        }
    }
    if ("cellCost" in meta) {
        cellCostValue = meta.cellCost.cost;
        cellCostStrip = meta.cellCost.stripWidth;
        featureOn.cellcost <- true;
    }
    if ("swarmStarts" in meta) {
        swarmStarts = meta.swarmStarts;
        featureOn.flow <- true;
    }
}

function applyProcgenParams(p) {
    if (algo == levelCfg.algorithm && "params" in levelCfg) {
        local pr = levelCfg.params;
        if ("loops" in pr) requireHexResult(p.setInt("loops", pr.loops), "关卡参数");
        if ("fill" in pr) requireHexResult(p.setFloat("fill", pr.fill), "关卡参数");
        if ("floorPct" in pr) requireHexResult(p.setFloat("floorPct", pr.floorPct), "关卡参数");
        if ("preset" in pr) requireHexResult(p.setString("preset", pr.preset), "关卡参数");
        if ("maxAttempts" in pr) requireHexResult(p.setInt("maxAttempts", pr.maxAttempts), "关卡参数");
        return;
    }
    if (algo == "cave.cellular") {
        requireHexResult(p.setInt("loops", 4), "关卡参数");
        requireHexResult(p.setFloat("fill", 0.45), "关卡参数");
    } else if (algo == "cave.drunkard") {
        requireHexResult(p.setFloat("floorPct", 0.42), "关卡参数");
    } else if (algo == "wfc.simple") {
        requireHexResult(p.setString("preset", "dungeon"), "关卡参数");
        requireHexResult(p.setInt("maxAttempts", 64), "关卡参数");
    }
}

function keyPressed(name) {
    return key_just_pressed(name);
}

function keyDown(name) {
    return keyboard.isDown(name);
}

function configureHex(layerRef) {
    // Pointy-top hex projection + Kenney CC0 atlas (falls back to solid GIDs if missing).
    if (!layerRef.applyConfig(@"{" +
        "\"orientation\":\"hexagonal\"," +
        "\"staggeraxis\":\"y\"," +
        "\"staggerindex\":\"odd\"," +
        "\"hexsidelength\":" + HEX_SIDE + "," +
        "\"tilewidth\":" + TILE_W + "," +
        "\"tileheight\":" + TILE_H + "," +
        "\"tileset\":{" +
            "\"image\":\"data/tiles/kenney_hex.png\"," +
            "\"firstgid\":1," +
            "\"columns\":4," +
            "\"tilewidth\":55," +
            "\"tileheight\":57," +
            "\"margin\":0," +
            "\"spacing\":1" +
        "}" +
        "}")) throw "六角地图配置无效";
}

function bindPalette() {
    procgen.setPaletteGid("hex_levels", "empty", 0);
    procgen.setPaletteGid("hex_levels", "wall", WALL_GID);
    procgen.setPaletteGid("hex_levels", "floor", FLOOR_GID);
    procgen.setPaletteGid("hex_levels", "corridor", FLOOR_GID);
    procgen.setPaletteGid("hex_levels", "door", DOOR_GID);
}

function ensureEntities() {
    ensureFixtures();
    if (inv == null) inv = eve.Inventory();
    if (bag == null) {
        if (inv.registerItemsFromJson(fs.readText("data/items.json")) <= 0)
            throw "无法加载 data/items.json";
        bag = inv.newBag(24);
        bag.setId("hex.player");
        bag.setMaxWeight(80.0);
    }
    if (hash == null) hash = spatial.newSpatialHash2D(40.0);
    if (cam == null) {
        // Script class on eve table; createCamera() marks it active.
        cam = eve.Camera2D();
        cam.setZoom(1.0);
        cam.setAmbient(0.12, 0.12, 0.16);
    }
    if (torchLight == null) {
        torchLight = eve.Light2D();
        torchLight.setType("point");
        torchLight.setColor(1.0, 0.78, 0.45, 2.0);
        torchLight.setRadius(160.0);
        torchLight.setEnabled(false);
    }
    if (torchFx == null) {
        try {
            torchFx = particles.newEmitterFromFile("data/particles/torch_fire.json");
        } catch (e) {
            torchFx = null;
        }
        if (torchFx == null) {
            torchFx = particles.newEmitter(192);
            torchFx.applyPreset("fire");
            torchFx.setParticleSize(6.0, 6.0);
        }
    }
    if (sparkFx == null) {
        try {
            sparkFx = particles.newEmitterFromFile("data/particles/pickup_burst.json");
        } catch (e) {
            sparkFx = null;
        }
        if (sparkFx == null) {
            sparkFx = particles.newEmitter(96);
            sparkFx.applyPreset("spark");
            sparkFx.setEmitterLife(0.3);
        }
    }
}

function clearLoot() {
    if (hash != null) hash.clear();
    loot = [];
}

function placeLootNear(tx, ty, itemId, lootId, quantity) {
    if (pf == null || !pf.isWalkable(tx, ty)) return false;
    if (tx == playerTx && ty == playerTy) return false;
    // tileToWorld* already includes layer origin.
    local wx = layer.tileToWorldX(tx, ty) + TILE_W * 0.5;
    local wy = layer.tileToWorldY(tx, ty) + TILE_H * 0.5;
    local half = 9.0;
    if (!hash.insert(lootId, wx - half, wy - half, wx + half, wy + half))
        return false;
    loot.push({
        id = lootId,
        tx = tx,
        ty = ty,
        itemId = itemId,
        wx = wx,
        wy = wy,
        quantity = quantity
    });
    return true;
}

function rebuildPath() {
    pathLen = 0;
    path = null;
    flowPaths = [];
    if (pf == null) return;
    path = pf.findPath(playerTx, playerTy, exitTx, exitTy);
    if (path != null)
        pathLen = path.getLength();

    if (featureEnabled("flow", level == 0 || level == 6)) {
        local field = pf.buildFlowField(exitTx, exitTy);
        if (field != null) {
            local starts = [
                [playerTx, playerTy],
                [spawnTx + 1, spawnTy],
                [spawnTx, spawnTy + 1],
                [spawnTx - 1, spawnTy]
            ];
            local n = 0;
            foreach (s in starts) {
                if (n >= swarmStarts) break;
                if (!pf.isWalkable(s[0], s[1])) continue;
                if (!field.isReachable(s[0], s[1])) continue;
                local fp = pf.followFlow(field, s[0], s[1]);
                if (fp != null && fp.getLength() > 0) {
                    flowPaths.push(fp);
                    n += 1;
                }
            }
        }
    }
}

function refreshFov() {
    visibleCount = 0;
    exploredCount = 0;
    if (fov == null || !featureEnabled("fov", level != 1)) return;
    if (revealerId >= 0) {
        fov.setRevealerPosition(revealerId, playerTx, playerTy);
        if (featureEnabled("facing", false) && facingHalf > 0.0)
            fov.setRevealerFacing(revealerId, facingDeg, facingHalf);
    }
    fov.compute();
    local w = layer.getMapWidth();
    local h = layer.getMapHeight();
    local y = 0;
    while (y < h) {
        local x = 0;
        while (x < w) {
            if (fov.isVisible(x, y)) visibleCount += 1;
            if (fov.isExplored(x, y)) exploredCount += 1;
            x += 1;
        }
        y += 1;
    }
}

function playerWorldCenter(out) {
    out.x <- layer.tileToWorldX(playerTx, playerTy) + TILE_W * 0.5;
    out.y <- layer.tileToWorldY(playerTx, playerTy) + TILE_H * 0.55;
}

function syncHeroVisuals() {
    local pos = {};
    playerWorldCenter(pos);
    if (cam != null)
        cam.setPosition(pos.x, pos.y);

    local lightOn = featureEnabled("light", level == 0 || level >= 3);
    if (torchLight != null) {
        torchLight.setPosition(pos.x + 4.0, pos.y - 2.0);
        // Spot flashlights follow FOV facing when present; otherwise keep authored dir.
        if (torchLight.getType() == "spot") {
            local rad = facingDeg * 3.14159265 / 180.0;
            torchLight.setDirection(cos(rad), sin(rad));
        }
        torchLight.setEnabled(lightOn);
        if (lightOn)
            cam.setAmbient(0.04, 0.04, 0.06);
        else
            cam.setAmbient(0.16, 0.16, 0.20);
    }
    if (layer != null)
        layer.setReceiveLight(lightOn);
    local fxOn = featureEnabled("particles", level == 0 || level >= 5);
    if (torchFx != null) {
        torchFx.setPosition(pos.x + 4.0, pos.y - 6.0);
        if (fxOn) {
            if (!torchFx.isActive()) torchFx.start();
        } else {
            if (!torchFx.isStopped()) torchFx.stop();
        }
    }
}

function regenerate() {
    ensureEntities();
    bindPalette();
    applyLevelBootConfig();

    if (layer == null) {
        layer = map.newLayer(MAP_W, MAP_H, TILE_W, TILE_H);
        layer.setOrigin(48.0, 80.0);
        layer.setLayer(0);
        layer.setVisible(true);
        configureHex(layer);
        layer.setCamera(cam);
    }

    local paramsResult = procgen.newParams();
    if (!paramsResult.ok) {
        status = "参数创建失败: " + paramsResult.status.summary;
        pushLog(status);
        return;
    }
    local p = paramsResult.value;
    requireHexResult(p.setSeed(seed), "关卡参数");
    requireHexResult(p.setSize(MAP_W, MAP_H), "关卡参数");
    applyProcgenParams(p);

    local gridResult = procgen.generate(algo, p);
    if (!gridResult.ok) {
        status = "网格生成失败: " + gridResult.status.summary;
        pushLog(status);
        return;
    }
    local grid = gridResult.value;
    local outputResult = procgen.newOutput();
    if (!outputResult.ok) {
        status = "输出创建失败: " + outputResult.status.summary;
        pushLog(status);
        return;
    }
    local out = outputResult.value;
    out.setTarget("tilelayer");
    out.setLayer(layer);
    out.setPalette("hex_levels");
    local outputWriteResult = procgen.generateTo(algo, p, out);
    if (!outputWriteResult.ok) {
        status = "生成失败: " + outputWriteResult.status.summary;
        pushLog(status);
        return;
    }

    clearLoot();
    spawnTx = -1;
    spawnTy = -1;
    exitTx = -1;
    exitTy = -1;
    if (grid != null) {
        local i = 0;
        while (i < grid.getObjectCount()) {
            local t = grid.getObjectType(i);
            local ox = grid.getObjectX(i).tointeger();
            local oy = grid.getObjectY(i).tointeger();
            if (t == "spawn") { spawnTx = ox; spawnTy = oy; }
            if (t == "stairs") { exitTx = ox; exitTy = oy; }
            i += 1;
        }
    }
    if (spawnTx < 0) {
        local y = 0;
        while (y < MAP_H && spawnTx < 0) {
            local x = 0;
            while (x < MAP_W && spawnTx < 0) {
                local gid = layer.getTile(x, y);
                if (gid == FLOOR_GID || gid == DOOR_GID) {
                    spawnTx = x; spawnTy = y;
                }
                x += 1;
            }
            y += 1;
        }
    }
    if (exitTx < 0) {
        exitTx = spawnTx;
        exitTy = spawnTy;
        local best = -1;
        local y = 0;
        while (y < MAP_H) {
            local x = 0;
            while (x < MAP_W) {
                local gid = layer.getTile(x, y);
                if (gid == FLOOR_GID || gid == DOOR_GID) {
                    local dx = x - spawnTx;
                    local dy = y - spawnTy;
                    local dist = dx * dx + dy * dy;
                    if (dist > best) {
                        best = dist;
                        exitTx = x;
                        exitTy = y;
                    }
                }
                x += 1;
            }
            y += 1;
        }
    }

    playerTx = spawnTx;
    playerTy = spawnTy;

    pf = map.newPathfinder(layer);
    pf.blockGid(WALL_GID);
    pf.setBlockEmpty(true);
    pf.setTopology("auto");

    mudCells = [];
    if (featureEnabled("cellcost", level == 0 || level == 7)) {
        local y = spawnTy - 1;
        while (y <= spawnTy + 1) {
            local x = spawnTx + 2;
            while (x <= spawnTx + 1 + cellCostStrip) {
                if (pf.isWalkable(x, y)) {
                    pf.setCellCost(x, y, cellCostValue);
                    mudCells.push({ tx = x, ty = y });
                }
                x += 1;
            }
            y += 1;
        }
    }

    fov = map.newFov(layer);
    fov.blockOpaqueGid(WALL_GID);
    fov.setBlockEmpty(false);
    fov.setTopology("auto");
    fov.setAlgorithm(fovAlgo);
    torchRevealerId = -1;
    if (featureEnabled("fov", level != 1)) {
        local radius = fovRadius;
        if (radius < 1) radius = 1;
        fov.setCornerPeek(cornerPeekOn);
        if (featureEnabled("perception", level == 0 || level == 8 || level == 30)) {
            fov.setPerceptionRadiusScale(perceptionScale);
            revealerId = fov.addRevealer(playerTx, playerTy, radius);
            fov.setRevealerPerception(revealerId, heroPerception);
            torchRevealerId = fov.addRevealer(exitTx, exitTy, torchFovRadius);
        } else {
            revealerId = fov.addRevealer(playerTx, playerTy, radius);
        }
    } else {
        revealerId = -1;
    }

    rebuildPath();
    local lootId = 1;
    foreach (entry in lootTables[activeLootTable]) {
        local tx, ty;
        if (("pathMid" in entry) && entry.pathMid) {
            if (path == null || path.getLength() <= 4) continue;
            local mid = path.getLength() / 2;
            tx = path.getX(mid);
            ty = path.getY(mid);
        } else {
            tx = spawnTx + entry.offset[0];
            ty = spawnTy + entry.offset[1];
        }
        placeLootNear(tx, ty, entry.itemId, lootId++, entry.qty);
    }

    if (bag != null) bag.clear();

    refreshFov();
    syncHeroVisuals();

    local lname = levelCfg.name;
    status = "L" + level + " " + lname + " | " + algo + " seed=" + seed +
             " path=" + pathLen + " topo=" + pf.getTopology() +
             " fov=" + fovAlgo + " r=" + fovRadius + " loot=" + activeLootTable;
    pushLog("进入关卡: " + lname + " [" + levelCfg.key + "]");
}

function tryMove(dx, dy) {
    local nx = playerTx + dx;
    local ny = playerTy + dy;
    if (pf == null || !pf.isWalkable(nx, ny)) return false;
    playerTx = nx;
    playerTy = ny;
    local worldDx = layer.tileToWorldX(nx, ny) - layer.tileToWorldX(nx - dx, ny - dy);
    local worldDy = layer.tileToWorldY(nx, ny) - layer.tileToWorldY(nx - dx, ny - dy);
    facingDeg = atan2(worldDy, worldDx) * 180.0 / 3.14159265;
    rebuildPath();
    if (level == 0 || featureEnabled("fov", level >= 2)) refreshFov();
    syncHeroVisuals();
    if (playerTx == exitTx && playerTy == exitTy) {
        pushLog("到达出口！按 R 换种子，或 N 下一关。");
        status = "通关! " + status;
    }
    return true;
}

function tryPickup() {
    if (!featureEnabled("pickup", level == 0 || level >= 4)) {
        pushLog("本关未启用拾取（切到启用 pickup 的关卡）。");
        return;
    }
    local pos = {};
    playerWorldCenter(pos);
    local n = hash.queryCircle(pos.x, pos.y, PICK_R);
    if (n <= 0) {
        pushLog("附近没有可拾取物。");
        return;
    }
    local i = 0;
    while (i < n) {
        local hit = hash.getResultId(i);
        local li = 0;
        while (li < loot.len()) {
            local L = loot[li];
            if (L.quantity > 0 && L.id == hit) {
                local added = bag.addItem(L.itemId, L.quantity);
                if (added > 0) {
                    L.quantity -= added;
                    if (L.quantity == 0) hash.remove(L.id);
                    pushLog("拾取 " + L.itemId + " x" + added);
                    if (featureEnabled("particles", level == 0 || level >= 5)) {
                        sparkFx.setPosition(L.wx, L.wy);
                        sparkFx.reset();
                        sparkFx.setEmitterLifetime(0.25);
                        sparkFx.start();
                        sparkFx.emit(20);
                    }
                } else {
                    pushLog("背包放不下。");
                }
            }
            li += 1;
        }
        i += 1;
    }
}

function buildUi() {
    ui.beginBuild();
    ui.beginWindow("HexLevels", "root");
    ui.text("六边形关卡测试", "title");
    ui.text("", "status");
    ui.text("", "pos");
    ui.text("", "stats");
    ui.text("", "bag");
    ui.separator("sep");
    ui.text("[1-9/0]快选 [N/]/下一关 [B/[ ]上一关 [R]重生", "help1");
    ui.text("[WASD]移动 [E]拾取 [T]FOV算法 [F/G/H]生成", "help2");
    ui.text("", "log");
    ui.end();
    ui.mountBuildAs("hud");
    ui.select("hud");
    ui.setHostOverlay(true);
    ui.setHostPos(12.0, 12.0, 0.0, 0.0);
    uiBuilt = true;
}

function refreshHud() {
    if (!uiBuilt) return;
    ui.select("hud");
    ui.setText("status", status);
    ui.setText("pos", "玩家 (" + playerTx + "," + playerTy + ")  出口 (" +
               exitTx + "," + exitTy + ")");
    ui.setText("stats", "可见 " + visibleCount + "  已探索 " + exploredCount +
               "  路径长 " + pathLen + "  掉落 " + loot.len());
    local bagText = "背包: 药水x" + bag.countItem("hex.potion") +
                    " 钥匙x" + bag.countItem("hex.key") +
                    " 宝石x" + bag.countItem("hex.gem") +
                    " 币x" + bag.countItem("hex.coin");
    ui.setText("bag", bagText);
    local log = "";
    foreach (line in logLines) {
        if (log.len() > 0) log += "\n";
        log += line;
    }
    ui.setText("log", log);
}

function switchLevel(delta) {
    local i = levelIds.find(level);
    level = levelIds[(i + delta + levelIds.len()) % levelIds.len()];
    regenerate();
}

eve_init = function() {
    gfx.setBackgroundColor(0.05, 0.06, 0.09, 1.0);
    if (map == null) map = eve.Map();
    if (procgen == null) procgen = eve.Procgen();
    if (particles == null) particles = eve.Particles();
    if (spatial == null) spatial = eve.Spatial();
    ensureEntities();
    if (!uiBuilt) buildUi();
    regenerate();
};

eve_update = function(dt) {
    if (moveCd > 0.0) moveCd -= dt;

    if (keyPressed("1")) { level = 1; regenerate(); }
    if (keyPressed("2")) { level = 2; regenerate(); }
    if (keyPressed("3")) { level = 3; regenerate(); }
    if (keyPressed("4")) { level = 4; regenerate(); }
    if (keyPressed("5")) { level = 5; regenerate(); }
    if (keyPressed("6")) { level = 6; regenerate(); }
    if (keyPressed("7")) { level = 7; regenerate(); }
    if (keyPressed("8")) { level = 8; regenerate(); }
    if (keyPressed("9")) { level = 9; regenerate(); }
    if (keyPressed("0")) { level = 0; regenerate(); }
    if (keyPressed("n") || keyPressed("N") || keyPressed("]")) switchLevel(1);
    if (keyPressed("b") || keyPressed("B") || keyPressed("[")) switchLevel(-1);
    if (keyPressed("r") || keyPressed("R")) {
        seed += 1;
        regenerate();
    }
    if (keyPressed("t") || keyPressed("T")) {
        if (fovAlgo == "shadowcast") fovAlgo = "raycast";
        else if (fovAlgo == "raycast") fovAlgo = "permissive";
        else if (fovAlgo == "permissive") fovAlgo = "rectangle";
        else fovAlgo = "shadowcast";
        if (fov != null) {
            fov.setAlgorithm(fovAlgo);
            fov.markDirty();
            refreshFov();
        }
        status = "FOV 算法 → " + fovAlgo;
        pushLog(status);
    }
    if (keyPressed("f") || keyPressed("F")) { algo = "dungeon.bsp"; regenerate(); }
    if (keyPressed("g") || keyPressed("G")) { algo = "cave.cellular"; regenerate(); }
    if (keyPressed("h") || keyPressed("H")) { algo = "wfc.simple"; regenerate(); }
    if (keyPressed("e") || keyPressed("E")) tryPickup();

    if (moveCd <= 0.0) {
        local moved = false;
        if (keyDown("w") || keyDown("W") || keyDown("Up")) moved = tryMove(0, -1);
        else if (keyDown("s") || keyDown("S") || keyDown("Down")) moved = tryMove(0, 1);
        else if (keyDown("a") || keyDown("A") || keyDown("Left")) moved = tryMove(-1, 0);
        else if (keyDown("d") || keyDown("D") || keyDown("Right")) moved = tryMove(1, 0);
        if (moved) moveCd = 0.12;
    }

    if (featureEnabled("particles", level == 0 || level >= 5))
        particles.update(dt);
    map.update(dt);
    refreshHud();
};

eve_render = function() {
    gfx.clear();
    map.render(gfx);

    // Mud / high-cost cells.
    if (featureEnabled("cellcost", level == 0 || level == 7)) {
        foreach (m in mudCells) {
            local wx = layer.tileToWorldX(m.tx, m.ty);
            local wy = layer.tileToWorldY(m.tx, m.ty);
            gfx.drawSolidRect(wx + TILE_W * 0.15, wy + TILE_H * 0.2,
                              TILE_W * 0.7, TILE_H * 0.6, 0.45, 0.32, 0.12, 0.55);
        }
    }

    // A* path breadcrumbs.
    if ((featureEnabled("path", true)) && (level == 0 || level == 1 || level == 7 || level == 17 || level == 18 || level == 25 || level == 27) && path != null) {
        local i = 0;
        while (i < path.getLength()) {
            local tx = path.getX(i);
            local ty = path.getY(i);
            local wx = layer.tileToWorldX(tx, ty);
            local wy = layer.tileToWorldY(tx, ty);
            gfx.drawSolidRect(wx + TILE_W * 0.35, wy + TILE_H * 0.35,
                              TILE_W * 0.3, TILE_H * 0.3, 0.2, 0.7, 0.9, 0.55);
            i += 1;
        }
    }

    // Flow-field swarm paths.
    if (featureEnabled("flow", level == 0 || level == 6 || level == 17 || level == 23 || level == 30) && flowPaths.len() > 0) {
        foreach (fp in flowPaths) {
            local i = 0;
            while (i < fp.getLength()) {
                local wx = layer.tileToWorldX(fp.getX(i), fp.getY(i));
                local wy = layer.tileToWorldY(fp.getX(i), fp.getY(i));
                gfx.drawSolidRect(wx + TILE_W * 0.4, wy + TILE_H * 0.4,
                                  TILE_W * 0.2, TILE_H * 0.2, 0.95, 0.55, 0.15, 0.7);
                i += 1;
            }
        }
    }

    // FoW overlay — mask intensity when mask feature is on.
    if (featureEnabled("fov", level == 0 || level >= 2) && fov != null) {
        local y = 0;
        while (y < layer.getMapHeight()) {
            local x = 0;
            while (x < layer.getMapWidth()) {
                if (layer.getTile(x, y) == 0) { x += 1; continue; }
                local vis = fov.isVisible(x, y);
                if (!vis) {
                    local wx = layer.tileToWorldX(x, y);
                    local wy = layer.tileToWorldY(x, y);
                    if (featureEnabled("mask", level == 9 || level == 22 || level == 24)) {
                        local mb = fov.getMaskByte(x, y).tofloat();
                        local a = 1.0 - (mb / 255.0);
                        if (a < 0.2) a = 0.2;
                        gfx.drawSolidRect(wx, wy, TILE_W, TILE_H, 0.0, 0.0, 0.05, a);
                    } else if (!fov.isExplored(x, y)) {
                        gfx.drawSolidRect(wx, wy, TILE_W, TILE_H, 0.0, 0.0, 0.0, 0.82);
                    } else {
                        gfx.drawSolidRect(wx, wy, TILE_W, TILE_H, 0.0, 0.0, 0.0, 0.45);
                    }
                }
                x += 1;
            }
            y += 1;
        }
    }

    // Loot markers.
    if (featureEnabled("pickup", level == 0 || level >= 4)) {
        foreach (L in loot) {
            if (L.quantity == 0) continue;
            if (featureEnabled("fov", level == 0 || level >= 2) && fov != null && !fov.isVisible(L.tx, L.ty))
                continue;
            gfx.drawSolidRect(L.wx - 5.0, L.wy - 5.0, 10.0, 10.0, 0.95, 0.35, 0.85, 1.0);
        }
    }

    // Exit marker.
    local ex = layer.tileToWorldX(exitTx, exitTy);
    local ey = layer.tileToWorldY(exitTx, exitTy);
    if (level == 1 || featureEnabled("light", level >= 3) || level == 0 ||
        (fov != null && fov.isExplored(exitTx, exitTy)))
        gfx.drawSolidRect(ex + TILE_W * 0.25, ey + TILE_H * 0.25,
                          TILE_W * 0.5, TILE_H * 0.5, 0.25, 0.9, 0.4, 0.85);

    // Hero + torch glow.
    local pos = {};
    playerWorldCenter(pos);
    if (featureEnabled("light", level == 0 || level == 3 || level >= 8)) {
        gfx.drawSolidRect(pos.x - 40.0, pos.y - 40.0, 80.0, 80.0, 1.0, 0.7, 0.35, 0.12);
        gfx.drawSolidRect(pos.x - 22.0, pos.y - 22.0, 44.0, 44.0, 1.0, 0.85, 0.45, 0.18);
    }
    // Static exit torch for multi-revealer levels.
    if (featureEnabled("perception", level == 0 || level == 8 || level == 30) && torchRevealerId >= 0) {
        local txw = layer.tileToWorldX(exitTx, exitTy) + TILE_W * 0.5;
        local tyw = layer.tileToWorldY(exitTx, exitTy) + TILE_H * 0.5;
        gfx.drawSolidRect(txw - 16.0, tyw - 16.0, 32.0, 32.0, 0.4, 0.7, 1.0, 0.22);
    }
    gfx.drawSolidRect(pos.x - 9.0, pos.y - 9.0, 18.0, 18.0, 0.95, 0.85, 0.35, 1.0);

    if (featureEnabled("particles", level == 0 || level == 5 || level >= 8))
        particles.render(gfx);

    ui.beginFrameAndRender();
};
