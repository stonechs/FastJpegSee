# V2.0.16 交付件

日期：2026-12-11

## 改动

- 启动时若工作目录没有 JPG/JPEG，窗口创建后自动弹出 JPEG 文件选择框。
- 取消对话框后查看器继续运行，保留无图片状态；仍可按 `L` 再次选图。
- 从文件关联打开有效 JPEG，或目录中已有 JPEG 时，不自动弹出选择框。

## 构建与验证

- 标准 x86/x64 Release：`script/build_release.ps1 -Architecture all`，Clang GNU target + GNU ld，`-Oz`。
- x86 Crinkler FAST：`script/build_crinkler.ps1`；未压缩 Code 为 11,835 B，低于 65,536 B 上限。
- x86/x64 无头回归通过：空目录时触发文件选择请求，以及 Ctrl+R 旋转、Tab 元数据、导航、幻灯片、删除和 322 字符以上路径测试。
- x64 正式 EXE 在真实空目录启动后出现标题为 `Open JPEG image` 的 Windows `#32770` 文件对话框；取消后查看器保留运行并正常关闭。
- x86、x64、Crinkler 正式 EXE 在有 1080p JPEG 的目录中均显示首图、未误弹选择框并正常关闭。
- Crinkler 构建输出 4 条已有 `wcscpy` 弃用警告；构建成功。标准 x86/x64 构建无告警。

## 文件大小与哈希

目录：`dist/V2.0.16/`。map 与 EXE 一同保留在本地交付目录；map 不上传 GitHub Release。

| 构建 | EXE 大小 | MAP 大小 |
|---|---:|---:|
| x86 | 17,920 B | 770,722 B |
| x64 | 20,992 B | 1,236,236 B |
| x86 Crinkler FAST | 9,351 B | 28,259 B |

SHA-256：

- x86：`5B7D6206F4D4AA8E3F96950CB680958E632EA4FCDE9944395DFD71FAECC23E43`
- x64：`C529D71926FDBFE11C8A8E42CCD75E0A82F766DB4D15578214A94FAC49D6C03E`
- x86 Crinkler：`63FF58FD9DEF1159061AD45E27A43A045EA9AEE2DF407D84C554340340134C14`

## 交付路径

- `dist/V2.0.16/FastJpegSee-V2.0.16-x86.exe`
- `dist/V2.0.16/FastJpegSee-V2.0.16-x64.exe`
- `dist/V2.0.16/FastJpegSee-V2.0.16-x86_Crinkler.exe`

尚未推送或发布 GitHub Release。
