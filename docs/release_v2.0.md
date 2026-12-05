# FastJpegSee V2.0 发布构建记录

日期：2026-12-05（V2.0 原位替换构建）

标签：[`V2.0`](https://github.com/stonechs/FastJpegSee/releases/tag/V2.0)

内部构建版本：`VERSION=2.0`

## 交付文件

| 架构/方式 | EXE | 大小 | SHA-256 | 本地 map（不上传） | map 大小 / SHA-256 |
|---|---|---:|---|---|---|
| x86 | `FastJpegSee-V2.0-x86.exe` | 187,392 B | `9E5E576DD62FA007F2FD897CA3FE30AE70064E7C8FFCA609CAE3C60D91E3F7A6` | `FastJpegSee-V2.0-x86.map` | 1,176,237 B / `B4C39671DC6F367892CC027A01D1199773DF9BCE26F3B426500E0ECE298564B6` |
| x64 | `FastJpegSee-V2.0-x64.exe` | 242,688 B | `D3EF0EFC9B0C98E70B0CA7ABC4AE1D83E5AD2580ED42981EB361EA0549E2F651` | `FastJpegSee-V2.0-x64.map` | 1,746,582 B / `205E220ACC3FCF006F8DC9B2D0E58808DD95AABA2CBDCB6D993760E35B2003D2` |
| x86 Crinkler FAST | `FastJpegSee-V2.0-x86_Crinkler.exe` | 82,440 B | `EEB6F5B10E337DEA4849A692C5F3EA8793D81EB52795108D2E9986A2271E28FB` | `FastJpegSee-V2.0-x86_Crinkler.map` | 140,357 B / `0F5D07644B3E0E2858D2781F801229D20A228AC5F34663E9DC1A83311DEC9569` |

六个文件保存在 `dist/V2.0/`；GitHub V2.0 Release 只上传三个 EXE，map 文件仅留在本地作为链接分析记录。Crinkler 不生成传统 linker map；其 `.map` 使用同一组 COFF 输入生成，提供输入符号布局。Crinkler 压缩报告保存在本地 `work/release-v2-crinkler/FastJpegSee-V2.0-x86_Crinkler-report.html`，未作为 Release 附件。

## 本次修复

- 文件关联传入的目标图片现在作为启动首图；同目录 JPEG 仍按修改时间降序排列。
- 宽字符窗口标题和文件信息叠层改用 `%ls`，避免 Crinkler 构建中宽文件名只显示首字母。
- Crinkler 专用入口跳过完整命令行中的 exe 路径，再将参数交给 `wWinMain`。
- Crinkler 输入中 `jchuff-sse2.asm` 的 Huffman 编码表与 nbits 表拆成独立 COFF 数据节。`FASTJPEG_CRINKLER_SPLIT_DATA` 控制该布局变化，常规构建不启用。

## 构建配置

- libjpeg-turbo 3.2.1，8 位有损 JPEG；编码 SIMD、库内 SSE2、高精度、无损、缩放 IDCT、算术编码/解码和 TurboJPEG API 关闭。MMX 与 AVX2 解码路径保留。
- x86/x64：WinLibs MinGW GCC 16.2.0，Release 优化、LTO、函数/数据分节、剥除符号并关闭栈保护、unwind 表和 PE 基址重定位。库内 SSE2 分派关闭；x86 保留 MMX/AVX2，x64 保留 AVX2。
- x86 Crinkler：Clang 23.1.5 MSVC ABI COFF 输入，使用相同 JPEG 特性限制；Crinkler 3.1 FAST，`/REUSEMODE:ALL`。

## 验证

- 独立无头回归：三个 EXE 均通过 1080p 图片显示、Tab 文件名/Meta 叠层、幻灯片、导航、删除，以及 300 字符以上路径下的枚举、解码和删除。
- 独立文件关联回归：x86、x64、x86 Crinkler 均在 3,000 张 JPEG 目录中从其他工作目录启动，正确选择被关联传入的目标图片作为首图；排序及启动耗时分别为 632.4 ms、386.4 ms、1,778.8 ms。
- PE 检查：x86 和 Crinkler 为 `IMAGE_FILE_MACHINE_I386`，x64 为 `IMAGE_FILE_MACHINE_AMD64`；三个 EXE 均无 `.reloc` 节。
- Crinkler 日志：4 个 Code 分区分别为 46,473 B、41,751 B、36,128 B、31,248 B，均小于 65,536 B；链接成功且未解析符号为 0。

## 发布状态

- GitHub 公开仓库：[`stonechs/FastJpegSee`](https://github.com/stonechs/FastJpegSee)。
- V2.0 版本号和标签名保持不变；Release 仅包含 x86、x64、x86 Crinkler 三个 EXE，不包含 map 文件；未创建新版本标签。
