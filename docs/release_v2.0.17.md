# V2.0.17 交付记录

日期：2026-12-11

## 变更

- 常规 x86、x64 正式 EXE 嵌入 32×32、4-bit/16 色放大镜照片图标，使用 `assets/FastJpegSee.ico`。
- Crinkler 版本维持现有构建方式，不包含该图标资源。

## 交付件

| 架构 | 文件 | 大小 | SHA-256 |
|---|---|---:|---|
| x86 | `FastJpegSee-V2.0.17-x86.exe` | 18,944 B | `0176C63BF1EDF84B5DC0D8886B0B01228753E5887FA12DD7A1C349DDCA2881F4` |
| x64 | `FastJpegSee-V2.0.17-x64.exe` | 22,016 B | `7FCDA6A0680B7DC229F4731D1F715A4882F452C0B1C505D574C8FB7C2F3E2E65` |
| x86 Crinkler | `FastJpegSee-V2.0.17-x86_Crinkler.exe` | 9,351 B | `63FF58FD9DEF1159061AD45E27A43A045EA9AEE2DF407D84C554340340134C14` |

常规版本的 linker map 与 EXE 一同保存在 `dist/V2.0.17/`，map 未纳入 GitHub Release。

## 验证

- 使用项目正式构建脚本 `script/build_release.ps1 -Architecture all` 构建 x86、x64；编译器为 Clang 23.1.5 GNU target，GNU ld 为 2.47.20260726，优化参数沿用 `-Oz`。
- 两个 EXE 均可提取 32×32 图标，像素与所选候选 PNG 完全一致。
- x86、x64 无头回归通过；启动检查使用 1080p JPEG，确认首图解码完成。
- x86 Crinkler 沿用无图标构建方式，不包含所选图标资源。
