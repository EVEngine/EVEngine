# 磁盘纹理页面流送

当前实现支持预烘焙的线性 RGBA8 albedo 页包，采用主机中转、异步页面读取和同步 GPU 上传。它不宣称磁盘 DMA 直达显存，也没有启用 DirectStorage、GPUDirect Storage、Metal I/O 或 GPU 容器解压。

## 制作页包

使用 `python scripts/cook_texture_pages.py source.png output.evtp --tile 128 --border 2`。
输入宽高必须是 tile 的整数倍，避免当前页表采样对部分页面产生 UV 拉伸。输入像素按线性颜色解释；不要直接输入未经转换的 sRGB 颜色图或法线图。v1 使用 repeat 寻址、box mip、RGBA8 无容器压缩，逐页带 SHA-256。原子发布前验证索引、完整 mip 集合和 payload；不能为修改运行时页包而手工编辑偏移。

包可以放入游戏资源挂载目录。运行时只加载有上限的索引、最低 mip 和需求页面，不缓存完整解码源图。

## 材质调用顺序

脚本材质入口：

1. `enableDiskVirtualTexture(path, capacity, batch, readMiB, gpuMiB)` 配置磁盘源。capacity 是有效驻留页数，batch 是单批最大读取页数；readMiB 和 gpuMiB 分别指定页面读取与 GPU 物理池预算（1–2048 MiB）。此操作读取索引及最低 mip，适合加载/准备阶段。
2. `requestVirtualTexturePage(x, y)` 提交 mip-zero 页面需求，重复需求会合并。坐标按虚拟纹理页网格计数，不是像素。
3. 每帧在任何 3D draw 之前调用 `prepareDiskVirtualTexture()`。它轮询异步读取，并将已完成批次同步上传/发布；无需等所有请求完成才绘制。
4. 正常绘制材质。没有细节页需求或读取未完成时使用常驻最低 mip。

这些方法返回统一 Result，必须检查失败。自动相机可见性/导数反馈尚未实现；调用者应根据自身地形分块或资源可见性提交需求，不能每帧遍历整个 mip-zero 域。

## 内存与同步

磁盘模式保留紧凑 CPU 页表/驻留元数据和有界页面批次，不保留动态合成模式的两份完整 CPU atlas。GPU 池包含有效驻留槽、一个批次的备用槽、常驻替代槽以及两份页表。新内容写入当前页表未引用的槽，全部上传完成后才发布新页表；上传失败保留旧映射。

GPU 上传目前有同步完成等待，会影响帧时间。首次创建 GPU 池仍分配整张临时初始化像素缓冲；这部分是启动峰值，不包含在 `diskPayloadBytes` 中。逐页 SHA-256 复用 data 模块的跨平台实现，不依赖 Poco；校验时另有单页大小加 SHA padding 的临时缓冲，不计入 `diskPayloadBytes`。`diskPoolBytes` 是逻辑 GPU 池数据量，也不是驱动实际 heap usage。不要将这两个统计解释为完整进程内存或零拷贝证据。

v1 的磁盘页是不可变的，invalidate 操作返回 Unsupported。重新配置材质以加载新包。CPU atlas getter 仅适用于已经初始化的动态合成模式，磁盘模式调用会抛出逻辑错误。

## 支持边界

当前仅 albedo 页面来自磁盘，normal 使用平面法线。不同压缩格式、sRGB 正确烘焙、法线 mip、自动可见性反馈以及平台原生直传都不属于已实现能力。最低 mip 当前为 1×1 平均色，细节页到达前可能明显模糊。

格式校验拒绝未知 requiredFeatures、未知版本、过大索引、非法页坐标/长度/偏移和损坏 payload。运行时每页读取进行校验；索引准备成功不代表磁盘后续读取一定成功。文件/设备与材质销毁应遵守引擎 owner 生命周期，不能在 worker 读取期间关闭整个文件系统。


## 模块接口与生命周期

本阶段的 graphics module-interface 六面如下：能力出为 `TexturePagePackage`、Material 的 prepare/request 与流送统计；能力入为既有 VFS File、C++ 异步任务和 Graphics 上传接口。数据由单一 stream owner 管理驻留映射，worker 仅拥有 package/cancellation 租约和独占页面结果，不新增 ECS 根或跨域实体。完成/错误通过 owner 线程轮询 Result 返回，不分发事件或回调。脚本只暴露材质配置、请求和 prepare；本阶段没有新增工具 family，开发者通过 C++ stats 读取有限计数。

`VirtualTextureDiskStreaming.cpp` 是声明的热路径：只使用固定绑定的 package/Graphics，不在页面循环中做 capability 或字符串服务查找。File 读位置由包内锁保护，允许调用方读取与后台任务并发；销毁 owner 会取消并等待当前有界任务退出。材质、prepare、GPU 发布和回收均在渲染 owner 线程；不要在其他线程访问 producer 的可变缓存。

材质 getter 和 `pbrSurface()` 的纹理指针仅为借用。clear、重新配置或 Graphics provider 销毁后，不可继续使用旧指针。包未知 JSON 可选字段忽略，未知 requiredFeatures 与版本拒绝；版本迁移通过离线重新烘焙完成。本阶段没有新增可选硬件 provider，也不宣称任何裁剪构建层级已验证。
