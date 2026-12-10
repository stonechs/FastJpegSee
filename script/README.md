# FastJpeg 构建脚本

从项目根目录运行。中间构建目录在 `work/`，正式 EXE 和 map 位于 `dist/<版本>/`。

## 常规 WIC Release

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File script\build_release.ps1 -Architecture all
```

支持 `x86`、`x64` 或 `all`。版本默认读取根目录 `VERSION`；可通过 `-Version` 覆盖。正式构建保留 map，链接 WIC、COM、Direct2D 系统库，不链接 libjpeg-turbo。使用 `-HeadlessTest` 可在 `work/` 生成带测试钩子的构建；该选项不写入 `dist/`。

常规 x86/x64 使用 Clang 23.1.5 的 MSVC COFF target 编译，并由 LLVM `lld-link` 23.1.5 完成 LTO 链接。构建启用 `-Oz`、函数/数据分节并关闭栈保护；链接时使用自定义入口、`/nodefaultlib`、`/fixed` 和 `/dynamicbase:no`。x86 不含 `.pdata`；x64 保留 36 B Windows unwind 目录。C 运行库通过现有 MSVCRT 兼容路径动态导入 `msvcrt.dll`，不直接导入 UCRT。使用 `-HeadlessTest` 会在 `work/` 生成带测试钩子的构建；该选项不写入 `dist/`。

## WIC 处理路径

JPEG 由 WIC 解码；WIC 元数据查询器读取 EXIF。WIC 帧转成 32bppBGRA 后复制到查看器缓冲，再由 Direct2D 创建位图。说明见 [`../docs/wic_processing.md`](../docs/wic_processing.md)。

## Crinkler

Crinkler 是单独的正式发布步骤，不由常规构建调用：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File script\build_crinkler.ps1
```

WIC 代码改用系统 WIC/COM 导入库，不再链接 libjpeg 静态库。Crinkler 将 VCRUNTIME140 和当前使用的 UCRT 字符串/排序函数导入映射到系统 `msvcrt.dll`；格式化函数 `_vsnwprintf` 运行时从 `msvcrt.dll` 解析。对修改后的输入首次使用 Crinkler FAST 新建布局；如已生成并验证了匹配的 reuse 文件，可用 `-ReuseFile script\<文件名>.reuse` 并使用 `/REUSEMODE:ALL`。脚本会检查 Code 分区均小于 65,536 B，map 与 EXE 一同输出。旧 `FastJpegSee-V2.0-reuse-compact.reuse` 属于 libjpeg 版本，不应用于 WIC 输入。

libjpeg-turbo 的静态库构建和解码基准脚本仍用于对比测试，不参与正式查看器链接。
