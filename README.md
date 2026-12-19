# ESP32-S31-Korvo-1 nano_j2me

ESP32-S31（RISC-V）上的 J2ME 模拟器。板级配置来自 `esp32s31-korvo-gbsp`：800×480 RGB LCD、GT1151 多点触摸、ES8389 双声道音频和四线 SDMMC。

**无需 SD 卡**：Flash 中的 `j2me` 分区提供可写 FAT 文件系统，用于测试游戏和存档。接入 SD 卡时仍可扫描卡上的 JAR。

未插 SD 卡时，启动日志会出现 SDMMC 超时，随后显示 `Flash FAT storage: /flash (ESP_OK)` 和 `FLASH READY`，继续使用 Flash。

`third_party/nano_j2me` 是 [lucinhu/nano_j2me](https://github.com/lucinhu/nano_j2me) 的 Git 子模块。主工程固定使用核心 [`f8872055`](https://github.com/lucinhu/nano_j2me/commit/f8872055685f5f3fc5d3afacb2ca5d5f939caac8)。修改构建、虚拟机或 M3G 绘制前，可先查阅[核心维护指南](https://github.com/lucinhu/nano_j2me/blob/f8872055685f5f3fc5d3afacb2ca5d5f939caac8/docs/MAINTENANCE.md)。历史记录保留各轮测试时的版本和设置。

2026-12-18 从 `c6c618e`（0.5.6）升级到 `057c554e`（0.5.68 后续版本），同时更新 IDF 组件依赖。详见[核心升级](docs/updates/2026-12-18/result.txt)、[首轮优化](docs/updates/2026-12-18-opt/result.txt)、[第二轮优化](docs/updates/2026-12-18-opt2/result.txt)、[设置和缩放开关](docs/updates/2026-12-19-opt3/result.txt)、[原像素渲染与内存优化](docs/updates/2026-12-19-opt4/result.md)及[双核分区和顶点缓存](docs/updates/2026-12-19-opt5/result.md)。此前 0.5.6 的同步、`drawRGB` 借用像素及 Item/Gauge/M3G 兼容修复保留在 [2026-11-10 更新记录](docs/updates/2026-11-10/result.txt)；性能演进另见 [双核、SIMD 与二维 DMA 优化](docs/DUALCORE.md)、[继续优化记录](docs/REFINEMENT.md)、[显示优化记录](docs/FRAME_PIPELINE.md)、[鲁宾逊修复记录](docs/ROBINSON.md) 与 [2D 性能分析](docs/2D_PERFORMANCE.md)。

## 实机性能（JBenchmark）

2026-12-20 更新存档和联网处理后重新烧录。S31 两轮固定负载的画面校验值与上版一致，耗时基本持平。Linux Libretro 的《仙剑奇侠传完美版》启动画面在 64 MB 堆下，连续存档中位耗时从 1130 ms 降至 52 ms。压缩存档在 128 MB 堆也能恢复。详见[存读档、连接退出与板上复测](docs/updates/2026-12-20-opt14/result.md)。

2026-12-20 再次烧录复测。两项 M3G 改动都增加了板上耗时，已撤回。新增渲染回归覆盖，并在 Linux RetroArch 验证本地 JAD、网络和本机蓝牙适配器。详见[板上复测与 Libretro 适配记录](docs/updates/2026-12-20-opt13/result.md)。

2026-12-20 在 ESP32-S31 上复测。640 次全屏 `drawRGB` 开启透明度处理、输入全为不透明像素时，平均耗时从 2,781.5 ms 降到 2,387.0 ms，减少 14.2%。M3G 固定任务耗时减少 1.0%，《极品飞车16》同一路段从 6.85 变为 6.83 FPS，未见提速。JBenchmark 3D 对比上轮记录，高画质 202 → 204，低画质 357 → 361。详见[板上实测与模拟器 M3G 实现对照](docs/updates/2026-12-20-opt12/result.md)。

2026-12-19 拆分 LCDUI、缓存 M3G 字段并调整板端填充和指令存储后，《极品飞车16》同一段路线两轮平均从 6.48 提高到 6.85 FPS，仍有明显卡顿。JBenchmark 3D 与上轮记录相比，高画质 188 → 202，低画质 320 → 357。RGB565 填充任务耗时减少 7.4%，`drawRGB` 任务耗时增加 0.9%。详见[实测与复现方法](docs/updates/2026-12-19-opt11/result.md)。

2026-12-19 整理核心并修复 M3G 坐标越界后，《极品飞车16》旧金山赛道的实际画面更新率从 5.90 提高到 6.53 FPS，两轮结果一致，仍有明显卡顿。JBenchmark 3D 高画质 195 → 188，低画质 330 → 320。RGB565 填充任务总耗时下降约 8.1%，不透明 `drawRGB` 分段耗时增加约 4.6%。详见[本轮实测与维护记录](docs/updates/2026-12-19-opt10/result.md)。

2026-12-19 在同一块板上复测，640 次全屏不透明 `drawRGB` 从 2,391 ms 降至 1,683 ms，M3G 最近邻纹理阶段从 2,161 ms 降至 1,971 ms。7 项测试的原始画面和 LCD 校验值均与上一轮一致。JBenchmark 3D 高画质 192 → 195，低画质 322 → 330，三角形吞吐 33,249 → 35,027 个/秒。2,024 份去重 MIDI 中有 2,013 份能完成渲染。详见[图形、音色与实机复测](docs/updates/2026-12-19-opt9/result.md)。

2026-12-19 纯解释器对照中，8 个整数内核共耗时 1061 → 582 毫秒，混合运算 215 → 93 毫秒。120 帧绘制任务只快了约 0.7%。板端和 nano_j2me 核心共用原创 MIT 音色，已用 2,024 份去重 MIDI 做离线检查。详见[解释器、原创 GM 音源与多游戏实测](docs/updates/2026-12-19-opt8/result.md)。

2026-12-19 继续优化短循环后，纯解释执行的 120 帧固定任务从 3.962 秒降到 3.086 秒，混合运算从 375.5 毫秒降到 215 毫秒。《极品飞车16》同一路段约 5.86 FPS，3D 仍然偏慢。《帝国时代Ⅲ》主题曲因缓存预算不足而失败的发音从 12 次降到 0 次。详见[主题曲、纯解释器及 OpenJDK 对照](docs/updates/2026-12-19-opt7/result.md)。

2026-12-19 后续对照中，关闭 JIT 后，板上 120 帧固定任务的中位耗时从 4.485 秒降到 3.962 秒，混合运算从 410 毫秒降到 375.5 毫秒。《极品飞车16》同一段赛道约 5.77 FPS，未见稳定提速。详见[解释器、JIT、游戏和 MIDI 实测](docs/updates/2026-12-19-opt6/result.md)。

2026-12-19 在同一块板上以 240×320、PPA 等比缩放、双核开启、JIT 关闭重新对照。JBenchmark 3D 高画质从 184 升至 193，低画质从 304 升至 330，三角形吞吐从 30,168 升至 34,117 个/秒。《极品飞车16》旧金山赛道首轮从 5.37 升至 5.97 FPS，仍有明显卡顿。详见[本轮实机记录](docs/updates/2026-12-19-opt5/result.md)和[原始计时与校验值](docs/updates/2026-12-19-opt5/measurements.json)。

2026-12-18 在 ESP32-S31-Korvo-1 rev0（CPU 320 MHz、PSRAM 250 MHz）上，以 nano_j2me 0.5.68 为基线，对同日首轮优化与第二轮最终固件分别实测；统一使用 240×320、MAX SIZE 等比缩放至 324×432、关闭 JIT 与 FPS 叠加、`nokia6230` 身份、10 MiB Java 堆、独立全新 RMS，3D 为软件渲染，parallel/SIMD/PPA 填充开启。结果均取自原生 VM 结果页截图并逐张确认，不是估算值；完整截图、子项与设置见 [实机跑分记录](docs/JBENCHMARK.md)、[首轮结构化数据](docs/updates/2026-12-18-opt/optimized-results.json) 与 [第二轮结构化数据](docs/updates/2026-12-18-opt2/optimized-results.json)。

| 基准 | 版本 | 基线（0.5.68） | 首轮优化 | 第二轮优化（2026-12-18） |
| --- | --- | --- | --- | --- |
| JBenchmark 1 | 1.1.1 | 2061 | 2069 | **2022** |
| JBenchmark 2 | 2.1.1 | 212 | 218 | **236** |
| JBenchmark 3D | 3.1.0 | HQ 135 / LQ 193 | HQ 132 / LQ 193 | **HQ 149 / LQ 221** |
| JBenchmark HD | 4.0.3 | 平滑 18,260/s、纹理 17,370/s、Gaming 73 | 平滑 25,845/s、纹理 24,427/s、Gaming 76 | **平滑 23,382/s、纹理 23,418/s、Gaming 81（2.7 fps）** |

2026-12-18 第二轮最终固件为 nano_j2me 0.5.68 加四个本地核心提交 `c980a40f`、`bbce0536`、`6d3f1298`、`7be7d102`（当时尚未推送）。第二轮子项：JBenchmark 1 为 Text 429、2D Shapes 427、3D Shapes 342、Fill Rate 205；JBenchmark 2 为 Image manipulation 118、Text 282、Sprites 567、3D Transform 90；JBenchmark 3D 为 17,104 triangles/s、3,184 KTexels/s；JBenchmark HD 为双线性 92%、子像素透视 99%、三线性 Failed/Not supported、Z-buffer Failure (7 bit)、Fill rate Failed，复测为平滑 23,379/s、纹理 23,417/s、Gaming 81。JBenchmark 1 的 3D Shapes/Fill Rate 与 JBenchmark 2 的 Image manipulation 存在跨轮读数波动，表中按各轮结果页如实记录。

固定夹具对照（JIT 关闭）：CPU 5.528 s→4.856 s→4.729 s；drawRGB 640 次 alpha=0 3.600 s→2.640 s→2.322 s、alpha=1 4.480 s→2.742 s；M3G 四阶段 23.078 s→18.034 s→12.342 s；FramePipelineBench 9.892 s→9.112 s→8.798 s（present_us 2.464 s→1.716 s→1.397 s）。JIT 开启时固定 CPU 夹具 3.100 s、混合内核 402 ms→31 ms；JBenchmark 1 为 1967、JBenchmark 2 为 295（3D Transform 90→284）。JIT 默认仍关闭，`jit on` 可在菜单启用。HD 的 Fill rate Failed、三线性过滤和 Z-buffer 7 bit 等兼容性限制保留。

2026-12-19 固件更新（6,509,904 字节，SHA-256 `3c20ff5bcbffa865daadba982a4dcabdcf0917921f7da7ff2254ba010edec5ab`）新增主菜单设置界面、PPA 缩放/CPU 精确最近邻缩放开关，并吸收上游 JIT probe-mask 刷新与图像解码/HD 过滤优化；上表 JBenchmark 仍是 2026-12-18 第二轮固件（`9a9451...`）数据，未与新固件混用。2026-12-19 固定夹具（CPU 精确缩放，JIT 关）：CPU 4.629 s、FramePipelineBench 8.736 s、M3G 12.250 s；PPA 缩放模式下 `perf-cpu` 4.499 s（present 0.411 s，fit 视图为硬件可达的 315×420），详见 [2026-12-19 优化记录](docs/updates/2026-12-19-opt3/result.txt)。

### 实机画面示例

![ESP32-S31-Korvo-1 运行家园6](docs/images/device-home6-20261218.jpg)

2026-12-18 用户提供的实拍画面：ESP32-S31-Korvo-1 运行《家园6之革命完美汉化版_索爱 K790系列(240x320)》，MAX SIZE 缩放、音量 40、FPS 叠加显示，画面约 17.0 FPS。

## 获取与编译

首次克隆时一并取得子模块：

```sh
git clone --recurse-submodules https://github.com/lucinhu/esp32s31-korvo-nano-j2me.git
cd esp32s31-korvo-nano-j2me
```

已有主仓库检出后初始化核心：

```sh
git submodule update --init --recursive
```

需要支持 **esp32s31** 的 ESP-IDF，本机使用 `/home/lucinhu/esp/esp-idf/esp-idf-main`（IDF 6.3 开发版，当前解析版本 6.3.0）。这不是 ESP32-S3 工程。

```sh
bash tools/idf.sh build
bash tools/idf.sh -p /dev/ttyUSB1 -b 2000000 flash
bash tools/idf.sh -p /dev/ttyUSB1 -b 2000000 j2me-flash
bash tools/idf.sh -p /dev/ttyUSB1 -b 115200 monitor
```

烧录速率为 **2000000**，固件控制台为 **115200**。其他机器通过 `KORVO_IDF_PATH=/path/to/esp-idf` 指定工具链，或自行激活 IDF 后直接运行 `idf.py`。

工程包含 `sdkconfig`、默认配置和 Board Manager 生成文件。LCD/SD/音频 GPIO 与参考工程一致。16 MiB Flash 的应用分区为 8 MiB；`j2me` FAT 分区从 `0x810000` 开始，大小为 `0x7f0000`（8128 KiB），使用磨损均衡。关闭 JIT 时 Java 堆为 10 MiB，帧缓冲和大块数据使用 PSRAM，代码和静态资源保留在 Flash。启用 JIT 时，从这 10 MiB 中预留引擎元数据和可执行映射池的空间。当前 mapped 模式的 Java 堆为 9572 KiB，internal 和 probe 模式为 9836 KiB。这样能给大型资源加载保留更多连续 PSRAM，接近堆上限的游戏宜关闭 JIT。

VM 最多将两块 Java 操作数栈放入片内私有池，每块预算 34 KiB，保留至少 128 KiB 给驱动和音频。启用片内 JIT 时再为代码多留 32 KiB。空间不足的栈回退到 PSRAM。CPU 320 MHz，PSRAM 250 MHz，沿用参考配置。

`j2me-flash` **重写整个游戏分区及其中存档**，仅用于首次写入或主动更换测试镜像。后续更新固件使用 `flash` 或 `app-flash`，不会重写游戏分区。运行时挂载失败不会自动格式化。

将本机游戏目录打包到 Flash 镜像：

```sh
python3 tools/prepare_flash_games.py /home/lucinhu/Documents/game-roms/jar
bash tools/idf.sh build
bash tools/idf.sh -p /dev/ttyUSB1 -b 2000000 j2me-flash
```

JAR 原文件不修改，也不纳入主仓库；`flash_data/games-manifest.json` 记录原文件名、Flash 文件名、大小和 SHA-256。为兼容 IDF FAT 镜像工具，磁盘名称使用内容哈希，`titles.tsv` 保留中文显示名称。初始镜像的六款测试游戏合计 5,189,962 字节；后续通过串口追加的游戏见 [升级与游戏测试记录](docs/UPSTREAM_GAMES.md)。每次构建根据本机 `flash_data` 生成 FAT 镜像；未准备外部游戏时仍可运行内置演示。

修改板级 YAML 后可重新生成：

```sh
bash tools/idf.sh bmgr -b esp32_s31_korvo1
bash tools/idf.sh build
```

## 游戏和操作

SD 卡使用 FAT 文件系统，扫描下列目录的 `.jar` 文件（不递归，最多 63 个外部 JAR）：

```text
/sdcard/game.jar
/sdcard/roms/j2me/game.jar
/sdcard/j2me/game.jar
/sdcard/j2me/rms/<游戏路径CRC32>/    每款游戏独立的 RMS 存档
/sdcard/j2me/files/                 FileConnection 文件根目录
/flash/games/game.jar              Flash 镜像中的游戏
/flash/j2me/game.jar               串口上传的游戏
/flash/j2me/rms/<游戏路径CRC32>/     无 SD 卡时的 RMS 存档
/flash/j2me/files/                  无 SD 卡时的 FileConnection 根目录
```

启动显示游戏列表。第 0 项是内置硬件演示，无需额外 JAR。点击游戏启动；PREV/NEXT 翻页，RES 切换 240×320、176×208、128×160、320×240，RESCAN 重新扫描文件。修改分辨率在下次启动游戏时生效，固定分辨率游戏应选择对应尺寸。

游戏画面位于中央 392×432 区域。首次启动默认 `MAX SIZE`，Pixel Perfect 关闭。`PIXEL ON` 按最大可容纳的整数倍居中显示：240×320 和 320×240 为 1 倍，176×208 和 128×160 为 2 倍。点击菜单右下角或游戏顶部的缩放按钮切换为 `MAX SIZE`，按比例放大至可用区域的最大尺寸，例如 240×320 显示为 324×432；再次点击恢复整数倍。游戏中可即时切换，不重启 MIDlet，设置写入 NVS，跨游戏和重启均保留；串口对应 `scale pixel` / `scale fit`。游戏界面底部不再显示分辨率文字；顶部保留游戏标题、MENU、缩放与 FPS 开关。界面使用深色底与青绿色强调色。左侧方向键显示四个对应朝向的三角形，中间按键为 FIRE，并提供 A/B/C/D 和左软键；右侧提供完整数字键盘、右软键与 CLEAR。按下与释放会立即更新对应按键的高亮状态，音量区显示当前数值。支持同时按多个触摸键；触摸游戏画面会转换为游戏坐标下的指针事件。VOL-/VOL+ 调节音量，顶部 MENU 结束游戏并返回列表，退出时调用 MIDlet 的 `destroyApp()` 保存 RMS。

右上角 **FPS OFF / FPS ON** 在列表和游戏中均可点击。首次启动默认关闭，开启后在游戏左上角每半秒显示实际画面更新次数/秒；重复提交但未改变画面的帧不计入。因此菜单静止时可以为 0，读数不等于 LCD 刷新率或 VM 调度帧率。关闭立即恢复被遮住的画面；选择会保存到 NVS，重启后恢复。

分辨率、音量、FPS、缩放模式、JIT 执行模式及代码内存选项会自动保存到 NVS，重启恢复；未改变的设置不重复写入。串口 `settings` 查看当前值，菜单下 `reboot` 可验证恢复。首次启动为 240×320、音量 70、FPS 关闭、最大尺寸缩放、JIT 关闭及 mapped 代码内存。

主菜单顶部 `SETUP` 进入触摸设置界面：`PARALLEL`、`SIMD`、`PPA FILL`、`PPA SCALE`、`JIT`、`JIT MEMORY`、`SCALE`、`RESOLUTION`、`FPS OVERLAY` 与 `VOLUME -/+`，改动立即保存，`BACK` 返回；截图见 [设置界面记录](docs/updates/2026-12-19-opt3/result.txt)。`PPA SCALE` 在 CPU 精确最近邻缩放（默认，`ppascale off`）与 PPA SRM 硬件缩放（`ppascale on`）之间切换。PPA 缩放系数只有 1/16 步进且使用插值，不保证与最近邻逐像素一致；`fit` 模式选用视野内最大硬件可达比例（240×320 时为 315×420，而非 CPU 模式的 324×432）。串口可用 `ppascale [on/off]`、`setup [close]` 与 `tap X Y` 控制或验证界面。

虚拟键盘和串口按键支持 MIDP 的 `keyRepeated`。按住约 450 毫秒后开始连发，间隔约 100 毫秒，左右软键除外。松开或退出游戏时停止，慢帧后不会补发积压事件。

游戏的 Form 菜单和结果页支持焦点跟随滚动；超过一屏的单项文字可用上下键逐段查看，触摸选择使用滚动后的坐标。长文本按实际宽度换行，多行标签和图片参与高度计算，内容不会覆盖标题与软键栏。进度条不会再吞掉上下键。可用 `python3 tools/build_parallel_fixture.py --kind form` 生成长表单演示 JAR。

默认设备身份为核心自带的 `nokia6230` 档案。PCM/WAV、Espressif 组件解码的音频，以及内置 GM 或官方 MIDI 库的合成输出，经重采样转换为 48 kHz 立体声，再送入 ES8389；`playTone` 使用板级音调输出。网络、蓝牙、相机及传感器后端没有在本适配中实现。游戏兼容性取决于上游 VM 和类库，支持的 API 不等于每款游戏都可正常游玩。

## Espressif 图片与音频组件

依赖由 `main/idf_component.yml` 声明，正常构建自动下载，版本与哈希记录在 `dependencies.lock`。适配使用上游公开的 `nj_port.install_codecs` 和 `audio_decode` 接口，代码放在主工程：

| 组件 | 接入用途 |
| --- | --- |
| [`espressif/esp_new_jpeg ^1.0.2`](https://components.espressif.com/components/espressif/esp_new_jpeg/versions/1.0.2/readme) | 优先解码 baseline JPEG；默认输出 MIDP 所需的 ARGB8888，原生调用可显式请求 RGB565/RGB888。官方解码器拒绝时尝试核心软件解码器，保留 CMYK 等兼容路径；不支持渐进式 JPEG |
| [`espressif/libpng ^1.6.59`](https://components.espressif.com/components/espressif/libpng/versions/1.6.59~1/readme) | PNG 解码为 ARGB8888，保留透明度，支持调色板、灰度、16 位输入及 Adam7；与核心一样容许游戏修改调色板后留下的旧 CRC |
| [`espressif/esp_audio_codec ^2.7.0`](https://components.espressif.com/components/espressif/esp_audio_codec/versions/2.7.0/readme) | 通过 Simple Decoder 接入 MP3、AAC/ADTS、AMR-NB/WB、FLAC、M4A，以及核心 PCM 读取器未处理的 WAV；接受 4–96 kHz、单/双声道、16 位 PCM 输出；2.7.0 修复多项解码边界与长度检查 |
| [`espressif/esp_midi ^1.2.0`](https://components.espressif.com/components/espressif/esp_midi/versions/1.2.0/readme) | 通过 `nj_port.midi_*` 接入 SMF 解析与合成；在 Core 1 输出 22,050 Hz 单声道 PCM，接入已有音频队列；1.2.0 增强损坏 MIDI/SoundFont 校验与运行中关闭保护 |
| [`espressif/freetype ^2.15.0`](https://components.espressif.com/components/espressif/freetype/versions/2.15.0/readme) | 为六个 MIDP 字体槽提供 8 位抗锯齿字形；默认嵌入覆盖 GB2312 和 Latin-1 的 Noto 中文子集，保留核心位图字形作为缺字回退 |
| [`espressif/zlib ^1.4.0`](https://components.espressif.com/components/espressif/zlib/versions/1.4.0/readme) | 通过 `inflate_raw` 解压 JAR 内的类与资源，通过 `inflate` 解压 M3G 的 zlib 数据流；检查输入输出长度，工作缓冲使用 PSRAM |
| `espressif/esp_codec_dev ~1.5` | 继续负责 ES8389 硬件音频输出（锁定 1.5.11） |

本次同步同时将 `esp_board_manager` 更新至 0.5.15、`esp_lcd_touch` 更新至 1.2.1、`esp_lcd_touch_gt1151` 更新至 1.1.1、`esp_new_jpeg` 保持 1.0.2、`led_strip` 更新至 3.1.1；`dependencies.lock` 记录全部版本与哈希，可用 `bash tools/idf.sh update-dependencies` 重新解析。`CONFIG_ZLIB_PREFER_PSRAM=y` 已随 zlib 1.4.0 写入 sdkconfig。

PNG 的工作内存与输出图像使用 VM 分配回调，JPEG 输出和适配层缓冲也使用这些回调，退出时按核心约定回收；官方二进制库自行管理内部工作内存。图片上限为 4,194,304 像素，JPEG 输出满足 16 字节对齐要求。音频回调按核心约定解码两次：首次计算完整 PCM 大小，第二次写入 VM 提供的缓冲区；每次均关闭解码句柄。完整 PCM 上限为 Java 堆配置的一半，当前为 3 MiB，长 MP3/AAC 等音频仍受这个接口及可用 Java 堆限制。PCM 重采样沿用现有实现。

MIDI 使用独立播放任务进行流式合成，无需预先展开为完整 PCM。提供暂停/恢复、循环、音量、播放位置和重新合成快进式跳转；退出时等待播放任务结束后释放句柄。每个板级 MIDI 输入上限为 512 KiB，支持格式 0/1、最多 64 轨。板级无法打开的文件交给核心合成器。板级输出同时播放一个 MIDI Player，启动另一个会停止前一个的输出。适配层合并轨道时按速度事件和最后一轨的结束时间计算 MMAPI 总时长。无法表示的时长仍返回未知。MIDIControl 单事件交由核心接管。

官方 SDK 只处理第一轨。平台先把格式 1 的各轨按绝对 tick 合并为格式 0，保留 tempo、控制事件和每轨 running status，避免《孤岛余生2》这类第一轨只有速度信息的游戏无声。另对 `esp_midi` 的 Note Off 入口增加保护：已经耗尽采样或没有对应活动音符时直接忽略，避免库在循环音符池中无限查找，造成播放中断和退出卡住；正常音符仍使用 SDK 的 RELEASE 路径。该保护在 1.2.0 上继续保留并参与编译链接。

实机验证同时修复了核心 `nj_lib_media.c` 的短 PCM 生命周期问题：设备在 `Player.start()` 中接受全部样本后，Player 仍需进入帧泵，才能关闭 PCM 并发出 `endOfMedia`。该通用修复已包含在子模块的 `main` 中。JPEG 的默认 ARGB8888 输出则在主工程中适配，避免 MIDP 按 Java `int[]` 复制 RGB565 数据。

默认使用 nano_j2me 的原创 GM 音源。构建时由 Python 3.8+ 标准库根据项目内的振荡器、谐波、滤波和鼓膜模型生成 91 份波形，覆盖 128 个旋律乐器和第 10 通道的 61 个打击乐键（27–87）。旋律音色用六档波表抑制高音混叠，预设颤音在起音 250 毫秒后渐入。程序从映射 Flash 读取波形，最多 128 层同时发声，使用 32 位累加和软限幅。旋律持续音支持循环，支持延音踏板、弯音、调制、声像、音量和表情。板端流式输出 22,050 Hz 单声道，每块 256 帧。桌面核心保留 44,100 Hz、声像立体声和混响、合唱发送。音色生成器、参数、波形和新增适配代码的许可见 [MIT 声明](LICENSE-MIDI)及[核心音源说明](third_party/nano_j2me/docs/GM_BANK.md)。

将自己的 SF2 放在 `/sdcard/j2me/soundfont.sf2` 或 `/flash/j2me/soundfont.sf2` 后，下次创建 MIDI Player 时优先加载，SD 优先。外部 SF2 继续走 SDK，文件上限 32 MiB，单个音符源样本和转换后样本各上限 512 KiB，活动样本预算合计 2 MiB。无有效 SF2 时使用内置音源。构建时传 `-DKORVO_GM_BANK=OFF` 可省去约 1.11 MiB 波形数据，此时采用原来的 32 组谐波参数与 SDK 缓存，单个内置旋律音符最长 4 秒。内置 GM 流式合成不受这个上限约束。

用 `python3 tools/build_perf_fixtures.py --midi song.mid` 可生成只播放该曲的测试程序 `build/performance/fixtures/perf-song.jar`。也支持[从本地 JAR 读取指定偏移的 MIDI](docs/updates/2026-12-19-opt7/result.md#复测其他曲目)。串口 `MIDI_GM` 显示发音数、同时发声层数峰值、抢占、限幅和控制事件数。SDK 路径下 `MIDI_NOTES` 记录样本加载请求、成功、失败和超出缓存预算的次数，`MIDI_CACHE` 记录复用情况和峰值字节数。串口 `MIDI_SIGNAL` 和 `MIDI_PCM` 输出合成后的非零样本数、峰值与平均绝对幅度。`raw_full_scale` 记录音量处理前到达 16 位正负端点的样本数，`AUDIO_DETAIL underruns` 记录输出队列欠载次数。

2026-10-23 的组件烧录、媒体回归及 MIDI 静音修复见 [实机验证记录](docs/ESPRESSIF_MEDIA.md)。

FreeType 字体占约 2.1 MiB Flash，覆盖 GB2312 简体字、Big5 常用繁体字及符号，共 9,833 个字符；内存分配和有界字形缓存使用 PSRAM。小、中、大字号使用 12/15/19 像素 em，行高和基线按字形范围计算，并为粗体保留余量；测量与绘制使用相同字符宽度。默认字体来自 Noto Sans CJK SC，子集及许可见 [assets/fonts](assets/fonts/README.md)，正常构建无需 fontTools。[仙剑 2008 提示页修复](docs/PAL2008.md) 说明繁体字缺失和软键操作，[字号调整](docs/FONT_SIZE.md) 说明放大效果与验证。需要其他字体时用 `bash tools/idf.sh -B build-media -D KORVO_FONT_FILE=/absolute/path/to/font.ttf build` 指定。

VM 在 Core 0 上调用音频解码，默认关闭 `CONFIG_ESP_AUDIO_CODEC_S31_USE_ASM`，使用官方 S31 C 库；启用 PIE 汇编库须将解码工作移至 Core 1，当前代码会在编译时阻止错误配置。

遇到 JAR 打开后立即退回菜单，可从串口检查是否出现 `cannot read the JAR`。2026-11-11 恢复了 13 份旧 JAR 和一份缓存的 FAT 簇链，25 份文件 JAR 均通过启动检查；原始数据和大字体固件保留，过程、验证边界及另行发现的俄罗斯方块中断栈重启问题见 [存储恢复记录](docs/JAR_RECOVERY.md)。

[`gmf_core`](https://components.espressif.com/components/espressif/gmf_core/versions/1.1.0/readme) 提供流水线基础设施；后续需要统一音频流水线、音效或重采样时，可接入 [`gmf_audio`](https://components.espressif.com/components/espressif/gmf_audio/versions/1.1.0/readme)。[`gmf_ai_audio`](https://components.espressif.com/components/espressif/gmf_ai_audio/versions/1.1.1/readme) 面向语音唤醒、命令识别、AEC 等麦克风处理，当前游戏播放链路不引入这些依赖。

宿主适配测试使用真实 libpng、组件中同版本的 FreeType 源码、zlib 和 VM 注册表；ESP 专用 JPEG、音频、MIDI/SF2 二进制库使用 SDK 接口替身，以宿主线程模拟播放任务，验证缓冲区、生命周期及错误处理，不代表实机解码或音质验证。需先执行一次 IDF 构建下载组件，并安装宿主 libpng 开发文件：

```sh
python3 third_party/nano_j2me/tests/gen_lcdui_fixture.py
cmake -S tests/media -B build-media-host -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build-media-host -j 3
ctest --test-dir build-media-host --output-on-failure
```

另可运行 `python3 tools/game_midi.py /path/to/jars --player build-media-host/korvo_gm_test --output build/midi-check.json`。工具在本地扫描 JAR 内的 SMF，去重并调用同一套板端混音器。报告保留来源、偏移、音符数、峰值、抢占和静音情况，临时 MIDI 文件在程序结束后清理。此检查不涵盖游戏自行解包的压缩或加密资源。

实机媒体夹具覆盖 PNG 透明度/调色板、奇数尺寸 JPEG、CMYK 回退、WAV/MP3/AAC/AMR-NB/AMR-WB/MIDI，以及 MIDI 暂停、跳转和循环：

```sh
python3 tools/build_media_fixture.py
```

输出位于 `build-media/validation`，生成需要 JDK、ffmpeg 和 Pillow；`midi-audition.jar` 先播放 WAV 参考音，再循环播放 60 秒 C4/E4/G4 MIDI，便于扬声器试听。重新配置宿主测试后还会加入短 PCM 结束事件的端到端回归。`tools/media_board_session.py` 使用 IDF Python 环境，在同一串口连接内执行烧录与测试，并排除同一设备节点上的其他普通串口进程；USB 重连后需要重新建立连接。

AMR 夹具使用真实编码的有声素材，来源、信号指标和重新生成方法见 [测试素材说明](tests/media/fixtures/README.md)。构建 JAR 时会用 ffmpeg 独立解码，并检查这些应当有声的素材的峰值与 RMS，拒绝静音测试数据。`amr-audition.jar` 约 19 KiB，以 MP3 作人声对照，交替播放同一句话的 AMR-NB 和 AMR-WB，共四轮；普通构建使用已保存的素材，无需安装 AMR 编码库。

## 串口诊断与传送 JAR

使用 IDF Python 环境中的 Python，安装 `pyserial`；截图另需 Pillow。`tools/idf.sh monitor` 与诊断工具不能同时占用串口。

```sh
python tools/serial_console.py --port /dev/ttyUSB1 command help
python tools/serial_console.py --port /dev/ttyUSB1 command list
python tools/serial_console.py --port /dev/ttyUSB1 command 'res 240 320'
python tools/serial_console.py --port /dev/ttyUSB1 command 'run 1'
python tools/serial_console.py --port /dev/ttyUSB1 command 'key fire down'
python tools/serial_console.py --port /dev/ttyUSB1 command 'key fire up'
python tools/serial_console.py --port /dev/ttyUSB1 command stop
python tools/serial_console.py --port /dev/ttyUSB1 command stats
python tools/serial_console.py --port /dev/ttyUSB1 command storage
python tools/serial_console.py --port /dev/ttyUSB1 command 'fps on'
python tools/serial_console.py --port /dev/ttyUSB1 command 'fps off'
python tools/serial_console.py --port /dev/ttyUSB1 shot build/menu.png
python tools/serial_console.py --port /dev/ttyUSB1 shot build/game.png --game --fast
python tools/serial_console.py --port /dev/ttyUSB1 shot build/full-lcd.png --full --fast
python tools/serial_console.py --port /dev/ttyUSB1 upload /path/to/game.jar --fast
python tools/serial_console.py --port /dev/ttyUSB1 smoke
```

上传仅在游戏列表界面可用，目标是 `/flash/j2me/文件名.jar`，有 SD 卡时优先使用 `/sdcard/j2me/文件名.jar`。RMS 和 FileConnection 也优先使用 SD 卡，否则使用 Flash。通过分块 ACK 和 CRC32 校验完成后才将 `.part` 文件重命名；拒绝覆盖已有 JAR。支持 UTF-8 中文文件名；`--fast` 在传输期间切至 2000000，结束后恢复 115200，省略则使用控制台速率。`storage` 查看容量，上传前预留 256 KiB 给存档及文件系统。最大文件大小 8 MiB，实际可运行大小还受剩余存储、VM 堆和资源占用限制。

2026-11-10 已向当前设备的 Flash 追加《仙剑奇侠传完美版》《帝国时代2》《帝国时代III》《远古帝国2》《波斯王子：时之沙》《俄罗斯方块》《贪吃蛇》《魂斗罗4》《3D滚球》，合计约 1.88 MiB；来源及哈希见 [清单](docs/updates/2026-11-10/classic-games.json)。随后按用户指定写入《3D版田园物语》《模拟人生3》《合金弹头4（完美汉化）》《帝国时代3-亚洲王朝》《孢子生命起源》《仙剑奇侠传(2008)》《鲁宾逊漂流记》，合计 4,755,644 字节；为此移除了初始六款旧测试游戏的 JAR，保留 RMS 存档，原有九款经典游戏保留。实际安装、删除文件、大小和哈希见 [新游戏清单](docs/updates/2026-11-10-dualcore/requested-games.json)。三款原有 `[APP]` 3D 游戏也存储在固件 Flash 中。游戏 JAR 留在用户本机和设备上，GitHub 仅保存清单。

串口也可直接输入 `demo 90` / `run 1 300`，运行指定帧数后返回菜单；省略帧数持续运行。`pointer down 100 140`、`pointer move 110 140`、`pointer up 110 140` 可检查指针。`shot` 导出缩小的 LCD 帧缓冲，`shot game` 导出游戏原始 RGB565 缓冲（不含 FPS）；`shot full` 导出含按键和 FPS 的完整 800×480 LCD；这是内存画面采集，不是屏幕实拍。

当前 USB-UART 在 2 Mbaud 截图时仍偶发丢数据，工具会检测不完整行并回退至 115200；回退后的完整 LCD 截图约需 134 秒。截图会暂停 VM，测 FPS 时请直接读取屏幕叠加或使用 `command fps`，不要在采样期间截图。

内置 `KorvoDemo` 覆盖 Java 线程、动画、中文绘制、按键、指针、音调、RMS。`smoke` 检查三轮加载/运行/销毁后 PSRAM 是否稳定，并检查串口输入是否到达 MIDlet。演示 JAR 已包含在仓库，正常编译无需 JDK；修改演示后可用 JDK 重新生成：

```sh
bash tools/build_demo.sh
```

## 核心升级和代码位置

```sh
git -C third_party/nano_j2me status --short   # 应无输出
git submodule update --remote -- third_party/nano_j2me
bash tools/idf.sh build
python tools/serial_console.py --port /dev/ttyUSB1 smoke
git add third_party/nano_j2me
```

本地核心优化已合入 nano-j2me 的 `main`；递归克隆按主仓库记录的提交恢复，`--remote` 获取该分支的后续更新。升级前保存主工程改动。升级后重新烧录测试；上游接口和源码清单变化可能需要更新主工程的组件集成，不能假定任意新提交都已验证。

| 路径 | 用途 |
| --- | --- |
| `components/nano_j2me/CMakeLists.txt` | 外部编译核心、嵌入式内存参数；不使用上游通用 SPI 屏驱动 |
| `components/esp32_s31_korvo1` | 原板级 YAML 和 GT1151 初始化入口 |
| `components/gen_bmgr_codes` | Board Manager 生成的设备、外设配置 |
| `main/korvo_board.c` | RGB 帧缓冲、触摸、SD、ES8389 和异步音频队列 |
| `main/korvo_port.c` | `nj_port` 回调、PSRAM、RGB565 缩放、文件与时钟 |
| `main/korvo_image.c`、`main/korvo_media.c` | Espressif PNG/JPEG 图片提供器与音频解码回调 |
| `main/korvo_midi.c`、`main/korvo_midi_file.c`、`main/korvo_gm.c`、`main/korvo_voice.c`、`main/korvo_soundfont.c` | MIDI 播放、轨道合并与计时、内置合成和 SF2 加载 |
| `main/korvo_font.c`、`main/korvo_inflate.c` | FreeType 字形与 zlib 解压适配 |
| `main/main.c` | 游戏列表、虚拟按键、串口命令、VM 生命周期 |
| `tests/midlet/KorvoDemo.java` | 内置演示源代码 |
| `tools/serial_console.py` | 上传、截图与板上回归测试 |

核心的 MIT 许可见 `third_party/nano_j2me/LICENSE`。显示及音频板级参数、5×7 界面字体、流式重采样函数沿用用户提供的参考工程。

实机结果和兼容性边界见 [验证记录](docs/VALIDATION.md)。

## 性能与音频

显示端使用坐标表和内部 RAM 行缓冲进行整数倍最近邻缩放，保持 RGB565 像素结果；跳过重复画面，仅同步变化区域。RGB LCD 由 GDMA 持续扫描，使用两个 PSRAM 帧缓冲和 64 字节突发；提交后等待驱动的帧缓冲释放事件，再用 PPA/DMA 把脏矩形同步到释放的缓冲区，避免改写正在扫描的画面。PPA 无法使用时回退到 CPU 复制；不会在等待超时后复用扫描中的缓冲区。`display` 查看提交、完成、DMA/CPU 同步和超时计数，菜单下可用 `displaytest 90` 检查 90 次局部更新后两块完整帧缓冲的一致性。解释器热循环由主工程链接脚本放入 IRAM，子模块无需添加任何属性或补丁。内部 RAM 常用小块预算为 96 KiB，栈尺寸分配可用至 160 KiB，分配前检查驱动余量；失败自动使用 PSRAM。

启动时用已知像素验证 PPA 的 ARGB8888 到 RGB565 转换。检查通过后，连续且不需要混合的大块 `drawRGB` 由 PPA 转换完整缓存行，CPU 处理首尾。加速失败时回退到原有路径。串口 `SIMD` 行的 `ppa_blits` 显示成功次数。

大块 3D 像素绘制分到两个核心，大块不透明填充可以使用 Core 1 的 128 位 SIMD；Java VM 和 GC 留在 Core 0。屏幕脏区同步优先直接使用二维 DMA，保留 PPA/CPU 回退；PPA 的整数缩放会先做像素等价检查。`parallel on/off`、`simd on/off`、`ppafill on/off` 在菜单下选择加速路径，设置写入 NVS。适用范围和实测对照见 [双核与硬件加速记录](docs/DUALCORE.md)。

音频在第二个 CPU 核心上异步输出，缓存 codec 音量设置；PCM 按实际队列容量完整分包，允许 MIDI 启动时的首批突发数据，普通 PCM 和 MIDI 的后续补充目标分别约为 160 和 210 毫秒。播放结束排空队列，退出游戏中断输出；空缓冲用静音填充，音调使用带短淡入淡出的正弦波。重采样消除每个声道的 64 位除法，结果与原算法逐样本一致。

初始核心的实测数据见 [性能记录](docs/PERFORMANCE.md)，当前 JIT 分支见 [缓存修复记录](third_party/nano_j2me/docs/JIT_CACHE_LOOKUP.md)，历史 2D/3D 测试见 [c6b1595 记录](docs/JIT_C6B1595.md)，`fe974fc` 数据见 [旧版记录](docs/LATEST_3D.md)，此前 FPS 开关验证见 [升级与游戏测试记录](docs/UPSTREAM_GAMES.md)。`bench INDEX FRAMES [keys]` 使用独立临时 RMS 目录，不改正常游戏存档；按键脚本名称采用上游格式，例如 `30:fire,90:soft1,150:5`。日志中的 `PERF` 区分画面提交次数与实际更新次数，并检查最终缩放画面和内存回收。

本次更新后，`bench` 结束会清理本次创建的临时 RMS；正常存档和历史诊断目录均保留。帧脚本支持显式保持按键，例如 `30:right:down,90:right:up`，供轮询输入的游戏使用。

```sh
python3 tools/build_perf_fixtures.py
python3 tools/serial_console.py upload build/performance/fixtures/perf-cpu.jar
python3 tools/serial_console.py upload build/performance/fixtures/perf-render2.jar
python3 tools/serial_console.py upload build/performance/fixtures/perf-audio.jar
python3 tools/benchmark.py build/performance/results.json
```

上传拒绝覆盖已存在的同名 JAR；重复测试可直接运行最后一条命令。CMake 参数 `KORVO_FAST_RENDER`、`KORVO_INTERNAL_HOT_DATA`、`KORVO_AUDIO_IMPROVED` 默认均为 `ON`，可用 `tools/idf.sh -D参数=OFF build` 单独关闭以排查。解释器使用 switch 分发，实验选项 `KORVO_THREADED_DISPATCH` 保持 `OFF`。当前上游新增的融合指令在本板固定计算测试中较慢，`KORVO_SUPERINSTR` 默认 `OFF`；可单独开启后测量。

### RV32 JIT

本轮执行内存修复、缓存重构及 240×320 对照数据见 [优化记录](docs/JIT_EXEC_POOL_20261026.txt)。

当前子模块包含上游的 RV32 JIT，主工程通过 `KORVO_JIT` 编译选项接入。编译支持默认开启，首次启动时关闭；在菜单发送 `jit on` 可对具体游戏启用。2026-12-18 将 j2me 任务栈从 32 KiB 增至 64 KiB，修复首次 JIT 编译/发射时栈溢出（原先会触发 Core 0 Stack protection fault）；最终固件实测固定 CPU 夹具 5.528 s→3.109 s、混合内核 397 ms→30 ms、JBenchmark 2 从 218 提升到 287，JBenchmark 1 为 2039（关闭时 2069），家园6 场景未见明确提升，因此仍默认关闭。不同游戏中解释器、原生图形与热点管理的比例不同，不能把计算内核的提速直接换算成游戏帧率。旧版测量保留在 [历史测试记录](docs/JIT_C6B1595.md)。

适配层默认使用独立的 256 KiB 可执行映射池：数据分配只负责持有物理页，机器码写入和调用使用可执行映射。提交时先写回数据缓存，再失效对应指令缓存并执行指令同步；启动自检验证同一地址先返回 42、改写后返回 43。每块代码独占完整缓存行，分配表与机器码分离，退出 VM 后回收映射和整个池；关闭 JIT 或仅探测热点时不会创建代码池。保留 `jit memory internal` 原有 32 KiB 路径供受控对照，`jit memory mapped` 恢复默认路径，均须在菜单切换。

本工程的 JIT 配置为 1024 个代码槽、4 路关联、1024 个方法记录、256 KiB 热点状态空间，普通块至少包含 8 条字节码；有调度预算限制的循环仍可单独编译。对应 CMake 参数为 `KORVO_JIT_CACHE_ENTRIES`、`KORVO_JIT_CACHE_WAYS`、`KORVO_JIT_METHOD_ENTRIES`、`KORVO_JIT_METHOD_ARENA_BYTES`、`KORVO_JIT_MIN_BLOCK_INSNS`。这些是本工程配置，上游默认容量保持不变。方法切换使用索引查找，较大的槽号和映射偏移使用相应位宽，避免扩大容量后截断。完整开启时还会占用约 383 KiB 元数据；内存不足会回退到解释执行。

SDK 的 `CONFIG_ESP_SYSTEM_MEMPROT=y` 禁止从堆分配可执行 RAM，本工程为 JIT 设置为 `n`，因此不再启用 SDK 默认的代码只读/数据不可执行分区保护。若需要恢复该保护，应同时关闭 `KORVO_JIT` 并重启设备。

```sh
python tools/serial_console.py --port /dev/ttyUSB1 command 'jit on'   # 在菜单选择，下次游戏生效
python tools/serial_console.py --port /dev/ttyUSB1 command 'jit off'
python tools/serial_console.py --port /dev/ttyUSB1 command 'jit probe' # 只探测热点，不生成/执行机器码
python tools/serial_console.py --port /dev/ttyUSB1 command 'jit memory mapped' # 默认可执行映射
python tools/serial_console.py --port /dev/ttyUSB1 command 'jit memory internal' # 原内存路径，用于对照
python tools/benchmark.py build/jit-on.json --jit on
python tools/benchmark.py build/jit-off.json --jit off
python tools/test_games.py build/jit-games.json --jit on
```

`JIT_BEGIN active=1` 仅表示已安装 JIT；`JIT_STATS executed` 和 `bytecodes` 才证明执行过生成的机器码。`JIT_MEMORY live=0` 与 `JIT_POOL released=1 live=0` 验证退出后代码内存及映射全部释放。`JIT_POOL code_hash` 可比较固定内核生成的机器码，`commit_us` 记录缓存发布耗时。运行器的创建/销毁通过主工程的链接包装调用公开 JIT API，平台接入不依赖运行器补丁；通用 JIT 修改单独保存在优化分支。实测收益与限制见 [升级与游戏测试记录](docs/UPSTREAM_GAMES.md)，源码分析及上游改动建议见 [JIT 修改建议](docs/JIT_REVIEW.md)。

### 无 SD 卡时追加大型 3D 测试游戏

现有 FAT 分区空间不足以容纳三款 3D 游戏时，可选择将原始 JAR 放进应用分区，保留 FAT 中的游戏和存档。此选项默认关闭，不把商业游戏纳入主仓库：

```sh
python tools/prepare_test_games.py /home/lucinhu/Documents/game-roms/jar --output build/test-games
bash tools/idf.sh -DKORVO_TEST_GAME_DIR="$PWD/build/test-games" build
bash tools/idf.sh -p /dev/ttyUSB1 -b 2000000 app-flash
python tools/benchmark.py build/kernels-off.json --only kernels --jit off
python tools/benchmark.py build/kernels-probe.json --only kernels --jit probe
python tools/benchmark.py build/kernels-on.json --only kernels --jit on
```

准备工具为《鬼泣3D》《浴火银河》《3D摩托赛车》建立链接，并编译调用上游原始 `JitPerf` 的 MIDlet 包装。菜单末尾追加带 `[APP]` 的三款游戏和 `JIT FIXED KERNELS`；游戏资源只读，正常运行仍使用独立的可写 RMS。当前 IDF 配置将这些只读资源映射到 PSRAM，会占用约 2 MiB 的额外常驻空间。关闭时使用 `-DKORVO_TEST_GAME_DIR=` 重新构建。

本适配显式管理 `nj_port` 生命周期，在 `nj_run()` 返回后调用 `shutdown`。内置 JAR 通过虚拟只读文件接入，使运行器管理其读取缓冲区；规避当前上游 `jar_data` 借用路径在退出时仍调用 `free()` 的问题，不需要修改核心。

代码池、音频重采样及显示缓冲的独立回归（地址与未定义行为检测）：

```sh
cmake -S tests -B build-adapter-tests -DCMAKE_BUILD_TYPE=Debug
cmake --build build-adapter-tests
ctest --test-dir build-adapter-tests --output-on-failure
```
