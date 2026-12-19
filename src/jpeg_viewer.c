#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0601
#define CINTERFACE
#define COBJMACROS
#include <windows.h>
#include <commdlg.h>
#include <d2d1.h>
#include <d2d1_1.h>
#include <d3d11.h>
#include <dxgi.h>
#include <dxgiformat.h>
#include <wincodec.h>
#include <objbase.h>
#include <stdlib.h>
#include <stdint.h>
#include <limits.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <wchar.h>

#define WM_OPEN_IMAGE_DIALOG (WM_APP + 1)
#ifdef FASTJPEG_HEADLESS_TEST
#define WM_DRAW_COUNT (WM_APP + 3)
#define WM_HEADLESS_DRAW_TEST (WM_APP + 4)
#define WM_FULLSCREEN_STATE (WM_APP + 5)
#define WM_PLAYBACK_STATE (WM_APP + 6)
#define WM_OVERLAY_STATE (WM_APP + 8)
#define WM_SLIDESHOW_STATE (WM_APP + 9)
#define WM_METADATA_STATE (WM_APP + 10)
#define WM_FEATURE_STATE (WM_APP + 11)
#define WM_ROTATION_STATE (WM_APP + 12)
#define WM_OPEN_DIALOG_STATE (WM_APP + 13)
#define WM_ACTUAL_SIZE_STATE (WM_APP + 14)
#define WM_INTERPOLATION_STATE (WM_APP + 15)
#define WM_FILE_COUNT_STATE (WM_APP + 16)
#define WM_FILE_INDEX_STATE (WM_APP + 17)
#define WM_WRAP_NOTICE_STATE (WM_APP + 18)
#define HEADLESS_WIDTH 1920
#define HEADLESS_HEIGHT 1080
#endif
#define TIMER_SPACE_HOLD 1
#define TIMER_SLIDESHOW 2
#define TIMER_WRAP_NOTICE 3
#define MENU_TOGGLE_RANDOM_MODE 41007
#define MENU_TOGGLE_FULLSCREEN 41008
#define MENU_TOGGLE_OVERLAY 41009
#define MENU_SET_SLIDESHOW_BASE 41100
#define IMAGE_METADATA_CHARS 512
#define IMAGE_META_DIMENSIONS 1
#define IMAGE_META_CAMERA 2
#define IMAGE_META_DATETIME 4
#define IMAGE_META_EXPOSURE 8

typedef struct {
  unsigned char *pixels;
  int width, height;
  unsigned metadataFlags;
  wchar_t metadata[IMAGE_METADATA_CHARS];
} ImageData;

typedef struct {
  char make[64], model[96], dateTime[32], lens[96];
  unsigned iso;
  unsigned haveIso;
  double exposure, fNumber, focalLength;
  int haveExposure, haveFNumber, haveFocalLength;
} ExifInfo;

typedef struct {
  wchar_t *name;
  FILETIME modified;
} ImageFile;

typedef struct {
  ImageFile *files;
  size_t fileCount;
  size_t fileCapacity;
  size_t currentIndex;
  size_t displayedIndex;
  size_t *history;
  size_t historyCount;
  size_t historyCapacity;
  size_t historyPosition;
  wchar_t *displayedName;
  ID3D11Device *d3dDevice;
  ID3D11DeviceContext *d3dContext;
  IDXGIDevice *dxgiDevice;
  ID2D1Factory1 *factory;
  ID2D1Device *d2dDevice;
  ID2D1DeviceContext *target;
  ID2D1GdiInteropRenderTarget *gdiTarget;
  ID2D1Bitmap1 *targetBitmap;
  UINT targetWidth, targetHeight;
  ID2D1Bitmap1 *bitmap;
  ImageData *image;
  ID2D1Bitmap1 *candidateBitmap;
  ImageData *candidateImage;
  int spaceHeld;
  int repeatPlayback;
  int decodePending;
  int framePending;
  int advanceAfterPaint;
  int showFilename;
  int slideshowDelayCode;
  int slideshowTimerActive;
  int fullscreen;
  int randomPlayback;
  int controlDown;
  int rotationQuarterTurns;
  int actualSize;
  int wrapNoticeActive;
  int wrapNoticePending;
  DWORD spaceHoldStart;
  unsigned randomState;
  RECT windowedRect;
#ifdef FASTJPEG_HEADLESS_TEST
  unsigned successfulDraws;
#endif
} Viewer;

static Viewer app;
#ifdef FASTJPEG_HEADLESS_TEST
static volatile LONG headlessSmokeMode = 0;
static volatile LONG headlessOpenDialogRequested = 0;
static int headlessLastInterpolation = D2D1_INTERPOLATION_MODE_HIGH_QUALITY_CUBIC;
static wchar_t *headlessImageDirectory;
#endif
static wchar_t *startupImagePath;
static size_t startupImageDirectoryLength;

static void enable_dpi_awareness(void)
{
  typedef BOOL (WINAPI *SetDpiAwarenessContextProc)(HANDLE);
  HMODULE user32 = GetModuleHandleW(L"user32.dll");
  SetDpiAwarenessContextProc setContext = user32
    ? (SetDpiAwarenessContextProc)GetProcAddress(user32,
        "SetProcessDpiAwarenessContext")
    : NULL;
  if (!setContext || !setContext((HANDLE)(LONG_PTR)-4))
    SetProcessDPIAware();
}

static int add_extended_path_prefix(wchar_t *path, size_t capacity)
{
  size_t length = wcslen(path);
  size_t i;
  if (wcsncmp(path, L"\\\\?\\", 4)) {
    if (length + 8 >= capacity) return 0;
    if (path[0] == L'\\' && path[1] == L'\\') {
      memmove(path + 8, path + 2, (length - 1) * sizeof(wchar_t));
      memcpy(path, L"\\\\?\\UNC\\", 8 * sizeof(wchar_t));
    } else if (length >= 3 && path[1] == L':' &&
               (path[2] == L'\\' || path[2] == L'/')) {
      memmove(path + 4, path, (length + 1) * sizeof(wchar_t));
      memcpy(path, L"\\\\?\\", 4 * sizeof(wchar_t));
    } else {
      return 0;
    }
  }
  for (i = 0; path[i]; i++) if (path[i] == L'/') path[i] = L'\\';
  return 1;
}

static int get_image_directory(wchar_t *directory, size_t capacity)
{
  DWORD length;
  size_t i;
#ifdef FASTJPEG_HEADLESS_TEST
  if (headlessSmokeMode && headlessImageDirectory && headlessImageDirectory[0]) {
    length = (DWORD)wcslen(headlessImageDirectory);
    if (length >= capacity) return 0;
    memcpy(directory, headlessImageDirectory, (length + 1) * sizeof(wchar_t));
  } else
#endif
  if (startupImagePath && startupImagePath[0]) {
    length = (DWORD)startupImageDirectoryLength;
    if (length >= capacity) return 0;
    memcpy(directory, startupImagePath, length * sizeof(wchar_t));
    directory[length] = 0;
  } else {
    length = GetCurrentDirectoryW((DWORD)capacity, directory);
    if (!length || length >= capacity) return 0;
    directory[length] = 0;
  }
  length = (DWORD)wcslen(directory);
  if (!length || (directory[length - 1] != L'\\' && directory[length - 1] != L'/')) {
    if (length + 1 >= capacity) return 0;
    directory[length++] = L'\\';
    directory[length] = 0;
  }
  if (!add_extended_path_prefix(directory, capacity)) return 0;
  for (i = wcslen(directory); i && directory[i - 1] != L'\\' && directory[i - 1] != L'/'; i--) {}
  if (i == 0) return 0;
  directory[i] = 0;
  return 1;
}

#ifdef FASTJPEG_CRINKLER
static HMODULE ole32_module(void)
{
  HMODULE module = GetModuleHandleW(L"ole32.dll");
  return module ? module : LoadLibraryW(L"ole32.dll");
}

static HRESULT viewer_co_initialize_ex(LPVOID reserved, DWORD concurrency)
{
  typedef HRESULT (WINAPI *Proc)(LPVOID, DWORD);
  Proc proc = (Proc)GetProcAddress(ole32_module(), "CoInitializeEx");
  return proc ? proc(reserved, concurrency) : HRESULT_FROM_WIN32(GetLastError());
}

static void viewer_co_uninitialize(void)
{
  typedef void (WINAPI *Proc)(void);
  Proc proc = (Proc)GetProcAddress(ole32_module(), "CoUninitialize");
  if (proc) proc();
}

static HRESULT viewer_prop_variant_clear(PROPVARIANT *value)
{
  typedef HRESULT (WINAPI *Proc)(PROPVARIANT *);
  Proc proc = (Proc)GetProcAddress(ole32_module(), "PropVariantClear");
  return proc ? proc(value) : HRESULT_FROM_WIN32(GetLastError());
}
#else
#define viewer_co_initialize_ex CoInitializeEx
#define viewer_co_uninitialize CoUninitialize
#define viewer_prop_variant_clear PropVariantClear
#endif

static void free_image(ImageData *image)
{
  if (image) {
    if (image->pixels) HeapFree(GetProcessHeap(), 0, image->pixels);
    HeapFree(GetProcessHeap(), 0, image);
  }
}

static void metadata_string(IWICMetadataQueryReader *reader, const wchar_t *path,
                            char *output, size_t capacity)
{
  PROPVARIANT value;
  size_t i, n;
  output[0] = 0;
  if (!capacity) return;
  PropVariantInit(&value);
  if (SUCCEEDED(IWICMetadataQueryReader_GetMetadataByName(reader, path, &value))) {
    if (value.vt == VT_LPSTR && value.pszVal) {
      n = strlen(value.pszVal);
      if (n >= capacity) n = capacity - 1;
      for (i = 0; i < n && value.pszVal[i]; i++) {
        unsigned char c = (unsigned char)value.pszVal[i];
        output[i] = c >= 32 && c < 127 ? (char)c : ' ';
      }
      output[i] = 0;
    } else if (value.vt == VT_LPWSTR && value.pwszVal) {
      WideCharToMultiByte(CP_ACP, 0, value.pwszVal, -1, output, (int)capacity, NULL, NULL);
      output[capacity - 1] = 0;
    }
    viewer_prop_variant_clear(&value);
  }
}

static int metadata_number(IWICMetadataQueryReader *reader, const wchar_t *path,
                           double *number)
{
  PROPVARIANT value;
  int result = 0;
  PropVariantInit(&value);
  if (SUCCEEDED(IWICMetadataQueryReader_GetMetadataByName(reader, path, &value))) {
    switch (value.vt) {
    case VT_UI1: *number = value.bVal; result = 1; break;
    case VT_UI2: *number = value.uiVal; result = 1; break;
    case VT_UI4: *number = value.ulVal; result = 1; break;
    case VT_I2: *number = value.iVal; result = 1; break;
    case VT_I4: *number = value.lVal; result = 1; break;
    case VT_R4: *number = value.fltVal; result = 1; break;
    case VT_R8: *number = value.dblVal; result = 1; break;
    default: break;
    }
    viewer_prop_variant_clear(&value);
  }
  return result;
}

static void collect_exif_wic(IWICBitmapFrameDecode *frame, ExifInfo *exif)
{
  IWICMetadataQueryReader *reader = NULL;
  double number;
  ZeroMemory(exif, sizeof(*exif));
  if (FAILED(IWICBitmapFrameDecode_GetMetadataQueryReader(frame, &reader))) return;
  metadata_string(reader, L"/app1/ifd/{ushort=271}", exif->make, sizeof(exif->make));
  metadata_string(reader, L"/app1/ifd/{ushort=272}", exif->model, sizeof(exif->model));
  metadata_string(reader, L"/app1/ifd/exif/{ushort=36867}", exif->dateTime, sizeof(exif->dateTime));
  if (!exif->dateTime[0])
    metadata_string(reader, L"/app1/ifd/{ushort=306}", exif->dateTime, sizeof(exif->dateTime));
  metadata_string(reader, L"/app1/ifd/exif/{ushort=42036}", exif->lens, sizeof(exif->lens));
  if (metadata_number(reader, L"/app1/ifd/exif/{ushort=34855}", &number) &&
      number >= 0 && number <= UINT_MAX) {
    exif->iso = (unsigned)number;
    exif->haveIso = 1;
  }
  if (metadata_number(reader, L"/app1/ifd/exif/{ushort=33434}", &exif->exposure)) exif->haveExposure = 1;
  if (metadata_number(reader, L"/app1/ifd/exif/{ushort=33437}", &exif->fNumber)) exif->haveFNumber = 1;
  if (metadata_number(reader, L"/app1/ifd/exif/{ushort=37386}", &exif->focalLength)) exif->haveFocalLength = 1;
  IWICMetadataQueryReader_Release(reader);
}

static HRESULT create_wic_factory(IWICImagingFactory **factory)
{
#ifdef FASTJPEG_CRINKLER
  typedef HRESULT (WINAPI *CoCreateInstanceProc)(REFCLSID, LPUNKNOWN, DWORD,
    REFIID, LPVOID *);
  HMODULE ole32 = ole32_module();
  CoCreateInstanceProc createInstance;
  if (!ole32) return HRESULT_FROM_WIN32(GetLastError());
  createInstance = (CoCreateInstanceProc)GetProcAddress(ole32, "CoCreateInstance");
  if (!createInstance) return HRESULT_FROM_WIN32(GetLastError());
  return createInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER,
    &IID_IWICImagingFactory, (void **)factory);
#else
  return CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER,
    &IID_IWICImagingFactory, (void **)factory);
#endif
}

static int format_vsnwprintf(wchar_t *text, size_t capacity, const wchar_t *format, va_list args)
{
#ifdef FASTJPEG_CRINKLER
  typedef int (__cdecl *MsvcrtVsnwprintf)(wchar_t *, size_t, const wchar_t *, va_list);
  HMODULE msvcrt = GetModuleHandleW(L"msvcrt.dll");
  MsvcrtVsnwprintf msvcrtVsnwprintf = msvcrt ?
    (MsvcrtVsnwprintf)GetProcAddress(msvcrt, "_vsnwprintf") : NULL;
  if (!msvcrtVsnwprintf) { if (capacity) text[0] = 0; return -1; }
  return msvcrtVsnwprintf(text, capacity, format, args);
#else
  return _vsnwprintf(text, capacity, format, args);
#endif
}

static int format_snwprintf(wchar_t *text, size_t capacity, const wchar_t *format, ...)
{
  int result;
  va_list args;
  va_start(args, format);
  result = format_vsnwprintf(text, capacity, format, args);
  va_end(args);
  return result;
}

static void append_metadata(wchar_t *text, size_t capacity, const wchar_t *format, ...)
{
  size_t used = wcslen(text);
  va_list args;
  if (used >= capacity - 1) return;
  va_start(args, format);
  format_vsnwprintf(text + used, capacity - used, format, args);
  va_end(args);
  text[capacity - 1] = 0;
}

static void format_metadata(ImageData *image, const ExifInfo *exif)
{
  wchar_t make[64], model[96], dateTime[32], lens[96];
  size_t i;
  image->metadata[0] = 0;
  image->metadataFlags = IMAGE_META_DIMENSIONS;
  append_metadata(image->metadata, IMAGE_METADATA_CHARS, L"%d x %d", image->width, image->height);
  for (i = 0; exif->make[i] && i + 1 < sizeof(make) / sizeof(make[0]); i++) make[i] = (unsigned char)exif->make[i];
  make[i] = 0;
  for (i = 0; exif->model[i] && i + 1 < sizeof(model) / sizeof(model[0]); i++) model[i] = (unsigned char)exif->model[i];
  model[i] = 0;
  for (i = 0; exif->dateTime[i] && i + 1 < sizeof(dateTime) / sizeof(dateTime[0]); i++) dateTime[i] = (unsigned char)exif->dateTime[i];
  dateTime[i] = 0;
  for (i = 0; exif->lens[i] && i + 1 < sizeof(lens) / sizeof(lens[0]); i++) lens[i] = (unsigned char)exif->lens[i];
  lens[i] = 0;
  if (make[0] || model[0]) {
    image->metadataFlags |= IMAGE_META_CAMERA;
    append_metadata(image->metadata, IMAGE_METADATA_CHARS, L"\n%s%s%s",
      make, make[0] && model[0] ? L" " : L"", model);
  }
  if (lens[0]) append_metadata(image->metadata, IMAGE_METADATA_CHARS, L"\nLens: %s", lens);
  if (dateTime[0]) {
    image->metadataFlags |= IMAGE_META_DATETIME;
    append_metadata(image->metadata, IMAGE_METADATA_CHARS, L"\n%s", dateTime);
  }
  if (exif->haveIso || exif->haveExposure || exif->haveFNumber || exif->haveFocalLength) {
    image->metadataFlags |= IMAGE_META_EXPOSURE;
    append_metadata(image->metadata, IMAGE_METADATA_CHARS, L"\n");
    if (exif->haveIso) append_metadata(image->metadata, IMAGE_METADATA_CHARS, L"ISO %u", exif->iso);
    if (exif->haveExposure) append_metadata(image->metadata, IMAGE_METADATA_CHARS, L"%s%.4g s",
      exif->haveIso ? L" | " : L"", exif->exposure);
    if (exif->haveFNumber) append_metadata(image->metadata, IMAGE_METADATA_CHARS, L"%sF/%.1f",
      (exif->haveIso || exif->haveExposure) ? L" | " : L"", exif->fNumber);
    if (exif->haveFocalLength) append_metadata(image->metadata, IMAGE_METADATA_CHARS, L"%s%.1f mm",
      (exif->haveIso || exif->haveExposure || exif->haveFNumber) ? L" | " : L"", exif->focalLength);
  }
}

static ImageData *decode_image(const wchar_t *path)
{
  ExifInfo exif;
  ImageData *image = NULL;
  IWICImagingFactory *factory = NULL;
  IWICBitmapDecoder *decoder = NULL;
  IWICBitmapFrameDecode *frame = NULL;
  IWICFormatConverter *converter = NULL;
  HRESULT hr;
  HRESULT comHr;
  UINT width = 0, height = 0;
  comHr = viewer_co_initialize_ex(NULL, COINIT_MULTITHREADED);
  if (FAILED(comHr)) return NULL;
  hr = create_wic_factory(&factory);
  if (SUCCEEDED(hr)) hr = IWICImagingFactory_CreateDecoderFromFilename(factory,
    path, NULL, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &decoder);
  if (SUCCEEDED(hr)) hr = IWICBitmapDecoder_GetFrame(decoder, 0, &frame);
  if (SUCCEEDED(hr)) collect_exif_wic(frame, &exif);
  if (SUCCEEDED(hr)) hr = IWICBitmapFrameDecode_GetSize(frame, &width, &height);
  if (FAILED(hr) || !width || !height || width > INT_MAX || height > INT_MAX ||
      (SIZE_T)width > SIZE_MAX / 4 / height || (SIZE_T)width * height * 4 > UINT_MAX)
    goto failed;
  hr = IWICImagingFactory_CreateFormatConverter(factory, &converter);
  if (SUCCEEDED(hr)) hr = IWICFormatConverter_Initialize(converter,
    (IWICBitmapSource *)frame, &GUID_WICPixelFormat32bppBGRA,
    WICBitmapDitherTypeNone, NULL, 0.0, WICBitmapPaletteTypeCustom);
  if (FAILED(hr)) goto failed;
  image = (ImageData *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*image));
  if (!image) goto failed;
  image->width = (int)width;
  image->height = (int)height;
  format_metadata(image, &exif);
  image->pixels = (unsigned char *)HeapAlloc(GetProcessHeap(), 0,
    (SIZE_T)image->width * image->height * 4);
  if (!image->pixels) goto failed;
  hr = IWICBitmapSource_CopyPixels((IWICBitmapSource *)converter, NULL,
    width * 4, (UINT)((SIZE_T)width * height * 4), image->pixels);
  if (FAILED(hr)) goto failed;
  IWICFormatConverter_Release(converter);
  IWICBitmapFrameDecode_Release(frame);
  IWICBitmapDecoder_Release(decoder);
  IWICImagingFactory_Release(factory);
  viewer_co_uninitialize();
  return image;

failed:
  if (converter) IWICFormatConverter_Release(converter);
  if (frame) IWICBitmapFrameDecode_Release(frame);
  if (decoder) IWICBitmapDecoder_Release(decoder);
  if (factory) IWICImagingFactory_Release(factory);
  if (SUCCEEDED(comHr)) viewer_co_uninitialize();
  free_image(image);
  return NULL;
}

static int is_jpeg_name(const wchar_t *name)
{
  const wchar_t *dot = wcsrchr(name, L'.');
  return dot && (!_wcsicmp(dot, L".jpg") || !_wcsicmp(dot, L".jpeg"));
}

static int next_command_line_argument(const wchar_t **cursor, wchar_t *argument, size_t capacity)
{
  const wchar_t *p = *cursor;
  size_t length = 0;
  int quoted = 0;
  while (*p == L' ' || *p == L'\t') p++;
  if (!*p) { *cursor = p; return 0; }
  while (*p && (quoted || (*p != L' ' && *p != L'\t'))) {
    size_t backslashes = 0;
    while (*p == L'\\') { backslashes++; p++; }
    if (*p == L'"') {
      size_t emit = backslashes / 2;
      while (emit--) {
        if (length + 1 >= capacity) return -1;
        argument[length++] = L'\\';
      }
      if (backslashes & 1) {
        if (length + 1 >= capacity) return -1;
        argument[length++] = L'"';
      } else {
        quoted = !quoted;
      }
      p++;
    } else {
      while (backslashes) {
        backslashes--;
        if (length + 1 >= capacity) return -1;
        argument[length++] = L'\\';
      }
      if (*p && (quoted || (*p != L' ' && *p != L'\t'))) {
        if (length + 1 >= capacity) return -1;
        argument[length++] = *p++;
      }
    }
  }
  argument[length] = 0;
  *cursor = p;
  return 1;
}

static int set_startup_image_path(const wchar_t *path)
{
  wchar_t fullPath[32768];
  wchar_t *filePart = NULL, *separator, *copy;
  DWORD length, attributes;
  if (!path || !path[0]) return 0;
  length = GetFullPathNameW(path, 32768, fullPath, &filePart);
  if (!length || length >= 32768 || !filePart || !is_jpeg_name(filePart)) return 0;
  if (!add_extended_path_prefix(fullPath, 32768)) return 0;
  attributes = GetFileAttributesW(fullPath);
  if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY)) return 0;
  separator = wcsrchr(fullPath, L'\\');
  if (!separator || separator == fullPath) return 0;
  copy = (wchar_t *)HeapAlloc(GetProcessHeap(), 0, (wcslen(fullPath) + 1) * sizeof(wchar_t));
  if (!copy) return 0;
  wcscpy(copy, fullPath);
  if (startupImagePath) HeapFree(GetProcessHeap(), 0, startupImagePath);
  startupImagePath = copy;
  startupImageDirectoryLength = (size_t)(separator - fullPath + 1);
  return 1;
}

static int set_startup_image(const wchar_t *commandLine
#ifdef FASTJPEG_HEADLESS_TEST
  , int headlessSmoke
#endif
)
{
  wchar_t argument[32768];
  const wchar_t *cursor = commandLine;
  int result;
  if (!cursor) return 0;
  result = next_command_line_argument(&cursor, argument, sizeof(argument) / sizeof(argument[0]));
  if (result <= 0) return 0;
#ifdef FASTJPEG_HEADLESS_TEST
  if (headlessSmoke && !_wcsicmp(argument, L"--headless-smoke")) {
    result = next_command_line_argument(&cursor, argument, sizeof(argument) / sizeof(argument[0]));
    if (result <= 0) return 0;
  }
#endif
  return set_startup_image_path(argument);
}

static void add_file(const wchar_t *name, const FILETIME *modified)
{
  size_t n = app.fileCount;
  size_t newCapacity;
  wchar_t *copy = (wchar_t *)HeapAlloc(GetProcessHeap(), 0, (wcslen(name) + 1) * sizeof(wchar_t));
  ImageFile *files;
  if (!copy) return;
  wcscpy(copy, name);
  if (n == app.fileCapacity) {
    newCapacity = app.fileCapacity ? app.fileCapacity * 2 : 64;
    if (newCapacity < app.fileCapacity || newCapacity > (size_t)-1 / sizeof(ImageFile)) {
      HeapFree(GetProcessHeap(), 0, copy); return;
    }
    files = app.files
      ? (ImageFile *)HeapReAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, app.files, newCapacity * sizeof(ImageFile))
      : (ImageFile *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, newCapacity * sizeof(ImageFile));
    if (!files) { HeapFree(GetProcessHeap(), 0, copy); return; }
    app.files = files;
    app.fileCapacity = newCapacity;
  }
  app.files[app.fileCount].name = copy;
  if (modified) app.files[app.fileCount].modified = *modified;
  else {
    WIN32_FILE_ATTRIBUTE_DATA attributes;
    wchar_t fullPath[32768];
    size_t directoryLength;
    if (get_image_directory(fullPath, sizeof(fullPath) / sizeof(fullPath[0])) &&
        (directoryLength = wcslen(fullPath)) + wcslen(name) < sizeof(fullPath) / sizeof(fullPath[0])) {
      wcscpy(fullPath + directoryLength, name);
    } else {
      fullPath[0] = 0;
    }
    if (fullPath[0] && GetFileAttributesExW(fullPath, GetFileExInfoStandard, &attributes))
      app.files[app.fileCount].modified = attributes.ftLastWriteTime;
  }
  app.fileCount++;
}

static int compare_files(const void *left, const void *right)
{
  const ImageFile *a = (const ImageFile *)left;
  const ImageFile *b = (const ImageFile *)right;
  int timeOrder = CompareFileTime(&b->modified, &a->modified);
  return timeOrder ? timeOrder : _wcsicmp(a->name, b->name);
}

static void sort_files(void)
{
  qsort(app.files, app.fileCount, sizeof(*app.files), compare_files);
}

static size_t find_file_index(const wchar_t *name)
{
  size_t i;
  for (i = 0; i < app.fileCount; i++)
    if (!_wcsicmp(app.files[i].name, name)) return i;
  return app.fileCount;
}

static void update_title(HWND hwnd, const wchar_t *status);
static void show_index(HWND hwnd, size_t index);
static void show_next_photo(HWND hwnd);
static void reset_slideshow_timer(HWND hwnd);
static HRESULT create_render_target(void);
static HRESULT create_bitmap(ImageData *image, ID2D1Bitmap1 **bitmap);

static void clear_file_list(void)
{
  size_t i;
  for (i = 0; i < app.fileCount; i++)
    if (app.files[i].name) HeapFree(GetProcessHeap(), 0, app.files[i].name);
  if (app.files) HeapFree(GetProcessHeap(), 0, app.files);
  app.files = NULL;
  app.fileCount = app.fileCapacity = 0;
}

static size_t enumerate_image_directory(void)
{
  wchar_t pattern[32768];
  WIN32_FIND_DATAW fd;
  HANDLE find;
  size_t initialIndex = 0, directoryLen;
  const wchar_t *startupName = startupImagePath && startupImagePath[0]
    ? startupImagePath + startupImageDirectoryLength : NULL;
#ifdef FASTJPEG_HEADLESS_TEST
  if (headlessSmokeMode && headlessImageDirectory && headlessImageDirectory[0])
    startupName = NULL;
#endif
  clear_file_list();
  if (!get_image_directory(pattern, 32768)) return 0;
  directoryLen = wcslen(pattern);
  if (directoryLen + 1 >= sizeof(pattern) / sizeof(pattern[0])) return 0;
  pattern[directoryLen] = L'*';
  pattern[directoryLen + 1] = 0;
  find = FindFirstFileW(pattern, &fd);
  if (find != INVALID_HANDLE_VALUE) {
    do {
      if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && is_jpeg_name(fd.cFileName))
        add_file(fd.cFileName, &fd.ftLastWriteTime);
    } while (FindNextFileW(find, &fd));
    FindClose(find);
  }
  if (startupName && find_file_index(startupName) == app.fileCount)
    add_file(startupName, NULL);
  sort_files();
  if (startupName) {
    size_t selectedIndex = find_file_index(startupName);
    if (selectedIndex < app.fileCount) initialIndex = selectedIndex;
  }
  return initialIndex;
}

static void open_image_dialog(HWND hwnd)
{
  OPENFILENAMEW ofn;
  wchar_t filename[32768] = L"";
  wchar_t directory[32768];
  size_t selectedIndex;
  if (get_image_directory(directory, 32768)) {
    size_t n = wcslen(directory);
    if (n >= 8 && !wcsncmp(directory, L"\\\\?\\UNC\\", 8)) {
      memmove(directory + 2, directory + 8, (n - 7) * sizeof(wchar_t));
      directory[0] = directory[1] = L'\\';
    } else if (n >= 4 && !wcsncmp(directory, L"\\\\?\\", 4)) {
      memmove(directory, directory + 4, (n - 3) * sizeof(wchar_t));
    }
  } else directory[0] = 0;
  ZeroMemory(&ofn, sizeof(ofn));
  ofn.lStructSize = sizeof(ofn);
  ofn.hwndOwner = hwnd;
  ofn.lpstrFilter = L"JPEG images (*.jpg;*.jpeg)\0*.jpg;*.jpeg\0All files (*.*)\0*.*\0\0";
  ofn.lpstrFile = filename;
  ofn.nMaxFile = (DWORD)(sizeof(filename) / sizeof(filename[0]));
  ofn.lpstrInitialDir = directory[0] ? directory : NULL;
  ofn.lpstrTitle = L"Open JPEG image";
  ofn.lpstrDefExt = L"jpg";
  ofn.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST |
              OFN_NOCHANGEDIR | OFN_LONGNAMES;
  if (!GetOpenFileNameW(&ofn)) return;
  if (!set_startup_image_path(filename)) {
    update_title(hwnd, L"select a valid JPEG file");
    return;
  }
  KillTimer(hwnd, TIMER_SPACE_HOLD);
  app.spaceHeld = app.repeatPlayback = app.advanceAfterPaint = 0;
  app.historyCount = app.historyPosition = 0;
  selectedIndex = enumerate_image_directory();
  if (!app.fileCount) {
    update_title(hwnd, L"no JPEG files in selected directory");
    return;
  }
  app.displayedIndex = selectedIndex;
  show_index(hwnd, selectedIndex);
}

static void update_title(HWND hwnd, const wchar_t *status)
{
  wchar_t title[1024];
  if (app.fileCount)
    format_snwprintf(title, 1023, L"JPEG Viewer — %u/%u — %ls%ls%ls",
      (unsigned)(app.currentIndex + 1), (unsigned)app.fileCount,
      app.files[app.currentIndex].name, status ? L" — " : L"", status ? status : L"");
  else
    format_snwprintf(title, 1023, L"JPEG Viewer — %ls", status ? status : L"No JPG/JPEG files in working directory");
  title[1023] = 0;
  SetWindowTextW(hwnd, title);
}

static void remember_index(size_t index)
{
  size_t newCapacity;
  size_t *history;
  if (app.historyCount && app.historyPosition + 1 < app.historyCount)
    app.historyCount = app.historyPosition + 1;
  if (app.historyCount && app.history[app.historyCount - 1] == index) {
    app.historyPosition = app.historyCount - 1;
    return;
  }
  if (app.historyCount == 4096) {
    memmove(app.history, app.history + 1, 4095 * sizeof(*app.history));
    app.historyCount--;
    if (app.historyPosition) app.historyPosition--;
  }
  if (app.historyCount == app.historyCapacity) {
    newCapacity = app.historyCapacity ? app.historyCapacity * 2 : 32;
    if (newCapacity > 4096) newCapacity = 4096;
    history = app.history
      ? (size_t *)HeapReAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY,
          app.history, newCapacity * sizeof(*history))
      : (size_t *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY,
          newCapacity * sizeof(*history));
    if (!history) return;
    app.history = history;
    app.historyCapacity = newCapacity;
  }
  app.history[app.historyCount++] = index;
  app.historyPosition = app.historyCount - 1;
}

static void prepend_history_index(size_t index)
{
  size_t newCapacity;
  size_t *history;
  if (!app.historyCount) {
    remember_index(index);
    return;
  }
  if (app.historyCount == 4096) {
    memmove(app.history + 1, app.history, 4095 * sizeof(*app.history));
    app.history[0] = index;
    app.historyPosition = 0;
    return;
  }
  if (app.historyCount == app.historyCapacity) {
    newCapacity = app.historyCapacity ? app.historyCapacity * 2 : 32;
    if (newCapacity > 4096) newCapacity = 4096;
    history = app.history
      ? (size_t *)HeapReAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY,
          app.history, newCapacity * sizeof(*history))
      : (size_t *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY,
          newCapacity * sizeof(*history));
    if (!history) return;
    app.history = history;
    app.historyCapacity = newCapacity;
  }
  memmove(app.history + 1, app.history, app.historyCount * sizeof(*app.history));
  app.history[0] = index;
  app.historyCount++;
  app.historyPosition = 0;
}

static void remove_deleted_history_index(size_t deletedIndex)
{
  size_t i, writeIndex = 0, keepCount = app.historyPosition + 1;
  if (keepCount > app.historyCount) keepCount = app.historyCount;
  for (i = 0; i < keepCount; i++) {
    size_t index = app.history[i];
    if (index == deletedIndex) continue;
    app.history[writeIndex++] = index > deletedIndex ? index - 1 : index;
  }
  app.historyCount = writeIndex;
  app.historyPosition = writeIndex ? writeIndex - 1 : 0;
}

static void clear_wrap_notice(HWND hwnd)
{
  KillTimer(hwnd, TIMER_WRAP_NOTICE);
  app.wrapNoticeActive = app.wrapNoticePending = 0;
}

static void start_index(HWND hwnd, size_t index)
{
  wchar_t imageDirectory[32768];
  wchar_t imagePath[32768];
  ImageData *image;
  ID2D1Bitmap1 *bitmap = NULL;
  size_t directoryLen, nameLen;
  if (!app.fileCount) return;
  reset_slideshow_timer(hwnd);
  if (app.candidateBitmap) { IUnknown_Release((IUnknown *)app.candidateBitmap); app.candidateBitmap = NULL; }
  free_image(app.candidateImage); app.candidateImage = NULL;
  app.currentIndex = index % app.fileCount;
  app.decodePending = 1;
  app.framePending = 0;
  update_title(hwnd, L"decoding");

  if (!get_image_directory(imageDirectory, 32768)) {
    app.decodePending = 0; update_title(hwnd, L"image path too long"); return;
  }
  directoryLen = wcslen(imageDirectory);
  nameLen = wcslen(app.files[app.currentIndex].name);
  if (directoryLen + nameLen >= sizeof(imagePath) / sizeof(imagePath[0])) {
    app.decodePending = 0; update_title(hwnd, L"image path too long"); return;
  }
  memcpy(imagePath, imageDirectory, directoryLen * sizeof(wchar_t));
  memcpy(imagePath + directoryLen, app.files[app.currentIndex].name, (nameLen + 1) * sizeof(wchar_t));
  image = decode_image(imagePath);
  if (app.spaceHeld && !app.repeatPlayback &&
      (DWORD)(GetTickCount() - app.spaceHoldStart) >= 500)
    app.repeatPlayback = 1;
  app.decodePending = 0;
  if (!image) {
    update_title(hwnd, L"decode failed");
    if (app.spaceHeld && app.repeatPlayback) show_next_photo(hwnd);
    else reset_slideshow_timer(hwnd);
    return;
  }
  if (!app.target) create_render_target();
  if (app.target && SUCCEEDED(create_bitmap(image, &bitmap))) {
    app.candidateImage = image;
    app.candidateBitmap = bitmap;
    app.framePending = 1;
    app.advanceAfterPaint = app.spaceHeld && app.repeatPlayback;
    InvalidateRect(hwnd, NULL, FALSE);
  } else {
    if (bitmap) IUnknown_Release((IUnknown *)bitmap);
    free_image(image);
    update_title(hwnd, L"Direct2D bitmap upload failed");
    if (app.spaceHeld && app.repeatPlayback) show_next_photo(hwnd);
    else reset_slideshow_timer(hwnd);
  }
}

static void show_index(HWND hwnd, size_t index)
{
  if (!app.fileCount) return;
  clear_wrap_notice(hwnd);
  index %= app.fileCount;
  remember_index(index);
  start_index(hwnd, index);
}

static size_t next_index(size_t base)
{
  unsigned value;
  size_t candidate;
  if (!app.fileCount) return 0;
  if (app.fileCount == 1 || !app.randomPlayback) return (base + 1) % app.fileCount;
  value = app.randomState;
  value ^= value << 13;
  value ^= value >> 17;
  value ^= value << 5;
  if (!value) value = 0x9E3779B9u;
  app.randomState = value;
  candidate = value % (app.fileCount - 1);
  if (candidate >= base) candidate++;
  return candidate;
}

static size_t navigation_base(void)
{
  if (app.decodePending) return app.currentIndex;
  return app.image ? app.displayedIndex : app.currentIndex;
}

static void show_next_photo(HWND hwnd)
{
  size_t base;
  int wrapped;
  if (!app.fileCount) return;
  base = navigation_base();
  wrapped = !app.randomPlayback && base + 1 >= app.fileCount;
  show_index(hwnd, next_index(base));
  if (wrapped && app.framePending) app.wrapNoticePending = 1;
}

static void show_previous_photo(HWND hwnd)
{
  size_t base;
  if (!app.fileCount) return;
  if (app.historyCount && app.historyPosition > 0) {
    clear_wrap_notice(hwnd);
    app.historyPosition--;
    start_index(hwnd, app.history[app.historyPosition]);
    return;
  }
  base = navigation_base();
  if (app.historyCount) {
    size_t previous = base ? base - 1 : app.fileCount - 1;
    clear_wrap_notice(hwnd);
    prepend_history_index(previous);
    start_index(hwnd, previous);
  } else {
    show_index(hwnd, base ? base - 1 : app.fileCount - 1);
  }
}

static void release_graphics_resources(void)
{
  if (app.bitmap) { IUnknown_Release((IUnknown *)app.bitmap); app.bitmap = NULL; }
  if (app.candidateBitmap) { IUnknown_Release((IUnknown *)app.candidateBitmap); app.candidateBitmap = NULL; }
  if (app.target && app.targetBitmap) ID2D1DeviceContext_SetTarget(app.target, NULL);
  if (app.targetBitmap) { IUnknown_Release((IUnknown *)app.targetBitmap); app.targetBitmap = NULL; }
  app.targetWidth = app.targetHeight = 0;
  if (app.gdiTarget) { ID2D1GdiInteropRenderTarget_Release(app.gdiTarget); app.gdiTarget = NULL; }
  if (app.target) { IUnknown_Release((IUnknown *)app.target); app.target = NULL; }
  if (app.d2dDevice) { IUnknown_Release((IUnknown *)app.d2dDevice); app.d2dDevice = NULL; }
  if (app.factory) { IUnknown_Release((IUnknown *)app.factory); app.factory = NULL; }
  if (app.dxgiDevice) { IDXGIDevice_Release(app.dxgiDevice); app.dxgiDevice = NULL; }
  if (app.d3dContext) { ID3D11DeviceContext_Release(app.d3dContext); app.d3dContext = NULL; }
  if (app.d3dDevice) { ID3D11Device_Release(app.d3dDevice); app.d3dDevice = NULL; }
}

static HRESULT create_render_target(void)
{
  D3D_FEATURE_LEVEL featureLevel;
  HRESULT hr;
  if (app.target && app.gdiTarget) return S_OK;
  hr = D3D11CreateDevice(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL,
    D3D11_CREATE_DEVICE_BGRA_SUPPORT, NULL, 0, D3D11_SDK_VERSION,
    &app.d3dDevice, &featureLevel, &app.d3dContext);
  if (FAILED(hr)) {
    hr = D3D11CreateDevice(NULL, D3D_DRIVER_TYPE_WARP, NULL,
      D3D11_CREATE_DEVICE_BGRA_SUPPORT, NULL, 0, D3D11_SDK_VERSION,
      &app.d3dDevice, &featureLevel, &app.d3dContext);
  }
  if (FAILED(hr)) goto failed;
  hr = ID3D11Device_QueryInterface(app.d3dDevice, &IID_IDXGIDevice,
    (void **)&app.dxgiDevice);
  if (FAILED(hr)) goto failed;
  hr = D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,
    &IID_ID2D1Factory1, NULL, (void **)&app.factory);
  if (FAILED(hr)) goto failed;
  hr = ID2D1Factory1_CreateDevice(app.factory, app.dxgiDevice, &app.d2dDevice);
  if (FAILED(hr)) goto failed;
  hr = ID2D1Device_CreateDeviceContext(app.d2dDevice,
    D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &app.target);
  if (FAILED(hr)) goto failed;
  hr = IUnknown_QueryInterface((IUnknown *)app.target,
    &IID_ID2D1GdiInteropRenderTarget, (void **)&app.gdiTarget);
  if (FAILED(hr)) goto failed;
  return S_OK;

failed:
  release_graphics_resources();
  return hr;
}

static HRESULT ensure_target_bitmap(UINT width, UINT height)
{
  D2D1_BITMAP_PROPERTIES1 props;
  D2D1_SIZE_U size;
  ID2D1Bitmap1 *targetBitmap = NULL;
  HRESULT hr;
  if (!app.target || !width || !height) return E_INVALIDARG;
  if (app.targetBitmap && app.targetWidth == width && app.targetHeight == height)
    return S_OK;
  ID2D1DeviceContext_SetTarget(app.target, NULL);
  if (app.targetBitmap) { IUnknown_Release((IUnknown *)app.targetBitmap); app.targetBitmap = NULL; }
  ZeroMemory(&props, sizeof(props));
  props.pixelFormat.format = DXGI_FORMAT_B8G8R8A8_UNORM;
  props.pixelFormat.alphaMode = D2D1_ALPHA_MODE_IGNORE;
  props.dpiX = props.dpiY = 96.0f;
  props.bitmapOptions = D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_GDI_COMPATIBLE;
  size.width = width;
  size.height = height;
  hr = app.target->lpVtbl->CreateBitmap(app.target, size, NULL, 0, &props, &targetBitmap);
  if (FAILED(hr)) return hr;
  app.targetBitmap = targetBitmap;
  app.targetWidth = width;
  app.targetHeight = height;
  ID2D1DeviceContext_SetTarget(app.target, (ID2D1Image *)app.targetBitmap);
  return S_OK;
}

static HRESULT create_bitmap(ImageData *image, ID2D1Bitmap1 **bitmap)
{
  D2D1_BITMAP_PROPERTIES1 props;
  D2D1_SIZE_U size;
  ZeroMemory(&props, sizeof(props));
  props.pixelFormat.format = DXGI_FORMAT_B8G8R8A8_UNORM;
  props.pixelFormat.alphaMode = D2D1_ALPHA_MODE_IGNORE;
  props.dpiX = props.dpiY = 96.0f;
  props.bitmapOptions = D2D1_BITMAP_OPTIONS_NONE;
  if (!app.target || !image || !bitmap) return E_FAIL;
  *bitmap = NULL;
  size.width = (UINT32)image->width;
  size.height = (UINT32)image->height;
  return app.target->lpVtbl->CreateBitmap(app.target, size, image->pixels,
    (UINT32)image->width * 4, &props, bitmap);
}

static void draw_oriented_bitmap(ID2D1DeviceContext *target, ID2D1Bitmap1 *bitmap,
                                 const ImageData *frame, D2D1_SIZE_F client)
{
  float displayWidth = (app.rotationQuarterTurns & 1) ? (float)frame->height : (float)frame->width;
  float displayHeight = (app.rotationQuarterTurns & 1) ? (float)frame->width : (float)frame->height;
  float sx = client.width / displayWidth;
  float sy = client.height / displayHeight;
  float scale = sx < sy ? sx : sy;
  if (app.actualSize && displayWidth <= client.width && displayHeight <= client.height)
    scale = 1.0f;
  float width = frame->width * scale, height = frame->height * scale;
  float centerX = client.width * 0.5f, centerY = client.height * 0.5f;
  D2D1_RECT_F dest = {centerX - width * 0.5f, centerY - height * 0.5f,
                      centerX + width * 0.5f, centerY + height * 0.5f};
  D2D1_MATRIX_3X2_F transform;
  switch (app.rotationQuarterTurns & 3) {
  case 1:
    transform = (D2D1_MATRIX_3X2_F){0.0f, 1.0f, -1.0f, 0.0f,
                                    centerX + centerY, centerY - centerX};
    break;
  case 2:
    transform = (D2D1_MATRIX_3X2_F){-1.0f, 0.0f, 0.0f, -1.0f,
                                    centerX * 2.0f, centerY * 2.0f};
    break;
  case 3:
    transform = (D2D1_MATRIX_3X2_F){0.0f, -1.0f, 1.0f, 0.0f,
                                    centerX - centerY, centerX + centerY};
    break;
  default:
    transform = (D2D1_MATRIX_3X2_F){1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f};
    break;
  }
  ID2D1RenderTarget_SetTransform((ID2D1RenderTarget *)target, &transform);
  {
    D2D1_INTERPOLATION_MODE interpolation =
      (width == frame->width && height == frame->height)
        ? D2D1_INTERPOLATION_MODE_NEAREST_NEIGHBOR
        : D2D1_INTERPOLATION_MODE_HIGH_QUALITY_CUBIC;
#ifdef FASTJPEG_HEADLESS_TEST
    headlessLastInterpolation = interpolation;
#endif
    target->lpVtbl->DrawBitmap(target, (ID2D1Bitmap *)bitmap, &dest, 1.0f,
      interpolation, NULL, NULL);
  }
  transform = (D2D1_MATRIX_3X2_F){1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f};
  ID2D1RenderTarget_SetTransform((ID2D1RenderTarget *)target, &transform);
}

static void reset_slideshow_timer(HWND hwnd)
{
  KillTimer(hwnd, TIMER_SLIDESHOW);
  app.slideshowTimerActive = 0;
  SetThreadExecutionState(ES_CONTINUOUS |
    ((app.slideshowDelayCode > 0 && app.fileCount && !app.spaceHeld)
      ? (ES_SYSTEM_REQUIRED | ES_DISPLAY_REQUIRED) : 0));
  if (app.slideshowDelayCode > 0 && app.fileCount && !app.spaceHeld) {
    app.slideshowTimerActive = SetTimer(hwnd, TIMER_SLIDESHOW,
      app.slideshowDelayCode == 8 ? 250U :
        app.slideshowDelayCode == 9 ? 500U :
        (UINT)(app.slideshowDelayCode * 1000), NULL) != 0;
  }
}

static void calculate_windowed_rect(HWND hwnd, RECT *windowRect)
{
  MONITORINFO monitorInfo;
  RECT frame = {0, 0, 0, 0};
  RECT outer;
  HMONITOR monitor;
  LONG_PTR style;
  DWORD exStyle;
  int imageWidth, imageHeight;
  int workWidth, workHeight;
  int frameWidth, frameHeight;
  int maxClientWidth, maxClientHeight;
  int clientWidth, clientHeight;
  int outerWidth, outerHeight;
  int left, top;

  if (!windowRect) return;
  monitor = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
  ZeroMemory(&monitorInfo, sizeof(monitorInfo));
  monitorInfo.cbSize = sizeof(monitorInfo);
  if (!GetMonitorInfoW(monitor, &monitorInfo)) return;

  style = (GetWindowLongPtrW(hwnd, GWL_STYLE) & ~(LONG_PTR)WS_POPUP) |
    WS_OVERLAPPEDWINDOW;
  exStyle = (DWORD)GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
  AdjustWindowRectEx(&frame, (DWORD)style, GetMenu(hwnd) != NULL, exStyle);
  frameWidth = frame.right - frame.left;
  frameHeight = frame.bottom - frame.top;

  workWidth = monitorInfo.rcWork.right - monitorInfo.rcWork.left;
  workHeight = monitorInfo.rcWork.bottom - monitorInfo.rcWork.top;
  maxClientWidth = workWidth * 9 / 10 - frameWidth;
  maxClientHeight = workHeight * 9 / 10 - frameHeight;
  if (maxClientWidth < 1 || maxClientHeight < 1) return;

  if (app.image && app.image->width > 0 && app.image->height > 0) {
    imageWidth = (app.rotationQuarterTurns & 1) ? app.image->height : app.image->width;
    imageHeight = (app.rotationQuarterTurns & 1) ? app.image->width : app.image->height;
  } else {
    imageWidth = app.windowedRect.right - app.windowedRect.left - frameWidth;
    imageHeight = app.windowedRect.bottom - app.windowedRect.top - frameHeight;
    if (imageWidth < 1 || imageHeight < 1) {
      imageWidth = 10;
      imageHeight = 7;
    }
  }

  if (imageWidth >= workWidth / 2 && imageWidth <= workWidth * 9 / 10 &&
      imageHeight >= workHeight / 2 && imageHeight <= workHeight * 9 / 10) {
    clientWidth = imageWidth;
    clientHeight = imageHeight;
  } else {
    clientHeight = MulDiv(maxClientWidth, imageHeight, imageWidth);
    if (clientHeight >= 0 && clientHeight <= maxClientHeight) {
      clientWidth = maxClientWidth;
    } else {
      clientHeight = maxClientHeight;
      clientWidth = MulDiv(maxClientHeight, imageWidth, imageHeight);
    }
  }
  if (clientWidth < 1 || clientHeight < 1) return;

  outer.left = 0;
  outer.top = 0;
  outer.right = clientWidth;
  outer.bottom = clientHeight;
  AdjustWindowRectEx(&outer, (DWORD)style, GetMenu(hwnd) != NULL, exStyle);
  outerWidth = outer.right - outer.left;
  outerHeight = outer.bottom - outer.top;
  left = monitorInfo.rcWork.left + (workWidth - outerWidth) / 2;
  top = monitorInfo.rcWork.top + (workHeight - outerHeight) / 2;
  windowRect->left = left;
  windowRect->top = top;
  windowRect->right = left + outerWidth;
  windowRect->bottom = top + outerHeight;
}

static void toggle_fullscreen(HWND hwnd)
{
  LONG_PTR style;
  if (app.fullscreen) {
    style = GetWindowLongPtrW(hwnd, GWL_STYLE);
    SetWindowLongPtrW(hwnd, GWL_STYLE,
      (style & ~(LONG_PTR)WS_POPUP) | WS_OVERLAPPEDWINDOW);
    calculate_windowed_rect(hwnd, &app.windowedRect);
    SetWindowPos(hwnd, HWND_NOTOPMOST,
      app.windowedRect.left, app.windowedRect.top,
      app.windowedRect.right - app.windowedRect.left,
      app.windowedRect.bottom - app.windowedRect.top,
      SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    app.fullscreen = 0;
  } else {
    MONITORINFO monitorInfo;
    HMONITOR monitor;
    GetWindowRect(hwnd, &app.windowedRect);
    monitor = MonitorFromWindow(hwnd, MONITOR_DEFAULTTOPRIMARY);
    ZeroMemory(&monitorInfo, sizeof(monitorInfo));
    monitorInfo.cbSize = sizeof(monitorInfo);
    if (!GetMonitorInfoW(monitor, &monitorInfo)) return;
    style = GetWindowLongPtrW(hwnd, GWL_STYLE);
    SetWindowLongPtrW(hwnd, GWL_STYLE,
      (style & ~(LONG_PTR)WS_OVERLAPPEDWINDOW) | WS_POPUP);
    SetWindowPos(hwnd, HWND_TOP,
      monitorInfo.rcMonitor.left, monitorInfo.rcMonitor.top,
      monitorInfo.rcMonitor.right - monitorInfo.rcMonitor.left,
      monitorInfo.rcMonitor.bottom - monitorInfo.rcMonitor.top,
      SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    app.fullscreen = 1;
  }
  RedrawWindow(hwnd, NULL, NULL,
    RDW_INVALIDATE | RDW_UPDATENOW | RDW_FRAME | RDW_ALLCHILDREN);
}

static int handle_menu_command(HWND hwnd, unsigned command)
{
  if (command >= MENU_SET_SLIDESHOW_BASE &&
      command <= MENU_SET_SLIDESHOW_BASE + 9) {
    app.slideshowDelayCode = (int)(command - MENU_SET_SLIDESHOW_BASE);
    reset_slideshow_timer(hwnd);
    return 1;
  }
  switch (command) {
  case MENU_TOGGLE_OVERLAY:
    app.showFilename = !app.showFilename;
    InvalidateRect(hwnd, NULL, FALSE);
    return 1;
  case MENU_TOGGLE_RANDOM_MODE:
    app.randomPlayback = !app.randomPlayback;
    break;
  case MENU_TOGGLE_FULLSCREEN:
    toggle_fullscreen(hwnd);
    return 1;
  default:
    return 0;
  }
  reset_slideshow_timer(hwnd);
  return 1;
}

static void show_context_menu(HWND hwnd, int x, int y)
{
  HMENU menu = CreatePopupMenu();
  HMENU slideshowMenu;
  UINT command;
  int seconds;
  static const wchar_t *intervalLabels[10] = {
    L"0: Stop", L"1: 1 second", L"2: 2 seconds", L"3: 3 seconds",
    L"4: 4 seconds", L"5: 5 seconds", L"6: 6 seconds", L"7: 7 seconds",
    L"8: 0.25 seconds", L"9: 0.5 seconds"
  };
  if (!menu) return;
  slideshowMenu = CreatePopupMenu();
  if (!slideshowMenu) { DestroyMenu(menu); return; }
  AppendMenuW(menu, MF_STRING | (app.showFilename ? MF_CHECKED : 0),
    MENU_TOGGLE_OVERLAY, L"Show filename and metadata (Tab)");
  AppendMenuW(menu, MF_POPUP, (UINT_PTR)slideshowMenu, L"Slideshow interval");
  for (seconds = 0; seconds <= 9; seconds++)
    AppendMenuW(slideshowMenu,
      MF_STRING | (app.slideshowDelayCode == seconds ? MF_CHECKED : 0),
      MENU_SET_SLIDESHOW_BASE + (UINT)seconds, intervalLabels[seconds]);
  AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
  AppendMenuW(menu, MF_STRING | (app.randomPlayback ? MF_CHECKED : 0),
    MENU_TOGGLE_RANDOM_MODE, L"Random playback");
  AppendMenuW(menu, MF_STRING | (app.fullscreen ? MF_CHECKED : 0),
    MENU_TOGGLE_FULLSCREEN, L"Fullscreen");
  SetForegroundWindow(hwnd);
  command = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON,
    x, y, 0, hwnd, NULL);
  DestroyMenu(menu);
  PostMessageW(hwnd, WM_NULL, 0, 0);
  if (command) SendMessageW(hwnd, WM_COMMAND, command, 0);
}

static void finish_frame(HWND hwnd)
{
  app.framePending = 0;
  if (app.advanceAfterPaint && app.spaceHeld && app.repeatPlayback) {
    app.advanceAfterPaint = 0;
    show_next_photo(hwnd);
  } else if (!app.slideshowTimerActive) {
    /* A timer can expire while the decoded frame is waiting for paint. */
    reset_slideshow_timer(hwnd);
  }
}

static void commit_candidate_frame(HWND hwnd)
{
  if (!app.candidateImage || !app.candidateBitmap) return;
  if (app.bitmap) IUnknown_Release((IUnknown *)app.bitmap);
  free_image(app.image);
  app.image = app.candidateImage;
  app.bitmap = app.candidateBitmap;
  app.displayedIndex = app.currentIndex;
  {
    size_t length = wcslen(app.files[app.currentIndex].name);
    wchar_t *name = (wchar_t *)HeapAlloc(GetProcessHeap(), 0, (length + 1) * sizeof(wchar_t));
    if (name) {
      wcscpy(name, app.files[app.currentIndex].name);
      if (app.displayedName) HeapFree(GetProcessHeap(), 0, app.displayedName);
      app.displayedName = name;
    }
  }
  app.candidateImage = NULL;
  app.candidateBitmap = NULL;
  if (app.wrapNoticePending) {
    app.wrapNoticePending = 0;
    app.wrapNoticeActive = SetTimer(hwnd, TIMER_WRAP_NOTICE, 2200, NULL) != 0;
    update_title(hwnd, app.wrapNoticeActive ? L"last photo; returning to first" : NULL);
    InvalidateRect(hwnd, NULL, FALSE);
  } else {
    update_title(hwnd, app.wrapNoticeActive ? L"last photo; returning to first" : NULL);
  }
}

static void delete_current_photo(HWND hwnd)
{
  wchar_t path[32768];
  size_t directoryLen, nameLen;
  size_t deleteIndex, i;
  if (!app.fileCount) return;
  deleteIndex = app.image ? app.displayedIndex : app.currentIndex;
  if (deleteIndex >= app.fileCount) deleteIndex = app.currentIndex % app.fileCount;
  if (!get_image_directory(path, 32768)) {
    update_title(hwnd, L"delete failed");
    return;
  }
  directoryLen = wcslen(path);
  nameLen = wcslen(app.files[deleteIndex].name);
  if (directoryLen + nameLen >= 32768) {
    update_title(hwnd, L"delete failed");
    return;
  }
  memcpy(path + directoryLen, app.files[deleteIndex].name, (nameLen + 1) * sizeof(wchar_t));
  if (!DeleteFileW(path)) {
    update_title(hwnd, L"delete failed");
    reset_slideshow_timer(hwnd);
    return;
  }

  HeapFree(GetProcessHeap(), 0, app.files[deleteIndex].name);
  for (i = deleteIndex; i + 1 < app.fileCount; i++) app.files[i] = app.files[i + 1];
  app.fileCount--;
  remove_deleted_history_index(deleteIndex);
  if (app.displayedIndex > deleteIndex) app.displayedIndex--;
  if (app.currentIndex > deleteIndex) app.currentIndex--;
  if (!app.fileCount) {
    KillTimer(hwnd, TIMER_SLIDESHOW);
    SetThreadExecutionState(ES_CONTINUOUS);
    KillTimer(hwnd, TIMER_SPACE_HOLD);
    KillTimer(hwnd, TIMER_WRAP_NOTICE);
    app.wrapNoticeActive = app.wrapNoticePending = 0;
    app.slideshowTimerActive = 0;
    app.spaceHeld = app.repeatPlayback = 0;
    app.decodePending = app.framePending = app.advanceAfterPaint = 0;
    if (app.candidateBitmap) { IUnknown_Release((IUnknown *)app.candidateBitmap); app.candidateBitmap = NULL; }
    if (app.bitmap) { IUnknown_Release((IUnknown *)app.bitmap); app.bitmap = NULL; }
    free_image(app.candidateImage); app.candidateImage = NULL;
    free_image(app.image); app.image = NULL;
    if (app.displayedName) { HeapFree(GetProcessHeap(), 0, app.displayedName); app.displayedName = NULL; }
    if (app.files) { HeapFree(GetProcessHeap(), 0, app.files); app.files = NULL; }
    app.fileCapacity = 0;
    app.currentIndex = app.displayedIndex = 0;
    update_title(hwnd, NULL);
    InvalidateRect(hwnd, NULL, FALSE);
    return;
  }
  show_index(hwnd, deleteIndex % app.fileCount);
}

static void draw_filename_overlay(HDC dc, const RECT *clientRect)
{
  int clientWidth, clientHeight, margin, maxWidth, maxHeight, fontHeight;
  RECT textRect, shadowRect, noticeRect;
  HFONT font, oldFont;
  wchar_t overlayText[1024];
  const wchar_t *name, *metadata;
  if ((!app.showFilename && !app.wrapNoticeActive) || !app.fileCount || !dc || !clientRect) return;
  clientWidth = clientRect->right - clientRect->left;
  clientHeight = clientRect->bottom - clientRect->top;
  if (clientWidth <= 0 || clientHeight <= 0) return;
  margin = clientWidth > 100 ? 24 : 8;
  maxWidth = clientWidth / 3;
  if (maxWidth > 720) maxWidth = 720;
  if (maxWidth < 80) maxWidth = clientWidth / 2;
  maxHeight = clientHeight / 3;
  fontHeight = clientHeight / 45;
  if (fontHeight < 18) fontHeight = 18;
  if (fontHeight > 48) fontHeight = 48;
  SetBkMode(dc, TRANSPARENT);
  font = CreateFontW(-fontHeight, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
    DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
    DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
  if (!font) return;
  oldFont = (HFONT)SelectObject(dc, font);
  if (app.wrapNoticeActive) {
    noticeRect.left = clientRect->left + margin;
    noticeRect.top = clientRect->top + margin;
    noticeRect.right = clientRect->right - margin;
    noticeRect.bottom = noticeRect.top + fontHeight * 2;
    shadowRect = noticeRect;
    OffsetRect(&shadowRect, 2, 2);
    SetTextColor(dc, RGB(0, 0, 0));
    DrawTextW(dc, L"Reached the last photo — returning to the first", -1,
      &shadowRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    SetTextColor(dc, RGB(255, 255, 255));
    DrawTextW(dc, L"Reached the last photo — returning to the first", -1,
      &noticeRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  }
  if (!app.showFilename) {
    SelectObject(dc, oldFont);
    DeleteObject(font);
    return;
  }
  name = app.displayedName ? app.displayedName : app.files[app.currentIndex].name;
  metadata = app.image ? app.image->metadata : NULL;
  if (metadata && metadata[0])
    format_snwprintf(overlayText, 1023, L"%ls\n%ls\nImage %u of %u", name, metadata,
      (unsigned)((app.image ? app.displayedIndex : app.currentIndex) + 1), (unsigned)app.fileCount);
  else
    format_snwprintf(overlayText, 1023, L"%ls\nImage %u of %u", name,
      (unsigned)((app.image ? app.displayedIndex : app.currentIndex) + 1), (unsigned)app.fileCount);
  overlayText[1023] = 0;
  textRect.left = clientRect->left + margin;
  textRect.top = clientRect->top + margin;
  textRect.right = textRect.left + maxWidth;
  textRect.bottom = textRect.top + maxHeight;
  shadowRect = textRect;
  OffsetRect(&shadowRect, 2, 2);
  SetTextColor(dc, RGB(0, 0, 0));
  DrawTextW(dc, overlayText, -1, &shadowRect, DT_LEFT | DT_WORDBREAK | DT_END_ELLIPSIS | DT_NOPREFIX);
  SetTextColor(dc, RGB(255, 255, 255));
  DrawTextW(dc, overlayText, -1, &textRect, DT_LEFT | DT_WORDBREAK | DT_END_ELLIPSIS | DT_NOPREFIX);
  SelectObject(dc, oldFont);
  DeleteObject(font);
}

static LRESULT CALLBACK window_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
  switch (msg) {
#ifdef FASTJPEG_HEADLESS_TEST
  case WM_DRAW_COUNT:
    return (LRESULT)app.successfulDraws;
  case WM_FULLSCREEN_STATE: {
    return app.fullscreen;
  }
  case WM_PLAYBACK_STATE:
    return (app.repeatPlayback ? 1 : 0) | (app.decodePending ? 2 : 0) |
      (app.framePending ? 4 : 0) | ((app.image && app.bitmap) ? 8 : 0) |
      ((app.candidateImage && app.candidateBitmap) ? 16 : 0);
  case WM_OVERLAY_STATE:
    return app.showFilename;
  case WM_METADATA_STATE:
    return app.image ? app.image->metadataFlags : 0;
  case WM_SLIDESHOW_STATE:
    return (app.slideshowDelayCode & 0xFF) | (app.slideshowTimerActive ? 0x100 : 0);
  case WM_FEATURE_STATE:
    return (app.randomPlayback ? 1 : 0) |
      2 | 4 | 8 | 16;
  case WM_ROTATION_STATE:
    return app.rotationQuarterTurns & 3;
  case WM_ACTUAL_SIZE_STATE:
    return app.actualSize;
  case WM_INTERPOLATION_STATE:
    return headlessLastInterpolation;
  case WM_FILE_COUNT_STATE:
    return (LRESULT)app.fileCount;
  case WM_FILE_INDEX_STATE:
    return (LRESULT)((app.image ? app.displayedIndex : app.currentIndex) + 1);
  case WM_WRAP_NOTICE_STATE:
    return app.wrapNoticeActive || app.wrapNoticePending;
  case WM_OPEN_DIALOG_STATE:
    return InterlockedCompareExchange(&headlessOpenDialogRequested, 0, 0);
  case WM_HEADLESS_DRAW_TEST: {
    RECT bounds = {0, 0, HEADLESS_WIDTH, HEADLESS_HEIGHT};
    HRESULT hr;
    LRESULT result = 0;
    HDC dc = NULL;
    COLORREF pixel = CLR_INVALID;
    int newFrame;
    ImageData *frame = app.candidateImage ? app.candidateImage : app.image;
    ID2D1Bitmap1 **bitmapSlot = app.candidateImage ? &app.candidateBitmap : &app.bitmap;
    ID2D1Bitmap1 *frameBitmap;
    if (!frame || !app.target) return 0;
    if (!*bitmapSlot && FAILED(create_bitmap(frame, bitmapSlot))) return 0;
    frameBitmap = *bitmapSlot;
    newFrame = app.framePending;
    hr = ensure_target_bitmap(HEADLESS_WIDTH, HEADLESS_HEIGHT);
    if (SUCCEEDED(hr)) {
        D2D1_SIZE_F client = {(float)HEADLESS_WIDTH, (float)HEADLESS_HEIGHT};
        D2D1_COLOR_F clearColor = {0.0f, 0.0f, 0.0f, 1.0f};
        int sampleX = wp ? (int)wp : HEADLESS_WIDTH / 2;
        int sampleY = lp ? (int)lp : HEADLESS_HEIGHT / 2;
        ID2D1RenderTarget_BeginDraw((ID2D1RenderTarget *)app.target);
        ID2D1RenderTarget_Clear((ID2D1RenderTarget *)app.target, &clearColor);
        draw_oriented_bitmap(app.target, frameBitmap, frame, client);
        hr = ID2D1GdiInteropRenderTarget_GetDC(app.gdiTarget,
          D2D1_DC_INITIALIZE_MODE_COPY, &dc);
        if (SUCCEEDED(hr)) {
          pixel = GetPixel(dc, sampleX, sampleY);
          draw_filename_overlay(dc, &bounds);
          ID2D1GdiInteropRenderTarget_ReleaseDC(app.gdiTarget, NULL);
        }
        {
          HRESULT drawResult = ID2D1RenderTarget_EndDraw((ID2D1RenderTarget *)app.target, NULL, NULL);
          if (SUCCEEDED(hr) && SUCCEEDED(drawResult) && pixel != CLR_INVALID) {
            app.successfulDraws++;
            result = (LRESULT)pixel;
            commit_candidate_frame(hwnd);
            if (newFrame) finish_frame(hwnd);
          }
          if (drawResult == D2DERR_RECREATE_TARGET) release_graphics_resources();
        }
    }
    return result;
  }
#endif
  case WM_CREATE: {
    size_t initialIndex = enumerate_image_directory();
    if (FAILED(create_render_target())) update_title(hwnd, L"Direct2D initialization failed");
    if (app.fileCount) show_index(hwnd, initialIndex);
    else {
      update_title(hwnd, NULL);
      PostMessageW(hwnd, WM_OPEN_IMAGE_DIALOG, 0, 0);
    }
    return 0;
  }
  case WM_OPEN_IMAGE_DIALOG:
#ifdef FASTJPEG_HEADLESS_TEST
    if (InterlockedCompareExchange(&headlessSmokeMode, 0, 0)) {
      InterlockedExchange(&headlessOpenDialogRequested, 1);
      return 0;
    }
#endif
    open_image_dialog(hwnd);
    return 0;
  case WM_KEYDOWN:
    if (wp == VK_CONTROL) { app.controlDown = 1; return 0; }
    if (wp == L'L' && !(lp & (1L << 30))) {
      open_image_dialog(hwnd);
      return 0;
    }
    if (wp == VK_TAB) {
      if (!(lp & (1L << 30))) {
        app.showFilename = !app.showFilename;
        InvalidateRect(hwnd, NULL, FALSE);
      }
      return 0;
    }
    if (wp == L'Z' && !(lp & (1L << 30))) {
      app.actualSize = !app.actualSize;
      InvalidateRect(hwnd, NULL, FALSE);
      return 0;
    }
    if (((wp >= L'0' && wp <= L'9') || (wp >= VK_NUMPAD0 && wp <= VK_NUMPAD9)) &&
        !(lp & (1L << 30))) {
      app.slideshowDelayCode = wp >= VK_NUMPAD0
        ? (int)(wp - VK_NUMPAD0) : (int)(wp - L'0');
      reset_slideshow_timer(hwnd);
      return 0;
    }
    if (wp == VK_DELETE && !(lp & (1L << 30))) {
      delete_current_photo(hwnd);
      return 0;
    }
    if (wp == VK_BACK || wp == VK_LEFT) {
      if (!(lp & (1L << 30))) show_previous_photo(hwnd);
      return 0;
    }
    if (wp == VK_RIGHT) {
      show_next_photo(hwnd);
      return 0;
    }
    if ((wp == L'F' || wp == VK_RETURN) && !(lp & (1L << 30))) {
      toggle_fullscreen(hwnd);
      return 0;
    }
    if (wp == L'R' && !(lp & (1L << 30))) {
      if (app.controlDown) {
        app.rotationQuarterTurns = (app.rotationQuarterTurns + 1) & 3;
        InvalidateRect(hwnd, NULL, FALSE);
      } else {
        app.randomPlayback = !app.randomPlayback;
        reset_slideshow_timer(hwnd);
      }
      return 0;
    }
    if (wp == VK_APPS || (wp == VK_F10 && (GetKeyState(VK_SHIFT) & 0x8000))) {
      RECT rect;
      POINT point;
      GetWindowRect(hwnd, &rect);
      point.x = rect.left + (rect.right - rect.left) / 2;
      point.y = rect.top + (rect.bottom - rect.top) / 2;
      show_context_menu(hwnd, point.x, point.y);
      return 0;
    }
    if (wp == VK_SPACE && app.fileCount) {
      if (!(lp & (1L << 30))) {
        app.spaceHeld = 1;
        app.repeatPlayback = 0;
        app.advanceAfterPaint = 0;
        app.spaceHoldStart = GetTickCount();
        SetTimer(hwnd, TIMER_SPACE_HOLD, 500, NULL);
        show_next_photo(hwnd);
      }
      return 0;
    }
    if (wp == VK_ESCAPE) { DestroyWindow(hwnd); return 0; }
    break;
  case WM_KEYUP:
    if (wp == VK_CONTROL) { app.controlDown = 0; return 0; }
    if (wp == VK_SPACE) {
      app.spaceHeld = 0;
      app.repeatPlayback = 0;
      app.advanceAfterPaint = 0;
      app.spaceHoldStart = 0;
      KillTimer(hwnd, TIMER_SPACE_HOLD);
      reset_slideshow_timer(hwnd);
      return 0;
    }
    break;
  case WM_MOUSEWHEEL: {
    SHORT delta = (SHORT)HIWORD(wp);
    if (delta > 0) show_previous_photo(hwnd);
    else if (delta < 0) show_next_photo(hwnd);
    return 0;
  }
  case WM_RBUTTONUP: {
    POINT point;
    GetCursorPos(&point);
    show_context_menu(hwnd, point.x, point.y);
    return 0;
  }
  case WM_CONTEXTMENU: {
    int x = (short)LOWORD(lp);
    int y = (short)HIWORD(lp);
    if (x == -1 && y == -1) {
      RECT rect;
      GetWindowRect(hwnd, &rect);
      x = rect.left + (rect.right - rect.left) / 2;
      y = rect.top + (rect.bottom - rect.top) / 2;
    }
    show_context_menu(hwnd, x, y);
    return 0;
  }
  case WM_COMMAND:
    if (handle_menu_command(hwnd, (unsigned)LOWORD(wp))) return 0;
    break;
  case WM_KILLFOCUS:
    app.spaceHeld = 0; app.repeatPlayback = 0; app.advanceAfterPaint = 0;
    app.spaceHoldStart = 0;
    app.controlDown = 0;
    KillTimer(hwnd, TIMER_SPACE_HOLD);
    reset_slideshow_timer(hwnd);
    break;
  case WM_TIMER:
    if (wp == TIMER_SPACE_HOLD && app.spaceHeld) {
      KillTimer(hwnd, TIMER_SPACE_HOLD);
      app.repeatPlayback = 1;
      if (!app.decodePending) {
        if (app.framePending) app.advanceAfterPaint = 1;
        else show_next_photo(hwnd);
      }
      return 0;
    }
    if (wp == TIMER_WRAP_NOTICE) {
      KillTimer(hwnd, TIMER_WRAP_NOTICE);
      app.wrapNoticeActive = 0;
      update_title(hwnd, NULL);
      InvalidateRect(hwnd, NULL, FALSE);
      return 0;
    }
    if (wp == TIMER_SLIDESHOW) {
      KillTimer(hwnd, TIMER_SLIDESHOW);
      app.slideshowTimerActive = 0;
      if (app.slideshowDelayCode > 0 && app.fileCount && !app.spaceHeld &&
          !app.decodePending && !app.framePending) {
        show_next_photo(hwnd);
      }
      return 0;
    }
    break;
  case WM_SIZE:
    if (wp != SIZE_MINIMIZED) InvalidateRect(hwnd, NULL, FALSE);
    return 0;
  case WM_PAINT: {
    PAINTSTRUCT ps;
    HDC dc;
    BeginPaint(hwnd, &ps);
    if (!app.target) create_render_target();
    if (app.target && ps.rcPaint.right > ps.rcPaint.left && ps.rcPaint.bottom > ps.rcPaint.top) {
      RECT clientRect;
      ImageData *frame;
      ID2D1Bitmap1 **bitmapSlot;
      ID2D1Bitmap1 *frameBitmap;
      UINT width, height;
      HRESULT drawResult, presentResult;
      GetClientRect(hwnd, &clientRect);
      width = (UINT)(clientRect.right - clientRect.left);
      height = (UINT)(clientRect.bottom - clientRect.top);
      if (SUCCEEDED(ensure_target_bitmap(width, height))) {
        D2D1_SIZE_F client = {(float)width, (float)height};
        D2D1_COLOR_F clearColor = {0.0f, 0.0f, 0.0f, 1.0f};
        frame = app.candidateImage ? app.candidateImage : app.image;
        bitmapSlot = app.candidateImage ? &app.candidateBitmap : &app.bitmap;
        if (!*bitmapSlot && frame) create_bitmap(frame, bitmapSlot);
        frameBitmap = *bitmapSlot;
        ID2D1RenderTarget_BeginDraw((ID2D1RenderTarget *)app.target);
        ID2D1RenderTarget_Clear((ID2D1RenderTarget *)app.target, &clearColor);
        if (frame && frameBitmap) draw_oriented_bitmap(app.target, frameBitmap, frame, client);
        presentResult = ID2D1GdiInteropRenderTarget_GetDC(app.gdiTarget,
          D2D1_DC_INITIALIZE_MODE_COPY, &dc);
        if (SUCCEEDED(presentResult)) {
          if (!BitBlt(ps.hdc, 0, 0, (int)width, (int)height, dc, 0, 0, SRCCOPY)) {
            DWORD error = GetLastError();
            presentResult = error ? HRESULT_FROM_WIN32(error) : E_FAIL;
          }
          ID2D1GdiInteropRenderTarget_ReleaseDC(app.gdiTarget, NULL);
        }
        drawResult = ID2D1RenderTarget_EndDraw((ID2D1RenderTarget *)app.target, NULL, NULL);
        if (SUCCEEDED(drawResult) && SUCCEEDED(presentResult) && frame && frameBitmap) {
          int newFrame = app.framePending;
          if (newFrame) commit_candidate_frame(hwnd);
          draw_filename_overlay(ps.hdc, &clientRect);
          if (newFrame) finish_frame(hwnd);
        }
        if (drawResult == D2DERR_RECREATE_TARGET) {
          release_graphics_resources();
          InvalidateRect(hwnd, NULL, FALSE);
        } else if (FAILED(drawResult) || FAILED(presentResult)) {
          update_title(hwnd, L"Direct2D drawing failed");
          if (app.candidateBitmap) { IUnknown_Release((IUnknown *)app.candidateBitmap); app.candidateBitmap = NULL; }
          free_image(app.candidateImage); app.candidateImage = NULL;
          app.framePending = 0;
          app.advanceAfterPaint = 0;
          InvalidateRect(hwnd, NULL, FALSE);
        }
      }
    }
    EndPaint(hwnd, &ps);
    if (app.spaceHeld && app.advanceAfterPaint) {
      app.advanceAfterPaint = 0;
      show_next_photo(hwnd);
    }
    return 0;
  }
  case WM_DESTROY: {
    size_t i;
    KillTimer(hwnd, TIMER_SPACE_HOLD);
    KillTimer(hwnd, TIMER_SLIDESHOW);
    KillTimer(hwnd, TIMER_WRAP_NOTICE);
    SetThreadExecutionState(ES_CONTINUOUS);
    for (i = 0; i < app.fileCount; i++) HeapFree(GetProcessHeap(), 0, app.files[i].name);
    if (app.files) HeapFree(GetProcessHeap(), 0, app.files);
    if (app.history) HeapFree(GetProcessHeap(), 0, app.history);
    release_graphics_resources();
    free_image(app.image);
    free_image(app.candidateImage);
    if (app.displayedName) HeapFree(GetProcessHeap(), 0, app.displayedName);
#ifdef FASTJPEG_HEADLESS_TEST
    if (headlessImageDirectory) HeapFree(GetProcessHeap(), 0, headlessImageDirectory);
#endif
    if (startupImagePath) HeapFree(GetProcessHeap(), 0, startupImagePath);
    PostQuitMessage(0); return 0;
  }
  }
  return DefWindowProcW(hwnd, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE previous, PWSTR commandLine, int show)
{
  WNDCLASSW wc;
  HWND hwnd;
  MSG msg;
#ifdef FASTJPEG_HEADLESS_TEST
  int headlessSmoke = commandLine && wcsstr(commandLine, L"--headless-smoke") != NULL;
  DWORD headlessDirectoryLength;
#endif
  (void)previous; (void)show;
  enable_dpi_awareness();
  app.slideshowDelayCode = 3;
  app.randomState = GetTickCount() ^ 0xA341316Cu;
  if (!app.randomState) app.randomState = 0x9E3779B9u;
#ifdef FASTJPEG_HEADLESS_TEST
  InterlockedExchange(&headlessSmokeMode, headlessSmoke);
  set_startup_image(commandLine, headlessSmoke);
  if (headlessSmoke) {
    headlessDirectoryLength = GetEnvironmentVariableW(L"JPEG_VIEWER_HEADLESS_DIR", NULL, 0);
    if (headlessDirectoryLength && headlessDirectoryLength <= 32768) {
      headlessImageDirectory = (wchar_t *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY,
        (SIZE_T)headlessDirectoryLength * sizeof(wchar_t));
      if (!headlessImageDirectory ||
          !GetEnvironmentVariableW(L"JPEG_VIEWER_HEADLESS_DIR", headlessImageDirectory,
            headlessDirectoryLength)) {
        if (headlessImageDirectory) HeapFree(GetProcessHeap(), 0, headlessImageDirectory);
        headlessImageDirectory = NULL;
      }
    }
  }
#else
  set_startup_image(commandLine);
#endif
  ZeroMemory(&wc, sizeof(wc));
  wc.lpfnWndProc = window_proc;
  wc.hInstance = instance;
  wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
  wc.lpszClassName = L"FastJpegViewerWindow";
  if (!RegisterClassW(&wc)) return 1;
  hwnd = CreateWindowExW(0, wc.lpszClassName, L"JPEG Viewer",
#ifdef FASTJPEG_HEADLESS_TEST
    headlessSmoke ? WS_POPUP : WS_OVERLAPPEDWINDOW,
#else
    WS_OVERLAPPEDWINDOW,
#endif
    CW_USEDEFAULT, CW_USEDEFAULT, 1000, 700, NULL, NULL, instance, NULL);
  if (!hwnd) return 1;
  GetWindowRect(hwnd, &app.windowedRect);
#ifdef FASTJPEG_HEADLESS_TEST
  if (headlessSmoke) app.fullscreen = 1;
  else toggle_fullscreen(hwnd);
#else
  toggle_fullscreen(hwnd);
#endif
  UpdateWindow(hwnd);
  while (GetMessageW(&msg, NULL, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessageW(&msg); }
  return (int)msg.wParam;
}
