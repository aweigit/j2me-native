# phoneME 掌机移植

这个项目将 phoneME 的 ARM32 CLDC 1.1 / MIDP 2.0 核心移植到 TrimUI Brick、Miyoo Flip 和 Miyoo Mini。三个机型使用 SDL2 前端和同一套 VM 构建入口。

## 启动器截图

截图使用演示游戏名称和图标。三套新主题和全局设置取自 TrimUI Brick 实机，其他截图取自 640×480 的启动器预览。

### 中文游戏库与主题

把 JAR 放进 `games/` 或其子目录即可浏览。启动器读取 JAR 和同目录下的 JAD，在列表显示游戏图标和名称，右侧显示文件名、开发者、版本和分辨率。按 Select 刷新目录。

| 经典深色（默认） | 暖色波普艺术 |
|---|---|
| [![经典深色游戏库](docs/screenshots/launcher-library.png)](docs/screenshots/launcher-library.png) | [![暖色波普主题，米白背景和亮黄色选中项](docs/screenshots/launcher-warm-pop.png)](docs/screenshots/launcher-warm-pop.png) |
| **复古荧光绿** | **黑客终端** |
| [![复古荧光绿主题，带黑色像素描边](docs/screenshots/launcher-retro-green.png)](docs/screenshots/launcher-retro-green.png) | [![黑客终端主题，黑色背景和荧光绿选中项](docs/screenshots/launcher-terminal.png)](docs/screenshots/launcher-terminal.png) |

### 首次启动与逐游戏配置

首次启动可以选择常见的 Java ME 分辨率，并调整游戏内按键。按 Start 保存并启动，之后可在游戏库按 X 修改。每个游戏的按键配置和存档保存在各自的 `userdata/游戏名 [标识]/` 目录。

| 首次启动配置 | 分辨率预设 |
|---|---|
| [![首次启动配置，显示分辨率、按键映射和黄色的 Start 保存并启动提示](docs/screenshots/launcher-setup.png)](docs/screenshots/launcher-setup.png) | [![Java ME 常用分辨率列表](docs/screenshots/launcher-resolution.png)](docs/screenshots/launcher-resolution.png) |

### 全局设置

按 Menu/Guide 打开全局设置，选中“界面主题”后用左右键或 A 即时切换，选择会保存到 `launcher.ini`。界面语言可在简体中文与英文之间切换，游戏的 `microedition.locale` 会随之更新。游戏运行时，按 Menu/Guide 可请求退出并返回游戏库。

![黑客终端主题下的全局设置，显示界面语言、界面主题和按键帮助](docs/screenshots/launcher-help.png)

## 构建与设备文档

| 机型 | 构建入口 | 设备文档 |
|---|---|---|
| TrimUI Brick | `./scripts/build-trimui.sh --vm c` | [Brick](README-TRIMUI.md) |
| Miyoo Flip | `./scripts/build-flip.sh --vm c` | [Flip](README-FLIP.md) |
| Miyoo Mini | `./scripts/build-mini.sh --vm c` | [Mini](README-MINI.md) |

`--vm` 接受 `c`、`asm` 和 `jit`。在 Ubuntu 20.04 amd64 上准备好 GCC/G++ 9 后，可运行 `./scripts/bootstrap-tools.sh` 下载并解包共用的 `tools/sysroot/` 和 `tools/jdk7/`。各机型的交叉编译器、头文件及设备库按对应文档准备。[宿主工具说明](README-TRIMUI.md#三个机型共用的宿主工具)

`phoneME/` 收录本项目使用的上游模块以及移植改动，上游基线为 `magicus/phoneME` 的 `5a13f65cff07b2211b7b867c51ada4bb9c7d4f32`。仓库还收录运行和自检需要的字体、音色和测试样本，以及构建使用的上游 Linux 预验证器。构建输出、各机型专用 SDK、下载缓存、游戏、存档和设备日志放在 Git 忽略的目录中。
