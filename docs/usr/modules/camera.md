# 3D 相机控制器（CameraController）

**脚本入口：** `eve.CameraController()` / `eve.CinemaDirector()`

## 这篇解决什么

- **问题**：玩法跟随 / 环绕 / 俯视 / 第一人称 / 锁定；故事场景要切到全剧建立镜头（overview），再 dolly / crane / orbit-reveal，最后无玩法机位。
- **入口**：玩法与 Rig/Timeline 用 `CameraController`；故事全景与电影运镜用 `CinemaDirector`（`bind` → `defineOverview` → `pushOverview` → 运镜 → `pop`）。
- **不要**：用 `addView` + 手写 `activateRig` 拼装“推全景再还原”——那是过场幻灯片 API，不是故事栈。
- **相关**：基础视角示例 [`examples/camera-controllers`](../../../examples/camera-controllers/)；故事全景示例 [`examples/cinematic-story-camera`](../../../examples/cinematic-story-camera/)。

## 这篇解决什么

- 可复用视角行为：跟随、环绕、俯视、第一人称、过场与锁定。
- 第一人称：`setMode("firstperson")`，眼点在 `setTarget`，用 `setYaw`/`setPitch` 或
  `addInput` 转向；脚本需自持 yaw/pitch 副本（控制器无 `getYaw` 绑定）。相对鼠标见
  [`mouse`](mouse.md)。推荐灵敏度约 `0.12` 度/相对像素，俯仰钳制 `[-89, 89]`。
  Head bob 由游戏/combat `FpsHeadBob` 加在 eye Y 上，再写入 `setTarget`。
  可玩组装：[`examples/fps-arena`](../../examples/fps-arena/)。
- 不要：把游戏角色移动写进 CameraController；不要用屏幕中心差值替代 `setRelativeMode`。

在 `Camera3D` 之上提供可复用的视角行为：跟随、环绕、俯视、第一人称、过场与锁定。
模块还提供优先级 Camera Rig、遮挡修正、构图、Impulse Modifier，可发送
`Event` 的 Camera Timeline，以及故事向的 `CinemaDirector`。`Camera3D` 本身只描述“看哪里”；本模块负责“怎么移动”。

## 基本用法

```squirrel
cam <- eve.Camera3D();
cam.setEye(0.0, 3.0, 8.0);
cam.setTarget(0.0, 1.0, 0.0);
cam.setFov(50.0);
cam.setAmbient(0.3, 0.32, 0.34);
gfx.setDirectionalLight(-0.4, 0.9, 0.35, 1.9, 1.6, 1.3);

ctrl <- eve.CameraController();
ctrl.setCamera(cam);
ctrl.setMode("orbit");
ctrl.setTarget(0.0, 1.0, 0.0);
ctrl.setRadius(8.0);
ctrl.setOrbitSpeed(0.6);
ctrl.snap();

eve_camera_update = function(dt) { ctrl.update(dt); };
```

## 更新阶段与传送

在 `eve_update(dt)` 中更新角色、动画和场景节点。在
`eve_camera_update(dt)` 中推进跟随、过场和相机效果。该回调在
Scene 组件刷新和世界变换更新之后、渲染之前执行，游戏暂停时随玩法一起暂停。
已有手动更新入口仍可用。将同一控制器迁移到新回调时移除原来的逐帧调用。

传送或换跟随目标后，在新变换可见时调用 `ctrl.resetMotion()`。它重新读取目标，
丢弃旧死区、Rig 混合与遮挡距离，直接求值并检查新机位。

## Rig 与 Director

Rig 是一份可复用的相机参数快照，Director 会选中优先级最高的 enabled Rig：

```squirrel
ctrl.setMode("follow");
ctrl.setOffset(0.0, 2.8, 7.0);
ctrl.setFov(55.0);
ctrl.addRig("gameplay", "follow", 10);

ctrl.setMode("orbit");
ctrl.setRadius(5.0);
ctrl.setElevation(20.0);
ctrl.setFov(42.0);
ctrl.addRig("boss", "orbit", 30);

ctrl.setRigEnabled("boss", false);      // gameplay 自动接管
ctrl.activateRig("boss", 0.6);          // 显式平滑切换
ctrl.saveRigState("boss");              // 保存当前参数回 preset
```

`addRig(name, mode, priority)` 创建时保存当前的 target、offset、lookAhead、构图、
orbit/first-person 参数、FOV、平滑和限速。`removeRig` 删除，`getActiveRig` 返回当前
Rig。`setRigPriority` / `setRigEnabled` 可在游戏状态变化时驱动 Director。

Rig 混合从当前机位开始，每帧重新计算目标机位；混合中可以再次调用
`activateRig` 接管。正交与透视在切换 Rig 时直接切换投影类型，机位继续按时长混合。

`setRigTransition(source, destination, seconds, curve)` 可以为自动选择和
`transitionToRig(name)` 配置转场。空字符串匹配任意 Rig。规则优先级从高到低为
精确匹配、只匹配目标、只匹配来源、全局默认。曲线可用 `linear`、`smoothstep`、
`easeIn`、`easeOut`。时长为零时直接切换。规则随 `.camera.json` 一起保存。

```squirrel
ctrl.setRigTransition("", "", 0.25, "smoothstep");
ctrl.setRigTransition("gameplay", "boss", 0.65, "easeOut");
ctrl.setRigTransition("boss", "gameplay", 0.35, "linear");
ctrl.transitionToRig("boss");
```

显式调用 `activateRig(name, blendTime)` 时使用指定时长和默认平滑曲线。
Timeline 切镜也可以通过 `addTimelineCutWithCurve(time, rig, seconds, curve)` 单独指定曲线。

### 区域 Rig

`setRigZone(id, rig, priority, minX, minY, minZ, maxX, maxY, maxZ)` 为自动 Director
添加盒形区域。区域按自己的优先级处理重叠，同优先级优先保留当前区域。
`setZoneExitMargin(distance)` 给当前区域增加退出缓冲，高优先级区域仍可立即接管。
默认用跟随节点或最近的 `setTarget()` 查询区域，也可用 `setZoneAnchor(x,y,z)`
指定独立查询位置。离开区域时交还原来的玩法 Rig，切换使用已配置的转场规则。
区域和退出距离随 `.camera.json` 保存。

### 双人分屏

给每个玩家独立创建 `CameraController`、`Camera3D` 和离屏 Canvas。在
`eve_camera_update(dt)` 分别更新目标和控制器，在 `eve_render()` 中调用
`camera.renderSplit(gfx, left, leftCanvas, right, rightCanvas, true, 0.5)`。
最后两个参数指定左右分屏和第一个视口的比例，把 `true` 改为 `false` 可上下分屏。
调用前清屏，每个 Canvas 复用即可。系统按 Canvas 宽高比渲染并在视口内居中合成。
这条路径使用带显式相机的离屏场景渲染，两侧分别选择自己的 Rig 和区域。

## 构图、目标和遮挡

- `setTargetNode(nodeRef)` 直接跟随稳定的 `SceneNodeRef`；传 `null` 后可重新使用
  `setTarget(x,y,z)`。Scene 的 transform 应先于 camera 更新。
- `setComposition(x,y)` 设置归一化横纵构图偏移；范围会限制在 `-0.9..0.9`。
- `setDeadZone(radius)` 让目标在世界空间死区内移动时不推动镜头。
- `setFov(degrees)` / `getFov()` 管理镜头 FOV，输入限制为 `1..179` 度。
- `addInput(yawDeltaDeg,pitchDeltaDeg,zoomDelta)` 接收与设备无关的输入增量，统一
  驱动 orbit / first-person；调用方可从鼠标、手柄或触摸模块提供 delta。
- `setCollisionEnabled` 开启球形探针；`setCollisionRadius` 设置探针半径，
  `setCollisionRecovery` 设置遮挡解除后的恢复阻尼。
- 若 Physics/Box3D 模块存在，探针会自动查询所有存活的 `World3D`，无需逐个注册；
  `setCollisionMask(mask)` 过滤 category bits，`setCollisionIgnoredBody(id)` 排除玩家刚体，
  `getCollisionBodyId()` 返回当前命中的动态刚体。Physics 不存在时 camera 仍可独立使用。
- `addCollisionBox(minX,minY,minZ,maxX,maxY,maxZ)` 注册静态遮挡体，
  `clearCollisionBoxes` 清空；`isObstructed()` 查询当前状态。

碰撞缩进会立即发生，恢复采用阻尼。`snap()` 同样会避障，逐帧更新也会在平滑
和震动后检查输出机位。`setOcclusionOffsets(lateral, vertical)` 可以按世界单位开启
备用机位。直视线被挡时，优先保留仍可用的上次机位，否则依次检查右移、左移和抬高，
并在全被挡住时缩回。两个参数默认都是零，第一人称保持原视角行为。

## 锁定（lockon）

`setMode("lockon")` 把镜头放到玩家身后、看向 `setTarget` 与 `setSecondaryTarget`
的中点。Combat 模块的 `CombatCameraFraming` 拥有同一套数学；本控制器只存储世界坐标，
不引用 combat 类型。没有 secondary target 时回退为按 offset/yaw 跟在玩家身后。

```squirrel
ctrl.setMode("lockon");
ctrl.setTarget(playerX, playerY, playerZ);
ctrl.setOffset(0.0, 2.0, 6.0);
ctrl.setLookAhead(0.0, 1.2, 0.0);
ctrl.setSecondaryTarget(lockX, lockY, lockZ);
ctrl.snap();
```

`clearSecondaryTarget()` 清除锁定点。`hasSecondaryTarget()`、`getSecondaryTargetX()`、
`getSecondaryTargetY()`、`getSecondaryTargetZ()` 读取当前存储的坐标。

设置第二目标后可用 `setLockOnFraming(viewWidth / viewHeight, 0.10, 95.0)`
开启自动取景。以浮点数传入宽高比，视口变化时更新它。`0.10` 给画面每边留出边距，
`95.0` 是自动扩大的垂直 FOV 上限。相机按最终机位投影两点，需要时临时扩大
输出 FOV，保留 Rig 的基础 FOV。宽高比传 `0` 可关闭。遮挡导致目标在机位后方、
或超出最大 FOV 时，两个目标仍可能出画。

## Modifier / Impulse

`addImpulse(positionAmplitude, rotationAmplitude, duration, seed)` 叠加一个确定性、
随时间衰减的位置与旋转冲击，适合命中、爆炸和落地反馈；`clearImpulses()` 立即清除。
`addFovImpulse(degrees,duration)` 叠加冲刺/受击常用的 FOV 脉冲。多个 modifier
可以同时叠加，不会改变 Rig 的基础参数。

动作时间线中的 `presentation:camera` 可直接驱动同一套真实 Impulse。先调用
`setActionCuesEnabled(true)` 显式把控制器注册为当前动作相机；销毁控制器会自动注销，也可传 `false`
提前断开。payload 至少包含 LogicalId 格式的 `cue`，并可设置 `positionAmplitude`、
`rotationAmplitude`、`fovAmplitude`、`durationSeconds` 和确定性 `seed`。未注册控制器时运行时返回
可观测的 NotFound，不会静默吞掉镜头事件。

```squirrel
ctrl.setActionCuesEnabled(true);
// presentation:camera payload 示例：
// { cue="combat:heavy-impact", positionAmplitude=0.12,
//   rotationAmplitude=2.5, fovAmplitude=3.0, durationSeconds=0.3, seed=47 }
```

### 带空间衰减的震动

```squirrel
local impact = eve.CameraShakeProfile();
impact.position = 0.3;
impact.rotation = 2.0;
impact.fov = 4.0;
impact.duration = 0.45;
impact.attack = 0.04;
impact.frequency = 37.0;
impact.decayExponent = 2.0;
impact.innerRadius = 2.0;
impact.outerRadius = 16.0;
impact.channels = 1;
ctrl.setShakeChannels(1);
ctrl.addSpatialShake(impact, blastX, blastY, blastZ, 42);
```

同一份 Profile 可用于多个震源。相机到震源小于内半径时使用完整强度，
到外半径时衰减到零。通道是位掩码，交集为空时相机忽略该震动。
`attack` 是起振时长，`decayExponent` 控制随后衰减的形状。

## Timeline 与 Event

```squirrel
local cameraEvents = eve.PlatformEvent();
ctrl.setEventSink(cameraEvents);
ctrl.clearTimeline();
ctrl.addTimelineCut(0.0, "gameplay", 0.0);
ctrl.addTimelineEvent(1.2, "camera.dialogue", "intro");
ctrl.addTimelineFloat(0.0, "fov", 48.0);
ctrl.addTimelineFloat(2.0, "fov", 36.0);
ctrl.addTimelineCut(2.0, "boss", 0.75);
ctrl.playTimeline(false);

// 既可从共享 Event 队列消费，也可直接从 controller 的 FIFO 队列逐个消费 marker。
local marker = ctrl.consumeTimelineEvent();
if (marker != "") print(marker + ": " + ctrl.getTimelineEventData() + "\n");
```

- `playTimeline(loop)` / `pauseTimeline()` / `stopTimeline()` 控制播放。
- `seekTimeline(time, fireEvents)` 定位；`getTimelineTime()` 和
  `isTimelinePlaying()` 查询状态。
- `addTimelineCut(time, rigName, blendTime)` 添加切镜点。混合从该时间点开始，
  Timeline 时长包含最后一个切点的混合尾段。首个切点之前显示进入 Timeline 时的
  起始 Rig，循环时也从这里重新求值。拖动和播放会按同一套切点规则计算机位、
  FOV 和权重；场景节点和碰撞仍按当前场景状态处理。
- 暂停或自然播放到尾部时保持当前镜头；调用 `stopTimeline()` 可交还自动 Rig 选择。
  手动定位后调用 `snap()` 可立即刷新输出相机。
- `addTimelineEvent(time, name, data)` 添加 marker。若设置了 `Event` sink，marker
  同时进入全局事件队列；否则仍可通过 `consumeTimelineEvent()` 读取。单帧跨过多个
  marker 时不会覆盖，可用 `getPendingTimelineEventCount()` 查询积压数。
- `addTimelineFloat(time, property, value)` 添加线性属性关键帧；property 支持 `fov`、
  `radius`、`smooth`、`compositionX`、`compositionY`。这些属性仍使用线性插值。
- `setTimelinePose(time, eyeX, eyeY, eyeZ, lookX, lookY, lookZ)` 插入或替换一个
  机位关键帧。播放或定位到 `cinematic` Rig 时，眼点和注视点按时间参数化的三次样条求值。
  也可分别编辑 `eyeX/Y/Z`、`lookX/Y/Z` 轨道，省略的轴沿用 Rig。
  轨道随 `.camera.json` 保存，与 FOV、切镜和事件一起播放。
- `setTimelineRail("tangent", true)` 让镜头沿轨道切线朝向，并按眼点沿样条的
  采样距离近似匀速前进。使用 `"lookAt"` 可继续朝向注视点关键帧，传 `false`
  按原始关键帧时间行进。FOV、切镜与事件继续使用原时间轴。

## Camera Asset 与调试快照

`serializeAsset()` 将全部 Rig、cut、marker 和 float track 输出为带 `version` 的 JSON；
`deserializeAsset(json)` 校验后替换当前配置。游戏可配合 Filesystem/Data 模块把字符串
保存为 `.camera.json`。`getRigCount()`、`getTimelineDuration()`、
`getPendingTimelineEventCount()`、`getCollisionBodyId()` 可供编辑器 inspector、测试和
运行时 HUD 生成轻量调试快照。

运行时可读取 `debugState()`，其中包含当前 Rig、混合权重、输出机位、
构图偏移、碰撞探针和命中物体。编辑器可通过 `CameraDocumentTarget::makeUpdateKey`
按稳定 ID 修改关键帧和切镜曲线，再调用 `CameraDocumentRuntime::refresh`。
刷新会在原控制器上重新采样，保留跟随节点、碰撞配置、事件队列、播放头和循环状态。
`debugGizmo` 仍可返回视锥、构图标记与碰撞探针数据。

脚本编辑界面也可直接用 `setTimelineFloat(time, property, value)` 更新自动化关键帧，
以及 `editTimelineCut(oldTime, newTime, rig, seconds, curve)` 更新切点并立即预览。
同一时刻有多个发往相同 Rig 的切点时，脚本入口编辑第一个；需要精确选择身份时，
使用编辑器的稳定 ID。[`camera-controllers` 示例](../../../examples/camera-controllers/README.md)
提供同屏画面、播放头、FOV 关键帧和转场参数。

## 2D 跟随、拖拽区和地图边界

```squirrel
camera2d <- eve.Camera2D();
follow2d <- eve.CameraController2D();
follow2d.setCamera(camera2d);
follow2d.setDamping(8.0);
follow2d.setDragZone(0.25, 0.15);
follow2d.setBounds(0.0, 0.0, mapWidth, mapHeight);

eve_camera_update = function(dt) {
    follow2d.setTarget(playerX, playerY);
    follow2d.update(dt, gfx.getWidth(), gfx.getHeight());
};
```

拖拽区的参数是相对视口半宽和半高的比例，目标在区内移动时镜头保持原位。
边界会按实际视口尺寸和相机缩放计算。视口比地图大时，对应轴居中。
`snap(width, height)` 在边界内立即对准目标，`clearBounds()` 可撤销默认边界。
`setRoom(id, priority, minX, minY, maxX, maxY)` 可按目标所在房间接管视口边界。
`setRoomExitMargin(distance)` 为当前房间保留退出缓冲，离开所有房间后回到默认边界。
`getActiveRoom()` 返回当前房间 ID。

## 目标导向指南

### 第三人称跟随玩家

`setMode("follow")` + `setTarget(x, y, z)`（每帧更新为玩家坐标）+
`setOffset(0, 2.6, 6.0)` + `setSmooth(6.0)`；玩家高速移动时 `setLookAhead`
让镜头略微前探。

### 过场动画

`setMode("cinematic")` 前用 `addView("front", ...)` 等注册多个命名视角，
`playSequence(3.0)` 在视角间平滑切换，`stopSequence()` / `isPlaying()` 控制。

### 故事全景 / 电影运镜（CinemaDirector）

玩家进入剧情点时，把镜头推到命名 overview（全剧建立镜头），播放短运镜，再弹回玩法：

```squirrel
local dir = eve.CinemaDirector();
local bound = dir.bind(ctrl);
if (!bound.ok) return;
eve.result.ignore(dir.defineOverview("plaza", 16.0, 12.5, 16.0, 0.0, 1.2, 0.0, 42.0), "define");
eve.result.ignore(dir.pushOverview("plaza", 0.8), "push");   // 暂停 Rig Director，入栈
eve.result.ignore(dir.dolly(4.0, 1.4), "dolly");              // 沿视线推进（正值靠近主体）
eve.result.ignore(dir.crane(3.0, 1.2), "crane");
eve.result.ignore(dir.orbitReveal(70.0, 2.0), "orbit");
eve.result.ignore(dir.pop(0.7), "pop");                      // 还原 captureFraming 快照

function eve_update(dt) {
    eve.result.ignore(dir.update(dt), "cinema");  // 先于 ctrl.update
    ctrl.update(dt);
}
```

- `pushOverview` 首次入栈会 `captureFraming`、关闭 priority director、停掉 sequence。
- `dolly` / `crane` / `orbitReveal` 只在栈非空时可用；`isMovePlaying` / `depth` / `getActiveOverview` 查询状态。
- `pop` 还原上一层 overview，或在栈空时 `restoreFraming` 回玩法。
- `setView(name, …, fov)` 供导演写入命名机位；玩法脚本一般不必直接调用。

## 绑定与行为说明

### `CameraController`

- 绑定：`setCamera(cam)` / `getCamera()`。
- Action Cue：`setActionCuesEnabled(enabled)` / `getActionCuesEnabled()`。
- 跟随目标：`setTarget(x,y,z)` / `setTargetNode(nodeRef)` / `getTargetX()` /
  `getTargetY()` / `getTargetZ()`、`setOffset(x,y,z)`、`setLookAhead(x,y,z)`。
- 模式：`setMode("follow"|"orbit"|"topdown"|"ortho"|"firstperson"|"cinematic"|"lockon")` / `getMode()`。
  `ortho` 与 `topdown` 同站位（正上方俯视），但投影切到 `Camera3D.setOrthographic`；离开
  `ortho` 时自动恢复透视。用 `setOrthoHeight(height)` / `getOrthoHeight()` 控制正交高度；
  像素对齐仍在 `Camera3D.setPixelConfig` / `setPixelOrthographic` 上配置。
- 环绕：`setRadius`、`setAzimuth`、`setElevation`、`setOrbitSpeed`、`setYaw`、`setPitch`。
- 平滑：`setSmooth(k)` 同时设置两路阻尼；也可用 `setPositionSmooth(k)` /
  `setTargetSmooth(k)` 独立控制机位与朝向跟随，再配合 `setMaxSpeed(v)`、`snap()`。
- 过场（兼容 API）：`addView(name, ex,ey,ez, tx,ty,tz)`、`setView(name,…,fov)`、
  `switchTo(name, blendTime)`、`playSequence(seconds)`、`stopSequence()`、`isPlaying()`。
- Director：`setDirectorEnabled` / `getDirectorEnabled`（故事导演入栈时会关闭）。
- `update(dt)`：每帧驱动（放到 `eve_update`）。

### `CinemaDirector`

- `bind(ctrl)` / `defineOverview(name, eye, target, fov)` / `pushOverview` / `pop`
- 运镜：`dolly(distance, duration)`、`crane(deltaY, duration)`、`orbitReveal(degrees, duration)`
- 状态：`update(dt)`、`isActive`、`depth`、`isMovePlaying`、`getActiveOverview`
- 所有变更 API 返回 Result；脚本侧用 `result.ok` 或 `eve.result.ignore`。

## 生命周期

- `Camera3D` 由脚本创建时默认 active，也可用 `setActive` 控制是否被渲染器采用；
  控制器只改其 eye/target，不负责渲染。
- 示例：[`examples/camera-controllers`](../../../examples/camera-controllers/main.nut)。

### PcgFreeCamera

`eve.PcgFreeCamera()` 移植 Pcg 的自由相机。先用 `configure(enabled,lockCursor,holdRightMouse,lookSpeed,moveSpeed,sprintSpeed,scrollIncrease,increaseValue,roll)` 配置，再将设备输入复制到 `eve.PcgFreeCameraInput()` 的 `mouseX`、`mouseY`、`scroll`、`forward`、`right`、`up`、`sprint`、`rightPressed`、`rightReleased`、`leftPressed`、`escapePressed`、`focused` 字段，并调用 `update(camera,input,dt)`。`capture(camera)` / `release()` 显式控制捕获；`setRoll()`、`getCaptured()`、`getSprintSpeed()`、`getYaw()`、`getPitch()`、`getRoll()` 提供状态。cursor 锁定由窗口层根据 `getCaptured()` 和配置执行。
### PcgCarCameraSetup

`eve.PcgCarCameraProfile()` 保留 Pcg `CarControllerSetup` 的完整车辆相机默认值：目标高度、距离范围、墙面间距、水平/垂直速度、俯仰限制、缩放率、旋转/缩放阻尼、碰撞层以及 rear-lock 和鼠标轴开关。用 `eve.PcgCarCameraSetup().configure(profile)` 原子复制配置，再调用 `apply(controller,camera,focus,initialYaw,initialPitch)` 绑定真实 `CameraController`、`Camera3D` 与稳定 `SceneNodeRef`。每帧将鼠标轴、滚轮、dt、目标移动状态与目标 yaw 传给 `update(controller,mouseX,mouseY,scroll,dt,targetIsMoving,targetYaw)`；控制器负责距离钳制、轨道相机和遮挡恢复。

通用 `CameraController` 同时公开 `getRadius()`、`setRadiusLimits(minimum,maximum)`、`getMinimumRadius()` 和 `getMaximumRadius()`。距离范围更新是结构化 Result；非法范围不会改变现有配置。

Profile 字段名为 `targetHeight`, `distance`, `offsetFromWall`, `maximumDistance`, `minimumDistance`, `horizontalSpeed`, `verticalSpeed`, `minimumPitch`, `maximumPitch`, `zoomRate`, `rotationDamping`, `zoomDamping`, `collisionLayers`, `lockToRearOfTarget`, `allowMouseHorizontal`, `allowMouseVertical`。

### Pcg PhotoMode Camera 权威租约

CameraController.setPhotoModeAuthority(true) 将已通过 setCamera 绑定的控制器注册为照片模式相机字段唯一所有者；传入 false 或销毁控制器时撤销。getPhotoModeAuthority、setCameraRoll、getCameraRoll 和 getPcgCullingDistance 提供状态。照片模式可直接应用 field of view、Pcg culling adjustment、physical aperture、focal length、roll 与 far clip；缺少绑定 Camera3D 时原子失败。

同一权威也接收 Pcg 的全部 20 个 PostFX 字段。BuiltIn、URP 与 HDRP 的模式、质量和模糊区间会完整保存在 `PcgPhotoModePostFxState`；共享曝光、自动曝光、物理镜头和景深参数会同步投影到绑定的 Camera3D，因此直接进入最终场景合成。URP Gaussian 区间或 HDRP 近远区间生成 EVEngine 的对称 focus range，kernel、最大半径和质量生成最大模糊像素。跨域计划后续失败时，这些保存值与实际 Camera3D 状态一起逆序恢复。
