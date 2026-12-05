# libjpeg-turbo 可选特性开关

本文说明 FastJpeg 在 libjpeg-turbo 3.2.1 静态库上的构建选项。五个可选开关默认值均为 `ON`，关闭后只影响静态库目标。为固定使用准确整数 IDCT，FastJpeg 构建始终关闭快速整数和浮点 IDCT。发布查看器保留常见的 8 位有损 JPEG、AVX2 解码路径，以及 x86 MMX fallback。

## 五个可选开关

| CMake 选项 | 默认值 | 关闭后的内容 | 传给静态库的私有宏 |
| --- | --- | --- | --- |
| `FASTJPEG_ENABLE_HIGH_PRECISION` | `ON` | 12 位和 16 位样本精度路径及其 wrapper 源文件 | `FASTJPEG_DISABLE_HIGH_PRECISION` |
| `FASTJPEG_ENABLE_LOSSLESS` | `ON` | 无损 JPEG 编码和解码路径及其 wrapper 源文件 | `FASTJPEG_DISABLE_LOSSLESS` |
| `FASTJPEG_ENABLE_SCALED_IDCT` | `ON` | 通过 IDCT 直接缩小输出的路径 | `FASTJPEG_DISABLE_SCALED_IDCT` |
| `FASTJPEG_ENABLE_ENCODER_SIMD` | `ON` | 仅供压缩/编码使用的 SIMD 分派及汇编实现；标量编码代码仍由其他构建选项决定 | `FASTJPEG_DISABLE_ENCODER_SIMD` |
| `FASTJPEG_ENABLE_SSE2` | `ON` | SSE2 汇编实现及运行时 SSE2 能力分派 | `FASTJPEG_DISABLE_SSE2` |

配置时使用 `-D选项=OFF` 关闭某项。例如：

```powershell
cmake -S 3Party/libjpeg-turbo-3.2.1 -B work/libjpeg-build-x86-minfeat `
  -DENABLE_SHARED=OFF -DENABLE_STATIC=ON `
  -DWITH_TURBOJPEG=OFF -DWITH_TOOLS=OFF -DWITH_TESTS=OFF `
  -DFASTJPEG_ENABLE_HIGH_PRECISION=OFF `
  -DFASTJPEG_ENABLE_LOSSLESS=OFF `
  -DFASTJPEG_ENABLE_SCALED_IDCT=OFF `
  -DFASTJPEG_ENABLE_ENCODER_SIMD=OFF `
  -DFASTJPEG_ENABLE_SSE2=OFF
cmake --build work/libjpeg-build-x86-minfeat --target jpeg-static
```

五个开关可以独立组合。例如只关闭高精度和无损时，仍会保留缩放 IDCT；快速整数和浮点 IDCT在 FastJpeg 的静态库构建中始终关闭，不是用户可切换的选项。

查看器构建在 x86/x64 均关闭库内 SSE2 汇编分派；这不影响编译器为应用代码生成 x64 指令，也不影响 libjpeg-turbo 的标量 C fallback。

## 对应的特性宏

宏由 CMake 作为 `jpeg-static` 的私有编译定义传入，不要求应用程序在包含 libjpeg 头文件前额外定义：

- `FASTJPEG_DISABLE_HIGH_PRECISION`：在 `jdmaster.c` 中去掉 12 位和 16 位初始化分支；CMake 同时从静态库源列表排除 `-12.c`、`-16.c` wrapper。普通 8 位入口保留。
- `FASTJPEG_DISABLE_LOSSLESS`：在 `jmorecfg.h` 中取消 `C_LOSSLESS_SUPPORTED` 和 `D_LOSSLESS_SUPPORTED`；CMake 排除差分/无损 wrapper 源文件。
- `FASTJPEG_DISABLE_SCALED_IDCT`：取消 `IDCT_SCALING_SUPPORTED`，并从静态库源列表排除 8 位 `jidctred` wrapper。
- `FASTJPEG_DISABLE_ENCODER_SIMD`：在 `simd/jsimd.c` 中屏蔽颜色转换、下采样、FDCT、量化和 Huffman 编码 SIMD 分派；CMake 同时从 NASM 输入移除编码 SIMD 汇编。解码 SIMD 分派保留。
- `FASTJPEG_DISABLE_SSE2`：将 `JSIMD_SSE2` 能力设为不可用，使运行时分派不会引用 SSE2；CMake 同时从 NASM 输入列表移除 `*-sse2.asm`。x86 的 MMX/AVX2 解码路径和 x64 的 AVX2 解码路径不受影响；无 AVX2 的处理器会使用标量 C 路径。

FastJpeg 的 `jpeg-static` 目标固定定义私有宏 `FASTJPEG_DISABLE_ALT_IDCT`。它让 `jmorecfg.h` 不定义 `DCT_IFAST_SUPPORTED`、`DCT_FLOAT_SUPPORTED`，并从静态库源列表排除 8 位 `jidctfst`、`jidctflt` wrapper；`DCT_ISLOW_SUPPORTED`（准确整数 IDCT）保留。libjpeg-turbo 将 IFAST/FLOAT 能力宏用于正向 DCT和逆向 IDCT，因此对应的编码 DCT 方法也关闭。查看器显式设置 `cinfo.dct_method = JDCT_ISLOW`。

五个 CMake 开关集中在 `3Party/libjpeg-turbo-3.2.1/CMakeLists.txt`。精度相关宏在 `src/jmorecfg.h`，SIMD 裁剪宏由 CMake 单独传给 SIMD 对象目标；汇编源列表在 `simd/CMakeLists.txt` 中裁剪。静态链接程序仍可用 `-ffunction-sections -fdata-sections` 和 `--gc-sections` 清除未被使用的代码。

## 名称容易混淆的选项

`WITH_JPEG8` 控制 libjpeg 兼容 API/ABI 版本（例如 v6b 与 v8），**不是** JPEG 样本精度开关。样本精度裁剪由 `FASTJPEG_ENABLE_HIGH_PRECISION` 控制。`WITH_ARITH_ENC` 和 `WITH_ARITH_DEC` 是算术熵编码/解码开关，也不等同于这里的无损 JPEG 开关。

## 已验证的精简配置

2026-12-03 使用 x86 WinLibs GCC 16.2.0、Release、SIMD 开启、静态库构建，并将前三个精度/格式开关设为 `OFF`；构建使用 `JDCT_ISLOW`。2026-12-05 x86 将五个开关全部设为 `OFF`：EXE 为 187,392 B；map 确认编码 SIMD 与 SSE2 汇编均未链接，解码 MMX/AVX2 保留。x64 也关闭编码 SIMD和SSE2：EXE 为 242,688 B；map 确认 SSE2 汇编未链接、AVX2 解码保留。启动文件路径缓冲改为仅关联启动时动态分配。x86/x64 无头冒烟、3,000 张图片文件关联以及 347 字符路径关联解码均通过。该验证覆盖常见 8 位有损 JPEG，不代表已对每种 JPEG 编码方式或其他 CPU 架构进行完整兼容性测试。
