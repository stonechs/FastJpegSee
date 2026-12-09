# WIC 图像处理路径

更新日期：2026-12-09

## 正式查看器路径（V2.0.10）

```text
JPEG 文件
  -> WIC JPEG decoder / IWICBitmapFrameDecode
  -> WIC 元数据查询器读取 EXIF
  -> IWICFormatConverter：帧格式（通常为 24bppBGR）转为 32bppBGRA
  -> IWICBitmapSource::CopyPixels 写入应用 BGRA 缓冲区
  -> Direct2D 以 DXGI_FORMAT_B8G8R8A8_UNORM 创建位图
  -> Direct2D 绘制照片；GDI 单独叠加文件名和 Meta
```

WIC JPEG decoder 的原生帧通常是 24bppBGR。当前 Direct2D 位图按四字节像素创建，因此代码显式请求 `GUID_WICPixelFormat32bppBGRA`。实验测过把 24bppBGR 帧直接交给 Direct2D，返回 `WINCODEC_ERR_UNSUPPORTEDPIXELFORMAT`。虽然 WIC/Direct2D 都定义了 32bppBGR，但当前正式链路没有使用它；如需优化，可单独比较 WIC 转成 32bppBGR 与 BGRA 的时间和显示结果。

`CopyPixels` 将转换后的数据写入查看器分配的像素缓冲，Direct2D 随后据此创建自己的位图资源。文件名和 Meta 不进入照片像素缓冲，仍由 GDI 画在显示窗口上。

EXIF 由 `IWICMetadataQueryReader` 查询，不再单独扫描 JPEG APP1/TIFF。现有叠层字段包括相机厂商、机型、拍摄时间、镜头、ISO、曝光时间、光圈和焦距。

## 兼容性与验证边界

- 当前正式查看器使用 WIC 解码，不保留 libjpeg-turbo 解码回退。若系统没有可用的 WIC JPEG decoder，图片会解码失败。
- 已在当前 Windows 环境对 x86/x64 做无头回归，包括 Direct2D 画面颜色、Meta、幻灯片、导航、删除和 312 字符以上长路径。
- Windows XP SP2、缺少 WIC 的系统、CMYK JPEG 及其他罕见 JPEG 编码未在本次验证。
