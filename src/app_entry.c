#include <windows.h>

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE previous, PWSTR commandLine, int show);

static PWSTR skip_program_name(PWSTR commandLine)
{
  PWSTR p = commandLine;
  while (*p == L' ' || *p == L'\t') ++p;
  if (*p == L'"') {
    ++p;
    while (*p && *p != L'"') ++p;
    if (*p == L'"') ++p;
  } else {
    while (*p && *p != L' ' && *p != L'\t') ++p;
  }
  while (*p == L' ' || *p == L'\t') ++p;
  return p;
}

void WINAPI FastJpegEntry(void)
{
  PWSTR commandLine = skip_program_name(GetCommandLineW());
  ExitProcess((UINT)wWinMain(GetModuleHandleW(NULL), NULL, commandLine, SW_SHOWDEFAULT));
}
