# 已验证构建环境

核验日期：2026-12-10

| 工具 | 版本/位置 | 用途 |
|---|---|---|
| Clang | 23.1.5，`C:\Users\maco\AppData\Local\Programs\LLVM\bin\clang.exe` | 常规 x86/x64 C 编译和 LTO bitcode 生成 |
| LLVM LLD | 23.1.5，`C:\Users\maco\AppData\Local\Programs\LLVM\bin\lld-link.exe` | 常规 x86/x64 COFF/LTO 链接 |
| Windows SDK | 10.0.26100.0 | WIC、Direct2D、COM、Windows API headers/import libraries |
| MSVC Build Tools | 14.44.35207 | MSVC-compatible headers 与 `msvcrt.lib` |
| WinLibs i686 | `D:\tools\winlibs-i686\toolchain\mingw32` | x86 `msvcrt.dll` import archive |
| WinLibs x86_64 | `C:\Users\maco\AppData\Local\Microsoft\WinGet\Packages\BrechtSanders.WinLibs.POSIX.UCRT_Microsoft.Winget.Source_8wekyb3d8bbwe\mingw64` | x64 `msvcrt.dll` import archive |

`script/build_release.ps1` 已用上述工具完成 x86/x64 正式链接和无头回归。Crinkler 是独立链接步骤，仍使用 `script/build_crinkler.ps1` 与项目内 `tools/Crinkler.exe`。路径为当前 Windows 工作站配置。
