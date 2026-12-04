#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wincodec.h>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <chrono>

template<class T> static void release(T *&p) { if (p) { p->Release(); p = nullptr; } }

int main(int argc, char **argv)
{
  const char *path = argc > 1 ? argv[1] : "work/1080p_test.jpg";
  FILE *f = std::fopen(path, "rb");
  if (!f || std::fseek(f, 0, SEEK_END) != 0) { std::fprintf(stderr, "Cannot open %s\n", path); return 1; }
  long fileSize = std::ftell(f);
  if (fileSize <= 0 || std::fseek(f, 0, SEEK_SET) != 0) { std::fclose(f); return 1; }
  std::vector<BYTE> jpeg((size_t)fileSize);
  if (std::fread(jpeg.data(), 1, jpeg.size(), f) != jpeg.size()) { std::fclose(f); return 1; }
  std::fclose(f);

  HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
  if (FAILED(hr)) { std::fprintf(stderr, "COM init failed: 0x%08lx\n", (unsigned long)hr); return 1; }
  IWICImagingFactory *factory = nullptr;
  hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                        IID_IWICImagingFactory, (void **)&factory);
  if (FAILED(hr)) { std::fprintf(stderr, "WIC factory failed: 0x%08lx\n", (unsigned long)hr); CoUninitialize(); return 1; }

  UINT width = 0, height = 0;
  std::vector<BYTE> pixels;
  auto decode = [&]() -> HRESULT {
    IWICStream *stream = nullptr;
    IWICBitmapDecoder *decoder = nullptr;
    IWICBitmapFrameDecode *frame = nullptr;
    IWICFormatConverter *converter = nullptr;
    HRESULT result = factory->CreateStream(&stream);
    if (SUCCEEDED(result)) result = stream->InitializeFromMemory(jpeg.data(), (DWORD)jpeg.size());
    if (SUCCEEDED(result)) result = factory->CreateDecoderFromStream(stream, nullptr, WICDecodeMetadataCacheOnDemand, &decoder);
    if (SUCCEEDED(result)) result = decoder->GetFrame(0, &frame);
    if (SUCCEEDED(result)) result = frame->GetSize(&width, &height);
    if (SUCCEEDED(result)) result = factory->CreateFormatConverter(&converter);
    if (SUCCEEDED(result)) result = converter->Initialize(frame, GUID_WICPixelFormat24bppRGB,
      WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom);
    if (SUCCEEDED(result)) {
      pixels.resize((size_t)width * height * 3);
      result = converter->CopyPixels(nullptr, width * 3, (UINT)pixels.size(), pixels.data());
    }
    release(converter); release(frame); release(decoder); release(stream);
    return result;
  };

  hr = decode(); // warm-up
  if (FAILED(hr)) { std::fprintf(stderr, "WIC decode failed: 0x%08lx\n", (unsigned long)hr); release(factory); CoUninitialize(); return 1; }
  int iterations = 0;
  auto start = std::chrono::steady_clock::now();
  std::chrono::duration<double> elapsed;
  do {
    hr = decode();
    if (FAILED(hr)) { std::fprintf(stderr, "WIC decode failed: 0x%08lx\n", (unsigned long)hr); release(factory); CoUninitialize(); return 1; }
    ++iterations;
    elapsed = std::chrono::steady_clock::now() - start;
  } while (elapsed.count() < 2.0);

  std::printf("API: Windows Imaging Component (WIC), 24-bit RGB output\nImage: %s\nJPEG bytes: %zu\nDimensions: %u x %u\n",
              path, jpeg.size(), width, height);
  std::printf("Timed iterations: %d\nAverage decode: %.3f ms\nThroughput: %.2f images/s\n",
              iterations, elapsed.count() * 1000.0 / iterations, iterations / elapsed.count());
  release(factory); CoUninitialize();
  return 0;
}
