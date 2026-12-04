# 项目状态

更新日期：2026-12-03

## 版本

- 当前版本：`V1.0.1`，对应本地 Git 标签 `V1.0.1`；`V1` 标签保留 `1.0.0` 基线。
- 每次构建将补丁位加 `0.0.1`：后续版本依次为 `1.0.2`、`1.0.3`……

## 当前状态

- JPEG 查看器使用 C、libjpeg-turbo 和 Direct2D，提供 x86 构建。
- 黑屏修复：从 Direct2D HWND render target 改为 DC render target，在 `WM_PAINT` 绑定 Windows 提供的绘制 HDC 后输出；同时检查并报告 `EndDraw` 错误。窗口过程以 GCC `optimize("O0")` 属性编译，其余代码使用 `-O3`。
- 切图时保留当前图像和位图；新图完成解码、位图创建并经 Direct2D 绘制成功后才替换旧帧。
- 按 `Tab` 切换左上角信息叠层：显示文件名、图片尺寸，以及 JPEG 可用的 EXIF 相机/镜头、拍摄时间、ISO、曝光、光圈和焦距；长内容限制在画面三分之一宽度内并折行省略。
- 使用无边框顶层窗口按主显示器物理边界全屏显示。空格按下时立即前进一张；持续按住 500ms 后开启连续播放，松开或窗口失焦后停止。
- 幻灯片默认每 3 秒播放下一张；按数字 `1`–`9` 设置对应秒数，按 `0` 停止自动播放。按左箭头回到上一张，按 `Delete` 删除当前照片并显示后续照片；手动切换或删除后从新画面重新计时。
- 图片目录统一规范为 Windows 扩展长度路径（`\\?\`；UNC 使用 `\\?\UNC\`），枚举、解码打开和删除都复用该目录；路径缓冲支持最多 32,767 个 UTF-16 字符。
- 输出文件：`work/jpeg_viewer_x86.exe`，500,238 字节。

## 验证

- 工具链：`D:\tools\winlibs-i686\toolchain\mingw32\bin\i686-w64-mingw32-gcc.exe`。
- 编译：`-O3 -DNDEBUG -ffunction-sections -fdata-sections`，静态链接 `work/libjpeg-build-x86-trim/libjpeg.a`，使用 `--gc-sections`，最后 `strip --strip-all`。
- 无头冒烟：`powershell -NoProfile -ExecutionPolicy Bypass -File work\headless_smoke.ps1`。
- 结果通过：无头检查全屏窗口样式；1080p Direct2D 内存 DIB 中心像素为 RGB `0x35376E`；人为延迟解码时确认旧帧仍在；短按空格只前进一张；长按超过 500ms 后连续前进；验证 `Tab` 信息叠层、默认 3 秒幻灯片、`0` 停止、`1` 秒播放、Delete 删除当前文件及左箭头返回；在 292 字符目录中实际验证 JPEG 枚举、解码和删除；退出码为 0。
- 10 帧测量：`powershell -NoProfile -ExecutionPolicy Bypass -File work\measure_10_frames.ps1`；从空格按下到连续播放的第 10 帧完成绘制为 1,139.6ms，含 500ms 长按启动延迟。
- 拷贝分析与逐帧时间记录：[docs/playback_benchmark.md](playback_benchmark.md)。
- 本地 Git 仓库于 2026-12-03 初始化；版本记录包含项目源码、文档和第三方源码，不包含构建输出与临时文件。

## 后续

- 无头测试验证了 Direct2D 的实际内存输出、窗口样式、按键计时和切帧状态；没有对物理显示器进行目视检查。
