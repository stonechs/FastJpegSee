# 项目状态

更新日期：2026-12-05

## 版本

- 当前版本：`V1.0.4`；`V1.0.3` 为上一个版本，`V1` 标签保留 `1.0.0` 基线。
- 每次构建将补丁位加 `0.0.1`。

## 当前状态

- JPEG 查看器使用 C、libjpeg-turbo 和 Direct2D，提供 x86 构建。
- 黑屏修复：从 Direct2D HWND render target 改为 DC render target，在 `WM_PAINT` 绑定 Windows 提供的绘制 HDC 后输出；同时检查并报告 `EndDraw` 错误。窗口过程以 GCC `optimize("O0")` 属性编译，其余代码使用 `-O3`。
- 切图时保留当前图像和位图；新图完成解码、位图创建并经 Direct2D 绘制成功后才替换旧帧。
- 按 `Tab` 切换左上角信息叠层：显示文件名、图片尺寸，以及 JPEG 可用的 EXIF 相机/镜头、拍摄时间、ISO、曝光、光圈和焦距；长内容限制在画面三分之一宽度内并折行省略。
- 使用无边框顶层窗口按主显示器物理边界全屏显示。空格按下时立即前进一张；持续按住 500ms 后开启连续播放，松开或窗口失焦后停止。
- 幻灯片默认每 3 秒播放下一张；按数字 `1`–`9` 设置对应秒数，按 `0` 停止自动播放。按左箭头回到上一张，按 `Delete` 删除当前照片并显示后续照片；手动切换或删除后从新画面重新计时。
- 图片目录统一规范为 Windows 扩展长度路径（`\\?\`；UNC 使用 `\\?\UNC\`），枚举、解码打开和删除都复用该目录；路径缓冲支持最多 32,767 个 UTF-16 字符。
- 正常启动时从进程工作目录枚举 JPEG，便于从图片目录启动/通过文件关联打开；无头测试仍可用环境变量覆盖测试目录。
- `Tab` 文件名和 Meta 由 GDI 直接绘制到窗口 HDC，位于 Direct2D 照片绘制之后，不参与照片位图缩放。
- libjpeg-turbo 静态库保留三个可选构建开关：高精度（12/16 位）、无损 JPEG、缩放 IDCT；快速整数/浮点 IDCT 固定关闭，查看器明确使用 `JDCT_ISLOW`。
- 开关名称、对应特性宏及 CMake 配置方法见 [libjpeg-turbo 特性开关说明](jpeg_turbo_feature_switches.md)。
- 当前 x86 精简构建关闭上述三个选项，保留 8 位有损 JPEG；使用 Release、SIMD、LTO、`-O3 -march=native` 和 `--gc-sections`。
- 本构建关闭栈保护和 GCC unwind 表，移除 PE 基址重定位表并关闭 DynamicBase、NXCompat，同时设置 NO_SEH 标志。查看器仍保留 C `setjmp/longjmp`，用于接住解码错误。
- 输出文件：`dist/FastJpeg-v1.0.4-x86.exe`，255,488 字节；同目录 map 为 `FastJpeg-v1.0.4-x86.map`，1,177,821 字节。

## 验证

- 工具链：`D:\tools\winlibs-i686\toolchain\mingw32\bin\i686-w64-mingw32-gcc.exe`。
- 编译：x86 WinLibs GCC 16.2.0 检测到 Alder Lake；`-O3 -DNDEBUG -march=native -mtune=native -flto -fno-stack-protector -fno-unwind-tables -fno-asynchronous-unwind-tables`，静态链接 libjpeg-turbo，使用 `--gc-sections` 并剥除符号。此输出针对本机指令集优化，其他较老 CPU 未验证。
- 无头冒烟：`powershell -NoProfile -ExecutionPolicy Bypass -File work\headless_smoke.ps1`。
- 结果通过：无头检查全屏窗口样式；1080p Direct2D 内存 DIB 中心像素为 RGB `0x35376E`；人为延迟解码时确认旧帧仍在；短按空格只前进一张；长按超过 500ms 后连续前进；验证 `Tab` 信息叠层、默认 3 秒幻灯片、`0` 停止、`1` 秒播放、Delete 删除当前文件及左箭头返回；在 292 字符目录中实际验证 JPEG 枚举、解码和删除；退出码为 0。
- 10 帧测量：`powershell -NoProfile -ExecutionPolicy Bypass -File work\measure_10_frames.ps1`；从空格按下到连续播放的第 10 帧完成绘制为 1,139.6ms，含 500ms 长按启动延迟。
- 精简构建回归：`work/headless_smoke.ps1 -ExePath work/jpeg_viewer_x86_minfeat.exe` 退出码 0；覆盖窗口绘制、信息叠层、播放与导航、删除，以及 292 字符路径下枚举、解码和删除。
- 精简库 1080p 解码：1920×1080，平均 28.774ms（34.75 张/秒）。
- V1.0.3 冒烟：`work/headless_smoke.ps1 -ExePath work/jpeg_viewer_x86_fast.exe` 退出码 0；PE 无 `.reloc`、unwind sections，DllCharacteristics 为 `0x0400`（NO_SEH）。
- V1.0.3 精简库 1080p 解码：1920×1080，ISLOW 平均 23.213ms（43.08 张/秒）。
- V1.0.4 无头冒烟命令：`work\headless_smoke.ps1 -ExePath dist\FastJpeg-v1.0.4-x86.exe -WorkingDirectory work\cwd-smoke-20261205`；EXE 位于 `dist`，图片位于独立工作目录。通过文件枚举、显示、叠层状态、播放、导航、删除和 311 字符长路径检查。
- 拷贝分析与逐帧时间记录：[docs/playback_benchmark.md](playback_benchmark.md)。
- 本地 Git 仓库于 2026-12-03 初始化；版本记录包含项目源码、文档和第三方源码，不包含构建输出与临时文件。

## 后续

- 无头测试验证了 Direct2D 的实际内存输出、窗口样式、按键计时和切帧状态；没有对物理显示器进行目视检查。
