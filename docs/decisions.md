# 架构决策

## 2026-12-09：正式查看器使用 WIC 解码 JPEG

正式查看器的 JPEG 解码与 EXIF 查询由 Windows Imaging Component 提供。WIC 帧通过格式转换器输出 BGRA 后交给 Direct2D，保留现有 Direct2D 位图上传和窗口叠层路径。该选择在当前 Windows 环境实测后合入 V2.0.9；x86/x64 无头功能回归通过。

当前版本不包含 libjpeg-turbo 回退。缺少 WIC JPEG decoder 时会报告解码失败。XP SP2 等旧系统兼容性尚未确认；若需要旧系统回退，需重新评估保留 libjpeg-turbo 对 EXE 体积的影响。
