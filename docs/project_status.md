# 项目状态

更新日期：2026-12-10

## 当前版本

源码版本为 `V2.0.12`。JPEG 查看器的图像解码和 EXIF 读取使用 Windows Imaging Component（WIC），窗口、目录枚举、播放控制和 Direct2D 绘制仍由 C 实现。

## V2.0.12：精简 MinGW 启动支持

- x86/x64 GCC 构建改用自定义 `FastJpegEntry`，通过 `-nostartfiles -nostdlib` 排除 MinGW 启动、TLS、CRT 异常处理和伪重定位支持对象，只显式链接所需 Windows 库、`msvcrt.dll` 和 GCC 必要辅助函数。
- 全屏/窗口尺寸比例计算改用 Windows `MulDiv`，移除 x86 `__divdi3` 与 Crinkler `__aulldiv`。
- map 中已确认不含 `crt2u`、`gccmain`、`ucrtexewin`、MinGW TLS、CRT 异常处理、伪重定位对象和上述 64 位除法 helper；x86/x64 直接导入 `msvcrt.dll`。
- x86 为 20,480 B，x64 为 20,992 B，较 V2.0.11 分别减少 13,824 B（40.3%）和 14,848 B（41.4%）；x86 Crinkler 为 9,285 B，Code 分区 11,979 B。
- 无头冒烟覆盖叠层、幻灯片、导航、删除和 344 字符以上路径枚举/解码/删除。详细交付件、map 和 SHA-256 见 [`release_v2.0.12.md`](release_v2.0.12.md)。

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
