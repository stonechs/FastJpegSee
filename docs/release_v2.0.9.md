# V2.0.9 正式构建

日期：2026-12-09

## 交付件

目录：`dist/V2.0.9/`

| 构建 | EXE | 大小 | MAP | 大小 |
|---|---|---:|---|---:|
| x86 | `FastJpegSee-V2.0.9-x86.exe` | 43,008 B | `FastJpegSee-V2.0.9-x86.map` | 1,184,736 B |
| x64 | `FastJpegSee-V2.0.9-x64.exe` | 46,592 B | `FastJpegSee-V2.0.9-x64.map` | 1,754,349 B |
| x86 Crinkler FAST | `FastJpegSee-V2.0.9-x86_Crinkler.exe` | 9,108 B | `FastJpegSee-V2.0.9-x86_Crinkler.map` | 27,864 B |

SHA-256:

- x86: `4BD98820733E777DBA99D559D6A73623FBA5BAA042DF22326857CD0EB7442192`
- x64: `51242BADCA095CDDCB96683B86CD072EF296611CB2C047FC7E2BF09D142EFB68`
- x86 Crinkler: `1FF690D3D54A5E61D7AC91F829A58B87869FE498346CDACD00D32A8832386B31`

## 构建和验证

- 常规 Release：`script/build_release.ps1 -Architecture all`，使用 GCC `-O3`、LTO；WIC/COM/Direct2D 链接到系统库，保留 x86/x64 map。
- 无头回归：`script/build_release.ps1 -Architecture all -HeadlessTest` 后，`work/headless_smoke.ps1` 分别运行 x86/x64。覆盖画面颜色、Tab 信息叠层、默认幻灯片、导航、删除和 312 字符以上长路径枚举/解码/删除；两种架构均通过。
- 发布 EXE 启动检查：x86、x64、x86 Crinkler 均成功显示 `1/1` 图片标题并正常关闭。
- Crinkler：FAST 模式，输入含一个 12,152 B Code part 和一个 2,216 B Data part；均在 65,536 B 上限内。由于 WIC 输入与 V2.0 libjpeg 输入布局不同，本次采用新 FAST 布局，不复用旧映射。

## 格式链路

WIC JPEG frame（通常 24bppBGR）经 `IWICFormatConverter` 输出 32bppBGRA；WIC Metadata Query Reader 提取 EXIF；`CopyPixels` 将 BGRA 写入查看器缓冲，再由 Direct2D 创建位图。详见 [`wic_processing.md`](wic_processing.md)。

当前版本没有 libjpeg-turbo 回退。Windows XP SP2 / 缺少 WIC JPEG decoder 的系统，以及罕见 JPEG 编码未验证。
