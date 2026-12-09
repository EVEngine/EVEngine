# 引擎内存与显存优化方案：四项问题的实施与验收

日期：2026-12-01。状态：源码审计后的实施设计，尚无运行时收益实测。
源码基线：`516ca69600963f149a9f8a059f78a7abd9b70706`。

配套设计：《跨平台磁盘到 GPU 资源流送》（独立交付文档 `2026-12-01-disk-to-gpu-streaming-design.md`）。

## 0. 结论和证据边界

当前存在值得优化的资源驻留与复制路径，但不能仅凭源码断言整体内存超标或存在泄漏。检查时本工作树没有 build 产物，也没有运行中的 eve；本文数值是格式推算。所有收益目标都须在相同场景、画质、分辨率、构建配置和硬件上验证。

四项工作分别为：1 渲染目标按需分配；2 CPU 解码缓存与 GPU 驻留分离；3 有界上传及复制峰值优化；4 内存账本和预算观测。实施顺序为 4 → 1 → 2/3 的基础治理 → 磁盘虚拟纹理 → 平台加速，编号保持原讨论对应关系。

## 1. G-buffer 和其他渲染目标

### 1.1 当前成本

[GraphicsPipeline::createGBufferResources](../../src/modules/graphics/vulkan/GraphicsPipeline.cpp) 每个槽位创建：normal、depthColor、albedo、pbrParams 各 RGBA8（合计 16 B/px）；emissive RGBA16F（8 B/px）；visID RG32UI（8 B/px）；visBary RG16F（4 B/px）；depth D32F（4 B/px）。[GraphicsInternal](../../src/modules/graphics/vulkan/GraphicsInternal.h) 当前 colorFmt 为 RGBA8。[Graphics.h](../../src/modules/graphics/vulkan/Graphics.h) 的 `kAsyncResourceCopies=2`。

因此理论有效数据为 `width × height × 40 × 2` 字节：1920×1080 约 158.2 MiB，2560×1440 为 281.25 MiB，3840×2160 约 632.8 MiB。此值不含 image allocation 对齐、VMA 块预留、其他目标、驱动压缩及隐式资源，不能直接对应任务管理器显存。

创建入口包含 3D、GPU-driven 和部分可见性/2D 路径；不能声称每个空场景都会分配这一组。改动前记录每个入口实际启用的目标和使用 pass。

### 1.2 优化动作

第一步由本帧渲染计划推导 attachment usage，而非每个开关各建一套缓存。visID/visBary 仅在确有消费者时分配。关闭相应路径时，从新计划移除并延迟退休旧目标。若一组双份 vis 目标可完全去除，理论节省为 `width × height × 12 × 2`：1080p 47.5 MiB、1440p 84.4 MiB、4K 189.8 MiB；这不是所有场景的承诺。

第二步评估 emissive 按需创建。必须同时改 pipeline attachment signature、shader 输出、FrameGraph 输入和默认黑色采样绑定。无 emissive 材质场景可不保留全尺寸目标；动态出现材质时先完成资源准备再切换，不能让 shader 读取空 attachment。4K 双份理论上限约 126.6 MiB，实际以是否有消费者为准。

第三步审计 UI、sceneColor、decal、shadow、后处理目标的存活区间。未启用特效不创建目标；短期复用池设字节上限和 trim 时点；窗口调整按代际退休，不积累全部历史尺寸。跨 pass 的瞬态 alias 只在生命期不重叠且格式/usage/对齐/同步满足时启用；检查 VKBuilder/FrameGraph 现有能力，依赖修改必须进入其拥有仓库。

第四步才考虑格式压缩或降低内部渲染分辨率。normal 编码、depthColor 通道语义、PBR 精度和 HDR emissive 范围都先检查 shader 契约；不能仅按名称把 RGBA 改 R。降低宽高到 75% 理论像素成本为 56.25%，但属于画质策略，不能混入同画质内存收益。双异步副本承担并发安全，不能直接改成单份。

### 1.3 验收

- 采集 forward/deferred、GPU-driven on/off、无/有 emissive、2D visibility、编辑器多视口场景的目标清单。
- 实测逻辑 bytes 与 allocation bytes 的变化分别报告；无消费者时对应目标分配数为零。
- 特效开关、resize、重复切场景后资源数量和退休队列回到稳定区间。
- 用引擎 MCP 截图进行同画质比较，检查 HDR、透明、法线、深度、阴影及降分辨率路径；禁止用 Xvfb framebuffer 作视觉证据。
- validation layer 短测确保无在途销毁、错误 layout 或 attachment mismatch。帧时间不得因频繁创建/销毁明显恶化。

## 2. CPU 像素缓存和 GPU 驻留分离

### 2.1 当前事实

[GraphicsFileTextures](../../src/modules/graphics/GraphicsFileTextures.cpp) 等待 ResourceManager 的 ImageData 并上传，完成后只清延迟像素标记；没有在该上传路径卸载 CPU 缓存。[ResourceManager](../../src/engine/common/Resource.cpp) 提供显式 unload/clear 和 pin，所审查实现未提供字节预算驱动的自动淘汰。

4096×4096 RGBA8 基础像素为 64 MiB；完整 mip 链约 85.3 MiB。CPU 基础图与 GPU mip 同时保留时约 149.3 MiB 有效数据，尚未计上传临时数据。文件压缩大小不能用于估算解码占用。缓存存在并不等于泄漏，显式 unload 的正确性也不能证明所有生命周期都调用了它。

### 2.2 所有权与回收策略

ResourceManager 保持 CPU 资源唯一 owner；graphics 保持 GPU 资源唯一 owner。纹理身份、源 URI/内容 ID 和轻量重载元数据可以保留，不要求像素常驻。新增按用途声明的策略：仅上传使用、显式 CPU 可读、编辑保留；不要为每个调用点增加含义不同的 keepPixels 布尔值。

回收条件同时满足：上传已不再借用 CPU 数据、没有 CPU pin/读取租约、没有未保存编辑内容、资源可由源包重建。提交任务在使用期间持有受控租约；缓存卸载只移除缓存责任，不能使合法使用者悬空。现有 get/waitFor 返回借用且约定可跨到 unload，故自动淘汰前必须逐一迁移消费者为作用域借用或 pin；不能直接给现有缓存加后台 LRU。

按实际 decoded bytes 维护预算，优先淘汰无 pin、无编辑脏数据且可重建的冷条目。pin 占用超预算时报告 pressure 和 pinnedBytes，延缓新任务；禁止强制销毁活引用。共享纹理仍按内容/采样语义正确去重，不能因回收像素而产生重复 GPU 纹理。

热重载用“新版本准备成功 → 原子替换 → 旧数据退休”；读取失败保留旧纹理。缓存 key 带内容版本/解码选项，防止同一路径不同颜色空间或格式错误合并。场景卸载按所属租约撤销需求，不对全局缓存无条件 clear，避免破坏其他场景、音频或编辑器。

### 2.3 磁盘虚拟纹理的结构性改善

静态大图按配套设计加载烘焙页面，绕过完整 ImageData 的生产和长期缓存。现有 VirtualTextureBlend 的完整源层复制，以及 VirtualTextureStreaming 的 published/working CPU atlas，不属于磁盘流送的必要状态。

静态路径改为文件页面源；动态图层保留合成输入，但进入同一驻留器。CPU atlas 镜像替换为紧凑映射/journal 和有限页面 payload；GPU 上传完成后释放 payload。需要 CPU 读回或编辑时走明确的昂贵请求，不让所有运行时纹理为编辑能力付出像素副本成本。

### 2.4 验收

纹理稳定显示且无 CPU 读者时，upload-only 的 decoded bytes 能回收；保留 pin 的 CPU 图保持有效。测试共享引用、音频等其他资源仍活跃时的场景卸载、reload、取消、失败和两种销毁顺序。重复加载卸载相同资产后不持续增长；唯一资产遍历时缓存保持预算约束。

最终报告分开给出 CPU decoded、CPU pinned、GPU resident、元数据和分配器保留量。OS 工作集未立即下降不单独判失败，须结合 live bytes 与 allocator reserve 判断。

## 3. 上传路径与瞬时峰值

### 3.1 当前复制链

[GraphicsTexture](../../src/modules/graphics/vulkan/GraphicsTexture.cpp) 的 `newTexture` 构造 mip vector（无 mip 也复制输入），再由 `uploadTextureForAllShaderStages` 写入 host-visible staging。原始 ImageData 同期存在，上传结束释放 staging，因此重点是峰值和分配抖动。

一张 4K RGBA8 图在有完整 CPU mip 链时可能同时存在 64 MiB 原像素、约 85.3 MiB vector、约 85.3 MiB staging，约 234.7 MiB host-side 有效数据；这是生命周期重叠模型，不是物理 RAM 实测。GPU 目标另计，UMA 上不可机械相加。

文件纹理准备目前先等待全部 pending 项，再逐项上传；大量并行解码可能先堆积 CPU 数据。仅复用 staging 不能解决整批解码结果无界驻留。

### 3.2 优化动作

1. 在解码前按预计输出和上传预算 admission，读取、解码、上传共享端到端背压；不能各自独立放行一整批。
2. 构建有上限的 staging ring/slab，记录区间对应完成点；GPU 未读取完成前禁止复用。大于单批上限的资源分 mip/region 上传或返回明确错误，不能临时无限扩池。
3. 允许解码器直接写已授予的 owning 上传区间，或将已有页 payload move 给上传器，消除中间 vector。解码器不支持目标 stride/格式时保留必要转换并计入预算，不伪称零拷贝。
4. 优先离线生成 mip 和压缩页。运行时 GPU 生成 mip 需要设备支持、正确色彩/法线处理及队列同步，收益和额外 GPU scratch 分开测。
5. 区域批次避免重复 pack，保留 offset/stride 元数据；满足 Vulkan buffer-image copy 对齐后直接引用相应 staging 区间。
6. 将同步即时上传逐步纳入有完成 token 的批处理；只有上传完成才发布 descriptor/页表。队列选择依据设备和测量，独立 transfer queue 不是无条件收益。

DirectStorage、GPU 解压和存储 DMA 都是可选后续优化。GPU 解压将部分 CPU 输出成本转移至 GPU scratch；原生 I/O 也可能有隐藏缓冲。不能只报告 CPU 节省而忽略显存峰值增加。

### 3.3 验收

用单张大纹理和突发多纹理两类负载，记录逐阶段 current/peak bytes、CPU 解码时间、I/O/上传吞吐和帧时间 p50/p95/p99。验证上传速度慢于解码、磁盘抖动、取消、内存不足、窗口销毁和 device lost 时队列仍有界。

在没有新增数据时池容量应稳定；高水位后是否保留由明确池策略决定。证明峰值受预算和已声明的固定开销约束，而非随请求总数增长；预算不足有可观测等待，不死锁。新老路径比较保持同内容、同格式、同 mip，避免把画质差异当作复制优化收益。

## 4. 内存账本、设备预算和诊断

### 4.1 统计口径

当前 Vulkan 后端已有 VMA allocator 创建，但本次 `src` 搜索未发现 `vmaGetHeapBudgets` 或 `vmaCalculateStatistics` 使用。新增统计复用实际资源 owner 的创建/退休事件，不建立另一套拥有资源的注册表。

至少分四层，不相加成一个误导的 total：

- 逻辑 live bytes：CPU 像素、页缓存、网格/音频及各类 GPU 资源的有效数据估计。
- allocator：host 池容量、VMA allocationBytes 与 blockBytes、碎片/空闲量；差值不是泄漏证据。
- driver/device：每 heap usage/budget、资源是否 device-local/host-visible；交换链和其他非 VMA 资源单独解释。
- OS/process：私有提交、工作集以及可获得的进程专用/共享 GPU 用量。不同平台不可直接一一对照；不可获得的字段为 unavailable。

VMA 使用预算扩展时须检查设备支持、扩展启用和 allocator flag；没有扩展的估计数据注明来源与置信度。GPU heap budget 是动态值，不能只取显卡标称容量。UMA 对 host/device 共用物理内存，必须识别重叠，不能把两侧总和当作物理使用量。

### 4.2 记录结构和开销

每个资源记录稳定调试 ID、owner、类别、尺寸/格式/mip、逻辑字节、allocation 标识、创建 generation、最后使用和退休状态。名称是可选诊断元数据，热路径不做字符串键查找；按类型化 ID 更新计数。

cheap snapshot 读取聚合计数；逐资源排行和完整 VMA 统计作为显式昂贵采集返回 token，按采样窗口摊销。完整扫描不能每帧自动运行。导出采用 schema id `eve.memory-snapshot`、version 1、单位 bytes、采样时间范围、backend/device/build/场景信息；未知可选字段忽略，未知主版本拒绝，导出不改变运行时资源。

记录 top-N 和峰值发生阶段：解码、上传、resize、reload、场景切换、截图/readback。截图本身也可能分配读回内存，测量窗口要注明是否包含它。

### 4.3 预算策略

分别配置 CPU 解码缓存、上传池、GPU 纹理页池、瞬态目标池和退休余量。准入前预留本任务最坏阶段重叠需求；完成后转移 reservation 而不是重复计费。遇到设备预算下降先停止预取、淘汰无 pin 冷资源、提高细节 mip 偏移；画质降级必须可观察，不能悄悄改变对比条件。

应用预算不等于强制驱动承诺。保留交换链、驱动和其他资源的余量；无法满足常驻最小集合时返回错误或明确低规格配置，不继续冒险分配。迟滞防止阈值附近反复加载卸载。

### 4.4 基准流程和通过条件

1. 固定 Release/Debug、模块配置、分辨率、MSAA、GPU/驱动和资源内容 hash，分别测，不混用结果。
2. 空场景稳定运行取得固定成本；典型场景预热至驻留稳定取得 steady state。
3. 记录冷启动和暖缓存读取；无法控制 OS 缓存时明确标记，不冒充冷盘。
4. 执行突发加载、resize、特效切换、热重载与至少 20 次加载/卸载循环；循环数为初始测试设置，不代表已完成。
5. 等待 CPU 任务和 GPU 退休完成，比较同状态快照。重复至少三轮，报告范围及峰值，不只给最好一次。

通过条件：逻辑计数与受控 fixture 的预期量一致；每类预算可解释；取消/销毁后无孤立任务或资源；固定内容循环后 live bytes 无持续趋势增长；节省与帧时间/画质一起报告。硬件显存计数受噪声影响，数值容差须先用空载多轮测量制定，不能事后放宽以掩盖回归。

## 5. 分阶段交付

- 阶段 A：只加统计和测量入口，建立可复现基线；不同时修改画质。
- 阶段 B：按需目标分配和安全退休，先验证 vis 目标，再评估 emissive 与瞬态复用。
- 阶段 C：显式 CPU 像素使用权、预算淘汰、有界上传和背压；接口变更同 PR 更新全部 backend/consumer。
- 阶段 D：离线页包和磁盘虚拟纹理，删除静态路径整图驻留与不必要 CPU atlas 镜像。
- 阶段 E：GPU 解压或平台原生 I/O；只有收益实测成立才启用自动选择。

每阶段是独立可审查变更，不能拆成接口已变而后端未更新的中间状态。修改依赖时进入 owning repository 并更新 revision，禁止头文件覆盖、构建期替换或 patch 注入。

## 6. 架构约束与验证范围

唯一 owner、generation handle、Result/nodiscard、线程亲和、无锁内脚本回调、原子发布、两种销毁顺序、恢复重建、schema/version 和成本分层均适用。资源请求不引入通用实体根，也不新增 ECS System；未来若加入 ECS 驱动预取，应先声明 View、读写集、阶段和 deferred mutation。

平台能力通过组合边界注入，热路径不查询字符串/capability；新模块边界以源码/Doxygen/测试说明六面。provider-present/absent 契约测试、端到端材质加载测试、失败注入及 L1–L4 裁剪证据是实现验收要求，未执行前保持未验证。

实施 PR 运行 `make check`，按仓库 Windows 规则验证相关链接配置和目标 domain 测试，全量 suite 留给 CI。文档本身不修改代码、公共 API 或依赖；不以设计检查替代后续运行验证。无有意规则例外。

## 7. 官方依据

- [VMA allocationBytes/blockBytes 含义](https://gpuopen-librariesandsdks.github.io/VulkanMemoryAllocator/html/struct_vma_statistics.html)
- [VMA 设备预算与估计限制](https://gpuopen-librariesandsdks.github.io/VulkanMemoryAllocator/html/staying_within_budget.html)
- 平台直传、GPU 解压及磁盘页包约束参见配套《跨平台磁盘到 GPU 资源流送》的资料与能力章节（独立交付）。

## 8. 首批实施范围（2026-12-03）

本次实施是阶段 A/B/C 的可验证子集，不表示 1–4 全部完成：

- 按需 visibility attachments 与安全帧边界退休，保留两份在途资源；普通目标尺寸不变。
- 上传专用 ImageData 不进入共享 CPU cache；已有缓存编辑通过 pin+拥有快照保留。
  单个异步 worker 使用现有 IAsyncWorkExecutor capability，无提供者时显式同步路径。
- Vulkan 通用 texture staging 上限 4 MiB，合并 mip/layer 小批次、超限同步背压；
  region 直接逐行写 slab，移除整批 packed 副本。未改 readback/shader-image 专用路径。
- 来源明确的轻量统计与 canonical Value JSON；未启用 VK_EXT_memory_budget，预算为估计。

仍待后续阶段：CPU 解码字节准入/缓存全局预算、可撤销任务的取消协议、异步 GPU staging ring、
跨调用 pool 高水位/退休计数、按设备压力降级、完整逐资源/OS 账本、emissive 与瞬态目标复用。
单个超大解码仍可分配大量 CPU 内存；最多一个 worker 加当前上传，不是总字节硬上限。
不会以这次 source-level 改动声称整机内存/显存百分比下降。

### 六面边界与所有权

capability in：复用 common/IAsyncWorkExecutor，缺失走可观察的同步实现；capability out 不变。
ECS/Link：没有新增实体或跨域 Link。event：没有新增事件。script：新增
getMemoryStatsJson 的标准 Result 投影；tool protocol 不变。JSON 是诊断导出，不是持久状态恢复；
schema/version 在 graphics owner 的唯一序列化路径定义，不新增平行 catalogue。

Graphics 拥有计数、像素任务槽和 GPU 资源；worker 只捕获拥有路径和任务，不触及 VM/GPU。
Graphics 线程消费结果；任务槽销毁先等待 worker。CPU cache 用 pin 取得拥有快照，GPU 不保留原指针。
visibility 释放在帧 fence 完成后进行，部分构建失败回收新资源；后台回调不持有 graphics 锁。
未引入依赖源码改动或上层 include；不提出新的模块裁剪能力声明。无有意规则例外。

### 验证记录

- `make check` 已通过（`SOURCE_QUALITY_JOBS=1`，base `origin/dev`）；包括新增文件的 staged diff。
  并发 Release 编译期间曾触发既有 agent benchmark 的 40 秒超时；暂停编译后原门禁通过，未放宽超时。
- Windows Debug SHARED 严格警告完整构建/链接与最终 graphics 测试链接通过；
  Release OBJECT 完整构建通过，`eve.exe` 和 monolithic `unit_test.exe` 均链接成功。
- 13 个定向用例断言通过（AMD Radeon AI PRO R9700，Debug，20.01 秒，非性能基准）：有界 staging/overflow、stride/overlap、64 个互不重叠区域单次提交、
  普通 G-buffer resize 无 visibility、文件缓存/reload/两种销毁顺序、执行器存在/缺失/取消、vis parity，
  以及显式 mip、重复采样、RGBA16F array、RGBA8 volume、cubemap/mip 回归。缓存编辑后的红色字节 37
  通过 GPU readback 验证。fixture 快照记录 staging peak 为 4,194,304 bytes；不是进程峰值。
- 除 vis parity 外的 12 个用例的 Vulkan validation 日志没有 ERROR 或具体 VUID。`GpuDriven.visResolveParity`
  仍输出既有 descriptor set 失效错误；父审查在独立 disk 分支、未修改 G-buffer/vis 实现的 Debug
  基线上复现，15 类 VUID 的次数逐项相同，总计 45 条。该用例不能称为 validation clean。
- 文件异步计数表示执行器接受任务，执行器允许 inline；没有将其冒称为 worker 线程实测。
- 未测端到端加载帧时间相对基线的变化、进程工作集或驱动显存百分比；未运行 WebGPU/其他平台。
  大图同步分块等待可能增加延迟。未运行全量本地 CTest；其他平台/WebGPU 运行时仍待验证，
  CI 状态另行报告。
