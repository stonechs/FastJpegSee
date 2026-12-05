# FastJpegSee V2.0 发布构建记录

日期：2026-12-05（V2.0 原位替换构建）

标签：[`V2.0`](https://github.com/stonechs/FastJpegSee/releases/tag/V2.0)

内部构建版本：`VERSION=2.0`

## 交付文件

| 架构/方式 | EXE | 大小 | SHA-256 | map | map 大小 / SHA-256 |
|---|---|---:|---|---|---|
| x86 | `FastJpegSee-V2.0-x86.exe` | 408,576 B | `E9CB761849572FE626DA3974195662388085EC292948B9BBDD90FBCC8D8B48AA` | `FastJpegSee-V2.0-x86.map` | 1,218,041 B / `E9151AE24BAA286306D4B8C04A6B41F1330D2DD0EE71A277EC49904911FB6237` |
| x64 | `FastJpegSee-V2.0-x64.exe` | 328,192 B | `7735B473D2311B24040AB0BA7A61762842C9AA4B2A449224C7432DCC91E28593` | `FastJpegSee-V2.0-x64.map` | 1,760,965 B / `E2942EEAA5D8F306C0E7172815CE986A22231BCDC6BB617EDBA3F4F6CCDB8DD6` |
| x86 Crinkler FAST | `FastJpegSee-V2.0-x86_Crinkler.exe` | 104,104 B | `ACFA7ABA054EC855873FA5885EDBDC49445D265C442ABB44F04C477D70244065` | `FastJpegSee-V2.0-x86_Crinkler.map` | 296,588 B / `3F0A92169BA9EDC7641600A40FFD97073C31A9050C2760ED3FED78E9E21005D7` |

六个文件保存在 `dist/V2.0/`，并用于替换 GitHub V2.0 Release 中同名附件。Crinkler 不生成传统 linker map；其 `.map` 使用同一组 COFF 输入生成，提供输入符号布局。Crinkler 压缩报告保存在本地 `work/replace-v2.0/FastJpegSee-V2.0-x86_Crinkler-report.html`，未作为 Release 附件。

## 本次修复

- 文件关联传入的目标图片现在作为启动首图；同目录 JPEG 仍按修改时间降序排列。
- 宽字符窗口标题和文件信息叠层改用 `%ls`，避免 Crinkler 构建中宽文件名只显示首字母。
- Crinkler 专用入口跳过完整命令行中的 exe 路径，再将参数交给 `wWinMain`。
- Crinkler 输入中 `jchuff-sse2.asm` 的 Huffman 编码表与 nbits 表拆成独立 COFF 数据节。`FASTJPEG_CRINKLER_SPLIT_DATA` 控制该布局变化，常规构建不启用。

## 构建配置

- libjpeg-turbo 3.2.1，8 位有损 JPEG，SIMD 开启；高精度、无损、缩放 IDCT、算术编码/解码和 TurboJPEG API 关闭。
- x86：WinLibs MinGW GCC 16.2.0，Release 优化、LTO、函数/数据分节、剥除符号并关闭栈保护、unwind 表和 PE 基址重定位。
- x64：WinLibs MinGW GCC 16.2.0，Release 优化、LTO、SIMD、函数/数据分节、剥除符号并关闭栈保护、unwind 表和 PE 基址重定位。
- x86 Crinkler：Clang 23.1.5 MSVC ABI COFF 输入，Crinkler 3.1 FAST，`/REUSEMODE:ALL`；保留 MMX 作为运行时兜底路径。

## 验证

- 独立无头回归：三个 EXE 均通过 1080p 图片显示、Tab 文件名/Meta 叠层、幻灯片、导航、删除，以及 292 字符以上路径下的枚举、解码和删除。
- 独立文件关联回归：x86、x64、x86 Crinkler 均在 3,000 张 JPEG 目录中从其他工作目录启动，正确选择被关联传入的目标图片作为首图。
- PE 检查：x86 和 Crinkler 为 `IMAGE_FILE_MACHINE_I386`，x64 为 `IMAGE_FILE_MACHINE_AMD64`；三个 EXE 均无 `.reloc` 节。
- Crinkler 日志：16 个 Code 分区均小于 65,536 B，最大 55,248 B；未解析符号为 0。

## 发布状态

- GitHub 公开仓库：[`stonechs/FastJpegSee`](https://github.com/stonechs/FastJpegSee)。
- V2.0 版本号和标签名保持不变；本次替换同名 EXE 和 map 附件，不创建新版本标签。
