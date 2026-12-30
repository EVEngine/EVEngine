# 线程与异步模块

**脚本入口：** `eve.Thread()`

使用线程池执行原生安全任务，通过 Channel/Event 把结果送回主线程。

## 基本用法

```squirrel
local threads = eve.Thread();
local channel = threads.newChannel();
local pool = threads.newThreadPool(2);
pool.submitPush(channel, "done", 100);
```

## 对象关系与调用时机

`Thread` 创建 ThreadPool 与 Channel；Pool 返回 Task；Channel 是 worker 到主线程的字符串通道。脚本 VM 和绝大多数引擎对象只允许主线程访问。

## 目标导向指南

### 把耗时任务移出主线程

创建线程池和 Channel，用 `submitSleep` / `submitPush` / `submitPost` 提交受支持任务；主线程轮询 Channel 或 Event 获取结果。worker 不得访问 Squirrel VM、窗口或 GPU 对象。

### 等待关卡加载任务

需要观察状态时为每项任务保留 Task，轮询 `isDone()` / `hasFailed()`，显示进度。脚本提前释放 Task 或匿名 Channel 不会中止已提交工作；线程池会持有任务完成所需的原生状态。仅在退出或确定不会卡住界面时调用 `wait()` / `waitAll()`。

`newThreadPool(0)` 使用硬件并发度；显式线程数上限为 256。`waitAll()` 与 `stop()` 不能从同一个线程池的 worker 中调用，这类调用会立即抛出异常，避免自等待死锁。

脚本拥有 `newThreadPool`、`newChannel` 和三个 `submit*` 返回的对象。`getPool`、`getChannel` 返回 Thread 模块持有的借用对象。`postMain` 和 `submitPost` 要求宿主已初始化 PlatformEvent。延迟任务只能投递到提交时的事件队列代次，旧队列退役时任务进入失败状态，诊断可通过 `getError()` 读取。

## module-interface: thread

- 能力输入和输出：使用可选的 `IMainThreadPost` 投递端，提供已有 `IAsyncWorkExecutor`。普通计算与 Channel 不要求 PlatformEvent。
- 数据与 Link：Event 自己拥有消息队列。延迟任务持有投递代次标识与消息数据，执行时获取短期租约。队列退出先停止接收新消息，再等待已经接收的唤醒调用结束。
- 事件：已接收消息进入同一 Event 队列，SDL 唤醒在队列锁外执行。失效代次返回失败，不会把旧消息送到替换队列。
- 脚本：`eve.Thread()` 使用现有任务状态、拥有工厂和借用查找。所有 VM 操作保留在脚本线程。
- 工具协议：没有新增 MCP 或跨进程格式。

## 常见问题

- worker 调用 gfx/ui/Squirrel：这些对象不是线程安全的。
- worker 调用所属 Pool 的 `waitAll()` / `stop()`：会抛出异常；把关闭与汇合操作放在主线程。
- 主线程立即 `waitAll()`：异步退化成卡顿的同步。
- 忽略 `hasFailed()` / `getError()`：失败任务会悄悄丢结果。
- 并发任务使用相同 Event 名称：业务监听仍按队列消费；`asyncPost()` 的 Promise 按具体 Task 关联，不会因同名事件乱序而串线。

## 使用要点

- 模块对象和它创建的资源对象应保存在全局或实体状态中，不要在每帧重复创建。
- 带 `update(dt)` 的系统应在 `eve_update` 调用；绘制方法应在 `eve_render` 调用。

**源码：** [`src/modules/thread/`](../../../src/modules/thread/)
**相关测试：** 在 [`test/`](../../../test/) 中搜索 `thread`。

## 资源解码并发

ResourceManager 使用的 IAsyncWorkExecutor 拥有独立资源池，工作线程数为
`min(8, max(1, hardwareConcurrency))`，限制大型解码的并发内存及 CPU 争用。
普通 `getPool()` 和显式创建的池不受此限制。thread 销毁时先撤销执行器提供者，再等待
资源任务完成；任务不能在工作线程创建模块或操作图形/脚本状态。

## 文件与寻路的异步任务

在初始化阶段创建 `eve.Thread()`。文件与寻路模块通过同一个执行器提交工作。裁剪掉 Thread 或尚未创建它时，提交会返回失败的 Result。工作线程不访问脚本 VM。

```squirrel
local threads = eve.Thread();
local pf = eve.Map().newPathfinderSize(32, 32);
local submitted = pf.findPathAsync(0, 0, 20, 10);
asyncTaskResult(submitted).then(function(done) {
    if (!done.ok) {
        print(done.status.summary + "\n");
        return;
    }
    print("waypoints = " + done.value.getLength() + "\n");
});
```

在 async 函数中可用 `local done = await asyncTaskResult(submitted);`。该助手在主线程逐帧检查任务，提交失败和执行失败都保留完整 Result。脚本代际变化后旧等待会被拒绝，已提交的写入仍可完成。

也可以自行轮询。先检查 `submitted.ok`，再保存 `submitted.value`。任务提供以下方法。

- `getStatus()` 返回 `queued`、`running`、`ready`、`failed`、`cancelled` 或 `consumed`。
- `isDone()` 在离开排队和执行状态后为真。
- `cancel()` 返回 Result。仅排队时可成功取消，已开始执行的写入不能撤回。
- `takeResult()` 不阻塞，返回完成 Result。未完成时调用会失败，可以稍后重试。每个结果只能领取一次，交给 `asyncTaskResult` 后不要再手动领取。

释放任务句柄不会取消任务。异步完成的帧号随负载变化。确定性模拟应由权威端决定应用结果的 tick，记录输入版本及结果，回放时按记录应用。
