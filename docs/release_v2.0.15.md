# V2.0.15 交付件

日期：2026-12-10

## 改动

- 按 `Ctrl+R` 顺时针旋转 90°，继续按依次切换 180°、270°、0°。
- 旋转由 Direct2D 绘制变换完成，按旋转后的宽高比适配窗口；切换照片时保留当前旋转角度。
- 未按 Ctrl 时，`R` 仍切换随机播放。

## 构建与验证

- 标准 x86/x64 Release：`script/build_release.ps1 -Architecture all`，Clang GNU target + GNU ld，`-Oz`。
- x86 Crinkler FAST：`script/build_crinkler.ps1`；未压缩 Code 为 11,883 B，低于 65,536 B 上限。
- x86/x64 无头冒烟通过：验证 Ctrl+R 四档循环、旋转后画面采样变化、连续按键去重、切换照片后角度保留，并覆盖既有 Tab 元数据、幻灯片、导航、删除和 322 字符以上路径操作。
- 三种正式 EXE 均通过启动检查并显示首张 1080p 图片。
- Crinkler 编译有 4 条既有 `wcscpy` 弃用警告；构建成功。标准 x86/x64 构建无告警。

## 文件大小与哈希

目录：`dist/V2.0.15/`。map 与 EXE 一同保留在本地交付目录；map 不上传 GitHub Release。

| 构建 | EXE 大小 | MAP 大小 |
|---|---:|---:|
| x86 | 17,920 B | 770,603 B |
| x64 | 20,480 B | 1,236,061 B |
| x86 Crinkler FAST | 9,008 B | 28,177 B |

SHA-256：

- x86：`334D566EE51694FDC9348D58ADDA7895956498EB76FE684CF1A5D13C7F0F296B`
- x64：`017F660A226C6224D899EEF39CE77C27438E0597F13ABF78AB00D33D453F8D34`
- x86 Crinkler：`CE86F4436331C98D88660C7C4D691369911B8B9EF10252DF9377CFA6539AE3DB`

## 交付路径

- `dist/V2.0.15/FastJpegSee-V2.0.15-x86.exe`
- `dist/V2.0.15/FastJpegSee-V2.0.15-x64.exe`
- `dist/V2.0.15/FastJpegSee-V2.0.15-x86_Crinkler.exe`

GitHub Release 仅上传上述三个 EXE；map 文件保留在本地交付目录。
