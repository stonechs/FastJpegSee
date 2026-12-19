# 项目状态

更新日期：2026-12-19

## 当前版本

源码版本为 `V2.0.23`。JPEG 查看器的图像解码和 EXIF 读取使用 Windows Imaging Component（WIC），窗口、目录枚举、播放控制和 Direct2D 绘制仍由 C 实现。

## V2.0.23：幻灯片计时和电源管理

- 切图开始解码前启动下一轮幻灯片计时，解码和绘制时间计入间隔。
- 幻灯片开启且有图片时请求系统和显示器保持唤醒；停止播放或退出时释放请求。
- 构建和验证见 [V2.0.23 交付记录](release_v2.0.23.md)。

## V2.0.22：DPI 尺寸、照片历史和列表提示

- 启动时启用 Per-Monitor V2 DPI awareness；较旧系统动态回退到系统 DPI awareness，避免 Windows 将屏幕尺寸虚拟化为逻辑像素。
- 删除照片后保留并重排有效导航历史；连续按左箭头会继续回退，不会在两张照片间反复跳转。
- Tab 信息叠层增加当前序号和目录 JPEG 总数；顺序播放到列表末尾绕回首图时显示短暂屏幕提示。
- x86、x64 无头回归均通过，覆盖删除后连续回退、图片序号/总数、列表末尾提示，以及既有导航与长路径测试。
- 正式交付件已重建：x86 21,504 B、x64 24,576 B、x86 Crinkler 10,353 B，map 文件随标准构建输出。
- 2560×1440 屏幕下的 x86 实际显示待用户手动验证；交付目录为 `dist/V2.0.22`。
- 交付记录与 SHA-256 见 [`release_v2.0.22.md`](release_v2.0.22.md)。

## V2.0.20：原图尺寸显示

- 按 `Z` 在适屏和原图 100% 显示间切换；图片完整放不进客户区时自动适屏。原图 1:1 绘制使用最近邻采样，不做缩放滤镜；需要缩放时继续使用 Direct2D 高质量立方插值。
- 退出全屏时，旋转后的图片宽、高都在显示器工作区对应尺寸的 50%～90% 范围内，窗口客户区按原图尺寸创建；否则按可用工作区等比缩放。
- x86/x64 无头回归覆盖 Z 键、1:1 最近邻和超出客户区时回退高质量立方；三种正式构建见 [`release_v2.0.20.md`](release_v2.0.20.md)。

## V2.0.19：高质量立方图像缩放

- 图像绘制改用 Direct2D 1.1 device context，并在缩放时使用高质量立方插值；呈现通过 GDI 兼容目标保留现有 HDC 窗口与叠层路径。
- x86、x64、Crinkler 构建、体积和图像回归见 [`release_v2.0.19.md`](release_v2.0.19.md)。

## V2.0.18：全屏窗口不再始终置顶

- 全屏显示仍覆盖所在显示器，但保持普通窗口 Z 序，不会置于其他置顶窗口之上；退出全屏时明确清除置顶状态。
- x86、x64 和 x86 Crinkler 构建及窗口 Z 序验证见 [`release_v2.0.18.md`](release_v2.0.18.md)。

## V2.0.17：正式版嵌入 32×32 图标

- 将选定的放大镜照片图标作为 32×32、4-bit/16 色 Windows 图标资源嵌入常规 x86、x64 正式 EXE。x86 Crinkler 构建保持原状，不包含图标。
- x86、x64 正式 EXE 均读回到与候选图一致的 32×32 图标；构建与文件哈希见 [`release_v2.0.17.md`](release_v2.0.17.md)。

## V2.0.16：空目录时打开文件选择框

- 启动时若当前工作目录没有 JPG/JPEG 图片，窗口创建后自动弹出文件选择框；已用正式 x64 EXE 在空目录中确认出现，取消后查看器正常留在无图片状态，仍可按 `L` 手动选择。
- 通过文件关联打开有效图片或目录中有 JPEG 时，不自动弹框。
- x86/x64 无头回归覆盖空目录触发选择框请求及既有功能。x86/x64/Crinkler 正式构建与启动检查见 [`release_v2.0.16.md`](release_v2.0.16.md)。

## V2.0.15：Ctrl+R 顺时针旋转

- 按 `Ctrl+R` 顺时针旋转 90°；连续按切换到 180°、270°、0°。方向按旋转后的宽高比适配画面。
- 旋转角度保存在查看器状态中，浏览下一张或上一张时不重置。
- x86/x64 无头回归覆盖旋转角度循环、渲染方向变化和跨照片保留；x86、x64、Crinkler 正式件均通过 1080p 首图启动检查。构建与交付见 [`release_v2.0.15.md`](release_v2.0.15.md)。

## V2.0.14：同步 WIC 解码

- WIC 解码在窗口线程同步执行，移除解码工作线程、旧任务取消、完成消息和退出时的线程回收；保留候选帧绘制完成后再替换旧帧的显示流程。
- x86、x64 和 x86 Crinkler 三种正式构建均重新构建并通过首图启动检查；x86/x64 无头构建无告警，无头回归覆盖滚轮、键盘导航、空格连播、幻灯片、删除、Meta 和超长路径。
- 同步解码会在解码期间暂时阻塞窗口消息处理。体积、性能、测试和交付件详见 [`release_v2.0.14.md`](release_v2.0.14.md)。

## V2.0.13：L 键打开 JPEG、鼠标滚轮切图

- 按 `L` 打开 JPEG 文件选择框。选择文件后，查看器重建该目录的 JPEG 列表，仍按修改时间降序排列，并优先显示用户选中的文件；取消不改变当前状态。
- 滚轮上滚回到上一张，下滚前进到下一张。切图复用已有导航路径并重启幻灯片计时。
- 常规 x86/x64 链接 `comdlg32.dll`；Crinkler 输入也增加 `comdlg32.lib`。
- x86、x64 无头回归通过，包含滚轮上下切换及既有幻灯片、导航、删除、叠层和长路径检查。三种正式构建均生成并通过启动检查。`L` 文件框选图交互仍待用户手动确认。
- 交付件和 SHA-256 见 [`release_v2.0.13.md`](release_v2.0.13.md)。

## V2.0.12：正式 x86/x64 构建改用 Clang GNU target + GNU ld

- 常规 x86/x64 使用 Clang 23.1.5 的 GNU target 和 MinGW GNU ld 2.47.20260726，编译启用 `-Oz`，不启用 LTO。当前环境没有可供 GNU ld 使用的兼容 `LLVMgold.dll`；GNU ld 直接链接原生 COFF 对象。
- 使用自定义 `FastJpegEntry`、`-nostartfiles -nostdlib`，并从 map 确认未链接 MinGW CRT 启动、TLS 初始化、异常处理器或伪重定位运行时代码。GNU ld map 中存在同地址的空伪重定位边界符号，不包含重定位项或运行时处理器。
- PE 动态导入 `msvcrt.dll`，没有 UCRT/API-set CRT 导入；x86/x64 均无 `.reloc` 或 `.pdata` 节。
- x86 为 17,408 B，map 为 771,570 B；x64 为 20,992 B，map 为 1,237,823 B。相比替换前的 GCC 正式件，x86 缩小 3,072 B（15%），x64 大小相同。
- x86 Crinkler 正式件沿用原构建，大小 9,285 B，Code 分区 11,979 B。
- x86 无头冒烟通过；x64 首次运行的 1 秒幻灯片断言失败，立即重跑及独立连续三次复测均通过，未能复现。其他覆盖包括叠层、导航、删除和 322 字符以上路径枚举/解码/删除。替换前 LLD 交付件备份在 `work/backup-v2.0.12-pre-clang-gnu-20261210/`。详细交付件和 SHA-256 见 [`release_v2.0.12.md`](release_v2.0.12.md)。

## V2.0.11：C 运行库依赖

- 三种正式构建均将 C 运行库调用动态链接到系统 `msvcrt.dll`。x86/x64 使用 GCC `-mcrtdll=msvcrt-os`；Crinkler 将当前使用的 VCRUNTIME140、UCRT 字符串和排序函数导入映射至 `msvcrt.dll`。
- Crinkler 格式化路径通过 `GetProcAddress` 从 `msvcrt.dll` 取得 `_vsnwprintf`，避免导入 UCRT 的 `__stdio_common_vswprintf`。
- x86、x64 冒烟通过；Crinkler 空目录及含 JPEG 启动均通过。导入与运行时模块检查未发现 `VCRUNTIME140.dll`。进程仍加载 `ucrtbase.dll`，具体由哪个间接依赖加载尚未定位；查看器自身的 CRT 导入已改为 `msvcrt.dll`。
- 本地交付件和 SHA-256 见 [`release_v2.0.11.md`](release_v2.0.11.md)。此版本尚未推送或发布到 GitHub。

## 上一正式发布 V2.0.10

## V2.0.10 改动与验证

- WIC JPEG frame 通常以 24bppBGR 提供；正式路径由 `IWICFormatConverter` 转为 32bppBGRA，`CopyPixels` 写入缓冲区，再交给 Direct2D。
- EXIF 改为通过 WIC Metadata Query Reader 查询。
- 发布构建脚本已切换为直接链接系统 WIC、COM 和 Direct2D 库；常规 Release 使用 GCC `-Oz`，x86/x64 均生成 map。
- x86、x64 无头冒烟通过：绘制、Tab 信息叠层、幻灯片、导航、删除及 311 字符以上路径枚举/解码/删除。
- x86 正式 EXE：`dist/V2.0.10/FastJpegSee-V2.0.10-x86.exe`，35,328 B；map 为 1,183,625 B。
- x64 正式 EXE：`dist/V2.0.10/FastJpegSee-V2.0.10-x64.exe`，37,376 B；map 为 1,755,085 B。
- 2026-12-09 已推送源码并发布 [GitHub V2.0.10 Release](https://github.com/stonechs/FastJpegSee/releases/tag/V2.0.10)，包含 x86、x64、x86 Crinkler 三个 EXE；下载后 SHA-256 与本地文件核对一致，map 文件未上传。

## V2.0.10 遗留事项

- x86 Crinkler FAST 为 WIC 输入重新构建，EXE 为 9,108 B，map 为 27,865 B；新的 Code part 为 12,152 B，小于 65,536 B。旧 V2.0 reuse 映射保留为历史文件，本次未套用。V2.0.10 x86/x64 Release 从 V2.0.9 的 -O3 改为 -Oz，分别缩小 7,680 B（17.9%）和 9,216 B（19.8%）。
- WIC 无 libjpeg-turbo 回退；XP SP2 或缺少 WIC JPEG decoder 的系统未验证。
- `32bppBGR` 输出尚未替代 BGRA，当前没有对这两种格式做性能比较。
