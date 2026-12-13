# V2.0.20 交付记录

日期：2026-12-13

## 变更

- 按 `Z` 在适屏和原图 100% 显示间切换。若原图宽高不能完整放进当前客户区，则回退适屏显示。
- 原图按 1:1 像素绘制时选用 Direct2D 最近邻采样；发生缩放时仍使用高质量立方插值。
- 退出全屏时，旋转后的原图宽、高都在当前显示器工作区对应尺寸的 50%～90% 范围内，窗口客户区按原图尺寸设置；否则将图像按可用工作区等比缩放。

## 交付件

| 架构 | 文件 | 大小 | SHA-256 |
|---|---|---:|---|
| x86 | `FastJpegSee-V2.0.20-x86.exe` | 20,480 B | `B8C9CFD25F20A57FCD6357358BB7A87C0329156DC5B17AC9B790AD45C234F86E` |
| x64 | `FastJpegSee-V2.0.20-x64.exe` | 23,040 B | `1AABF65CBD6F1223DE8A436D3E1FCBC4267C0BECD2E5718AC5C3A26634D8416C` |
| x86 Crinkler | `FastJpegSee-V2.0.20-x86_Crinkler.exe` | 9,749 B | `07AF83FC4C28B036326976AD387B8B5910BBB430866E8D50162D285A17BA533B` |

EXE 和对应 linker map 位于 `dist/V2.0.20/`；map 仅本地保留。

## 验证

- 使用 `script/build_release.ps1 -Architecture all -HeadlessTest` 构建 x86/x64 测试版；`work/headless_smoke.ps1` 对两个版本均通过。覆盖 Z 键开关、原图 1:1 最近邻采样、旋转后原图无法放入时回退高质量立方，以及已有的绘制、旋转、叠层、切图、幻灯片、删除和长路径回归。
- 常规 x86/x64 构建及 x86 Crinkler FAST 构建成功；Crinkler 脚本确认 Code 分区均小于 65,536 B。
- 三种正式 EXE 均以 `work/` 为工作目录启动，并创建窗口、加载 1080p JPEG。
