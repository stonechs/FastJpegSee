# FastJpeg 构建脚本

从项目根目录运行，脚本位置固定在 `script/`；中间构建目录放在 `work/`，正式 EXE 和 linker map 放在 `dist/<版本>/`。

## 常规 Release

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File script\build_release.ps1 -Architecture all
```

单独构建一个架构：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File script\build_release.ps1 -Architecture x86
powershell -NoProfile -ExecutionPolicy Bypass -File script\build_release.ps1 -Architecture x64
```

版本默认读取根目录 `VERSION`。需要覆盖时传入 `-Version 2.0`。脚本保留 map 文件，并使用 `-fno-unwind-tables` 与 `-fno-asynchronous-unwind-tables`；不要把其中一项漏掉。x86/x64 的编译器、ISA 基线、LTO、JPEG 功能开关及链接选项集中在脚本中维护。

如果静态库已按相同配置构建，可传入 `-SkipLibraryBuild` 只重链查看器。常规链接不会调用 Crinkler。

## SIMD 裁剪选项

libjpeg-turbo 源码增加了默认开启的 `FASTJPEG_ENABLE_ENCODER_SIMD` 和 `FASTJPEG_ENABLE_SSE2` CMake 选项。关闭编码 SIMD 会同时屏蔽 `jsimd.c` 压缩分派并从 NASM 输入列表移除对应汇编；关闭 SSE2 会屏蔽其运行时分派并移除 SSE2 汇编。选项默认开启，普通上游式构建行为不变。

正式查看器构建关闭编码 SIMD 和库内 SSE2 分派；x86 保留 MMX/AVX2 解码，x64 保留 AVX2。没有 AVX2 时 libjpeg-turbo 会回落到标量 C 解码路径。这里关闭的是 libjpeg-turbo 自带的 SSE2 汇编，不是 x64 CPU 对 SSE2 指令的能力，也不限制 GCC 为应用代码生成 x64 指令。查看器使用 `-march=native`，其他处理器的整 EXE 兼容性仍需单独验证。选项传入点集中在 `build_libjpeg.ps1`。LTO 归档使用匹配架构的 `gcc-ar` / `gcc-ranlib`。

文件关联启动路径现在仅在确实带有图片参数时分配 32,768 个 UTF-16 字符的堆缓冲；普通启动不再把 64 KB 路径数组放进 EXE 的 `.data`。

2026-12-05 未裁剪脚本构建为 x86 269,824 B、x64 328,192 B；SIMD 裁剪后分别为 252,928 B 和 307,712 B；改为按需分配启动路径后，最终检查构建为 x86 187,392 B、x64 242,688 B。相对旧 V2.0 交付件（x86 255,488 B、x64 258,560 B），最终检查构建分别小 68,096 B 和 15,872 B。map 确认编码 SIMD/SSE2 汇编均未链接；x86 MMX/AVX2、x64 AVX2 解码保留。两架构无头冒烟通过；3,000 张图片关联首图选择及 347 字符文件关联路径通过。

## 静态 libjpeg-turbo

`build_libjpeg.ps1` 是 `build_release.ps1` 调用的独立步骤。CMake 配置保持 8 位有损 JPEG、SIMD 开启、静态库、TurboJPEG/命令行工具/测试/算术编码关闭；高精度、无损 JPEG、缩放 IDCT 也关闭。LTO 归档使用匹配架构的 `gcc-ar` / `gcc-ranlib`，避免普通 `ar` 对 LTO 对象报 plugin 警告。

## Crinkler

Crinkler 是单独的发布阶段长时间构建，不由常规脚本自动启动。编译脚本与正式分区映射 `FastJpegSee-V2.0-reuse-compact.reuse` 一并保存在本目录。先运行 `powershell -NoProfile -ExecutionPolicy Bypass -File script\build_crinkler_libjpeg.ps1` 构建当前源码配置的 COFF 静态库，再运行 `powershell -NoProfile -ExecutionPolicy Bypass -File script\build_crinkler.ps1 -Version 2.0`。后者默认读取本目录中的完整 reuse 映射，固定 FAST 参数、`/REUSEMODE:ALL`、CRT DLL 重定向、依赖库和 map 输出，并检查所有 Code 分区都小于 65,536 B。更新 Crinkler 输入后，先按新输入重新验证并更新该映射，再提交映射文件。常规 x86/x64 Release 不依赖 Crinkler。

Crinkler 限制每个代码分区不超过 64 KB。每次更新输入对象或 reuse 文件后，必须检查 `work/release-v2-crinkler/crinkler-fast.log` 中所有 Code 分区大小；不能用 `REUSEMODE:PARTS` 覆盖已拆分的完整映射。
