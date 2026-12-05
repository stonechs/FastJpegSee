# FastJpegSee V2.0 发布构建记录

日期：2026-12-05

标签：[`V2.0`](https://github.com/stonechs/FastJpegSee/releases/tag/V2.0)（GitHub Release 已发布）

内部构建版本：`VERSION=2.0`

## 交付文件

| 架构/方式 | EXE | 大小 | SHA-256 | map |
|---|---|---:|---|---|
| x86 | `FastJpegSee-V2.0-x86.exe` | 255,488 B | `476947413A46D50EEB0671C82386F102309741F33C3BC96F509A66243239AE49` | `FastJpegSee-V2.0-x86.map` (1,177,822 B, `151BCFDD5C1AE33A00692D14DECB0F452AB76A0E925544FDDF5459807B7A72F3`) |
| x64 | `FastJpegSee-V2.0-x64.exe` | 258,560 B | `8D9DFD0A413991496CAB4F29C1980312A56E355799FD4301853EA1B591A642CC` | `FastJpegSee-V2.0-x64.map` (1,744,574 B, `2E29D358281A5A8AA9E74E12BADE13C41648C82CDAF3B67AAEE2C6C850FE994F`) |
| x86 Crinkler FAST | `FastJpegSee-V2.0-x86_Crinkler.exe` | 82,418 B | `04BC924CD70B58A82F9B69C7E306F55B2D4CA337382C87F95CE4D4273B555E2B` | `FastJpegSee-V2.0-x86_Crinkler.map` (256,644 B, `86141BD186611A6C7A51D94DCC3D0A5FE16146148849C939CC931B325BCED58E`) |

正式输出保存在本地 `dist/`，并已作为六个附件上传到 GitHub V2.0 Release。x86 和 x64 的 map 来自对应 GCC 链接。Crinkler 不生成传统 `.map`；其 `.map` 是同一组 COFF 输入经 MSVC 链接时生成的输入符号布局，Crinkler 实际压缩报告保存在本地 `work/release-v2-crinkler/FastJpegSee-V2.0-x86_Crinkler-report.html`（42,055,150 B），未附在 Release 中。

## 构建配置

- libjpeg-turbo 3.2.1，8 位有损 JPEG，SIMD 开启；高精度、无损、缩放 IDCT、算术编码/解码和 TurboJPEG API 关闭。
- x86：WinLibs MinGW GCC 16.2.0，`-O3 -DNDEBUG -march=native -mtune=native -flto`，函数/数据分节，禁用栈保护和 GCC unwind 表，链接时回收未使用节、剥除符号并移除 `.reloc`。
- x64：WinLibs MinGW GCC 16.2.0，使用相同 Release 配置和 x86_64 SIMD 路径。
- x86 Crinkler：Clang 23.1.5 MSVC ABI COFF 输入，Crinkler 3.1 FAST；使用已修复匿名 COFF section reuse ID 的本地构建。
- Crinkler 报告中的输入段大小：Code 13,180 B、Code2 46,132 B、Code3 56,048 B、Code4 47,168 B、Data 6,304 B、Text 6,209 B、Uninitialized 22,009 B，均低于 65,536 B；未解析符号为 0。

## 无头验证

三个 EXE 均使用 `work/headless_smoke.ps1`，EXE 目录与图片工作目录分离。x86、x64、Crinkler x86 都通过文件枚举和解码、Tab 信息叠层、播放/导航/删除，以及 313 字符以上路径枚举、解码和删除。

PE 检查：三种产物均为预期架构且无 `.reloc`。x86 常规版 DllCharacteristics 为 `0x0400`（NO_SEH）；x64 常规版也为 `0x0400`，并含 `.pdata`/`.xdata`；Crinkler 版 DllCharacteristics 为 `0`。

## 发布状态

- GitHub 公开仓库：[`stonechs/FastJpegSee`](https://github.com/stonechs/FastJpegSee)；`main`、正式版本标签和 V2.0 Release 已发布。
- V2.0 Release 包含三个架构版本的 EXE 及对应 map；GitHub 返回的六个附件 SHA-256 与本记录一致。
