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

## 当前裁剪状态

这套脚本关闭高精度、无损、缩放 IDCT 和算术编码，并使用 GCC LTO 归档工具；但当前 libjpeg-turbo 源码没有编码 SIMD / SSE2 构建开关，所以 CMake 仍会编译整组 SIMD 汇编。链接器会丢弃未引用的编码对象节，但解码端运行时分派仍将 MMX、SSE2、AVX2 路径链接进 EXE。要裁掉 SSE2，需先把相应源码特性宏和 CMake 选项并入；仅传编译宏或调整链接参数不会关闭 `jsimd.c` 对这些解码实现的引用。

2026-12-05 验证构建：x86 269,824 B，x64 328,192 B；两者无头冒烟通过。x86 map 中保留 MMX 解码代码 12,704 B、SSE2 解码代码 16,064 B、AVX2 解码代码 15,008 B；x64 保留 SSE2 18,528 B、AVX2 17,664 B。`jchuff-sse2.asm` 的 64 KB Huffman 编码表在 map 中地址为 `0`，没有进入 EXE。当前 x86 `.data` 仍包含 64 KB 的静态启动路径缓冲，因此新 EXE 仍比原 V2.0 大约 14 KB；x64 约 328 KB。

## 静态 libjpeg-turbo

`build_libjpeg.ps1` 是 `build_release.ps1` 调用的独立步骤。CMake 配置保持 8 位有损 JPEG、SIMD 开启、静态库、TurboJPEG/命令行工具/测试/算术编码关闭；高精度、无损 JPEG、缩放 IDCT 也关闭。LTO 归档使用匹配架构的 `gcc-ar` / `gcc-ranlib`，避免普通 `ar` 对 LTO 对象报 plugin 警告。

## Crinkler

Crinkler 是单独的发布阶段长时间构建，不由常规脚本自动启动。`build_crinkler.ps1` 固定了 FAST 参数、`/REUSEMODE:ALL`、CRT DLL 重定向、依赖库和 map 输出。运行前先准备好 `work/replace-v2.0/jpeg-static.lib`（Crinkler 专用 COFF 静态库）以及 `work/replace-v2.0/FastJpegSee-V2.0-reuse-final2.reuse`；可用 `-ReuseFile` 指定经重新验证的分区映射。常规 x86/x64 Release 不依赖 Crinkler。

Crinkler 限制每个代码分区不超过 64 KB。每次更新输入对象或 reuse 文件后，必须检查 `work/release-v2-crinkler/crinkler-fast.log` 中所有 Code 分区大小；不能用 `REUSEMODE:PARTS` 覆盖已拆分的完整映射。
