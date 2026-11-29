# phoneME for Miyoo Mini

Miyoo Mini 版本使用 ARM32 CLDC 1.1 / MIDP 2.0 核心。实机已确认启动器画面和 MIDI 播放正常，已有 VM、按键、中文、音频及两种 3D API 的自检日志。通过 SD 卡安装和运行自检。

## 安装

从下文的构建输出中选一个 Mini ZIP 包并解压到 SD 卡根目录。包内包含 `App/phoneME` 与可选的 `App/phoneME-Test`（自检入口）。使用同名 TAR 包时，将压缩包内的同名目录内容复制到 SD 卡的 `App/phoneME/`。程序根据 `launch.sh` 所在目录定位。在系统 App 菜单中打开 phoneME。

**使用掌机已经安装、能正常显示的特制 SDL2。安装包不包含 SDK 中只有 dummy 视频驱动的 libSDL2。** 继续调用 `SDL_CreateRenderer(..., SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC)`，创建失败时才尝试 SDL 软件 renderer。Mini 的设备启动配置会搜索 `/customer/lib`、`/config/lib`、`/usr/miyoo/lib` 与 `/usr/lib`。

更新已有安装时保留 `games/`、`userdata/`、`data/`、`launcher.ini` 和自备的 `MiSans-Normal.ttf`。覆盖安装后可以删除旧版留下的 `App/phoneME/lib/3d/` 以释放空间。首次安装可使用包内中文字体，也可将自己的 MiSans 字体放到 phoneME 根目录。

## 操作

启动器按 Mini 原生 640×480 屏幕尺寸直接绘制，不调用 SDL_RenderSetLogicalSize；使用大字高对比度显示，每页 5 项。左侧列表显示图标和游戏名称，右侧详情显示 JAR 文件名。默认中文，可在帮助中切换英文并同步游戏 locale。

Mini 的启动器和游戏窗口均使用 640×480，SDL_CreateWindow 的 flags 仅为 SDL_WINDOW_SHOWN；不应用桌面预览窗口尺寸配置。

| Mini 按键 | SDL2 键码 | 启动器 | 游戏默认 |
|---|---|---|---|
| 方向键 | UP/DOWN/LEFT/RIGHT | 移动 | 方向 |
| A | SPACE | 打开/开始 | 右软键 |
| B | LCTRL | 返回 | 数字 5 |
| X | LSHIFT | 游戏配置 | 确认 |
| Y | LALT | 无操作 | 左软键 |
| Start | RETURN | 配置页保存，其他页面确认 | 数字 2 |
| Select | RCTRL | 刷新目录 | 数字 0 |
| L | e | 上一页 | * |
| R | t | 下一页 | # |
| L2 | TAB | 无操作 | 数字 1 |
| R2 | BACKSPACE | 无操作 | 数字 3 |
| Menu/Guide | HOME | 帮助 | 暂停后销毁，保存退出 |

游戏配置页与 Brick、Flip 一样显示 L3、R3，默认分别为数字 7、9。Mini 会保存这两项配置，游戏运行时会忽略摇杆按下事件。已有游戏的配置继续保留，可在游戏配置页选择“恢复默认按键”，再按 Start 保存。

Mini 版本也适用于带 SDL2 游戏手柄的 ARM32 掌机。启动器和游戏前端自动探测手柄，优先通过 SDL GameController 映射处理，未映射设备使用原始 Joystick 按钮和方向帽，支持运行中插拔。没有手柄或固件 SDL2 不支持手柄时，自动回退到上表的 Mini 键盘映射。键盘输入始终保留，拔出手柄后无需重启。

GameController 的 A/B、X/Y 按现有掌机丝印约定交换，L2/R2 通过扳机轴处理，Guide 键打开帮助或退出游戏。原始 Joystick 的按钮编号沿用 TrimUI/Flip 约定，不同设备可通过 SDL 的 `SDL_GAMECONTROLLERCONFIG` 环境变量提供映射；原始菜单按钮可用 `PHONEME_MENU_BUTTON` 指定编号。游戏键值仍支持逐游戏配置；菜单键独立于映射。Mini 的 HOME 键和 Select+Start 退出方式保留。日志中的 `SDL_INPUT` 记录手柄数量和不支持的子系统，便于排查。

JAR 直接放到 `games/` 或其子目录。有 JAD 时放在 JAR 同目录，使用相同的文件主名，或在 JAD 的 `MIDlet-Jar-URL` 中填写本地 JAR 文件名。首次启动选择常用分辨率和按键，按 Start 保存并启动。配置保存在 `userdata/游戏名 [标识]/config.ini`，RMS 存档保存在同目录的 `appdb/`。仅有标识的旧目录会保留原样，对应游戏会在新目录建立存档。活动游戏退出先调用 `pauseApp()`，再调用 `destroyApp(true)`，随后返回游戏库。无响应时超时终止。

## 模拟器架构

`phoneme-launcher`、`phoneme-sdl` 和两个 3D 子进程均为 ARM32。启动器选择游戏并启动前端，前端启动三个机型共用的静态 `runMidlet`。画面通过 RGB565 共享内存传递，输入及 MMAPI 多媒体控制通过管道和共享区传递。SDL2 统一负责屏幕、手柄与键盘事件和音频。

Mini 启动器在内存中的 SDL 软件 renderer 上合成界面，再用单张 RGB565 流式纹理交给掌机 renderer 显示。音频输出为 48000 Hz、S16、单声道，每缓冲区 1024 个采样。SDL2 混合 MIDI、WAV、MP3、OGG、AMR-NB 和提示音。AMR-NB 解码器静态编入前端，无需额外运行库；AMR-WB 和 3GP 容器暂不支持。MIDI 由后台线程分块合成为 PCM，单曲缓存上限 8 MiB，总预算 24 MiB。重复加载已完成缓存的曲目时可复用缓存。超过预算或后台合成不可用时实时合成。可通过 `SDL_AUDIO_OUTPUT` 和 `SDL_MIDI_CACHE` 日志查看输出参数与缓存行为。

`phoneme-m3g` 和 `phoneme-micro3d` 分别处理 JSR-184 和 MascotCapsule V3。子进程通过本地 socket 和共享内存与 VM 通信。默认安装包使用固件的 SwiftShader EGL/GLES 软件库离屏渲染，两种引擎均已在实机通过自检。

Mini 的 SwiftShader 4.1.0.7 会把部分无纹理的 GLES 1.1 网格画黑。M3G 在识别到该版本时，用一张缓存的白色纹理调制无纹理网格，保留顶点颜色。原有无纹理颜色、深度和贴图断言已在实机通过。

`device.sh` 配置 Mini 的固件库路径。工作区的 `mini-libs/` 是实机库的副本。默认 3D 后端使用固件提供的 `libEGL.so.1`、`libGLESv1_CM.so.1` 和 `libGLESv2.so.2`。游戏日志中的 `M3G GLES renderer=` 和 `MICRO3D GLES renderer=` 会记录实际后端。游戏默认堆为 32 MB，可通过 `PHONEME_HEAP_MB` 调整。

VM 屏幕提交默认限制为 60 FPS。可在 `launcher.ini` 设置 `frame_limit=30`，或设为 `0` 关闭；环境变量 `PHONEME_FPS` 优先。修改后重新进入游戏生效。C 解释器、ARM 汇编解释器和 JIT 共用该机制，绘制慢于目标时不额外等待，离屏 M3G 绘制不受限帧控制。

### Mini CPU 3D 试用版

`dist/phoneME-mini-software.zip` 提供原生 ARM32 CPU 光栅器。M3G 保留现有的场景图、动画和模型解析。Micro3D 将项目内置的四套着色逻辑直接在 CPU 上执行。两个 3D 子进程的 EGL/GLES 调用由包内代码处理，运行时无需加载 EGL/GLES 库。SDL2 继续使用 Mini 固件提供的显示和音频驱动。

CPU 版已通过 QEMU 的 M3G 和 Micro3D 像素自检。M3G 的多重采样抗锯齿和跨 mip 层的三线性过滤尚未实现。游戏兼容性和帧率需要在掌机上验证。启动自检后，日志中的两项渲染器应为 `phoneME CPU rasterizer`。

M3G 为只使用顶点颜色的三角形提供专用光栅化路径，并按实际使用的灯光、雾和贴图状态计算顶点数据。《都市摩天楼》搭楼关卡在 ARM32 QEMU 下从约 44.5 FPS 提升到 49.1 FPS，两轮均关闭 MIDI 合成。Mini 实机帧率待测。

《都市摩天楼》的尖顶使用 RGB 索引调色板纹理。CPU 后端支持 M3G 上传的 8 位 RGB/RGBA 调色板纹理，在上传时一次展开为像素并缓存，保留 RGBA 透明度；不再因纹理上传缺失而把尖顶绘成纯色。调色板上传边界、透明度及 M3G 像素断言包含在回归测试中。更新这个修复只需替换软件 3D 安装包的 `bin/phoneme-m3g`。

Micro3D 对无光照、无需混合的最近邻贴图使用专用像素路径，直接写入采样后的像素。透视坐标、深度测试和透明色判断仍按原有规则计算。光照、混合和线性过滤继续使用通用路径。

逐帧合成 2D 背景时，Micro3D 可直接复制与视口等大的矩形。启用面剔除时，会先按矩形的绕序判断是否可见。《珍宝塔》同一关卡在 ARM32 QEMU 下从约 6.3 FPS 提升到 14.1 FPS，测试时两版均禁用了 MIDI 合成。Mini 实机帧率仍需验证。

Micro3D 对常规尺寸的三角形使用 32 位边缘步进，并对大面积、颜色恒定的混合图元复用各通道的计算结果。《鬼泣3D中文.jar》使用 MascotCapsule V3。第一关教程提示常驻时，ARM32 QEMU 的游戏帧率从约 4.8 FPS 提升到 7.8 FPS。两轮关闭 MIDI 合成，Mini 实机帧率仍需验证。

试用时可从 ZIP 复制 `App/phoneME/bin/phoneme-m3g` 与 `App/phoneME/bin/phoneme-micro3d` 到现有安装目录。用普通安装包里的同名文件可切回固件后端。

## 自检和反馈

从系统 App 菜单运行可选的 **phoneME 自检**，结束后在 `App/phoneME/self-test.log` 查看完整结果。自检包含 ARM32 VM、SDL 画面/按键、中文字体、RMS、音频及两种 3D API。测试期间不要按菜单键；如被退出，可重新运行。

Mini 优先运行 M3G 和 Micro3D，分别记录 `SELF_TEST_PASS` 或 `SELF_TEST_FAIL`。两项执行完后再进行其他检查。所有项目均通过时输出 `PHONEME_SELF_TEST_OK`。如果短信自检提示 `unavailable_jar`，可从安装包补齐 `App/phoneME/tests/brick-sms-test.jar`。实机排查请保留完整日志。

普通启动器日志为 phoneME/launcher.log，游戏日志位于 `userdata/游戏名 [标识]/last-run.log`。若无法启动，请保留这些日志和 self-test.log；Mini 没有网络，不需要 SSH。

启动器日志会记录字体加载、目录扫描、首帧提交和进程退出状态；`LAUNCHER_FIRST_FRAME_OK` 表示已提交第一帧，`LAUNCHER_PROCESS_EXIT_STATUS` 用于区分正常退出与进程异常。

## 构建

Mini 前端和 3D 子进程通过 Miyoo Mini 的 hard-float ARM32 SDK 编译链接。实机加载固件的 SDL2 与 EGL/GLES。构建前准备 Linux amd64 环境、ARM32 工具链和 JDK 7。宿主环境和工具安装见 [共用宿主工具](README-TRIMUI.md#三个机型共用的宿主工具)。

```sh
./scripts/build-mini.sh --vm c
./scripts/build-mini.sh --vm asm
./scripts/build-mini.sh --vm jit
./scripts/build-mini.sh --help
```

可为任一 VM 模式加 `--software-3d`，将 CPU 光栅器编入两个 3D 子进程。输出目录为 `build/sdl-mini-software/` 和 `build/m3g-mini-software/`。例如 `./scripts/build-mini.sh --vm asm --software-3d --reuse-vm` 会复用已有的 ARM 汇编解释器构建。

| 参数 | Mini 默认值 |
|---|---|
| `--toolchain` | `/opt/mmiyoo`，其中 `bin/` 提供 `arm-linux-gnueabihf-gcc` 和 `g++` |
| `--sysroot` | 工具链目录下的 `arm-buildroot-linux-gnueabihf/sysroot` |
| `--lib-dir` | sysroot 下的 `usr/lib` |
| `--sdl-include` | sysroot 下的 `usr/include/SDL2` |
| `--graphics-include` | SDL2 头文件目录的上一级 |

SDK 不在默认位置时可执行以下命令，将路径替换为实际位置。

```sh
./scripts/build-mini.sh \
  --toolchain /opt/mini-sdk \
  --sysroot /opt/mini-sdk/arm-buildroot-linux-gnueabihf/sysroot
```

可用 `--cc`、`--cxx` 指定编译器文件，另用 `--lib-dir` 和头文件参数指定依赖。也支持 `MINI_CC`、`MINI_CXX`、`MINI_SYSROOT`、`PHONEME_LIB_DIR` 和 `SDL2_INCLUDE`。SDK 提供 SDL2、SDL2_ttf、SDL2_image、zlib 及 EGL/GLES 的链接和开发文件。安装包提供 SDL2_ttf、SDL2_image、zlib 和它们所需的 SDK 依赖。打包使用所选 GCC 配套的 readelf 和 strip，并优先从 `--lib-dir` 查找这些运行库。

### VM 模式和输出

| 模式 | Java 执行方式 | 固件 EGL/GLES 包 | `--software-3d` 包 |
|---|---|---|---|
| `c`（默认） | 原 C 解释器 | `dist/phoneME-mini.zip` | `dist/phoneME-mini-software.zip` |
| `asm` | ARM 汇编解释器，默认关闭 JIT | `dist/phoneME-mini-asm.zip` | `dist/phoneME-mini-software-asm.zip` |
| `jit` | ARM 汇编解释器，默认编译热点方法 | `dist/phoneME-mini-jit.zip` | `dist/phoneME-mini-software-jit.zip` |

每个 ZIP 都有对应的 `.tar.gz`，源码包为 `dist/phoneME-mini-source.tar.gz`。各压缩包均附 `.sha256`。固件 EGL/GLES 版的前端和 3D 编译输出位于 `build/sdl-mini/` 和 `build/m3g-mini/`。

共用核心输出路径见 [VM 模式和输出](README-TRIMUI.md#vm-模式和输出)。可用 `--reuse-vm` 复用对应模式的已有核心。加 `--no-package` 可跳过测试 JAR 和打包。

打包的 SDK 运行库及校验值见 `legal/MINI-SDK-LIBRARIES.txt`。其余授权和功能说明见安装包的 `README-COMMON.md`。
