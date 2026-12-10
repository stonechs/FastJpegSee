# V2.0.12 正式构建

日期：2026-12-10

## 改动

- x86/x64 不再链接 MinGW CRT 启动对象。自定义 `FastJpegEntry` 从系统命令行取参数并调用 `wWinMain`。
- 通过 `-nostartfiles -nostdlib` 排除 MinGW 启动、TLS 初始化、CRT 异常处理和伪重定位支持代码；仍保留必要的栈探测辅助函数，并将 C 运行库函数动态导入 `msvcrt.dll`。
- 窗口比例计算改用系统 `MulDiv`，去掉 x86 64 位除法 helper `__divdi3`；Crinkler 对应的 `__aulldiv` 也不再需要。

## 体积与交付件

目录：`dist/V2.0.12/`（EXE 与 map 一同保留）。

| 构建 | EXE | 大小 | MAP | 大小 |
|---|---|---:|---|---:|
| x86 | `FastJpegSee-V2.0.12-x86.exe` | 20,480 B | `FastJpegSee-V2.0.12-x86.map` | 1,024,429 B |
| x64 | `FastJpegSee-V2.0.12-x64.exe` | 20,992 B | `FastJpegSee-V2.0.12-x64.map` | 1,498,985 B |
| x86 Crinkler FAST | `FastJpegSee-V2.0.12-x86_Crinkler.exe` | 9,285 B | `FastJpegSee-V2.0.12-x86_Crinkler.map` | 26,903 B |

较 V2.0.11，x86 缩小 13,824 B（40.3%），x64 缩小 14,848 B（41.4%）。

SHA-256：

- x86：`E11FDA3BE4E93F66EF2C3D7A8BF4184D83FF5615B8CE3646219B347DB7D8E57F`
- x64：`D1B62F6BD3D66E4721AC5F7235C6332DECB04D38E5E5422ACE61C3B300789726`
- x86 Crinkler：`33DE2DCC199AED7591E7D1D71761F4BC9D4F8F54ADA444E5371FEBEA94E30FC7`

## 构建和验证

- `script/build_release.ps1 -Architecture all`：x86/x64 成功。
- `script/build_crinkler.ps1`：Crinkler FAST 成功；Code 分区 11,979 B，低于 65,536 B。
- x86/x64 无头冒烟验证：Tab 文件名/Meta 叠层、幻灯片、导航、删除，以及 344 字符以上路径枚举、解码和删除。
- map 检查未发现 `crt2u`、`gccmain`、`ucrtexewin`、TLS、`crt_handler`、伪重定位对象、`__divdi3` 或 `__aulldiv`。
- x86/x64 PE 直接导入 `msvcrt.dll`，未直接导入 UCRT 或 VCRUNTIME。

此版本已在本地构建；GitHub 推送和 Release 尚未执行。
