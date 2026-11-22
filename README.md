# phoneME 掌机移植

这个项目将 phoneME 的 ARM32 CLDC 1.1 / MIDP 2.0 核心移植到 TrimUI Brick、Miyoo Flip 和 Miyoo Mini。三个机型使用 SDL2 前端和同一套 VM 构建入口。

| 机型 | 构建入口 | 设备文档 |
|---|---|---|
| TrimUI Brick | `./scripts/build-trimui.sh --vm c` | [Brick](README-TRIMUI.md) |
| Miyoo Flip | `./scripts/build-flip.sh --vm c` | [Flip](README-FLIP.md) |
| Miyoo Mini | `./scripts/build-mini.sh --vm c` | [Mini](README-MINI.md) |

`--vm` 接受 `c`、`asm` 和 `jit`。Git 检出包含共用的 `tools/sysroot/` 和 `tools/jdk7/`。请按设备文档准备其余宿主工具和各机型的交叉编译器、头文件及设备库。详见 [宿主工具说明](README-TRIMUI.md#三个机型共用的宿主工具)。

`phoneME/` 收录本项目使用的上游模块以及移植改动，上游基线为 `magicus/phoneME` 的 `5a13f65cff07b2211b7b867c51ada4bb9c7d4f32`。仓库还收录运行和自检需要的字体、音色和测试样本，以及构建使用的上游 Linux 预验证器。构建输出、各机型专用 SDK、下载缓存、游戏、存档和设备日志放在 Git 忽略的目录中。
