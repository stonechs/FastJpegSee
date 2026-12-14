# V2.0.22 交付记录

日期：2026-12-14

## 变更

- 启动时启用 Per-Monitor V2 DPI awareness；不支持该 API 的系统回退到系统 DPI awareness。
- 删除照片后保留并修正仍有效的浏览历史，连续按左箭头可继续回退。
- Tab 信息叠层显示当前照片序号和目录 JPEG 总数。
- 顺序播放从列表尾部绕回首张时显示短暂提示。

## 交付件

| 架构 | 文件 | 大小 | SHA-256 |
|---|---|---:|---|
| x86 | `FastJpegSee-V2.0.22-x86.exe` | 21,504 B | `8EBA59D05DED216384B8044C79CCB15B8391F490399A887464E34A52FA244B89` |
| x64 | `FastJpegSee-V2.0.22-x64.exe` | 24,576 B | `81F73B26469D23E65A80026DCF2C94FAFDF615216CFDAA0E01F3ADAFA82E09F3` |
| x86 Crinkler | `FastJpegSee-V2.0.22-x86_Crinkler.exe` | 10,353 B | `05DCD2CE762B1475AB7A13316E9C8EA2EE5E51D1A0A33774B556B9801B270F52` |

EXE 与 linker map 位于 `dist/V2.0.22/`。map 文件只保留在本地，不上传到 Release。

## 验证

- `script/build_release.ps1 -Architecture all -HeadlessTest` 构建 x86/x64 测试版；`work/headless_smoke.ps1` 在两个架构均通过，覆盖删除后连续回退、序号/总数、尾部绕回提示，以及既有导航、幻灯片和长路径测试。
- x86、x64 标准构建成功；x86 Crinkler FAST 构建成功，分区检查通过。
- 2560×1440 屏幕下的实际显示待用户手动验证。
