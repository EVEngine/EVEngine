# CAMERA — 3D Camera Controllers

Demonstrates `eve.Camera` / `eve.CameraController`: gameplay rigs selected by a
priority director, obstruction recovery, additive impulses, and a camera timeline with
event markers, in addition to the basic smoothed view behaviors.

Run it like any example:

```
make run/win32-debug GAME=examples/camera-controllers
```

## Behaviors

- **follow** — 自动追踪核心玩家（第三人称跟随）。镜头挂在 `target + offset`，始终看向目标。
- **orbit** — 自动盘旋。绕 `target` 公转，`azimuth` 按 `orbitSpeed` 自动旋转。
- **topdown** — 俯视。从 `target` 正上方 `radius` 高处往下拍。
- **firstperson** — 第一人称。`eye` 位于 `target`，用 `yaw` / `pitch` 控制朝向。
- **cinematic** — 过场 / 自动切换视角。在一组命名 `View` 之间平滑插值。
- **lockon** — 双目标锁定。镜头跟随两个移动目标，需要时自动扩大 FOV。

Story establishing shots and film moves (overview push/pop, dolly/crane/orbit-reveal)
live on `eve.CinemaDirector` — see [`examples/cinematic-story-camera`](../cinematic-story-camera/).

The center obstacle exercises alternate sight lines and camera retraction. Switching from
follow to lock-on uses an authored ease-out transition. Cinematic mode loops through rig
cuts and emits `camera.beat` markers.

## Controls

- **1–6** 或面板按钮切换六种行为。
- **FOV -5 / +5** 实时调整镜头。调试栏显示 Rig、混合进度、构图偏移和碰撞结果。
- **Edit timeline** 打开同屏编辑面板。拖动播放头后可添加或更新该时刻的 FOV 关键帧，也可调整 Orbit 切点的时刻、混合时长和曲线。过场轨道以距离计时，可在注视点和切线朝向之间切换。
- **Toggle split view** 在两个视口分别显示玩法镜头和区域镜头。右侧视角随移动目标进入或离开东部区域而切换。
- **方向键**：firstperson 下调整朝向。
- **空格**：orbit 下切换自动盘旋开 / 关。

## API quick start

```squirrel
local cam  = eve.Camera3D();
local ctrl = eve.CameraController();

ctrl.setCamera(cam);
ctrl.setMode("follow");          // follow / orbit / topdown / firstperson / cinematic / lockon
ctrl.setTarget(px, py, pz);      // 要追踪/观察的对象
ctrl.setOffset(0.0, 2.6, 6.0);   // follow：镜头相对目标的偏移
ctrl.setSmooth(6.0);             // 平滑移动（指数阻尼）
ctrl.setOrbitSpeed(20.0);        // orbit：自动盘旋速度

// cinematic：定义一组命名视角，自动循环切换
ctrl.addView("front", 0, 3, 12, 0, 1, 0);
ctrl.addView("side",  14, 3, 0,  0, 1, 0);
ctrl.playSequence(3.0);          // 每 3 秒切到下一个视角

// 每帧驱动
eve_camera_update = function(dt) {
    ctrl.update(dt);
};
```
