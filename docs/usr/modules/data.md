# 数据模块

**脚本入口：** `eve.DataModule()`

管理 ByteData/DataView、压缩、哈希以及 JSON/XML 文档。

## 基本用法

```squirrel
local data = eve.DataModule();
local bytes = data.newByteData(256);
local json = data.newJsonDocument();
```

## 对象关系与调用时机

`ByteData` 拥有字节；`DataView` 引用其中一段；`JsonDocument` / `XmlDocument` 表示解析树。DataModule 负责创建和编解码，文件读写仍由 Filesystem 完成。

## 目标导向指南

### 解析和保存 JSON

用 `decodeJson(text)` 得到文档，修改后调用 `encodeJson(doc, true)` 输出易读文本；网络传输可用非 pretty 格式减小体积。脚本编解码失败会抛出带诊断信息的异常，原生 API 通过 Result 返回拥有型文档、文本或字节以及类型化失败。

### 管理二进制缓冲区

`newByteData(size)` 创建拥有内存的缓冲区；`newDataView(data, offset, size)` 只引用一段范围。脚本 View 保留其来源，直到自己被释放。原生 View 借用底层 Data，调用者负责保证源存活并同步并发访问。

## 常见问题

- 信任网络 JSON 字段：解析成功后仍需做 schema/范围校验。
- pretty JSON 用于网络包：会无谓增加体积。

## 模块接口

原生接口同步读取调用者借用的数据，JSON/XML 输入和输出各自独立拥有存储。编解码时分配与输入或输出规模成比例的存储。脚本在当前 VM 释放新建和解码的文档、缓冲区与视图；视图保留其来源。模块既不注册能力、事件、ECS 组件或 Link，也不发布工具协议。

## 使用要点

- 模块对象和它创建的资源对象应保存在全局或实体状态中，不要在每帧重复创建。
- 带 `update(dt)` 的系统应在 `eve_update` 调用；绘制方法应在 `eve_render` 调用。

**源码：** [`src/modules/data/`](../../../src/modules/data/)
**相关测试：** 在 [`test/`](../../../test/) 中搜索 `data`。

### 异步 JSON

在异步函数中使用 `local text = await asyncTaskResult(eve.DataModule().encodeJsonAsync({ level = 2 }));`。先检查 `text.ok`，再用 `local row = await asyncTaskResult(eve.DataModule().decodeJsonAsync(text.value));` 还原脚本值。

异步接口接受 JSON 可表示的脚本值。编码在提交时复制输入，解码在领取时把结果转换为脚本表、数组或标量。这两次遍历各自在主线程执行，JSON 解析和序列化在工作线程执行。循环引用或解析错误通过检查结果报告。
