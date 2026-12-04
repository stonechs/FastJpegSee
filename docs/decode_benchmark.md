# 单图 JPEG 解码样例与基准

日期：2026-12-03

## 测试配置

- 输入：`work/1080p_test.jpg`，1,228,100 字节，1920 × 1080 像素，质量参数 90 的 4:2:0 JPEG。
- 测试图由固定像素公式生成，属于合成纹理图，不代表自然照片的压缩率或耗时分布。
- 解码：libjpeg-turbo 3.2.1 TurboJPEG API，输出 RGB24。
- 主机 CPU：Intel(R) N100。
- 工具链：MinGW-w64 GCC 16.2.0、CMake 4.4.4、Ninja；Release，x86_64，`WITH_SIMD=ON`，静态库。
- 计时区间不含文件读取、JPEG 头解析和缓冲区分配；预热一次后连续解码约 2 秒。

## 实测结果

Intel N100 上，以相同 JPEG 输入并都输出 24-bit RGB，各运行 3 轮，每轮约 2 秒：

| 解码器 | 每轮耗时（ms/张） | 中位数 | 中位吞吐 |
|---|---|---:|---:|
| libjpeg-turbo 3.2.1 TurboJPEG | 18.057、17.985、17.687 | 17.985 ms | 55.60 张/秒 |
| Windows Imaging Component (WIC) | 18.611、17.574、17.386 | 17.574 ms | 56.90 张/秒 |

这组结果中 WIC 中位数约快 2.3%，差异很小，且落在几轮运行的波动范围内，不能据此断言 WIC 普遍更快。两边都从内存中的 JPEG 解码并输出 RGB；TurboJPEG 复用解码器和输出缓冲区，WIC 每轮创建流、解码器、帧和格式转换器，因此这是实际 API 使用路径的比较，并非严格隔离解码核心的微基准。真实照片、不同 JPEG 编码和其他机器会有差异。

当前构建是 x86_64 SIMD。libjpeg-turbo 源码在 x86_64 SIMD CPU 探测中假设 SSE/SSE2 可用，并额外检测 AVX2；它不是 MMX 构建。MMX 本身就是 SIMD 的一种早期扩展，寄存器宽度为 64 位；SSE2 使用 128 位寄存器，AVX2 使用 256 位寄存器。对当前 64 位 N100 来说，应该比较实际启用的 SSE2/AVX2 路径，而不是把“MMX”和“SIMD”当作互斥技术。理论上较新指令集通常能处理更宽的数据，但具体解码速度仍取决于算法、CPU、图像和内存路径。

## MMX、SSE2 与自动 SIMD 分派对比

为测 MMX，使用同一 MinGW-w64 32 位 Release 构建和同一个基准程序，通过 TurboJPEG 的 `TJFLAG_FORCEMMX`、`TJFLAG_FORCESSE2` 对照自动分派；因此这张表的绝对时间不能与上面的 64 位结果直接比较。

| 路径（x86 32 位） | 三轮平均耗时（ms/张） | 中位数 | 相对 MMX 吞吐 |
|---|---|---:|---:|
| MMX（强制） | 39.008、33.327、28.184、28.609、28.582 | 28.609 ms | 1.00× |
| SSE2（强制） | 25.816、25.650、22.985、24.034、23.236 | 24.034 ms | 1.19× |
| 自动 SIMD 分派（含 AVX2 优化候选） | 26.371、27.092、24.508、24.382、25.819 | 25.819 ms | 1.11× |

本机这张图上，强制 SSE2 比强制 MMX 吞吐高约 **19%**；自动分派比 MMX 高约 **11%**。自动分派没有胜过强制 SSE2。5 轮中最慢的一轮（MMX 39.0 ms）远离后续结果，显示这类短时基准受 CPU 频率/调度等运行状态影响；中位数比单次值更可信，但仍应视为本机参考值。源码包含 x86 32 位 AVX2 实现及 CPUID/OS 状态检测，但该 API 没有强制 AVX2 的公开开关；所以“自动”是库自行选择可用优化的结果，不能把这项测量称为纯 AVX2 专项结果。`x86_64` 构建则不能运行 MMX 路径。

## 复现

在项目根目录执行：

```powershell
cmake -S 3Party/libjpeg-turbo-3.2.1 -B work/libjpeg-build -G Ninja `
  -DCMAKE_BUILD_TYPE=Release -DENABLE_SHARED=OFF -DENABLE_STATIC=ON -DWITH_SIMD=ON
cmake --build work/libjpeg-build --parallel
gcc -O3 -I "D:/2026work/FastJpeg/3Party/libjpeg-turbo-3.2.1/src" `
  -I "D:/2026work/FastJpeg/work/libjpeg-build" `
  -o "D:/2026work/FastJpeg/work/decode_bench.exe" `
  "D:/2026work/FastJpeg/src/decode_bench.c" `
  "D:/2026work/FastJpeg/work/libjpeg-build/libturbojpeg.a"
./work/decode_bench.exe
```

### SIMD 开/关性能对照（JPEG 专用 libjpeg API）

在同一台 Intel N100 上，以相同 x86 32 位 Release 配置、相同 1080p JPEG 和同一个 `libjpeg` 解码样例交替运行 5 轮：

| 构建 | exe 大小 | 每轮平均耗时（ms/张） | 中位数 |
|---|---:|---|---:|
| SIMD 开启 | 477,710 字节 | 21.447、21.715、21.381、21.431、21.287 | 21.431 ms |
| SIMD 关闭 | 291,854 字节 | 37.424、33.407、34.891、33.365、33.420 | 33.420 ms |

关闭 SIMD 后，文件减少 **185,856 字节（约 38.9%）**，中位解码耗时增加 **56.0%**；本次 SIMD 版约快 **1.56 倍**。SIMD 关闭版首轮明显较慢，取五轮中位数减少启动/频率状态影响。结果仅代表这张合成图、此 CPU 和编译器配置。

构建开关 `-DWITH_SIMD=OFF`；对应产物：`work/jpeg_only_decode_bench_x86_simd.exe`、`work/jpeg_only_decode_bench_x86_nosimd.exe`。

### JPEG 专用精简版

如果不需要 TurboJPEG 的通用图像文件加载/保存接口，可直接使用 `libjpeg` API，并以 `-ffunction-sections -fdata-sections -Wl,--gc-sections` 进行函数级链接裁剪。x86 32 位静态链接并 strip 后，JPEG 专用基准程序为 **477,710 字节**；同一精简配置下使用 TurboJPEG API 的 MMX/SSE2 基准程序约 **1,119,246 字节**。JPEG 专用版链接映射中没有 PNG/BMP/PPM/spng 等对象，且已成功解码同一张 1080p 图，测得约 22.6 ms/张。

源码：`src/jpeg_only_decode_bench.c`；可执行文件：`work/jpeg_only_decode_bench_x86.exe`。该样例只调用 8 位 libjpeg 解码 API；如需 16 位整数精度，应另行选用相应 API/数据路径并重新确认保留的代码范围。JPEG 精度不是浮点 FP8/FP16。

默认输入是 `work/1080p_test.jpg`；也可传入其他 JPEG 文件路径：`./work/decode_bench.exe path\to\image.jpg`。

## 产物和限制

- 样例源码：`src/decode_bench.c`
- 可执行文件：`work/decode_bench.exe`
- WIC 对照源码：`src/wic_decode_bench.cpp`
- WIC 对照可执行文件：`work/wic_decode_bench.exe`
- MMX/SSE2/自动分派基准源码：`src/simd_decode_bench.c`
- 32 位对比可执行文件：`work/simd_decode_bench_x86.exe`（参数 `mmx`、`sse2` 或 `auto`）
- 1080p 输入图：`work/1080p_test.jpg`（生成用 PPM：`work/1080p_test.ppm`）
- 上游构建目录：`work/libjpeg-build`

这次是 64 位 x86_64 SIMD 构建，不是 32 位 MMX 专项构建。两种程序均构建成功并完成重复实测；输入图为合成图，尚未用自然照片或多种 JPEG 子采样做对照。
