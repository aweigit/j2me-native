# phoneME for Miyoo Flip

## 安装和使用

从下文的构建输出中选一个 Flip 安装包，将压缩包内的同名目录内容复制到 SD 卡的 `App/phoneME/`（掌机上为 `/media/sdcard1/App/phoneME`）。从系统 App 菜单选择 phoneME。更新时保留 `games/`、`userdata/`、`data/`、`launcher.ini` 和自备的 `MiSans-Normal.ttf`。

将 JAR 放到 `games/` 或其子目录。有 JAD 时放在 JAR 同目录，使用相同的文件主名，或在 JAD 的 `MIDlet-Jar-URL` 中填写本地 JAR 文件名。启动器采用 640×480 逻辑界面，列表显示图标和游戏名称，右侧详情显示 JAR 文件名。方向键移动，A 打开目录或启动，B 返回，X 打开游戏配置，L/R 翻页，Select 刷新目录。按 Menu/Guide 打开帮助，可切换中英文并同步游戏的 `microedition.locale`。默认简体中文。

首次启动选择常用分辨率和按键，按 Start 保存并启动。分辨率和按键配置位于 `userdata/游戏名 [标识]/config.ini`，RMS 存档位于同目录的 `appdb/`。仅有标识的旧目录会保留原样，对应游戏会在新目录建立存档。游戏默认按键为 Y 左软键、A 右软键、X 确认、B 数字 5、L1 `*`、R1 `#`、L2 数字 1、R2 数字 3、L3 数字 7、R3 数字 9、Select 数字 0、Start 数字 2。L3、R3 分别对应左右摇杆按下。已有映射会保留，旧配置缺少的 L3、R3 会使用默认值。前端按 Flip 丝印归一化 A/B、X/Y。游戏中按 Menu/Guide 或 Select+Start，请求活动游戏执行 `pauseApp()` 和 `destroyApp(true)` 后返回游戏库。无响应时超时终止。

可在掌机终端进入安装目录后用 `./launch.sh` 打开游戏库，或用 `./launch.sh games/example.jar` 直接选择一款游戏。

## 模拟器架构

`phoneme-launcher` 管理游戏库及配置，启动 `phoneme-sdl` 和 ARM32 静态 `runMidlet`。后者运行 CLDC 1.1 / MIDP 2.0。Flip 的 SDL2 前端和两个 3D 子进程为 AArch64。SDL2 负责屏幕、GameController 输入和音频，VM 与前端通过共享内存和管道交换 RGB565 画面、输入、音频数据与控制事件。

三个 VM 模式共用 SDL2 后台 MIDI 合成。前端提交曲目后继续处理画面和输入，音频回调从已合成的 PCM 区段取样。

VM 屏幕提交默认限制为 60 FPS，避免《都市摩天楼》等游戏的 2D 界面因无限速刷新而出现整数计时停滞。可在 `launcher.ini` 设置 `frame_limit=30`，或设为 `0` 关闭；环境变量 `PHONEME_FPS` 优先。修改后重新进入游戏生效。三个 VM 模式共用该实现，离屏 M3G 绘制不受限帧控制。

同时支持 AMR-NB 音效：OpenCORE AMR 解码器静态编入前端，转换为 PCM 后与 MIDI 等格式混音，无需额外安装 AMR 运行库。支持 `audio/amr` 和文件头自动识别；AMR-WB、3GP 容器暂不支持。构建脚本自动编译该依赖。

JSR-184 和 MascotCapsule V3 分别由 `phoneme-m3g` 和 `phoneme-micro3d` 处理。两者直接链接 `libmali.so`（运行时 SONAME 为 `libmali.so.1`）。EGL 使用 DRM 设备创建 `gbm_device`，通过 `eglGetPlatformDisplayEXT(EGL_PLATFORM_GBM_KHR, gbm_device, NULL)` 获取显示连接。子进程离屏渲染，像素交回 VM 与 2D 内容合成。

`device.sh` 是 Flip 专用启动配置，`launch.sh` 与 `self-test.sh` 自动读取它：SDL2 使用 KMSDRM、OpenGL ES 2 渲染器及系统 `/usr/lib/libmali.so`。不替换系统驱动。M3G 的旧版数学实现使用兼容编译选项 `-fno-strict-aliasing -ffp-contract=off`，避免新工具链下的别名与浮点优化改变结果。默认 3D DRM 节点为 `/dev/dri/card0`，失败后尝试 `/dev/dri/renderD128`，可通过 `PHONEME_DRM_DEVICE` 指定。

从 SSH 直接启动时，原生 MainUI 可能正独占 ALSA。从 App 菜单启动时系统会释放音频，程序退出后恢复 MainUI。

## 构建

准备 Linux amd64 构建环境、ARM32 工具链和 JDK 7 后，从源码根目录执行以下命令。宿主环境和工具安装见 [共用宿主工具](README-TRIMUI.md#三个机型共用的宿主工具)。

```sh
./scripts/build-flip.sh --vm c
./scripts/build-flip.sh --vm asm
./scripts/build-flip.sh --vm jit
./scripts/build-flip.sh --help
```

| 参数 | Flip 默认值 |
|---|---|
| `--toolchain` | `/mnt/d/baiduyun/home/arm11.2`，其中 `bin/` 提供 `aarch64-none-linux-gnu-gcc` 和 `g++` |
| `--lib-dir` | `/mnt/d/baiduyun/home/lib-flip` |
| `--sdl-include` | `/mnt/d/baiduyun/home/arm11.2/aarch64-none-linux-gnu/include/SDL2` |
| `--graphics-include` | SDL2 头文件目录的上一级 |
| `--sysroot` | GCC 自带的 sysroot |

更换 SDK 位置时，可指定工具链目录和设备库，或用 `--cc` 和 `--cxx` 传入编译器路径。

```sh
./scripts/build-flip.sh \
  --toolchain /opt/flip-sdk \
  --lib-dir /opt/flip-sdk/device-lib \
  --sdl-include /opt/flip-sdk/include/SDL2 \
  --graphics-include /opt/flip-sdk/include
```

设备库需包含可链接的 AArch64 `libmali.so`、SDL2、SDL2_ttf、SDL2_image、zlib 及它们的链接依赖。SDL2 系列与 zlib 可用 SONAME 文件或单一完整版本文件。准备与驱动匹配的 EGL/GLES 头文件及 `gbm.h`。也可使用 `AARCH64_CC`、`AARCH64_CXX`、`PHONEME_LIB_DIR`、`SDL2_INCLUDE` 环境变量。

### VM 模式和输出

| 模式 | Java 执行方式 | 安装包 |
|---|---|---|
| `c`（默认） | 原 C 解释器 | `dist/phoneME-flip.tar.gz` |
| `asm` | ARM 汇编解释器，默认关闭 JIT | `dist/phoneME-flip-asm.tar.gz` |
| `jit` | ARM 汇编解释器，默认编译热点方法 | `dist/phoneME-flip-jit.tar.gz` |

共用核心输出路径见 [VM 模式和输出](README-TRIMUI.md#vm-模式和输出)。例如在 Brick 构建过 JIT 核心后，运行 `./scripts/build-flip.sh --vm jit --reuse-vm` 即可复用。加 `--no-package` 可跳过测试 JAR 和打包。

前端和 3D 编译输出位于 `build/sdl-flip/`、`build/m3g-flip/`。源码包为 `dist/phoneME-flip-source.tar.gz`，包含三种模式的构建脚本。各压缩包均附 `.sha256`。

## 自检

在掌机的应用目录运行 `./self-test.sh`，检查输出末尾的 `PHONEME_SELF_TEST_OK`。逐游戏运行日志位于 `userdata/游戏名 [标识]/last-run.log`。安装包的 `README-COMMON.md` 收录其余功能和授权说明。

实机已验证 CLDC、SDL2 KMSDRM、MiSans 中文字体、默认按键、MIDI/WAV/MP3/OGG 与多播放器音频、Guide 调用 destroyApp 后的存档重启读取。M3G 测试涵盖场景、动画、拾取、纹理、深度、裁剪、2D/3D 混绘、离屏目标、异常与 GC；MascotCapsule 测试涵盖模型、动画、纹理、命令列表、混绘和裁剪。Mali-G52 分别报告 OpenGL ES-CM 1.1 与 OpenGL ES 3.2。测试游戏为《都市摩天楼》与《珍宝塔》，均已进入 3D 关卡；珍宝塔退出时写入 920 字节关卡存档。

实机还暴露了退出时模型已释放但队列仍尝试绘制的竞争：现在排队节点先获取稳定模型引用，模型已释放时跳过该节点，并有 dispose-before-flush 回归检查。

验证日志在源码工作目录的 `logs/flip-*.log`，具体功能说明见通用 README。未进行完整游戏通关或官方 TCK 认证。
