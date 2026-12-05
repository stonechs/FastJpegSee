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

正式查看器构建关闭编码 SIMD；x86 还关闭 SSE2、保留 MMX 和 AVX2 解码路径；x64 保留 SSE2 与 AVX2（SSE2 是 x64 的基础路径）。选项传入点集中在 `build_libjpeg.ps1`。LTO 归档使用匹配架构的 `gcc-ar` / `gcc-ranlib`。

2026-12-05 未裁剪脚本构建为 x86 269,824 B、x64 328,192 B；加入宏后 x86 为 252,928 B（减少 16,896 B），x64 仍为 328,192 B。最终 map 确认 x86 SSE2 和编码 SIMD 未链接，MMX/AVX2 保留；x64 编码 SIMD 未链接，SSE2/AVX2 保留。两架构无头冒烟通过。`.data` 中 64 KB 静态启动路径缓冲仍是独立的体积增量。

## 静态 libjpeg-turbo

`build_libjpeg.ps1` 是 `build_release.ps1` 调用的独立步骤。CMake 配置保持 8 位有损 JPEG、SIMD 开启、静态库、TurboJPEG/命令行工具/测试/算术编码关闭；高精度、无损 JPEG、缩放 IDCT 也关闭。LTO 归档使用匹配架构的 `gcc-ar` / `gcc-ranlib`，避免普通 `ar` 对 LTO 对象报 plugin 警告。

## Crinkler

Crinkler 是单独的发布阶段长时间构建，不由常规脚本自动启动。`build_crinkler.ps1` 固定了 FAST 参数、`/REUSEMODE:ALL`、CRT DLL 重定向、依赖库和 map 输出。运行前先准备好 `work/replace-v2.0/jpeg-static.lib`（Crinkler 专用 COFF 静态库）以及 `work/replace-v2.0/FastJpegSee-V2.0-reuse-final2.reuse`；可用 `-ReuseFile` 指定经重新验证的分区映射。常规 x86/x64 Release 不依赖 Crinkler。

Crinkler 限制每个代码分区不超过 64 KB。每次更新输入对象或 reuse 文件后，必须检查 `work/release-v2-crinkler/crinkler-fast.log` 中所有 Code 分区大小；不能用 `REUSEMODE:PARTS` 覆盖已拆分的完整映射。
