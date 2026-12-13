# V2.0.18 交付记录

日期：2026-12-13

## 变更

- 全屏查看器改用普通窗口 Z 序，不再始终置顶；窗口化和再次全屏时均保持非置顶状态，允许其他应用窗口覆盖图片。
- 改动仅调整全屏切换的 `SetWindowPos` Z 序参数，不改变全屏尺寸、图片缩放和窗口样式逻辑。

## 交付件

| 架构 | 文件 | 大小 | SHA-256 |
|---|---|---:|---|
| x86 | `FastJpegSee-V2.0.18-x86.exe` | 18,944 B | `947DBA6281763CF1B7F7A773FD87E79262C3DC7D14D24F471DA27B83D1500C09` |
| x64 | `FastJpegSee-V2.0.18-x64.exe` | 22,016 B | `A3CD1D238AB8C5331DB66A3DB4FEE08B8E98FFC381A1A7C0C123B50A38300053` |
| x86 Crinkler | `FastJpegSee-V2.0.18-x86_Crinkler.exe` | 9,178 B | `22CDE3B85A0C44D94B51081FB06D749C851343A709C5BCCE1C4E7BF338C19DFF` |

EXE 和对应 linker map 保存在 `dist/V2.0.18/`。map 仅本地保留。

## 验证

- 使用 `script/build_release.ps1 -Architecture all -HeadlessTest` 构建 x86/x64 测试版，并运行 `work/headless_smoke.ps1`；两种架构回归通过。
- Win32 窗口测试覆盖启动全屏、按 `F` 切为窗口、再次按 `F` 回到全屏；各状态的 `WS_EX_TOPMOST` 均未设置，激活其他窗口后可覆盖查看器。
- x86、x64、Crinkler 正式版均使用 1080p JPEG 做了 Win32 窗口测试；各状态的 `WS_EX_TOPMOST` 都未设置，激活普通窗口后可覆盖查看器。
- Crinkler 构建成功；沿用原有 `wcscpy` 弃用提示，共 4 条编译警告。
