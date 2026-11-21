# NES 帧耗时和内存基准

在 `bench` 目录运行。相同配置有两个可执行文件。名称带 `-time` 的目标把 `NES_TEST_MODE` 和 `NES_TEST_PROFILE` 都设为 0，只在前端的帧边界读时钟。普通名称的目标带测试钩子，适合定位热点。

```powershell
.\run.ps1 -Rom '..\rom\mapper4\超级马里奥3.nes' -Only Mcu -Frames 3000 -Timing
.\run.ps1 -Rom '..\rom\mapper4\超级马里奥3.nes' -Only Mcu -Frames 3000 -Regions 1
.\run.ps1 -Rom '..\rom\mapper4\超级马里奥3.nes' -Only Mcu -Frames 1800 -Trace out\game.csv
```

| `-Only` | 画面和 ROM | PRG / CHR 槽 | 缓存数据 |
|---|---|---:|---:|
| Ref | ARGB8888 全帧、常驻、SRAM | — | 随 ROM |
| Resident | RGB565 全帧、常驻、SRAM、扩展音频 | — | 随 ROM |
| Mcu | RGB565 半帧、流式、跳一帧 | 6 / 12 | 60 KiB |
| McuPrg | 同 Mcu | 8 / 12 | 76 KiB |
| McuChr | 同 Mcu | 6 / 32 | 80 KiB |
| McuCache | 同 Mcu | 8 / 32 | 96 KiB |

`Mcu565Full`、`Mcu8888Half`、`Mcu8888Full` 与 `Mcu` 的流式、缓存、声音、跳帧选项相同，可单独比较像素格式和帧缓冲。所有目标都开基础声音、文件系统和全部 mapper 平面。在本目录用 `xmake f -c -m release --expansion_audio=y` 可给 Ref 和流式目标启用扩展音频。Resident 固定启用。报告的 `build` 行包含实际编译配置。

* `frame` 按模拟帧统计平均、最近秩 P99、最大耗时、最慢帧编号和超过制式帧预算的次数。ROM 加载在测量之前。时间从进入模拟循环前或上帧回调结束量到本帧回调入口，含首帧 CPU 复位。
* `region` 将 CPU、背景、精灵、APU、平台绘图和两种缓存的 seek + read 分项。读取耗时可能包含在 CPU 或渲染耗时中。`diagnostic` 报告该次诊断运行最慢帧的 PRG/CHR 未命中次数及对应 I/O 耗时。`--regions 0` 关闭分项计时，诊断可执行文件仍有指令和总线测试钩子。
* `ram,total_bytes` 为结构体和 ROM 缓冲的估算。`heap,peak_bytes` 为核心通过 `nes_malloc` 申请的同时存活字节峰值，包括 mapper 和 SRAM。帧缓冲已计入 `nes_t`。报告用数组、分配器开销、线程栈和平台显示/文件系统内存由宿主或板端另计。
* `--hash 1` 对所有提交的像素、PCM 字节及最终帧缓冲作校验。`--trace FILE` 强制完整校验，逐模拟帧写入累计画面和 PCM 哈希，涵盖半帧提交和跳过输出的帧。计时时关闭两项。诊断模式默认仅抽取每次输出的首尾字节，纯计时模式默认不读取输出内容。

板测时保持 ROM、输入、主频、编译选项、显示和存储介质相同，用硬件单调时钟替换前端的 `bench_clock_us()`。分别跑无探针计时、诊断、输出一致性。将核心堆峰值与平台整机 RAM 分开记录。

加 `-Pcm out/game.u8`（可执行文件参数为 `--pcm FILE`）可保存前端收到的每个无符号 8 位 PCM 样本，以便逐字节比较。

## SDL 帧间隔和音频诊断

分别在 `sdl/sdl2` 或 `sdl/sdl3` 目录构建 `xmake build nes-perf`。设置 `NES_PERF_LOG` 为 CSV 路径、`NES_PERF_FRAMES` 为自动退出的模拟帧数，再运行 `xmake run nes-perf <ROM>`。普通 `nes` 目标不含这些计时和计数。

`core_us` 统计帧内模拟耗时，纹理上传和推送音频单列为 `output_us`。`present_interval_us` 是两次 SDL 提交返回的间隔，首帧留空。`present_work_us`、`events_us`、`pace_us` 分别覆盖本帧的显示提交、提交返回后的事件处理、限帧等待。第 N 帧事件或等待的停顿会体现在第 N+1 帧的提交间隔。

`audio_underruns` 是首包音频之后的累计应用层缺样回调次数。SDL2 诊断目标用音频回调读取同格式的 PCM 队列，遇短读取补静音并计数。SDL3 使用设备流的取数回调，在 SDL 要求补充输入字节时计数，重采样可能影响请求量。显示器扫描输出和声卡驱动内部欠载需要设备侧证据。
