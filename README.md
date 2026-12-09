# FastJpegSee

FastJpegSee 是一个使用 C、Windows Imaging Component（WIC）和 Direct2D 编写的 Windows 全屏 JPEG 查看器，目标是启动快、体积小。

## 功能

- 从进程工作目录枚举 JPEG，支持 `.jpg` 和 `.jpeg`。
- 通过 WIC 解码 JPEG 并转换为 BGRA，按比例铺满显示窗口。
- 按 `Tab` 显示文件名、图像尺寸和可用的 EXIF 信息。
- 空格切换照片；按住空格 500ms 后连续播放。
- 默认每 3 秒自动播放；按 `1`–`7` 设置秒数，按 `8` 设置 0.25 秒，按 `9` 设置 0.5 秒，按 `0` 停止。
- 右箭头切换下一张，`Backspace` 或左箭头回退。
- `F` 或回车在全屏和窗口间切换；窗口模式按当前照片比例适配，`R` 在顺序和随机播放间切换。
- 右键菜单可切换文件名/Meta 叠层、选择幻灯片间隔，并切换随机播放或全屏。
- `Delete` 删除当前照片。

## V2.0.10

x86、x64 和 x86 Crinkler FAST EXE 与 map 位于 `dist/V2.0.10/`。WIC 解码和像素格式处理路径见 [`docs/wic_processing.md`](docs/wic_processing.md)，构建与回归状态见 [`docs/project_status.md`](docs/project_status.md)。

从项目根目录运行 `script\build_release.ps1 -Architecture all` 可构建常规版本；使用 `-HeadlessTest` 会在 `work/` 生成含无头测试钩子的回归版本。

libjpeg-turbo 源码仍保存在 [`3Party/libjpeg-turbo-3.2.1/`](3Party/libjpeg-turbo-3.2.1/) 供基准对比和其他工具使用；正式查看器不再链接它。
