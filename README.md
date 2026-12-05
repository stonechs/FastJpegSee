# FastJpegSee

FastJpegSee 是一个使用 C、libjpeg-turbo 和 Direct2D 编写的 Windows 全屏 JPEG 查看器，目标是启动快、体积小。

## 功能

- 从进程工作目录枚举 JPEG，支持 `.jpg` 和 `.jpeg`。
- 以 BGRA 输出并按比例铺满显示窗口。
- 按 `Tab` 显示文件名、图像尺寸和可用的 EXIF 信息。
- 空格切换照片；按住空格 500ms 后连续播放。
- 默认每 3 秒自动播放；按 `1`–`7` 设置秒数，按 `8` 设置 0.25 秒，按 `9` 设置 0.5 秒，按 `0` 停止。
- 右箭头切换下一张，`Backspace` 或左箭头回退。
- `F` 或回车在全屏和窗口间切换；窗口模式按当前照片比例适配，`R` 在顺序和随机播放间切换。
- 右键菜单可切换文件名/Meta 叠层，选择幻灯片间隔（8 为 0.25 秒、9 为 0.5 秒、0 停止），并切换随机播放或全屏。
- `Delete` 删除当前照片。

## V2.0 构建

V2.0 Release 提供 x86、x64 和 Crinkler x86 三个 EXE；链接 map 保存在本地构建目录，不作为 Release 附件。构建选项、大小、哈希和无头验证结果见 [`docs/release_v2.0.md`](docs/release_v2.0.md)。

从项目根目录运行 `script\build_release.ps1 -Architecture all` 可构建常规 x86/x64 版本；构建参数和单独的 Crinkler 发布步骤见 [`script/README.md`](script/README.md)。

源码使用 libjpeg-turbo 3.2.1；其许可证和上游说明位于 [`3Party/libjpeg-turbo-3.2.1/`](3Party/libjpeg-turbo-3.2.1/)。
