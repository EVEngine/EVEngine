# 跨平台磁盘到 GPU 资源流送设计

日期：2026-12-01。状态：第一阶段已实现跨平台 host-staged 基线；下述硬件直传及完整异步 GPU 阶段仍属设计，尚未完成设备验证。
源码基线：`516ca69600963f149a9f8a059f78a7abd9b70706`。

配套文档：《内存与显存优化方案》（独立 PR）。

## 1. 决策与范围

引擎提供统一的“使磁盘资源页在 GPU 上可用”的异步契约。上层不管理 CPU 像素和平台 I/O；底层根据实际能力选择存储直传、GPU 解压或有界 CPU 上传。跨平台指契约和结果一致，不承诺每个平台拥有相同物理数据路径。

首个生产对象是静态虚拟纹理页面，接入 Material 的虚拟纹理驻留路径。第一阶段不推广到网格、音频和所有 Resource；这些类型没有经过真实消费者验证，不能提前扩大公共抽象。动态图层合成保留其生产职责，但共用驻留、上传和发布机制。

明确区分三个维度，不能用一个 `direct=true` 混合表达：

- 传输：`HostStaged`、`NativeResourceIO`、`StorageToDeviceDMA`。
- 解压：`None`、`CPU`、`GPU`。GPU 块压缩纹理的采样解码与文件容器解压分开统计。
- 证据：`Unknown`、`CapabilityReported`、`Measured`。未知不填成零，也不推断 DMA 直通。

用户可请求自动选择或要求某种能力。严格要求无法满足时返回 `Unsupported`；自动模式选择已支持路径并记录原因。原生资源 I/O 不自动等于绕过系统内存，GPU 解压也不等于磁盘直传。

## 2. 已有实现与缺口

- [VirtualTextureBlend](../../src/modules/graphics/VirtualTextureBlend.cpp) 在 `addLayer` 复制源 ImageData，按需 CPU 合成 RGBA8 页并保留页缓存。
- [VirtualTextureStreaming](../../src/modules/graphics/VirtualTextureStreaming.cpp) 已有反馈、驻留槽位、页面淘汰与发布事务；初始化复制 published/working 两套 CPU atlas 和页表。
- [GraphicsTexture](../../src/modules/graphics/vulkan/GraphicsTexture.cpp) 普通上传构造完整像素或 mip vector，再写 staging；区域上传也会打包区域数据。
- [GraphicsResourceUpdates](../../src/modules/graphics/vulkan/GraphicsResourceUpdates.cpp) 的文件纹理请求进入整图解码，不是磁盘分页。

这些是源码观察，不是运行时占用测量。现有页缓存不能直接被称为磁盘到 GPU 流送。

## 3. 平台能力与承诺

### 3.1 所有目标平台的基线路径

平台异步文件读取 → 有界页面缓冲 → 可选 CPU 容器解压 → Vulkan 上传 → 物理页池。资源格式选择设备支持的 BC、ASTC、ETC 或未压缩变体；具体格式须查询，不能按操作系统猜测。GPU 不支持压缩格式时使用已烘焙的兼容变体，不能在帧内临时解码整个资产。

基线不依赖稀疏纹理，采用 atlas + 页表，适用于不支持 sparse residency 的设备。硬件稀疏驻留是后续可选实现，须验证 page granularity、mip tail、绑定与同步；不能假设离线 tile 尺寸等于硬件 sparse page。

### 3.2 Vulkan GPU 解压

`VK_EXT_memory_decompression` 提供内存到内存解压，不提供文件系统 I/O。检查扩展、feature、算法、大小及对齐限制后才启用。无扩展时，可评估独立 compute 实现，但须完成算法许可、格式一致性和吞吐验证，不能视为已有能力。

GPU 解压输出优先仍是 BC/ASTC 等可采样块，而非展开成 RGBA8。文件压缩减少磁盘和传输字节，块压缩减少驻留显存；两者分别记录。

### 3.3 平台专用加速

- Windows DirectStorage：向主机内存读取可独立于 D3D12 GPU 目标。GPU 目标要求 D3D12 资源；接入 Vulkan 的候选方式是辅助 D3D12 设备、共享 buffer 和共享 fence，再复制到 Vulkan 页池。属于互操作提案，不是已验证支持。
- Linux NVIDIA GPUDirect Storage：可能实现存储到 GPU 的 DMA，取决于驱动、GPU、文件系统、对齐与 PCIe 拓扑。还须验证 cuFile 目标与 Vulkan 分配的互操作；仅安装库不能宣称可用。
- Apple Metal I/O：可将文件载入 Metal 资源。通过 Vulkan/MoltenVK 使用时，必须另行验证原生资源访问、同步与对象生命周期，不认为 Vulkan 自动暴露 Metal I/O。统一内存设备不套用独立显存的复制计数模型。
- AMD、Intel 及其他设备：只报告实际探测和验证结果。没有经过验证的原生直传提供者时使用基线，不能由厂商品牌推断支持或不支持。

这些实现可作为平台适配；不得成为 graphics 或文件格式的强制依赖。原生路径是否有收益需同时比较峰值内存、CPU 成本和帧时间，不仅比较吞吐。

## 4. 模块归属与连接机制

在现有 host 内组织代码，不新增顶层 `gpu_storage` 通用模块：

- asset 的导入/烘焙路径拥有离线页包生产、内容身份和变体选择元数据。
- filesystem 拥有文件访问、范围读取和文件句柄生命周期，不理解纹理页表或 Vulkan。
- graphics 拥有纹理页需求、物理槽位、上传、采样可见性和 GPU 退休队列；流送实现放在 graphics 自身目录，具体 Vulkan 对象留在后端。
- graphics 消费侧定义窄的页面源契约；文件页面源和动态合成页面源在组合边界注入。若现有层级不允许提供方 include 消费者，则适配器放在允许依赖双方的宿主卫星，禁止向上 include。
- 共用 `Result`、身份、generation、任务机制；不把纹理语义搬进 common，也不新增 provider 注册框架。

四轴判据：一次会话绑定一个页面源和一个上传后端（基数明确）；每帧大量请求（高频）；调用目标已知；发布必须原子。由此采用初始化注入的类型化接口、批量请求和提交事务，而不是每页 capability 查询或事件广播。capability 只在组合/重建边界解析；其裸 observer 不提供异步租约，组合 owner 必须保证适配器活到任务退休。

实施时在源码、Doxygen、测试中补齐 `module-interface` 六面，不恢复已退役的 JSON catalogue：

1. 能力出：页面源与上传后端的类型化契约和缺席行为。
2. 能力入：文件范围读取、执行器、GPU 设备；平台加速可选。
3. 数据：强类型纹理、请求、页面和设备代际句柄；没有新增 ECS 实体根。
4. 事件：阶段完成与错误记录，在 owner 线程有序派发；不进入玩法事件日志。
5. 脚本：初期沿用材质配置入口；不向脚本暴露平台资源或磁盘地址。
6. 工具：devtools 可读取统计快照，工具 family 由 provider 自己声明；不开放无约束内存地址操作。

## 5. 离线页包协议

拟定 schema id `eve.texture-page-package`，初始版本 1。以下是待实现协议，不是已有格式。

包头包含 magic、schema/version、端序、头/索引长度、内容 ID、构建配置 hash、原始尺寸、色彩空间、属性语义、页尺寸、边框、mip 数和格式变体目录。v1 使用固定小端编码，不能直接写入 C++ struct 布局。

页索引以 `(contentId, variant, attribute, mip, x, y, layer)` 唯一寻址，记录 64 位文件偏移、压缩/解压长度、codec、块格式、对齐、校验和。mip 尺寸向上处理块边界，记录有效区域和 padding。页边框必须由相邻虚拟 texel 生成；法线 mip 重新归一化，颜色 mip 在正确色彩空间生成。

较低 mip 打包为小且有界的常驻集合。文件容器按页或有上限的页簇独立压缩，不能为读一页解压整个档案。索引也有长度上限；超大资产按索引块分页，不能让“仅保留索引”成为新的无界内存来源。

所有 offset+length 检查溢出和文件边界，限制解压输出大小并验证校验和。未知主版本拒绝；已知版本的可选 TLV 字段按长度跳过，未知 required feature 拒绝。未来版本由离线迁移器重烘焙，运行时不就地修改包。输出先写临时文件并完整校验后原子发布；失败保留旧包。

资源恢复保存内容 ID、变体策略和预算，不保存物理页槽、GPU 地址或进程句柄；重新打开包后重建驻留。热重载新包拥有新 generation，旧任务不能向新会话发布。

## 6. 请求接口与状态机

以下名字为设计角色，正式 API 在生产接入时确定，不能宣称已存在：

- `prepareStream`：验证包、能力、低 mip 和预算，异步返回 opaque preparation token；成功后安装会话。成本为索引和常驻集合大小，按会话摊销。
- `requestPages`：提交有界 typed page key 批次，返回 `Result<RequestHandle>`；批次复制/排序成本明确，不隐式同步读取。
- `queryRequest`：便宜的 owning 状态快照，不触发 I/O。
- `cancelRequest`：返回结构化取消结果；取消表示停止发布，不保证已提交硬件立刻停止。
- owner 内部 `publishReady`：验证 generation 和完成点后提交页表变更；公开接口不提供绕过事务的廉价写入入口。

所有可失败、产出身份或转移责任的返回值 `[[nodiscard]]`，使用现有 `Result` 和强状态枚举。跨帧用 generation handle，不保存临时 span/ImageData 指针。正式公共声明需 Doxygen 的 ownership/lifetime/thread/reentrancy/失败和 `@cost`。

```text
Requested → Admitted → Reading → Decoding（可选）→ Uploading
          → ReadyToPublish → Resident → Retiring → Free
任一未发布阶段 → Failed / Cancelled → Retiring → Free
```

`Admitted` 前为该请求同时预留 host、device scratch、目标页和退休余量，预算不足则排队或返回 Pending/预算诊断，不能先读取再等待无界上传队列。重复页面合并，但各请求的取消和引用责任独立。

CPU 完成队列只交付 owning payload 和代际标识；渲染 owner 执行 GPU 提交和页表发布。异步线程不得调用脚本，不在锁内执行未知回调。取消与完成竞争只能产生一个终态。

## 7. 页表发布和安全淘汰

物理页内容由 graphics residency owner 唯一写入。CPU 保存紧凑的映射、LRU/优先级和请求状态；GPU 页表是已发布映射的派生视图，不是第二可变权威。

1. 分配未被任何在途帧引用的槽位；写入完整页及边框。
2. 等待/串接上传与解压完成点，建立正确的可见性和 image layout。
3. 将新映射写入安全页表版本；新帧只能取得完整版本。
4. 旧映射失效后，等待所有使用旧版本的帧退休，再复用旧物理槽位。

同一物理 atlas 中，只更新未被读者引用的槽位；仅双缓冲页表不能保护被提前覆盖的像素。槽位紧张时延后请求或使用常驻低 mip，不能为了命中率覆盖在途页。

事务失败时新槽不发布，旧映射保持有效。CPU 不需要为回滚保存两份完整 atlas：保留映射变更 journal 和尚未发布的页 payload 即可。GPU 资源按 fence/timeline 退休，不能靠固定“等两帧”推断安全。

## 8. 生命周期与异常

- 材质先销毁：撤销会话需求、使 handle 失效，停止发布；后台任务与 GPU 退休记录持有必要资源，完成后回收。
- 页面源先关闭：拒绝新读取；已提交请求保留文件/包租约直到完成，或进入取消终态。GPU 已驻留页可活到会话解除。
- GPU 设备先销毁/丢失：增加 device generation，停止提交和发布；由后端按设备丢失规则释放，不无限等待永远不会 signal 的 fence。恢复后重建常驻低 mip 和映射。
- 平台 provider 卸载：先停止 admission，再排空/退休任务，再销毁适配器；不可留 capability 裸指针给 worker。
- 热重载：先准备新包和低 mip，再在边界切换 generation；失败仍用旧会话。旧完成事件仅负责退休。

离线页内容和校验必须确定；异步抵达时间不确定。视觉契约为最终正确、缺页期间使用明确低 mip。固定时间点截图测试必须预热至指定驻留集合。注入 frame index/调度时钟，不以 wall clock 影响玩法；本系统无 RNG，无新增 ECS System。

## 9. 预算与观测

分别限制索引、CPU 压缩页、CPU 解压输出、upload staging、GPU 解压 scratch、GPU 物理页池、页表和退休资源。预算准入按字节而非页数；不同格式页大小不同。分配器实际块开销与驱动 usage 单列，不能重复相加。

例：128×128 的 RGBA8 页不计边框为 64 KiB，256 个在途页已达 16 MiB；加入边框、双属性和解压输出后必须重新计算。示例不是默认预算。

遥测包括 selected backend、transport、decode、选择原因、直传证据等级、各阶段 current/peak bytes、read/upload bytes、缺页率、淘汰率、等待时长、帧时间、取消和校验失败。报告无法观测的驱动内部缓冲为 unknown；不能宣称“零拷贝”。

## 10. 实施步骤和验收

1. 完成配套文档的内存账本和固定场景基线。
2. 实现页包 cooker/验证器、文件页面源和基线上传，接入真实材质；在同一 PR 完整更新该接口的所有实现与消费者。
3. 将静态路径移出 ImageData 整图缓存，去掉 CPU atlas 像素镜像，沿用唯一驻留/事务实现；动态图层只保留必要合成输入。
4. 在设备支持时增加 GPU 解压，再分别评估原生 I/O。每条新增路径运行同一契约测试，不用专用后端替代基线覆盖。

测试必须覆盖：损坏包、越界/溢出、未知版本、缺页、预算耗尽、读取失败、解压失败、上传失败、取消竞争、两种销毁顺序、热重载旧完成、设备丢失、页表发布失败和在途页不能复用。对比压缩页、边框和 mip 采样结果；在 validation layer 下验证队列同步。

跨平台矩阵至少 Windows Vulkan、Linux Vulkan、macOS 的实际引擎后端；移动/WebGPU 若纳入支持范围，单列后端适配与验证，不推定 Vulkan 路径可直接复用。provider present/absent 都测试，软件 Vulkan只验证功能，不作为显存/直传性能证据。

裁剪分别记录 L1 配置编译、L2 链接符号、L3 无专用 provider 启动运行、L4 观测到基线且页面正确；没有对应构建证据前均为未验证。新增模块声明仅进入所属 manifest 片段，hot_path 在源码契约中登记；保持公共头无平台依赖。

实现交付运行 `make check`，Windows 按仓库要求验证相关链接配置和有针对性的 domain 测试，全量用例留给 CI。正式收益报告须给出硬件、驱动、冷/热缓存、预算和原始采样数据。当前文档不声称这些验证已完成。

## 11. 参考资料

以下官方资料核对于 2026-12-01；接口存在不代表当前机器支持。

- [Vulkan 内存解压扩展](https://docs.vulkan.org/refpages/latest/refpages/source/VK_EXT_memory_decompression.html)
- [Vulkan 外部内存与同步](https://docs.vulkan.org/guide/latest/extensions/external.html)
- [DirectStorage 队列设备约束](https://learn.microsoft.com/en-us/windows/win32/dstorage/dstorage/ns-dstorage-dstorage_queue_desc)
- [DirectStorage 中间缓冲说明](https://github.com/microsoft/DirectStorage/blob/main/Docs/DeveloperGuidance.md)
- [GPUDirect Storage](https://docs.nvidia.com/gpudirect-storage/overview-guide/)
- [Metal 资源 I/O](https://developer.apple.com/documentation/metal/resource-loading)
- [RTX IO 的 Vulkan 平台范围及 staging](https://developer.nvidia.com/rtx-io)

规范依据：本目录的《重构代码质量与系统完整性规范》《领域短根继承与跨域组合架构》《Result检查与不得丢弃返回值规范》《模块接口契约与机制选型规范》《模块边界审查清单》及《2026-08-26-architecture-consolidation-checklist》。本提案无规则例外。


## 12. 第一阶段实现边界

实现入口见 [磁盘纹理页面使用说明](../usr/modules/graphics/disk-texture-pages.md)。当前交付包括有界包格式与 cooker、VFS 索引验证及逐页校验、异步磁盘批次、显式 mip0 页面需求、固定容量与备用槽、双 GPU 页表的事务发布，以及材质销毁后的安全 GPU 资源回收。静态路径不保留完整 CPU atlas 镜像；初始化仍有临时完整 atlas 上传缓冲，不能将稳态计数解释为启动峰值。

当前传输为 HostStaged，解码为预烘焙 RGBA8，无硬件直接磁盘 DMA 或 GPU 解压。GPU 区域上传使用已有同步完成机制，因此存在提交等待，尚不是设计第 5 节的异步 GPU token 队列。页面需求由调用者显式提供，未实现自动可见性反馈。完整逐阶段峰值遥测、原生加速后端实际探测、压缩块格式和 GPU 解压、自动反馈及平台性能对比仍待后续阶段；不得将本阶段描述为整个方案已经完成。
