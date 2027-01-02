// EVEngine WebGPU Playground — 默认 3D 示例（旋转木纹球体）
//
// 热更新说明：
//   - 修改 eve_update / eve_render 后按 Ctrl+Enter（或“应用”），下一帧立即生效；
//   - `__pg` 表里的状态会在热更新时保留（试试把 spinSpeed 改大，应用后球体转得更快且
//     frames 不会清零）；
//   - 点“重置状态”会清空 __pg 并重建场景。
// 木纹贴图让旋转一目了然——试试改成 spinSpeed = 2.5 看转速变化。

persist __pg = {}
// 顶层初始化：每次 dofile（应用/重置）都会执行，保证 eve_update 在任何时刻
// 都能安全访问状态，不依赖 eve_init 是否已运行。
if (!("frames" in __pg)) __pg.frames <- 0;

local spinSpeed = 0.4; // ← 试着改成 1.5，然后按 Ctrl+Enter

eve_init = function() {
    gfx.setBackgroundColor(0.04, 0.05, 0.12, 1.0);

    if (!("cam" in __pg)) {
        __pg.cam <- eve.Camera3D();
        __pg.cam.setEye(0.0, 0.0, 3.2);
        __pg.cam.setTarget(0.0, 0.0, 0.0);
        __pg.cam.setFov(45.0);
        __pg.cam.setActive(true);
    }

    if (!("ball" in __pg)) {
        __pg.ball <- eve.Renderable3D();
        __pg.ball.setMesh(gfx.newMeshSphere(48, 24));
        __pg.ball.setTexture(gfx.newTextureFromFile("playground/assets/wood.jpg"));
        __pg.ball.setTint(1.0, 0.96, 0.9, 1.0);
        __pg.ball.setRoughness(0.72);
        __pg.ball.setMetallic(0.04);
    }

    gfx.setDirectionalLight(-0.35, 0.7, 0.45, 1.0, 0.95, 0.9);

    if (has_module("map") && ("RPG" in eve)) {
        local layer = map.newLayerFromFile("playground/assets/webgpu-smoke-map.json");
        if (layer == null || layer.getTile(1, 0) != 2) {
            throw "WebGPU map smoke failed to load the expected tile";
        }

        local rpg = eve.RPG();
        local actor = rpg.newActor();
        actor.setBaseAttribute("attack", 14.0);
        if (actor.getBaseAttribute("attack") != 14.0) {
            throw "WebGPU RPG smoke failed to retain the actor attribute";
        }
        print("webgpu map and rpg verified\n");

        if (has_module("rts") && has_module("hd2d")) {
            local sim = eve.RTS();
            local world = sim.configureScriptWorld(2, 2, 1.0, 0.0, 0.0);
            if (!world.ok) throw "WebGPU RTS world setup failed: " + world.status.summary;
            local obstacle = sim.setScriptNavigationBlocked(1, 0, true);
            if (!obstacle.ok) throw "WebGPU RTS navigation setup failed: " + obstacle.status.summary;

            local builder = hd2d.newTileMap3D();
            if (builder.buildMesh(gfx, layer) == null) {
                throw "WebGPU HD-2D smoke failed to upload the tile mesh";
            }
            print("webgpu rts and hd2d verified\n");
        }
    }

    if (has_module("anim") && has_module("particles") && has_module("climbing")) {
        local sheet = anim.newSpriteSheetFromAtlasJson(
            gfx, "playground/assets/tiles.png", "playground/assets/webgpu-smoke-atlas.json");
        if (sheet == null || sheet.getFrameCount() != 2 || sheet.findFrame("a") != 0) {
            throw "WebGPU animation smoke failed to load the atlas in name order";
        }

        local spine = anim.newSpineSkeletonDataFromJson(@"{
            ""bones"": [{""name"": ""root""}],
            ""animations"": {""move"": {""bones"": {""root"": {""translate"": [
                {""x"": 0}, {""time"": 1, ""x"": 5, ""curve"": ""stepped""}
            ]}}}}
        }");
        if (spine == null || spine.getBoneCount() != 1 || spine.getAnimationDuration(0) != 1.0) {
            throw "WebGPU animation smoke failed to load a Spine timeline";
        }

        local emitter = particles.newEmitter(8);
        emitter.emit(3);
        if (emitter.getCount() != 3) throw "WebGPU particles smoke failed to spawn particles";

        local climbingRuntime = climbing.newRuntime();
        if (!climbingRuntime.ok) throw "WebGPU climbing smoke failed: " + climbingRuntime.status.summary;
        local configured = climbingRuntime.value.setProfile(0.35, 1.8, 0.03, 2.0, 1.5, 0.7, 0.25, -1);
        if (!configured.ok) throw "WebGPU climbing profile failed: " + configured.status.summary;
        local released = climbingRuntime.value.release();
        if (!released.ok || !climbingRuntime.value.isStale()) throw "WebGPU climbing smoke failed to release runtime";

        print("webgpu animation particles and climbing verified\n");
    }

    if (has_module("procgen") && has_module("snow") && ("Voxel" in eve)) {
        local params = procgen.newParams();
        if (!params.ok) throw "WebGPU terrain params failed: " + params.status.summary;
        params.value.setSize(9, 9);
        params.value.setSeed(42);
        params.value.setFloat("frequency", 0.11);
        local terrain = procgen.generateHeightmap(params.value);
        if (!terrain.ok) throw "WebGPU terrain generation failed: " + terrain.status.summary;
        local heights = terrain.value;
        if (heights.getWidth() != 9 || heights.getHeight() != 9 || heights.height(4, 4) == heights.height(7, 5)) {
            throw "WebGPU terrain smoke expected a non-flat heightmap";
        }

        local field = snow.newField(9, 9);
        field.fill(0.75);
        field.clearDirty();
        field.stampImpact(4.0, 4.0, 2.0, 0.5);
        if (!field.isDirty() || field.height(4, 4) >= field.height(0, 0)) {
            throw "WebGPU snow impact did not depress the field";
        }
        local combined = procgen.newHeightmap(9, 9);
        if (!combined.ok) throw "WebGPU snow output failed: " + combined.status.summary;
        if (!snow.applyToHeightmap(field, heights, combined.value, 0.5) ||
            fabs(combined.value.height(4, 4) - heights.height(4, 4) - field.height(4, 4) * 0.5) > 0.0001) {
            throw "WebGPU snow composition did not update terrain height";
        }
        local layers = procgen.analyzeTerrain(combined.value, 32.0, 0.22, 0.42);
        local chunk = procgen.buildTerrainChunk(combined.value, layers, 0, 0, 8, 8, 0, 1.0, 3.0, 0.0);
        if (chunk == null || procgen.generateTerrainChunkMesh(chunk, gfx) == null) {
            throw "WebGPU terrain smoke failed to upload the generated mesh";
        }

        local voxel = eve.Voxel();
        local world = voxel.newWorld();
        world.setTerrain(42, 1, 2, 3, 8.0, 4.0, 0.11);
        if (world.streamAround(0, 0, 0, 0) != 1 || !world.hasChunk(0, 0, 0) ||
            world.getVoxel(0, 0, 0) == 0 || world.getDirtyCount() != 0) {
            throw "WebGPU voxel smoke failed to generate and remesh a terrain chunk";
        }

        world.setVoxel(0, 0, 0, 0);
        if (world.getVoxel(0, 0, 0) != 0 || world.remeshDirty() != 1 || world.getDirtyCount() != 0) {
            throw "WebGPU voxel smoke failed to remesh an edited chunk";
        }
        local snowTexture = snow.uploadTexture(field, gfx, "height");
        field.stampImpact(3.0, 3.0, 1.0, 0.25);
        if (snowTexture == null || !snow.updateTexture(field, snowTexture, gfx, "height")) {
            throw "WebGPU snow smoke failed to upload and update the height texture";
        }

        local kit = eve.HouseGen();
        if (kit.newLayout() == null || (!("Model3D" in eve) && ("instantiate" in kit))) {
            throw "WebGPU house layout smoke expected portable layout bindings";
        }
        print("webgpu terrain voxel and snow verified\n");
    }

    print("webgpu main.nut init ok\n");
};

eve_update = function(dt) {
    if (!("ball" in __pg)) return;
    __pg.ball.setYaw(__pg.ball.getYaw() + dt * spinSpeed);
    __pg.frames += 1;
};

eve_render = function() {
    gfx.clear();
    gfx.render3D();
};

// 热更新后由引擎调用（soft_reload_scripts → dofile → eve_reload）。
eve_reload <- function() {
    local frames = ("frames" in __pg) ? __pg.frames : 0;
    print("hot-reload applied — state kept (frames=" + frames + ", spinSpeed=" + spinSpeed + ")\n");
};
