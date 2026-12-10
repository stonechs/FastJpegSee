# V2.0.12 正式构建

日期：2026-12-10

## 构建方式

- 常规 x86/x64 使用 Clang 23.1.5 GNU target 与 WinLibs GNU ld 2.47.20260726，启用 `-Oz`、函数/数据分节；不启用 LTO，因为当前 GNU ld 没有匹配的 `LLVMgold.dll`。
- 自定义 `FastJpegEntry`、`-nostartfiles -nostdlib` 排除 MinGW CRT 启动和辅助运行时代码。C 运行库通过 `libmsvcrt-os.a` 动态导入系统 `msvcrt.dll`。
- x86 Crinkler 版本由单独的 Crinkler 链接步骤生成，本次沿用原交付件。
- 替换前的 Clang+LLD x86/x64 交付件备份在 `work/backup-v2.0.12-pre-clang-gnu-20261210/`；更早的 GCC 交付件备份在 `work/backup-v2.0.12-pre-clang-lld-20261210/`。

## 体积与交付件

目录：`dist/V2.0.12/`（EXE 与 map 一同保留）。

| 构建 | EXE | 大小 | MAP | 大小 |
|---|---|---:|---|---:|
| x86 | `FastJpegSee-V2.0.12-x86.exe` | 17,408 B | `FastJpegSee-V2.0.12-x86.map` | 771,570 B |
| x64 | `FastJpegSee-V2.0.12-x64.exe` | 20,992 B | `FastJpegSee-V2.0.12-x64.map` | 1,237,823 B |
| x86 Crinkler FAST（保留原件） | `FastJpegSee-V2.0.12-x86_Crinkler.exe` | 9,285 B | `FastJpegSee-V2.0.12-x86_Crinkler.map` | 26,903 B |

相比替换前 GCC 正式件，x86 缩小 3,072 B（15%），x64 大小相同。x86/x64 PE 均没有 `.reloc` 或 `.pdata` 节。

SHA-256：

- x86：`66806B6D6257C3B721B3BCEA7DA8C567534D9139CD93A28E1C4C5E2AA3BECA84`
- x64：`77F6CA72FCF1811389EC89A5303D714C7C615181C414B4DDE19576053F8E209C`
- x86 Crinkler：`33DE2DCC199AED7591E7D1D71761F4BC9D4F8F54ADA444E5371FEBEA94E30FC7`

## 构建和验证

- `script/build_release.ps1 -Architecture all`：Clang/GNU ld x86/x64 成功。
- `script/build_release.ps1 -Architecture all -HeadlessTest`：x86/x64 测试构建成功。x86 冒烟通过；x64 第一次在 1 秒幻灯片断言失败，随后立即重跑及独立连续三次复测均通过，原因未明。两者均覆盖 Tab 文件名/Meta 叠层、幻灯片、导航、删除和长路径枚举/解码/删除。
- map 未发现 CRT 启动、TLS 初始化、CRT 异常处理器、伪重定位处理器、`__divdi3` 或 `__aulldiv`。map 中有同地址的空伪重定位边界符号，但无重定位数据或运行时代码。
- x86/x64 PE 直接导入 `msvcrt.dll`，未直接导入 UCRT 或 VCRUNTIME；Base Relocation Directory 为零。
- Clang 对 headless 测试钩子中的 `sizeof(headlessImageDirectory)` 发出指针长度警告；未影响构建。x64 一次性计时断言失败未能复现，后续回归继续观察。

本次仅替换本地正式交付件与构建文档；GitHub 推送和 Release 尚未执行。
