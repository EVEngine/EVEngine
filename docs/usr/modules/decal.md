# 贴花（Decal）

**脚本入口：** `eve.Decal()`

Decal 模块把血迹、污垢、破损等材质投射到世界几何体。运行时支持投影盒、
planar/triplanar 映射、纹理 atlas、生命周期淡入淡出、种类配额及材质通道强度。
Procedural Decal 可用确定性 seed 在加载或编辑阶段生成配套的 albedo、normal、params
纹理，不依赖外部商业纹理。

## Procedural 示例

```squirrel
persist decal = eve.Decal()
persist bloodAlbedo = null
persist bloodNormal = null
persist bloodParams = null

eve_init <- function() {
    bloodAlbedo = decal.bakePresetTexture(gfx, "blood-wet", 7, 256, "albedo")
    bloodNormal = decal.bakePresetTexture(gfx, "blood-wet", 7, 256, "normal")
    bloodParams = decal.bakePresetTexture(gfx, "blood-wet", 7, 256, "params")

    local id = decal.project(0.0, 0.01, 0.0, 0.0, 1.0, 0.0,
                             bloodAlbedo, "blood", 1.0, 0.12,
                             true, 7, 0.05, 8.0, 1.0)
    decal.setTextures(id, bloodNormal, bloodParams)
    decal.setStrength(id, 1.0, 1.0, 1.0, 0.0)
    decal.setProjection(id, "spherical", 4.0) // 也可用 "world" 世界对齐三平面 UV
    decal.setParallax(id, 0.05, 8.0, 24.0)
}

eve_update <- function(dt) {
    decal.update(dt)
}
```

相邻的同源、同 seed、同分辨率通道请求共享一个有界的单项 CPU 烘焙缓存：上面的三次调用只执行一次
procedural 求值，再分别上传三个 GPU 通道。切换预设、seed、分辨率或导入文档时缓存会被替换；缓存不跨
`Decal` 实例共享，也不改变纹理由 `gfx` 持有的生命周期。

纹理引用应保存在 `persist` 状态中，并至少比使用它们的贴花存活更久。三次调用必须
使用相同的 preset、seed 和 resolution。烘焙会分配纹理，不能放在 `eve_render` 或
每帧更新中。

## 绑定与行为说明

| API | 说明 |
|---|---|
| `getName()` | 返回模块名 |
| `proceduralPresets()` | 返回逗号分隔的稳定预设目录 |
| `bakePresetTexture(gfx, preset, seed, resolution, channel)` | 生成 `albedo`、`normal` 或 `params` GPU 纹理；尺寸为 1..4096 |
| `bakeSbsprsTexture(gfx, xml, resolution, channel)` | 导入 Substance `.sbsprs` 文本并生成指定 GPU 纹理通道 |
| `project(x, y, z, nx, ny, nz, albedo, kind, size, depth, randomYaw, seed, fadeIn, lifetime, fadeOut)` | 投射贴花并返回运行时 id |
| `attachToModel(id, renderable)` | 保持当前世界投影位置并绑定到活动世界的 `Renderable3D`；返回带 `ok`、`code` 和 `diagnostics` 的结果 |
| `setReceiverMask(id, mask)` | 设置八位接收层掩码，默认 255，0 表示停用该实例的投影 |
| `setSortOrder(id, order)` | 设置叠放顺序，数值高的最后合成；同值按创建顺序 |
| `setTextures(id, normal, params)` | 安装可选法线和参数纹理 |
| `setStrength(id, normal, roughness, metallic, emissive)` | 设置各材质通道强度 |
| `setUvRect(id, x, y, w, h)` | 设置规范化 atlas 区域 |
| `setBlend(id, mode)` | 设置 `over` 或 `add` 混合 |
| `setProjection(id, mode, blendSharpness)` | 设置 `planar`、`triplanar`、`spherical` 或 `world` 投影 |
| `setParallax(id, scale, minLayers, maxLayers)` | 使用 params alpha 高度执行 POM；scale 为 0 时关闭 |
| `setEdgeFade(id, width)` | 设置投影体边缘遮罩羽化宽度，范围 0..0.49 |
| `remove(id)` / `clearAll()` / `count()` | 管理运行时实例 |
| `setLimit(kind, limit)` | 设置种类配额；超额淘汰最旧实例 |
| `update(dt)` | 推进淡入、生命周期和淡出 |
| `setEnabled(gfx, enabled)` | 开关图形后端的 decal pass |

params 通道布局为 roughness、metallic、emissive、height；height 同时用于 procedural decal
法线生成和 POM ray marching。建议从 `scale=0.02..0.08` 开始调节；层数范围必须满足
`1 <= minLayers <= maxLayers <= 64`。

## 跟随模型

先用世界坐标创建贴花，再在同一帧把返回的 id 绑定到模型。

```squirrel
local id = decal.project(hitX, hitY, hitZ, normalX, normalY, normalZ,
                         albedo, "mark", 0.35, 0.08, false, 0, 0.0, 8.0, 0.5)
local attached = decal.attachToModel(id, renderable)
if (!attached.ok) {
    decal.remove(id)
    throw attached.status.summary
}
```

投影盒继承模型的平移、旋转、缩放和场景节点变换。模型隐藏或变换暂时不可逆时，贴花暂停绘制。
模型销毁后，贴花停止绘制，并在下一次 `decal.update(dt)` 回收。先删贴花时，模型可以继续使用。
绑定属于运行时。替换整个 ECS 世界前应清理旧贴花，场景重建后由脚本用新模型重新创建。

挂载贴花只为目标模型写入投影，目标必须在默认相机的 G-buffer 内取得接收编号。目前最多为 2048 个模型编号，
超出容量或未写入 G-buffer 的目标会跳过贴花。世界投影仍可覆盖多个表面。使用扩展 PBR 的受光材质也能合成贴花，前提是该设备的材质绑定还能容纳三张贴花缓冲和一张接收深度纹理。自定义着色器可自行消费贴花层。

## 接收层与叠放顺序

用 `renderable.setDecalLayer(0..7)` 设置独立于相机的贴花接收层。模型默认为第 0 层，
调用 `renderable.setReceivesDecals(false)` 可关闭世界和挂载投影。贴花的掩码以位表示各层，
例如 `decal.setReceiverMask(id, 1 << 2)` 只允许第 2 层。挂载贴花还须匹配绑定的模型。

编辑器贴花文档保存接收掩码和排序值。v1–v4 文档加载时默认接收所有层，排序值为 0。


## Mesh Decal

先调用 `attachToModel(id, renderable)`，再调用 `setMeshDecal(id, patchMesh)` 使用已上传的贴片。
贴片顶点使用目标模型的局部坐标，贴花纹理由贴片自身的 UV 采样。贴片应贴近接收表面，渲染时以目标编号和深度限制覆盖范围。
贴片若带四权重蒙皮，绘制时读取目标基础网格当前的骨骼矩阵，资源需使用相同的骨骼索引和绑定姿势。
贴片网格和关联纹理必须比贴花及其已提交的绘制存活更久。`setMeshDecal(id, null)` 可切回投影盒。
不同 LOD 需要不同贴片时，调用 `setMeshDecalLod(id, level, patchMesh)`，其中 `level` 为 0–3。
渲染器按 G-buffer 中实际出现的模型 LOD 选取贴片。同一视图提交两个 LOD 时，各贴片只覆盖与它配对的表面。
缺少对应贴片的 LOD 上会隐藏贴花。传入 `null` 清除该级贴片，清空所有贴片会恢复盒投影。
蒙皮贴片使用对应 LOD 的骨骼矩阵，贴片与该 LOD 应使用相同的骨骼索引、绑定姿势和权重。
未设置几何 LOD 的模型使用第 0 级贴片。多部件模型的第 0 级贴片可覆盖对象中符合深度条件的部件，跨多个骨骼网格的蒙皮贴片需要独立的接收对象。

编辑器文档 v6 保存 `mesh.target` 场景对象引用和 `mesh.lod0` 至 `mesh.lod3` 网格资产引用。先设置目标，再设置贴片。
宿主通过 `IDecalRuntimeAssetResolver::renderable` 和 `mesh` 解析稳定的场景键与资产键。
`DecalPublishingTarget::loadSnapshot` 会同时恢复文档和运行时贴花。引用无效时，发布失败并保留上一次成功发布的文档与贴花。v1–v5 文档加载时会将这些新字段初始化为空。
