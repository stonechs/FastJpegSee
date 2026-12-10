# V2.0.13 交付件

日期：2026-12-10

## 改动

- `L` 键打开 JPEG 文件选择框。选图后，查看器切换到所选文件所在目录，按修改时间降序列出 JPEG，并直接显示所选文件；取消选择保持当前浏览状态。
- 鼠标滚轮上滚显示上一张，下滚显示下一张。两种方向都使用现有切图逻辑，并重新计时幻灯片。
- 标准构建新增 `comdlg32.dll` 导入；Crinkler 链接增加 `comdlg32.lib`。

## 构建与测试

- 标准 Release：`script/build_release.ps1 -Architecture all`，Clang GNU target + GNU ld，`-Oz`。
- Crinkler：`script/build_crinkler.ps1`，FAST 链接；Code 未压缩分区为 12,667 B，小于 65,536 B。
- x86/x64 无头测试构建和冒烟通过，覆盖滚轮下滚到下一张、上滚返回上一张，及既有叠层、幻灯片、导航、删除和 322 字符以上长路径测试。
- x86、x64、Crinkler 正式 EXE 均通过启动存活检查。`dumpbin` 确认常规 x86/x64 导入 `COMDLG32.DLL` 和 `msvcrt.dll`。
- `L` 文件选择框已编译进三种正式件；自动化尚未可靠完成真实对话框选图，等待用户手动确认。

## 文件大小与哈希

目录：`dist/V2.0.13/`。正式 map 与 EXE 一同保留。

| 构建 | EXE 大小 | MAP 大小 |
|---|---:|---:|
| x86 | 19,456 B | 775,899 B |
| x64 | 21,504 B | 1,244,717 B |
| x86 Crinkler FAST | 9,618 B | 28,458 B |

SHA-256：

- x86：`C8D1063D301144E47DB47CB29D387CBC10FB2ADEA95309C14C83FDFBC267D3A7`
- x64：`39608761AFA1674E2A0C3AF73CB9A11E554C31630DDFE8B5A2B24080613DC36E`
- x86 Crinkler：`807B9B6ABB5804AE2A6579BF0E16EB065C7D89C854882244004A34AF2D1CFE2E`

## 交付路径

- `dist/V2.0.13/FastJpegSee-V2.0.13-x86.exe`
- `dist/V2.0.13/FastJpegSee-V2.0.13-x64.exe`
- `dist/V2.0.13/FastJpegSee-V2.0.13-x86_Crinkler.exe`

GitHub 尚未推送或发布。
