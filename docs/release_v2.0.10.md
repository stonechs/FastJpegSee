# V2.0.10 正式构建

日期：2026-12-09

V2.0.9 常规 Release 使用 `-O3`，而 WIC 体积实验使用 `-Oz`。正式查看器的解码由 WIC 系统组件完成，应用侧主要承担 WIC/COM 调用、像素缓冲和 Direct2D 绘制；V2.0.10 将常规 Release 改为 `-Oz` 以控制 EXE 体积。

## 交付件

目录：`dist/V2.0.10/`

| 构建 | EXE | 大小 | MAP | 大小 |
|---|---|---:|---|---:|
| x86 | `FastJpegSee-V2.0.10-x86.exe` | 35,328 B | `FastJpegSee-V2.0.10-x86.map` | 1,183,625 B |
| x64 | `FastJpegSee-V2.0.10-x64.exe` | 37,376 B | `FastJpegSee-V2.0.10-x64.map` | 1,755,085 B |
| x86 Crinkler FAST | `FastJpegSee-V2.0.10-x86_Crinkler.exe` | 9,108 B | `FastJpegSee-V2.0.10-x86_Crinkler.map` | 27,865 B |

相对 V2.0.9：x86 减少 7,680 B（17.9%）；x64 减少 9,216 B（19.8%）。Crinkler 使用 `-Oz`，输出仍为 9,108 B。

SHA-256:

- x86: `0099C4D3E57E3FBF2694056A0B0FDAF59B072E180C00AA8D9448BDEE3E477A12`
- x64: `6D1860ADF94D5FEF44FE87B308FD8B53B19572CE9390A8B9D598007E9817121B`
- x86 Crinkler: `1FF690D3D54A5E61D7AC91F829A58B87869FE498346CDACD00D32A8832386B31`

## 验证

- `script/build_release.ps1 -Architecture all`：x86/x64 Release 编译成功，map 均保留。
- `script/build_release.ps1 -Architecture all -HeadlessTest` 后运行 `work/headless_smoke.ps1`：x86/x64 均通过，覆盖绘制、Tab Meta、播放、导航、删除和 311 字符以上长路径枚举/解码/删除。
- x86、x64 和 x86 Crinkler 正式 EXE 均在含 JPEG 的工作目录启动，标题到达完成解码的 `1/1` 后正常关闭。
- Crinkler FAST 布局含 12,152 B Code 与 2,216 B Data，均低于 65,536 B。

WIC 的 JPEG 像素与 EXIF 路径见 [`wic_processing.md`](wic_processing.md)。本次未做 `-O3` 与 `-Oz` 的解码速度 A/B 测量。
