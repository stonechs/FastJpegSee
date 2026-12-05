# FastJpegSee

FastJpegSee 是一个使用 C、libjpeg-turbo 和 Direct2D 编写的 Windows 全屏 JPEG 查看器，目标是启动快、体积小。

## 功能

- 从进程工作目录枚举 JPEG，支持 `.jpg` 和 `.jpeg`。
- 以 BGRA 输出并按比例铺满显示窗口。
- 按 `Tab` 显示文件名、图像尺寸和可用的 EXIF 信息。
- 空格切换照片；按住空格 500ms 后连续播放。
- 默认每 3 秒自动播放；按 `1`–`9` 修改间隔，按 `0` 停止。
- 左箭头返回上一张，`Delete` 删除当前照片。

## V2.0 构建

正式构建包括 x86、x64 和 Crinkler x86；三个版本的 EXE 与链接 map 可从 [GitHub V2.0 Release](https://github.com/stonechs/FastJpegSee/releases/tag/V2.0) 下载。构建选项、大小、哈希和无头验证结果见 [`docs/release_v2.0.md`](docs/release_v2.0.md)。

从项目根目录运行 `script\build_release.ps1 -Architecture all` 可构建常规 x86/x64 版本；构建参数和单独的 Crinkler 发布步骤见 [`script/README.md`](script/README.md)。

源码使用 libjpeg-turbo 3.2.1；其许可证和上游说明位于 [`3Party/libjpeg-turbo-3.2.1/`](3Party/libjpeg-turbo-3.2.1/)。
