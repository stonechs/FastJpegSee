# V2.0.11 正式构建

日期：2026-12-10

## 交付件

目录：`dist/V2.0.11/`

| 构建 | EXE | 大小 | MAP | 大小 |
|---|---|---:|---|---:|
| x86 | `FastJpegSee-V2.0.11-x86.exe` | 34,304 B | `FastJpegSee-V2.0.11-x86.map` | 1,134,356 B |
| x64 | `FastJpegSee-V2.0.11-x64.exe` | 35,840 B | `FastJpegSee-V2.0.11-x64.map` | 1,691,179 B |
| x86 Crinkler FAST | `FastJpegSee-V2.0.11-x86_Crinkler.exe` | 9,043 B | `FastJpegSee-V2.0.11-x86_Crinkler.map` | 27,379 B |

SHA-256:

- x86: `4C3A7868F97F2880A254F587F05901DFB529751A5DDD368D773304275C04E29B`
- x64: `3BCF0BCD0055E7C1ADD37F90ACE083C597E4066FBA96C132B167FBE833C3F418`
- x86 Crinkler: `334A8F8D5D6995978467AEDD555AF2FA78BD02866BCFA47BC75D22D633D68AD0`

## C 运行库

- x86、x64 的 PE 导入表含 `msvcrt.dll`，不再含 `api-ms-win-crt-*`。
- Crinkler 构建将实际使用的 `VCRUNTIME140.dll`、`api-ms-win-crt-string-l1-1-0.dll` 和 `api-ms-win-crt-utility-l1-1-0.dll` 导入映射到 `msvcrt.dll`。格式化使用从 `msvcrt.dll` 动态解析的 `_vsnwprintf`。
- Crinkler FAST Code 分区为 12,136 B，低于 65,536 B。
- 运行时检查在空工作目录和含 `baseline.jpg` 的目录均成功启动；进程加载 `msvcrt.dll`，未加载 `vcruntime140.dll`。进程也加载了 `ucrtbase.dll`，具体由哪个间接依赖加载尚未定位。

## 构建与验证

- `script/build_release.ps1 -Architecture all`：x86、x64 构建成功。
- `script/build_crinkler.ps1`：Crinkler FAST 构建成功。
- x86/x64 无头冒烟覆盖 Meta 叠层、幻灯片、导航、删除及超长路径枚举/解码/删除。
- Crinkler 在空目录及含 JPEG 的工作目录启动成功，窗口标题分别显示无图片状态和 `1/1` 首图状态。

此版本已在本地构建，尚未推送或发布到 GitHub。
