# 项目状态

更新日期：2026-12-09

## 当前版本

源码版本为 `V2.0.10`。JPEG 查看器的图像解码和 EXIF 读取已切换到 Windows Imaging Component（WIC），窗口、目录枚举、播放控制和 Direct2D 绘制仍由 C 实现。

## 本次改动与验证

- WIC JPEG frame 通常以 24bppBGR 提供；正式路径由 `IWICFormatConverter` 转为 32bppBGRA，`CopyPixels` 写入缓冲区，再交给 Direct2D。
- EXIF 改为通过 WIC Metadata Query Reader 查询。
- 发布构建脚本已切换为直接链接系统 WIC、COM 和 Direct2D 库；常规 Release 使用 GCC `-Oz`，x86/x64 均生成 map。
- x86、x64 无头冒烟通过：绘制、Tab 信息叠层、幻灯片、导航、删除及 311 字符以上路径枚举/解码/删除。
- x86 正式 EXE：`dist/V2.0.10/FastJpegSee-V2.0.10-x86.exe`，35,328 B；map 为 1,183,625 B。
- x64 正式 EXE：`dist/V2.0.10/FastJpegSee-V2.0.10-x64.exe`，37,376 B；map 为 1,755,085 B。
- 2026-12-09 已推送源码并发布 [GitHub V2.0.10 Release](https://github.com/stonechs/FastJpegSee/releases/tag/V2.0.10)，包含 x86、x64、x86 Crinkler 三个 EXE；下载后 SHA-256 与本地文件核对一致，map 文件未上传。

## 遗留事项

- x86 Crinkler FAST 为 WIC 输入重新构建，EXE 为 9,108 B，map 为 27,865 B；新的 Code part 为 12,152 B，小于 65,536 B。旧 V2.0 reuse 映射保留为历史文件，本次未套用。V2.0.10 x86/x64 Release 从 V2.0.9 的 -O3 改为 -Oz，分别缩小 7,680 B（17.9%）和 9,216 B（19.8%）。
- WIC 无 libjpeg-turbo 回退；XP SP2 或缺少 WIC JPEG decoder 的系统未验证。
- `32bppBGR` 输出尚未替代 BGRA，当前没有对这两种格式做性能比较。
