# V2.0.14 交付件

日期：2026-12-10

## 改动

- WIC 图像解码改为窗口线程同步执行，删除解码工作线程、旧任务取消和对应消息处理，以缩小程序。
- 保留候选帧绘制成功后再替换当前画面的流程；用户切图时仍保留上一帧，避免中间黑屏。
- 集成 V2.0.13 的 `L` 文件选择框与鼠标滚轮切图。

## 构建与验证

- 标准 Release：`script/build_release.ps1 -Architecture all`，Clang GNU target + GNU ld，`-Oz`。
- Crinkler：`script/build_crinkler.ps1`，FAST 链接；未压缩 Code 为 11,611 B，低于 65,536 B 分区上限。
- x86、x64 无头冒烟测试通过：首帧非黑、Direct2D 绘制、Tab 文件名/EXIF、滚轮、空格短按/长按、定时播放、删除，以及 322 字符以上路径的枚举、解码和删除。
- x86、x64、Crinkler 正式 EXE 均通过启动检查，成功显示 1080p 样图并正常退出。
- 无头测试专用代码的环境变量缓冲区长度探测已改为 `GetEnvironmentVariableW(..., NULL, 0)`；x86/x64 无头构建无编译告警，回归通过。
- 同步解码实验使用同一张 1080p JPEG 测量切图到绘制：异步版本中位数 79.83 ms、P90 110.57 ms；同步版本中位数 65.64 ms、P90 68.43 ms。该数据是本机单样图实验结果；同步解码期间窗口线程会暂时停止处理消息，实际阻塞时间随图片和机器变化。
- `L` 文件选择框自动化未完成真实对话框选图验证，交互仍待手工确认。

## 文件大小与哈希

目录：`dist/V2.0.14/`。正式 map 与 EXE 一同输出；map 不作为 GitHub Release 交付件。

| 构建 | EXE 大小 | MAP 大小 |
|---|---:|---:|
| x86 | 17,920 B | 770,603 B |
| x64 | 20,480 B | 1,236,109 B |
| x86 Crinkler FAST | 9,022 B | 27,613 B |

SHA-256：

- x86：`1E31038ABE402930A0B7E5B0D7A92ED603C14E76039CEF2F73E4B63C454E079C`
- x64：`8D77B7D03CF64DAFC45410DDA4D7E2EAE4E93EC6A731D34E09A03FF575EC3755`
- x86 Crinkler：`196A4DE0C8219A23069A79C337C62F36C8D60F08C5A6E09B408313589A15A6C6`

## 交付路径

- `dist/V2.0.14/FastJpegSee-V2.0.14-x86.exe`
- `dist/V2.0.14/FastJpegSee-V2.0.14-x64.exe`
- `dist/V2.0.14/FastJpegSee-V2.0.14-x86_Crinkler.exe`

GitHub 尚未推送或发布。
