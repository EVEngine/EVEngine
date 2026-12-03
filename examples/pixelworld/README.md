# PixelWorld Lab

二维像素材料实验台。观察沙、水和油的分层，切换热、冷工具追踪水的相变，用爆破改写地形，再向地形弹射刚体。

使用包含 `pixelworld`、`pixelworld_graphics` 和 `pixelworld_physics` 的引擎构建，例如 `2d` profile。

```sh
cd examples/pixelworld
../../build/linux-debug/src/engine/eve run
```

| 操作 | 用法 |
| --- | --- |
| 选择实验 | Reservoir 演示密度分层，Furnace 演示热反应，Impact 提供可破坏的结构，Empty 提供空实验槽。 |
| 绘制 | 左键拖动选定材料。右键擦除，中键点火。`1`–`9` 和 `0` 选择前十种材料，蒸汽和烟雾可直接点击。 |
| 加热与降温 | 选择 Heat 或 Chill 后点击或拖过材料。底栏显示光标下的材料与温度。 |
| 爆破 | 选择 Blast 后点击，或按 `E` 在光标处触发。爆破会移除或加热像素，并推动附近刚体。 |
| 弹射 | 选择 Launch，在空处按下并朝目标方向拖动，松开后发射。拖得越远，初速度越大，直至上限。 |
| 控制 | 空格暂停或继续，`N` 单步，`R` 重置当前实验，`D` 显示活跃 Chunk 数，`-` / `+` 调半径。 |

材料按固定 60 Hz 推进。弹球由 Box2D 处理，使用 PixelWorld 的固态像素轮廓作为碰撞地形。重置实验会清理弹球和临时效果。弹球与固体发生碰撞，流体和气体则在像素网格中独立演化。

预设在 [scenes.nut](scenes.nut) 中。材料、相变和反应可由 [Catalog JSON](../../docs/usr/modules/pixelworld.md) 定义。包含 PixelWorld Editor 的构建还会显示材料目录入口。
