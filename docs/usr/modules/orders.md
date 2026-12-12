# 通用命令队列模块

**脚本入口：** `eve.Orders()`

Orders 提供不绑定具体实体类型的确定性优先级队列。一个队列同时最多有一个 active
命令，其余命令按优先级降序、同优先级按插入顺序调度；完成、失败、取消、抢占和超时
都会留下可查询事件。完整组合示例见 `examples/commandery-rts`。

## 创建和执行队列

```squirrel
local result = eve.Orders().newQueueOwned();
if (!result.ok) throw result.status.summary;
local queue = result.value;
local idResult = queue.append("move", 10, 5.0);
if (!idResult.ok) throw idResult.status.summary;
local order = queue.current();
order.getPayload().setNumber("x", 12.0);
order.getPayload().setNumber("y", 8.0);

queue.update(dt);
if (arrived) queue.complete(idResult.value);
```

`append` 添加普通命令；`replace` 取消所有未结束命令并立即开始新命令；`interrupt`
只在优先级允许时抢占 active 命令。所有 Result 都必须检查，负数/非有限 `dt`、空 kind
和非法状态迁移不会静默成功。

## 绑定与行为说明

| 对象 | API | 说明 |
|---|---|---|
| `Orders` | `getName()` / `newQueueOwned()` | 查询模块名或创建模块拥有的队列 Result。 |
| 拥有型队列 | `ownership()` / `handle()` / `isStale()` / `release()` | 查询所有权、句柄和失效状态，或提前释放。 |
| 队列 | `append()` / `replace()` / `interrupt()` | 创建命令并返回稳定 ID。 |
| 队列 | `complete()` / `fail()` / `cancel()` | 终结命令；失败/取消可附带 reason。 |
| 队列 | `update(dt)` / `clear()` | 推进超时或完全重置队列和计数器。 |
| 队列 | `current()` / `find(id)` | 返回按当前内容代次解析的命令视图。按 ID 的查询和视图再次解析均随保留命令数线性增长。 |
| 队列 | `queuedCount()` / `orderCount()` / `orderAt(i)` | 查询排队数量或按创建顺序枚举所有命令。 |
| 队列 | `eventCount()` / `eventAt(i)` / `clearEvents()` | 消费确定性生命周期事件。 |
| 队列 | `snapshot()` / `restore(json)` | 返回 Result 快照或事务性恢复；失败保持原状态。 |
| `Order` | `getId()` / `getKind()` / `getState()` | 命令身份、类型及 queued/active/completed/failed/cancelled 状态。 |
| `Order` | `getPriority()` / `getTimeout()` / `getElapsed()` | 调度和超时信息。 |
| `Order` | `getPayload()` | 返回可编辑的 Payload 视图。写入仍更新队列内的实际命令。 |
| Payload | `setString()` / `setNumber()` / `setBool()` / `setNull()` | 写入 JSON 兼容值。 |
| Payload | `setJson()` / `getJson()` / `toJson()` | 解析字段 JSON、读取字段或确定性序列化。 |
| Payload | `has()` / `erase()` / `clear()` | 测试、删除或清空字段。 |
| Event | `getSequence()` / `getSequenceText()` / `getOrderId()` / `getKind()` | 事件顺序与关联命令。 |
| Event | `getFrom()` / `getTo()` / `getReason()` | 状态迁移和原因。 |

## 生命周期与确定性

- 队列是模块拥有的 generation-qualified 对象；模块重载或 `release()` 后 stale。
- 脚本的 `Order` 和 Payload 可跨普通追加及状态迁移持有。成功恢复、清空及队列释放后，
  旧视图的 `isStale()` 返回 true，即使命令 ID 后来重新使用。失败恢复保持旧视图可用。
  Result 型旧视图写入返回 StaleHandle；旧的无返回值写入会抛出脚本异常。
- 脚本 Event 是查询时复制的只读快照，可跨清空、恢复和队列释放读取。
  序号超出脚本有符号整数范围时，用 `getSequenceText()` 获取完整十进制表示。
- 原生引用仍由队列拥有，按头文件声明的借用期限使用。新命令或状态迁移所需的 ID/事件序号
  不能完整保留时整次请求失败。恢复允许保留部分历史，但这些事件须与当前命令身份和状态一致。
- `update(dt)` 只使用注入的模拟时间；确定性回放需保持相同输入顺序和 `dt`。
- 快照包含 schema/version、队列成员、历史、事件和计数器；只恢复 `snapshot()` 产物。
