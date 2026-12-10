# V2.0.12 正式构建

日期：2026-12-10

## 构建方式

- 常规 x86/x64 已替换为 Clang 23.1.5 编译、LLVM `lld-link` 23.1.5 链接，使用 `-Oz` 和 LTO。自定义 `FastJpegEntry`、`/nodefaultlib` 和系统 API 导入保留。
- 通过现有 `FASTJPEG_CRINKLER` 兼容路径将 `_vsnwprintf` 解析到 `msvcrt.dll`，避免 Clang MSVC target 默认生成的 UCRT `__stdio_common_vswprintf` 依赖。PE 直接导入 `msvcrt.dll`，没有直接 UCRT/API-set CRT 导入。
- x86 Crinkler 版本使用 Crinkler 自身链接器，保持原交付件不变。
- 正式交付替换前的 x86/x64/Crinkler 文件已备份至 `work/backup-v2.0.12-pre-clang-lld-20261210/`。

## 体积与交付件

目录：`dist/V2.0.12/`（EXE 与 map 一同保留）。

| 构建 | EXE | 大小 | MAP | 大小 |
|---|---|---:|---|---:|
| x86 | `FastJpegSee-V2.0.12-x86.exe` | 18,432 B | `FastJpegSee-V2.0.12-x86.map` | 34,658 B |
| x64 | `FastJpegSee-V2.0.12-x64.exe` | 21,504 B | `FastJpegSee-V2.0.12-x64.map` | 36,390 B |
| x86 Crinkler FAST（保留原件） | `FastJpegSee-V2.0.12-x86_Crinkler.exe` | 9,285 B | `FastJpegSee-V2.0.12-x86_Crinkler.map` | 26,903 B |

对比替换前 GCC 正式件，x86 缩小 2,048 B（10.0%），x64 增大 512 B（2.4%）。x64 PE 含 36 B `.pdata` 展开目录；x86/x64 均没有 `.reloc` 节。

SHA-256：

- x86：`008DAB66E0E3CFA0E411323D8BF123873A7007FAF9565FCB7719380E30412145`
- x64：`C33127C78A48FE63888D6AB2A508E9E1750BF26703574E0853A7E84BEF9D0A3B`
- x86 Crinkler：`33DE2DCC199AED7591E7D1D71761F4BC9D4F8F54ADA444E5371FEBEA94E30FC7`

## 构建和验证

- `script/build_release.ps1 -Architecture all`：Clang+LLD x86/x64 成功。
- `script/build_release.ps1 -Architecture all -HeadlessTest`：x86/x64 测试构建成功；无头冒烟均通过，覆盖 Tab 文件名/Meta 叠层、幻灯片、导航、删除及 319 字符以上路径枚举、解码和删除。
- map 未发现 `crt2u`、`gccmain`、`ucrtexewin`、MinGW TLS、CRT 处理器、伪重定位、`__divdi3`、`__aulldiv` 或 UCRT 格式化 helper。
- x86/x64 PE 直接导入 `msvcrt.dll`，未直接导入 UCRT 或 VCRUNTIME；Base Relocation Directory 为零。
- Clang 对现有 `wcscpy` 调用发出弃用警告；没有阻止构建或测试。

本次仅替换本地正式交付件与构建文档；GitHub 推送和 Release 尚未执行。
