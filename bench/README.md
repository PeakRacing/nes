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
