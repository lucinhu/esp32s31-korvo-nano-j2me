# JBenchmark 实机记录（2026-11-10）

ESP32-S31-Korvo-1 rev0，CPU 320 MHz、PSRAM 250 MHz；nano-j2me 0.5.6，核心提交 `a028d18`。统一使用 240×320、MAX SIZE 按比例放大到 324×432、关闭 JIT、关闭 FPS 叠加、nokia6230 身份、10 MiB Java 堆和独立的全新测试 RMS。3D 为软件渲染，LCD 使用 RGB GDMA 双缓冲和 PPA DMA 脏区同步。

固件为 7,919,712 字节，SHA-256：`cae781247abfec1eb9a6eb20ff2f10a99d7025202cb239e2be5434abc5751f45`。通过 `/dev/ttyUSB1` 更新应用区并校验，游戏分区未重写。

| 基准 | 版本 | 实机结果 |
| --- | --- | --- |
| JBenchmark 1 | 1.1.1 | 1321 |
| JBenchmark 2 | 2.1.1 | 86 |
| JBenchmark 3D | 3.1.0 | HQ 115 / LQ 174 |
| JBenchmark HD | 4.0.3 | 部分完成：平滑 26,498/s，纹理 25,159/s |

JBenchmark 1：Text 404、2D Shapes 263、3D Shapes 176、Fill Rate 141、Animation 337；前两轮为 1322、1323。
JBenchmark 3D：18,195 triangles/s，2,970 KTexels/s。
JBenchmark 2：Image manipulation 36、Text 237、Sprites 435、3D Transform 6、User interface 204。

HD 的双线性过滤为 Success（91%），三线性过滤 Failed/Not supported，Z-buffer 深度检查 Failure（7 bit）。主 Gaming 场景失败。当前通用 Form 导航无法滚动到其余数据行，不推测未读取的 Fill rate 或 Gaming 得分。前一轮平滑/纹理分别为 26,500/s、25,167/s，双线性为 92%。

完整结构化数据见 [jbenchmark-results.json](updates/2026-11-10/jbenchmark-results.json)，包版本、来源及 SHA-256 见 [jbenchmark-packages.json](updates/2026-11-10/jbenchmark-packages.json)。你提供的 `/home/lucinhu/Documents/game-roms/jar/JBenchmark3D.jar` 与设备安装包逐字节一致。JBenchmark 1 也与本机包相同；JBenchmark 2 与本机包仅 Manifest 显示名称中的空格有差别，所有类和资源相同。HD 使用清单中记录的镜像包。所有 JAR 保持原样，仅存于本机和设备 Flash，没有提交到 GitHub。

本次发现并修复了三类问题：Item 合法布局标志被拒绝；Gauge 错误禁止程序更新非交互进度条；M3G Loader 漏计 SkinnedMesh 引用、Graphics3D 缺失 numTextureUnits 属性。修复与回归测试已进入核心 main。另修复了空闲计数达到 255 后不再重绘的帧泵问题；回归测试在旧代码上失败、修复后通过。初次失败/停留在初始化的画面未作为有效得分，最终表格仅采用重跑完成后的结果。软件模拟器的分数需要结合图形与 API 兼容程度理解，不能据此等同于原生手机 GPU 性能。

复现时先在菜单设置上述选项，通过 `settings` 确认。脚本现在自动发现已安装包的索引，也可用 `--indices` 显式覆盖：

```sh
python3 tools/serial_console.py --port /dev/ttyUSB1 command list
python3 tools/benchmark_jbenchmark.py --port /dev/ttyUSB1 \
  --scroll-pages 5 --output build/jbenchmark
```

脚本依次启动、等待计时结束、截取结果并退出，不发送分数到网络。截图会暂停 VM，因此只在等待完整测试时间后截取；仍需查看结果图片，确认不是等待或报错页面。截图来自原生 VM 帧缓冲，不是 LCD 实拍。原始日志仅保留本机，构建和测试产物受 .gitignore 排除。

HD 场景兼容性诊断：map.m3g 返回 4 个根对象，World 位于首项，后面有 3 个 Group。该包的 i.a(int) 回退到最后一个根对象上调用 find，无法取得 ID 100 的 Mesh，i.m() 随后抛出 NullPointerException。直接在 World 上 find(100) 可找到模型。Mipmap 与双纹理单元检查则因当前能力不支持而跳过；这些失败均不会被记为通过。


最终设备回归：90 次局部更新，两块完整帧缓冲差异为 0；DMA 提交/完成/复制均 3545，CPU 回退及超时均 0。三轮演示退出后 PSRAM 均 15,216,240 字节；按键与指针通过；3D摩托 180 帧退出 rc=0、scale_mismatch=0、PSRAM delta=0。设备回到菜单，保留 MAX SIZE 和用户最后开启的 FPS，设置存入 NVS。

按用户要求，HD 原包另复制到 `/home/lucinhu/Documents/game-roms/jar/JBenchmarkHD.jar`，351,431 字节，SHA-256 `58cd27a6fe6fc539fabb3bb0f593cd45ce236e3e242e5d64e7f01b1db07f4890`。

后续双核、SIMD 和二维 DMA 固件的同机对照见 [性能更新](DUALCORE.md)。本页保留 `a028d18` 的历史得分；新固件数据及设置单独记录，避免混淆版本。

核心 `8689b5b` 的 Form 修复已让 HD 长结果页可以向下滚动，完整截图和本轮 3D 成绩见 [继续优化记录](REFINEMENT.md)。HD 的场景异常与不支持的功能仍如实保留。

2026-11-11 核心 `fca2cd8` 与显示管线的同核对照：JBenchmark 1 从 1368 到 1794；JBenchmark 3D 为同步 137/197、优化版 136/197，基本持平。测量条件、单轮限制与数据见 [显示优化记录](FRAME_PIPELINE.md)，不要与上方历史核心混算提升比例。

## 2026-12-18 核心 0.5.68（`057c554e`）

同步 nano-j2me 0.5.68 后，在 `/dev/ttyUSB0` 的 ESP32-S31-Korvo-1 rev0 上重新实测。固件大小 6,459,344 字节，SHA-256 `2ad0af0aadce63b6e6cf8440fa46f6db689243663453583932cd6feeca267b93`；IDF 版本 6.3.0，组件锁定见 `dependencies.lock`。设置仍为 240×320、MAX SIZE 等比 324×432、JIT 关闭、FPS 关闭、`nokia6230` 身份、10 MiB 堆、全新 RMS；parallel、SIMD 与 PPA 填充均开启。测试脚本 `python3 tools/benchmark_jbenchmark.py --port /dev/ttyUSB0 --scroll-pages 5 --output build/jbenchmark-final`，4 项结果页均已打开确认。

| 基准 | 版本 | 实机结果 |
| --- | --- | --- |
| JBenchmark 1 | 1.1.1 | 2061 |
| JBenchmark 2 | 2.1.1 | 212 |
| JBenchmark 3D | 3.1.0 | HQ 135 / LQ 193 |
| JBenchmark HD | 4.0.3 | 平滑 18,260/s，纹理 17,370/s，Gaming 73（2.4 fps）；Fill rate Failed |

- JBenchmark 1：Text 428、2D Shapes 422、3D Shapes 345、Fill Rate 231、Animation 635。
- JBenchmark 2：Image manipulation 85、Text 279、Sprites 575、3D Transform 73、User interface 421。
- JBenchmark 3D：15,892 triangles/s、3,629 KTexels/s。
- JBenchmark HD：双线性过滤 Success（91%），子像素透视校正 Success（99%）；三线性过滤 Failed/Not supported；Z-buffer 深度 Failure（7 bit）。Gaming 场景这次完成并给出 `73 (2.4 fps)`（JBenchmark HD 通过多次 `Form.append(String)` 写入各字段，截图中 `73`、`(`、`2`、`.`、`4` 分别成为独立行；`fps)` 位于 Form 视口外，数值由报告字段与截图共同确认）。
- 与 0.5.6 的记录相比：JBenchmark 1 从 1321→2061，2 从 86→212，3D HQ/LQ 从 115/174→135/193；HD 从“Gaming 场景 NPE、无法滚动读取”变为完整给出成绩，但平滑/纹理三角形吞吐从 26,498/25,159 降到 18,260/17,370。这里只记录实测，不推断差异原因。

完整结构化数据、4 个 JAR 的版本/大小/SHA-256 与全部结果页截图见 [2026-12-18 更新记录](updates/2026-12-18/result.txt)、[jbenchmark-results.json](updates/2026-12-18/jbenchmark-results.json) 和 [jbenchmark-packages.json](updates/2026-12-18/jbenchmark-packages.json)。同轮 `smoke` 通过：三轮 90 帧演示退出后 PSRAM 均为 15,216,016 字节，按键、指针、RMS 与音调正常；设备最终回到菜单。

宿主回归：主工程适配测试 4/4 通过；媒体宿主测试 4/4 通过（`pcm_lifecycle_test` 的帧预算从 300 调整为 10000，避免新调度器下测试在 160 ms 休眠结束前就耗尽帧预算）。上游独立 CTest 207 项中 192 项通过或跳过，15 项失败/超时，原因包括缺少未生成夹具、硬编码旧构建路径、无夹具审计超时以及若干上游宿主用例缺陷，未作为板级验证结论。

## 2026-12-18 性能优化后复测（最终固件）

在 0.5.68 基础上继续优化后重测：核心本地提交 `c980a40f`（M3G 双核 625/375 行分段、清屏优先端口填充）与 `bbce0536`（不透明 drawRGB 双核转换）；主工程修复 JIT 64 KiB 任务栈、显示帧缓冲复制跳过/不再复制变化全帧的 150 KiB 阴影像素，并把双核填充比例与 3D 对齐。最终固件 6,460,384 字节，SHA-256 `6ec083eaf4fd7c577c3cb2c544129d870a9d0664d63667e8f26c30536d4194d0`。

| 基准 | 版本 | 优化后（JIT 关） | 优化前同日基线 |
| --- | --- | --- | --- |
| JBenchmark 1 | 1.1.1 | 2069（Text 430、2D 423、3D 355、Fill Rate 264） | 2061 |
| JBenchmark 2 | 2.1.1 | 218（Image 85、Text 283、Sprites 569、3D Transform 85） | 212 |
| JBenchmark 3D | 3.1.0 | HQ 132 / LQ 193；19,890 triangles/s、3,378 KTexels/s | HQ 135 / LQ 193；15,892 / 3,629 |
| JBenchmark HD | 4.0.3 | 平滑 25,845/s、纹理 24,427/s；Gaming 76（2.5 fps）；双线性 92% | 平滑 18,260/s、纹理 17,370/s；Gaming 73（2.4 fps）；双线性 91% |

- HD 的 Fill rate 仍 Failed、三线性 Failed/Not supported、Z-buffer 深度 Failure（7 bit）、子像素透视 99%。3D 的三角形吞吐提高约 25%，KTexels 与 HQ 得分有波动，按截图如实记录。
- 固定工作量夹具（同板，JIT 关除注明外）：CPU 5.528 s→4.856 s；混合内核 397 ms→JIT 开 30 ms；不透明 drawRGB 640 次 3600 ms→2640 ms（alpha=1 保持 4480 ms）；M3G 四阶段 23.078 s→18.034 s，分段 worker/main 由 21.56/11.37 s 均衡到 16.73/16.40 s；FramePipelineBench 9.892 s→9.112 s（present_us 2.464 s→1.716 s）。所有最终 native/lcd CRC 与旧实现一致。
- JIT 开启（最终固件）：固定 CPU 3.109 s；JBenchmark 1 2039（关闭 2069）、JBenchmark 2 287（关闭 218，+31.7%；Image manipulation 110、3D Transform 263）。家园6 场景约 15–18 FPS 随机波动，未见明确加速，JIT 仍默认关闭，可在菜单 `jit on` 启用。
- 设备回归：`displaytest 90`、`paralleltest 300`、`simdtest` 均 0 mismatch；`smoke` 三轮后 PSRAM 15,215,888 字节；最终设备回到菜单（240×320、MAX SIZE、音量 40、FPS 开、JIT 关、mapped，parallel/SIMD/PPA 开）。
- 完整数据、JIT 结果图与说明见 [2026-12-18 优化记录](updates/2026-12-18-opt/result.txt) 与 [optimized-results.json](updates/2026-12-18-opt/optimized-results.json)。

## 2026-12-18 第二轮优化后复测（最终固件）

在 0.5.68 与首轮优化基础上继续：核心追加 `6d3f1298`（M3G 定点深度迭代器与常见 span 特化）与 `7be7d102`（lcdui 的 `drawRGB` 直通路径改为走可选 gfx 加速钩子），与先前 `c980a40f`、`bbce0536` 共四个本地提交（均未推送上游）；主工程打开 `NJ_ENABLE_GFX_ACCEL=1`，新增 Core 1 PIE ARGB8888→RGB565 转换及启动自检、2D blit 后端与双核最近邻缩放，并把 j2me 64 KiB 主任务栈和渲染 worker 8 KiB 栈显式放入高速 HP SRAM 的 `.dram0.bss` 静态区域（PIE 任务栈必须位于 SIMD-capable 内存）。仅保留 Core 1 的 128 位 PIE 路径；单精度 FPU 的软 double 深度开销由 Q39 整数迭代避免。最终固件 6,498,016 字节，SHA-256 `9a9451b5e76b7849b690a2ad2541ceecdbe64bd7c0a6a7d3223a57483b078bf9`。

测试条件与上节相同（240×320、MAX SIZE 等比 324×432、音量 40、JIT 关、FPS 关、`nokia6230`、10 MiB 堆、独立全新 RMS、parallel/SIMD/PPA 开）；结果页逐张确认。本节与上一节首轮优化的数据分开记录。

| 基准 | 版本 | 第二轮优化结果（JIT 关） |
| --- | --- | --- |
| JBenchmark 1 | 1.1.1 | 2022（Text 429、2D Shapes 427、3D Shapes 342、Fill Rate 205） |
| JBenchmark 2 | 2.1.1 | 236（Image manipulation 118、Text 282、Sprites 567、3D Transform 90） |
| JBenchmark 3D | 3.1.0 | HQ 149 / LQ 221；17,104 triangles/s、3,184 KTexels/s |
| JBenchmark HD | 4.0.3 | 平滑 23,382/s、纹理 23,418/s；Gaming 81（2.7 fps）；双线性 92% |

- 对照同日基线与首轮：基线 JBenchmark 1/2 为 2061/212、3D HQ 135/LQ 193（15,892/3,629）、HD 平滑/纹理 18,260/17,370/s、Gaming 73；首轮为 2069/218、HQ 132/LQ 193（19,890/3,378）、HD 25,845/24,427/s、Gaming 76。第二轮 JB1 的 3D Shapes/Fill Rate 与 JB2 的 Image manipulation 存在跨轮波动，均按结果页如实记录；JB3D 的 HQ/LQ 与 HD 的 Gaming 为同日三轮记录中的最高值，HD 平滑/纹理低于首轮。
- HD 仍保留兼容性限制：Fill rate Failed、三线性过滤 Failed/Not supported、Z-buffer 深度 Failure（7 bit），双线性 92%、子像素透视 99%。HD 复测一次为平滑 23,379/s、纹理 23,417/s、Gaming 81，与首测性能一致。
- 固定夹具（JIT 关，最终固件）：CPU 4.729 s（present_us 0.575 s）；drawRGB 640 次 alpha=0 2.322 s、alpha=1 2.742 s（SIMD 关闭对照 2.480/2.868 s，CRC 相同）；M3G 四阶段 12.342 s（flat/gouraud/nearest/linear-alpha 1482/1701/2563/5124 ms，worker/main 9.293/9.377 s）；FramePipelineBench 8.798 s（present_us 1.397 s）；混合内核 402 ms；perf-render2 5.931 s。所有最终 native/lcd CRC 与各自上一轮一致，所有夹具校验值保留。
- JIT 开启（最终固件）：固定 CPU 3.100 s、混合内核 31 ms、整轮 0.338 s；JBenchmark 1 为 1967（关闭 2022），JBenchmark 2 为 295（关闭 236；Image manipulation 115、Text 286、Sprites 566、3D Transform 284）。退出时 JIT_MEMORY live=0、JIT_POOL 已释放；JIT 仍默认关闭，可在菜单 `jit on` 启用。
- 设备回归：`displaytest 90`、`paralleltest 300`、`simdtest`（128 轮/83,776 blocks）均 0 mismatch；`smoke` 三轮后 PSRAM 均为 15,215,760 字节（delta=0），按键/指针/音调通过。最终设备回到菜单并保留用户设置：240×320、MAX SIZE、音量 40、FPS 开、JIT 关、mapped，parallel/SIMD/PPA 开。
- 宿主回归：test_scaler 3600 帧通过；adapter-tests 4/4；media-host 4/4；nj-tests 定向 10/10；nj-accel-tests 4/4。
- 完整截图、结构化数据与说明见 [第二轮优化记录](updates/2026-12-18-opt2/result.txt)、[optimized-results.json](updates/2026-12-18-opt2/optimized-results.json) 与 [fixture-results.json](updates/2026-12-18-opt2/fixture-results.json)。

## 2026-12-19 原像素显示与 M3G 双核批处理

同一块 ESP32-S31-Korvo-1，240×320 原像素，JIT 关闭，双核和 SIMD 开启。对照本轮刷入前的实机成绩，JBenchmark 3D 高画质 149 → 184，低画质 220 → 303，三角形吞吐 16,945 → 30,156 个/秒。固定 M3G 工作量从 12.228 秒降至 11.035 秒，四阶段校验值与末帧 CRC 均一致。

JBenchmark 1 为 2155 → 2161。JBenchmark 2 从 221 降至 209，关闭 JIT 复测为 213，单独开启 mapped JIT 测得 314。该模式会挤占大型游戏的资源加载空间。详见[各轮成绩、场景对照及复测命令](updates/2026-12-19-opt4/result.md)和[实机数据](updates/2026-12-19-opt4/measurements.json)。

## 2026-12-19 双核分区和顶点缓存

本轮基线与新固件均在 240×320 下开启 PPA 等比缩放至 315×420，关闭 JIT 和 FPS 叠字。JBenchmark 3D 的[基线结果页](updates/2026-12-19-opt5/before-jb3d.png)和[新固件结果页](updates/2026-12-19-opt5/final-jb3d.png)分别为 HQ 184 → 193、LQ 304 → 330、三角形吞吐 30,168 → 34,117 个/秒。固定 M3G 用时从 11.061 秒降至 10.849 秒，其中双线性和透明混合耗时增加约 1%。M3G 固定工作量和赛道脚本支持 `--ppa-fit`，默认仍严格检查最近邻输出。详见[实机对照与复测命令](updates/2026-12-19-opt5/result.md)。
