# V2.0.19 交付记录

日期：2026-12-13

## 变更

- 用 Direct2D 1.1 `ID2D1DeviceContext::DrawBitmap` 的 `D2D1_INTERPOLATION_MODE_HIGH_QUALITY_CUBIC` 替代 Direct2D 1.0 的线性插值。
- D2D 1.1 通过 D3D11 BGRA 设备创建；硬件设备不可用时回退到 WARP。图像画入 GDI 兼容的 BGRA 目标，再经 HDC 呈现，保留现有窗口和 GDI 文件名叠层。
- Direct2D 1.1 需要 Windows 8 或安装 Platform Update 的 Windows 7。JPEG 解码仍由 WIC 完成。

## 交付件

| 架构 | 文件 | 大小 | SHA-256 |
|---|---|---:|---|
| x86 | `FastJpegSee-V2.0.19-x86.exe` | 20,480 B | `19C37C4539EFDF8073A1E272106C2EF37C7F925EC558E402B99419832D5EAF13` |
| x64 | `FastJpegSee-V2.0.19-x64.exe` | 22,528 B | `6FA89BF1626FD34584D8836E1D595D51E3ECDF6E98691D865D98D1675C941A10` |
| x86 Crinkler | `FastJpegSee-V2.0.19-x86_Crinkler.exe` | 9,472 B | `95AC0489CBECA6A565982056B10632ED546A0D6C12F5C47474399183E2FDD7D8` |

EXE 和对应 linker map 位于 `dist/V2.0.19/`；map 仅本地保留。

相比 V2.0.18，x86 增加 1,536 B，x64 增加 512 B，Crinkler 增加 294 B。

## 验证

- 使用 `script/build_release.ps1 -Architecture all -HeadlessTest` 构建 x86/x64 测试版，`work/headless_smoke.ps1` 回归通过；覆盖绘制像素、旋转、叠层、切图、幻灯片、删除和长路径。
- 三种正式版使用 1080p JPEG 做窗口启动和绘制检查，屏幕输出非黑；标题确认首图解码完成。
- Crinkler 构建成功；沿用现有 `wcscpy` 弃用提示，共 4 条警告。
