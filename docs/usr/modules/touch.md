# 触摸模块

脚本入口 `eve.Touch()`，全部操作在主线程执行。坐标为窗口像素，Y 向下；不将鼠标自动转换为触摸。
原始触点 `getTouchCount()`、`getTouchX(index)`、`getTouchY(index)` 保留。
索引只在当前输入快照有效，越界抛异常；不要跨帧保存触点引用。

## 标准手势

每次平台事件泵完成后，在 `eve_update` 中调用一次 `updateGestures()`，再遍历
`getGestureCount()`。本次快照在下次 update 前有效。两帧间完整的按下/抬起也会被识别。

| `getGestureKind(i)` | 手势 | 行为 |
| --- | --- | --- |
| 0 | Tap | 位移未超过 12px，持续不超过 0.3s |
| 1 | DoubleTap | 两次 tap 抬起间隔不超过 0.35s，距离不超过 24px |
| 2 | LongTap | 持续 0.6s 且未移动超过 12px，仅触发一次 |
| 3 | Pan | 超过位移阈值后开始拖动 |
| 4 | Swipe | 0.5s 内净位移至少 60px，抬起时触发 |
| 5 | Zoom | 双指距离相对开始距离的比例 |
| 6 | Rotate | 双指方向累计旋转弧度，正值为屏幕顺时针 |
| 7 | Custom | 用户定义的组合完成 |

`getGesturePhase(i)`：0 Began、1 Changed、2 Ended、3 Cancelled、4 Completed。
Tap/DoubleTap/LongTap/Swipe/Custom 为离散 Completed 事件。双击会同时产生第二次 Tap
和 DoubleTap，第一次 Tap 不延迟；业务需要延迟单击时应自行协调。
长按后不再产生 tap/swipe/pan。Pan 与 Swipe 可以在同一次操作中出现。

`getGestureX/Y(i)` 为当前触点/双指中心；`getGestureDX/DY(i)` 是 pan 的本次位移，
Swipe 的总位移；`getGestureVelocityX/Y(i)` 是 px/s（pan 为事件间速度，swipe 为全程平均）。
`getGestureScale(i)` 为双指开始以来的总缩放，不能逐帧累乘；
`getGestureAngle(i)` 是累计弧度。`getGestureCustomName(i)` 返回自定义名称。

`configureGestures(slop, tapSeconds, doubleTapSeconds, longTapSeconds, swipeSeconds, swipeDistance)`
调整阈值；参数须正且有限，longTapSeconds 必须大于 tapSeconds。成功会取消当前识别，保留已排队事件；
非法配置抛异常且不修改状态。核心 C++ 返回 `[[nodiscard]] TouchAdmission` 强枚举。

多指加入后取消已有单指 pan，所有参与触点不再产生单指手势。取按下顺序的前两指；
其中一指释放后结束旧 pair 并以剩余两指重新建立比例/角度基准。重合触点等分开后才建立 pair。
焦点丢失、进入后台或 `cancelGestures()` 会取消当前手势与控件捕获，清除单击历史及自定义进度。

## 自定义组合

```squirrel
local touch = eve.Touch();
touch.defineGesture("tap then swipe", "ts", 1.0);
// 在 eve_update 中：
touch.updateGestures();
for (local i = 0; i < touch.getGestureCount(); ++i) {
    if (touch.getGestureKind(i) == 7)
        print(touch.getGestureCustomName(i) + "\n");
}
```

字符 t/d/l/s 分别是 Tap/DoubleTap/LongTap/Swipe；按标准离散完成事件顺序匹配，
相邻匹配间隔不得超过 maxGap，其他手势会重启匹配（派生 DoubleTap 在当前不期待 d 时忽略）。
支持 1..16 步、最多 64 个唯一命名组合，名称 1..128 UTF-8 字节。错误、重名、容量超限抛异常，
不改变已有定义。这里只识别组合序列，不进行任意自由笔画模板匹配。
`removeGesture(name)` 返回强状态的整数投影：0 Removed，1 NotFound。
C++ 使用 `GestureRecognizer::define/removeDefinition`，定义由识别器拥有，不保留调用方容器。

## 屏幕控件

```squirrel
touch.configureJoystick(24.0, 400.0, 192.0, 192.0, 0.15, false);
touch.configureButton(760.0, 440.0, 144.0, 112.0);
touch.enableControls(true);
// eve_update：
local axisX = touch.getJoystickX();
local axisY = touch.getJoystickY();
local moving = touch.isJoystickActive();
local held = touch.isButtonPressed();
local clicks = touch.takeButtonClicks(); // 消费一次；按下不等于点击
```

脚本模块拥有一个主摇杆和一个主按钮，默认禁用；C++ 可创建多个 `TouchJoystick` / `TouchButton`
值对象并自行路由、布局与绘制。矩形区域、固定/浮动中心、径向死区及死区外重映射均支持。
摇杆轴长度最多为 1。浮动中心取初始按下位置。控件捕获一根手指直到抬起或取消，滑出不丢失捕获；
按钮在区域外释放或被取消不计点击。其他手指可同时操作其他控件/场景。
重叠时摇杆先于按钮、控件先于手势；被控件捕获的样本不进入手势识别，原始触点仍可查询。
配置成功重置该控件，非法参数不修改状态；切换 enableControls 会取消现有操作。

## C++、时间与生命周期

`Gestures.h` 与 `Controls.h` 是不依赖 SDL/图形模块的值类型核心。`submit(ContactSample)`
接收 Down/Move/Up/Cancel、触点 ID、像素位置和注入的单调秒；`advance(seconds)` 驱动静止长按。
非法/倒退时间、重复 Down、未知 Move/Up、非有限/绝对值超过 1e9 的坐标均通过强枚举拒绝且不改变状态。
`drain()` 转移 owning 事件，一次消费；不执行脚本或回调、不持锁。线程不安全，限单 owner 线程。

SDL 适配器在输入时用 performance counter 采样输入时钟，`updateGestures()` 用同一时基驱动长按。
这是实时用户输入时间，暂停游戏模拟不会暂停长按；确定性回放直接向核心注入录制时间。
相同输入顺序产生相同事件顺序；浮点计算容差为 1e-6，不承诺跨平台位精确。
触点 ID 只在一次按压中有效；不保存外部指针，无 ECS/Link、持久化 schema 或异步回调。
销毁 owner 释放所有识别、定义和控件状态，重载后从空状态开始。

最多 16 个活动触点、256 个待消费事件；超限丢弃最旧事件并累计
`getDroppedGestureCount()` / `droppedEvents()`，业务应每帧消费。自定义注册在初始化执行，
输入热路径按有界序列比较，不做字符串键查询。不依赖可选渲染 provider；绘制由调用方负责。

运行示例：`make run/win32-debug GAME=examples/touch-gestures`。
测试：`test/unit/touch/touch_gestures.cpp`、`test/integration/touch-input/touch_gestures_runtime.cpp`。
