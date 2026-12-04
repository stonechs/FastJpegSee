#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0601
#define CINTERFACE
#define COBJMACROS
#include <windows.h>
#include <d2d1.h>
#include <dxgiformat.h>
#include <stdio.h>
#include <string.h>
#include <jpeglib.h>
#include <setjmp.h>
#include <wchar.h>

#define WM_IMAGE_READY (WM_APP + 1)
#define WM_DECODE_FAILED (WM_APP + 2)
#define WM_DRAW_COUNT (WM_APP + 3)
#define WM_HEADLESS_DRAW_TEST (WM_APP + 4)
#define WM_FULLSCREEN_STATE (WM_APP + 5)
#define WM_PLAYBACK_STATE (WM_APP + 6)
#define WM_HEADLESS_DELAY_NEXT (WM_APP + 7)
#define WM_OVERLAY_STATE (WM_APP + 8)
#define WM_SLIDESHOW_STATE (WM_APP + 9)
#define TIMER_SPACE_HOLD 1
#define TIMER_SLIDESHOW 2
#define HEADLESS_WIDTH 1920
#define HEADLESS_HEIGHT 1080

typedef struct {
  struct jpeg_error_mgr pub;
  jmp_buf jump;
} JpegError;

typedef struct {
  unsigned char *pixels;
  int width, height;
} ImageData;

typedef struct ImageMessage {
  unsigned generation;
  ImageData *image;
} ImageMessage;

typedef struct Worker {
  HANDLE thread;
  volatile LONG cancel;
  struct Worker *next;
} Worker;

typedef struct {
  wchar_t **files;
  size_t fileCount;
  size_t currentIndex;
  size_t displayedIndex;
  wchar_t *displayedName;
  unsigned generation;
  Worker *workers;
  Worker *active;
  ID2D1Factory *factory;
  ID2D1DCRenderTarget *target;
  ID2D1Bitmap *bitmap;
  ImageData *image;
  ID2D1Bitmap *candidateBitmap;
  ImageData *candidateImage;
  int spaceHeld;
  int repeatPlayback;
  int decodePending;
  int framePending;
  int advanceAfterPaint;
  int showFilename;
  int slideshowDelaySeconds;
  int slideshowTimerActive;
  unsigned successfulDraws;
} Viewer;

typedef struct {
  HWND hwnd;
  unsigned generation;
  wchar_t path[32768];
  Worker *worker;
} DecodeTask;

static Viewer app;
static volatile LONG appClosing = 0;
static volatile LONG headlessSmokeMode = 0;
static volatile LONG headlessDecodeDelayMs = 0;
static wchar_t *headlessImageDirectory;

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
  if (headlessSmokeMode && headlessImageDirectory && headlessImageDirectory[0]) {
    length = (DWORD)wcslen(headlessImageDirectory);
    if (length >= capacity) return 0;
    memcpy(directory, headlessImageDirectory, (length + 1) * sizeof(wchar_t));
  } else {
    length = GetModuleFileNameW(NULL, directory, (DWORD)capacity);
    if (!length || length >= capacity) return 0;
    directory[length] = 0;
    while (length && directory[length - 1] != L'\\' && directory[length - 1] != L'/') length--;
    if (!length) return 0;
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

static void jpeg_error_exit(j_common_ptr cinfo)
{
  JpegError *err = (JpegError *)cinfo->err;
  longjmp(err->jump, 1);
}

static void free_image(ImageData *image)
{
  if (image) {
    if (image->pixels) HeapFree(GetProcessHeap(), 0, image->pixels);
    HeapFree(GetProcessHeap(), 0, image);
  }
}

static DWORD WINAPI decode_worker(void *parameter)
{
  DecodeTask *task = (DecodeTask *)parameter;
  LONG delay = InterlockedExchange(&headlessDecodeDelayMs, 0);
  FILE *file;
  struct jpeg_decompress_struct cinfo;
  JpegError error;
  ImageData *image = NULL;
  int created = 0;
  while (delay > 0) {
    if (InterlockedCompareExchange(&task->worker->cancel, 0, 0) ||
        InterlockedCompareExchange(&appClosing, 0, 0)) {
      HeapFree(GetProcessHeap(), 0, task);
      return 0;
    }
    Sleep(10);
    delay -= 10;
  }
  file = _wfopen(task->path, L"rb");
  if (!file) goto failed;
  ZeroMemory(&cinfo, sizeof(cinfo));
  cinfo.err = jpeg_std_error(&error.pub);
  error.pub.error_exit = jpeg_error_exit;
  if (setjmp(error.jump)) {
    if (created) jpeg_destroy_decompress(&cinfo);
    fclose(file);
    free_image(image);
    if (!InterlockedCompareExchange(&task->worker->cancel, 0, 0) &&
        !InterlockedCompareExchange(&appClosing, 0, 0))
      PostMessageW(task->hwnd, WM_DECODE_FAILED, task->generation, 0);
    HeapFree(GetProcessHeap(), 0, task);
    return 1;
  }

  jpeg_create_decompress(&cinfo); created = 1;
  jpeg_stdio_src(&cinfo, file);
  jpeg_read_header(&cinfo, TRUE);
  cinfo.out_color_space = JCS_EXT_BGRA;
  jpeg_start_decompress(&cinfo);
  if (!cinfo.output_width || !cinfo.output_height ||
      cinfo.output_width > SIZE_MAX / 4 / cinfo.output_height) {
    jpeg_destroy_decompress(&cinfo); fclose(file); file = NULL; goto failed;
  }
  image = (ImageData *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*image));
  if (!image) { jpeg_destroy_decompress(&cinfo); fclose(file); file = NULL; goto failed; }
  image->width = (int)cinfo.output_width;
  image->height = (int)cinfo.output_height;
  image->pixels = (unsigned char *)HeapAlloc(GetProcessHeap(), 0,
    (SIZE_T)image->width * image->height * 4);
  if (!image->pixels) { jpeg_destroy_decompress(&cinfo); fclose(file); file = NULL; goto failed; }

  while (cinfo.output_scanline < cinfo.output_height) {
    if (InterlockedCompareExchange(&task->worker->cancel, 0, 0)) {
      jpeg_abort_decompress(&cinfo);
      jpeg_destroy_decompress(&cinfo); fclose(file); free_image(image);
      HeapFree(GetProcessHeap(), 0, task);
      return 0;
    }
    JSAMPROW row = image->pixels + (SIZE_T)cinfo.output_scanline * image->width * 4;
    jpeg_read_scanlines(&cinfo, &row, 1);
  }
  jpeg_finish_decompress(&cinfo);
  jpeg_destroy_decompress(&cinfo);
  fclose(file); file = NULL;
  if (InterlockedCompareExchange(&task->worker->cancel, 0, 0) ||
      InterlockedCompareExchange(&appClosing, 0, 0)) {
    free_image(image); HeapFree(GetProcessHeap(), 0, task); return 0;
  }
  {
    ImageMessage *message = (ImageMessage *)HeapAlloc(GetProcessHeap(), 0, sizeof(*message));
    if (message) {
      message->generation = task->generation;
      message->image = image;
      if (!PostMessageW(task->hwnd, WM_IMAGE_READY, 0, (LPARAM)message)) {
        free_image(image); HeapFree(GetProcessHeap(), 0, message);
      }
    } else free_image(image);
  }
  HeapFree(GetProcessHeap(), 0, task);
  return 0;

failed:
  if (file) fclose(file);
  free_image(image);
  if (!InterlockedCompareExchange(&task->worker->cancel, 0, 0) &&
      !InterlockedCompareExchange(&appClosing, 0, 0))
    PostMessageW(task->hwnd, WM_DECODE_FAILED, task->generation, 0);
  HeapFree(GetProcessHeap(), 0, task);
  return 1;
}

static int is_jpeg_name(const wchar_t *name)
{
  const wchar_t *dot = wcsrchr(name, L'.');
  return dot && (!_wcsicmp(dot, L".jpg") || !_wcsicmp(dot, L".jpeg"));
}

static void add_file(const wchar_t *name)
{
  size_t n = app.fileCount;
  wchar_t *copy = (wchar_t *)HeapAlloc(GetProcessHeap(), 0, (wcslen(name) + 1) * sizeof(wchar_t));
  wchar_t **files;
  if (!copy) return;
  wcscpy(copy, name);
  files = app.files
    ? (wchar_t **)HeapReAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, app.files, (n + 1) * sizeof(wchar_t *))
    : (wchar_t **)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (n + 1) * sizeof(wchar_t *));
  if (!files) { HeapFree(GetProcessHeap(), 0, copy); return; }
  app.files = files;
  app.files[app.fileCount++] = copy;
}

static void sort_files(void)
{
  size_t i, j;
  for (i = 0; i < app.fileCount; i++)
    for (j = i + 1; j < app.fileCount; j++)
      if (_wcsicmp(app.files[i], app.files[j]) > 0) {
        wchar_t *tmp = app.files[i]; app.files[i] = app.files[j]; app.files[j] = tmp;
      }
}

static void update_title(HWND hwnd, const wchar_t *status)
{
  wchar_t title[1024];
  if (app.fileCount)
    _snwprintf(title, 1023, L"JPEG Viewer — %u/%u — %s%s%s",
      (unsigned)(app.currentIndex + 1), (unsigned)app.fileCount,
      app.files[app.currentIndex], status ? L" — " : L"", status ? status : L"");
  else
    _snwprintf(title, 1023, L"JPEG Viewer — %s", status ? status : L"No JPG/JPEG files beside exe");
  title[1023] = 0;
  SetWindowTextW(hwnd, title);
}

static void show_index(HWND hwnd, size_t index)
{
  DecodeTask *task;
  Worker *worker;
  wchar_t imageDirectory[32768];
  size_t directoryLen, nameLen;
  if (!app.fileCount) return;
  KillTimer(hwnd, TIMER_SLIDESHOW);
  app.slideshowTimerActive = 0;
  if (app.active) InterlockedExchange(&app.active->cancel, 1);
  if (app.candidateBitmap) { ID2D1Bitmap_Release(app.candidateBitmap); app.candidateBitmap = NULL; }
  free_image(app.candidateImage); app.candidateImage = NULL;
  app.currentIndex = index % app.fileCount;
  app.generation++;
  app.decodePending = 1;
  app.framePending = 0;
  update_title(hwnd, L"decoding");

  worker = (Worker *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*worker));
  task = (DecodeTask *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*task));
  if (!worker || !task) {
    if (worker) HeapFree(GetProcessHeap(), 0, worker);
    if (task) HeapFree(GetProcessHeap(), 0, task);
    app.decodePending = 0;
    update_title(hwnd, L"out of memory"); return;
  }
  if (!get_image_directory(imageDirectory, 32768)) {
    HeapFree(GetProcessHeap(), 0, worker); HeapFree(GetProcessHeap(), 0, task);
    app.decodePending = 0; update_title(hwnd, L"image path too long"); return;
  }
  directoryLen = wcslen(imageDirectory);
  nameLen = wcslen(app.files[app.currentIndex]);
  if (directoryLen + nameLen >= sizeof(task->path) / sizeof(task->path[0])) {
    HeapFree(GetProcessHeap(), 0, worker); HeapFree(GetProcessHeap(), 0, task);
    app.decodePending = 0; update_title(hwnd, L"image path too long"); return;
  }
  task->hwnd = hwnd;
  task->generation = app.generation;
  task->worker = worker;
  memcpy(task->path, imageDirectory, directoryLen * sizeof(wchar_t));
  memcpy(task->path + directoryLen, app.files[app.currentIndex], (nameLen + 1) * sizeof(wchar_t));
  worker->next = app.workers;
  app.workers = worker;
  app.active = worker;
  worker->thread = CreateThread(NULL, 0, decode_worker, task, 0, NULL);
  if (!worker->thread) {
    app.active = NULL;
    HeapFree(GetProcessHeap(), 0, task);
    app.decodePending = 0;
    update_title(hwnd, L"thread creation failed");
  }
}

static HRESULT create_render_target(void)
{
  D2D1_RENDER_TARGET_PROPERTIES props;
  HRESULT hr;
  if (!app.factory) {
    hr = D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,
      &IID_ID2D1Factory, NULL, (void **)&app.factory);
    if (FAILED(hr)) return hr;
  }
  if (app.target) return S_OK;
  ZeroMemory(&props, sizeof(props));
  props.type = D2D1_RENDER_TARGET_TYPE_DEFAULT;
  props.pixelFormat.format = DXGI_FORMAT_B8G8R8A8_UNORM;
  props.pixelFormat.alphaMode = D2D1_ALPHA_MODE_IGNORE;
  props.dpiX = props.dpiY = 96.0f;
  props.usage = D2D1_RENDER_TARGET_USAGE_NONE;
  props.minLevel = D2D1_FEATURE_LEVEL_DEFAULT;
  return ID2D1Factory_CreateDCRenderTarget(app.factory, &props, &app.target);
}

static HRESULT create_bitmap(ImageData *image, ID2D1Bitmap **bitmap)
{
  D2D1_BITMAP_PROPERTIES props;
  D2D1_SIZE_U size;
  ZeroMemory(&props, sizeof(props));
  props.pixelFormat.format = DXGI_FORMAT_B8G8R8A8_UNORM;
  props.pixelFormat.alphaMode = D2D1_ALPHA_MODE_IGNORE;
  props.dpiX = props.dpiY = 96.0f;
  if (!app.target || !image || !bitmap) return E_FAIL;
  *bitmap = NULL;
  size.width = (UINT32)image->width;
  size.height = (UINT32)image->height;
  return ID2D1DCRenderTarget_CreateBitmap(app.target, size, image->pixels,
    (UINT32)image->width * 4, &props, bitmap);
}

static void reset_slideshow_timer(HWND hwnd)
{
  KillTimer(hwnd, TIMER_SLIDESHOW);
  app.slideshowTimerActive = 0;
  if (app.slideshowDelaySeconds > 0 && app.fileCount && app.image &&
      !app.spaceHeld && !app.decodePending && !app.framePending) {
    app.slideshowTimerActive = SetTimer(hwnd, TIMER_SLIDESHOW,
      (UINT)(app.slideshowDelaySeconds * 1000), NULL) != 0;
  }
}

static void finish_frame(HWND hwnd)
{
  app.framePending = 0;
  if (app.advanceAfterPaint && app.spaceHeld && app.repeatPlayback) {
    app.advanceAfterPaint = 0;
    show_index(hwnd, app.currentIndex + 1);
  } else {
    reset_slideshow_timer(hwnd);
  }
}

static void commit_candidate_frame(HWND hwnd)
{
  if (!app.candidateImage || !app.candidateBitmap) return;
  if (app.bitmap) ID2D1Bitmap_Release(app.bitmap);
  free_image(app.image);
  app.image = app.candidateImage;
  app.bitmap = app.candidateBitmap;
  app.displayedIndex = app.currentIndex;
  {
    size_t length = wcslen(app.files[app.currentIndex]);
    wchar_t *name = (wchar_t *)HeapAlloc(GetProcessHeap(), 0, (length + 1) * sizeof(wchar_t));
    if (name) {
      wcscpy(name, app.files[app.currentIndex]);
      if (app.displayedName) HeapFree(GetProcessHeap(), 0, app.displayedName);
      app.displayedName = name;
    }
  }
  app.candidateImage = NULL;
  app.candidateBitmap = NULL;
  update_title(hwnd, NULL);
}

static void delete_current_photo(HWND hwnd)
{
  wchar_t path[32768];
  size_t directoryLen, nameLen;
  size_t deleteIndex, i;
  int restartPending = 0;
  if (!app.fileCount) return;
  deleteIndex = app.image ? app.displayedIndex : app.currentIndex;
  if (deleteIndex >= app.fileCount) deleteIndex = app.currentIndex % app.fileCount;
  if (app.active && app.currentIndex == deleteIndex && app.decodePending) {
    InterlockedExchange(&app.active->cancel, 1);
    if (app.active->thread) WaitForSingleObject(app.active->thread, INFINITE);
    app.decodePending = 0;
    restartPending = 1;
  }
  if (!get_image_directory(path, 32768)) {
    update_title(hwnd, L"delete failed");
    if (restartPending) show_index(hwnd, app.currentIndex);
    return;
  }
  directoryLen = wcslen(path);
  nameLen = wcslen(app.files[deleteIndex]);
  if (directoryLen + nameLen >= 32768) {
    update_title(hwnd, L"delete failed");
    if (restartPending) show_index(hwnd, app.currentIndex);
    return;
  }
  memcpy(path + directoryLen, app.files[deleteIndex], (nameLen + 1) * sizeof(wchar_t));
  if (!DeleteFileW(path)) {
    update_title(hwnd, L"delete failed");
    if (restartPending) show_index(hwnd, app.currentIndex);
    else reset_slideshow_timer(hwnd);
    return;
  }

  HeapFree(GetProcessHeap(), 0, app.files[deleteIndex]);
  for (i = deleteIndex; i + 1 < app.fileCount; i++) app.files[i] = app.files[i + 1];
  app.fileCount--;
  if (app.displayedIndex > deleteIndex) app.displayedIndex--;
  if (app.currentIndex > deleteIndex) app.currentIndex--;
  if (!app.fileCount) {
    KillTimer(hwnd, TIMER_SLIDESHOW);
    KillTimer(hwnd, TIMER_SPACE_HOLD);
    app.slideshowTimerActive = 0;
    app.spaceHeld = app.repeatPlayback = 0;
    if (app.active) InterlockedExchange(&app.active->cancel, 1);
    app.generation++;
    app.decodePending = app.framePending = app.advanceAfterPaint = 0;
    if (app.candidateBitmap) { ID2D1Bitmap_Release(app.candidateBitmap); app.candidateBitmap = NULL; }
    if (app.bitmap) { ID2D1Bitmap_Release(app.bitmap); app.bitmap = NULL; }
    free_image(app.candidateImage); app.candidateImage = NULL;
    free_image(app.image); app.image = NULL;
    if (app.displayedName) { HeapFree(GetProcessHeap(), 0, app.displayedName); app.displayedName = NULL; }
    if (app.files) { HeapFree(GetProcessHeap(), 0, app.files); app.files = NULL; }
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
  RECT textRect, shadowRect;
  HFONT font, oldFont;
  const wchar_t *name;
  if (!app.showFilename || !app.fileCount || !dc || !clientRect) return;
  clientWidth = clientRect->right - clientRect->left;
  clientHeight = clientRect->bottom - clientRect->top;
  if (clientWidth <= 0 || clientHeight <= 0) return;
  name = app.displayedName ? app.displayedName : app.files[app.currentIndex];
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
  textRect.left = clientRect->left + margin;
  textRect.top = clientRect->top + margin;
  textRect.right = textRect.left + maxWidth;
  textRect.bottom = textRect.top + maxHeight;
  shadowRect = textRect;
  OffsetRect(&shadowRect, 2, 2);
  SetTextColor(dc, RGB(0, 0, 0));
  DrawTextW(dc, name, -1, &shadowRect, DT_LEFT | DT_WORDBREAK | DT_END_ELLIPSIS | DT_NOPREFIX);
  SetTextColor(dc, RGB(255, 255, 255));
  DrawTextW(dc, name, -1, &textRect, DT_LEFT | DT_WORDBREAK | DT_END_ELLIPSIS | DT_NOPREFIX);
  SelectObject(dc, oldFont);
  DeleteObject(font);
}

static LRESULT CALLBACK __attribute__((optimize("O0"))) window_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
  switch (msg) {
  case WM_DRAW_COUNT:
    return (LRESULT)app.successfulDraws;
  case WM_FULLSCREEN_STATE: {
    LONG_PTR style = GetWindowLongPtrW(hwnd, GWL_STYLE);
    return (style & WS_POPUP) && !(style & WS_CAPTION) && !(style & WS_THICKFRAME);
  }
  case WM_PLAYBACK_STATE:
    return (app.repeatPlayback ? 1 : 0) | (app.decodePending ? 2 : 0) |
      (app.framePending ? 4 : 0) | ((app.image && app.bitmap) ? 8 : 0) |
      ((app.candidateImage && app.candidateBitmap) ? 16 : 0);
  case WM_OVERLAY_STATE:
    return app.showFilename;
  case WM_SLIDESHOW_STATE:
    return (app.slideshowDelaySeconds & 0xFF) | (app.slideshowTimerActive ? 0x100 : 0);
  case WM_HEADLESS_DELAY_NEXT:
    if (InterlockedCompareExchange(&headlessSmokeMode, 0, 0))
      InterlockedExchange(&headlessDecodeDelayMs, 700);
    return 0;
  case WM_HEADLESS_DRAW_TEST: {
    BITMAPINFO info;
    HDC dc;
    HBITMAP dib, previous;
    void *bits = NULL;
    RECT bounds = {0, 0, HEADLESS_WIDTH, HEADLESS_HEIGHT};
    HRESULT hr;
    LRESULT result = 0;
    {
      ImageData *frame = app.candidateImage ? app.candidateImage : app.image;
      ID2D1Bitmap **bitmapSlot = app.candidateImage ? &app.candidateBitmap : &app.bitmap;
      ID2D1Bitmap *frameBitmap;
      if (!frame || !app.target) return 0;
      if (!*bitmapSlot && FAILED(create_bitmap(frame, bitmapSlot))) return 0;
      frameBitmap = *bitmapSlot;
    ZeroMemory(&info, sizeof(info));
    info.bmiHeader.biSize = sizeof(info.bmiHeader);
    info.bmiHeader.biWidth = HEADLESS_WIDTH;
    info.bmiHeader.biHeight = -HEADLESS_HEIGHT;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    dc = CreateCompatibleDC(NULL);
    if (!dc) return 0;
    dib = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, NULL, 0);
    if (!dib || !bits) { if (dib) DeleteObject(dib); DeleteDC(dc); return 0; }
    previous = (HBITMAP)SelectObject(dc, dib);
    hr = ID2D1DCRenderTarget_BindDC(app.target, dc, &bounds);
    if (SUCCEEDED(hr)) {
      D2D1_SIZE_F client = {(float)HEADLESS_WIDTH, (float)HEADLESS_HEIGHT};
      float sx = client.width / (float)frame->width;
      float sy = client.height / (float)frame->height;
      float scale = sx < sy ? sx : sy;
      float w = frame->width * scale, h = frame->height * scale;
      D2D1_RECT_F dest = {(client.width - w) * 0.5f, (client.height - h) * 0.5f,
                          (client.width + w) * 0.5f, (client.height + h) * 0.5f};
      ID2D1DCRenderTarget_BeginDraw(app.target);
      D2D1_COLOR_F clearColor = {0.0f, 0.0f, 0.0f, 1.0f};
      ID2D1DCRenderTarget_Clear(app.target, &clearColor);
      ID2D1DCRenderTarget_DrawBitmap(app.target, frameBitmap, &dest, 1.0f,
        D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, NULL);
      hr = ID2D1DCRenderTarget_EndDraw(app.target, NULL, NULL);
      if (SUCCEEDED(hr)) {
        unsigned char *pixel = (unsigned char *)bits +
          ((HEADLESS_HEIGHT / 2) * HEADLESS_WIDTH + HEADLESS_WIDTH / 2) * 4;
        app.successfulDraws++;
        result = ((LRESULT)pixel[2] << 16) | ((LRESULT)pixel[1] << 8) | pixel[0];
        commit_candidate_frame(hwnd);
        draw_filename_overlay(dc, &bounds);
        finish_frame(hwnd);
      }
    }
    SelectObject(dc, previous);
    DeleteObject(dib);
    DeleteDC(dc);
    return result;
    }
  }
  case WM_CREATE: {
    wchar_t pattern[32768];
    WIN32_FIND_DATAW fd;
    HANDLE find;
    size_t directoryLen;
    if (!get_image_directory(pattern, 32768)) {
      update_title(hwnd, L"image path too long");
      return 0;
    }
    directoryLen = wcslen(pattern);
    if (directoryLen + 1 >= sizeof(pattern) / sizeof(pattern[0])) {
      update_title(hwnd, L"image path too long");
      return 0;
    }
    pattern[directoryLen] = L'*';
    pattern[directoryLen + 1] = 0;
    find = FindFirstFileW(pattern, &fd);
    if (find != INVALID_HANDLE_VALUE) {
      do { if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && is_jpeg_name(fd.cFileName)) add_file(fd.cFileName); }
      while (FindNextFileW(find, &fd));
      FindClose(find);
    }
    sort_files();
    if (FAILED(create_render_target())) update_title(hwnd, L"Direct2D initialization failed");
    if (app.fileCount) show_index(hwnd, 0); else update_title(hwnd, NULL);
    return 0;
  }
  case WM_KEYDOWN:
    if (wp == 'F') {
      if (!(lp & (1L << 30))) {
        app.showFilename = !app.showFilename;
        InvalidateRect(hwnd, NULL, FALSE);
      }
      return 0;
    }
    if (((wp >= L'0' && wp <= L'9') || (wp >= VK_NUMPAD0 && wp <= VK_NUMPAD9)) &&
        !(lp & (1L << 30))) {
      app.slideshowDelaySeconds = wp >= VK_NUMPAD0
        ? (int)(wp - VK_NUMPAD0) : (int)(wp - L'0');
      reset_slideshow_timer(hwnd);
      return 0;
    }
    if (wp == VK_DELETE && !(lp & (1L << 30))) {
      delete_current_photo(hwnd);
      return 0;
    }
    if (wp == VK_LEFT && app.fileCount) {
      size_t base = app.image ? app.displayedIndex : app.currentIndex;
      show_index(hwnd, base ? base - 1 : app.fileCount - 1);
      return 0;
    }
    if (wp == VK_SPACE && app.fileCount) {
      if (!(lp & (1L << 30))) {
        app.spaceHeld = 1;
        app.repeatPlayback = 0;
        app.advanceAfterPaint = 0;
        SetTimer(hwnd, TIMER_SPACE_HOLD, 500, NULL);
        show_index(hwnd, app.currentIndex + 1);
      }
      return 0;
    }
    if (wp == VK_ESCAPE) { DestroyWindow(hwnd); return 0; }
    break;
  case WM_KEYUP:
    if (wp == VK_SPACE) {
      app.spaceHeld = 0;
      app.repeatPlayback = 0;
      app.advanceAfterPaint = 0;
      KillTimer(hwnd, TIMER_SPACE_HOLD);
      reset_slideshow_timer(hwnd);
      return 0;
    }
    break;
  case WM_KILLFOCUS:
    app.spaceHeld = 0; app.repeatPlayback = 0; app.advanceAfterPaint = 0;
    KillTimer(hwnd, TIMER_SPACE_HOLD);
    reset_slideshow_timer(hwnd);
    break;
  case WM_TIMER:
    if (wp == TIMER_SPACE_HOLD && app.spaceHeld) {
      KillTimer(hwnd, TIMER_SPACE_HOLD);
      app.repeatPlayback = 1;
      if (!app.decodePending) {
        if (app.framePending) app.advanceAfterPaint = 1;
        else show_index(hwnd, app.currentIndex + 1);
      }
      return 0;
    }
    if (wp == TIMER_SLIDESHOW) {
      KillTimer(hwnd, TIMER_SLIDESHOW);
      app.slideshowTimerActive = 0;
      if (app.slideshowDelaySeconds > 0 && app.fileCount && !app.spaceHeld &&
          !app.decodePending && !app.framePending) {
        size_t base = app.image ? app.displayedIndex : app.currentIndex;
        show_index(hwnd, base + 1);
      }
      return 0;
    }
    break;
  case WM_IMAGE_READY: {
    ImageMessage *message = (ImageMessage *)lp;
    if (message) {
      if (message->generation == app.generation) {
        ID2D1Bitmap *newBitmap = NULL;
        app.decodePending = 0;
        if (!app.target) create_render_target();
        if (app.target && SUCCEEDED(create_bitmap(message->image, &newBitmap))) {
          if (app.candidateBitmap) ID2D1Bitmap_Release(app.candidateBitmap);
          free_image(app.candidateImage);
          app.candidateImage = message->image;
          message->image = NULL;
          app.candidateBitmap = newBitmap;
          app.framePending = 1;
          app.advanceAfterPaint = app.spaceHeld && app.repeatPlayback;
          InvalidateRect(hwnd, NULL, FALSE);
        } else {
          if (newBitmap) ID2D1Bitmap_Release(newBitmap);
          update_title(hwnd, L"Direct2D bitmap upload failed");
          if (app.spaceHeld && app.repeatPlayback) show_index(hwnd, app.currentIndex + 1);
          else reset_slideshow_timer(hwnd);
        }
      }
      free_image(message->image);
      HeapFree(GetProcessHeap(), 0, message);
    }
    return 0;
  }
  case WM_DECODE_FAILED:
    if ((unsigned)wp == app.generation) {
      app.decodePending = 0;
      update_title(hwnd, L"decode failed");
      if (app.spaceHeld && app.repeatPlayback) show_index(hwnd, app.currentIndex + 1);
      else reset_slideshow_timer(hwnd);
    }
    return 0;
  case WM_SIZE:
    if (wp != SIZE_MINIMIZED) InvalidateRect(hwnd, NULL, FALSE);
    return 0;
  case WM_PAINT: {
    PAINTSTRUCT ps;
    BeginPaint(hwnd, &ps);
    if (!app.target) create_render_target();
    if (app.target && ps.rcPaint.right > ps.rcPaint.left && ps.rcPaint.bottom > ps.rcPaint.top) {
      RECT clientRect;
      ImageData *frame;
      ID2D1Bitmap **bitmapSlot;
      ID2D1Bitmap *frameBitmap;
      GetClientRect(hwnd, &clientRect);
      if (SUCCEEDED(ID2D1DCRenderTarget_BindDC(app.target, ps.hdc, &clientRect))) {
        D2D1_SIZE_F client = {(float)(clientRect.right - clientRect.left),
                              (float)(clientRect.bottom - clientRect.top)};
        frame = app.candidateImage ? app.candidateImage : app.image;
        bitmapSlot = app.candidateImage ? &app.candidateBitmap : &app.bitmap;
        if (!*bitmapSlot && frame) create_bitmap(frame, bitmapSlot);
        frameBitmap = *bitmapSlot;
        ID2D1DCRenderTarget_BeginDraw(app.target);
        D2D1_COLOR_F clearColor = {0.0f, 0.0f, 0.0f, 1.0f};
        ID2D1DCRenderTarget_Clear(app.target, &clearColor);
        if (frame && frameBitmap) {
          float sx = client.width / (float)frame->width;
          float sy = client.height / (float)frame->height;
          float scale = sx < sy ? sx : sy;
          float w = frame->width * scale, h = frame->height * scale;
          D2D1_RECT_F dest = {(client.width - w) * 0.5f, (client.height - h) * 0.5f,
                              (client.width + w) * 0.5f, (client.height + h) * 0.5f};
          ID2D1DCRenderTarget_DrawBitmap(app.target, frameBitmap, &dest, 1.0f,
            D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, NULL);
        }
        {
          HRESULT drawResult = ID2D1DCRenderTarget_EndDraw(app.target, NULL, NULL);
          if (SUCCEEDED(drawResult) && frame && frameBitmap) {
            commit_candidate_frame(hwnd);
            draw_filename_overlay(ps.hdc, &clientRect);
            finish_frame(hwnd);
          }
          if (drawResult == D2DERR_RECREATE_TARGET) {
            if (app.bitmap) { ID2D1Bitmap_Release(app.bitmap); app.bitmap = NULL; }
            if (app.candidateBitmap) { ID2D1Bitmap_Release(app.candidateBitmap); app.candidateBitmap = NULL; }
            ID2D1DCRenderTarget_Release(app.target); app.target = NULL;
            InvalidateRect(hwnd, NULL, FALSE);
          } else if (FAILED(drawResult)) {
            update_title(hwnd, L"Direct2D drawing failed");
            if (app.candidateBitmap) { ID2D1Bitmap_Release(app.candidateBitmap); app.candidateBitmap = NULL; }
            free_image(app.candidateImage); app.candidateImage = NULL;
            app.framePending = 0;
            app.advanceAfterPaint = 0;
            InvalidateRect(hwnd, NULL, FALSE);
          }
        }
      }
    }
    EndPaint(hwnd, &ps);
    if (app.spaceHeld && app.advanceAfterPaint) {
      app.advanceAfterPaint = 0;
      show_index(hwnd, app.currentIndex + 1);
    }
    return 0;
  }
  case WM_DESTROY: {
    Worker *worker;
    size_t i;
    InterlockedExchange(&appClosing, 1);
    KillTimer(hwnd, TIMER_SPACE_HOLD);
    KillTimer(hwnd, TIMER_SLIDESHOW);
    for (worker = app.workers; worker; worker = worker->next) InterlockedExchange(&worker->cancel, 1);
    for (worker = app.workers; worker; worker = worker->next) {
      if (worker->thread) { WaitForSingleObject(worker->thread, INFINITE); CloseHandle(worker->thread); }
    }
    {
      MSG pending;
      while (PeekMessageW(&pending, hwnd, WM_IMAGE_READY, WM_IMAGE_READY, PM_REMOVE)) {
        ImageMessage *message = (ImageMessage *)pending.lParam;
        if (message) { free_image(message->image); HeapFree(GetProcessHeap(), 0, message); }
      }
    }
    worker = app.workers;
    while (worker) { Worker *next = worker->next; HeapFree(GetProcessHeap(), 0, worker); worker = next; }
    for (i = 0; i < app.fileCount; i++) HeapFree(GetProcessHeap(), 0, app.files[i]);
    if (app.files) HeapFree(GetProcessHeap(), 0, app.files);
    if (app.bitmap) ID2D1Bitmap_Release(app.bitmap);
    if (app.candidateBitmap) ID2D1Bitmap_Release(app.candidateBitmap);
    if (app.target) ID2D1DCRenderTarget_Release(app.target);
    if (app.factory) ID2D1Factory_Release(app.factory);
    free_image(app.image);
    free_image(app.candidateImage);
    if (app.displayedName) HeapFree(GetProcessHeap(), 0, app.displayedName);
    if (headlessImageDirectory) HeapFree(GetProcessHeap(), 0, headlessImageDirectory);
    PostQuitMessage(0); return 0;
  }
  }
  return DefWindowProcW(hwnd, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE previous, PWSTR commandLine, int show)
{
  WNDCLASSW wc;
  HWND hwnd;
  HMONITOR monitor;
  MONITORINFO monitorInfo;
  MSG msg;
  int headlessSmoke = commandLine && wcsstr(commandLine, L"--headless-smoke") != NULL;
  DWORD headlessDirectoryLength;
  (void)previous; (void)show;
  app.slideshowDelaySeconds = 3;
  InterlockedExchange(&headlessSmokeMode, headlessSmoke);
  if (headlessSmoke) {
    headlessDirectoryLength = GetEnvironmentVariableW(L"JPEG_VIEWER_HEADLESS_DIR",
      headlessImageDirectory, (DWORD)(sizeof(headlessImageDirectory) / sizeof(headlessImageDirectory[0])));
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
  ZeroMemory(&wc, sizeof(wc));
  wc.lpfnWndProc = window_proc;
  wc.hInstance = instance;
  wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
  wc.lpszClassName = L"FastJpegViewerWindow";
  if (!RegisterClassW(&wc)) return 1;
  hwnd = CreateWindowExW(0, wc.lpszClassName, L"JPEG Viewer", WS_POPUP,
    0, 0, 1000, 700, NULL, NULL, instance, NULL);
  if (!hwnd) return 1;
  ZeroMemory(&monitorInfo, sizeof(monitorInfo));
  monitorInfo.cbSize = sizeof(monitorInfo);
  if (!headlessSmoke) {
    monitor = MonitorFromWindow(hwnd, MONITOR_DEFAULTTOPRIMARY);
    if (GetMonitorInfoW(monitor, &monitorInfo))
      SetWindowPos(hwnd, HWND_TOPMOST, monitorInfo.rcMonitor.left, monitorInfo.rcMonitor.top,
        monitorInfo.rcMonitor.right - monitorInfo.rcMonitor.left,
        monitorInfo.rcMonitor.bottom - monitorInfo.rcMonitor.top,
        SWP_SHOWWINDOW | SWP_FRAMECHANGED);
    else ShowWindow(hwnd, SW_SHOWMAXIMIZED);
  }
  UpdateWindow(hwnd);
  while (GetMessageW(&msg, NULL, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessageW(&msg); }
  return (int)msg.wParam;
}
