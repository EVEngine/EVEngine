# SDK 0.7.2 在 macOS ARM64 上的发行包审计

官方 release 的 `eve-sdk-macosx-arm64-v0.7.2.zip` 通过随包发布的 SHA256SUMS 核对。解压后在 SDK 目录执行 `bin/eve --version`，得到 `v0.7.2 git=b7f3d904a1e4 built=2026-12-09 12:27:40 +0000 [Release] tp=prebuilt@9cf4edf044ee`。压缩包 SHA-256 为 `37c1e0c459bf7a6dadc56422b2e3739d707c7adf3e95120724254f238cc9f251`。

## 已发行的发现入口

SDK 的 eve.binding-api v1 目录含 12437 条合同。下表是对已安装 JSON 的精确 key 核查，游戏运行时效果仍待验证。

| 能力 | 已发行的 key |
| --- | --- |
| 字体加载与布局 | `font/newFontDataFromFile`、`font/FontData.getWidth`、`font/FontData.getLineHeight` |
| 持续键鼠状态 | `keyboard/isDown`、`mouse/isDown` |
| 镜头反馈 | `camera/CameraController.addImpulse`、`camera/CameraController.addFovImpulse` |
| 曝光、泛光和色调映射 | `graphics/Camera3D.setExposure`、`graphics/Camera3D.setBloom`、`gfx/setSceneToneMapping` |

发行包的 share/eve/examples 只有 basic，share/eve/fonts 只有 FontAwesome.ttf。中文正文覆盖、端到端短输入、真实 GPU 输出和当前 dev SDK 的运行验收均待测。

## 复核方法

在仓库执行 `python3 benchmarks/agent-game/sdk_inventory.py <解压后的 SDK 根目录>`。输出包括二进制自报版本、绑定条数，以及同包的二进制、目录、技能、示例和字体文件的 SHA-256。

## 文件指纹

| SDK 相对路径 | SHA-256 |
| --- | --- |
| `bin/eve` | `f79d6397364b81b8591e540eb4a5de2d15424663ae6d7f5d7c24db179ffbd6f1` |
| `share/eve/ai/eve-api.json` | `99e14a4162c0f768ecbafe7735f6a1dea1d2976dde04b370a74c22de2a96eef3` |
| `share/eve/ai/SKILL.md` | `653c1342a84ab3f99e7a42ed253fa4b694ae083b43369b87ddbc79f9000de677` |
| `.cursor/skills/evescript/SKILL.md` | `653c1342a84ab3f99e7a42ed253fa4b694ae083b43369b87ddbc79f9000de677` |
| `llms.txt` | `1079d238784b14fb434ea141d14b0bf4c695481d686ae6ee4011815a2b07658d` |
| `share/eve/fonts/FontAwesome.ttf` | `aa58f33f239a0fb02f5c7a6c45c043d7a9ac9a093335806694ecd6d4edc0d6a8` |
| `share/eve/examples/basic/README.en.md` | `86fa87564fb13bbd5f6db2b8be576ce4817a4a5e72f7c9fe56c76d48ad172632` |
| `share/eve/examples/basic/README.md` | `09dd1afdc53cb36332c173e6858116af7eaca7df4c7306ab7cc955f0fdb86e3e` |
| `share/eve/examples/basic/assets/box.png` | `981a745c0782832a4cc23f8eee8b1fb3cc0c9a0c04e74e25e07c7a5fb2b7aec2` |
| `share/eve/examples/basic/config.nut` | `bd3931ba0486940756a3dd9e7655a7b01e6f5e93f8231e555beab8b26bde5092` |
| `share/eve/examples/basic/main.nut` | `b7f7ede65246c84ac9fb7736c364625ab4d88a3a5d5ee6a63cdbcc08b2b594bc` |
| `share/eve/examples/basic/particles/fire.json` | `98bb3f176fde53b6cbf35846865b55484804c4960a8db062f147c33febfd85d8` |
| `share/eve/examples/basic/particles/magic_burst.json` | `51950955be602daef96c1f525c7854a925ed35ada7d9ed50e8de2989ed613f07` |
| `share/eve/examples/basic/particles/spark.json` | `331fd3fd296582a5363efe4440a15d67ed02ca56ac5d032214a9a5ad7dd83bf1` |
| `share/eve/examples/basic/root.nut` | `5e1d22b1415cf7f98ee1dab9fe96d9205528e326e6bb64698d84c1e9235cdd73` |
| `share/eve/examples/basic/steps/01-rectangle.nut` | `c87d9136a9050d9da5fedf500c6aa58098aae15aa9074a11786af097b68a5a3e` |
| `share/eve/examples/basic/steps/02-image.nut` | `a5dead154bd6049b46513b06dce710e2721de65d5286ed4ec644f8f250f2cc5c` |
| `share/eve/examples/basic/steps/03-movement.nut` | `bbbe04edc6fd6d90f8d6ee893333a7fd171ea7399667fcf4a09a8a64c7d43900` |
| `share/eve/examples/basic/steps/04-physics.nut` | `683f81b8d37b37d00861867b7e434d8b85ad192e4f24f173b453889fad6c0182` |
| `share/eve/examples/basic/steps/05-particles.nut` | `9d58dc9e1972198faa049c2ae6382279e65d0974ea5098b7deb3e203ab176b5e` |
| `share/eve/examples/basic/steps/06-fire.nut` | `8ddcd1856a3cabd86b49037c9f94997e56dc0362c6bd6d6be367b674bc1d2819` |
| `share/eve/examples/basic/ui_component.nut` | `6130469fa87813b4a0449cf28d438cb00f640c7761e0cef48646da0ebe1edea3` |
| `share/eve/examples/basic/ui_demo.nut` | `35fffb512da98797acdf3449abeb39a488d295818e558f33a60bddfc7b1d9065` |
