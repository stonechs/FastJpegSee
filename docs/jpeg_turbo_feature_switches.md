# libjpeg-turbo 可选特性开关

本文说明 FastJpeg 在 libjpeg-turbo 3.2.1 静态库上的构建选项。三个可选开关只裁剪 `jpeg-static` 的能力；默认值为 `ON`。为固定使用准确整数 IDCT，FastJpeg 构建始终关闭快速整数和浮点 IDCT。静态库仍支持常见的 8 位有损 JPEG。

## 三个可选开关

| CMake 选项 | 默认值 | 关闭后的内容 | 传给静态库的私有宏 |
| --- | --- | --- | --- |
| `FASTJPEG_ENABLE_HIGH_PRECISION` | `ON` | 12 位和 16 位样本精度路径及其 wrapper 源文件 | `FASTJPEG_DISABLE_HIGH_PRECISION` |
| `FASTJPEG_ENABLE_LOSSLESS` | `ON` | 无损 JPEG 编码和解码路径及其 wrapper 源文件 | `FASTJPEG_DISABLE_LOSSLESS` |
| `FASTJPEG_ENABLE_SCALED_IDCT` | `ON` | 通过 IDCT 直接缩小输出的路径 | `FASTJPEG_DISABLE_SCALED_IDCT` |

配置时使用 `-D选项=OFF` 关闭某项。例如：

```powershell
cmake -S 3Party/libjpeg-turbo-3.2.1 -B work/libjpeg-build-x86-minfeat `
  -DENABLE_SHARED=OFF -DENABLE_STATIC=ON `
  -DWITH_TURBOJPEG=OFF -DWITH_TOOLS=OFF -DWITH_TESTS=OFF `
  -DFASTJPEG_ENABLE_HIGH_PRECISION=OFF `
  -DFASTJPEG_ENABLE_LOSSLESS=OFF `
  -DFASTJPEG_ENABLE_SCALED_IDCT=OFF
cmake --build work/libjpeg-build-x86-minfeat --target jpeg-static
```

三个开关可以独立组合。例如只关闭高精度和无损时，仍会保留缩放 IDCT；快速整数和浮点 IDCT 在 FastJpeg 的静态库构建中始终关闭，不是用户可切换的选项。

## 对应的特性宏

宏由 CMake 作为 `jpeg-static` 的私有编译定义传入，不要求应用程序在包含 libjpeg 头文件前额外定义：

- `FASTJPEG_DISABLE_HIGH_PRECISION`：在 `jdmaster.c` 中去掉 12 位和 16 位初始化分支；CMake 同时从静态库源列表排除 `-12.c`、`-16.c` wrapper。普通 8 位入口保留。
- `FASTJPEG_DISABLE_LOSSLESS`：在 `jmorecfg.h` 中取消 `C_LOSSLESS_SUPPORTED` 和 `D_LOSSLESS_SUPPORTED`；CMake 排除差分/无损 wrapper 源文件。
- `FASTJPEG_DISABLE_SCALED_IDCT`：取消 `IDCT_SCALING_SUPPORTED`，并从静态库源列表排除 8 位 `jidctred` wrapper。

FastJpeg 的 `jpeg-static` 目标固定定义私有宏 `FASTJPEG_DISABLE_ALT_IDCT`。它让 `jmorecfg.h` 不定义 `DCT_IFAST_SUPPORTED`、`DCT_FLOAT_SUPPORTED`，并从静态库源列表排除 8 位 `jidctfst`、`jidctflt` wrapper；`DCT_ISLOW_SUPPORTED`（准确整数 IDCT）保留。libjpeg-turbo 将 IFAST/FLOAT 能力宏用于正向 DCT和逆向 IDCT，因此对应的编码 DCT 方法也关闭。查看器显式设置 `cinfo.dct_method = JDCT_ISLOW`。

新增 CMake 开关集中在 `3Party/libjpeg-turbo-3.2.1/CMakeLists.txt`；能力宏定义在 `src/jmorecfg.h`；精度相关的解码器初始化分派在 `src/jdmaster.c`。SIMD 对象目标不应用这些私有定义。静态链接程序仍可用 `-ffunction-sections -fdata-sections` 和 `--gc-sections` 清除未被使用的代码。

## 名称容易混淆的选项

`WITH_JPEG8` 控制 libjpeg 兼容 API/ABI 版本（例如 v6b 与 v8），**不是** JPEG 样本精度开关。样本精度裁剪由 `FASTJPEG_ENABLE_HIGH_PRECISION` 控制。`WITH_ARITH_ENC` 和 `WITH_ARITH_DEC` 是算术熵编码/解码开关，也不等同于这里的无损 JPEG 开关。

## 已验证的精简配置

2026-12-03 使用 x86 WinLibs GCC 16.2.0、Release、SIMD 开启、静态库构建，并将三个 `FASTJPEG_ENABLE_...` 选项全部设为 `OFF`；构建使用 `JDCT_ISLOW`。生成的 FastJpeg x86 程序为 256,000 字节；无头界面冒烟通过，1920×1080 8 位 JPEG 解码通过。该验证覆盖常见 8 位有损 JPEG，不代表已对每种 JPEG 编码方式或其他 CPU 架构进行完整兼容性测试。
