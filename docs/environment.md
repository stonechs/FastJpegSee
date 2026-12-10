# 已验证构建环境

核验日期：2026-12-10

| 工具 | 版本/位置 | 用途 |
|---|---|---|
| Clang | 23.1.5，`C:\Users\maco\AppData\Local\Programs\LLVM\bin\clang.exe` | x86/x64 GNU target C 编译 |
| GNU ld x86 | Binutils 2.47.20260726，`D:\tools\winlibs-i686\toolchain\mingw32\bin\ld.exe` | x86 PE 链接 |
| GNU ld x64 | Binutils 2.47.20260726，WinLibs `mingw64\bin\ld.exe` | x64 PE 链接 |
| WinLibs x86 | `D:\tools\winlibs-i686\toolchain\mingw32` | x86 Windows API 与 `msvcrt.dll` import libraries |
| WinLibs x64 | `C:\Users\maco\AppData\Local\Microsoft\WinGet\Packages\BrechtSanders.WinLibs.POSIX.UCRT_Microsoft.Winget.Source_8wekyb3d8bbwe\mingw64` | x64 Windows API 与 `msvcrt.dll` import libraries |

`script/build_release.ps1` 已使用这套工具完成 x86/x64 正式链接与无头回归。GNU ld 当前没有匹配的 `LLVMgold.dll`，因此常规 GNU-target 构建关闭 LTO。Crinkler 是独立链接步骤，仍使用 `script/build_crinkler.ps1` 与项目内 `tools/Crinkler.exe`。路径为当前 Windows 工作站配置。
